#include "platform/native_rt.h"

#include <macros.h>
#include <platform/native_log.h>
#include <psx/gtereg.h>

#include <SDL3/SDL.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Projection log: one per prim buffer (the game double-buffers them), so a
// frame's polygons can still be matched while the next frame starts logging.
#define NATIVE_RT_LOG_CAPACITY    (1 << 18)
#define NATIVE_RT_HASH_BITS       16
#define NATIVE_RT_HASH_SIZE       (1 << NATIVE_RT_HASH_BITS)
#define NATIVE_RT_CHAIN_WALK_MAX  512
#define NATIVE_RT_TRI_CAPACITY    (1 << 17)
#define NATIVE_RT_NODE_CAPACITY   (2 * NATIVE_RT_TRI_CAPACITY)
#define NATIVE_RT_LEAF_SIZE       4
#define NATIVE_RT_BIN_COUNT       12
#define NATIVE_RT_STATS_INTERVAL  600
#define NATIVE_RT_OWNER_SLOTS     2048
#define NATIVE_RT_TEXAVG_SLOTS    4096
#define NATIVE_RT_LIGHT_CAPACITY  64
#define NATIVE_RT_SKY_RANGES      16

// PushBuffer.c squashes view-space Y by 0x360/0x600 for the PS1's non-square
// pixels. RT works in metric view space, so undo it.
#define NATIVE_RT_VIEW_Y_UNSCALE  (1536.0f / 864.0f)

// Default sun: 35 degrees azimuth, 55 degrees above the horizon. The moon
// (Spessu Night) sits lower, from another side.
#define NATIVE_RT_SUN_AZIMUTH_DEG    35.0f
#define NATIVE_RT_SUN_ELEVATION_DEG  55.0f
#define NATIVE_RT_MOON_AZIMUTH_DEG   200.0f
#define NATIVE_RT_MOON_ELEVATION_DEG 38.0f

// Level quads left out of the static shadow mesh by default: flag 0x0001
// (invisible in community level docs), 0x8000 (invisible triggers) and
// 0x0200 (kill planes under the track).
#define NATIVE_RT_LEVEL_EXCLUDE_DEFAULT 0x8201u

// Log entry info: viewport in bits 0-1, level geometry in bit 2, glowing
// owner in bit 3, owner key (instance) from bit 8.
#define NATIVE_RT_INFO_VIEWPORT_MASK 3u
#define NATIVE_RT_INFO_LEVEL         4u
#define NATIVE_RT_INFO_EMISSIVE      8u
#define NATIVE_RT_INFO_OWNER_SHIFT   8

struct NativeRtLogEntry
{
	u32 sxy;
	u32 cursor;
	s32 next;
	u32 info;
	float pos[3];
};

struct NativeRtLog
{
	struct NativeRtLogEntry *entries;
	s32 count;
	u32 frame;
	uintptr_t primStart;
	uintptr_t primEnd;
	s32 heads[NATIVE_RT_HASH_SIZE];
};

// World space.
struct NativeRtTri
{
	float v0[3];
	float e1[3];
	float e2[3];
	float n[3];
	float bmin[3];
	float bmax[3];
	float centroid[3];
	u32 flags;
	u32 owner;
	s32 tex; // texture record, or -1
	float color[3]; // what light bounces off with
	float emissive;
};

struct NativeRtNode
{
	float bmin[3];
	float a; // interior: left child index (right = left + 1); leaf: first triangle
	float bmax[3];
	float b; // interior: 0; leaf: triangle count
};

struct NativeRtBvhBuild
{
	const struct NativeRtTri *tris;
	u32 *index;
	struct NativeRtNode *nodes;
	s32 nodeCount;
	s32 nodeCapacity;
};

struct NativeRtViewport
{
	u32 stamp; // frame + 1 when registered this frame
	float viewToWorld[9];
	float pos[3];
	u32 gteWords[8]; // the view matrix as the track renderer loads it into the GTE
};

struct NativeRtStatic
{
	u32 key;
	u32 version;
	b32 loaded;
	struct NativeRtTri *tris;
	s32 triCount;
	u32 *index;
	struct NativeRtNode *nodes;
	s32 nodeCount;
	float *triTexels;
	float *texTexels;
	s32 texCount;
};

struct NativeRtLight
{
	float pos[3];
	float radius;
	float color[3];
	float dir[3];
	float spotCos; // -2: all round
	u32 ownerKey;
};

struct NativeRtState
{
	b32 enabled;
	b32 allocated;
	b32 allocFailed;
	b32 rendererReady;
	s32 view;

	// Capture.
	b32 windowOpen;
	s32 captureKind;
	s32 captureViewport;
	u32 captureOwner;
	u32 captureOwnerFlags;
	u32 frame;
	u32 captureFrame;
	struct NativeRtLog *captureLog;
	void *const *cursorPtr;
	s32 level;
	float upSign;
	struct NativeRtViewport viewports[NATIVE_RT_MAX_VIEWPORTS];
	s32 gteMatchCache;
	u32 gteMatchWords[8];

	// Frame parameters from the first capture of the frame.
	float sunDir[3];
	float sunEnabled;
	float sunColor[3];
	float skyColor[3];
	float groundColor[3];
	float aoRadius;
	float bounceRange;
	float sceneScale;
	b32 haveFrameParams;

	// Spessu Night.
	b32 night;
	b32 enabledByNight;
	b32 enableWhenReady;
	struct NativeRtLight lights[NATIVE_RT_LIGHT_CAPACITY];
	s32 lightCount;
	uintptr_t skyStart[NATIVE_RT_SKY_RANGES];
	uintptr_t skyEnd[NATIVE_RT_SKY_RANGES];
	s32 skyCount;
	uintptr_t skyOpen;
	float skyScale[3];

	// Average texture colours of recently drawn polygons, by texture and UVs.
	u64 texAvgKeys[NATIVE_RT_TEXAVG_SLOTS];
	float texAvg[NATIVE_RT_TEXAVG_SLOTS][3];

	// Triangles collected while the GPU parses the frame.
	struct NativeRtTri *tris;
	s32 triCount;
	float *texTexels;
	s32 texCount;
	b32 cutouts;

	// Per-frame (dynamic) BVH output.
	u32 *casterIndex;
	s32 casterCount;
	struct NativeRtNode *nodes;
	s32 nodeCount;
	float *triTexels;
	float *normalTexels;
	u32 ownerKeys[NATIVE_RT_OWNER_SLOTS];
	u8 ownerViewport[NATIVE_RT_OWNER_SLOTS];

	struct NativeRtStatic levelMesh;

	// Stats.
	u32 statsFrames;
	u32 statLookups;
	u32 statHits;
	u64 statBuildTicks;
	u32 statTris;
	u32 statCasters;
	u32 statLogEntries;
};

global_variable struct NativeRtLog *s_nativeRtLogs[2];
global_variable struct NativeRtState s_nativeRt = {.level = -1, .upSign = 1.0f, .gteMatchCache = -1};
int g_nativeRtCaptureActive;

internal float NativeRt_EnvFloat(const char *name, float fallback)
{
	const char *value = SDL_getenv(name);
	if ((value == NULL) || (value[0] == '\0'))
	{
		return fallback;
	}
	return (float)SDL_atof(value);
}

