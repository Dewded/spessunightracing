#include "platform/native_rt.h"

#include <macros.h>
#include <platform/native_log.h>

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

// PushBuffer.c squashes view-space Y by 0x360/0x600 for the PS1's non-square
// pixels. RT works in metric view space, so undo it.
#define NATIVE_RT_VIEW_Y_UNSCALE  (1536.0f / 864.0f)

// Default sun: 35 degrees azimuth, 55 degrees above the horizon.
#define NATIVE_RT_SUN_AZIMUTH_DEG   35.0f
#define NATIVE_RT_SUN_ELEVATION_DEG 55.0f

struct NativeRtLogEntry
{
	u32 sxy;
	u32 cursor;
	s32 next;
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
};

struct NativeRtNode
{
	float bmin[3];
	float a; // interior: left child index (right = left + 1); leaf: first triangle
	float bmax[3];
	float b; // interior: 0; leaf: triangle count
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
	b32 filter;
	u32 frame;
	u32 captureFrame;
	struct NativeRtLog *captureLog;
	void *const *cursorPtr;
	s32 level;
	float upSign;

	// Frame parameters from the first capture of the frame.
	float sunDir[3];
	float sunEnabled;
	float aoRadius;
	b32 haveFrameParams;

	// Triangles collected while the GPU parses the frame.
	struct NativeRtTri *tris;
	s32 triCount;

	// Scene build output.
	u32 *casterIndex;
	s32 casterCount;
	struct NativeRtNode *nodes;
	s32 nodeCount;
	float *triTexels;
	float *normalTexels;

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
global_variable struct NativeRtState s_nativeRt = {.level = -1, .upSign = 1.0f, .filter = 1};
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
	s_nativeRt.triTexels = (float *)malloc(sizeof(float) * 12 * NATIVE_RT_TRI_CAPACITY);
	s_nativeRt.normalTexels = (float *)malloc(sizeof(float) * 4 * NATIVE_RT_TRI_CAPACITY);

	b32 ok = (s_nativeRt.tris != NULL) && (s_nativeRt.casterIndex != NULL) && (s_nativeRt.nodes != NULL) && (s_nativeRt.triTexels != NULL) &&
	         (s_nativeRt.normalTexels != NULL);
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
	g_nativeRtCaptureActive = 0;
	s_nativeRt.windowOpen = false;
	Platform_LogWarn("[Special Nights] RT lighting: %s\n", s_nativeRt.enabled ? "on" : "off");
}

void NativeRt_CycleView(void)
{
	static const char *s_viewNames[NATIVE_RT_VIEW_COUNT] = {"lit", "lighting only", "3D coverage", "normals"};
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

internal void NativeRt_SetFrameParams(const s16 *m, s32 levelId, s32 cameraToPlayerDistance)
{
	if (levelId != s_nativeRt.level)
	{
		// The world-up axis: R * (0, 1, 0) is the matrix's middle column. View
		// space Y points down, so world +Y is up when its view Y is negative.
		s_nativeRt.level = levelId;
		s_nativeRt.upSign = (m[4] < 0) ? 1.0f : -1.0f;
	}

	const float deg = 3.14159265f / 180.0f;
	const float az = NativeRt_EnvFloat("CTR_RT_SUN_AZIMUTH", NATIVE_RT_SUN_AZIMUTH_DEG) * deg;
	const float el = NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", NATIVE_RT_SUN_ELEVATION_DEG) * deg;
	const float world[3] = {cosf(el) * cosf(az), s_nativeRt.upSign * sinf(el), cosf(el) * sinf(az)};

	float view[3];
	for (int row = 0; row < 3; row++)
	{
		view[row] = ((float)m[row * 3 + 0] * world[0] + (float)m[row * 3 + 1] * world[1] + (float)m[row * 3 + 2] * world[2]) / 4096.0f;
	}
	const float len = sqrtf(view[0] * view[0] + view[1] * view[1] + view[2] * view[2]);
	if (len > 1e-6f)
	{
		view[0] /= len;
		view[1] /= len;
		view[2] /= len;
	}
	else
	{
		view[0] = 0.0f;
		view[1] = -1.0f;
		view[2] = 0.0f;
	}

	s_nativeRt.sunDir[0] = view[0];
	s_nativeRt.sunDir[1] = view[1];
	s_nativeRt.sunDir[2] = view[2];

	float sunOverride = NativeRt_EnvFloat("CTR_RT_SUN", -1.0f);
	s_nativeRt.sunEnabled = (sunOverride >= 0.0f) ? (sunOverride > 0.0f ? 1.0f : 0.0f) : (float)NativeRt_LevelHasSun(levelId);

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
	s_nativeRt.haveFrameParams = true;
}

void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, const s16 *worldToView3x3, s32 levelId,
                           s32 cameraToPlayerDistance)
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
		NativeRt_SetFrameParams(worldToView3x3, levelId, cameraToPlayerDistance);
	}

	s_nativeRt.cursorPtr = (void *const *)primMemCursorPtr;
	s_nativeRt.windowOpen = true;
	s_nativeRt.filter = 1;
	g_nativeRtCaptureActive = 1;
}

