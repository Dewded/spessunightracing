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

#define NATIVE_RT_GL_UNIT_GBUFFER 2
#define NATIVE_RT_GL_UNIT_NODES   3
#define NATIVE_RT_GL_UNIT_TRIS    4
#define NATIVE_RT_GL_UNIT_NORMALS 5
#define NATIVE_RT_GL_UNIT_DIRECT  6
#define NATIVE_RT_GL_UNIT_COLOR   7
#define NATIVE_RT_GL_UNIT_SNODES  8
#define NATIVE_RT_GL_UNIT_STRIS   9
#define NATIVE_RT_GL_UNIT_TEX     10
#define NATIVE_RT_GL_UNIT_STEX    11
#define NATIVE_RT_GL_UNIT_VRAM    12
#define NATIVE_RT_GL_UNIT_GI      13
#define NATIVE_RT_GL_UNIT_GEO     14
#define NATIVE_RT_GL_UNIT_OVERLAY 15

#define NATIVE_RT_GL_STR_(x)      #x
#define NATIVE_RT_GL_STR(x)       NATIVE_RT_GL_STR_(x)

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

	// Bounce light (rgb, depth) ping-pong pair and its geometry (world position,
	// packed normal) at the bounce resolution.
	struct NativeRtGlTarget gi[2];
	GLuint giGeoTexture;
	GLuint giTraceFramebuffer;
	s32 giW;
	s32 giH;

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
	GLint atrousStepLoc;

	GLint compositeDirectSizeLoc;
	GLint compositeGiSizeLoc;
	GLint compositeTargetSizeLoc;
	GLint compositePs1PixelLoc;
	GLint compositeViewLoc;
	GLint compositeQuantizeLoc;
	GLint compositeExposureLoc;
	GLint compositeGlowFloorLoc;
	GLint compositeAmbientFloorLoc;
	GLint compositeFallbackDirectLoc;
	GLint compositeFallbackIndirectLoc;

	GLint maxBufferTexels;
	u32 frameIndex;
	b32 animateNoise;

	// Tunables (environment overrides read once at start-up).
	s32 sunRays;
	s32 giRays;    // 0: as the bounce level asks
	s32 giBounces; // 0: as the bounce level asks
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

