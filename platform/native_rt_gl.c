// NOTE: Special Nights RT lighting, OpenGL side. Included right after
// native_renderer.c in the unity build and uses its state directly.
//
// Per frame, while RT is on:
//   1. The main target gets two more colour attachments. PS1 polygons with
//      recovered 3D write their view-space position and triangle id to the
//      first (RGBA32F G-buffer); 2D draws clear it or leave it alone. The
//      second (overlay) keeps what the 2D draws and flames added on top.
//   2. At present, the frame's triangles are uploaded as buffer textures
//      (BVH nodes, triangles with their colours, normals; the level mesh only
//      when it changes). Textured casters are alpha tested against VRAM, so
//      see-through texels (foliage, fences, wheels) let light through.
//   3. Direct pass, at a reduced resolution: the warm sun (or the moon) with
//      one shadow ray, plus headlights and pickup glow with their own shadows.
//   4. Bounce pass, at a lower resolution still: cosine-weighted rays that
//      pick up the cool sky where they escape, and where they hit, that
//      surface's colour lit by the sun (its own shadow ray) and lights, and
//      travel on from there for as many bounces as set. Then edge-aware a-trous
//      passes denoise it.
//   5. A composite pass lights the PS1 image with both (depth-aware upsample),
//      leaving the overlay part as it is, then requantizes to 15-bit colour
//      with the PS1 dither pattern, and the result is stored and presented
//      instead of the main target.

#include "platform/native_rt.h"

#define NATIVE_RT_GL_UNIT_GBUFFER        2
#define NATIVE_RT_GL_UNIT_NODES          3
#define NATIVE_RT_GL_UNIT_TRIS           4
#define NATIVE_RT_GL_UNIT_NORMALS        5
#define NATIVE_RT_GL_UNIT_DIRECT         6
#define NATIVE_RT_GL_UNIT_COLOR          7
#define NATIVE_RT_GL_UNIT_SNODES         8
#define NATIVE_RT_GL_UNIT_STRIS          9
#define NATIVE_RT_GL_UNIT_TEX            10
#define NATIVE_RT_GL_UNIT_STEX           11
#define NATIVE_RT_GL_UNIT_VRAM           12
#define NATIVE_RT_GL_UNIT_GI             13
#define NATIVE_RT_GL_UNIT_GEO            14
#define NATIVE_RT_GL_UNIT_OVERLAY        15
#define NATIVE_RT_GL_UNIT_SUNMAP         16
#define NATIVE_RT_GL_UNIT_RANGE          17
#define NATIVE_RT_GL_UNIT_MASK           18
#define NATIVE_RT_GL_UNIT_LAST           19
#define NATIVE_RT_GL_UNIT_LASTGEO        20
#define NATIVE_RT_GL_UNIT_RECTS          21

#define NATIVE_RT_GL_SUN_RANGE_LEVELS    5 // the shader looks at every other one
#define NATIVE_RT_GL_TIMER_FRAMES        6
#define NATIVE_RT_GL_MEMORY_FRAMES       16 // bounce light is an average over about so many
#define NATIVE_RT_GL_MEMORY_FRAMES_MOVED 4  // the same where a light moved, came or went

#define NATIVE_RT_GL_STR_(x)             #x
#define NATIVE_RT_GL_STR(x)              NATIVE_RT_GL_STR_(x)

// Uniform locations shared by the direct and bounce passes.
struct NativeRtGlTraceLocs
{
	GLint dynamicCount;
	GLint staticCount;
	GLint viewToWorld;
	GLint viewPos;
	GLint sunDir;
	GLint sunEnabled;
	GLint sunStatic;
	GLint sunColor;
	GLint shadowDepth;
	GLint shadowSoft;
	GLint sunRight;
	GLint sunUp;
	GLint sunPlace;
	GLint sunSpan;
	GLint lightShadows;
	GLint skyColor;
	GLint groundColor;
	GLint up;
	GLint lightCount;
	GLint lights;
	GLint frame;
};

struct NativeRtGlTarget
{
	GLuint texture;
	GLuint framebuffer;
};

// What the bounce light depends on beside the scene itself. Light found under
// other conditions is no use.
struct NativeRtGlConditions
{
	u32 staticVersion;
	s32 bounces;
	float sunDir[3];
	float sunEnabled;
	float sunColor[3];
	float skyColor[3];
	float groundColor[3];
	float bounceStrength;
	float night;
};

// GPU times, as moments between the passes.
enum NativeRtGlMoment
{
	NATIVE_RT_GL_MOMENT_START,
	NATIVE_RT_GL_MOMENT_PICTURE,
	NATIVE_RT_GL_MOMENT_DIRECT,
	NATIVE_RT_GL_MOMENT_BOUNCE,
	NATIVE_RT_GL_MOMENT_FILTER,
	NATIVE_RT_GL_MOMENT_END,
	NATIVE_RT_GL_MOMENT_COUNT,
};
struct NativeRtGlTimer
{
	GLuint queries[NATIVE_RT_GL_MOMENT_COUNT];
	b32 pending;
};
#define NATIVE_RT_GL_TIMESTAMP 0x8E28
typedef void(APIENTRYP NativeRtGlQueryCounter)(GLuint id, GLenum target);
typedef void(APIENTRYP NativeRtGlGetQueryObjectui64v)(GLuint id, GLenum name, GLuint64 *out);

struct NativeRtGlState
{
	b32 ready;
	b32 attached;
	b32 frameHasGbuffer;
	s32 gbufferWrite;
	s32 overlayWrite;

	GLuint gbufferTexture;
	GLuint overlayTexture; // same size as the G-buffer
	s32 gbufferW;
	s32 gbufferH;

	GLuint rtVertexBuffer[MAX_NUM_VERTEX_BUFFERS];

	// Direct light (rgb, depth) at the light resolution with its geometry (world
	// position, packed normal), and the same with its shadows' edges softened.
	struct NativeRtGlTarget direct;
	struct NativeRtGlTarget directSoft;
	GLuint directGeoTexture;
	GLuint directTraceFramebuffer;
	s32 directW;
	s32 directH;

	// Bounce light (rgb, depth) ping-pong pair at the bounce resolution. Its
	// geometry (world position, packed normal) and the light as gathered so far
	// (rgb, rays it is worth) are there twice: this frame's and the last one's.
	struct NativeRtGlTarget gi[2];
	GLuint giGeoTexture[2];
	GLuint giLastTexture[2];
	GLuint giTraceFramebuffer[2];
	s32 giWrite;
	b32 giRemembers;
	struct NativeRtGlConditions giConditions;
	float lastWorldToView[NATIVE_RT_MAX_VIEWPORTS][9];
	float lastViewPos[NATIVE_RT_MAX_VIEWPORTS][3];
	float lastScreen[NATIVE_RT_MAX_VIEWPORTS][4];
	s32 giW;
	s32 giH;

	// The level mesh as the sun sees it (heights), the span of those heights over
	// ever broader squares, and where the other casters are. Most pixels are clear
	// of any shadow's edge: these tell, without a ray.
	s32 sunMapSize; // 0: do without
	b32 sunMapAllocated;
	b32 sunMapOn;
	b32 sunMaskOn;
	u32 sunMapVersion;
	u32 sunMapAge; // frames since the level mesh changed
	float sunMapDir[3];
	float sunPlace[4];
	float sunSpan[2];
	GLuint sunMapTexture;
	GLuint sunMapFramebuffer;
	GLuint sunRangeTexture;
	GLuint sunRangeFramebuffer;
	struct NativeRtGlTarget sunMask;
	GLuint rectBuffer;
	GLuint rectTexture;
	ShaderID sunMapProgram;
	ShaderID sunRangeProgram;
	ShaderID sunMaskProgram;
	GLint sunMapRightLoc;
	GLint sunMapUpLoc;
	GLint sunMapDirLoc;
	GLint sunMapPlaceLoc;
	GLint sunMapSpanLoc;
	GLint sunRangeLevelLoc;
	GLint sunRangeSpanLoc;
	GLint sunMaskPlaceLoc;
	GLint sunMaskGrowLoc;

	NativeRtGlQueryCounter queryCounter; // NULL: the driver cannot time the GPU
	NativeRtGlGetQueryObjectui64v getQueryObjectui64v;
	struct NativeRtGlTimer timers[NATIVE_RT_GL_TIMER_FRAMES];
	s32 timer;      // -1: this frame is not timed
	b32 frameTimed; // all moments but the last are set

	struct NativeRtGlTarget composite;
	struct NativeRenderTarget presented; // the composite, as the renderer sees it
	s32 compositeW;
	s32 compositeH;

	GLuint nodeBuffer;
	GLuint nodeTexture;
	GLuint triBuffer;
	GLuint triTexture;
	GLuint normalBuffer;
	GLuint normalTexture;
	GLuint staticNodeBuffer;
	GLuint staticNodeTexture;
	GLuint staticTriBuffer;
	GLuint staticTriTexture;
	GLuint texBuffer;
	GLuint texTexture;
	GLuint staticTexBuffer;
	GLuint staticTexTexture;
	u32 staticVersion;
	s32 staticNodeCount;
	s32 staticTriCount;

	GLuint emptyVertexArray;
	ShaderID directProgram;
	ShaderID softenProgram;
	ShaderID giProgram;
	ShaderID atrousProgram;
	ShaderID compositeProgram;

	struct NativeRtGlTraceLocs directLocs;
	struct NativeRtGlTraceLocs giLocs;
	GLint sunRaysLoc;
	GLint giRaysLoc;
	GLint giBouncesLoc;
	GLint giRangeLoc;
	GLint giStrengthLoc;
	GLint giSaturationLoc;
	GLint giGlowGainLoc;
	GLint giLastWorldToViewLoc;
	GLint giLastViewPosLoc;
	GLint giLastScreenLoc;
	GLint giMemoryLoc;
	GLint giStirCountLoc;
	GLint giStirsLoc;
	GLint giStirAmountLoc;
	GLint atrousStepLoc;

	GLint compositeDirectSizeLoc;
	GLint compositeGiSizeLoc;
	GLint compositeTargetSizeLoc;
	GLint compositePs1PixelLoc;
	GLint compositeViewLoc;
	GLint compositeWideLoc;
	GLint compositeQuantizeLoc;
	GLint compositeExposureLoc;
	GLint compositeGlowFloorLoc;
	GLint compositeAmbientFloorLoc;
	GLint compositeFallbackDirectLoc;
	GLint compositeFallbackIndirectLoc;

	GLint maxBufferTexels;
	u32 frameIndex;

	// Tunables (environment overrides read once at start-up). The first six are
	// up to the quality and bounce settings unless set.
	s32 sunRays;
	s32 giRays;
	s32 giBounces;
	s32 giDivisor;
	s32 giFilterPasses;
	s32 resolutionDivisor;
	float giStrength;
	float giSaturation;
	float exposure;
	float glowFloor;
	float quantize;
};

global_variable struct NativeRtGlState s_rtGl = {.gbufferWrite = -1, .overlayWrite = -1};

#define NATIVE_RT_GL_FULLSCREEN_VS                                                         \
	"#ifdef VERTEX\n"                                                                      \
	"	varying vec2 v_uv;\n"                                                                \
	"	void main() {\n"                                                                     \
	"		vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);\n" \
	"		v_uv = p * 0.5 + 0.5;\n"                                                            \
	"		gl_Position = vec4(p, 0.0, 1.0);\n"                                                 \
	"	}\n"                                                                                 \
	"#endif\n"