void NativeRt_EndCapture(void)
{
	s_nativeRt.windowOpen = false;
	g_nativeRtCaptureActive = 0;
}

void NativeRt_SetCaptureFilter(int capture)
{
	if (!s_nativeRt.windowOpen)
	{
		return;
	}
	s_nativeRt.filter = capture;
	g_nativeRtCaptureActive = capture ? 1 : 0;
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

	const s32 index = log->count++;
	struct NativeRtLogEntry *entry = &log->entries[index];
	entry->sxy = sxy;
	entry->cursor = (u32)(uintptr_t)*s_nativeRt.cursorPtr;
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

int NativeRt_LookupVertex(const void *xyAddr, float *outPos)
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
			s_nativeRt.statHits++;
			return 1;
		}
		index = entry->next;
	}

	return 0;
}

u32 NativeRt_AddTriangle(const float *p0, const float *p1, const float *p2, u32 flags)
{
	if (s_nativeRt.triCount >= NATIVE_RT_TRI_CAPACITY)
	{
		return 0;
	}

	struct NativeRtTri *tri = &s_nativeRt.tris[s_nativeRt.triCount];
	float n[3];
	for (int i = 0; i < 3; i++)
	{
		tri->v0[i] = p0[i];
		tri->e1[i] = p1[i] - p0[i];
		tri->e2[i] = p2[i] - p0[i];
	}
	n[0] = tri->e1[1] * tri->e2[2] - tri->e1[2] * tri->e2[1];
	n[1] = tri->e1[2] * tri->e2[0] - tri->e1[0] * tri->e2[2];
	n[2] = tri->e1[0] * tri->e2[1] - tri->e1[1] * tri->e2[0];
	const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
	if (!(len > 1e-4f))
	{
		return 0;
	}

	// Face the camera (at the view-space origin).
	const float facing = (n[0] * p0[0] + n[1] * p0[1] + n[2] * p0[2]) > 0.0f ? -1.0f : 1.0f;
	for (int i = 0; i < 3; i++)
	{
		tri->n[i] = n[i] * facing / len;
		const float a = p0[i];
		const float b = p1[i];
		const float c = p2[i];
		tri->bmin[i] = SDL_min(a, SDL_min(b, c));
		tri->bmax[i] = SDL_max(a, SDL_max(b, c));
		tri->centroid[i] = (a + b + c) * (1.0f / 3.0f);
	}
	tri->flags = flags;

	s_nativeRt.triCount++;
	return (u32)s_nativeRt.triCount;
}

//--------------------------------------------------------------------------------------------
// BVH (binned SAH over the shadow-casting triangles)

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