internal int NativeRt_Allocate(void)
{
	if (s_nativeRt.allocated)
	{
		return 1;
	}
	if (s_nativeRt.allocFailed)
	{
		return 0;
	}

	for (int i = 0; i < 2; i++)
	{
		s_nativeRtLogs[i] = (struct NativeRtLog *)calloc(1, sizeof(struct NativeRtLog));
		if (s_nativeRtLogs[i] != NULL)
		{
			s_nativeRtLogs[i]->entries = (struct NativeRtLogEntry *)malloc(sizeof(struct NativeRtLogEntry) * NATIVE_RT_LOG_CAPACITY);
		}
	}
	s_nativeRt.tris = (struct NativeRtTri *)malloc(sizeof(struct NativeRtTri) * NATIVE_RT_TRI_CAPACITY);
	s_nativeRt.casterIndex = (u32 *)malloc(sizeof(u32) * NATIVE_RT_TRI_CAPACITY);
	s_nativeRt.nodes = (struct NativeRtNode *)malloc(sizeof(struct NativeRtNode) * NATIVE_RT_NODE_CAPACITY);
	s_nativeRt.triTexels = (float *)malloc(sizeof(float) * 4 * NATIVE_RT_TRI_TEXELS * NATIVE_RT_TRI_CAPACITY);
	s_nativeRt.normalTexels = (float *)malloc(sizeof(float) * 4 * NATIVE_RT_TRI_CAPACITY);
	s_nativeRt.texTexels = (float *)malloc(sizeof(float) * 8 * NATIVE_RT_TRI_CAPACITY);
	s_nativeRt.cutouts = NativeRt_EnvFloat("CTR_RT_CUTOUTS", 1.0f) > 0.0f;

	b32 ok = (s_nativeRt.tris != NULL) && (s_nativeRt.casterIndex != NULL) && (s_nativeRt.nodes != NULL) && (s_nativeRt.triTexels != NULL) &&
	         (s_nativeRt.normalTexels != NULL) && (s_nativeRt.texTexels != NULL);
	for (int i = 0; i < 2; i++)
	{
		ok = ok && (s_nativeRtLogs[i] != NULL) && (s_nativeRtLogs[i]->entries != NULL);
	}

	if (!ok)
	{
		Platform_LogWarn("[Special Nights] RT: out of memory, ray tracing disabled\n");
		s_nativeRt.allocFailed = true;
		s_nativeRt.enabled = false;
		return 0;
	}

	s_nativeRt.allocated = true;
	return 1;
}

void NativeRt_ConfigureFromArgs(int argc, char **argv)
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--rt") == 0)
		{
			s_nativeRt.enabled = NativeRt_Allocate();
		}
		if (strcmp(argv[i], "--night") == 0)
		{
			NativeRt_SetNightMode(1);
		}
	}
}

int NativeRt_IsEnabled(void)
{
	return s_nativeRt.enabled;
}

void NativeRt_Toggle(void)
{
	if (!s_nativeRt.enabled)
	{
		s_nativeRt.enabled = s_nativeRt.rendererReady && NativeRt_Allocate();
	}
	else
	{
		s_nativeRt.enabled = false;
	}
	s_nativeRt.enabledByNight = false;
	g_nativeRtCaptureActive = 0;
	s_nativeRt.windowOpen = false;
	Platform_LogWarn("[Special Nights] RT lighting: %s\n", s_nativeRt.enabled ? "on" : "off");
}

void NativeRt_SetNightMode(int on)
{
	on = on ? 1 : 0;
	if (s_nativeRt.night == on)
	{
		return;
	}
	s_nativeRt.night = on;
	s_nativeRt.enableWhenReady = false;
	if (on && !s_nativeRt.enabled)
	{
		// Night needs the ray tracer; turn it on for the night, and off again after.
		if (s_nativeRt.rendererReady)
		{
			s_nativeRt.enabled = NativeRt_Allocate();
			s_nativeRt.enabledByNight = s_nativeRt.enabled;
		}
		else
		{
			s_nativeRt.enableWhenReady = true;
		}
	}
	else if (!on && s_nativeRt.enabledByNight)
	{
		s_nativeRt.enabled = false;
		s_nativeRt.enabledByNight = false;
		g_nativeRtCaptureActive = 0;
		s_nativeRt.windowOpen = false;
	}
	Platform_LogWarn("[Special Nights] Spessu Night: %s%s\n", on ? "on" : "off", (on && !s_nativeRt.enabled && !s_nativeRt.enableWhenReady) ? " (RT unavailable)" : "");
}

int NativeRt_GetNightMode(void)
{
	return s_nativeRt.night;
}

int NativeRt_NightActive(void)
{
	return s_nativeRt.night && s_nativeRt.enabled && s_nativeRt.rendererReady;
}

float NativeRt_SceneScale(void)
{
	return s_nativeRt.sceneScale;
}

internal void NativeRt_SetColor(float *out, float r, float g, float b);

void NativeRt_NightSkyScale(float *outScale)
{
	// Deep blue; CTR_RT_NIGHT_SKY scales it.
	const float k = NativeRt_EnvFloat("CTR_RT_NIGHT_SKY", 1.0f);
	NativeRt_SetColor(outScale, 0.10f * k, 0.13f * k, 0.25f * k);
}

void NativeRt_BeginSky(const void *primCursor)
{
	s_nativeRt.skyOpen = NativeRt_NightActive() ? (uintptr_t)primCursor : 0;
}

void NativeRt_EndSky(const void *primCursor)
{
	const uintptr_t start = s_nativeRt.skyOpen;
	s_nativeRt.skyOpen = 0;
	if ((start == 0) || ((uintptr_t)primCursor <= start) || (s_nativeRt.skyCount >= NATIVE_RT_SKY_RANGES))
	{
		return;
	}
	if (s_nativeRt.skyCount == 0)
	{
		NativeRt_NightSkyScale(s_nativeRt.skyScale);
	}
	s_nativeRt.skyStart[s_nativeRt.skyCount] = start;
	s_nativeRt.skyEnd[s_nativeRt.skyCount] = (uintptr_t)primCursor;
	s_nativeRt.skyCount++;
}

int NativeRt_SkyTint(const void *prim, float *outScale)
{
	const uintptr_t addr = (uintptr_t)prim;
	for (s32 i = 0; i < s_nativeRt.skyCount; i++)
	{
		if ((addr >= s_nativeRt.skyStart[i]) && (addr < s_nativeRt.skyEnd[i]))
		{
			outScale[0] = s_nativeRt.skyScale[0];
			outScale[1] = s_nativeRt.skyScale[1];
			outScale[2] = s_nativeRt.skyScale[2];
			return 1;
		}
	}
	return 0;
}

void NativeRt_CycleView(void)
{
	static const char *s_viewNames[NATIVE_RT_VIEW_COUNT] = {"lit", "lighting only", "3D coverage", "normals", "sky and bounce light"};
	s_nativeRt.view = (s_nativeRt.view + 1) % NATIVE_RT_VIEW_COUNT;
	Platform_LogWarn("[Special Nights] RT view: %s\n", s_viewNames[s_nativeRt.view]);
}

int NativeRt_GetView(void)
{
	return s_nativeRt.view;
}

void NativeRt_SetRendererReady(int ready)
{
	s_nativeRt.rendererReady = ready;
	if (ready && s_nativeRt.enableWhenReady && !s_nativeRt.enabled)
	{
		s_nativeRt.enabled = NativeRt_Allocate();
		s_nativeRt.enabledByNight = s_nativeRt.enabled;
	}
	s_nativeRt.enableWhenReady = false;
	if (!ready && s_nativeRt.enabled)
	{
		Platform_LogWarn("[Special Nights] RT: this GPU/driver lacks what the ray tracer needs, ray tracing disabled\n");
		s_nativeRt.enabled = false;
	}
}

int NativeRt_HideBlobShadows(void)
{
	return s_nativeRt.enabled && s_nativeRt.rendererReady;
}

//--------------------------------------------------------------------------------------------
// Viewports

internal b32 NativeRt_Invert3x3(const float *m, float *out)
{
	const float c00 = m[4] * m[8] - m[5] * m[7];
	const float c01 = m[5] * m[6] - m[3] * m[8];
	const float c02 = m[3] * m[7] - m[4] * m[6];
	const float det = m[0] * c00 + m[1] * c01 + m[2] * c02;
	if (!(fabsf(det) > 1e-6f))
	{
		return false;
	}
	const float inv = 1.0f / det;
	out[0] = c00 * inv;
	out[1] = (m[2] * m[7] - m[1] * m[8]) * inv;
	out[2] = (m[1] * m[5] - m[2] * m[4]) * inv;
	out[3] = c01 * inv;
	out[4] = (m[0] * m[8] - m[2] * m[6]) * inv;
	out[5] = (m[2] * m[3] - m[0] * m[5]) * inv;
	out[6] = c02 * inv;
	out[7] = (m[1] * m[6] - m[0] * m[7]) * inv;
	out[8] = (m[0] * m[4] - m[1] * m[3]) * inv;
	return true;
}