#define NATIVE_RT_GL_TRACE_COMMON                                                                                                                           \
	"	uniform sampler2D u_gbuf;\n"                                                                                                                          \
	"	uniform samplerBuffer u_nodes;\n"                                                                                                                     \
	"	uniform samplerBuffer u_tris;\n"                                                                                                                      \
	"	uniform samplerBuffer u_staticNodes;\n"                                                                                                               \
	"	uniform samplerBuffer u_staticTris;\n"                                                                                                                \
	"	uniform samplerBuffer u_normals;\n"                                                                                                                   \
	"	uniform samplerBuffer u_tex;\n"                                                                                                                       \
	"	uniform samplerBuffer u_staticTex;\n"                                                                                                                 \
	"	uniform sampler2D u_vram;\n"                                                                                                                          \
	"	uniform int u_dynamicCount;\n"                                                                                                                        \
	"	uniform int u_staticCount;\n"                                                                                                                         \
	"	uniform mat3 u_viewToWorld[4];\n"                                                                                                                     \
	"	uniform vec3 u_viewPos[4];\n"                                                                                                                         \
	"	uniform vec3 u_sunDir;\n"                                                                                                                             \
	"	uniform float u_sunEnabled;\n"                                                                                                                        \
	"	uniform float u_sunStatic;\n"                                                                                                                         \
	"	uniform vec3 u_sunColor;\n"                                                                                                                           \
	"	uniform float u_shadowDepth;\n"                                                                                                                       \
	"	uniform float u_shadowSoft;\n"                                                                                                                        \
	"	uniform vec3 u_skyColor;\n"                                                                                                                           \
	"	uniform vec3 u_groundColor;\n"                                                                                                                        \
	"	uniform vec3 u_up;\n"                                                                                                                                 \
	"	uniform int u_lightCount;\n"                                                                                                                          \
	"	uniform vec4 u_lights[3 * " NATIVE_RT_GL_STR(                                                                                                       \
	    NATIVE_RT_MAX_LIGHTS) "];\n"                                                                                                                        \
	                          "	uniform float u_frame;\n"                                                                                                   \
	                          "	int vramWord(int x, int y) {\n"                                                                                             \
	                          "		vec2 rg = texelFetch(u_vram, ivec2(x, y), 0).rg;\n"                                                                        \
	                          "		return int(rg.x * 255.0 + 0.5) + int(rg.y * 255.0 + 0.5) * 256;\n"                                                         \
	                          "	}\n"                                                                                                                        \
	                          "	// PS1 texel lookup as the GPU does it: transparent where the 16-bit colour is 0.\n"                                        \
	                          "	bool rtSolidTexel(samplerBuffer texRecs, float rec, float u, float v) {\n"                                                  \
	                          "		if (rec < 0.5) { return true; }\n"                                                                                         \
	                          "		int r = (int(rec + 0.5) - 1) * 2;\n"                                                                                       \
	                          "		vec4 a = texelFetch(texRecs, r);\n"                                                                                        \
	                          "		vec4 b = texelFetch(texRecs, r + 1);\n"                                                                                    \
	                          "		ivec2 t = clamp(ivec2(floor(a.xy * (1.0 - u - v) + a.zw * u + b.xy * v)), ivec2(0), ivec2(255));\n"                        \
	                          "		int tpage = int(b.z + 0.5);\n"                                                                                             \
	                          "		int clut = int(b.w + 0.5);\n"                                                                                              \
	                          "		int px = (tpage & 15) * 64;\n"                                                                                             \
	                          "		int py = ((tpage >> 4) & 1) * 256 + t.y;\n"                                                                                \
	                          "		int depth = (tpage >> 7) & 3;\n"                                                                                           \
	                          "		int cx = (clut & 63) * 16;\n"                                                                                              \
	                          "		int cy = (clut >> 6) & 511;\n"                                                                                             \
	                          "		if (depth == 0) { int w = vramWord(px + t.x / 4, py); return vramWord(cx + ((w >> ((t.x & 3) * 4)) & 15), cy) != 0; }\n"   \
	                          "		if (depth == 1) { int w = vramWord(px + t.x / 2, py); return vramWord(cx + ((w >> ((t.x & 1) * 8)) & 255), cy) != 0; }\n"  \
	                          "		return vramWord(px + t.x, py) != 0;\n"                                                                                     \
	                          "	}\n"                                                                                                                        \
	                          "	float rtBox(vec4 a, vec4 b, vec3 ro, vec3 inv, float tmax) {\n"                                                             \
	                          "		vec3 t0 = (a.xyz - ro) * inv;\n"                                                                                           \
	                          "		vec3 t1 = (b.xyz - ro) * inv;\n"                                                                                           \
	                          "		vec3 tn3 = min(t0, t1);\n"                                                                                                 \
	                          "		vec3 tf3 = max(t0, t1);\n"                                                                                                 \
	                          "		float tn = max(max(tn3.x, tn3.y), max(tn3.z, 0.0));\n"                                                                     \
	                          "		float tf = min(min(tf3.x, tf3.y), min(tf3.z, tmax));\n"                                                                    \
	                          "		return (tn <= tf) ? tn : 1e30;\n"                                                                                          \
	                          "	}\n"                                                                                                                        \
	                          "	// Nearest hit with 0 < t < hitT (any hit with anyHit), front-to-back. Returns the\n"                                       \
	                          "	// triangle's first texel or -1, and shrinks hitT to the hit. selfId: the receiver's\n"                                     \
	                          "	// own triangle. selfOwner/nearT: another copy of the receiver's surface (the level\n"                                      \
	                          "	// mesh, the same kart drawn for another player) within rounding error of it.\n"                                            \
	                          "	// skipOwner: a model that does not block (a headlight's own kart).\n"                                                      \
	                          "	int rtTrace(samplerBuffer nodes, samplerBuffer tris, samplerBuffer texRecs, vec3 ro, vec3 rd, inout float hitT, float "     \
	                          "selfId, float selfOwner, float nearT, float skipOwner, bool anyHit) {\n"                                                     \
	                          "		vec3 safe = mix(rd, vec3(1e-8), lessThan(abs(rd), vec3(1e-8)));\n"                                                         \
	                          "		vec3 inv = 1.0 / safe;\n"                                                                                                  \
	                          "		if (rtBox(texelFetch(nodes, 0), texelFetch(nodes, 1), ro, inv, hitT) > 1e29) { return -1; }\n"                             \
	                          "		int stack[32];\n"                                                                                                          \
	                          "		float stackT[32];\n"                                                                                                       \
	                          "		int sp = 0;\n"                                                                                                             \
	                          "		int node = 0;\n"                                                                                                           \
	                          "		int found = -1;\n"                                                                                                         \
	                          "		for (int iter = 0; iter < 4096; iter++) {\n"                                                                               \
	                          "			vec4 a = texelFetch(nodes, node * 2);\n"                                                                                  \
	                          "			vec4 b = texelFetch(nodes, node * 2 + 1);\n"                                                                              \
	                          "			int first = int(a.w + 0.5);\n"                                                                                            \
	                          "			int count = int(b.w + 0.5);\n"                                                                                            \
	                          "			if (count == 0) {\n"                                                                                                      \
	                          "				float tl = rtBox(texelFetch(nodes, first * 2), texelFetch(nodes, first * 2 + 1), ro, inv, hitT);\n"                      \
	                          "				float tr = rtBox(texelFetch(nodes, first * 2 + 2), texelFetch(nodes, first * 2 + 3), ro, inv, hitT);\n"                  \
	                          "				if (min(tl, tr) < 1e29) {\n"                                                                                             \
	                          "					if (max(tl, tr) < 1e29 && sp < 32) { stack[sp] = (tl <= tr) ? first + 1 : first; stackT[sp] = max(tl, tr); "            \
	                          "sp++; }\n"                                                                                                                   \
	                          "					node = (tl <= tr) ? first : first + 1;\n"                                                                               \
	                          "					continue;\n"                                                                                                            \
	                          "				}\n"                                                                                                                     \
	                          "			} else {\n"                                                                                                               \
	                          "				for (int i = 0; i < count; i++) {\n"                                                                                     \
	                          "					int t = (first + i) * 4;\n"                                                                                             \
	                          "					vec4 v0 = texelFetch(tris, t);\n"                                                                                       \
	                          "					if (abs(v0.w - selfId) < 0.5) { continue; }\n"                                                                          \
	                          "					vec4 e1w = texelFetch(tris, t + 1);\n"                                                                                  \
	                          "					if (abs(e1w.w - skipOwner) < 0.5) { continue; }\n"                                                                      \
	                          "					vec4 e2w = texelFetch(tris, t + 2);\n"                                                                                  \
	                          "					vec3 e1 = e1w.xyz;\n"                                                                                                   \
	                          "					vec3 e2 = e2w.xyz;\n"                                                                                                   \
	                          "					vec3 pv = cross(rd, e2);\n"                                                                                             \
	                          "					float det = dot(e1, pv);\n"                                                                                             \
	                          "					if (abs(det) < 1e-10) { continue; }\n"                                                                                  \
	                          "					float invDet = 1.0 / det;\n"                                                                                            \
	                          "					vec3 s = ro - v0.xyz;\n"                                                                                                \
	                          "					float u = dot(s, pv) * invDet;\n"                                                                                       \
	                          "					if (u < 0.0 || u > 1.0) { continue; }\n"                                                                                \
	                          "					vec3 q = cross(s, e1);\n"                                                                                               \
	                          "					float v = dot(rd, q) * invDet;\n"                                                                                       \
	                          "					if (v < 0.0 || u + v > 1.0) { continue; }\n"                                                                            \
	                          "					float th = dot(e2, q) * invDet;\n"                                                                                      \
	                          "					if (th > 0.0 && th < hitT && (th > nearT || abs(e1w.w - selfOwner) > 0.5) && rtSolidTexel(texRecs, e2w.w, u, "          \
	                          "v)) {\n"                                                                                                                     \
	                          "						hitT = th;\n"                                                                                                          \
	                          "						found = t;\n"                                                                                                          \
	                          "						if (anyHit) { return t; }\n"                                                                                           \
	                          "					}\n"                                                                                                                    \
	                          "				}\n"                                                                                                                     \
	                          "			}\n"                                                                                                                      \
	                          "			bool more = false;\n"                                                                                                     \
	                          "			while (sp > 0) {\n"                                                                                                       \
	                          "				sp--;\n"                                                                                                                 \
	                          "				if (stackT[sp] < hitT) { node = stack[sp]; more = true; break; }\n"                                                      \
	                          "			}\n"                                                                                                                      \
	                          "			if (!more) { break; }\n"                                                                                                  \
	                          "		}\n"                                                                                                                       \
	                          "		return found;\n"                                                                                                           \
	                          "	}\n"                                                                                                                        \
	                          "	bool rtBlocked(vec3 ro, vec3 rd, float tmax, float selfId, float selfOwner, float nearT, float skipOwner) {\n"              \
	                          "		float t = tmax;\n"                                                                                                         \
	                          "		if (u_staticCount > 0 && rtTrace(u_staticNodes, u_staticTris, u_staticTex, ro, rd, t, -1.0, selfOwner, nearT, skipOwner, " \
	                          "true) >= 0) { return true; }\n"                                                                                              \
	                          "		return u_dynamicCount > 0 && rtTrace(u_nodes, u_tris, u_tex, ro, rd, t, selfId, selfOwner, nearT, skipOwner, true) >= "    \
	                          "0;\n"                                                                                                                        \
	                          "	}\n"                                                                                                                        \
	                          "	bool rtSunBlocked(vec3 ro, vec3 dir, float selfId, float selfOwner, float nearT) {\n"                                       \
	                          "		if (u_sunStatic > 0.5) { return rtBlocked(ro, dir, 1e7, selfId, selfOwner, nearT, -1.0); }\n"                              \
	                          "		float t = 1e7;\n"                                                                                                          \
	                          "		return u_dynamicCount > 0 && rtTrace(u_nodes, u_tris, u_tex, ro, dir, t, selfId, selfOwner, nearT, -1.0, true) >= 0;\n"    \
	                          "	}\n"                                                                                                                        \
	                          "	// Headlights and glowing pickups: (pos, radius), (colour, owner tag), (spot direction, cos).\n"                            \
	                          "	// jitter: where on the light the shadow ray goes, in radii.\n"                                                             \
	                          "	vec3 rtLocalLights(vec3 P, vec3 N, vec3 ro, bool shadows, vec3 jitter, float selfId, float selfOwner, float nearT) {\n"     \
	                          "		vec3 sum = vec3(0.0);\n"                                                                                                   \
	                          "		for (int i = 0; i < u_lightCount; i++) {\n"                                                                                \
	                          "			vec4 lp = u_lights[i * 3];\n"                                                                                             \
	                          "			vec4 lc = u_lights[i * 3 + 1];\n"                                                                                         \
	                          "			vec4 ld = u_lights[i * 3 + 2];\n"                                                                                         \
	                          "			vec3 toL = lp.xyz - P;\n"                                                                                                 \
	                          "			float d2 = dot(toL, toL);\n"                                                                                              \
	                          "			float r2 = lp.w * lp.w;\n"                                                                                                \
	                          "			if (d2 >= r2) { continue; }\n"                                                                                            \
	                          "			float d = sqrt(d2);\n"                                                                                                    \
	                          "			vec3 L = toL / max(d, 1e-3);\n"                                                                                           \
	                          "			float ndl = dot(N, L);\n"                                                                                                 \
	                          "			if (ndl <= 0.0) { continue; }\n"                                                                                          \
	                          "			float spot = 1.0;\n"                                                                                                      \
	                          "			if (ld.w > -1.5) {\n"                                                                                                     \
	                          "				spot = smoothstep(ld.w, mix(ld.w, 1.0, 0.4), dot(-L, ld.xyz));\n"                                                        \
	                          "				if (spot <= 0.0) { continue; }\n"                                                                                        \
	                          "			}\n"                                                                                                                      \
	                          "			float x = d2 / r2;\n"                                                                                                     \
	                          "			// Wrapped falloff: headlight beams read on the road at grazing angles.\n"                                                \
	                          "			vec3 c = lc.rgb * ((0.35 + 0.65 * ndl) * spot * (1.0 - x) * (1.0 - x) / (1.0 + 6.0 * x));\n"                              \
	                          "			if (shadows && max(c.r, max(c.g, c.b)) > 0.004) {\n"                                                                      \
	                          "				vec3 toS = lp.xyz + jitter * lp.w - ro;\n"                                                                               \
	                          "				float ds = max(length(toS), 1e-3);\n"                                                                                    \
	                          "				if (rtBlocked(ro, toS / ds, max(ds - 2.0, 0.0), selfId, selfOwner, nearT, lc.w)) { continue; }\n"                        \
	                          "			}\n"                                                                                                                      \
	                          "			sum += c;\n"                                                                                                              \
	                          "		}\n"                                                                                                                       \
	                          "		return sum;\n"                                                                                                             \
	                          "	}\n"                                                                                                                        \
	                          "	float rtNoise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"                        \
	                          "	// The full-detail track under a drawn piece of track. Far pieces are drawn with\n"                                         \
	                          "	// less detail, over or under the mesh that casts the shadows: lit where they are\n"                                        \
	                          "	// drawn they would lie in its shadow, and change with every switch of detail.\n"                                           \
	                          "	bool rtSnap(inout vec3 P, inout vec3 N, float dist) {\n"                                                                    \
	                          "		float reach = 4.25 + dist * 0.02;\n"                                                                                       \
	                          "		vec3 hp = P; vec3 hn = N;\n"                                                                                               \
	                          "		bool found = false;\n"                                                                                                     \
	                          "		for (int side = 0; side < 2; side++) {\n"                                                                                  \
	                          "			vec3 d = (side == 0) ? -N : N;\n"                                                                                         \
	                          "			vec3 o = P - d * 0.25;\n"                                                                                                 \
	                          "			float t = reach;\n"                                                                                                       \
	                          "			int hit = rtTrace(u_staticNodes, u_staticTris, u_staticTex, o, d, t, -1.0, -1.0, 0.0, -1.0, false);\n"                    \
	                          "			if (hit < 0) { continue; }\n"                                                                                             \
	                          "			vec3 n = normalize(cross(texelFetch(u_staticTris, hit + 1).xyz, texelFetch(u_staticTris, hit + 2).xyz));\n"               \
	                          "			float facing = dot(n, N);\n"                                                                                              \
	                          "			if (abs(facing) < 0.6) { continue; }\n"                                                                                   \
	                          "			reach = t; found = true;\n"                                                                                               \
	                          "			hp = o + d * t;\n"                                                                                                        \
	                          "			hn = (facing < 0.0) ? -n : n;\n"                                                                                          \
	                          "		}\n"                                                                                                                       \
	                          "		P = hp; N = hn;\n"                                                                                                         \
	                          "		return found;\n"                                                                                                           \
	                          "	}\n"                                                                                                                        \
	                          "	// The receiver: world position and normal of the G-buffer texel, and the\n"                                                \
	                          "	// ray start just off its surface.\n"                                                                                       \
	                          "	bool rtSurface(vec4 g, out vec3 P, out vec3 N, out vec3 ro, out float selfOwner, out float nearT) {\n"                      \
	                          "		P = vec3(0.0); N = vec3(0.0, 1.0, 0.0); ro = P; selfOwner = 0.0; nearT = 0.0;\n"                                           \
	                          "		if (g.w < 0.5) { return false; }\n"                                                                                        \
	                          "		vec4 nt = texelFetch(u_normals, int(g.w + 0.5) - 1);\n"                                                                    \
	                          "		int vp = int(mod(floor(nt.w / 16.0), 4.0));\n"                                                                             \
	                          "		P = u_viewToWorld[vp] * g.xyz + u_viewPos[vp];\n"                                                                          \
	                          "		N = nt.xyz;\n"                                                                                                             \
	                          "		float dist = length(g.xyz);\n"                                                                                             \
	                          "		selfOwner = floor(nt.w / 256.0);\n"                                                                                        \
	                          "		if (u_staticCount > 0 && mod(floor(nt.w / 128.0), 2.0) > 0.5 && rtSnap(P, N, dist)) { ro = P + N * 0.3; return true; }\n"  \
	                          "		ro = P + N * (0.5 + dist * 0.002);\n"                                                                                      \
	                          "		nearT = (mod(floor(nt.w / 8.0), 2.0) > 0.5) ? 1e9 : 3.0 + dist * 0.006;\n"                                                 \
	                          "		return true;\n"                                                                                                            \
	                          "	}\n"                                                                                                                        \
	                          "	// Octahedral normal, 11 bits a side, packed exactly into one float.\n"                                                     \
	                          "	float rtPackNormal(vec3 n) {\n"                                                                                             \
	                          "		vec3 a = n / (abs(n.x) + abs(n.y) + abs(n.z));\n"                                                                          \
	                          "		vec2 oct = (a.z >= 0.0) ? a.xy : (1.0 - abs(a.yx)) * vec2(a.x >= 0.0 ? 1.0 : -1.0, a.y >= 0.0 ? 1.0 : -1.0);\n"            \
	                          "		vec2 q = floor((oct * 0.5 + 0.5) * 2047.0 + 0.5);\n"                                                                       \
	                          "		return q.x * 2048.0 + q.y;\n"                                                                                              \
	                          "	}\n"