internal void NativeRt_BuildNode(s32 nodeIndex, s32 first, s32 count, int depth)
{
	struct NativeRtNode *node = &s_nativeRt.nodes[nodeIndex];
	float cmin[3];
	float cmax[3];
	NativeRt_BoundsReset(node->bmin, node->bmax);
	NativeRt_BoundsReset(cmin, cmax);
	for (s32 i = first; i < first + count; i++)
	{
		const struct NativeRtTri *tri = &s_nativeRt.tris[s_nativeRt.casterIndex[i]];
		NativeRt_BoundsGrow(node->bmin, node->bmax, tri->bmin, tri->bmax);
		NativeRt_BoundsGrow(cmin, cmax, tri->centroid, tri->centroid);
	}

	node->a = (float)first;
	node->b = (float)count;
	if ((count <= NATIVE_RT_LEAF_SIZE) || (depth >= 48) || (s_nativeRt.nodeCount + 2 > NATIVE_RT_NODE_CAPACITY))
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
		const struct NativeRtTri *tri = &s_nativeRt.tris[s_nativeRt.casterIndex[i]];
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
		const struct NativeRtTri *tri = &s_nativeRt.tris[s_nativeRt.casterIndex[lo]];
		int b = (int)((tri->centroid[axis] - cmin[axis]) * scale);
		b = SDL_clamp(b, 0, NATIVE_RT_BIN_COUNT - 1);
		if (b <= bestSplit)
		{
			lo++;
		}
		else
		{
			const u32 swap = s_nativeRt.casterIndex[lo];
			s_nativeRt.casterIndex[lo] = s_nativeRt.casterIndex[hi];
			s_nativeRt.casterIndex[hi] = swap;
			hi--;
		}
	}

	const s32 leftCountFinal = lo - first;
	if ((leftCountFinal == 0) || (leftCountFinal == count))
	{
		return;
	}

	const s32 leftChild = s_nativeRt.nodeCount;
	s_nativeRt.nodeCount += 2;
	node->a = (float)leftChild;
	node->b = 0.0f;

	NativeRt_BuildNode(leftChild, first, leftCountFinal, depth + 1);
	NativeRt_BuildNode(leftChild + 1, lo, count - leftCountFinal, depth + 1);
}

int NativeRt_BuildScene(struct NativeRtScene *scene)
{
	if (!s_nativeRt.enabled || !s_nativeRt.allocated || !s_nativeRt.haveFrameParams || (s_nativeRt.triCount == 0))
	{
		return 0;
	}

	const u64 start = SDL_GetPerformanceCounter();

	s_nativeRt.casterCount = 0;
	for (s32 i = 0; i < s_nativeRt.triCount; i++)
	{
		const struct NativeRtTri *tri = &s_nativeRt.tris[i];
		float *normal = &s_nativeRt.normalTexels[i * 4];
		normal[0] = tri->n[0];
		normal[1] = tri->n[1];
		normal[2] = tri->n[2];
		normal[3] = (float)tri->flags;

		if ((tri->flags & NATIVE_RT_TRI_CASTS_SHADOW) != 0)
		{
			s_nativeRt.casterIndex[s_nativeRt.casterCount++] = (u32)i;
		}
	}

	// Nothing to cast shadows with (never seen on a track): present unlit.
	if (s_nativeRt.casterCount == 0)
	{
		return 0;
	}

	s_nativeRt.nodeCount = 1;
	NativeRt_BuildNode(0, 0, s_nativeRt.casterCount, 0);

	for (s32 i = 0; i < s_nativeRt.casterCount; i++)
	{
		const u32 id = s_nativeRt.casterIndex[i];
		const struct NativeRtTri *tri = &s_nativeRt.tris[id];
		float *texel = &s_nativeRt.triTexels[i * 12];
		texel[0] = tri->v0[0];
		texel[1] = tri->v0[1];
		texel[2] = tri->v0[2];
		texel[3] = (float)(id + 1);
		texel[4] = tri->e1[0];
		texel[5] = tri->e1[1];
		texel[6] = tri->e1[2];
		texel[7] = 0.0f;
		texel[8] = tri->e2[0];
		texel[9] = tri->e2[1];
		texel[10] = tri->e2[2];
		texel[11] = 0.0f;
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
	scene->normalTexels = s_nativeRt.normalTexels;
	scene->normalCount = s_nativeRt.triCount;
	scene->sunDir[0] = s_nativeRt.sunDir[0];
	scene->sunDir[1] = s_nativeRt.sunDir[1];
	scene->sunDir[2] = s_nativeRt.sunDir[2];
	scene->sunEnabled = s_nativeRt.sunEnabled;
	scene->aoRadius = s_nativeRt.aoRadius;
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
	Platform_LogWarn("[Special Nights] RT: %.0f tris/frame (%.0f casters), %.0f projections/frame, vertex match %.1f%%, BVH build %.2f ms, sun %s, AO radius "
	                 "%.0f\n",
	                 (f64)s_nativeRt.statTris / frames, (f64)s_nativeRt.statCasters / frames, (f64)s_nativeRt.statLogEntries / frames, hitRate, buildMs,
	                 s_nativeRt.sunEnabled > 0.0f ? "on" : "off", (f64)s_nativeRt.aoRadius);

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
	s_nativeRt.frame++;
	if (s_nativeRt.captureFrame != s_nativeRt.frame)
	{
		// No capture happened in the frame that just ended.
		s_nativeRt.haveFrameParams = false;
	}
}