void NativeRt_SetViewport(int index, const void *cameraMatrix, const s16 *cameraPos, const void *viewProjMatrix)
{
	if (!s_nativeRt.enabled || (index < 0) || (index >= NATIVE_RT_MAX_VIEWPORTS) || (cameraMatrix == NULL) || (cameraPos == NULL))
	{
		return;
	}

	struct NativeRtViewport *vp = &s_nativeRt.viewports[index];
	const s16 *m = (const s16 *)cameraMatrix;
	float worldToView[9];
	for (int i = 0; i < 9; i++)
	{
		worldToView[i] = (float)m[i] / 4096.0f;
	}
	if (!NativeRt_Invert3x3(worldToView, vp->viewToWorld))
	{
		vp->stamp = 0;
		return;
	}
	for (int i = 0; i < 3; i++)
	{
		vp->pos[i] = (float)cameraPos[i];
	}
	if (viewProjMatrix != NULL)
	{
		memcpy(vp->gteWords, viewProjMatrix, sizeof(vp->gteWords));
	}
	else
	{
		memset(vp->gteWords, 0, sizeof(vp->gteWords));
	}
	vp->stamp = s_nativeRt.frame + 1;

	if (index == 0)
	{
		// The world-up axis: R * (0, 1, 0) is the matrix's middle column. View
		// space Y points down, so world +Y is up when its view Y is negative.
		s_nativeRt.upSign = (m[4] < 0) ? 1.0f : -1.0f;
	}
}

internal b32 NativeRt_ViewportValid(int index)
{
	return (index >= 0) && (index < NATIVE_RT_MAX_VIEWPORTS) && (s_nativeRt.viewports[index].stamp == s_nativeRt.frame + 1);
}

// The viewport whose view matrix is loaded in the GTE right now, or -1. Track
// draws load a player's matrix_ViewProj unchanged into control registers 0-7.
// Their near-plane clip pass projects vertices that are already in view space
// with an identity matrix there, after copying matrix_ViewProj to 8-15.
internal s32 NativeRt_MatchGteViewport(void)
{
	static const u32 s_identity[8] = {0x1000u, 0u, 0x1000u, 0u, 0x1000u, 0u, 0u, 0u};
	u32 words[8];
	for (int i = 0; i < 8; i++)
	{
		words[i] = gteRegs.CP2C.p[i].d;
	}
	words[4] &= 0xffffu;
	if (memcmp(words, s_identity, sizeof(words)) == 0)
	{
		for (int i = 0; i < 8; i++)
		{
			words[i] = gteRegs.CP2C.p[8 + i].d;
		}
		words[4] &= 0xffffu;
	}

	if ((s_nativeRt.gteMatchCache >= 0) && (memcmp(words, s_nativeRt.gteMatchWords, sizeof(words)) == 0) &&
	    NativeRt_ViewportValid(s_nativeRt.gteMatchCache))
	{
		return s_nativeRt.gteMatchCache;
	}

	for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
	{
		if (!NativeRt_ViewportValid(v))
		{
			continue;
		}
		u32 vpWords[8];
		memcpy(vpWords, s_nativeRt.viewports[v].gteWords, sizeof(vpWords));
		vpWords[4] &= 0xffffu;
		if (memcmp(words, vpWords, sizeof(words)) == 0)
		{
			memcpy(s_nativeRt.gteMatchWords, words, sizeof(words));
			s_nativeRt.gteMatchCache = v;
			return v;
		}
	}
	return -1;
}

//--------------------------------------------------------------------------------------------
// Capture

internal void NativeRt_ResetLog(struct NativeRtLog *log, const void *primStart, const void *primEnd)
{
	log->count = 0;
	log->frame = s_nativeRt.frame + 1;
	log->primStart = (uintptr_t)primStart;
	log->primEnd = (uintptr_t)primEnd;
	memset(log->heads, 0xff, sizeof(log->heads));
}

internal int NativeRt_LevelHasSun(s32 levelId)
{
	switch (levelId)
	{
	case 8:  // Sewer Speedway
	case 9:  // Mystery Caves
	case 11: // N. Gin Labs
		return 0;
	default:
		return 1;
	}
}

internal void NativeRt_SetColor(float *out, float r, float g, float b)
{
	out[0] = r;
	out[1] = g;
	out[2] = b;
}

internal void NativeRt_SetFrameParams(s32 levelId, s32 cameraToPlayerDistance)
{
	s_nativeRt.level = levelId;
	s_nativeRt.sceneScale = (float)cameraToPlayerDistance;
	const b32 night = s_nativeRt.night;

	const float deg = 3.14159265f / 180.0f;
	const float az = (night ? NativeRt_EnvFloat("CTR_RT_MOON_AZIMUTH", NATIVE_RT_MOON_AZIMUTH_DEG)
	                        : NativeRt_EnvFloat("CTR_RT_SUN_AZIMUTH", NATIVE_RT_SUN_AZIMUTH_DEG)) * deg;
	const float el = (night ? NativeRt_EnvFloat("CTR_RT_MOON_ELEVATION", NATIVE_RT_MOON_ELEVATION_DEG)
	                        : NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", NATIVE_RT_SUN_ELEVATION_DEG)) * deg;
	s_nativeRt.sunDir[0] = cosf(el) * cosf(az);
	s_nativeRt.sunDir[1] = s_nativeRt.upSign * sinf(el);
	s_nativeRt.sunDir[2] = cosf(el) * sinf(az);

	float sunOverride = NativeRt_EnvFloat("CTR_RT_SUN", -1.0f);
	s_nativeRt.sunEnabled = (sunOverride >= 0.0f) ? (sunOverride > 0.0f ? 1.0f : 0.0f) : (float)NativeRt_LevelHasSun(levelId);

	// Light colours. Together, full sun and open sky come to about 1.1, so a lit
	// surface keeps its PS1 colours; warmth tints the sun warm and the sky (and
	// with it the shadows) cool. Indoors the "sun" is a flat fill.
	if (night)
	{
		const float moon = NativeRt_EnvFloat("CTR_RT_MOON", 1.0f);
		NativeRt_SetColor(s_nativeRt.sunColor, 0.14f * moon, 0.19f * moon, 0.32f * moon);
		NativeRt_SetColor(s_nativeRt.skyColor, 0.040f * moon, 0.052f * moon, 0.100f * moon);
	}
	else if (s_nativeRt.sunEnabled > 0.0f)
	{
		const float warmth = SDL_clamp(NativeRt_EnvFloat("CTR_RT_WARMTH", 1.0f), 0.0f, 2.0f);
		NativeRt_SetColor(s_nativeRt.sunColor, 0.60f + 0.10f * warmth, 0.60f + 0.02f * warmth, 0.60f - 0.14f * warmth);
		NativeRt_SetColor(s_nativeRt.skyColor, 0.50f - 0.08f * warmth, 0.50f - 0.02f * warmth, 0.50f + 0.10f * warmth);
	}
	else
	{
		// Indoors: an even fill (no shadow ray) and neutral ambient; the bounce
		// still carries colour between surfaces.
		const float warmth = SDL_clamp(NativeRt_EnvFloat("CTR_RT_WARMTH", 1.0f), 0.0f, 2.0f);
		NativeRt_SetColor(s_nativeRt.sunColor, 0.62f + 0.04f * warmth, 0.60f, 0.58f - 0.06f * warmth);
		NativeRt_SetColor(s_nativeRt.skyColor, 0.48f, 0.50f, 0.52f);
	}
	// Rays that leave downwards without a hit: average ground lit by sun and sky.
	const float sunHeight = (s_nativeRt.sunEnabled > 0.0f) ? sinf(el) : 0.6f;
	for (int i = 0; i < 3; i++)
	{
		s_nativeRt.groundColor[i] = 0.3f * (s_nativeRt.sunColor[i] * sunHeight + s_nativeRt.skyColor[i]);
	}

	// AO reach follows the chase camera distance, which tracks kart size.
	float radius = (cameraToPlayerDistance > 0) ? (float)cameraToPlayerDistance * 0.35f : 96.0f;
	if (radius < 24.0f)
	{
		radius = 24.0f;
	}
	if (radius > 512.0f)
	{
		radius = 512.0f;
	}
	s_nativeRt.aoRadius = NativeRt_EnvFloat("CTR_RT_AO_RADIUS", radius);
	// Bounce rays reach further than contact shadows, to pick up walls and the ground.
	s_nativeRt.bounceRange = NativeRt_EnvFloat("CTR_RT_GI_RANGE", SDL_clamp(s_nativeRt.aoRadius * 8.0f, 200.0f, 3000.0f));
	s_nativeRt.haveFrameParams = true;
}

void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, s32 levelId, s32 cameraToPlayerDistance, int kind)
{
	if (!s_nativeRt.enabled || (primMemCursorPtr == NULL))
	{
		return;
	}

	if (s_nativeRt.captureFrame != s_nativeRt.frame + 1)
	{
		// First capture of this frame: take the log of this prim buffer, or the
		// one not used last frame.
		struct NativeRtLog *log = NULL;
		for (int i = 0; i < 2; i++)
		{
			if (s_nativeRtLogs[i]->primStart == (uintptr_t)primStart)
			{
				log = s_nativeRtLogs[i];
			}
		}
		if (log == NULL)
		{
			log = (s_nativeRtLogs[0]->frame <= s_nativeRtLogs[1]->frame) ? s_nativeRtLogs[0] : s_nativeRtLogs[1];
		}

		NativeRt_ResetLog(log, primStart, primEnd);
		s_nativeRt.captureLog = log;
		s_nativeRt.captureFrame = s_nativeRt.frame + 1;
		NativeRt_SetFrameParams(levelId, cameraToPlayerDistance);
	}

	s_nativeRt.cursorPtr = (void *const *)primMemCursorPtr;
	s_nativeRt.windowOpen = true;
	s_nativeRt.captureKind = kind;
	s_nativeRt.captureViewport = -1;
	s_nativeRt.captureOwner = 0;
	s_nativeRt.captureOwnerFlags = 0;
	s_nativeRt.gteMatchCache = -1;
	// Instance windows log nothing until NativeRt_SetCaptureOwner names the viewport.
	g_nativeRtCaptureActive = (kind == NATIVE_RT_CAPTURE_LEVEL) ? 1 : 0;
}