#define NATIVE_RT_GL_TRACE_COMMON                                                                                                                            \
	"	uniform sampler2D u_gbuf;\n"                                                                                                                           \
	"	uniform samplerBuffer u_nodes;\n"                                                                                                                      \
	"	uniform samplerBuffer u_tris;\n"                                                                                                                       \
	"	uniform samplerBuffer u_staticNodes;\n"                                                                                                                \
	"	uniform samplerBuffer u_staticTris;\n"                                                                                                                 \
	"	uniform samplerBuffer u_normals;\n"                                                                                                                    \
	"	uniform samplerBuffer u_tex;\n"                                                                                                                        \
	"	uniform samplerBuffer u_staticTex;\n"                                                                                                                  \
	"	uniform sampler2D u_vram;\n"                                                                                                                           \
	"	uniform int u_dynamicCount;\n"                                                                                                                         \
	"	uniform int u_staticCount;\n"                                                                                                                          \
	"	uniform mat3 u_viewToWorld[4];\n"                                                                                                                      \
	"	uniform vec3 u_viewPos[4];\n"                                                                                                                          \
	"	uniform vec3 u_sunDir;\n"                                                                                                                              \
	"	uniform float u_sunEnabled;\n"                                                                                                                         \
	"	uniform float u_sunStatic;\n"                                                                                                                          \
	"	uniform vec3 u_sunColor;\n"                                                                                                                            \
	"	uniform float u_shadowDepth;\n"                                                                                                                        \
	"	uniform float u_shadowSoft;\n"                                                                                                                         \
	"	uniform sampler2D u_sunMap;\n"                                                                                                                         \
	"	uniform sampler2D u_sunRange;\n"                                                                                                                       \
	"	uniform sampler2D u_sunMask;\n"                                                                                                                        \
	"	uniform vec3 u_sunRight;\n"                                                                                                                            \
	"	uniform vec3 u_sunUp;\n"                                                                                                                               \
	"	uniform vec4 u_sunPlace;\n"                                                                                                                            \
	"	uniform vec4 u_sunSpan;\n"                                                                                                                             \
	"	uniform int u_lightShadows;\n"                                                                                                                         \
	"	uniform vec3 u_skyColor;\n"                                                                                                                            \
	"	uniform vec3 u_groundColor;\n"                                                                                                                         \
	"	uniform vec3 u_up;\n"                                                                                                                                  \
	"	uniform int u_lightCount;\n"                                                                                                                           \
	"	uniform vec4 u_lights[3 * " NATIVE_RT_GL_STR(                                                                                                        \
	    NATIVE_RT_MAX_LIGHTS) "];\n"                                                                                                                         \
	                          "	uniform float u_frame;\n"                                                                                                    \
	                          "	int vramWord(int x, int y) {\n"                                                                                              \
	                          "		vec2 rg = texelFetch(u_vram, ivec2(x, y), 0).rg;\n"                                                                         \
	                          "		return int(rg.x * 255.0 + 0.5) + int(rg.y * 255.0 + 0.5) * 256;\n"                                                          \
	                          "	}\n"                                                                                                                         \
	                          "	// PS1 texel lookup as the GPU does it: transparent where the 16-bit colour is 0.\n"                                         \
	                          "	bool rtSolidTexel(samplerBuffer texRecs, float rec, float u, float v) {\n"                                                   \
	                          "		if (rec < 0.5) { return true; }\n"                                                                                          \
	                          "		int r = (int(rec + 0.5) - 1) * 2;\n"                                                                                        \
	                          "		vec4 a = texelFetch(texRecs, r);\n"                                                                                         \
	                          "		vec4 b = texelFetch(texRecs, r + 1);\n"                                                                                     \
	                          "		ivec2 t = clamp(ivec2(floor(a.xy * (1.0 - u - v) + a.zw * u + b.xy * v)), ivec2(0), ivec2(255));\n"                         \
	                          "		int tpage = int(b.z + 0.5);\n"                                                                                              \
	                          "		int clut = int(b.w + 0.5);\n"                                                                                               \
	                          "		int px = (tpage & 15) * 64;\n"                                                                                              \
	                          "		int bank = (tpage >> 9) * 512; // the native texture bank\n"                                                                \
	                          "		int py = ((tpage >> 4) & 1) * 256 + t.y + bank;\n"                                                                          \
	                          "		int depth = (tpage >> 7) & 3;\n"                                                                                            \
	                          "		int cx = (clut & 63) * 16;\n"                                                                                               \
	                          "		int cy = ((clut >> 6) & 511) + ((bank < 3072) ? min(bank, 512) : bank); // a guest level has its own\n"                     \
	                          "		if (depth == 0) { int w = vramWord(px + t.x / 4, py); return vramWord(cx + ((w >> ((t.x & 3) * 4)) & 15), cy) != 0; }\n"    \
	                          "		if (depth == 1) { int w = vramWord(px + t.x / 2, py); return vramWord(cx + ((w >> ((t.x & 1) * 8)) & 255), cy) != 0; }\n"   \
	                          "		return vramWord(px + t.x, py) != 0;\n"                                                                                      \
	                          "	}\n"                                                                                                                         \
	                          "	float rtBox(vec4 a, vec4 b, vec3 ro, vec3 inv, float tmax) {\n"                                                              \
	                          "		vec3 t0 = (a.xyz - ro) * inv;\n"                                                                                            \
	                          "		vec3 t1 = (b.xyz - ro) * inv;\n"                                                                                            \
	                          "		vec3 tn3 = min(t0, t1);\n"                                                                                                  \
	                          "		vec3 tf3 = max(t0, t1);\n"                                                                                                  \
	                          "		float tn = max(max(tn3.x, tn3.y), max(tn3.z, 0.0));\n"                                                                      \
	                          "		float tf = min(min(tf3.x, tf3.y), min(tf3.z, tmax));\n"                                                                     \
	                          "		return (tn <= tf) ? tn : 1e30;\n"                                                                                           \
	                          "	}\n"                                                                                                                         \
	                          "	// Nearest hit with 0 < t < hitT (any hit with anyHit), front-to-back. Returns the\n"                                        \
	                          "	// triangle's first texel or -1, and shrinks hitT to the hit. selfId: the receiver's\n"                                      \
	                          "	// own triangle. selfOwner/nearT: another copy of the receiver's surface (the level\n"                                       \
	                          "	// mesh, the same kart drawn for another player) within rounding error of it.\n"                                             \
	                          "	// skipOwner: a model that does not block (a headlight's own kart).\n"                                                       \
	                          "	int rtTrace(samplerBuffer nodes, samplerBuffer tris, samplerBuffer texRecs, vec3 ro, vec3 rd, inout float hitT, float "      \
	                          "selfId, float selfOwner, float nearT, float skipOwner, bool anyHit) {\n"                                                      \
	                          "		vec3 safe = mix(rd, vec3(1e-8), lessThan(abs(rd), vec3(1e-8)));\n"                                                          \
	                          "		vec3 inv = 1.0 / safe;\n"                                                                                                   \
	                          "		if (rtBox(texelFetch(nodes, 0), texelFetch(nodes, 1), ro, inv, hitT) > 1e29) { return -1; }\n"                              \
	                          "		int stack[32];\n"                                                                                                           \
	                          "		float stackT[32];\n"                                                                                                        \
	                          "		int sp = 0;\n"                                                                                                              \
	                          "		int node = 0;\n"                                                                                                            \
	                          "		int found = -1;\n"                                                                                                          \
	                          "		for (int iter = 0; iter < 4096; iter++) {\n"                                                                                \
	                          "			vec4 a = texelFetch(nodes, node * 2);\n"                                                                                   \
	                          "			vec4 b = texelFetch(nodes, node * 2 + 1);\n"                                                                               \
	                          "			int first = int(a.w + 0.5);\n"                                                                                             \
	                          "			int count = int(b.w + 0.5);\n"                                                                                             \
	                          "			if (count == 0) {\n"                                                                                                       \
	                          "				float tl = rtBox(texelFetch(nodes, first * 2), texelFetch(nodes, first * 2 + 1), ro, inv, hitT);\n"                       \
	                          "				float tr = rtBox(texelFetch(nodes, first * 2 + 2), texelFetch(nodes, first * 2 + 3), ro, inv, hitT);\n"                   \
	                          "				if (min(tl, tr) < 1e29) {\n"                                                                                              \
	                          "					if (max(tl, tr) < 1e29 && sp < 32) { stack[sp] = (tl <= tr) ? first + 1 : first; stackT[sp] = max(tl, tr); "             \
	                          "sp++; }\n"                                                                                                                    \
	                          "					node = (tl <= tr) ? first : first + 1;\n"                                                                                \
	                          "					continue;\n"                                                                                                             \
	                          "				}\n"                                                                                                                      \
	                          "			} else {\n"                                                                                                                \
	                          "				for (int i = 0; i < count; i++) {\n"                                                                                      \
	                          "					int t = (first + i) * 4;\n"                                                                                              \
	                          "					vec4 v0 = texelFetch(tris, t);\n"                                                                                        \
	                          "					if (abs(v0.w - selfId) < 0.5) { continue; }\n"                                                                           \
	                          "					vec4 e1w = texelFetch(tris, t + 1);\n"                                                                                   \
	                          "					if (abs(e1w.w - skipOwner) < 0.5) { continue; }\n"                                                                       \
	                          "					vec4 e2w = texelFetch(tris, t + 2);\n"                                                                                   \
	                          "					vec3 e1 = e1w.xyz;\n"                                                                                                    \
	                          "					vec3 e2 = e2w.xyz;\n"                                                                                                    \
	                          "					vec3 pv = cross(rd, e2);\n"                                                                                              \
	                          "					float det = dot(e1, pv);\n"                                                                                              \
	                          "					if (abs(det) < 1e-10) { continue; }\n"                                                                                   \
	                          "					float invDet = 1.0 / det;\n"                                                                                             \
	                          "					vec3 s = ro - v0.xyz;\n"                                                                                                 \
	                          "					float u = dot(s, pv) * invDet;\n"                                                                                        \
	                          "					if (u < 0.0 || u > 1.0) { continue; }\n"                                                                                 \
	                          "					vec3 q = cross(s, e1);\n"                                                                                                \
	                          "					float v = dot(rd, q) * invDet;\n"                                                                                        \
	                          "					if (v < 0.0 || u + v > 1.0) { continue; }\n"                                                                             \
	                          "					float th = dot(e2, q) * invDet;\n"                                                                                       \
	                          "					if (th > 0.0 && th < hitT && (th > nearT || abs(e1w.w - selfOwner) > 0.5) && rtSolidTexel(texRecs, e2w.w, u, "           \
	                          "v)) {\n"                                                                                                                      \
	                          "						hitT = th;\n"                                                                                                           \
	                          "						found = t;\n"                                                                                                           \
	                          "						if (anyHit) { return t; }\n"                                                                                            \
	                          "					}\n"                                                                                                                     \
	                          "				}\n"                                                                                                                      \
	                          "			}\n"                                                                                                                       \
	                          "			bool more = false;\n"                                                                                                      \
	                          "			while (sp > 0) {\n"                                                                                                        \
	                          "				sp--;\n"                                                                                                                  \
	                          "				if (stackT[sp] < hitT) { node = stack[sp]; more = true; break; }\n"                                                       \
	                          "			}\n"                                                                                                                       \
	                          "			if (!more) { break; }\n"                                                                                                   \
	                          "		}\n"                                                                                                                        \
	                          "		return found;\n"                                                                                                            \
	                          "	}\n"                                                                                                                         \
	                          "	// The sun map: what the sun sees of the track, a height towards the sun per texel.\n"                                       \
	                          "	// u_sunPlace: (corner across the light, texel size, texels per unit), u_sunSpan:\n"                                         \
	                          "	// (greatest height, extent, map in use, caster mask in use).\n"                                                             \
	                          "	vec2 rtSunTexel(vec3 P) { return (vec2(dot(P, u_sunRight), dot(P, u_sunUp)) - u_sunPlace.xy) * u_sunPlace.w; }\n"            \
	                          "	float rtSunHeight(ivec2 t) { return u_sunSpan.x - texelFetch(u_sunMap, clamp(t, ivec2(0), textureSize(u_sunMap, 0) - "       \
	                          "ivec2(1)), 0).r * u_sunSpan.y; }\n"                                                                                           \
	                          "	// How a surface rises towards the sun from texel to texel.\n"                                                               \
	                          "	vec2 rtSunSlope(vec3 N, float ndl) { return vec2(dot(N, u_sunRight), dot(N, u_sunUp)) * (-u_sunPlace.z / ndl); }\n"          \
	                          "	// Whether the track shades a point with a broad look at the map, for bounces.\n"                                            \
	                          "	bool rtSunMapBlocks(vec3 P, vec3 N, float ndl) {\n"                                                                          \
	                          "		vec2 p = rtSunTexel(P);\n"                                                                                                  \
	                          "		vec2 t = floor(p);\n"                                                                                                       \
	                          "		return rtSunHeight(ivec2(t)) - dot(P, u_sunDir) - dot(rtSunSlope(N, max(ndl, 0.1)), t + 0.5 - p) > 3.0 + u_sunPlace.z;\n"   \
	                          "	}\n"                                                                                                                         \
	                          "	// What the map knows of the track's shadow: 1 = none, 0 = full, 0.5 = near an\n"                                            \
	                          "	// edge, where only rays can tell. slack: how far the point may be off the track.\n"                                         \
	                          "	float rtSunKnown(vec3 P, vec3 N, float ndl, float slack) {\n"                                                                \
	                          "		if (u_sunSpan.z < 0.5 || ndl < 0.08) { return 0.5; }\n"                                                                     \
	                          "		vec2 p = rtSunTexel(P);\n"                                                                                                  \
	                          "		vec2 slope = rtSunSlope(N, ndl);\n"                                                                                         \
	                          "		float h = dot(P, u_sunDir);\n"                                                                                              \
	                          "		vec2 base = floor(p - 0.5) - 1.0;\n"                                                                                        \
	                          "		bool some = false; bool all = true; float top = 0.0;\n"                                                                     \
	                          "		for (int j = 0; j < 4; j++) {\n"                                                                                            \
	                          "			for (int i = 0; i < 4; i++) {\n"                                                                                           \
	                          "				vec2 t = base + vec2(float(i), float(j));\n"                                                                              \
	                          "				vec2 off = t + 0.5 - p;\n"                                                                                                \
	                          "				float over = rtSunHeight(ivec2(t)) - h;\n"                                                                                \
	                          "				bool above = over - dot(slope, off) > slack + 0.3 * u_sunPlace.z * length(off);\n"                                        \
	                          "				some = some || above; all = all && above; top = max(top, over);\n"                                                        \
	                          "			}\n"                                                                                                                       \
	                          "		}\n"                                                                                                                        \
	                          "		if (some && !all) { return 0.5; }\n"                                                                                        \
	                          "		// All one way right here. The sun's disc reaches wider the higher up: look at\n"                                           \
	                          "		// ever broader texels until they hold all that could still be in it.\n"                                                    \
	                          "		float inner = 1.5 * u_sunPlace.z;\n"                                                                                        \
	                          "		if (all && top * u_shadowSoft <= inner) { return 0.0; }\n"                                                                  \
	                          "		float steep = length(slope) / u_sunPlace.z;\n"                                                                              \
	                          "		for (int level = 0; level < 5 && u_shadowSoft > 0.0; level += 2) {\n"                                                       \
	                          "			float wide = 8.0 * exp2(float(level));\n"                                                                                  \
	                          "			ivec2 q = ivec2(floor(p / wide - 0.5));\n"                                                                                 \
	                          "			ivec2 last = textureSize(u_sunRange, level) - ivec2(1);\n"                                                                 \
	                          "			vec2 a = texelFetch(u_sunRange, clamp(q, ivec2(0), last), level).rg;\n"                                                    \
	                          "			vec2 b = texelFetch(u_sunRange, clamp(q + ivec2(1, 0), ivec2(0), last), level).rg;\n"                                      \
	                          "			vec2 c = texelFetch(u_sunRange, clamp(q + ivec2(0, 1), ivec2(0), last), level).rg;\n"                                      \
	                          "			vec2 d = texelFetch(u_sunRange, clamp(q + ivec2(1, 1), ivec2(0), last), level).rg;\n"                                      \
	                          "			float high = max(max(a.x, b.x), max(c.x, d.x)) - h;\n"                                                                     \
	                          "			float low = min(min(a.y, b.y), min(c.y, d.y)) - h;\n"                                                                      \
	                          "			float outer = 0.5 * wide * u_sunPlace.z;\n"                                                                                \
	                          "			if (all) {\n"                                                                                                              \
	                          "				if (low < slack + steep * outer * 3.0) { return 0.5; }\n"                                                                 \
	                          "				if (high * u_shadowSoft <= outer) { return 0.0; }\n"                                                                      \
	                          "			} else if (high * u_shadowSoft > inner) { return 0.5; }\n"                                                                 \
	                          "			inner = outer;\n"                                                                                                          \
	                          "		}\n"                                                                                                                        \
	                          "		return all ? 0.5 : 1.0;\n"                                                                                                  \
	                          "	}\n"                                                                                                                         \
	                          "	// Whether the shadow of anything but the track may fall on a point.\n"                                                      \
	                          "	bool rtSunCasters(vec3 P) {\n"                                                                                               \
	                          "		if (u_dynamicCount == 0) { return false; }\n"                                                                               \
	                          "		if (u_sunSpan.w < 0.5) { return true; }\n"                                                                                  \
	                          "		vec2 uv = rtSunTexel(P) / vec2(textureSize(u_sunMap, 0));\n"                                                                \
	                          "		if (min(uv.x, uv.y) < 0.0 || max(uv.x, uv.y) > 1.0) { return true; }\n"                                                     \
	                          "		return texelFetch(u_sunMask, ivec2(uv * vec2(textureSize(u_sunMask, 0))), 0).r > 0.5;\n"                                    \
	                          "	}\n"                                                                                                                         \
	                          "	// Headlights and glowing pickups: (pos, radius), (colour, owner tag), (spot direction, cos).\n"                             \
	                          "	vec3 rtLight(int i, vec3 P, vec3 N) {\n"                                                                                     \
	                          "		vec4 lp = u_lights[i * 3];\n"                                                                                               \
	                          "		vec3 toL = lp.xyz - P;\n"                                                                                                   \
	                          "		float d2 = dot(toL, toL);\n"                                                                                                \
	                          "		float r2 = lp.w * lp.w;\n"                                                                                                  \
	                          "		if (d2 >= r2) { return vec3(0.0); }\n"                                                                                      \
	                          "		vec3 L = toL / max(sqrt(d2), 1e-3);\n"                                                                                      \
	                          "		float ndl = dot(N, L);\n"                                                                                                   \
	                          "		if (ndl <= -0.04) { return vec3(0.0); }\n"                                                                                  \
	                          "		vec4 ld = u_lights[i * 3 + 2];\n"                                                                                           \
	                          "		float spot = (ld.w > -1.5) ? smoothstep(ld.w, mix(ld.w, 1.0, 0.4), dot(-L, ld.xyz)) : 1.0;\n"                               \
	                          "		float x = d2 / r2;\n"                                                                                                       \
	                          "		// Wrapped falloff: headlight beams read on the road at grazing angles. It fades\n"                                         \
	                          "		// in, or every small bend of the road would be either lit or dark.\n"                                                      \
	                          "		float wrap = 0.35 * smoothstep(-0.04, 0.08, ndl) + 0.65 * max(ndl, 0.0);\n"                                                 \
	                          "		return u_lights[i * 3 + 1].rgb * (wrap * spot * (1.0 - x) * (1.0 - x) / (1.0 + 6.0 * x));\n"                                \
	                          "	}\n"                                                                                                                         \
	                          "	// A kart does not shine on itself with its headlights: the lamp sits inside it.\n"                                          \
	                          "	vec3 rtLightOn(int i, vec3 P, vec3 N, float owner) {\n"                                                                      \
	                          "		return (u_lights[i * 3 + 2].w > -1.5 && u_lights[i * 3 + 1].w == owner) ? vec3(0.0) : rtLight(i, P, N);\n"                  \
	                          "	}\n"                                                                                                                         \
	                          "	vec3 rtLocalLights(vec3 P, vec3 N) {\n"                                                                                      \
	                          "		vec3 sum = vec3(0.0);\n"                                                                                                    \
	                          "		for (int i = 0; i < u_lightCount; i++) { sum += rtLight(i, P, N); }\n"                                                      \
	                          "		return sum;\n"                                                                                                              \
	                          "	}\n"                                                                                                                         \
	                          "	// The same with shadows, from the u_lightShadows strongest lights here. fromTrack\n"                                        \
	                          "	// and fromModels: where rays against the track and against everything else start.\n"                                        \
	                          "	// jitter: where on the light they go, in radii.\n"                                                                          \
	                          "	vec3 rtShadowedLights(vec3 P, vec3 N, vec3 fromTrack, float trackNear, vec3 fromModels, float nearT, vec3 jitter, float "    \
	                          "selfId, float selfOwner) {\n"                                                                                                 \
	                          "		vec4 best = vec4(0.0);\n"                                                                                                   \
	                          "		if (u_lightShadows < 5) {\n"                                                                                                \
	                          "			for (int i = 0; i < u_lightCount; i++) {\n"                                                                                \
	                          "				vec3 c = rtLightOn(i, P, N, selfOwner);\n"                                                                                \
	                          "				float power = max(c.r, max(c.g, c.b));\n"                                                                                 \
	                          "				if (power > best.x) { best = vec4(power, best.xyz); }\n"                                                                  \
	                          "				else if (power > best.y) { best = vec4(best.x, power, best.yz); }\n"                                                      \
	                          "				else if (power > best.z) { best = vec4(best.xy, power, best.z); }\n"                                                      \
	                          "				else if (power > best.w) { best.w = power; }\n"                                                                           \
	                          "			}\n"                                                                                                                       \
	                          "		}\n"                                                                                                                        \
	                          "		float least = (u_lightShadows < 5) ? best[max(u_lightShadows, 1) - 1] : 0.0;\n"                                             \
	                          "		vec3 sum = vec3(0.0);\n"                                                                                                    \
	                          "		for (int i = 0; i < u_lightCount; i++) {\n"                                                                                 \
	                          "			vec3 c = rtLightOn(i, P, N, selfOwner);\n"                                                                                 \
	                          "			float power = max(c.r, max(c.g, c.b));\n"                                                                                  \
	                          "			if (power <= 0.0) { continue; }\n"                                                                                         \
	                          "			if (power >= max(least, 0.008)) {\n"                                                                                       \
	                          "				vec4 lp = u_lights[i * 3];\n"                                                                                             \
	                          "				float skip = u_lights[i * 3 + 1].w;\n"                                                                                    \
	                          "				vec3 to = lp.xyz + jitter * lp.w - fromModels;\n"                                                                         \
	                          "				float t = max(length(to) - 2.0, 0.0);\n"                                                                                  \
	                          "				if (u_dynamicCount > 0 && rtTrace(u_nodes, u_tris, u_tex, fromModels, normalize(to), t, selfId, selfOwner, "              \
	                          "nearT, skip, true) >= 0) { continue; }\n"                                                                                     \
	                          "				to = lp.xyz + jitter * lp.w - fromTrack;\n"                                                                               \
	                          "				t = max(length(to) - 2.0, 0.0);\n"                                                                                        \
	                          "				if (u_staticCount > 0 && rtTrace(u_staticNodes, u_staticTris, u_staticTex, fromTrack, normalize(to), t, -1.0, "           \
	                          "selfOwner, trackNear, skip, true) >= 0) { continue; }\n"                                                                      \
	                          "			}\n"                                                                                                                       \
	                          "			sum += c;\n"                                                                                                               \
	                          "		}\n"                                                                                                                        \
	                          "		return sum;\n"                                                                                                              \
	                          "	}\n"                                                                                                                         \
	                          "	float rtNoise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"                         \
	                          "	// Far pieces of track are drawn with less detail, over or under the mesh that\n"                                            \
	                          "	// casts the shadows: lit where they are drawn they would lie in its shadow, and\n"                                          \
	                          "	// change with every switch of detail. This finds the mesh's surface at a point.\n"                                          \
	                          "	vec3 rtSnap(vec3 P, vec3 N, float reach) {\n"                                                                                \
	                          "		vec3 at = P;\n"                                                                                                             \
	                          "		for (int side = 0; side < 2; side++) {\n"                                                                                   \
	                          "			vec3 d = (side == 0) ? -N : N;\n"                                                                                          \
	                          "			vec3 o = P - d * 0.25;\n"                                                                                                  \
	                          "			float t = reach;\n"                                                                                                        \
	                          "			int hit = rtTrace(u_staticNodes, u_staticTris, u_staticTex, o, d, t, -1.0, -1.0, 0.0, -1.0, false);\n"                     \
	                          "			if (hit < 0) { continue; }\n"                                                                                              \
	                          "			vec3 n = normalize(cross(texelFetch(u_staticTris, hit + 1).xyz, texelFetch(u_staticTris, hit + 2).xyz));\n"                \
	                          "			if (abs(dot(n, N)) < 0.6) { continue; }\n"                                                                                 \
	                          "			reach = t;\n"                                                                                                              \
	                          "			at = o + d * t;\n"                                                                                                         \
	                          "		}\n"                                                                                                                        \
	                          "		return at;\n"                                                                                                               \
	                          "	}\n"                                                                                                                         \
	                          "	// The receiver: world position and normal of the G-buffer texel, and where rays\n"                                          \
	                          "	// start just off its surface. loose: how far the track may be from there.\n"                                                \
	                          "	bool rtSurface(vec4 g, out vec3 P, out vec3 N, out vec3 ro, out float selfOwner, out float nearT, out float loose, out int " \
	                          "view) {\n"                                                                                                                    \
	                          "		P = vec3(0.0); N = vec3(0.0, 1.0, 0.0); ro = P; selfOwner = 0.0; nearT = 0.0; loose = 0.0; view = 0;\n"                     \
	                          "		if (g.w < 0.5) { return false; }\n"                                                                                         \
	                          "		vec4 nt = texelFetch(u_normals, int(g.w + 0.5) - 1);\n"                                                                     \
	                          "		view = int(mod(floor(nt.w / 16.0), 4.0));\n"                                                                                \
	                          "		P = u_viewToWorld[view] * g.xyz + u_viewPos[view];\n"                                                                       \
	                          "		N = nt.xyz;\n"                                                                                                              \
	                          "		float dist = length(g.xyz);\n"                                                                                              \
	                          "		selfOwner = floor(nt.w / 256.0);\n"                                                                                         \
	                          "		ro = P + N * (0.5 + dist * 0.002);\n"                                                                                       \
	                          "		nearT = (mod(floor(nt.w / 8.0), 2.0) > 0.5) ? 1e9 : 3.0 + dist * 0.006;\n"                                                  \
	                          "		if (u_staticCount > 0 && mod(floor(nt.w / 128.0), 2.0) > 0.5) { loose = 4.25 + dist * 0.02; }\n"                            \
	                          "		return true;\n"                                                                                                             \
	                          "	}\n"                                                                                                                         \
	                          "	// Octahedral normal, 11 bits a side, packed exactly into one float.\n"                                                      \
	                          "	float rtPackNormal(vec3 n) {\n"                                                                                              \
	                          "		vec3 a = n / (abs(n.x) + abs(n.y) + abs(n.z));\n"                                                                           \
	                          "		vec2 oct = (a.z >= 0.0) ? a.xy : (1.0 - abs(a.yx)) * vec2(a.x >= 0.0 ? 1.0 : -1.0, a.y >= 0.0 ? 1.0 : -1.0);\n"             \
	                          "		vec2 q = floor((oct * 0.5 + 0.5) * 2047.0 + 0.5);\n"                                                                        \
	                          "		return q.x * 2048.0 + q.y;\n"                                                                                               \
	                          "	}\n"

