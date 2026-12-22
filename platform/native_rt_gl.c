// NOTE: Special Nights RT lighting, OpenGL side. Included right after
// native_renderer.c in the unity build and uses its state directly.
//
// Per frame, while RT is on:
//   1. The main target gets a second colour attachment (RGBA32F G-buffer).
//      PS1 polygons with recovered 3D write their view-space position and
//      triangle id there; 2D draws clear it or leave it alone.
//   2. At present, the frame's triangles are uploaded as buffer textures
//      (BVH nodes, triangles, normals; the level mesh only when it changes)
//      and a fragment shader traces one sun shadow ray and a few short
//      ambient occlusion rays per pixel in world space, at a reduced
//      resolution. Textured casters are alpha tested against VRAM, so
//      see-through texels (foliage, fences, wheels) let light through.
//   3. A composite pass applies that lighting to the PS1 image with a
//      depth-aware upsample, then requantizes to 15-bit colour with the PS1
//      dither pattern, and the result is presented instead of the main target.

#include "platform/native_rt.h"

#define NATIVE_RT_GL_UNIT_GBUFFER 2
#define NATIVE_RT_GL_UNIT_NODES   3
#define NATIVE_RT_GL_UNIT_TRIS    4
#define NATIVE_RT_GL_UNIT_NORMALS 5
#define NATIVE_RT_GL_UNIT_LIGHT   6
#define NATIVE_RT_GL_UNIT_COLOR   7
#define NATIVE_RT_GL_UNIT_SNODES  8
#define NATIVE_RT_GL_UNIT_STRIS   9
#define NATIVE_RT_GL_UNIT_TEX     10
#define NATIVE_RT_GL_UNIT_STEX    11
#define NATIVE_RT_GL_UNIT_VRAM    12

struct NativeRtGlState
{
	b32 ready;
	b32 attached;
	b32 frameHasGbuffer;
	s32 gbufferWrite;

	GLuint gbufferTexture;
	s32 gbufferW;
	s32 gbufferH;

	GLuint rtVertexBuffer[MAX_NUM_VERTEX_BUFFERS];

	GLuint lightTexture;
	GLuint lightFramebuffer;
	s32 lightW;
	s32 lightH;

	GLuint compositeTexture;
	GLuint compositeFramebuffer;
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
	ShaderID traceProgram;
	ShaderID compositeProgram;

	GLint traceSunDirLoc;
	GLint traceSunEnabledLoc;
	GLint traceAoRadiusLoc;
	GLint traceAoRaysLoc;
	GLint traceFrameLoc;
	GLint traceDynamicCountLoc;
	GLint traceStaticCountLoc;
	GLint traceViewToWorldLoc;
	GLint traceViewPosLoc;

	GLint compositeLightSizeLoc;
	GLint compositeTargetSizeLoc;
	GLint compositePs1PixelLoc;
	GLint compositeViewLoc;
	GLint compositeParamsLoc;
	GLint compositeSunEnabledLoc;

	GLint maxBufferTexels;
	u32 frameIndex;
	b32 animateNoise;

	// Tunables (environment overrides read once at start-up).
	s32 aoRays;
	s32 resolutionDivisor;
	float shadowLevel;
	float sunBoost;
	float aoStrength;
	float quantize;
};

global_variable struct NativeRtGlState s_rtGl = {.gbufferWrite = -1};

#define NATIVE_RT_GL_FULLSCREEN_VS                                                                   \
	"#ifdef VERTEX\n"                                                                                \
	"	varying vec2 v_uv;\n"                                                                          \
	"	void main() {\n"                                                                               \
	"		vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);\n"           \
	"		v_uv = p * 0.5 + 0.5;\n"                                                                      \
	"		gl_Position = vec4(p, 0.0, 1.0);\n"                                                           \
	"	}\n"                                                                                           \
	"#endif\n"