void NativeRt_EndCapture(void)
{
	s_nativeRt.windowOpen = false;
	g_nativeRtCaptureActive = 0;
}

void NativeRt_SetCaptureOwner(int viewport, const void *owner, u32 ownerFlags)
{
	if (!s_nativeRt.windowOpen)
	{
		return;
	}
	s_nativeRt.captureViewport = viewport;
	s_nativeRt.captureOwnerFlags = ownerFlags;
	// Owner keys tell copies of one instance in several viewports apart.
	const u32 key = ((u32)(uintptr_t)owner >> 2) & 0x00ffffffu;
	s_nativeRt.captureOwner = (key != 0) ? key : 1u;
	g_nativeRtCaptureActive = NativeRt_ViewportValid(viewport) ? 1 : 0;
}

internal u32 NativeRt_Hash(u32 key)
{
	return (key * 2654435761u) >> (32 - NATIVE_RT_HASH_BITS);
}

void NativeRt_RecordProjection(u32 sxy, s32 x, s32 y, s32 z)
{
	struct NativeRtLog *log = s_nativeRt.captureLog;
	if ((log == NULL) || (log->count >= NATIVE_RT_LOG_CAPACITY) || (z <= 0))
	{
		return;
	}

	u32 info;
	if (s_nativeRt.captureKind == NATIVE_RT_CAPTURE_LEVEL)
	{
		// Only projections made with a player's own view matrix (the sky and
		// other camera-relative draws use different ones).
		const s32 vp = NativeRt_MatchGteViewport();
		if (vp < 0)
		{
			return;
		}
		info = (u32)vp | NATIVE_RT_INFO_LEVEL;
	}
	else
	{
		if (!NativeRt_ViewportValid(s_nativeRt.captureViewport))
		{
			return;
		}
		info = (u32)s_nativeRt.captureViewport | (s_nativeRt.captureOwner << NATIVE_RT_INFO_OWNER_SHIFT);
		if ((s_nativeRt.captureOwnerFlags & NATIVE_RT_OWNER_EMISSIVE) != 0)
		{
			info |= NATIVE_RT_INFO_EMISSIVE;
		}
	}

	const s32 index = log->count++;
	struct NativeRtLogEntry *entry = &log->entries[index];
	entry->sxy = sxy;
	entry->cursor = (u32)(uintptr_t)*s_nativeRt.cursorPtr;
	entry->info = info;
	entry->pos[0] = (float)x;
	entry->pos[1] = (float)y * NATIVE_RT_VIEW_Y_UNSCALE;
	entry->pos[2] = (float)z;

	const u32 hash = NativeRt_Hash(sxy);
	entry->next = log->heads[hash];
	log->heads[hash] = index;
}

//--------------------------------------------------------------------------------------------
// GPU parse side

int NativeRt_IsCollecting(void)
{
	return s_nativeRt.enabled && s_nativeRt.allocated;
}

int NativeRt_LookupVertex(const void *xyAddr, float *outPos, u32 *outInfo)
{
	const uintptr_t addr = (uintptr_t)xyAddr;
	struct NativeRtLog *log = NULL;
	for (int i = 0; i < 2; i++)
	{
		struct NativeRtLog *candidate = s_nativeRtLogs[i];
		if ((candidate != NULL) && (candidate->frame != 0) && (addr >= candidate->primStart) && (addr < candidate->primEnd))
		{
			log = candidate;
		}
	}

	s_nativeRt.statLookups++;
	if (log == NULL)
	{
		return 0;
	}

	const s16 *xy = (const s16 *)xyAddr;
	const u32 key = (u32)(u16)xy[0] | ((u32)(u16)xy[1] << 16);
	s32 index = log->heads[NativeRt_Hash(key)];
	for (int walk = 0; (index >= 0) && (walk < NATIVE_RT_CHAIN_WALK_MAX); walk++)
	{
		const struct NativeRtLogEntry *entry = &log->entries[index];
		// The newest projection made before this polygon was allocated.
		if ((entry->sxy == key) && (entry->cursor <= (u32)addr))
		{
			outPos[0] = entry->pos[0];
			outPos[1] = entry->pos[1];
			outPos[2] = entry->pos[2];
			*outInfo = entry->info;
			s_nativeRt.statHits++;
			return 1;
		}
		index = entry->next;
	}

	return 0;
}

internal void NativeRt_ViewToWorld(const struct NativeRtViewport *vp, const float *v, float *out)
{
	const float *m = vp->viewToWorld;
	out[0] = m[0] * v[0] + m[1] * v[1] + m[2] * v[2] + vp->pos[0];
	out[1] = m[3] * v[0] + m[4] * v[1] + m[5] * v[2] + vp->pos[1];
	out[2] = m[6] * v[0] + m[7] * v[1] + m[8] * v[2] + vp->pos[2];
}