#define NATIVE_RT_GL_UNPACK_NORMAL                                                                              \
	"	vec3 rtUnpackNormal(float code) {\n"                                                                      \
	"		vec2 qn = vec2(floor(code / 2048.0), mod(code, 2048.0));\n"                                              \
	"		vec2 oct = qn / 2047.0 * 2.0 - 1.0;\n"                                                                   \
	"		vec3 n = vec3(oct, 1.0 - abs(oct.x) - abs(oct.y));\n"                                                    \
	"		if (n.z < 0.0) { n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0); }\n" \
	"		return normalize(n);\n"                                                                                  \
	"	}\n"

global_variable const char *s_rtDirectShader =
    NATIVE_RT_GL_FULLSCREEN_VS "#ifdef FRAGMENT\n"
                               "	varying vec2 v_uv;\n" NATIVE_RT_GL_TRACE_COMMON "	uniform int u_sunRays;\n"
                               "	out vec4 fragGbuf;\n"
                               "	const mat4 c_order = mat4(0.0, 12.0, 3.0, 15.0, 8.0, 4.0, 11.0, 7.0, 2.0, 14.0, 1.0, 13.0, 10.0, 6.0, 9.0, 5.0);\n"
                               "	// Shadow rays go to points all over the sun's disc, so edges soften with the\n"
                               "	// distance to what casts them. The 16 pixels of a 4x4 block share out one set\n"
                               "	// of points; the soften pass averages over such a block.\n"
                               "	void main() {\n"
                               "		vec4 g = texture2D(u_gbuf, v_uv);\n"
                               "		vec3 P; vec3 N; vec3 ro; float selfOwner; float nearT;\n"
                               "		if (!rtSurface(g, P, N, ro, selfOwner, nearT)) { fragColor = vec4(0.0); fragGbuf = vec4(0.0); return; }\n"
                               "		ivec2 cell = ivec2(mod(gl_FragCoord.xy, 4.0));\n"
                               "		float order = c_order[cell.x][cell.y];\n"
                               "		vec3 direct = u_sunColor;\n"
                               "		if (u_sunEnabled > 0.5) {\n"
                               "			float ndl = dot(N, u_sunDir);\n"
                               "			float sun = smoothstep(-0.05, 0.3, ndl) * (0.7 + 0.3 * clamp(ndl, 0.0, 1.0));\n"
                               "			if (sun > 0.0) {\n"
                               "				vec3 T = normalize(cross(u_sunDir, (abs(u_sunDir.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));\n"
                               "				vec3 B = cross(u_sunDir, T);\n"
                               "				float open = 0.0;\n"
                               "				for (int i = 0; i < u_sunRays; i++) {\n"
                               "					float k = order + 16.0 * float(i);\n"
                               "					float r = u_shadowSoft * sqrt((k + 0.5) / (16.0 * float(u_sunRays)));\n"
                               "					float a = k * 2.3999632;\n"
                               "					vec3 d = normalize(u_sunDir + T * (cos(a) * r) + B * (sin(a) * r));\n"
                               "					// Off the edge of a grazed surface the ray would start into it.\n"
                               "					if (dot(d, N) < 0.004 || !rtSunBlocked(ro, d, g.w, selfOwner, nearT)) { open += 1.0; }\n"
                               "				}\n"
                               "				sun *= open / float(u_sunRays);\n"
                               "			}\n"
                               "			direct = u_sunColor * mix(1.0 - u_shadowDepth, 1.0, sun);\n"
                               "		}\n"
                               "		float jz = 1.0 - (order + 0.5) / 8.0;\n"
                               "		float jr = sqrt(max(0.0, 1.0 - jz * jz));\n"
                               "		vec3 jitter = vec3(cos(order * 2.3999632) * jr, jz, sin(order * 2.3999632) * jr) * u_shadowSoft;\n"
                               "		direct += rtLocalLights(P, N, ro, true, jitter, g.w, selfOwner, nearT);\n"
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
    "	varying vec2 v_uv;\n" NATIVE_RT_GL_TRACE_COMMON "	uniform int u_giRays;\n"
    "	uniform int u_giBounces;\n"
    "	uniform float u_giRange;\n"
    "	uniform float u_giStrength;\n"
    "	uniform float u_giSaturation;\n"
    "	uniform float u_glowGain;\n"
    "	out vec4 fragGbuf;\n"
    "	vec3 rtHemisphere(vec3 N, float r1, float r2) {\n"
    "		vec3 T = normalize(cross(N, (abs(N.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));\n"
    "		vec3 B = cross(N, T);\n"
    "		float phi = 6.2831853 * r1;\n"
    "		float sr = sqrt(r2);\n"
    "		return T * (cos(phi) * sr) + B * (sin(phi) * sr) + N * sqrt(max(0.0, 1.0 - r2));\n"
    "	}\n"
    "	// Cosine-weighted paths over the hemisphere, u_giBounces surfaces long. A ray\n"
    "	// that leaves brings sky (or, heading down, distant ground) light; one that hits\n"
    "	// brings that surface's colour, lit by the sun (with its own shadow ray), the\n"
    "	// local lights and its own glow, and goes on from there. The last surface takes\n"
    "	// an estimate of the sky light it gets instead of another ray.\n"
    "	void main() {\n"
    "		vec4 g = texture2D(u_gbuf, v_uv);\n"
    "		vec3 P; vec3 N; vec3 ro; float selfOwner; float nearT;\n"
    "		if (!rtSurface(g, P, N, ro, selfOwner, nearT)) { fragColor = vec4(0.0); fragGbuf = vec4(0.0); return; }\n"
    "		float n0 = rtNoise(gl_FragCoord.xy + vec2(u_frame * 7.0, u_frame * 3.0));\n"
    "		float n1 = rtNoise(gl_FragCoord.yx * 1.37 + vec2(u_frame * 5.0, 11.0));\n"
    "		vec3 sum = vec3(0.0);\n"
    "		for (int i = 0; i < u_giRays; i++) {\n"
    "			vec3 o = ro;\n"
    "			vec3 d = rtHemisphere(N, fract(n0 + float(i) * 0.7548777), fract(n1 + float(i) * 0.5698403));\n"
    "			vec3 through = vec3(1.0);\n"
    "			float selfId = g.w; float owner = selfOwner; float near = nearT;\n"
    "			for (int b = 1; b <= u_giBounces; b++) {\n"
    "				float t = u_giRange;\n"
    "				int hs = (u_staticCount > 0) ? rtTrace(u_staticNodes, u_staticTris, u_staticTex, o, d, t, -1.0, owner, near, -1.0, false) : -1;\n"
    "				int hd = (u_dynamicCount > 0) ? rtTrace(u_nodes, u_tris, u_tex, o, d, t, selfId, owner, near, -1.0, false) : -1;\n"
    "				if (hs < 0 && hd < 0) {\n"
    "					sum += through * ((dot(d, u_up) >= 0.0) ? u_skyColor : u_groundColor);\n"
    "					break;\n"
    "				}\n"
    "				vec3 e1; vec3 e2; vec4 col;\n"
    "				if (hd >= 0) {\n"
    "					e1 = texelFetch(u_tris, hd + 1).xyz; e2 = texelFetch(u_tris, hd + 2).xyz; col = texelFetch(u_tris, hd + 3);\n"
    "				} else {\n"
    "					e1 = texelFetch(u_staticTris, hs + 1).xyz; e2 = texelFetch(u_staticTris, hs + 2).xyz; col = texelFetch(u_staticTris, hs + 3);\n"
    "				}\n"
    "				vec3 hn = normalize(cross(e1, e2));\n"
    "				if (dot(hn, d) > 0.0) { hn = -hn; }\n"
    "				vec3 hp = o + d * t;\n"
    "				vec3 hro = hp + hn * (0.5 + t * 0.002);\n"
    "				vec3 Lh = rtLocalLights(hp, hn, hro, false, vec3(0.0), -1.0, -1.0, 0.0);\n"
    "				if (u_sunEnabled > 0.5) {\n"
    "					float ndl = dot(hn, u_sunDir);\n"
    "					if (ndl > 0.0 && !rtSunBlocked(hro, u_sunDir, -1.0, -1.0, 0.0)) { Lh += u_sunColor * ndl; }\n"
    "				} else {\n"
    "					Lh += u_sunColor * 0.8;\n"
    "				}\n"
    "				// PS1 textures are painted dark: lift what they reflect a little.\n"
    "				float luma = dot(col.rgb, vec3(0.299, 0.587, 0.114));\n"
    "				vec3 albedo = pow(clamp(mix(vec3(luma), col.rgb, u_giSaturation), 0.0, 1.0), vec3(0.8));\n"
    "				albedo = min(albedo * u_giStrength, vec3(0.85));\n"
    "				sum += through * col.rgb * (col.a * u_glowGain);\n"
    "				through *= albedo;\n"
    "				bool last = b == u_giBounces || max(through.r, max(through.g, through.b)) < 0.02;\n"
    "				if (last) { Lh += u_skyColor * clamp(0.45 + 0.35 * dot(hn, u_up), 0.1, 0.8); }\n"
    "				sum += through * Lh;\n"
    "				if (last) { break; }\n"
    "				vec2 seed = gl_FragCoord.xy + vec2(float(i) * 17.0 + float(b) * 59.0 + u_frame * 3.0, float(b) * 31.0 + float(i) * 7.0);\n"
    "				d = rtHemisphere(hn, rtNoise(seed), rtNoise(seed.yx * 1.37 + 23.0));\n"
    "				o = hro; selfId = -1.0; owner = -1.0; near = 0.0;\n"
    "			}\n"
    "		}\n"
    "		fragColor = vec4(sum / float(max(u_giRays, 1)), max(g.z, 1e-3));\n"
    "		fragGbuf = vec4(P, rtPackNormal(N));\n"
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
    "		vec2 centre = floor(lp + 0.5);\n"
    "		vec3 acc = vec3(0.0);\n"
    "		float wsum = 0.0;\n"
    "		for (int j = -1; j <= 1; j++) {\n"
    "			for (int i = -1; i <= 1; i++) {\n"
    "				ivec2 q = clamp(ivec2(centre) + ivec2(i, j), ivec2(0), ivec2(size) - ivec2(1));\n"
    "				vec4 L = texelFetch(tex, q, 0);\n"
    "				if (L.w <= 0.0) { continue; }\n"
    "				vec2 d = vec2(q) - lp;\n"
    "				float ws = max(0.0, 1.0 - abs(d.x) * 0.5) * max(0.0, 1.0 - abs(d.y) * 0.5);\n"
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