global_variable const char *s_rtTraceShader =
    NATIVE_RT_GL_FULLSCREEN_VS
    "#ifdef FRAGMENT\n"
    "	varying vec2 v_uv;\n"
    "	uniform sampler2D u_gbuf;\n"
    "	uniform samplerBuffer u_nodes;\n"
    "	uniform samplerBuffer u_tris;\n"
    "	uniform samplerBuffer u_staticNodes;\n"
    "	uniform samplerBuffer u_staticTris;\n"
    "	uniform samplerBuffer u_normals;\n"
    "	uniform samplerBuffer u_tex;\n"
    "	uniform samplerBuffer u_staticTex;\n"
    "	uniform sampler2D u_vram;\n"
    "	uniform int u_dynamicCount;\n"
    "	uniform int u_staticCount;\n"
    "	uniform mat3 u_viewToWorld[4];\n"
    "	uniform vec3 u_viewPos[4];\n"
    "	uniform vec3 u_sunDir;\n"
    "	uniform float u_sunEnabled;\n"
    "	uniform float u_aoRadius;\n"
    "	uniform int u_aoRays;\n"
    "	uniform float u_frame;\n"
    "	int vramWord(int x, int y) {\n"
    "		vec2 rg = texelFetch(u_vram, ivec2(x, y), 0).rg;\n"
    "		return int(rg.x * 255.0 + 0.5) + int(rg.y * 255.0 + 0.5) * 256;\n"
    "	}\n"
    "	// PS1 texel lookup as the GPU does it: transparent where the 16-bit colour is 0.\n"
    "	bool rtSolidTexel(samplerBuffer texRecs, float rec, float u, float v) {\n"
    "		if (rec < 0.5) { return true; }\n"
    "		int r = (int(rec + 0.5) - 1) * 2;\n"
    "		vec4 a = texelFetch(texRecs, r);\n"
    "		vec4 b = texelFetch(texRecs, r + 1);\n"
    "		ivec2 t = clamp(ivec2(floor(a.xy * (1.0 - u - v) + a.zw * u + b.xy * v)), ivec2(0), ivec2(255));\n"
    "		int tpage = int(b.z + 0.5);\n"
    "		int clut = int(b.w + 0.5);\n"
    "		int px = (tpage & 15) * 64;\n"
    "		int py = ((tpage >> 4) & 1) * 256 + t.y;\n"
    "		int depth = (tpage >> 7) & 3;\n"
    "		int cx = (clut & 63) * 16;\n"
    "		int cy = (clut >> 6) & 511;\n"
    "		if (depth == 0) { int w = vramWord(px + t.x / 4, py); return vramWord(cx + ((w >> ((t.x & 3) * 4)) & 15), cy) != 0; }\n"
    "		if (depth == 1) { int w = vramWord(px + t.x / 2, py); return vramWord(cx + ((w >> ((t.x & 1) * 8)) & 255), cy) != 0; }\n"
    "		return vramWord(px + t.x, py) != 0;\n"
    "	}\n"
    "	// selfOwner/nearT: another copy of the receiver's own surface (the level mesh,\n"
    "	// or the same kart drawn for another player) sits within rounding error of it.\n"
    "	bool rtOccluded(samplerBuffer nodes, samplerBuffer tris, samplerBuffer texRecs, vec3 ro, vec3 rd, float tmax, float selfId, float selfOwner, float nearT) {\n"
    "		vec3 safe = mix(rd, vec3(1e-8), lessThan(abs(rd), vec3(1e-8)));\n"
    "		vec3 inv = 1.0 / safe;\n"
    "		int stack[32];\n"
    "		int sp = 0;\n"
    "		int node = 0;\n"
    "		for (int iter = 0; iter < 4096; iter++) {\n"
    "			vec4 a = texelFetch(nodes, node * 2);\n"
    "			vec4 b = texelFetch(nodes, node * 2 + 1);\n"
    "			vec3 t0 = (a.xyz - ro) * inv;\n"
    "			vec3 t1 = (b.xyz - ro) * inv;\n"
    "			vec3 tn3 = min(t0, t1);\n"
    "			vec3 tf3 = max(t0, t1);\n"
    "			float tn = max(max(tn3.x, tn3.y), max(tn3.z, 0.0));\n"
    "			float tf = min(min(tf3.x, tf3.y), min(tf3.z, tmax));\n"
    "			if (tn <= tf) {\n"
    "				int first = int(a.w + 0.5);\n"
    "				int count = int(b.w + 0.5);\n"
    "				if (count == 0) {\n"
    "					if (sp < 32) { stack[sp] = first + 1; sp++; }\n"
    "					node = first;\n"
    "					continue;\n"
    "				}\n"
    "				for (int i = 0; i < count; i++) {\n"
    "					int t = (first + i) * 3;\n"
    "					vec4 v0 = texelFetch(tris, t);\n"
    "					if (abs(v0.w - selfId) < 0.5) { continue; }\n"
    "					vec4 e1w = texelFetch(tris, t + 1);\n"
    "					vec3 e1 = e1w.xyz;\n"
    "					vec4 e2w = texelFetch(tris, t + 2);\n"
    "					vec3 e2 = e2w.xyz;\n"
    "					vec3 pv = cross(rd, e2);\n"
    "					float det = dot(e1, pv);\n"
    "					if (abs(det) < 1e-10) { continue; }\n"
    "					float invDet = 1.0 / det;\n"
    "					vec3 s = ro - v0.xyz;\n"
    "					float u = dot(s, pv) * invDet;\n"
    "					if (u < 0.0 || u > 1.0) { continue; }\n"
    "					vec3 q = cross(s, e1);\n"
    "					float v = dot(rd, q) * invDet;\n"
    "					if (v < 0.0 || u + v > 1.0) { continue; }\n"
    "					float th = dot(e2, q) * invDet;\n"
    "					if (th > 0.0 && th < tmax && (th > nearT || abs(e1w.w - selfOwner) > 0.5) && rtSolidTexel(texRecs, e2w.w, u, v)) { return true; }\n"
    "				}\n"
    "			}\n"
    "			if (sp == 0) { break; }\n"
    "			sp--;\n"
    "			node = stack[sp];\n"
    "		}\n"
    "		return false;\n"
    "	}\n"
    "	bool rtBlocked(vec3 ro, vec3 rd, float tmax, float selfId, float selfOwner, float nearT) {\n"
    "		if (u_staticCount > 0 && rtOccluded(u_staticNodes, u_staticTris, u_staticTex, ro, rd, tmax, -1.0, selfOwner, nearT)) { return true; }\n"
    "		return u_dynamicCount > 0 && rtOccluded(u_nodes, u_tris, u_tex, ro, rd, tmax, selfId, selfOwner, nearT);\n"
    "	}\n"
    "	float rtNoise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"
    "	void main() {\n"
    "		vec4 g = texture2D(u_gbuf, v_uv);\n"
    "		if (g.w < 0.5) { fragColor = vec4(1.0, 1.0, 0.0, 0.0); return; }\n"
    "		vec4 nt = texelFetch(u_normals, int(g.w + 0.5) - 1);\n"
    "		int vp = int(mod(floor(nt.w / 16.0), 4.0));\n"
    "		vec3 P = u_viewToWorld[vp] * g.xyz + u_viewPos[vp];\n"
    "		vec3 N = nt.xyz;\n"
    "		float dist = length(g.xyz);\n"
    "		vec3 ro = P + N * (0.5 + dist * 0.002);\n"
    "		float selfOwner = floor(nt.w / 256.0);\n"
    "		float nearT = 3.0 + dist * 0.006;\n"
    "		float sun = 1.0;\n"
    "		if (u_sunEnabled > 0.5) {\n"
    "			sun = smoothstep(-0.05, 0.3, dot(N, u_sunDir));\n"
    "			if (sun > 0.0 && rtBlocked(ro, u_sunDir, 1e7, g.w, selfOwner, nearT)) { sun = 0.0; }\n"
    "		}\n"
    "		float ao = 1.0;\n"
    "		if (u_aoRays > 0) {\n"
    "			vec3 T = normalize(cross(N, (abs(N.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));\n"
    "			vec3 B = cross(N, T);\n"
    "			float n0 = rtNoise(gl_FragCoord.xy + vec2(u_frame * 7.0, u_frame * 3.0));\n"
    "			float n1 = rtNoise(gl_FragCoord.yx * 1.37 + vec2(u_frame * 5.0, 11.0));\n"
    "			float hits = 0.0;\n"
    "			for (int i = 0; i < u_aoRays; i++) {\n"
    "				float r1 = fract(n0 + float(i) * 0.6180340);\n"
    "				float r2 = fract(n1 + float(i) * 0.7548777);\n"
    "				float phi = 6.2831853 * r1;\n"
    "				float sr = sqrt(r2);\n"
    "				vec3 d = T * (cos(phi) * sr) + B * (sin(phi) * sr) + N * sqrt(max(0.0, 1.0 - r2));\n"
    "				if (rtBlocked(ro, d, u_aoRadius, g.w, selfOwner, nearT)) { hits += 1.0; }\n"
    "			}\n"
    "			ao = 1.0 - hits / float(u_aoRays);\n"
    "		}\n"
    "		fragColor = vec4(sun, ao, 1.0, g.z);\n"
    "	}\n"
    "#endif\n";