internal b32 NativeRt_FillTri(struct NativeRtTri *tri, const float *a, const float *b, const float *c)
{
	for (int i = 0; i < 3; i++)
	{
		tri->v0[i] = a[i];
		tri->e1[i] = b[i] - a[i];
		tri->e2[i] = c[i] - a[i];
		tri->bmin[i] = SDL_min(a[i], SDL_min(b[i], c[i]));
		tri->bmax[i] = SDL_max(a[i], SDL_max(b[i], c[i]));
		tri->centroid[i] = (a[i] + b[i] + c[i]) * (1.0f / 3.0f);
	}
	float n[3];
	n[0] = tri->e1[1] * tri->e2[2] - tri->e1[2] * tri->e2[1];
	n[1] = tri->e1[2] * tri->e2[0] - tri->e1[0] * tri->e2[2];
	n[2] = tri->e1[0] * tri->e2[1] - tri->e1[1] * tri->e2[0];
	const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
	if (!(len > 1e-4f))
	{
		return false;
	}
	for (int i = 0; i < 3; i++)
	{
		tri->n[i] = n[i] / len;
	}
	return true;
}

internal void NativeRt_WriteTexRecord(float *out, const u8 *uv, u32 tpageClut)
{
	for (int i = 0; i < 6; i++)
	{
		out[i] = (float)uv[i];
	}
	out[6] = (float)(tpageClut & 0x1ffu);
	out[7] = (float)(tpageClut >> 16);
}

// Average colour of a triangle's texture area, cached by texture and UV box.
internal void NativeRt_CachedTextureAverage(u32 tpageClut, const u8 *uv, float *out)
{
	u32 u0 = 255, v0 = 255, u1 = 0, v1 = 0;
	for (int i = 0; i < 3; i++)
	{
		u0 = SDL_min(u0, (u32)uv[i * 2 + 0]);
		u1 = SDL_max(u1, (u32)uv[i * 2 + 0]);
		v0 = SDL_min(v0, (u32)uv[i * 2 + 1]);
		v1 = SDL_max(v1, (u32)uv[i * 2 + 1]);
	}
	const u64 key = (((u64)tpageClut << 32) | u0 | (v0 << 8) | (u1 << 16) | (v1 << 24)) + 1u;
	const u32 slot = (u32)((key * 0x9E3779B97F4A7C15ull) >> 52) & (NATIVE_RT_TEXAVG_SLOTS - 1);
	if (s_nativeRt.texAvgKeys[slot] != key)
	{
		NativeRt_TextureAverage(tpageClut, uv, 3, s_nativeRt.texAvg[slot]);
		s_nativeRt.texAvgKeys[slot] = key;
	}
	out[0] = s_nativeRt.texAvg[slot][0];
	out[1] = s_nativeRt.texAvg[slot][1];
	out[2] = s_nativeRt.texAvg[slot][2];
}

u32 NativeRt_AddTriangle(const float *p0, const float *p1, const float *p2, u32 flags, u32 info, const struct NativeRtSurface *surface)
{
	const int vpIndex = (int)(info & NATIVE_RT_INFO_VIEWPORT_MASK);
	if ((s_nativeRt.triCount >= NATIVE_RT_TRI_CAPACITY) || !NativeRt_ViewportValid(vpIndex))
	{
		return 0;
	}
	const struct NativeRtViewport *vp = &s_nativeRt.viewports[vpIndex];

	// Normal facing this viewport's camera (at the view-space origin), in world space.
	const float e1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
	const float e2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
	float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
	if ((n[0] * p0[0] + n[1] * p0[1] + n[2] * p0[2]) > 0.0f)
	{
		n[0] = -n[0], n[1] = -n[1], n[2] = -n[2];
	}

	float w0[3];
	float w1[3];
	float w2[3];
	NativeRt_ViewToWorld(vp, p0, w0);
	NativeRt_ViewToWorld(vp, p1, w1);
	NativeRt_ViewToWorld(vp, p2, w2);

	struct NativeRtTri *tri = &s_nativeRt.tris[s_nativeRt.triCount];
	if (!NativeRt_FillTri(tri, w0, w1, w2))
	{
		return 0;
	}
	const float *m = vp->viewToWorld;
	float wn[3] = {m[0] * n[0] + m[1] * n[1] + m[2] * n[2], m[3] * n[0] + m[4] * n[1] + m[5] * n[2], m[6] * n[0] + m[7] * n[1] + m[8] * n[2]};
	const float len = sqrtf(wn[0] * wn[0] + wn[1] * wn[1] + wn[2] * wn[2]);
	for (int i = 0; i < 3; i++)
	{
		tri->n[i] = wn[i] / len;
	}

	const b32 level = (info & NATIVE_RT_INFO_LEVEL) != 0;
	if (level)
	{
		flags |= NATIVE_RT_TRI_LEVEL;
		info &= ~NATIVE_RT_INFO_EMISSIVE;
		// The static level mesh casts the track's shadows; this copy only receives.
		if (s_nativeRt.levelMesh.loaded && (s_nativeRt.levelMesh.triCount > 0))
		{
			flags &= ~NATIVE_RT_TRI_CASTS_SHADOW;
		}
	}
	const u8 *uv = surface->uv;
	tri->tex = -1;
	if ((uv != NULL) && s_nativeRt.cutouts && ((flags & NATIVE_RT_TRI_CASTS_SHADOW) != 0))
	{
		tri->tex = s_nativeRt.texCount++;
		NativeRt_WriteTexRecord(&s_nativeRt.texTexels[tri->tex * 8], uv, surface->tpageClut);
		flags |= NATIVE_RT_TRI_CUTOUT;
	}

	// Bounce colour: the texture's average modulated by the vertex colour.
	float texColor[3] = {1.0f, 1.0f, 1.0f};
	if (uv != NULL)
	{
		NativeRt_CachedTextureAverage(surface->tpageClut, uv, texColor);
	}
	for (int i = 0; i < 3; i++)
	{
		tri->color[i] = SDL_clamp(texColor[i] * surface->color[i], 0.0f, 1.0f);
	}
	tri->emissive = 0.0f;
	if ((info & NATIVE_RT_INFO_EMISSIVE) != 0)
	{
		flags |= NATIVE_RT_TRI_EMISSIVE;
		tri->emissive = 1.0f;
	}
	tri->flags = flags | ((u32)vpIndex << NATIVE_RT_TRI_VIEWPORT_SHIFT);
	tri->owner = level ? 0u : (info >> NATIVE_RT_INFO_OWNER_SHIFT);

	s_nativeRt.triCount++;
	return (u32)s_nativeRt.triCount;
}

//--------------------------------------------------------------------------------------------
// BVH (binned SAH)

internal float NativeRt_Area(const float *bmin, const float *bmax)
{
	const float dx = bmax[0] - bmin[0];
	const float dy = bmax[1] - bmin[1];
	const float dz = bmax[2] - bmin[2];
	return 2.0f * (dx * dy + dy * dz + dz * dx);
}

internal void NativeRt_BoundsReset(float *bmin, float *bmax)
{
	bmin[0] = bmin[1] = bmin[2] = 1e30f;
	bmax[0] = bmax[1] = bmax[2] = -1e30f;
}

internal void NativeRt_BoundsGrow(float *bmin, float *bmax, const float *tmin, const float *tmax)
{
	for (int i = 0; i < 3; i++)
	{
		bmin[i] = SDL_min(bmin[i], tmin[i]);
		bmax[i] = SDL_max(bmax[i], tmax[i]);
	}
}