// A framebuffer that writes light and a new geometry texture; 0 if the GPU cannot.
internal GLuint NativeRtGl_InitTraceTarget(GLuint light, GLuint *geometry)
{
	const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
	GLuint framebuffer = 0;
	NativeRtGl_InitTexture2D(geometry, GL_RGBA32F, GL_RGBA, GL_FLOAT);
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, light, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, *geometry, 0);
	glDrawBuffers(2, both);
	const b32 complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete ? framebuffer : 0;
}

internal void NativeRtGl_SizeTexture(GLuint texture, s32 w, s32 h, GLint internalFormat, GLenum format, GLenum type)
{
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);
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
	locs->skyColor = glGetUniformLocation(program, "u_skyColor");
	locs->groundColor = glGetUniformLocation(program, "u_groundColor");
	locs->up = glGetUniformLocation(program, "u_up");
	locs->lightCount = glGetUniformLocation(program, "u_lightCount");
	locs->lights = glGetUniformLocation(program, "u_lights");
	locs->frame = glGetUniformLocation(program, "u_frame");
}

internal void NativeRtGl_SetTraceUniforms(const struct NativeRtGlTraceLocs *locs, const struct NativeRtScene *scene, float frame)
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
		s_rtGl.directTraceFramebuffer = NativeRtGl_InitTraceTarget(s_rtGl.direct.texture, &s_rtGl.directGeoTexture);
		s_rtGl.giTraceFramebuffer = NativeRtGl_InitTraceTarget(s_rtGl.gi[0].texture, &s_rtGl.giGeoTexture);
		ok = (s_rtGl.directTraceFramebuffer != 0) && (s_rtGl.giTraceFramebuffer != 0);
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
		s_rtGl.compositeQuantizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_quantize");
		s_rtGl.compositeExposureLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_exposure");
		s_rtGl.compositeGlowFloorLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_glowFloor");
		s_rtGl.compositeAmbientFloorLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_ambientFloor");
		s_rtGl.compositeFallbackDirectLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_fallbackDirect");
		s_rtGl.compositeFallbackIndirectLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_fallbackIndirect");
		glUseProgram(0);
		s_previousShader = (ShaderID)-1;
	}

	// CTR_RT_SUN_RAYS shadow rays per pixel towards the sun (soft edges),
	// CTR_RT_GI_RAYS bounce rays per bounce pixel, CTR_RT_GI_BOUNCES surfaces per
	// ray (both normally follow the bounce level), CTR_RT_GI_DIV how much coarser
	// the bounce pass runs than the direct pass.
	s_rtGl.sunRays = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_SUN_RAYS", 4), 1, 32);
	s_rtGl.giRays = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_RAYS", 0), 0, 64);
	s_rtGl.giBounces = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_BOUNCES", 0), 0, 16);
	s_rtGl.giDivisor = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_DIV", 2), 1, 8);
	s_rtGl.giFilterPasses = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_GI_FILTER", 3), 0, 6);
	s_rtGl.resolutionDivisor = NativeRtGl_EnvInt("CTR_RT_DIV", 0);
	s_rtGl.giStrength = NativeRtGl_EnvFloat("CTR_RT_GI", 1.25f);
	s_rtGl.giSaturation = NativeRtGl_EnvFloat("CTR_RT_GI_SATURATION", 1.5f);
	s_rtGl.exposure = NativeRtGl_EnvFloat("CTR_RT_EXPOSURE", 1.0f);
	s_rtGl.glowFloor = NativeRtGl_EnvFloat("CTR_RT_GLOW", 1.3f);
	s_rtGl.quantize = NativeRtGl_EnvFloat("CTR_RT_QUANTIZE", 1.0f);
	s_rtGl.animateNoise = (NativeRtGl_EnvInt("CTR_RT_NOISE_ANIMATE", 0) != 0) || (NativeRtGl_EnvInt("CTR_RT_AO_ANIMATE", 0) != 0);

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