global_variable const char *s_rtCompositeShader = NATIVE_RT_GL_FULLSCREEN_VS
    "#ifdef FRAGMENT\n"
    "	uniform sampler2D u_color;\n"
    "	uniform sampler2D u_gbuf;\n"
    "	uniform sampler2D u_light;\n"
    "	uniform samplerBuffer u_normals;\n"
    "	uniform vec2 u_lightSize;\n"
    "	uniform vec2 u_targetSize;\n"
    "	uniform float u_ps1Pixel;\n"
    "	uniform int u_view;\n"
    "	uniform vec4 u_params; // shadow level, sun boost, AO strength, quantize\n"
    "	uniform float u_sunEnabled;\n"
    "	const mat4 c_bayer = mat4(-4.0, 0.0, -3.0, 1.0, 2.0, -2.0, 3.0, -1.0, -3.0, 1.0, -4.0, 0.0, 3.0, -1.0, 2.0, -2.0);\n"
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
    "		vec2 lp = (vec2(pix) + 0.5) * (u_lightSize / u_targetSize) - 0.5;\n"
    "		vec2 centre = floor(lp + 0.5);\n"
    "		vec2 acc = vec2(0.0);\n"
    "		float wsum = 0.0;\n"
    "		for (int j = -1; j <= 1; j++) {\n"
    "			for (int i = -1; i <= 1; i++) {\n"
    "				ivec2 q = clamp(ivec2(centre) + ivec2(i, j), ivec2(0), ivec2(u_lightSize) - ivec2(1));\n"
    "				vec4 L = texelFetch(u_light, q, 0);\n"
    "				vec2 d = vec2(q) - lp;\n"
    "				float ws = max(0.0, 1.0 - abs(d.x) * 0.5) * max(0.0, 1.0 - abs(d.y) * 0.5);\n"
    "				float dz = abs(L.w - g.z) / max(g.z, 1.0);\n"
    "				float w = (ws + 1e-4) * L.z * exp(-dz * 30.0);\n"
    "				acc += L.xy * w;\n"
    "				wsum += w;\n"
    "			}\n"
    "		}\n"
    "		vec2 lit = (wsum > 1e-6) ? acc / wsum : vec2(1.0);\n"
    "		float light = (u_sunEnabled > 0.5) ? mix(u_params.x, 1.0 + u_params.y, lit.x) : 1.0;\n"
    "		light *= mix(1.0, lit.y, u_params.z);\n"
    "		vec3 rgb = c.rgb * light;\n"
    "		if (u_view == 1) { rgb = vec3(light * 0.8); }\n"
    "		if (u_view == 3) { rgb = texelFetch(u_normals, int(g.w + 0.5) - 1).xyz * 0.5 + 0.5; }\n"
    "		if (u_view == 0 && u_params.w > 0.5) {\n"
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