internal void NativeRt_BuildNode(struct NativeRtBvhBuild *bvh, s32 nodeIndex, s32 first, s32 count, int depth)
{
	struct NativeRtNode *node = &bvh->nodes[nodeIndex];
	float cmin[3];
	float cmax[3];
	NativeRt_BoundsReset(node->bmin, node->bmax);
	NativeRt_BoundsReset(cmin, cmax);
	for (s32 i = first; i < first + count; i++)
	{
		const struct NativeRtTri *tri = &bvh->tris[bvh->index[i]];
		NativeRt_BoundsGrow(node->bmin, node->bmax, tri->bmin, tri->bmax);
		NativeRt_BoundsGrow(cmin, cmax, tri->centroid, tri->centroid);
	}

	node->a = (float)first;
	node->b = (float)count;
	if ((count <= NATIVE_RT_LEAF_SIZE) || (depth >= 48) || (bvh->nodeCount + 2 > bvh->nodeCapacity))
	{
		return;
	}

	int axis = 0;
	float extent[3] = {cmax[0] - cmin[0], cmax[1] - cmin[1], cmax[2] - cmin[2]};
	if (extent[1] > extent[axis])
	{
		axis = 1;
	}
	if (extent[2] > extent[axis])
	{
		axis = 2;
	}
	if (!(extent[axis] > 1e-3f))
	{
		return;
	}

	s32 binCount[NATIVE_RT_BIN_COUNT] = {0};
	float binMin[NATIVE_RT_BIN_COUNT][3];
	float binMax[NATIVE_RT_BIN_COUNT][3];
	for (int b = 0; b < NATIVE_RT_BIN_COUNT; b++)
	{
		NativeRt_BoundsReset(binMin[b], binMax[b]);
	}

	const float scale = (float)NATIVE_RT_BIN_COUNT / extent[axis];
	for (s32 i = first; i < first + count; i++)
	{
		const struct NativeRtTri *tri = &bvh->tris[bvh->index[i]];
		int b = (int)((tri->centroid[axis] - cmin[axis]) * scale);
		b = SDL_clamp(b, 0, NATIVE_RT_BIN_COUNT - 1);
		binCount[b]++;
		NativeRt_BoundsGrow(binMin[b], binMax[b], tri->bmin, tri->bmax);
	}

	// Sweep: cost of splitting after bin i.
	float leftArea[NATIVE_RT_BIN_COUNT - 1];
	s32 leftCount[NATIVE_RT_BIN_COUNT - 1];
	float accMin[3];
	float accMax[3];
	s32 acc = 0;
	NativeRt_BoundsReset(accMin, accMax);
	for (int i = 0; i < NATIVE_RT_BIN_COUNT - 1; i++)
	{
		acc += binCount[i];
		if (binCount[i] > 0)
		{
			NativeRt_BoundsGrow(accMin, accMax, binMin[i], binMax[i]);
		}
		leftCount[i] = acc;
		leftArea[i] = (acc > 0) ? NativeRt_Area(accMin, accMax) : 0.0f;
	}

	float bestCost = 1e30f;
	int bestSplit = -1;
	acc = 0;
	NativeRt_BoundsReset(accMin, accMax);
	for (int i = NATIVE_RT_BIN_COUNT - 1; i > 0; i--)
	{
		acc += binCount[i];
		if (binCount[i] > 0)
		{
			NativeRt_BoundsGrow(accMin, accMax, binMin[i], binMax[i]);
		}
		const s32 left = leftCount[i - 1];
		if ((left == 0) || (acc == 0))
		{
			continue;
		}
		const float cost = leftArea[i - 1] * (float)left + NativeRt_Area(accMin, accMax) * (float)acc;
		if (cost < bestCost)
		{
			bestCost = cost;
			bestSplit = i - 1;
		}
	}

	const float leafCost = NativeRt_Area(node->bmin, node->bmax) * (float)count;
	if ((bestSplit < 0) || ((bestCost >= leafCost) && (count <= 16)))
	{
		return;
	}

	// Partition by bin.
	s32 lo = first;
	s32 hi = first + count - 1;
	while (lo <= hi)
	{
		const struct NativeRtTri *tri = &bvh->tris[bvh->index[lo]];
		int b = (int)((tri->centroid[axis] - cmin[axis]) * scale);
		b = SDL_clamp(b, 0, NATIVE_RT_BIN_COUNT - 1);
		if (b <= bestSplit)
		{
			lo++;
		}
		else
		{
			const u32 swap = bvh->index[lo];
			bvh->index[lo] = bvh->index[hi];
			bvh->index[hi] = swap;
			hi--;
		}
	}

	const s32 leftCountFinal = lo - first;
	if ((leftCountFinal == 0) || (leftCountFinal == count))
	{
		return;
	}

	const s32 leftChild = bvh->nodeCount;
	bvh->nodeCount += 2;
	node->a = (float)leftChild;
	node->b = 0.0f;

	NativeRt_BuildNode(bvh, leftChild, first, leftCountFinal, depth + 1);
	NativeRt_BuildNode(bvh, leftChild + 1, lo, count - leftCountFinal, depth + 1);
}

// Triangle texels in BVH order: (v0, id), (e1, owner tag), (e2, texture record
// + 1 or 0), (bounce colour, emissive). Static triangles get id 0, which never
// matches a pixel's own triangle.
internal u32 NativeRt_OwnerTag(u32 owner);
internal void NativeRt_WriteTriTexels(const struct NativeRtTri *tris, const u32 *index, s32 count, float *out, b32 withIds)
{
	for (s32 i = 0; i < count; i++)
	{
		const u32 id = index[i];
		const struct NativeRtTri *tri = &tris[id];
		float *texel = &out[i * 4 * NATIVE_RT_TRI_TEXELS];
		texel[0] = tri->v0[0];
		texel[1] = tri->v0[1];
		texel[2] = tri->v0[2];
		texel[3] = withIds ? (float)(id + 1) : 0.0f;
		texel[4] = tri->e1[0];
		texel[5] = tri->e1[1];
		texel[6] = tri->e1[2];
		texel[7] = (float)NativeRt_OwnerTag(tri->owner);
		texel[8] = tri->e2[0];
		texel[9] = tri->e2[1];
		texel[10] = tri->e2[2];
		texel[11] = (tri->tex >= 0) ? (float)(tri->tex + 1) : 0.0f;
		texel[12] = tri->color[0];
		texel[13] = tri->color[1];
		texel[14] = tri->color[2];
		texel[15] = tri->emissive;
	}
}

//--------------------------------------------------------------------------------------------
// Static level mesh

internal void NativeRt_FreeStatic(void)
{
	struct NativeRtStatic *st = &s_nativeRt.levelMesh;
	free(st->tris);
	free(st->index);
	free(st->nodes);
	free(st->triTexels);
	free(st->texTexels);
	st->texTexels = NULL;
	st->texCount = 0;
	st->tris = NULL;
	st->index = NULL;
	st->nodes = NULL;
	st->triTexels = NULL;
	st->triCount = 0;
	st->nodeCount = 0;
	st->loaded = false;
}

u32 NativeRt_LevelExcludeFlags(void)
{
	const char *value = SDL_getenv("CTR_RT_LEVEL_EXCLUDE");
	if ((value != NULL) && (value[0] != '\0'))
	{
		return (u32)strtoul(value, NULL, 0);
	}
	return NATIVE_RT_LEVEL_EXCLUDE_DEFAULT;
}

int NativeRt_WantsStaticGeometry(u32 key)
{
	if (!s_nativeRt.enabled || !s_nativeRt.allocated || (s_nativeRt.levelMesh.key == key))
	{
		return 0;
	}
	if (NativeRt_EnvFloat("CTR_RT_LEVEL_SHADOWS", 1.0f) <= 0.0f)
	{
		if (s_nativeRt.levelMesh.loaded)
		{
			NativeRt_FreeStatic();
			s_nativeRt.levelMesh.version++;
		}
		s_nativeRt.levelMesh.key = key;
		return 0;
	}
	return 1;
}