internal void NativeRtGl_BindTexture(int unit, GLenum target, GLuint texture)
{
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(target, texture);
}

// NOTE: Returns what to store and present: the RT composite when this frame
// was lit, or NULL for the main target as it is.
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

	const s32 targetW = s_mainRenderTarget.width;
	const s32 targetH = s_mainRenderTarget.height;
	s32 divisor = s_rtGl.resolutionDivisor;
	if (divisor <= 0)
	{
		divisor = SDL_max(1, s_mainLayout.scale / 2);
	}
	const s32 directW = SDL_max(1, (targetW + divisor - 1) / divisor);
	const s32 directH = SDL_max(1, (targetH + divisor - 1) / divisor);
	const s32 giW = SDL_max(1, (directW + s_rtGl.giDivisor - 1) / s_rtGl.giDivisor);
	const s32 giH = SDL_max(1, (directH + s_rtGl.giDivisor - 1) / s_rtGl.giDivisor);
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
		NativeRtGl_SizeTexture(s_rtGl.giGeoTexture, giW, giH, GL_RGBA32F, GL_RGBA, GL_FLOAT);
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

	const float frame = s_rtGl.animateNoise ? (float)(s_rtGl.frameIndex++ & 63u) : 0.0f;
	const b32 night = scene.night > 0.5f;

	// The write mask of draw buffer 1 is global state the G-buffer toggles.
	glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	// Direct light, then its shadows' edges.
	const b32 soft = scene.shadowSoft > 0.0f;
	// Only the second pass needs to know where each pixel's surface is.
	glBindFramebuffer(GL_FRAMEBUFFER, soft ? s_rtGl.directTraceFramebuffer : s_rtGl.direct.framebuffer);
	glViewport(0, 0, directW, directH);
	glUseProgram(s_rtGl.directProgram);
	NativeRtGl_SetTraceUniforms(&s_rtGl.directLocs, &scene, frame);
	glUniform1i(s_rtGl.sunRaysLoc, soft ? s_rtGl.sunRays : 1);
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

	// Bounce light, then the a-trous passes (steps 1, 2, 4, ...) ping-pong.
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.giTraceFramebuffer);
	glViewport(0, 0, giW, giH);
	s32 giCurrent = 0;
	const s32 giRays = (s_rtGl.giRays > 0) ? s_rtGl.giRays : scene.bounceRays;
	const s32 giBounces = (s_rtGl.giBounces > 0) ? s_rtGl.giBounces : scene.bounceCount;
	if ((giRays > 0) && (giBounces > 0))
	{
		glUseProgram(s_rtGl.giProgram);
		NativeRtGl_SetTraceUniforms(&s_rtGl.giLocs, &scene, frame);
		glUniform1i(s_rtGl.giRaysLoc, giRays);
		glUniform1i(s_rtGl.giBouncesLoc, giBounces);
		glUniform1f(s_rtGl.giRangeLoc, scene.bounceRange);
		glUniform1f(s_rtGl.giStrengthLoc, s_rtGl.giStrength * scene.bounceStrength);
		glUniform1f(s_rtGl.giSaturationLoc, s_rtGl.giSaturation);
		glUniform1f(s_rtGl.giGlowGainLoc, night ? 1.6f : 0.6f);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		glUseProgram(s_rtGl.atrousProgram);
		NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GEO, GL_TEXTURE_2D, s_rtGl.giGeoTexture);
		for (s32 pass = 0; pass < s_rtGl.giFilterPasses; pass++)
		{
			const s32 next = giCurrent ^ 1;
			glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.gi[next].framebuffer);
			NativeRtGl_BindTexture(NATIVE_RT_GL_UNIT_GI, GL_TEXTURE_2D, s_rtGl.gi[giCurrent].texture);
			glUniform1i(s_rtGl.atrousStepLoc, 1 << pass);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			giCurrent = next;
		}
	}
	else
	{
		// No bounce rays: open sky everywhere.
		const GLfloat sky[4] = {scene.skyColor[0], scene.skyColor[1], scene.skyColor[2], 0.0f};
		glClearBufferfv(GL_COLOR, 0, sky);
	}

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
	glUniform1f(s_rtGl.compositeQuantizeLoc, s_rtGl.quantize);
	glUniform1f(s_rtGl.compositeExposureLoc, s_rtGl.exposure);
	// Glowing things: brighter than life at night, at least their own colours by day.
	glUniform1f(s_rtGl.compositeGlowFloorLoc, night ? s_rtGl.glowFloor : SDL_min(s_rtGl.glowFloor, 1.0f));
	glUniform3fv(s_rtGl.compositeAmbientFloorLoc, 1, scene.ambientFloor);
	glUniform3fv(s_rtGl.compositeFallbackDirectLoc, 1, scene.sunColor);
	glUniform3fv(s_rtGl.compositeFallbackIndirectLoc, 1, scene.skyColor);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Restore the renderer's state assumptions.
	const GLboolean gbufferMask = (s_rtGl.gbufferWrite == 1) ? GL_TRUE : GL_FALSE;
	glColorMaski(1, gbufferMask, gbufferMask, gbufferMask, gbufferMask);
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