#define NATIVE_RT_GL_UNPACK_NORMAL                                                                              \
	"	vec3 rtUnpackNormal(float code) {\n"                                                                      \
	"		vec2 qn = vec2(floor(code / 2048.0), mod(code, 2048.0));\n"                                              \
	"		vec2 oct = qn / 2047.0 * 2.0 - 1.0;\n"                                                                   \
	"		vec3 n = vec3(oct, 1.0 - abs(oct.x) - abs(oct.y));\n"                                                    \
	"		if (n.z < 0.0) { n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0); }\n" \
	"		return normalize(n);\n"                                                                                  \
	"	}\n"

// The level mesh drawn from the sun: the depth buffer is the sun map.
global_variable const char *s_rtSunMapShader =
    "#ifdef VERTEX\n"
    "	uniform samplerBuffer u_staticTris;\n"
    "	uniform vec3 u_sunRight;\n"
    "	uniform vec3 u_sunUp;\n"
    "	uniform vec3 u_sunDir;\n"
    "	uniform vec4 u_sunPlace;\n"
    "	uniform vec4 u_sunSpan;\n" // greatest height, extent, texels a side
    "	varying vec2 v_corner;\n"
    "	flat varying float v_rec;\n"
    "	void main() {\n"
    "		int t = (gl_VertexID / 3) * 4;\n"
    "		int corner = gl_VertexID - (gl_VertexID / 3) * 3;\n"
    "		vec4 e2 = texelFetch(u_staticTris, t + 2);\n"
    "		vec3 P = texelFetch(u_staticTris, t).xyz;\n"
    "		if (corner == 1) { P += texelFetch(u_staticTris, t + 1).xyz; }\n"
    "		if (corner == 2) { P += e2.xyz; }\n"
    "		v_corner = vec2(corner == 1 ? 1.0 : 0.0, corner == 2 ? 1.0 : 0.0);\n"
    "		v_rec = e2.w;\n"
    "		vec2 p = (vec2(dot(P, u_sunRight), dot(P, u_sunUp)) - u_sunPlace.xy) * u_sunPlace.w;\n"
    "		gl_Position = vec4(p * (2.0 / u_sunSpan.z) - 1.0, (u_sunSpan.x - dot(P, u_sunDir)) / u_sunSpan.y * 2.0 - 1.0, 1.0);\n"
    "	}\n"
    "#endif\n"
    "#ifdef FRAGMENT\n"
    "	varying vec2 v_corner;\n"
    "	flat varying float v_rec;\n" NATIVE_RT_GL_TRACE_COMMON "	void main() {\n"
    "		if (!rtSolidTexel(u_staticTex, v_rec, v_corner.x, v_corner.y)) { discard; }\n"
    "		fragColor = vec4(1.0);\n"
    "	}\n"
    "#endif\n";

// The greatest and the least height in each square: of 8x8 texels of the map, then
// of 2x2 of the level before.
global_variable const char *s_rtSunRangeShader =
    NATIVE_RT_GL_FULLSCREEN_VS "#ifdef FRAGMENT\n"
                               "	uniform sampler2D u_sunMap;\n"
                               "	uniform sampler2D u_sunRange;\n"
                               "	uniform int u_level;\n"
                               "	uniform vec2 u_sunSpan;\n"
                               "	void main() {\n"
                               "		ivec2 p = ivec2(gl_FragCoord.xy);\n"
                               "		vec2 span = vec2(-1e30, 1e30);\n"
                               "		if (u_level == 0) {\n"
                               "			for (int k = 0; k < 64; k++) {\n"
                               "				float h = u_sunSpan.x - texelFetch(u_sunMap, p * 8 + ivec2(k - (k / 8) * 8, k / 8), 0).r * u_sunSpan.y;\n"
                               "				span = vec2(max(span.x, h), min(span.y, h));\n"
                               "			}\n"
                               "		} else {\n"
                               "			for (int k = 0; k < 4; k++) {\n"
                               "				vec2 h = texelFetch(u_sunRange, p * 2 + ivec2(k - (k / 2) * 2, k / 2), 0).rg;\n"
                               "				span = vec2(max(span.x, h.x), min(span.y, h.y));\n"
                               "			}\n"
                               "		}\n"
                               "		fragColor = vec4(span, 0.0, 1.0);\n"
                               "	}\n"
                               "#endif\n";

// Everything else that casts, as rectangles.
global_variable const char *s_rtSunMaskShader =
    "#ifdef VERTEX\n"
    "	uniform samplerBuffer u_rects;\n"
    "	uniform vec4 u_place;\n" // corner, 2 / width
    "	uniform float u_grow;\n"
    "	void main() {\n"
    "		vec4 rect = texelFetch(u_rects, gl_VertexID / 6);\n"
    "		int k = gl_VertexID - (gl_VertexID / 6) * 6;\n"
    "		vec2 corner = vec2((k == 1 || k == 2 || k == 4) ? 1.0 : -1.0, (k == 2 || k == 4 || k == 5) ? 1.0 : -1.0);\n"
    "		gl_Position = vec4((rect.xy + corner * (rect.zw + u_grow) - u_place.xy) * u_place.z - 1.0, 0.0, 1.0);\n"
    "	}\n"
    "#endif\n"
    "#ifdef FRAGMENT\n"
    "	void main() { fragColor = vec4(1.0); }\n"
    "#endif\n";

global_variable const char *s_rtDirectShader = NATIVE_RT_GL_FULLSCREEN_VS
    "#ifdef FRAGMENT\n"
    "	varying vec2 v_uv;\n" NATIVE_RT_GL_TRACE_COMMON "	uniform int u_sunRays;\n"
    "	out vec4 fragGbuf;\n"
    "	const mat4 c_order = mat4(0.0, 12.0, 3.0, 15.0, 8.0, 4.0, 11.0, 7.0, 2.0, 14.0, 1.0, 13.0, 10.0, 6.0, 9.0, 5.0);\n"
    "	// Shadow rays go to points all over the sun's disc, so edges soften with the\n"
    "	// distance to what casts them. The 16 pixels of a 4x4 block share out one set\n"
    "	// of points; the soften pass averages over such a block.\n"
    "	void main() {\n"
    "		vec4 g = texture2D(u_gbuf, v_uv);\n"
    "		vec3 P; vec3 N; vec3 ro; float selfOwner; float nearT; float loose; int view;\n"
    "		if (!rtSurface(g, P, N, ro, selfOwner, nearT, loose, view)) { fragColor = vec4(0.0); fragGbuf = vec4(0.0); return; }\n"
    "		ivec2 cell = ivec2(mod(gl_FragCoord.xy, 4.0));\n"
    "		float order = c_order[cell.x][cell.y];\n"
    "		vec3 direct = u_sunColor;\n"
    "		if (u_sunEnabled > 0.5) {\n"
    "			float ndl = dot(N, u_sunDir);\n"
    "			float sun = smoothstep(-0.05, 0.3, ndl) * (0.7 + 0.3 * clamp(ndl, 0.0, 1.0));\n"
    "			float known = (sun <= 0.0) ? 0.0 : ((u_staticCount > 0 && u_sunStatic > 0.5) ? rtSunKnown(P, N, ndl, 1.5 + g.z * 0.003 + loose) : 1.0);\n"
    "			bool casters = known > 0.0 && rtSunCasters(P);\n"
    "			if (known <= 0.0) { sun = 0.0; }\n"
    "			else if (known < 1.0 || casters) {\n"
    "				vec3 track = (loose > 0.0 && known < 1.0) ? rtSnap(P, N, loose) + N * 0.3 : ro;\n"
    "				vec3 T = normalize(cross(u_sunDir, (abs(u_sunDir.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));\n"
    "				vec3 B = cross(u_sunDir, T);\n"
    "				float open = 0.0;\n"
    "				for (int i = 0; i < u_sunRays; i++) {\n"
    "					float k = order + 16.0 * float(i);\n"
    "					float r = u_shadowSoft * sqrt((k + 0.5) / (16.0 * float(u_sunRays)));\n"
    "					float a = k * 2.3999632;\n"
    "					vec3 d = normalize(u_sunDir + T * (cos(a) * r) + B * (sin(a) * r));\n"
    "					// Off the edge of a grazed surface the ray would start into it.\n"
    "					if (dot(d, N) >= 0.004) {\n"
    "						float t = 1e7;\n"
    "						if (casters && rtTrace(u_nodes, u_tris, u_tex, ro, d, t, g.w, selfOwner, nearT, -1.0, true) >= 0) { continue; }\n"
    "						if (known < 1.0 && rtTrace(u_staticNodes, u_staticTris, u_staticTex, track, d, t, -1.0, selfOwner, (loose > 0.0) ? 0.0 : nearT, "
    "-1.0, true) >= 0) { continue; }\n"
    "					}\n"
    "					open += 1.0;\n"
    "				}\n"
    "				sun *= open / float(u_sunRays);\n"
    "			}\n"
    "			direct = u_sunColor * mix(1.0 - u_shadowDepth, 1.0, sun);\n"
    "		}\n"
    "		float jz = 1.0 - (order + 0.5) / 8.0;\n"
    "		float jr = sqrt(max(0.0, 1.0 - jz * jz));\n"
    "		vec3 jitter = vec3(cos(order * 2.3999632) * jr, jz, sin(order * 2.3999632) * jr) * u_shadowSoft;\n"
    "		direct += rtShadowedLights(P, N, ro + N * loose, nearT + 2.0 * loose, ro, nearT, jitter, g.w, selfOwner);\n"
    "		fragColor = vec4(direct, max(g.z, 1e-3));\n"
    "		fragGbuf = vec4(P, rtPackNormal(N));\n"
    "	}\n"
    "#endif\n";

global_variable const char *s_rtSoftenShader = NATIVE_RT_GL_FULLSCREEN_VS
    "#ifdef FRAGMENT\n"
    "	uniform sampler2D u_src;\n"
    "	uniform sampler2D u_geo;\n" NATIVE_RT_GL_UNPACK_NORMAL "	// Averages the direct light over 4x4 pixels of one surface: together they hold\n"
    "	// every point of the sun the direct pass aims at.\n"
    "	void main() {\n"
    "		ivec2 p = ivec2(gl_FragCoord.xy);\n"
    "		ivec2 size = textureSize(u_src, 0);\n"
    "		vec4 c = texelFetch(u_src, p, 0);\n"
    "		fragColor = c;\n"
    "		if (c.w <= 0.0) { return; }\n"
    "		vec4 gp = texelFetch(u_geo, p, 0);\n"
    "		vec3 np = rtUnpackNormal(gp.w);\n"
    "		float tolerance = 1.0 + c.w * 0.004;\n"
    "		vec3 acc = c.rgb;\n"
    "		float wsum = 1.0;\n"
    "		for (int j = -2; j <= 1; j++) {\n"
    "			for (int i = -2; i <= 1; i++) {\n"
    "				ivec2 q = p + ivec2(i, j);\n"
    "				if ((i == 0 && j == 0) || q.x < 0 || q.y < 0 || q.x >= size.x || q.y >= size.y) { continue; }\n"
    "				vec4 s = texelFetch(u_src, q, 0);\n"
    "				if (s.w <= 0.0) { continue; }\n"
    "				vec4 gq = texelFetch(u_geo, q, 0);\n"
    "				float w = step(abs(dot(gq.xyz - gp.xyz, np)), tolerance) * step(0.94, dot(rtUnpackNormal(gq.w), np));\n"
    "				acc += s.rgb * w;\n"
    "				wsum += w;\n"
    "			}\n"
    "		}\n"
    "		fragColor = vec4(acc / wsum, c.w);\n"
    "	}\n"
    "#endif\n";