void NativeRt_SetStaticGeometry(u32 key, const float *triVerts, const u8 *triUv, const u32 *triTexture, const float *triColor, s32 triCount)
{
	struct NativeRtStatic *st = &s_nativeRt.levelMesh;
	NativeRt_FreeStatic();
	st->key = key;
	st->version++;
	memset(s_nativeRt.texAvgKeys, 0, sizeof(s_nativeRt.texAvgKeys));
	if ((triVerts == NULL) || (triCount <= 0))
	{
		return;
	}

	const u64 start = SDL_GetPerformanceCounter();
	st->tris = (struct NativeRtTri *)malloc(sizeof(struct NativeRtTri) * (size_t)triCount);
	st->index = (u32 *)malloc(sizeof(u32) * (size_t)triCount);
	st->nodes = (struct NativeRtNode *)malloc(sizeof(struct NativeRtNode) * (size_t)triCount * 2);
	st->triTexels = (float *)malloc(sizeof(float) * 4 * NATIVE_RT_TRI_TEXELS * (size_t)triCount);
	s32 texNeeded = 0;
	if ((triUv != NULL) && (triTexture != NULL) && s_nativeRt.cutouts)
	{
		for (s32 i = 0; i < triCount; i++)
		{
			texNeeded += (triTexture[i] != 0) ? 1 : 0;
		}
	}
	st->texTexels = (texNeeded > 0) ? (float *)malloc(sizeof(float) * 8 * (size_t)texNeeded) : NULL;
	if ((st->tris == NULL) || (st->index == NULL) || (st->nodes == NULL) || (st->triTexels == NULL) || ((texNeeded > 0) && (st->texTexels == NULL)))
	{
		Platform_LogWarn("[Special Nights] RT: out of memory for the level shadow mesh\n");
		NativeRt_FreeStatic();
		return;
	}

	s32 count = 0;
	for (s32 i = 0; i < triCount; i++)
	{
		const float *v = &triVerts[i * 9];
		struct NativeRtTri *tri = &st->tris[count];
		if (NativeRt_FillTri(tri, &v[0], &v[3], &v[6]))
		{
			tri->flags = NATIVE_RT_TRI_CASTS_SHADOW | NATIVE_RT_TRI_LEVEL;
			tri->owner = 0;
			tri->tex = -1;
			tri->emissive = 0.0f;
			for (int k = 0; k < 3; k++)
			{
				tri->color[k] = (triColor != NULL) ? SDL_clamp(triColor[i * 3 + k], 0.0f, 1.0f) : 0.4f;
			}
			if ((st->texTexels != NULL) && (triTexture[i] != 0))
			{
				tri->tex = st->texCount++;
				NativeRt_WriteTexRecord(&st->texTexels[tri->tex * 8], &triUv[i * 6], triTexture[i]);
				tri->flags |= NATIVE_RT_TRI_CUTOUT;
			}
			st->index[count] = (u32)count;
			count++;
		}
	}
	st->triCount = count;
	if (count == 0)
	{
		NativeRt_FreeStatic();
		return;
	}

	struct NativeRtBvhBuild bvh = {st->tris, st->index, st->nodes, 1, count * 2};
	NativeRt_BuildNode(&bvh, 0, 0, count, 0);
	st->nodeCount = bvh.nodeCount;
	NativeRt_WriteTriTexels(st->tris, st->index, count, st->triTexels, false);
	st->loaded = true;

	const f64 ms = (f64)(SDL_GetPerformanceCounter() - start) * 1000.0 / (f64)SDL_GetPerformanceFrequency();
	Platform_LogWarn("[Special Nights] RT: level shadow mesh %d triangles (%d see-through), %d BVH nodes, built in %.1f ms\n", (int)count,
	                 (int)st->texCount, (int)st->nodeCount, ms);
}

//--------------------------------------------------------------------------------------------
// Frame scene

// Owner tag the shaders compare (16 bits, exact in a float beside 8 flag bits):
// 0 for track geometry, else a hash of the instance.
internal u32 NativeRt_OwnerTag(u32 owner)
{
	if (owner == 0)
	{
		return 0;
	}
	const u32 tag = (owner ^ (owner >> 16)) & 0xffffu;
	return (tag != 0) ? tag : 1u;
}

// Lowest viewport that drew each owner (instance), so an instance seen by
// several players casts from one copy only.
internal u8 *NativeRt_OwnerSlot(u32 owner)
{
	u32 slot = (owner * 2654435761u) >> 21;
	for (int probe = 0; probe < NATIVE_RT_OWNER_SLOTS; probe++)
	{
		const u32 s = (slot + (u32)probe) & (NATIVE_RT_OWNER_SLOTS - 1);
		if (s_nativeRt.ownerKeys[s] == owner)
		{
			return &s_nativeRt.ownerViewport[s];
		}
		if (s_nativeRt.ownerKeys[s] == 0)
		{
			s_nativeRt.ownerKeys[s] = owner;
			s_nativeRt.ownerViewport[s] = 0xff;
			return &s_nativeRt.ownerViewport[s];
		}
	}
	return NULL;
}

void NativeRt_AddLight(const float *pos, float radius, const float *color, const float *spotDir, float spotCos, const void *owner)
{
	if (!s_nativeRt.enabled || (pos == NULL) || (color == NULL) || !(radius > 0.0f))
	{
		return;
	}
	// Same key as NativeRt_SetCaptureOwner, so the owner's own model can be told apart.
	u32 key = 0;
	if (owner != NULL)
	{
		key = ((u32)(uintptr_t)owner >> 2) & 0x00ffffffu;
		key = (key != 0) ? key : 1u;
	}
	for (s32 i = 0; (key != 0) && (i < s_nativeRt.lightCount); i++)
	{
		if (s_nativeRt.lights[i].ownerKey == key)
		{
			return;
		}
	}
	if (s_nativeRt.lightCount >= NATIVE_RT_LIGHT_CAPACITY)
	{
		return;
	}
	struct NativeRtLight *light = &s_nativeRt.lights[s_nativeRt.lightCount++];
	memcpy(light->pos, pos, sizeof(light->pos));
	memcpy(light->color, color, sizeof(light->color));
	light->radius = radius;
	light->ownerKey = key;
	if (spotDir != NULL)
	{
		const float len = sqrtf(spotDir[0] * spotDir[0] + spotDir[1] * spotDir[1] + spotDir[2] * spotDir[2]);
		for (int i = 0; i < 3; i++)
		{
			light->dir[i] = (len > 0.0f) ? spotDir[i] / len : 0.0f;
		}
		light->spotCos = spotCos;
	}
	else
	{
		light->dir[0] = light->dir[1] = light->dir[2] = 0.0f;
		light->spotCos = -2.0f;
	}
}

// The lights nearest to any player's camera, relative to their reach.
internal s32 NativeRt_PickLights(struct NativeRtScene *scene)
{
	float score[NATIVE_RT_LIGHT_CAPACITY];
	for (s32 i = 0; i < s_nativeRt.lightCount; i++)
	{
		const struct NativeRtLight *light = &s_nativeRt.lights[i];
		float best = 1e30f;
		for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
		{
			if (!NativeRt_ViewportValid(v))
			{
				continue;
			}
			const float *c = s_nativeRt.viewports[v].pos;
			const float dx = light->pos[0] - c[0], dy = light->pos[1] - c[1], dz = light->pos[2] - c[2];
			best = SDL_min(best, sqrtf(dx * dx + dy * dy + dz * dz) / light->radius);
		}
		score[i] = best;
	}

	s32 count = 0;
	b32 taken[NATIVE_RT_LIGHT_CAPACITY] = {0};
	while (count < NATIVE_RT_MAX_LIGHTS)
	{
		s32 pick = -1;
		for (s32 i = 0; i < s_nativeRt.lightCount; i++)
		{
			if (!taken[i] && ((pick < 0) || (score[i] < score[pick])))
			{
				pick = i;
			}
		}
		if ((pick < 0) || (score[pick] > 8.0f))
		{
			break;
		}
		taken[pick] = true;
		const struct NativeRtLight *light = &s_nativeRt.lights[pick];
		float *out = scene->lights[count++];
		out[0] = light->pos[0];
		out[1] = light->pos[1];
		out[2] = light->pos[2];
		out[3] = light->radius;
		out[4] = light->color[0];
		out[5] = light->color[1];
		out[6] = light->color[2];
		out[7] = (light->ownerKey != 0) ? (float)NativeRt_OwnerTag(light->ownerKey) : -1.0f;
		out[8] = light->dir[0];
		out[9] = light->dir[1];
		out[10] = light->dir[2];
		out[11] = light->spotCos;
	}
	return count;
}