internal b32 NativeRtGl_InitColorTarget(GLuint *texture, GLuint *framebuffer, GLint internalFormat, GLenum format, GLenum type)
{
	NativeRtGl_InitTexture2D(texture, internalFormat, format, type);
	glGenFramebuffers(1, framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
	const b32 complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete;
}

internal void NativeRtGl_ResizeTexture(GLuint texture, s32 *curW, s32 *curH, s32 w, s32 h, GLint internalFormat, GLenum format, GLenum type)
{
	if ((*curW == w) && (*curH == h))
	{
		return;
	}
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);
	*curW = w;
	*curH = h;
	s_lastBoundTexture = (TextureID)-1;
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
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.lightTexture, &s_rtGl.lightFramebuffer, GL_RGBA16F, GL_RGBA, GL_FLOAT);
	ok = ok && NativeRtGl_InitColorTarget(&s_rtGl.compositeTexture, &s_rtGl.compositeFramebuffer, GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE);
	s_rtGl.lightW = s_rtGl.lightH = 1;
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

	s_rtGl.traceProgram = NativeRenderer_Shader_Compile(s_rtTraceShader, false);
	s_rtGl.compositeProgram = NativeRenderer_Shader_Compile(s_rtCompositeShader, false);
	ok = ok && NativeRtGl_ProgramLinked(s_rtGl.traceProgram) && NativeRtGl_ProgramLinked(s_rtGl.compositeProgram);

	if (ok)
	{
		glUseProgram(s_rtGl.traceProgram);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_gbuf", NATIVE_RT_GL_UNIT_GBUFFER);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_nodes", NATIVE_RT_GL_UNIT_NODES);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_tris", NATIVE_RT_GL_UNIT_TRIS);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_normals", NATIVE_RT_GL_UNIT_NORMALS);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_staticNodes", NATIVE_RT_GL_UNIT_SNODES);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_staticTris", NATIVE_RT_GL_UNIT_STRIS);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_tex", NATIVE_RT_GL_UNIT_TEX);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_staticTex", NATIVE_RT_GL_UNIT_STEX);
		NativeRtGl_SetSampler(s_rtGl.traceProgram, "u_vram", NATIVE_RT_GL_UNIT_VRAM);
		s_rtGl.traceDynamicCountLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_dynamicCount");
		s_rtGl.traceStaticCountLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_staticCount");
		s_rtGl.traceViewToWorldLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_viewToWorld");
		s_rtGl.traceViewPosLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_viewPos");
		s_rtGl.traceSunDirLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_sunDir");
		s_rtGl.traceSunEnabledLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_sunEnabled");
		s_rtGl.traceAoRadiusLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_aoRadius");
		s_rtGl.traceAoRaysLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_aoRays");
		s_rtGl.traceFrameLoc = glGetUniformLocation(s_rtGl.traceProgram, "u_frame");

		glUseProgram(s_rtGl.compositeProgram);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_color", NATIVE_RT_GL_UNIT_COLOR);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_gbuf", NATIVE_RT_GL_UNIT_GBUFFER);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_light", NATIVE_RT_GL_UNIT_LIGHT);
		NativeRtGl_SetSampler(s_rtGl.compositeProgram, "u_normals", NATIVE_RT_GL_UNIT_NORMALS);
		s_rtGl.compositeLightSizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_lightSize");
		s_rtGl.compositeTargetSizeLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_targetSize");
		s_rtGl.compositePs1PixelLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_ps1Pixel");
		s_rtGl.compositeViewLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_view");
		s_rtGl.compositeParamsLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_params");
		s_rtGl.compositeSunEnabledLoc = glGetUniformLocation(s_rtGl.compositeProgram, "u_sunEnabled");
		glUseProgram(0);
		s_previousShader = (ShaderID)-1;
	}

	s_rtGl.aoRays = SDL_clamp(NativeRtGl_EnvInt("CTR_RT_AO_RAYS", 4), 0, 32);
	s_rtGl.resolutionDivisor = NativeRtGl_EnvInt("CTR_RT_DIV", 0);
	s_rtGl.shadowLevel = NativeRtGl_EnvFloat("CTR_RT_SHADOW", 0.5f);
	s_rtGl.sunBoost = NativeRtGl_EnvFloat("CTR_RT_SUN_BOOST", 0.12f);
	s_rtGl.aoStrength = NativeRtGl_EnvFloat("CTR_RT_AO", 0.8f);
	s_rtGl.quantize = NativeRtGl_EnvFloat("CTR_RT_QUANTIZE", 1.0f);
	s_rtGl.animateNoise = NativeRtGl_EnvInt("CTR_RT_AO_ANIMATE", 0) != 0;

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
	glDrawBuffers(1, &one);
	s_rtGl.attached = false;
	s_rtGl.gbufferWrite = -1;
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

	NativeRtGl_ResizeTexture(s_rtGl.gbufferTexture, &s_rtGl.gbufferW, &s_rtGl.gbufferH, s_mainRenderTarget.width, s_mainRenderTarget.height, GL_RGBA32F,
	                         GL_RGBA, GL_FLOAT);

	if (!s_rtGl.attached)
	{
		const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, s_rtGl.gbufferTexture, 0);
		glDrawBuffers(2, both);
		s_rtGl.attached = true;
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		{
			NativeRtGl_Detach();
			s_rtGl.ready = false;
			NativeRt_SetRendererReady(0);
			return;
		}
	}

	// Attachment 1 is never blended, and only written by PSX polygon draws.
	glDisablei(GL_BLEND, 1);
	NativeRenderer_SetScissorState(0);
	const GLfloat zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearBufferfv(GL_COLOR, 1, zero);
	glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	s_rtGl.gbufferWrite = 0;
	s_rtGl.frameHasGbuffer = true;
}