global_variable const char *s_rtGiShader = NATIVE_RT_GL_FULLSCREEN_VS
    "#ifdef FRAGMENT\n"
    "	varying vec2 v_uv;\n" NATIVE_RT_GL_TRACE_COMMON NATIVE_RT_GL_UNPACK_NORMAL "	uniform ivec2 u_giRays;\n"
    "	uniform int u_giBounces;\n"
    "	uniform float u_giRange;\n"
    "	uniform float u_giStrength;\n"
    "	uniform float u_giSaturation;\n"
    "	uniform float u_glowGain;\n"
    "	uniform sampler2D u_lastLight;\n"
    "	uniform sampler2D u_lastGeo;\n"
    "	uniform mat3 u_lastWorldToView[4];\n"
    "	uniform vec3 u_lastViewPos[4];\n"
    "	uniform vec4 u_lastScreen[4];\n"
    "	uniform vec3 u_memory; // rays it holds at most, 1 when the last frame is worth a look, rays where things moved\n"
    "	uniform int u_stirCount;\n"
    "	uniform vec4 u_stirs[" NATIVE_RT_GL_STR(
        NATIVE_RT_MAX_STIRS) "]; // (pos, radius) of what moved since\n"
                             "	uniform float u_stirAmount[" NATIVE_RT_GL_STR(
                                 NATIVE_RT_MAX_STIRS) "];\n"
                                                      "	out vec4 fragGbuf;\n"
                                                      "	out vec4 fragLast;\n"
                                                      "	vec3 rtHemisphere(vec3 N, float r1, float r2) {\n"
                                                      "		vec3 T = normalize(cross(N, (abs(N.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));\n"
                                                      "		vec3 B = cross(N, T);\n"
                                                      "		float phi = 6.2831853 * r1;\n"
                                                      "		float sr = sqrt(r2);\n"
                                                      "		return T * (cos(phi) * sr) + B * (sin(phi) * sr) + N * sqrt(max(0.0, 1.0 - r2));\n"
                                                      "	}\n"
                                                      "	// The bounce light this surface had in the last frame, and how many rays it is\n"
                                                      "	// worth. 0 rays: it was not in the picture, or something else was there.\n"
                                                      "	vec4 rtLast(vec3 P, vec3 N, int view, float slack) {\n"
                                                      "		if (u_memory.y < 0.5 || u_lastScreen[view].z == 0.0) { return vec4(0.0); }\n"
                                                      "		vec3 v = u_lastWorldToView[view] * (P - u_lastViewPos[view]);\n"
                                                      "		if (v.z < 1.0) { return vec4(0.0); }\n"
                                                      "		ivec2 size = textureSize(u_lastLight, 0);\n"
                                                      "		vec2 p = (u_lastScreen[view].xy + u_lastScreen[view].zw * v.xy / v.z) * vec2(size) - 0.5;\n"
                                                      "		vec2 base = floor(p);\n"
                                                      "		vec2 f = p - base;\n"
                                                      "		vec4 sum = vec4(0.0);\n"
                                                      "		float wsum = 0.0;\n"
                                                      "		for (int k = 0; k < 4; k++) {\n"
                                                      "			ivec2 o = ivec2(k - (k / 2) * 2, k / 2);\n"
                                                      "			ivec2 q = ivec2(base) + o;\n"
                                                      "			if (q.x < 0 || q.y < 0 || q.x >= size.x || q.y >= size.y) { continue; }\n"
                                                      "			vec4 light = texelFetch(u_lastLight, q, 0);\n"
                                                      "			if (light.w < 0.5) { continue; }\n"
                                                      "			vec4 geo = texelFetch(u_lastGeo, q, 0);\n"
                                                      "			vec3 off = geo.xyz - P;\n"
                                                      "			if (abs(dot(off, N)) > slack || dot(off, off) > 400.0 + v.z * v.z * 0.01 || "
                                                      "dot(rtUnpackNormal(geo.w), N) < 0.9) { continue; }\n"
                                                      "			float w = ((o.x == 0) ? 1.0 - f.x : f.x) * ((o.y == 0) ? 1.0 - f.y : f.y) + 1e-3;\n"
                                                      "			sum += light * w;\n"
                                                      "			wsum += w;\n"
                                                      "		}\n"
                                                      "		return (wsum > 0.05) ? sum / wsum : vec4(0.0);\n"
                                                      "	}\n"
                                                      "	// Cosine-weighted paths over the hemisphere, u_giBounces surfaces long. A ray\n"
                                                      "	// that leaves brings sky (or, heading down, distant ground) light; one that hits\n"
                                                      "	// brings that surface's colour, lit by the sun (the sun map tells whether it\n"
                                                      "	// gets there), the local lights and its own glow, and goes on from there. The\n"
                                                      "	// last surface takes an estimate of the sky light it gets instead of another ray.\n"
                                                      "	// What was found in the frames before is kept, so a few new rays will do.\n"
                                                      "	void main() {\n"
                                                      "		vec4 g = texture2D(u_gbuf, v_uv);\n"
                                                      "		vec3 P; vec3 N; vec3 ro; float selfOwner; float nearT; float loose; int view;\n"
                                                      "		if (!rtSurface(g, P, N, ro, selfOwner, nearT, loose, view)) { fragColor = vec4(0.0); fragGbuf = "
                                                      "vec4(0.0); fragLast = vec4(0.0); return; }\n"
                                                      "		vec4 last = rtLast(P, N, view, 1.5 + g.z * 0.004 + loose);\n"
                                                      "		// Where there is nothing to go on, the same rays every frame: they flicker less.\n"
                                                      "		bool known = last.w >= 0.9 * float(u_giRays.y);\n"
                                                      "		int rays = known ? u_giRays.x : u_giRays.y;\n"
                                                      "		float first = known ? mod(u_frame, 1024.0) * float(u_giRays.x) : 0.0;\n"
                                                      "		// Near a light that moves, what is remembered counts for less.\n"
                                                      "		float stir = 0.0;\n"
                                                      "		for (int i = 0; i < u_stirCount; i++) {\n"
                                                      "			stir = max(stir, u_stirAmount[i] * smoothstep(1.0, 0.5, distance(P, u_stirs[i].xyz) / "
                                                      "u_stirs[i].w));\n"
                                                      "		}\n"
                                                      "		last.w = min(last.w, mix(u_memory.x, u_memory.z, stir));\n"
                                                      "		float n0 = rtNoise(gl_FragCoord.xy);\n"
                                                      "		float n1 = rtNoise(gl_FragCoord.yx * 1.37 + 11.0);\n"
                                                      "		vec3 sum = vec3(0.0);\n"
                                                      "		for (int i = 0; i < rays; i++) {\n"
                                                      "			float s = first + float(i);\n"
                                                      "			vec3 o = ro + N * loose;\n"
                                                      "			vec3 d = rtHemisphere(N, fract(n0 + s * 0.7548777), fract(n1 + s * 0.5698403));\n"
                                                      "			vec3 through = vec3(1.0);\n"
                                                      "			float owner = selfOwner; float near = nearT + 2.0 * loose;\n"
                                                      "			for (int b = 1; b <= u_giBounces; b++) {\n"
                                                      "				float t = u_giRange;\n"
                                                      "				int hs = (u_staticCount > 0) ? rtTrace(u_staticNodes, u_staticTris, u_staticTex, o, d, t, "
                                                      "-1.0, owner, near, -1.0, false) : -1;\n"
                                                      "				// Karts and items only matter up close.\n"
                                                      "				int hd = (u_dynamicCount > 0 && (b == 1 || u_staticCount == 0)) ? rtTrace(u_nodes, u_tris, "
                                                      "u_tex, o, d, t, (b == 1) ? g.w : -1.0, owner, "
                                                      "near, -1.0, false) : -1;\n"
                                                      "				if (hs < 0 && hd < 0) {\n"
                                                      "					sum += through * ((dot(d, u_up) >= 0.0) ? u_skyColor : u_groundColor);\n"
                                                      "					break;\n"
                                                      "				}\n"
                                                      "				vec3 e1; vec3 e2; vec4 col;\n"
                                                      "				if (hd >= 0) {\n"
                                                      "					e1 = texelFetch(u_tris, hd + 1).xyz; e2 = texelFetch(u_tris, hd + 2).xyz; col = "
                                                      "texelFetch(u_tris, hd + 3);\n"
                                                      "				} else {\n"
                                                      "					e1 = texelFetch(u_staticTris, hs + 1).xyz; e2 = texelFetch(u_staticTris, hs + 2).xyz; "
                                                      "col = texelFetch(u_staticTris, hs + 3);\n"
                                                      "				}\n"
                                                      "				vec3 hn = normalize(cross(e1, e2));\n"
                                                      "				if (dot(hn, d) > 0.0) { hn = -hn; }\n"
                                                      "				vec3 hp = o + d * t;\n"
                                                      "				vec3 hro = hp + hn * (0.5 + t * 0.002);\n"
                                                      "				vec3 Lh = rtLocalLights(hp, hn);\n"
                                                      "				if (u_sunEnabled > 0.5) {\n"
                                                      "					float ndl = dot(hn, u_sunDir);\n"
                                                      "					if (ndl > 0.0) {\n"
                                                      "						bool blocked;\n"
                                                      "						float ts = 1e7;\n"
                                                      "						if (u_sunSpan.z > 0.5) { blocked = rtSunMapBlocks(hp, hn, ndl); }\n"
                                                      "						else if (u_sunStatic > 0.5 && u_staticCount > 0) { blocked = "
                                                      "rtTrace(u_staticNodes, u_staticTris, u_staticTex, hro, u_sunDir, ts, "
                                                      "-1.0, -1.0, 0.0, -1.0, true) >= 0; }\n"
                                                      "						else { blocked = u_dynamicCount > 0 && rtTrace(u_nodes, u_tris, u_tex, hro, "
                                                      "u_sunDir, ts, -1.0, -1.0, 0.0, -1.0, true) >= 0; }\n"
                                                      "						if (!blocked) { Lh += u_sunColor * ndl; }\n"
                                                      "					}\n"
                                                      "				} else {\n"
                                                      "					Lh += u_sunColor * 0.8;\n"
                                                      "				}\n"
                                                      "				// PS1 textures are painted dark: lift what they reflect a little.\n"
                                                      "				float luma = dot(col.rgb, vec3(0.299, 0.587, 0.114));\n"
                                                      "				vec3 albedo = pow(clamp(mix(vec3(luma), col.rgb, u_giSaturation), 0.0, 1.0), vec3(0.8));\n"
                                                      "				albedo = min(albedo * u_giStrength, vec3(0.85));\n"
                                                      "				sum += through * col.rgb * (col.a * u_glowGain);\n"
                                                      "				through *= albedo;\n"
                                                      "				bool end = b == u_giBounces || max(through.r, max(through.g, through.b)) < 0.05;\n"
                                                      "				if (end) { Lh += u_skyColor * clamp(0.45 + 0.35 * dot(hn, u_up), 0.1, 0.8); }\n"
                                                      "				sum += through * Lh;\n"
                                                      "				if (end) { break; }\n"
                                                      "				vec2 seed = gl_FragCoord.xy + vec2(mod(s, 61.0) * 17.0 + float(b) * 59.0, float(b) * 31.0 "
                                                      "+ mod(s, 53.0) * 7.0);\n"
                                                      "				d = rtHemisphere(hn, rtNoise(seed), rtNoise(seed.yx * 1.37 + 23.0));\n"
                                                      "				o = hro; owner = -1.0; near = 0.0;\n"
                                                      "			}\n"
                                                      "		}\n"
                                                      "		float worth = last.w + float(rays);\n"
                                                      "		vec3 light = (last.rgb * last.w + sum) / worth;\n"
                                                      "		fragColor = vec4(light, max(g.z, 1e-3));\n"
                                                      "		fragGbuf = vec4(P, rtPackNormal(N));\n"
                                                      "		// Known stays known, or it would cost the rays of a new place every frame.\n"
                                                      "		fragLast = vec4(light, clamp(worth, known ? float(u_giRays.y) : 0.0, u_memory.x));\n"
                                                      "	}\n"
                                                      "#endif\n";

global_variable const char *s_rtAtrousShader = NATIVE_RT_GL_FULLSCREEN_VS "#ifdef FRAGMENT\n"
                                                                          "	uniform sampler2D u_src;\n"
                                                                          "	uniform sampler2D u_geo;\n"
                                                                          "	uniform int u_step;\n" NATIVE_RT_GL_UNPACK_NORMAL
                                                                          "	// Edge-aware a-trous wavelet pass (3x3 B-spline taps, spread by u_step):\n"
                                                                          "	// neighbours count when they lie on the same surface (plane distance) and\n"
                                                                          "	// face the same way, so bounce light smooths out without leaking across edges.\n"
                                                                          "	void main() {\n"
                                                                          "		ivec2 p = ivec2(gl_FragCoord.xy);\n"
                                                                          "		ivec2 size = textureSize(u_src, 0);\n"
                                                                          "		vec4 c = texelFetch(u_src, p, 0);\n"
                                                                          "		vec4 gp = texelFetch(u_geo, p, 0);\n"
                                                                          "		if (c.w <= 0.0) { fragColor = c; return; }\n"
                                                                          "		vec3 np = rtUnpackNormal(gp.w);\n"
                                                                          "		float tolerance = 1.0 + c.w * 0.004 * float(u_step);\n"
                                                                          "		vec3 acc = vec3(0.0);\n"
                                                                          "		float wsum = 0.0;\n"
                                                                          "		for (int j = -1; j <= 1; j++) {\n"
                                                                          "			for (int i = -1; i <= 1; i++) {\n"
                                                                          "				ivec2 q = clamp(p + ivec2(i, j) * u_step, ivec2(0), size - ivec2(1));\n"
                                                                          "				vec4 s = texelFetch(u_src, q, 0);\n"
                                                                          "				if (s.w <= 0.0) { continue; }\n"
                                                                          "				vec4 gq = texelFetch(u_geo, q, 0);\n"
                                                                          "				float k = ((i == 0) ? 0.5 : 0.25) * ((j == 0) ? 0.5 : 0.25);\n"
                                                                          "				float plane = abs(dot(gq.xyz - gp.xyz, np)) / tolerance;\n"
                                                                          "				float facing = max(dot(rtUnpackNormal(gq.w), np), 0.0);\n"
                                                                          "				facing *= facing; facing *= facing; facing *= facing;\n"
                                                                          "				float w = k * exp(-plane * plane) * facing;\n"
                                                                          "				acc += s.rgb * w;\n"
                                                                          "				wsum += w;\n"
                                                                          "			}\n"
                                                                          "		}\n"
                                                                          "		fragColor = vec4((wsum > 1e-6) ? acc / wsum : c.rgb, c.w);\n"
                                                                          "	}\n"
                                                                          "#endif\n";

global_variable const char *s_rtCompositeShader = NATIVE_RT_GL_FULLSCREEN_VS
    "#ifdef FRAGMENT\n"
    "	uniform sampler2D u_color;\n"
    "	uniform sampler2D u_gbuf;\n"
    "	uniform sampler2D u_overlay;\n"
    "	uniform sampler2D u_direct;\n"
    "	uniform sampler2D u_gi;\n"
    "	uniform samplerBuffer u_normals;\n"
    "	uniform vec2 u_directSize;\n"
    "	uniform vec2 u_giSize;\n"
    "	uniform vec2 u_targetSize;\n"
    "	uniform float u_ps1Pixel;\n"
    "	uniform int u_view;\n"
    "	uniform int u_wide;\n"
    "	uniform float u_quantize;\n"
    "	uniform float u_exposure;\n"
    "	uniform float u_glowFloor;\n"
    "	uniform vec3 u_ambientFloor;\n"
    "	uniform vec3 u_fallbackDirect;\n"
    "	uniform vec3 u_fallbackIndirect;\n"
    "	const mat4 c_bayer = mat4(-4.0, 0.0, -3.0, 1.0, 2.0, -2.0, 3.0, -1.0, -3.0, 1.0, -4.0, 0.0, 3.0, -1.0, 2.0, -2.0);\n"
    "	// Depth-aware upsample of a lower resolution light buffer (rgb, view depth).\n"
    "	vec3 rtUpsample(sampler2D tex, vec2 size, ivec2 pix, float z, vec3 fallback) {\n"
    "		vec2 lp = (vec2(pix) + 0.5) * (size / u_targetSize) - 0.5;\n"
    "		vec2 centre = floor((u_wide > 0) ? lp + 0.5 : lp);\n"
    "		vec3 acc = vec3(0.0);\n"
    "		float wsum = 0.0;\n"
    "		for (int j = -u_wide; j <= 1; j++) {\n"
    "			for (int i = -u_wide; i <= 1; i++) {\n"
    "				ivec2 q = clamp(ivec2(centre) + ivec2(i, j), ivec2(0), ivec2(size) - ivec2(1));\n"
    "				vec4 L = texelFetch(tex, q, 0);\n"
    "				if (L.w <= 0.0) { continue; }\n"
    "				vec2 d = vec2(q) - lp;\n"
    "				float reach = (u_wide > 0) ? 0.5 : 1.0;\n"
    "				float ws = max(0.0, 1.0 - abs(d.x) * reach) * max(0.0, 1.0 - abs(d.y) * reach);\n"
    "				float dz = abs(L.w - z) / max(z, 1.0);\n"
    "				float w = (ws + 1e-4) * exp(-dz * 30.0);\n"
    "				acc += L.rgb * w;\n"
    "				wsum += w;\n"
    "			}\n"
    "		}\n"
    "		return (wsum > 1e-6) ? acc / wsum : fallback;\n"
    "	}\n"
    "	// Soft shoulder instead of a hard clip, for headlights and glow.\n"
    "	vec3 rtShoulder(vec3 x) {\n"
    "		vec3 over = max(x - 0.8, vec3(0.0));\n"
    "		return min(x, vec3(0.8)) + 0.2 * (1.0 - exp(-over * 5.0));\n"
    "	}\n"
    "	void main() {\n"
    "		ivec2 pix = ivec2(gl_FragCoord.xy);\n"
    "		vec4 c = texelFetch(u_color, pix, 0);\n"
    "		vec4 g = texelFetch(u_gbuf, pix, 0);\n"
    "		bool has3D = g.w > 0.5;\n"
    "		if (u_view == 2) {\n"
    "			vec3 tint = has3D ? vec3(0.1, 0.9, 0.2) : vec3(0.9, 0.15, 0.1);\n"
    "			fragColor = vec4(mix(c.rgb, tint, 0.45), c.a);\n"
    "			return;\n"
    "		}\n"
    "		if (!has3D) {\n"
    "			fragColor = (u_view == 0) ? c : vec4(c.rgb * 0.25, c.a);\n"
    "			return;\n"
    "		}\n"
    "		// The part drawn over the 3D picture without 3D itself (HUD, smoke, flames) stays as it is.\n"
    "		vec3 over = texelFetch(u_overlay, pix, 0).rgb;\n"
    "		vec3 base = max(c.rgb - over, vec3(0.0));\n"
    "		if (u_view == 0 && max(base.r, max(base.g, base.b)) < 0.003) { fragColor = c; return; }\n"
    "		vec3 direct = rtUpsample(u_direct, u_directSize, pix, g.z, u_fallbackDirect);\n"
    "		vec3 indirect = rtUpsample(u_gi, u_giSize, pix, g.z, u_fallbackIndirect);\n"
    "		vec3 light = (direct + indirect) * u_exposure;\n"
    "		// Never darker than the ambient floor, blending into it smoothly.\n"
    "		vec3 l2 = light * light;\n"
    "		vec3 f2 = u_ambientFloor * u_ambientFloor;\n"
    "		light = sqrt(sqrt(l2 * l2 + f2 * f2));\n"
    "		vec4 nt = texelFetch(u_normals, int(g.w + 0.5) - 1);\n"
    "		if (u_glowFloor > 0.0 && mod(floor(nt.w / 2.0), 2.0) > 0.5) { light = clamp(light, vec3(u_glowFloor), vec3(u_glowFloor * 1.3)); }\n"
    "		vec3 rgb = min(rtShoulder(base * light) + over, vec3(1.0));\n"
    "		if (u_view == 1) { rgb = rtShoulder(light * 0.7); }\n"
    "		if (u_view == 3) { rgb = nt.xyz * 0.5 + 0.5; }\n"
    "		if (u_view == 4) { rgb = rtShoulder(indirect * u_exposure); }\n"
    "		if (u_view == 0 && u_quantize > 0.5) {\n"
    "			// Back to 15-bit colour with the PS1 ordered dither, in PS1 pixels.\n"
    "			ivec2 dc = ivec2(mod(floor(vec2(pix) / u_ps1Pixel), 4.0));\n"
    "			rgb = floor(clamp(rgb * 255.0 + c_bayer[dc.x][dc.y], 0.0, 255.0) / 8.0) / 31.0;\n"
    "		}\n"
    "		fragColor = vec4(rgb, c.a);\n"
    "	}\n"
    "#endif\n";