int NativeRt_BuildScene(struct NativeRtScene *scene)
{
	if (!s_nativeRt.enabled || !s_nativeRt.allocated || !s_nativeRt.haveFrameParams || (s_nativeRt.triCount == 0))
	{
		return 0;
	}

	const u64 start = SDL_GetPerformanceCounter();
	memset(s_nativeRt.ownerKeys, 0, sizeof(s_nativeRt.ownerKeys));

	for (s32 i = 0; i < s_nativeRt.triCount; i++)
	{
		const struct NativeRtTri *tri = &s_nativeRt.tris[i];
		float *normal = &s_nativeRt.normalTexels[i * 4];
		normal[0] = tri->n[0];
		normal[1] = tri->n[1];
		normal[2] = tri->n[2];
		normal[3] = (float)((tri->flags & 0xffu) | (NativeRt_OwnerTag(tri->owner) << 8));

		if (((tri->flags & NATIVE_RT_TRI_CASTS_SHADOW) != 0) && (tri->owner != 0))
		{
			u8 *slot = NativeRt_OwnerSlot(tri->owner + 1u);
			const u8 vp = (u8)((tri->flags >> NATIVE_RT_TRI_VIEWPORT_SHIFT) & 3u);
			if ((slot != NULL) && (vp < *slot))
			{
				*slot = vp;
			}
		}
	}

	s_nativeRt.casterCount = 0;
	for (s32 i = 0; i < s_nativeRt.triCount; i++)
	{
		const struct NativeRtTri *tri = &s_nativeRt.tris[i];
		if ((tri->flags & NATIVE_RT_TRI_CASTS_SHADOW) == 0)
		{
			continue;
		}
		// Track pieces cast from every view (only without the level mesh);
		// instances from one copy.
		const u8 *slot = (tri->owner != 0) ? NativeRt_OwnerSlot(tri->owner + 1u) : NULL;
		const u8 vp = (u8)((tri->flags >> NATIVE_RT_TRI_VIEWPORT_SHIFT) & 3u);
		if ((slot == NULL) || (*slot == vp))
		{
			s_nativeRt.casterIndex[s_nativeRt.casterCount++] = (u32)i;
		}
	}

	const struct NativeRtStatic *st = &s_nativeRt.levelMesh;
	if ((s_nativeRt.casterCount == 0) && (!st->loaded || (st->triCount == 0)))
	{
		return 0;
	}

	s_nativeRt.nodeCount = 0;
	if (s_nativeRt.casterCount > 0)
	{
		struct NativeRtBvhBuild bvh = {s_nativeRt.tris, s_nativeRt.casterIndex, s_nativeRt.nodes, 1, NATIVE_RT_NODE_CAPACITY};
		NativeRt_BuildNode(&bvh, 0, 0, s_nativeRt.casterCount, 0);
		s_nativeRt.nodeCount = bvh.nodeCount;
		NativeRt_WriteTriTexels(s_nativeRt.tris, s_nativeRt.casterIndex, s_nativeRt.casterCount, s_nativeRt.triTexels, true);
	}

	s_nativeRt.statBuildTicks += SDL_GetPerformanceCounter() - start;
	s_nativeRt.statTris += (u32)s_nativeRt.triCount;
	s_nativeRt.statCasters += (u32)s_nativeRt.casterCount;
	if (s_nativeRt.captureLog != NULL)
	{
		s_nativeRt.statLogEntries += (u32)s_nativeRt.captureLog->count;
	}

	scene->nodeTexels = (const float *)s_nativeRt.nodes;
	scene->nodeCount = s_nativeRt.nodeCount;
	scene->triTexels = s_nativeRt.triTexels;
	scene->triCount = s_nativeRt.casterCount;
	scene->staticNodeTexels = st->loaded ? (const float *)st->nodes : NULL;
	scene->staticNodeCount = st->loaded ? st->nodeCount : 0;
	scene->staticTriTexels = st->loaded ? st->triTexels : NULL;
	scene->staticTriCount = st->loaded ? st->triCount : 0;
	scene->staticVersion = st->version;
	scene->texTexels = s_nativeRt.texTexels;
	scene->texCount = s_nativeRt.texCount;
	scene->staticTexTexels = st->loaded ? st->texTexels : NULL;
	scene->staticTexCount = st->loaded ? st->texCount : 0;
	scene->normalTexels = s_nativeRt.normalTexels;
	scene->normalCount = s_nativeRt.triCount;
	scene->sunDir[0] = s_nativeRt.sunDir[0];
	scene->sunDir[1] = s_nativeRt.sunDir[1];
	scene->sunDir[2] = s_nativeRt.sunDir[2];
	scene->sunEnabled = s_nativeRt.sunEnabled;
	scene->aoRadius = s_nativeRt.aoRadius;
	scene->bounceRange = s_nativeRt.bounceRange;
	scene->night = s_nativeRt.night ? 1.0f : 0.0f;
	memcpy(scene->sunColor, s_nativeRt.sunColor, sizeof(scene->sunColor));
	memcpy(scene->skyColor, s_nativeRt.skyColor, sizeof(scene->skyColor));
	memcpy(scene->groundColor, s_nativeRt.groundColor, sizeof(scene->groundColor));
	scene->up[0] = 0.0f;
	scene->up[1] = s_nativeRt.upSign;
	scene->up[2] = 0.0f;
	scene->lightCount = NativeRt_PickLights(scene);
	for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
	{
		const struct NativeRtViewport *vp = &s_nativeRt.viewports[NativeRt_ViewportValid(v) ? v : 0];
		memcpy(scene->viewToWorld[v], vp->viewToWorld, sizeof(scene->viewToWorld[v]));
		memcpy(scene->viewPos[v], vp->pos, sizeof(scene->viewPos[v]));
	}
	return 1;
}

void NativeRt_ReportStats(int pixelsLit)
{
	(void)pixelsLit;
	if (!s_nativeRt.enabled)
	{
		return;
	}

	if (++s_nativeRt.statsFrames < NATIVE_RT_STATS_INTERVAL)
	{
		return;
	}

	const f64 frames = (f64)s_nativeRt.statsFrames;
	const f64 buildMs = (f64)s_nativeRt.statBuildTicks * 1000.0 / (f64)SDL_GetPerformanceFrequency() / frames;
	const f64 hitRate = (s_nativeRt.statLookups > 0) ? 100.0 * (f64)s_nativeRt.statHits / (f64)s_nativeRt.statLookups : 0.0;
	Platform_LogWarn("[Special Nights] RT: %.0f tris/frame (%.0f dynamic casters, %d level), %.0f projections/frame, vertex match %.1f%%, BVH build "
	                 "%.2f ms, sun %s, AO radius %.0f\n",
	                 (f64)s_nativeRt.statTris / frames, (f64)s_nativeRt.statCasters / frames, (int)s_nativeRt.levelMesh.triCount,
	                 (f64)s_nativeRt.statLogEntries / frames, hitRate, buildMs, s_nativeRt.sunEnabled > 0.0f ? "on" : "off", (f64)s_nativeRt.aoRadius);

	s_nativeRt.statsFrames = 0;
	s_nativeRt.statLookups = 0;
	s_nativeRt.statHits = 0;
	s_nativeRt.statBuildTicks = 0;
	s_nativeRt.statTris = 0;
	s_nativeRt.statCasters = 0;
	s_nativeRt.statLogEntries = 0;
}

void NativeRt_EndFrame(void)
{
	s_nativeRt.triCount = 0;
	s_nativeRt.texCount = 0;
	s_nativeRt.lightCount = 0;
	s_nativeRt.skyCount = 0;
	s_nativeRt.skyOpen = 0;
	if ((s_nativeRt.frame % 600u) == 599u)
	{
		// VRAM changes now and then (menus, animated textures): refresh colours.
		memset(s_nativeRt.texAvgKeys, 0, sizeof(s_nativeRt.texAvgKeys));
	}
	s_nativeRt.frame++;
	if (s_nativeRt.captureFrame != s_nativeRt.frame)
	{
		// No capture happened in the frame that just ended.
		s_nativeRt.haveFrameParams = false;
	}
}