internal void NativeRtGl_AfterBlendEnable(void)
{
	if (s_rtGl.attached)
	{
		glDisablei(GL_BLEND, 1);
	}
}

void NativeRenderer_RtSetGbufferWrite(int write)
{
	if (!s_rtGl.attached)
	{
		return;
	}
	write = write ? 1 : 0;
	if (s_rtGl.gbufferWrite == write)
	{
		return;
	}
	const GLboolean mask = write ? GL_TRUE : GL_FALSE;
	glColorMaski(1, mask, mask, mask, mask);
	s_rtGl.gbufferWrite = write;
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

// NOTE: Returns the framebuffer to present: the RT composite when this frame
// was lit, otherwise the main target as before.
internal GLuint NativeRtGl_Composite(void)
{
	const GLuint mainFramebuffer = s_mainRenderTarget.framebuffer;
	if (!s_rtGl.ready || !s_rtGl.attached || !s_rtGl.frameHasGbuffer)
	{
		return mainFramebuffer;
	}

	struct NativeRtScene scene;
	if (!NativeRt_BuildScene(&scene))
	{
		return mainFramebuffer;
	}

	if ((scene.nodeCount * 2 > s_rtGl.maxBufferTexels) || (scene.triCount * 3 > s_rtGl.maxBufferTexels) ||
	    (scene.normalCount > s_rtGl.maxBufferTexels) || (scene.staticNodeCount * 2 > s_rtGl.maxBufferTexels) ||
	    (scene.staticTriCount * 3 > s_rtGl.maxBufferTexels) || (scene.texCount * 2 > s_rtGl.maxBufferTexels) ||
	    (scene.staticTexCount * 2 > s_rtGl.maxBufferTexels))
	{
		return mainFramebuffer;
	}

	if (scene.staticVersion != s_rtGl.staticVersion)
	{
		s_rtGl.staticVersion = scene.staticVersion;
		s_rtGl.staticNodeCount = (scene.staticNodeTexels != NULL) ? scene.staticNodeCount : 0;
		s_rtGl.staticTriCount = (scene.staticTriTexels != NULL) ? scene.staticTriCount : 0;
		if (s_rtGl.staticTriCount > 0)
		{
			NativeRtGl_UploadBufferTexture(s_rtGl.staticNodeBuffer, s_rtGl.staticNodeTexture, scene.staticNodeTexels, s_rtGl.staticNodeCount * 2);
			NativeRtGl_UploadBufferTexture(s_rtGl.staticTriBuffer, s_rtGl.staticTriTexture, scene.staticTriTexels, s_rtGl.staticTriCount * 3);
		}
		if ((scene.staticTexTexels != NULL) && (scene.staticTexCount > 0))
		{
			NativeRtGl_UploadBufferTexture(s_rtGl.staticTexBuffer, s_rtGl.staticTexTexture, scene.staticTexTexels, scene.staticTexCount * 2);
		}
	}

	if (scene.triCount > 0)
	{
		NativeRtGl_UploadBufferTexture(s_rtGl.nodeBuffer, s_rtGl.nodeTexture, scene.nodeTexels, scene.nodeCount * 2);
		NativeRtGl_UploadBufferTexture(s_rtGl.triBuffer, s_rtGl.triTexture, scene.triTexels, scene.triCount * 3);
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
	const s32 lightW = SDL_max(1, (targetW + divisor - 1) / divisor);
	const s32 lightH = SDL_max(1, (targetH + divisor - 1) / divisor);
	NativeRtGl_ResizeTexture(s_rtGl.lightTexture, &s_rtGl.lightW, &s_rtGl.lightH, lightW, lightH, GL_RGBA16F, GL_RGBA, GL_FLOAT);
	NativeRtGl_ResizeTexture(s_rtGl.compositeTexture, &s_rtGl.compositeW, &s_rtGl.compositeH, targetW, targetH, GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE);

	NativeRenderer_SetBlendMode(BM_NONE);
	glDisable(GL_STENCIL_TEST);
	glBindVertexArray(s_rtGl.emptyVertexArray);

	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_GBUFFER);
	glBindTexture(GL_TEXTURE_2D, s_rtGl.gbufferTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_NODES);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.nodeTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_TRIS);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.triTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_NORMALS);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.normalTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_COLOR);
	glBindTexture(GL_TEXTURE_2D, s_mainRenderTarget.texture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_SNODES);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.staticNodeTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_STRIS);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.staticTriTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_TEX);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.texTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_STEX);
	glBindTexture(GL_TEXTURE_BUFFER, s_rtGl.staticTexTexture);
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_VRAM);
	glBindTexture(GL_TEXTURE_2D, NativeRenderer_GetVRAMTexture());

	// Trace.
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.lightFramebuffer);
	glViewport(0, 0, lightW, lightH);
	glUseProgram(s_rtGl.traceProgram);
	glUniform3f(s_rtGl.traceSunDirLoc, scene.sunDir[0], scene.sunDir[1], scene.sunDir[2]);
	glUniform1f(s_rtGl.traceSunEnabledLoc, scene.sunEnabled);
	glUniform1f(s_rtGl.traceAoRadiusLoc, scene.aoRadius);
	glUniform1i(s_rtGl.traceAoRaysLoc, s_rtGl.aoRays);
	glUniform1f(s_rtGl.traceFrameLoc, s_rtGl.animateNoise ? (float)(s_rtGl.frameIndex++ & 63u) : 0.0f);
	glUniform1i(s_rtGl.traceDynamicCountLoc, scene.triCount);
	glUniform1i(s_rtGl.traceStaticCountLoc, s_rtGl.staticTriCount);
	glUniformMatrix3fv(s_rtGl.traceViewToWorldLoc, NATIVE_RT_MAX_VIEWPORTS, GL_TRUE, &scene.viewToWorld[0][0]);
	glUniform3fv(s_rtGl.traceViewPosLoc, NATIVE_RT_MAX_VIEWPORTS, &scene.viewPos[0][0]);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Composite.
	glActiveTexture(GL_TEXTURE0 + NATIVE_RT_GL_UNIT_LIGHT);
	glBindTexture(GL_TEXTURE_2D, s_rtGl.lightTexture);
	glBindFramebuffer(GL_FRAMEBUFFER, s_rtGl.compositeFramebuffer);
	glViewport(0, 0, targetW, targetH);
	glUseProgram(s_rtGl.compositeProgram);
	glUniform2f(s_rtGl.compositeLightSizeLoc, (float)lightW, (float)lightH);
	glUniform2f(s_rtGl.compositeTargetSizeLoc, (float)targetW, (float)targetH);
	glUniform1f(s_rtGl.compositePs1PixelLoc, (float)SDL_max(1, s_mainLayout.scale));
	glUniform1i(s_rtGl.compositeViewLoc, NativeRt_GetView());
	glUniform4f(s_rtGl.compositeParamsLoc, s_rtGl.shadowLevel, s_rtGl.sunBoost, s_rtGl.aoStrength, s_rtGl.quantize);
	glUniform1f(s_rtGl.compositeSunEnabledLoc, scene.sunEnabled);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Restore the renderer's state assumptions.
	glActiveTexture(GL_TEXTURE0);
	glEnable(GL_STENCIL_TEST);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	s_previousShader = (ShaderID)-1;
	s_lastBoundTexture = (TextureID)-1;

	NativeRt_ReportStats(0);
	return s_rtGl.compositeFramebuffer;
}