internal int NativeRtGl_EnvInt(const char *name, int fallback)
{
	const char *value = SDL_getenv(name);
	return ((value != NULL) && (value[0] != '\0')) ? SDL_atoi(value) : fallback;
}

internal float NativeRtGl_EnvFloat(const char *name, float fallback)
{
	const char *value = SDL_getenv(name);
	return ((value != NULL) && (value[0] != '\0')) ? (float)SDL_atof(value) : fallback;
}

internal void NativeRtGl_InitTexture2D(GLuint *texture, GLint internalFormat, GLenum format, GLenum type)
{
	glGenTextures(1, texture);
	glBindTexture(GL_TEXTURE_2D, *texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, 1, 1, 0, format, type, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);
}

internal b32 NativeRtGl_InitColorTarget(struct NativeRtGlTarget *target, GLint internalFormat, GLenum format, GLenum type)
{
	NativeRtGl_InitTexture2D(&target->texture, internalFormat, format, type);
	glGenFramebuffers(1, &target->framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target->texture, 0);
	const b32 complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete;
}

// A framebuffer that writes light, a new geometry texture and, for the bounce
// light, one to remember it by; 0 if the GPU cannot.
internal GLuint NativeRtGl_InitTraceTarget(GLuint light, GLuint *geometry, GLuint *last)
{
	const GLenum all[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
	GLuint framebuffer = 0;
	NativeRtGl_InitTexture2D(geometry, GL_RGBA32F, GL_RGBA, GL_FLOAT);
	if (last != NULL)
	{
		NativeRtGl_InitTexture2D(last, GL_RGBA16F, GL_RGBA, GL_FLOAT);
	}
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, light, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, *geometry, 0);
	if (last != NULL)
	{
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, *last, 0);
	}
	glDrawBuffers((last != NULL) ? 3 : 2, all);
	const b32 complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete ? framebuffer : 0;
}

internal void NativeRtGl_SizeTexture(GLuint texture, s32 w, s32 h, GLint internalFormat, GLenum format, GLenum type)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_LIGHTING_SIZE);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_LIGHTING_SIZE);
	s_lastBoundTexture = (TextureID)-1;
}

internal void NativeRtGl_ResizeTexture(GLuint texture, s32 *curW, s32 *curH, s32 w, s32 h, GLint internalFormat, GLenum format, GLenum type)
{
	if ((*curW == w) && (*curH == h))
	{
		return;
	}
	NativeRtGl_SizeTexture(texture, w, h, internalFormat, format, type);
	*curW = w;
	*curH = h;
}

internal void NativeRtGl_InitBufferTexture(GLuint *buffer, GLuint *texture)
{
	glGenBuffers(1, buffer);
	glBindBuffer(GL_TEXTURE_BUFFER, *buffer);
	glBufferData(GL_TEXTURE_BUFFER, 16, NULL, GL_STREAM_DRAW);
	glGenTextures(1, texture);
	glBindTexture(GL_TEXTURE_BUFFER, *texture);
	glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, *buffer);
	glBindTexture(GL_TEXTURE_BUFFER, 0);
	glBindBuffer(GL_TEXTURE_BUFFER, 0);
}

internal void NativeRtGl_UploadBufferTexture(GLuint buffer, GLuint texture, const float *texels, s32 texelCount)
{
	glBindBuffer(GL_TEXTURE_BUFFER, buffer);
	glBufferData(GL_TEXTURE_BUFFER, (GLsizeiptr)texelCount * 16, texels, GL_STREAM_DRAW);
	glBindTexture(GL_TEXTURE_BUFFER, texture);
	glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, buffer);
	glBindBuffer(GL_TEXTURE_BUFFER, 0);
}

internal b32 NativeRtGl_ProgramLinked(ShaderID program)
{
	GLint linked = GL_FALSE;
	glGetProgramiv(program, GL_LINK_STATUS, &linked);
	return linked == GL_TRUE;
}

internal void NativeRtGl_SetSampler(ShaderID program, const char *name, int unit)
{
	const GLint location = glGetUniformLocation(program, name);
	if (location >= 0)
	{
		glUniform1i(location, unit);
	}
}

// Samplers and uniforms of a pass that traces rays (direct or bounce).
internal void NativeRtGl_InitTraceProgram(ShaderID program, struct NativeRtGlTraceLocs *locs)
{
	glUseProgram(program);
	NativeRtGl_SetSampler(program, "u_gbuf", NATIVE_RT_GL_UNIT_GBUFFER);
	NativeRtGl_SetSampler(program, "u_nodes", NATIVE_RT_GL_UNIT_NODES);
	NativeRtGl_SetSampler(program, "u_tris", NATIVE_RT_GL_UNIT_TRIS);
	NativeRtGl_SetSampler(program, "u_normals", NATIVE_RT_GL_UNIT_NORMALS);
	NativeRtGl_SetSampler(program, "u_staticNodes", NATIVE_RT_GL_UNIT_SNODES);
	NativeRtGl_SetSampler(program, "u_staticTris", NATIVE_RT_GL_UNIT_STRIS);
	NativeRtGl_SetSampler(program, "u_tex", NATIVE_RT_GL_UNIT_TEX);
	NativeRtGl_SetSampler(program, "u_staticTex", NATIVE_RT_GL_UNIT_STEX);
	NativeRtGl_SetSampler(program, "u_vram", NATIVE_RT_GL_UNIT_VRAM);
	NativeRtGl_SetSampler(program, "u_sunMap", NATIVE_RT_GL_UNIT_SUNMAP);
	NativeRtGl_SetSampler(program, "u_sunRange", NATIVE_RT_GL_UNIT_RANGE);
	NativeRtGl_SetSampler(program, "u_sunMask", NATIVE_RT_GL_UNIT_MASK);
	locs->dynamicCount = glGetUniformLocation(program, "u_dynamicCount");
	locs->staticCount = glGetUniformLocation(program, "u_staticCount");
	locs->viewToWorld = glGetUniformLocation(program, "u_viewToWorld");
	locs->viewPos = glGetUniformLocation(program, "u_viewPos");
	locs->sunDir = glGetUniformLocation(program, "u_sunDir");
	locs->sunEnabled = glGetUniformLocation(program, "u_sunEnabled");
	locs->sunStatic = glGetUniformLocation(program, "u_sunStatic");
	locs->sunColor = glGetUniformLocation(program, "u_sunColor");
	locs->shadowDepth = glGetUniformLocation(program, "u_shadowDepth");
	locs->shadowSoft = glGetUniformLocation(program, "u_shadowSoft");
	locs->sunRight = glGetUniformLocation(program, "u_sunRight");
	locs->sunUp = glGetUniformLocation(program, "u_sunUp");
	locs->sunPlace = glGetUniformLocation(program, "u_sunPlace");
	locs->sunSpan = glGetUniformLocation(program, "u_sunSpan");
	locs->lightShadows = glGetUniformLocation(program, "u_lightShadows");
	locs->skyColor = glGetUniformLocation(program, "u_skyColor");
	locs->groundColor = glGetUniformLocation(program, "u_groundColor");
	locs->up = glGetUniformLocation(program, "u_up");
	locs->lightCount = glGetUniformLocation(program, "u_lightCount");
	locs->lights = glGetUniformLocation(program, "u_lights");
	locs->frame = glGetUniformLocation(program, "u_frame");
}

internal void NativeRtGl_SetTraceUniforms(const struct NativeRtGlTraceLocs *locs, const struct NativeRtScene *scene, float frame, s32 lightShadows)
{
	glUniform1i(locs->dynamicCount, scene->triCount);
	glUniform1i(locs->staticCount, s_rtGl.staticTriCount);
	glUniformMatrix3fv(locs->viewToWorld, NATIVE_RT_MAX_VIEWPORTS, GL_TRUE, &scene->viewToWorld[0][0]);
	glUniform3fv(locs->viewPos, NATIVE_RT_MAX_VIEWPORTS, &scene->viewPos[0][0]);
	glUniform3fv(locs->sunDir, 1, scene->sunDir);
	glUniform1f(locs->sunEnabled, scene->sunEnabled);
	glUniform1f(locs->sunStatic, scene->sunStatic);
	glUniform3fv(locs->sunColor, 1, scene->sunColor);
	glUniform1f(locs->shadowDepth, scene->shadowDepth);
	glUniform1f(locs->shadowSoft, scene->shadowSoft);
	glUniform3fv(locs->sunRight, 1, scene->sunRight);
	glUniform3fv(locs->sunUp, 1, scene->sunUp);
	glUniform4fv(locs->sunPlace, 1, s_rtGl.sunPlace);
	glUniform4f(locs->sunSpan, s_rtGl.sunSpan[0], s_rtGl.sunSpan[1], s_rtGl.sunMapOn ? 1.0f : 0.0f, s_rtGl.sunMaskOn ? 1.0f : 0.0f);
	glUniform1i(locs->lightShadows, lightShadows);
	glUniform3fv(locs->skyColor, 1, scene->skyColor);
	glUniform3fv(locs->groundColor, 1, scene->groundColor);
	glUniform3fv(locs->up, 1, scene->up);
	glUniform1i(locs->lightCount, scene->lightCount);
	if (scene->lightCount > 0)
	{
		glUniform4fv(locs->lights, scene->lightCount * 3, &scene->lights[0][0]);
	}
	glUniform1f(locs->frame, frame);
}

internal void NativeRtGl_BindTexture(int unit, GLenum target, GLuint texture)
{
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(target, texture);
}

internal b32 NativeRtGl_InitSunMap(void)
{
	GLint maxSize = 0;
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
	// CTR_RT_SUN_MAP: texels a side, 0 = trace every sun ray.
	s_rtGl.sunMapSize = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_SUN_MAP", 4096), 0, 8192) & ~255;
	s_rtGl.sunMapSize = SDL_min(s_rtGl.sunMapSize, maxSize & ~255);

	NativeRtGl_InitTexture2D(&s_rtGl.sunMapTexture, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT);
	NativeRtGl_InitTexture2D(&s_rtGl.sunRangeTexture, GL_RG32F, GL_RG, GL_FLOAT);
	NativeRtGl_InitBufferTexture(&s_rtGl.rectBuffer, &s_rtGl.rectTexture);
	if (!NativeRtGl_InitColorTarget(&s_rtGl.sunMask, GL_R8, GL_RED, GL_UNSIGNED_BYTE))
	{
		return false;
	}

	s_rtGl.sunMapProgram = NativeRenderer_Shader_Compile(s_rtSunMapShader, false);
	s_rtGl.sunRangeProgram = NativeRenderer_Shader_Compile(s_rtSunRangeShader, false);
	s_rtGl.sunMaskProgram = NativeRenderer_Shader_Compile(s_rtSunMaskShader, false);
	if (!NativeRtGl_ProgramLinked(s_rtGl.sunMapProgram) || !NativeRtGl_ProgramLinked(s_rtGl.sunRangeProgram) ||
	    !NativeRtGl_ProgramLinked(s_rtGl.sunMaskProgram))
	{
		return false;
	}

	glUseProgram(s_rtGl.sunMapProgram);
	NativeRtGl_SetSampler(s_rtGl.sunMapProgram, "u_staticTris", NATIVE_RT_GL_UNIT_STRIS);
	NativeRtGl_SetSampler(s_rtGl.sunMapProgram, "u_staticTex", NATIVE_RT_GL_UNIT_STEX);
	NativeRtGl_SetSampler(s_rtGl.sunMapProgram, "u_vram", NATIVE_RT_GL_UNIT_VRAM);
	s_rtGl.sunMapRightLoc = glGetUniformLocation(s_rtGl.sunMapProgram, "u_sunRight");
	s_rtGl.sunMapUpLoc = glGetUniformLocation(s_rtGl.sunMapProgram, "u_sunUp");
	s_rtGl.sunMapDirLoc = glGetUniformLocation(s_rtGl.sunMapProgram, "u_sunDir");
	s_rtGl.sunMapPlaceLoc = glGetUniformLocation(s_rtGl.sunMapProgram, "u_sunPlace");
	s_rtGl.sunMapSpanLoc = glGetUniformLocation(s_rtGl.sunMapProgram, "u_sunSpan");
	glUseProgram(s_rtGl.sunRangeProgram);
	NativeRtGl_SetSampler(s_rtGl.sunRangeProgram, "u_sunMap", NATIVE_RT_GL_UNIT_SUNMAP);
	NativeRtGl_SetSampler(s_rtGl.sunRangeProgram, "u_sunRange", NATIVE_RT_GL_UNIT_RANGE);
	s_rtGl.sunRangeLevelLoc = glGetUniformLocation(s_rtGl.sunRangeProgram, "u_level");
	s_rtGl.sunRangeSpanLoc = glGetUniformLocation(s_rtGl.sunRangeProgram, "u_sunSpan");
	glUseProgram(s_rtGl.sunMaskProgram);
	NativeRtGl_SetSampler(s_rtGl.sunMaskProgram, "u_rects", NATIVE_RT_GL_UNIT_RECTS);
	s_rtGl.sunMaskPlaceLoc = glGetUniformLocation(s_rtGl.sunMaskProgram, "u_place");
	s_rtGl.sunMaskGrowLoc = glGetUniformLocation(s_rtGl.sunMaskProgram, "u_grow");
	glUseProgram(0);
	return true;
}

// The sun map's textures take some 70 MB: only once a level needs them.
internal b32 NativeRtGl_AllocateSunMap(void)
{
	if (s_rtGl.sunMapAllocated)
	{
		return true;
	}
	const s32 size = s_rtGl.sunMapSize;
	NativeRtGl_SizeTexture(s_rtGl.sunMapTexture, size, size, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT);
	NativeRtGl_SizeTexture(s_rtGl.sunMask.texture, size / 4, size / 4, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
	glBindTexture(GL_TEXTURE_2D, s_rtGl.sunRangeTexture);
	for (int level = 0; level < NATIVE_RT_GL_SUN_RANGE_LEVELS; level++)
	{
		glTexImage2D(GL_TEXTURE_2D, level, GL_RG32F, size >> (3 + level), size >> (3 + level), 0, GL_RG, GL_FLOAT, NULL);
	}
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, NATIVE_RT_GL_SUN_RANGE_LEVELS - 1);
	glBindTexture(GL_TEXTURE_2D, 0);

	glGenFramebuffers(1, &s_rtGl.sunMapFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.sunMapFramebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, s_rtGl.sunMapTexture, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	b32 ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glGenFramebuffers(1, &s_rtGl.sunRangeFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.sunRangeFramebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_rtGl.sunRangeTexture, 0);
	ok = ok && (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
	if (!ok)
	{
		Platform_LogWarn("[Special Nights] RT: this GPU cannot draw the sun map, tracing every sun ray\n");
		s_rtGl.sunMapSize = 0;
		return false;
	}
	s_rtGl.sunMapAllocated = true;
	return true;
}

// Lays the map out over the level mesh.
internal void NativeRtGl_PlaceSunMap(const struct NativeRtScene *scene)
{
	const float *const axes[3] = {scene->sunRight, scene->sunUp, scene->sunDir};
	float low[3] = {1e30f, 1e30f, 1e30f};
	float high[3] = {-1e30f, -1e30f, -1e30f};
	for (s32 i = 0; i < scene->staticTriCount; i++)
	{
		const float *t = &scene->staticTriTexels[i * NATIVE_RT_TRI_TEXELS * 4];
		for (int a = 0; a < 3; a++)
		{
			const float *axis = axes[a];
			const float p0 = t[0] * axis[0] + t[1] * axis[1] + t[2] * axis[2];
			const float p1 = p0 + t[4] * axis[0] + t[5] * axis[1] + t[6] * axis[2];
			const float p2 = p0 + t[8] * axis[0] + t[9] * axis[1] + t[10] * axis[2];
			low[a] = SDL_min(low[a], SDL_min(p0, SDL_min(p1, p2)));
			high[a] = SDL_max(high[a], SDL_max(p0, SDL_max(p1, p2)));
		}
	}
	const float width = SDL_max(high[0] - low[0], SDL_max(high[1] - low[1], 1.0f));
	const float texel = width / (float)(s_rtGl.sunMapSize - 16);
	s_rtGl.sunPlace[0] = (low[0] + high[0]) * 0.5f - texel * (float)s_rtGl.sunMapSize * 0.5f;
	s_rtGl.sunPlace[1] = (low[1] + high[1]) * 0.5f - texel * (float)s_rtGl.sunMapSize * 0.5f;
	s_rtGl.sunPlace[2] = texel;
	s_rtGl.sunPlace[3] = 1.0f / texel;
	s_rtGl.sunSpan[0] = high[2] + 8.0f;
	s_rtGl.sunSpan[1] = high[2] - low[2] + 16.0f;
}

internal void NativeRtGl_DrawSunMap(const struct NativeRtScene *scene)
{
	const s32 size = s_rtGl.sunMapSize;
	NativeRtGl_PlaceSunMap(scene);

	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.sunMapFramebuffer);
	glViewport(0, 0, size, size);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS);
	glDepthMask(GL_TRUE);
	glClearDepth(1.0);
	glClear(GL_DEPTH_BUFFER_BIT);
	glUseProgram(s_rtGl.sunMapProgram);
	glUniform3fv(s_rtGl.sunMapRightLoc, 1, scene->sunRight);
	glUniform3fv(s_rtGl.sunMapUpLoc, 1, scene->sunUp);
	glUniform3fv(s_rtGl.sunMapDirLoc, 1, scene->sunDir);
	glUniform4fv(s_rtGl.sunMapPlaceLoc, 1, s_rtGl.sunPlace);
	glUniform4f(s_rtGl.sunMapSpanLoc, s_rtGl.sunSpan[0], s_rtGl.sunSpan[1], (float)size, 0.0f);
	glDrawArrays(GL_TRIANGLES, 0, s_rtGl.staticTriCount * 3);
	glDisable(GL_DEPTH_TEST);

	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.sunRangeFramebuffer);
	glUseProgram(s_rtGl.sunRangeProgram);
	glUniform2fv(s_rtGl.sunRangeSpanLoc, 1, s_rtGl.sunSpan);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_SUNMAP, GL_TEXTURE_2D, s_rtGl.sunMapTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_RANGE, GL_TEXTURE_2D, s_rtGl.sunRangeTexture);
	for (int level = 0; level < NATIVE_RT_GL_SUN_RANGE_LEVELS; level++)
	{
		// Each level is made from the one before: that is all the shader sees, as level 0.
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, SDL_max(level - 1, 0));
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, SDL_max(level - 1, 0));
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_rtGl.sunRangeTexture, level);
		glViewport(0, 0, size >> (3 + level), size >> (3 + level));
		glUniform1i(s_rtGl.sunRangeLevelLoc, level);
		if (level == 0)
		{
			NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_RANGE, GL_TEXTURE_2D, 0);
		}
		glDrawArrays(GL_TRIANGLES, 0, 3);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_RANGE, GL_TEXTURE_2D, s_rtGl.sunRangeTexture);
	}
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, NATIVE_RT_GL_SUN_RANGE_LEVELS - 1);

	s_rtGl.sunMapVersion = s_rtGl.staticVersion;
	memcpy(s_rtGl.sunMapDir, scene->sunDir, sizeof(s_rtGl.sunMapDir));
}

// The sun map when something about it changed, and this frame's casters on it.
internal void NativeRtGl_UpdateSunMap(const struct NativeRtScene *scene)
{
	s_rtGl.sunMapOn = s_rtGl.sunMaskOn = false;
	if ((s_rtGl.sunMapSize == 0) || (scene->sunEnabled <= 0.5f) || (scene->sunStatic <= 0.5f) || (s_rtGl.staticTriCount == 0) || !NativeRtGl_AllocateSunMap())
	{
		return;
	}
	// A few times more in a level's first seconds: see-through textures may load late.
	s_rtGl.sunMapAge = (s_rtGl.sunMapVersion == s_rtGl.staticVersion) ? s_rtGl.sunMapAge + 1u : 0u;
	const u32 age = s_rtGl.sunMapAge;
	if ((s_rtGl.sunMapVersion != s_rtGl.staticVersion) || (age == 15u) || (age == 90u) || (age == 450u) ||
	    (memcmp(s_rtGl.sunMapDir, scene->sunDir, sizeof(s_rtGl.sunMapDir)) != 0))
	{
		NativeRtGl_DrawSunMap(scene);
	}
	s_rtGl.sunMapOn = true;

	if ((scene->triCount > 0) && (scene->casterRects != NULL))
	{
		const s32 size = s_rtGl.sunMapSize / 4;
		const GLfloat none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
		NativeRtGl_UploadBufferTexture(s_rtGl.rectBuffer, s_rtGl.rectTexture, scene->casterRects, scene->casterRectCount);
		glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.sunMask.framebuffer);
		glViewport(0, 0, size, size);
		glClearBufferfv(GL_COLOR, 0, none);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_RECTS, GL_TEXTURE_BUFFER, s_rtGl.rectTexture);
		glUseProgram(s_rtGl.sunMaskProgram);
		glUniform4f(s_rtGl.sunMaskPlaceLoc, s_rtGl.sunPlace[0], s_rtGl.sunPlace[1], 2.0f / (s_rtGl.sunPlace[2] * (float)s_rtGl.sunMapSize), 0.0f);
		// A texel to be safe, and the soft edge of the shadow of something high up.
		glUniform1f(s_rtGl.sunMaskGrowLoc, s_rtGl.sunPlace[2] * 4.0f + scene->shadowSoft * 1500.0f);
		glDrawArrays(GL_TRIANGLES, 0, scene->casterRectCount * 6);
		s_rtGl.sunMaskOn = true;
	}
}

//--------------------------------------------------------------------------------------------
// GPU times

internal void NativeRtGl_InitTimers(s32 major, s32 minor)
{
	s_rtGl.timer = -1;
	if (!((major > 3) || ((major == 3) && (minor >= 3))) && !SDL_GL_ExtensionSupported("GL_ARB_timer_query"))
	{
		return;
	}
	s_rtGl.queryCounter = (NativeRtGlQueryCounter)SDL_GL_GetProcAddress("glQueryCounter");
	s_rtGl.getQueryObjectui64v = (NativeRtGlGetQueryObjectui64v)SDL_GL_GetProcAddress("glGetQueryObjectui64v");
	if ((s_rtGl.queryCounter == NULL) || (s_rtGl.getQueryObjectui64v == NULL))
	{
		s_rtGl.queryCounter = NULL;
		return;
	}
	for (int i = 0; i < NATIVE_RT_GL_TIMER_FRAMES; i++)
	{
		glGenQueries(NATIVE_RT_GL_MOMENT_COUNT, s_rtGl.timers[i].queries);
	}
}

internal void NativeRtGl_Moment(enum NativeRtGlMoment moment)
{
	if (s_rtGl.timer >= 0)
	{
		s_rtGl.queryCounter(s_rtGl.timers[s_rtGl.timer].queries[moment], NATIVE_RT_GL_TIMESTAMP);
	}
}

// Takes in the frames the GPU is done with, without waiting for it, and finds a
// free timer for this one.
internal void NativeRtGl_StartTimer(void)
{
	s_rtGl.timer = -1;
	if (s_rtGl.queryCounter == NULL)
	{
		return;
	}
	for (int i = 0; i < NATIVE_RT_GL_TIMER_FRAMES; i++)
	{
		struct NativeRtGlTimer *timer = &s_rtGl.timers[i];
		if (timer->pending)
		{
			GLint done = 0;
			glGetQueryObjectiv(timer->queries[NATIVE_RT_GL_MOMENT_END], GL_QUERY_RESULT_AVAILABLE, &done);
			if (!done)
			{
				continue;
			}
			GLuint64 at[NATIVE_RT_GL_MOMENT_COUNT];
			float parts[NATIVE_RT_GL_MOMENT_COUNT - 1];
			for (int k = 0; k < NATIVE_RT_GL_MOMENT_COUNT; k++)
			{
				s_rtGl.getQueryObjectui64v(timer->queries[k], GL_QUERY_RESULT, &at[k]);
			}
			for (int k = 0; k < NATIVE_RT_GL_MOMENT_COUNT - 1; k++)
			{
				parts[k] = (at[k + 1] > at[k]) ? (float)((f64)(at[k + 1] - at[k]) * 1e-6) : 0.0f;
			}
			NativeRt_ReportGpuTimes(parts);
			timer->pending = false;
		}
		s_rtGl.timer = i;
	}
	NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_START);
}

// After the last draw of the frame.
internal void NativeRtGl_EndFrame(void)
{
	if ((s_rtGl.timer >= 0) && s_rtGl.frameTimed)
	{
		NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_END);
		s_rtGl.timers[s_rtGl.timer].pending = true;
	}
	s_rtGl.timer = -1;
	s_rtGl.frameTimed = false;
}

internal void NativeRtGl_Init(void)
{
	GLint major = 0;
	GLint minor = 0;
	glGetIntegerv(GL_MAJOR_VERSION, &major);
	glGetIntegerv(GL_MINOR_VERSION, &minor);

	b32 ok = ((major > 3) || ((major == 3) && (minor >= 1))) && (glTexBuffer != NULL) && (glColorMaski != NULL) && (glDisablei != NULL) &&
	         (glClearBufferfv != NULL) && (glBindFragDataLocation != NULL) && (glDrawBuffers != NULL);
	if (!ok)
	{
		NativeRt_SetRendererReady(0);
		return;
	}

	glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &s_rtGl.maxBufferTexels);

	// Per-vertex RT attribute beside each GrVertex buffer.
	void *zeros = SDL_calloc(MAX_VERTEX_BUFFER_SIZE, sizeof(float) * 4);
	glGenBuffers(MAX_NUM_VERTEX_BUFFERS, s_rtGl.rtVertexBuffer);
	for (int i = 0; i < MAX_NUM_VERTEX_BUFFERS; i++)
	{
		glBindVertexArray(s_glVertexArray[i]);
		glBindBuffer(GL_ARRAY_BUFFER, s_rtGl.rtVertexBuffer[i]);
		glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 4 * MAX_VERTEX_BUFFER_SIZE, zeros, GL_DYNAMIC_DRAW);
		glEnableVertexAttribArray(a_rt);
		glVertexAttribPointer(a_rt, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 4, NULL);
	}
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	SDL_free(zeros);

	NativeRtGl_InitTexture2D(&s_rtGl.gbufferTexture, GL_RGBA32F, GL_RGBA, GL_FLOAT);
	NativeRtGl_InitTexture2D(&s_rtGl.overlayTexture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.direct, GL_RGBA16F, GL_RGBA, GL_FLOAT);
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.gi[0], GL_RGBA16F, GL_RGBA, GL_FLOAT);
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.gi[1], GL_RGBA16F, GL_RGBA, GL_FLOAT);
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.composite, GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE);
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.directSoft, GL_RGBA16F, GL_RGBA, GL_FLOAT);
	if (ok)
	{
		// The tracing passes write light and geometry together.
		s_rtGl.directTraceFramebuffer = NativeRtGl_InitTraceTarget(s_rtGl.direct.texture, &s_rtGl.directGeoTexture, NULL);
		ok = s_rtGl.directTraceFramebuffer != 0;
		for (int i = 0; i < 2; i++)
		{
			s_rtGl.giTraceFramebuffer[i] = NativeRtGl_InitTraceTarget(s_rtGl.gi[0].texture, &s_rtGl.giGeoTexture[i], &s_rtGl.giLastTexture[i]);
			ok = ok && (s_rtGl.giTraceFramebuffer[i] != 0);
		}
	}
	s_rtGl.directW = s_rtGl.directH = 1;
	s_rtGl.giW = s_rtGl.giH = 1;
	s_rtGl.compositeW = s_rtGl.compositeH = 1;
	s_rtGl.gbufferW = s_rtGl.gbufferH = 1;

	NativeRtGl_InitBufferTexture(&s_rtGl.nodeBuffer, &s_rtGl.nodeTexture);
	NativeRtGl_InitBufferTexture(&s_rtGl.triBuffer, &s_rtGl.triTexture);
	NativeRtGl_InitBufferTexture(&s_rtGl.normalBuffer, &s_rtGl.normalTexture);
	NativeRtGl_InitBufferTexture(&s_rtGl.staticNodeBuffer, &s_rtGl.staticNodeTexture);
	NativeRtGl_InitBufferTexture(&s_rtGl.staticTriBuffer, &s_rtGl.staticTriTexture);
	NativeRtGl_InitBufferTexture(&s_rtGl.texBuffer, &s_rtGl.texTexture);
	NativeRtGl_InitBufferTexture(&s_rtGl.staticTexBuffer, &s_rtGl.staticTexTexture);
	s_rtGl.staticVersion = 0xffffffffu;
	glGenVertexArrays(1, &s_rtGl.emptyVertexArray);

	ok = ok && NativeRtGl_InitSunMap();
	NativeRtGl_InitTimers(major, minor);
	s_rtGl.directProgram = NativeRenderer_Shader_Compile(s_rtDirectShader, false);
	s_rtGl.softenProgram = NativeRenderer_Shader_Compile(s_rtSoftenShader, false);
	s_rtGl.giProgram = NativeRenderer_Shader_Compile(s_rtGiShader, false);
	s_rtGl.atrousProgram = NativeRenderer_Shader_Compile(s_rtAtrousShader, false);
	s_rtGl.compositeProgram = NativeRenderer_Shader_Compile(s_rtCompositeShader, false);
	ok = ok && NativeRtGl_ProgramLinked(s_rtGl.directProgram) && NativeRtGl_ProgramLinked(s_rtGl.softenProgram) && NativeRtGl_ProgramLinked(s_rtGl.giProgram) &&
	     NativeRtGl_ProgramLinked(s_rtGl.atrousProgram) && NativeRtGl_ProgramLinked(s_rtGl.compositeProgram);

	if (ok)
	{
		NativeRtGl_InitTraceProgram(s_rtGl.directProgram, &s_rtGl.directLocs);
		s_rtGl.sunRaysLoc = glGetUniformLocation(s_rtGl.directProgram, "u_sunRays");

		glUseProgram(s_rtGl.softenProgram);
		NativeRtGl_SetSampler(s_rtGl.softenProgram, "u_src", NATIVE_RT_GL_UNIT_DIRECT);
		NativeRtGl_SetSampler(s_rtGl.softenProgram, "u_geo", NATIVE_RT_GL_UNIT_GEO);

		NativeRtGl_InitTraceProgram(s_rtGl.giProgram, &s_rtGl.giLocs);
		s_rtGl.giRaysLoc = glGetUniformLocation(s_rtGl.giProgram, "u_giRays");
		s_rtGl.giBouncesLoc = glGetUniformLocation(s_rtGl.giProgram, "u_giBounces");
		s_rtGl.giRangeLoc = glGetUniformLocation(s_rtGl.giProgram, "u_giRange");
		s_rtGl.giStrengthLoc = glGetUniformLocation(s_rtGl.giProgram, "u_giStrength");
		s_rtGl.giSaturationLoc = glGetUniformLocation(s_rtGl.giProgram, "u_giSaturation");
		s_rtGl.giGlowGainLoc = glGetUniformLocation(s_rtGl.giProgram, "u_glowGain");
		NativeRtGl_SetSampler(s_rtGl.giProgram, "u_lastLight", NATIVE_RT_GL_UNIT_LAST);
		NativeRtGl_SetSampler(s_rtGl.giProgram, "u_lastGeo", NATIVE_RT_GL_UNIT_LASTGEO);
		s_rtGl.giLastWorldToViewLoc = glGetUniformLocation(s_rtGl.giProgram, "u_lastWorldToView");
		s_rtGl.giLastViewPosLoc = glGetUniformLocation(s_rtGl.giProgram, "u_lastViewPos");
		s_rtGl.giLastScreenLoc = glGetUniformLocation(s_rtGl.giProgram, "u_lastScreen");
		s_rtGl.giMemoryLoc = glGetUniformLocation(s_rtGl.giProgram, "u_memory");
		s_rtGl.giStirCountLoc = glGetUniformLocation(s_rtGl.giProgram, "u_stirCount");
		s_rtGl.giStirsLoc = glGetUniformLocation(s_rtGl.giProgram, "u_stirs");
		s_rtGl.giStirAmountLoc = glGetUniformLocation(s_rtGl.giProgram, "u_stirAmount");

		glUseProgram(s_rtGl.atrousProgram);
		NativeRtGl_SetSampler(s_rtGl.atrousProgram, "u_src", NATIVE_RT_GL_UNIT_GI);
		NativeRtGl_SetSampler(s_rtGl.atrousProgram, "u_geo", NATIVE_RT_GL_UNIT_GEO);
		s_rtGl.atrousStepLoc = glGetUniformLocation(s_rtGl.atrousProgram, "u_step");

		glUseProgram(s_rtGl.compositeProgram);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_color", NATIVE_RT_GL_UNIT_COLOR);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_gbuf", NATIVE_RT_GL_UNIT_GBUFFER);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_overlay", NATIVE_RT_GL_UNIT_OVERLAY);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_direct", NATIVE_RT_GL_UNIT_DIRECT);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_gi", NATIVE_RT_GL_UNIT_GI);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_normals", NATIVE_RT_GL_UNIT_NORMALS);
		s_rtGl.compositeDirectSizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_directSize");
		s_rtGl.compositeGiSizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_giSize");
		s_rtGl.compositeTargetSizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_targetSize");
		s_rtGl.compositePs1PixelLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_ps1Pixel");
		s_rtGl.compositeViewLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_view");
		s_rtGl.compositeWideLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_wide");
		s_rtGl.compositeQuantizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_quantize");
		s_rtGl.compositeExposureLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_exposure");
		s_rtGl.compositeGlowFloorLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_glowFloor");
		s_rtGl.compositeAmbientFloorLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_ambientFloor");
		s_rtGl.compositeFallbackDirectLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_fallbackDirect");
		s_rtGl.compositeFallbackIndirectLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_fallbackIndirect");
		glUseProgram(0);
		s_previousShader = (ShaderID)-1;
	}

	// In place of what the quality and bounce settings ask for (0, or -1 for the
	// filter: as they do): CTR_RT_SUN_RAYS shadow rays per pixel towards the sun
	// (soft edges), CTR_RT_GI_RAYS bounce rays per bounce pixel, CTR_RT_GI_BOUNCES
	// surfaces per ray, CTR_RT_GI_DIV how much coarser the bounce pass runs than the
	// direct pass, CTR_RT_GI_FILTER smoothing passes, CTR_RT_DIV how much coarser the
	// direct pass runs than the picture.
	s_rtGl.sunRays = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_SUN_RAYS", 0), 0, 32);
	s_rtGl.giRays = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_RAYS", 0), 0, 64);
	s_rtGl.giBounces = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_BOUNCES", 0), 0, 16);
	s_rtGl.giDivisor = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_DIV", 0), 0, 8);
	s_rtGl.giFilterPasses = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_FILTER", -1), -1, 6);
	s_rtGl.resolutionDivisor = NativeRtGl_EnvInt("CTR_RT_DIV", 0);
	s_rtGl.giStrength = NativeRtGl_EnvFloat("CTR_RT_GI", 1.25f);
	s_rtGl.giSaturation = NativeRtGl_EnvFloat("CTR_RT_GI_SATURATION", 1.5f);
	s_rtGl.exposure = NativeRtGl_EnvFloat("CTR_RT_EXPOSURE", 1.0f);
	s_rtGl.glowFloor = NativeRtGl_EnvFloat("CTR_RT_GLOW", 1.3f);
	s_rtGl.quantize = NativeRtGl_EnvFloat("CTR_RT_QUANTIZE", 1.0f);

	s_rtGl.ready = ok;
	NativeRt_SetRendererReady(ok);
	Platform_LogWarn("[Special Nights] RT renderer %s (GL %d.%d, buffer texture limit %d)\n", ok ? "ready" : "unavailable", major, minor,
	                 s_rtGl.maxBufferTexels);
}