// PS1 texture decode on the CPU copy of VRAM, for the level mesh: which
// textures need the (slower) alpha-tested shadow path.
internal u16 NativeRtGl_VramWord(int x, int y)
{
	return s_vram.cpuPixels[(y & (VRAM_HEIGHT - 1)) * VRAM_WIDTH + (x & (VRAM_WIDTH - 1))];
}

int NativeRt_TextureHasHoles(u32 tpageClut, const u8 *uv, int corners)
{
	if ((uv == NULL) || (corners <= 0))
	{
		return 0;
	}

	int u0 = 255, v0 = 255, u1 = 0, v1 = 0;
	for (int i = 0; i < corners; i++)
	{
		u0 = SDL_min(u0, (int)uv[i * 2 + 0]);
		u1 = SDL_max(u1, (int)uv[i * 2 + 0]);
		v0 = SDL_min(v0, (int)uv[i * 2 + 1]);
		v1 = SDL_max(v1, (int)uv[i * 2 + 1]);
	}

	const u32 tpage = tpageClut & 0x1ffu;
	const u32 clut = tpageClut >> 16;
	const int px = (int)(tpage & 15u) * 64;
	const int py = (int)((tpage >> 4) & 1u) * 256;
	const int depth = (int)((tpage >> 7) & 3u);
	const int cx = (int)(clut & 63u) * 16;
	const int cy = (int)((clut >> 6) & 511u);

	for (int y = v0; y <= v1; y++)
	{
		for (int x = u0; x <= u1; x++)
		{
			u16 color;
			if (depth == 0)
			{
				const u16 w = NativeRtGl_VramWord(px + x / 4, py + y);
				color = NativeRtGl_VramWord(cx + ((w >> ((x & 3) * 4)) & 15), cy);
			}
			else if (depth == 1)
			{
				const u16 w = NativeRtGl_VramWord(px + x / 2, py + y);
				color = NativeRtGl_VramWord(cx + ((w >> ((x & 1) * 8)) & 255), cy);
			}
			else
			{
				color = NativeRtGl_VramWord(px + x, py + y);
			}
			if (color == 0)
			{
				return 1;
			}
		}
	}
	return 0;
}