internal void NativeRtGl_Detach(void)
{
	if (!s_rtGl.attached)
	{
		return;
	}
	const GLenum one = GL_COLOR_ATTACHMENT0;
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, 0, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, 0, 0);
	glDrawBuffers(1, &one);
	s_rtGl.attached = false;
	s_rtGl.gbufferWrite = -1;
	s_rtGl.overlayWrite = -1;
}

// NOTE: Runs right after the main target is bound at the start of a frame.
internal void NativeRtGl_BeginFrame(void)
{
	s_rtGl.frameHasGbuffer = false;
	if (!s_rtGl.ready)
	{
		return;
	}

	NativeRtGl_StartTimer();
	s_rtGl.giRemembers = s_rtGl.giRemembers && NativeRt_IsEnabled();
	if (!NativeRt_IsEnabled())
	{
		NativeRtGl_Detach();
		return;
	}

	if ((s_rtGl.gbufferW != s_mainRenderTarget.width) || (s_rtGl.gbufferH != s_mainRenderTarget.height))
	{
		s_rtGl.gbufferW = s_mainRenderTarget.width;
		s_rtGl.gbufferH = s_mainRenderTarget.height;
		NativeRtGl_SizeTexture(s_rtGl.gbufferTexture, s_rtGl.gbufferW, s_rtGl.gbufferH, GL_RGBA32F, GL_RGBA, GL_FLOAT);
		NativeRtGl_SizeTexture(s_rtGl.overlayTexture, s_rtGl.gbufferW, s_rtGl.gbufferH, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
	}

	if (!s_rtGl.attached)
	{
		const GLenum all[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, s_rtGl.gbufferTexture, 0);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, s_rtGl.overlayTexture, 0);
		glDrawBuffers(3, all);
		s_rtGl.attached = true;
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		{
			NativeRtGl_Detach();
			s_rtGl.ready = false;
			NativeRt_SetRendererReady(0);
			return;
		}
	}

	// Attachment 1 is never blended; 2 is blended like the picture. Both are only
	// written by PSX draws (NativeRenderer_RtSetWrites).
	glDisablei(GL_BLEND, 1);
	NativeRenderer_SetScissorState(0);
	const GLfloat zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	for (GLuint buffer = 1; buffer <= 2; buffer++)
	{
		glColorMaski(buffer, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glClearBufferfv(GL_COLOR, (GLint)buffer, zero);
		glColorMaski(buffer, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	}
	s_rtGl.gbufferWrite = 0;
	s_rtGl.overlayWrite = 0;
	s_rtGl.frameHasGbuffer = true;
}

internal void NativeRtGl_AfterBlendEnable(void)
{
	if (s_rtGl.attached)
	{
		glDisablei(GL_BLEND, 1);
	}
}

internal void NativeRtGl_SetWriteMask(GLuint buffer, s32 *state, s32 write)
{
	if (*state != write)
	{
		const GLboolean mask = write ? GL_TRUE : GL_FALSE;
		glColorMaski(buffer, mask, mask, mask, mask);
		*state = write;
	}
}

void NativeRenderer_RtSetWrites(int gbuffer, int overlay)
{
	if (s_rtGl.attached)
	{
		NativeRtGl_SetWriteMask(1, &s_rtGl.gbufferWrite, gbuffer ? 1 : 0);
		NativeRtGl_SetWriteMask(2, &s_rtGl.overlayWrite, overlay ? 1 : 0);
	}
}

void NativeRenderer_UpdateRtVertexBuffer(const float *rtVertices, int count)
{
	if (!s_rtGl.ready || (s_boundVertexBuffer < 0) || (count <= 0))
	{
		return;
	}
	if ((u32)count > MAX_VERTEX_BUFFER_SIZE)
	{
		count = MAX_VERTEX_BUFFER_SIZE;
	}
	glBindBuffer(GL_ARRAY_BUFFER, s_rtGl.rtVertexBuffer[s_boundVertexBuffer]);
	glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)count * sizeof(float) * 4, rtVertices);
	glBindBuffer(GL_ARRAY_BUFFER, s_glVertexBuffer[s_boundVertexBuffer]);
}

// NOTE: Returns what to store and present: the RT composite when this frame
// was lit, or NULL for the main target as it is.
internal b32 NativeRtGl_Near(const float *a, const float *b, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (fabsf(a[i] - b[i]) > 0.02f)
		{
			return false;
		}
	}
	return true;
}

// Forgets the bounce light of the frames before once it was found under another
// light or in another level.
internal void NativeRtGl_CheckMemory(const struct NativeRtScene *scene, s32 bounces)
{
	const struct NativeRtGlConditions *then = &s_rtGl.giConditions;
	if (s_rtGl.giRemembers && (then->staticVersion == s_rtGl.staticVersion) && (then->bounces == bounces) && (then->sunEnabled == scene->sunEnabled) &&
	    (then->night == scene->night) && NativeRtGl_Near(then->sunDir, scene->sunDir, 3) && NativeRtGl_Near(then->sunColor, scene->sunColor, 3) &&
	    NativeRtGl_Near(then->skyColor, scene->skyColor, 3) && NativeRtGl_Near(then->groundColor, scene->groundColor, 3) &&
	    NativeRtGl_Near(&then->bounceStrength, &scene->bounceStrength, 1))
	{
		return;
	}
	struct NativeRtGlConditions *now = &s_rtGl.giConditions;
	now->staticVersion = s_rtGl.staticVersion;
	now->bounces = bounces;
	now->sunEnabled = scene->sunEnabled;
	now->night = scene->night;
	memcpy(now->sunDir, scene->sunDir, sizeof(now->sunDir));
	memcpy(now->sunColor, scene->sunColor, sizeof(now->sunColor));
	memcpy(now->skyColor, scene->skyColor, sizeof(now->skyColor));
	memcpy(now->groundColor, scene->groundColor, sizeof(now->groundColor));
	now->bounceStrength = scene->bounceStrength;
	s_rtGl.giRemembers = false;
}

// Where everything was in this frame, for the next one to find its light again.
internal void NativeRtGl_Remember(const struct NativeRtScene *scene)
{
	const float width = (float)s_mainLayout.displayW + 2.0f * (float)s_mainLayout.sideExtension;
	const float height = (float)s_mainLayout.displayH;
	memcpy(s_rtGl.lastWorldToView, scene->worldToView, sizeof(s_rtGl.lastWorldToView));
	memcpy(s_rtGl.lastViewPos, scene->viewPos, sizeof(s_rtGl.lastViewPos));
	for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
	{
		const float *screen = scene->screen[v];
		s_rtGl.lastScreen[v][0] = (screen[0] + (float)s_mainLayout.sideExtension) / width;
		s_rtGl.lastScreen[v][1] = 1.0f - screen[1] / height;
		s_rtGl.lastScreen[v][2] = screen[2] / width;
		s_rtGl.lastScreen[v][3] = -screen[3] / height;
	}
	s_rtGl.giWrite ^= 1;
	s_rtGl.giRemembers = true;
}

internal const struct NativeRenderTarget *NativeRtGl_Composite(void)
{
	if (!s_rtGl.ready || !s_rtGl.attached || !s_rtGl.frameHasGbuffer)
	{
		return NULL;
	}

	struct NativeRtScene scene;
	if (!NativeRt_BuildScene(&scene))
	{
		return NULL;
	}

	const s32 triTexels = NATIVE_RT_TRI_TEXELS;
	if ((scene.nodeCount * 2 > s_rtGl.maxBufferTexels) || (scene.triCount * triTexels > s_rtGl.maxBufferTexels) ||
	    (scene.normalCount > s_rtGl.maxBufferTexels) || (scene.staticNodeCount * 2 > s_rtGl.maxBufferTexels) ||
	    (scene.staticTriCount * triTexels > s_rtGl.maxBufferTexels) || (scene.texCount * 2 > s_rtGl.maxBufferTexels) ||
	    (scene.staticTexCount * 2 > s_rtGl.maxBufferTexels))
	{
		return NULL;
	}

	if (scene.staticVersion != s_rtGl.staticVersion)
	{
		s_rtGl.staticVersion = scene.staticVersion;
		s_rtGl.staticNodeCount = (scene.staticNodeTexels != NULL) ? scene.staticNodeCount : 0;
		s_rtGl.staticTriCount = (scene.staticTriTexels != NULL) ? scene.staticTriCount : 0;
		if (s_rtGl.staticTriCount > 0)
		{
			NativeRtGl_UploadBufferTexture(s_rtGl.staticNodeBuffer, s_rtGl.staticNodeTexture, scene.staticNodeTexels, s_rtGl.staticNodeCount * 2);
			NativeRtGl_UploadBufferTexture(s_rtGl.staticTriBuffer, s_rtGl.staticTriTexture, scene.staticTriTexels, s_rtGl.staticTriCount * triTexels);
		}
		if ((scene.staticTexTexels != NULL) && (scene.staticTexCount > 0))
		{
			NativeRtGl_UploadBufferTexture(s_rtGl.staticTexBuffer, s_rtGl.staticTexTexture, scene.staticTexTexels, scene.staticTexCount * 2);
		}
	}

	if (scene.triCount > 0)
	{
		NativeRtGl_UploadBufferTexture(s_rtGl.nodeBuffer, s_rtGl.nodeTexture, scene.nodeTexels, scene.nodeCount * 2);
		NativeRtGl_UploadBufferTexture(s_rtGl.triBuffer, s_rtGl.triTexture, scene.triTexels, scene.triCount * triTexels);
	}
	if (scene.texCount > 0)
	{
		NativeRtGl_UploadBufferTexture(s_rtGl.texBuffer, s_rtGl.texTexture, scene.texTexels, scene.texCount * 2);
	}
	NativeRtGl_UploadBufferTexture(s_rtGl.normalBuffer, s_rtGl.normalTexture, scene.normalTexels, scene.normalCount);

	const struct NativeRtQualityStep *quality = NativeRt_QualityStep();
	const s32 targetW = s_mainRenderTarget.width;
	const s32 targetH = s_mainRenderTarget.height;
	const float shrink = (s_rtGl.resolutionDivisor > 0) ? (float)s_rtGl.resolutionDivisor : SDL_max(1.0f, (float)s_mainLayout.scale / quality->density);
	const s32 giDivisor = (s_rtGl.giDivisor > 0) ? s_rtGl.giDivisor : quality->giDivisor;
	const s32 directW = SDL_max(1, (s32)ceilf((float)targetW / shrink - 0.01f));
	const s32 directH = SDL_max(1, (s32)ceilf((float)targetH / shrink - 0.01f));
	const s32 giW = SDL_max(1, (directW + giDivisor - 1) / giDivisor);
	const s32 giH = SDL_max(1, (directH + giDivisor - 1) / giDivisor);
	if ((s_rtGl.directW != directW) || (s_rtGl.directH != directH))
	{
		NativeRtGl_SizeTexture(s_rtGl.direct.texture, directW, directH, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		NativeRtGl_SizeTexture(s_rtGl.directSoft.texture, directW, directH, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		NativeRtGl_SizeTexture(s_rtGl.directGeoTexture, directW, directH, GL_RGBA32F, GL_RGBA, GL_FLOAT);
		s_rtGl.directW = directW;
		s_rtGl.directH = directH;
	}
	if ((s_rtGl.giW != giW) || (s_rtGl.giH != giH))
	{
		NativeRtGl_SizeTexture(s_rtGl.gi[0].texture, giW, giH, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		NativeRtGl_SizeTexture(s_rtGl.gi[1].texture, giW, giH, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		for (int i = 0; i < 2; i++)
		{
			NativeRtGl_SizeTexture(s_rtGl.giGeoTexture[i], giW, giH, GL_RGBA32F, GL_RGBA, GL_FLOAT);
			NativeRtGl_SizeTexture(s_rtGl.giLastTexture[i], giW, giH, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		}
		s_rtGl.giRemembers = false;
		s_rtGl.giW = giW;
		s_rtGl.giH = giH;
	}
	NativeRtGl_ResizeTexture(s_rtGl.composite.texture, &s_rtGl.compositeW, &s_rtGl.compositeH, targetW, targetH, GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE);

	NativeRenderer_SetBlendMode(BM_NONE);
	glDisable(GL_STENCIL_TEST);
	glBindVertexArray(s_rtGl.emptyVertexArray);

	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GBUFFER, GL_TEXTURE_2D, s_rtGl.gbufferTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_NODES, GL_TEXTURE_BUFFER, s_rtGl.nodeTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_TRIS, GL_TEXTURE_BUFFER, s_rtGl.triTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_NORMALS, GL_TEXTURE_BUFFER, s_rtGl.normalTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_OVERLAY, GL_TEXTURE_2D, s_rtGl.overlayTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_COLOR, GL_TEXTURE_2D, s_mainRenderTarget.texture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_SNODES, GL_TEXTURE_BUFFER, s_rtGl.staticNodeTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_STRIS, GL_TEXTURE_BUFFER, s_rtGl.staticTriTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_TEX, GL_TEXTURE_BUFFER, s_rtGl.texTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_STEX, GL_TEXTURE_BUFFER, s_rtGl.staticTexTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_VRAM, GL_TEXTURE_2D, NativeRenderer_GetVRAMTexture());
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_DIRECT, GL_TEXTURE_2D, 0);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GI, GL_TEXTURE_2D, 0);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GEO, GL_TEXTURE_2D, 0);

	const float frame = (float)(s_rtGl.frameIndex++ & 1023u);
	const b32 night = scene.night > 0.5f;

	NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_PICTURE);
	NativeRtGl_UpdateSunMap(&scene);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_SUNMAP, GL_TEXTURE_2D, s_rtGl.sunMapTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_RANGE, GL_TEXTURE_2D, s_rtGl.sunRangeTexture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_MASK, GL_TEXTURE_2D, s_rtGl.sunMask.texture);

	// The write mask of draw buffer 1 is global state the G-buffer toggles.
	glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	// Direct light, then its shadows' edges.
	const b32 soft = scene.shadowSoft > 0.0f;
	// Only the second pass needs to know where each pixel's surface is.
	glBindFramebuffer(GL_FRAMEBUFFER, soft ? s_rtGl.directTraceFramebuffer : s_rtGl.direct.framebuffer);
	glViewport(0, 0, directW, directH);
	glUseProgram(s_rtGl.directProgram);
	NativeRtGl_SetTraceUniforms(&s_rtGl.directLocs, &scene, frame, quality->lightShadows);
	glUniform1i(s_rtGl.sunRaysLoc, !soft ? 1 : ((s_rtGl.sunRays > 0) ? s_rtGl.sunRays : quality->sunRays));
	glDrawArrays(GL_TRIANGLES, 0, 3);
	if (soft)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.directSoft.framebuffer);
		glUseProgram(s_rtGl.softenProgram);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_DIRECT, GL_TEXTURE_2D, s_rtGl.direct.texture);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GEO, GL_TEXTURE_2D, s_rtGl.directGeoTexture);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_DIRECT, GL_TEXTURE_2D, 0);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GEO, GL_TEXTURE_2D, 0);
	}

	NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_DIRECT);

	// Bounce light, then the a-trous passes (steps 1, 2, 4, ...) ping-pong.
	const s32 giBounces = (s_rtGl.giBounces > 0) ? s_rtGl.giBounces : SDL_min(scene.bounceCount, quality->maxBounces);
	const s32 giRays = (s_rtGl.giRays > 0) ? s_rtGl.giRays : quality->giRays;
	const s32 giRaysNew = SDL_max(giRays, quality->giRaysNew);
	NativeRtGl_CheckMemory(&scene, giBounces);
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.giTraceFramebuffer[s_rtGl.giWrite]);
	glViewport(0, 0, giW, giH);
	s32 giCurrent = 0;
	if (giBounces > 0)
	{
		const s32 last = s_rtGl.giWrite ^ 1;
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_LAST, GL_TEXTURE_2D, s_rtGl.giLastTexture[last]);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_LASTGEO, GL_TEXTURE_2D, s_rtGl.giGeoTexture[last]);
		glColorMaski(2, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glUseProgram(s_rtGl.giProgram);
		NativeRtGl_SetTraceUniforms(&s_rtGl.giLocs, &scene, frame, 0);
		glUniform2i(s_rtGl.giRaysLoc, giRays, giRaysNew);
		glUniform1i(s_rtGl.giBouncesLoc, giBounces);
		glUniform1f(s_rtGl.giRangeLoc, scene.bounceRange);
		glUniform1f(s_rtGl.giStrengthLoc, s_rtGl.giStrength * scene.bounceStrength);
		glUniform1f(s_rtGl.giSaturationLoc, s_rtGl.giSaturation);
		glUniform1f(s_rtGl.giGlowGainLoc, night ? 1.6f : 0.6f);
		glUniformMatrix3fv(s_rtGl.giLastWorldToViewLoc, NATIVE_RT_MAX_VIEWPORTS, GL_TRUE, &s_rtGl.lastWorldToView[0][0]);
		glUniform3fv(s_rtGl.giLastViewPosLoc, NATIVE_RT_MAX_VIEWPORTS, &s_rtGl.lastViewPos[0][0]);
		glUniform4fv(s_rtGl.giLastScreenLoc, NATIVE_RT_MAX_VIEWPORTS, &s_rtGl.lastScreen[0][0]);
		glUniform3f(s_rtGl.giMemoryLoc, (float)SDL_max(giRays * NATIVE_RT_GL_MEMORY_FRAMES, giRaysNew), s_rtGl.giRemembers ? 1.0f : 0.0f,
		            (float)(giRays * (NATIVE_RT_GL_MEMORY_FRAMES_MOVED - 1)));
		glUniform1i(s_rtGl.giStirCountLoc, scene.stirCount);
		if (scene.stirCount > 0)
		{
			glUniform4fv(s_rtGl.giStirsLoc, scene.stirCount, &scene.stirs[0][0]);
			glUniform1fv(s_rtGl.giStirAmountLoc, scene.stirCount, scene.stirAmount);
		}
		glDrawArrays(GL_TRIANGLES, 0, 3);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_LAST, GL_TEXTURE_2D, 0);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_LASTGEO, GL_TEXTURE_2D, 0);
		NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_BOUNCE);

		glUseProgram(s_rtGl.atrousProgram);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GEO, GL_TEXTURE_2D, s_rtGl.giGeoTexture[s_rtGl.giWrite]);
		const s32 passes = (s_rtGl.giFilterPasses >= 0) ? s_rtGl.giFilterPasses : quality->filterPasses;
		for (s32 pass = 0; pass < passes; pass++)
		{
			const s32 next = giCurrent ^ 1;
			glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.gi[next].framebuffer);
			NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GI, GL_TEXTURE_2D, s_rtGl.gi[giCurrent].texture);
			glUniform1i(s_rtGl.atrousStepLoc, 1 << pass);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			giCurrent = next;
		}
		NativeRtGl_Remember(&scene);
	}
	else
	{
		// No bounce rays: open sky everywhere.
		const GLfloat sky[4] = {scene.skyColor[0], scene.skyColor[1], scene.skyColor[2], 0.0f};
		glClearBufferfv(GL_COLOR, 0, sky);
		s_rtGl.giRemembers = false;
		NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_BOUNCE);
	}
	NativeRtGl_Moment(NATIVE_RT_GL_MOMENT_FILTER);

	// Composite.
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_DIRECT, GL_TEXTURE_2D, soft ? s_rtGl.directSoft.texture : s_rtGl.direct.texture);
	NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GI, GL_TEXTURE_2D, s_rtGl.gi[giCurrent].texture);
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.composite.framebuffer);
	glViewport(0, 0, targetW, targetH);
	glUseProgram(s_rtGl.compositeProgram);
	glUniform2f(s_rtGl.compositeDirectSizeLoc, (float)directW, (float)directH);
	glUniform2f(s_rtGl.compositeGiSizeLoc, (float)giW, (float)giH);
	glUniform2f(s_rtGl.compositeTargetSizeLoc, (float)targetW, (float)targetH);
	glUniform1f(s_rtGl.compositePs1PixelLoc, (float)SDL_max(1, s_mainLayout.scale));
	glUniform1i(s_rtGl.compositeViewLoc, NativeRt_GetView());
	glUniform1i(s_rtGl.compositeWideLoc, quality->wideUpsample);
	glUniform1f(s_rtGl.compositeQuantizeLoc, NativeDisplay_Dithering() ? s_rtGl.quantize : 0.0f);
	glUniform1f(s_rtGl.compositeExposureLoc, s_rtGl.exposure);
	// Glowing things: brighter than life at night, at least their own colours by day.
	glUniform1f(s_rtGl.compositeGlowFloorLoc, night ? s_rtGl.glowFloor : SDL_min(s_rtGl.glowFloor, 1.0f));
	glUniform3fv(s_rtGl.compositeAmbientFloorLoc, 1, scene.ambientFloor);
	glUniform3fv(s_rtGl.compositeFallbackDirectLoc, 1, scene.sunColor);
	glUniform3fv(s_rtGl.compositeFallbackIndirectLoc, 1, scene.skyColor);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Restore the renderer's state assumptions.
	const GLboolean gbufferMask = (s_rtGl.gbufferWrite == 1) ? GL_TRUE : GL_FALSE;
	const GLboolean overlayMask = (s_rtGl.overlayWrite == 1) ? GL_TRUE : GL_FALSE;
	glColorMaski(1, gbufferMask, gbufferMask, gbufferMask, gbufferMask);
	glColorMaski(2, overlayMask, overlayMask, overlayMask, overlayMask);
	s_rtGl.frameTimed = true;
	glActiveTexture(GL_TEXTURE0);
	glEnable(GL_STENCIL_TEST);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	s_previousShader = (ShaderID)-1;
	s_lastBoundTexture = (TextureID)-1;

	NativeRt_ReportStats(0);
	s_rtGl.presented.texture = s_rtGl.composite.texture;
	s_rtGl.presented.framebuffer = s_rtGl.composite.framebuffer;
	s_rtGl.presented.width = targetW;
	s_rtGl.presented.height = targetH;
	return &s_rtGl.presented;
}

// PS1 texture decode on the CPU copy of VRAM, for the level mesh: which
// textures need the (slower) alpha-tested shadow path.
internal u16 NativeRtGl_VramWord(int x, int y)
{
	if (y >= VRAM_HEIGHT)
	{
		return s_vram.bankPixels[SDL_min(y - VRAM_HEIGHT, VRAM_HEIGHT * (NATIVE_TEXTURE_BANK_PARTS + 1) - 1) * VRAM_WIDTH + (x & (VRAM_WIDTH - 1))];
	}
	return s_vram.cpuPixels[(y & (VRAM_HEIGHT - 1)) * VRAM_WIDTH + (x & (VRAM_WIDTH - 1))];
}

// A PS1 texture window from tpage | clut << 16 and the UV box of the corners.
struct NativeRtGlTexWindow
{
	int px, py, depth, cx, cy;
	int u0, v0, u1, v1;
};

internal b32 NativeRtGl_TexWindow(u32 tpageClut, const u8 *uv, int corners, struct NativeRtGlTexWindow *w)
{
	if ((uv == NULL) || (corners <= 0))
	{
		return false;
	}
	w->u0 = 255, w->v0 = 255, w->u1 = 0, w->v1 = 0;
	for (int i = 0; i < corners; i++)
	{
		w->u0 = SDL_min(w->u0, (int)uv[i * 2 + 0]);
		w->u1 = SDL_max(w->u1, (int)uv[i * 2 + 0]);
		w->v0 = SDL_min(w->v0, (int)uv[i * 2 + 1]);
		w->v1 = SDL_max(w->v1, (int)uv[i * 2 + 1]);
	}
	const u32 tpage = tpageClut & 0x1ffu;
	const u32 clut = tpageClut >> 16;
	w->px = (int)(tpage & 15u) * 64;
	w->py = (int)((tpage >> 4) & 1u) * 256;
	w->depth = (int)((tpage >> 7) & 3u);
	w->cx = (int)(clut & 63u) * 16;
	w->cy = (int)((clut >> 6) & 511u);
	const int bank = NATIVE_TPAGE_BANK_OF(tpageClut);
	if (bank != 0)
	{
		w->py += VRAM_HEIGHT * bank;
		w->cy += (bank == NATIVE_TEXTURE_GUEST_PART + 1) ? VRAM_HEIGHT * bank : VRAM_HEIGHT;
	}
	return true;
}

internal u16 NativeRtGl_TexWindowTexel(const struct NativeRtGlTexWindow *w, int x, int y)
{
	if (w->depth == 0)
	{
		const u16 word = NativeRtGl_VramWord(w->px + x / 4, w->py + y);
		return NativeRtGl_VramWord(w->cx + ((word >> ((x & 3) * 4)) & 15), w->cy);
	}
	if (w->depth == 1)
	{
		const u16 word = NativeRtGl_VramWord(w->px + x / 2, w->py + y);
		return NativeRtGl_VramWord(w->cx + ((word >> ((x & 1) * 8)) & 255), w->cy);
	}
	return NativeRtGl_VramWord(w->px + x, w->py + y);
}

int NativeRt_TextureHasHoles(u32 tpageClut, const u8 *uv, int corners)
{
	struct NativeRtGlTexWindow w;
	if (!NativeRtGl_TexWindow(tpageClut, uv, corners, &w))
	{
		return 0;
	}
	if (w.depth == 0)
	{
		// Most palettes have no see-through colour at all.
		u32 holes = 0;
		for (int i = 0; i < 16; i++)
		{
			holes |= (NativeRtGl_VramWord(w.cx + i, w.cy) == 0) ? (1u << i) : 0u;
		}
		for (int y = w.v0; (holes != 0) && (y <= w.v1); y++)
		{
			for (int x = w.u0 & ~3; x <= w.u1; x += 4)
			{
				const u32 word = NativeRtGl_VramWord(w.px + x / 4, w.py + y);
				for (int i = 0; i < 4; i++)
				{
					if ((x + i >= w.u0) && (x + i <= w.u1) && (((holes >> ((word >> (i * 4)) & 15u)) & 1u) != 0))
					{
						return 1;
					}
				}
			}
		}
		return 0;
	}
	for (int y = w.v0; y <= w.v1; y++)
	{
		for (int x = w.u0; x <= w.u1; x++)
		{
			if (NativeRtGl_TexWindowTexel(&w, x, y) == 0)
			{
				return 1;
			}
		}
	}
	return 0;
}

// Average colour (0-1, linear in PS1 terms) of the visible texels, from up to
// 16x16 samples over the UV box. Fully transparent textures come out grey.
void NativeRt_TextureAverage(u32 tpageClut, const u8 *uv, int corners, float *outRgb)
{
	outRgb[0] = outRgb[1] = outRgb[2] = 0.5f;
	struct NativeRtGlTexWindow w;
	if (!NativeRtGl_TexWindow(tpageClut, uv, corners, &w))
	{
		return;
	}
	const int spanU = w.u1 - w.u0 + 1;
	const int spanV = w.v1 - w.v0 + 1;
	const int stepsU = SDL_min(spanU, 16);
	const int stepsV = SDL_min(spanV, 16);
	u32 sum[3] = {0, 0, 0};
	u32 count = 0;
	for (int j = 0; j < stepsV; j++)
	{
		const int y = w.v0 + (j * spanV + spanV / 2) / stepsV;
		for (int i = 0; i < stepsU; i++)
		{
			const int x = w.u0 + (i * spanU + spanU / 2) / stepsU;
			const u16 c = NativeRtGl_TexWindowTexel(&w, x, y);
			if (c == 0)
			{
				continue;
			}
			sum[0] += c & 31u;
			sum[1] += (c >> 5) & 31u;
			sum[2] += (c >> 10) & 31u;
			count++;
		}
	}
	if (count > 0)
	{
		for (int k = 0; k < 3; k++)
		{
			outRgb[k] = (float)sum[k] / (31.0f * (float)count);
		}
	}
}

// Average colour of the brightest eighth of the visible texels: a lamp's bulb
// rather than its frame.
void NativeRt_TextureBright(u32 tpageClut, const u8 *uv, int corners, float *outRgb)
{
	outRgb[0] = outRgb[1] = outRgb[2] = 0.0f;
	struct NativeRtGlTexWindow w;
	if (!NativeRtGl_TexWindow(tpageClut, uv, corners, &w))
	{
		return;
	}
	const int spanU = w.u1 - w.u0 + 1;
	const int spanV = w.v1 - w.v0 + 1;
	const int stepsU = SDL_min(spanU, 16);
	const int stepsV = SDL_min(spanV, 16);
	u32 sum[94][4] = {{0}}; // by brightness
	u32 count = 0;
	for (int j = 0; j < stepsV; j++)
	{
		for (int i = 0; i < stepsU; i++)
		{
			const u16 c = NativeRtGl_TexWindowTexel(&w, w.u0 + (i * spanU + spanU / 2) / stepsU, w.v0 + (j * spanV + spanV / 2) / stepsV);
			if (c == 0)
			{
				continue;
			}
			const u32 rgb[3] = {c & 31u, (c >> 5) & 31u, (c >> 10) & 31u};
			u32 *bin = sum[rgb[0] + rgb[1] + rgb[2]];
			for (int k = 0; k < 3; k++)
			{
				bin[k] += rgb[k];
			}
			bin[3]++;
			count++;
		}
	}
	u32 total[4] = {0};
	for (int b = 93; (b >= 0) && (total[3] * 8 < count); b--)
	{
		for (int k = 0; k < 4; k++)
		{
			total[k] += sum[b][k];
		}
	}
	for (int k = 0; (k < 3) && (total[3] > 0); k++)
	{
		outRgb[k] = (float)total[k] / (31.0f * (float)total[3]);
	}
}
