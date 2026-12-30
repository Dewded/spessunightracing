#include "platform/native_rt.h"

#include <macros.h>
#include <platform/native_draw.h>
#include <platform/native_log.h>
#include <platform/native_prefetch.h>
#include <psx/gtereg.h>

#include <SDL3/SDL.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Projection log: one per prim buffer (the game double-buffers them), so a
// frame's polygons can still be matched while the next frame starts logging.
#define NATIVE_RT_LOG_CAPACITY          (1 << 18)
#define NATIVE_RT_HASH_BITS             16
#define NATIVE_RT_HASH_SIZE             (1 << NATIVE_RT_HASH_BITS)
#define NATIVE_RT_CHAIN_WALK_MAX        512
#define NATIVE_RT_LOG_PIECES            (1 << 15)
#define NATIVE_RT_LOG_BACK              32
#define NATIVE_RT_TRI_CAPACITY          (1 << 17)
#define NATIVE_RT_LEAF_SIZE             4
#define NATIVE_RT_BIN_COUNT             12
#define NATIVE_RT_STATS_INTERVAL        600
#define NATIVE_RT_OWNER_SLOTS           2048
#define NATIVE_RT_TEXAVG_SLOTS          16384 // four views see thousands of textures at once
#define NATIVE_RT_TEXAVG_WAYS           4
#define NATIVE_RT_LOG_WINDOWS           64
#define NATIVE_RT_CASTER_RECTS          2048
#define NATIVE_RT_LATE_SECONDS          10
#define NATIVE_RT_TEXAVG_REFRESH        600 // frames
#define NATIVE_RT_LIGHT_CAPACITY        128
#define NATIVE_RT_PAD_CAPACITY          512
#define NATIVE_RT_PAD_LIGHTS            64
#define NATIVE_RT_TINT_RANGES           16
#define NATIVE_RT_MODEL_CAPACITY        1024
#define NATIVE_RT_MODEL_TRI_CAPACITY    (1 << 16)
#define NATIVE_RT_SHAPE_CAPACITY        1024

// The sun's disc at SOFT EDGES 100%: 1 degree to its rim, wider than the
// real one so that its soft edges show at PS1 scale.
#define NATIVE_RT_SUN_DISC              0.0175f

// PushBuffer.c squashes view-space Y by 0x360/0x600 for the PS1's non-square
// pixels. RT works in metric view space, so undo it.
#define NATIVE_RT_VIEW_Y_UNSCALE        (1536.0f / 864.0f)

// Default sun: 35 degrees azimuth, 55 degrees above the horizon. The moon
// (night mode) sits lower, from another side.
#define NATIVE_RT_SUN_AZIMUTH_DEG       35.0f
#define NATIVE_RT_SUN_ELEVATION_DEG     70.0f
#define NATIVE_RT_DAY_SKY               2.0f
#define NATIVE_RT_MOON_AZIMUTH_DEG      200.0f
#define NATIVE_RT_MOON_ELEVATION_DEG    38.0f

// Level quads left out of the static shadow mesh by default: flag 0x0001
// (invisible in community level docs), 0x8000 (invisible triggers) and
// 0x0200 (kill planes under the track).
#define NATIVE_RT_LEVEL_EXCLUDE_DEFAULT 0x8201u

// Log entry info: viewport in bits 0-1, level geometry in bit 2, glowing
// owner in bit 3, drawn away from its true screen position in bit 4, drawn from
// model data in bit 5, turned to the camera in bit 6, owner key (instance) from
// bit 8.
#define NATIVE_RT_INFO_VIEWPORT_MASK    3u
#define NATIVE_RT_INFO_LEVEL            4u
#define NATIVE_RT_INFO_EMISSIVE         8u
#define NATIVE_RT_INFO_CLAMPED          16u
#define NATIVE_RT_INFO_MODEL            32u
#define NATIVE_RT_INFO_FACING           64u
#define NATIVE_RT_INFO_COARSE           128u
#define NATIVE_RT_INFO_OWNER_SHIFT      8

#define NATIVE_RT_GPU_PARTS             5
#define NATIVE_RT_GPU_REPORTS           8 // between two frames

struct NativeRtLogEntry
{
	u32 cursor;
	s32 next;
	u32 info;
	float pos[3];
};

struct NativeRtLog
{
	struct NativeRtLogEntry *entries;
	u32 *sxy; // of each entry, side by side: that is what gets searched
	s32 count;
	u32 frame;
	uintptr_t primStart;
	uintptr_t primEnd;
	// Where each capture window's polygons begin. Split screen uses the same screen
	// positions once per view: an entry is only looked for in its own window.
	uintptr_t windowStart[NATIVE_RT_LOG_WINDOWS];
	s32 windowFirst[NATIVE_RT_LOG_WINDOWS]; // and its first entry
	s32 windowCount;
	s32 heads[NATIVE_RT_HASH_SIZE];
	// The corners of a polygon are mostly among the last few logged before it. For each
	// piece of the prim buffer: how many entries there were when the game came to it.
	s32 upTo[NATIVE_RT_LOG_PIECES + 1];
	s32 pieceShift;
	s32 pieces; // written so far
	u32 lastCursor;
	b32 inOrder; // the game went through the prim buffer from start to end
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
	s32 tex;        // texture record, or -1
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

// A model handed over for this frame.
struct NativeRtModel
{
	const void *shape;
	s32 first; // into modelTris
	s32 count;
	float bmin[3];
	float bmax[3];
	s32 node; // where its root lands in the frame's BVH
};

// The BVH layout of a model, kept between frames: the order of its triangles
// and its nodes (a and b as in NativeRtNode, counted from 0). Bounds are worked
// out anew for each pose.
struct NativeRtShape
{
	const void *key;
	s32 triCount;
	u32 *order;
	float *links; // a, b per node
	s32 nodeCount;
};

struct NativeRtViewport
{
	u32 stamp; // frame + 1 when registered this frame
	float viewToWorld[9];
	float pos[3];
	u32 gteWords[8];   // the view matrix as the track renderer loads it into the GTE
	float levelFix[9]; // undoes that matrix's rounding: see NativeRt_FixLevelView
	float levelOffset[3];
	float worldToView[9];
	float projOfs[2]; // GTE screen offset and projection distance (H), from the last track or clamped vertex
	float projDist;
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
	u32 sourceKey;
	s32 pad; // 1 + the pad it shines from, whose colour the drawing knows; or 0
};

// Boost pad quads that touch, as one light.
struct NativeRtPadLight
{
	float bmin[3];
	float bmax[3];
	float normal[3];
	float color[3];
	float seenColor[3]; // summed over the pad's triangles drawn this frame
	s32 seenCount;
};

// platform/native_rt_track.c: what the track says about light.
struct NativeRtGlowFace;
internal const struct NativeRtGlowFace *NativeRt_FindGlow(const struct NativeRtTri *tri);
internal struct NativeRtPadLight *NativeRt_GlowPad(const struct NativeRtGlowFace *glow);
internal void NativeRt_PlaceLamps(void);
internal void NativeRt_AddLamps(void);
internal float NativeRt_Distance(const float *a, const float *b);

// The texture on a model's triangle.
struct NativeRtModelSkin
{
	u32 tpageClut; // 0: none
	u8 uv[6];
};

// All the game says about a frame. The drawing works from a copy of its own: by then the
// game may be busy with the next one.
struct NativeRtFrame
{
	u32 number;
	s32 level;
	float upSign;
	struct NativeRtViewport viewports[NATIVE_RT_MAX_VIEWPORTS];

	// From the first capture of the frame.
	float sunDir[3];
	float sunEnabled;
	float sunStatic;
	float sunColor[3];
	float shadowDepth;
	float shadowSoft;
	float skyColor[3];
	float groundColor[3];
	float ambientFloor[3];
	float glow;
	float lampStrength;
	float lampFinder; // how unsure a lamp may be, 0-1
	float bounceStrength;
	float bounceRange;
	float sceneScale;
	b32 haveFrameParams;
	float share; // of a step of the game that this picture is, for what goes on with each

	struct NativeRtLight lights[NATIVE_RT_LIGHT_CAPACITY];
	s32 lightCount;
	uintptr_t tintStart[NATIVE_RT_TINT_RANGES];
	uintptr_t tintEnd[NATIVE_RT_TINT_RANGES];
	s32 tintKind[NATIVE_RT_TINT_RANGES];
	s32 tintCount;

	// Whole models. Their triangles stay where they are, see modelTris in NativeRtState.
	struct NativeRtTri *modelTris;
	struct NativeRtModelSkin *modelSkins;
	s32 modelTriCount;
	struct NativeRtModel models[NATIVE_RT_MODEL_CAPACITY + 1]; // and the captured casters
	s32 modelCount;
	u32 modelOwners[NATIVE_RT_OWNER_SLOTS];

	// Filled in when it is handed over.
	b32 enabled;
	b32 night;
	b32 nightSky; // it is drawn dark, by
	float nightSkyScale[3];
	s32 view;
	s32 step;
	s32 bounces;
	const struct NativeRtLog *log; // what the game projected, or NULL
};

// The game's side: settings, and the frame it is building.
struct NativeRtState
{
	b32 enabled;
	b32 allocated;
	b32 allocFailed;
	b32 rendererReady;
	s32 view;
	struct NativeRtFrame next;

	// Capture.
	b32 windowOpen;
	s32 captureKind;
	s32 captureViewport;
	u32 captureOwner;
	u32 captureOwnerFlags;
	float captureScale;
	b32 captureCoarse;
	float vertexScale[3];
	u32 captureFrame;
	struct NativeRtLog *captureLog;
	void *const *cursorPtr;
	s32 gteMatchCache;
	u32 projInfo; // of the corners the GTE is projecting
	float projOfs[2];
	float projDist;
	u32 gteMatchWords[8];

	// One for the frame being built, one for the frame being drawn.
	struct NativeRtTri *modelTris[2];
	struct NativeRtModelSkin *modelSkins[2];

	// Settings.
	s32 lookLevel; // the level the looks below were set for
	b32 lookSet[2];
	struct NativeRtLook looks[2]; // day, night
	b32 bounceLevelSet;
	s32 bounceLevel;
	s32 quality; // enum NativeRtQualityMode

	// AUTO quality.
	s32 autoStep;
	u32 autoChanged;  // the frame it last changed
	u32 autoPatience; // frames to stay well under budget before trying more
	u32 autoCalm;     // frames it has been so
	b32 autoRaised;   // the last change was up
	float autoLate;   // the share of late frames lately

	// Timings.
	struct NativeRtTimings timings; // running averages
	u64 frameTicks;
	u64 waitTicks;
	float worst[2]; // this second and the last
	u8 lateBySecond[NATIVE_RT_LATE_SECONDS];
	s32 pictures; // for each step of the game, 0: one

	// Night mode.
	b32 night;
	b32 enabledByNight;
	b32 enableWhenReady;
	uintptr_t tintOpen;
	s32 tintOpenKind;
};

// The drawing's side. The game only gets at it between two pictures: after NativeDraw_Wait.
struct NativeRtDraw
{
	struct NativeRtFrame now;

	// From the tracks' own projections to the display.
	float drawOfs[NATIVE_RT_MAX_VIEWPORTS][2];
	u32 drawOfsStamp[NATIVE_RT_MAX_VIEWPORTS];

	// Boost pads of the level.
	struct NativeRtPad pads[NATIVE_RT_PAD_CAPACITY];
	s32 padCount;
	struct NativeRtPadLight padLights[NATIVE_RT_PAD_LIGHTS];
	s32 padLightCount;

	// Average texture colours of recently drawn polygons, by texture and UVs.
	u64 texAvgKeys[NATIVE_RT_TEXAVG_SLOTS];
	float texAvg[NATIVE_RT_TEXAVG_SLOTS][3];
	u8 texHoles[NATIVE_RT_TEXAVG_SLOTS]; // has see-through texels

	// Triangles collected while the GPU parses the frame.
	struct NativeRtTri *tris;
	s32 triCount;
	float *texTexels;
	s32 texCount;
	s32 skinned; // of the models' triangles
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

	// The BVH layouts to build the models by.
	s32 modelOrder[NATIVE_RT_MODEL_CAPACITY + 1]; // scratch for the BVH over them
	float casterRects[NATIVE_RT_CASTER_RECTS][4];
	struct NativeRtLight lastLights[NATIVE_RT_LIGHT_CAPACITY]; // the last frame's
	s32 lastLightCount;
	struct NativeRtShape shapes[NATIVE_RT_SHAPE_CAPACITY];
	u32 *shapeIndex; // scratch for a new layout
	struct NativeRtNode *shapeNodes;

	// News for the game's side.
	float gpuTimes[NATIVE_RT_GPU_REPORTS][NATIVE_RT_GPU_PARTS];
	s32 gpuReports;
	b32 failed;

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
global_variable struct NativeRtState s_nativeRt = {
    .next = {.level = -1, .upSign = 1.0f}, .lookLevel = -1, .gteMatchCache = -1, .captureScale = 1.0f, .vertexScale = {1.0f, 1.0f, 1.0f}};
global_variable struct NativeRtDraw s_nativeRtDraw = {.now = {.level = -1, .upSign = 1.0f}};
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

	NativeDraw_Wait();
	for (int i = 0; i < 2; i++)
	{
		s_nativeRt.modelTris[i] = (struct NativeRtTri *)malloc(sizeof(struct NativeRtTri) * NATIVE_RT_MODEL_TRI_CAPACITY);
		s_nativeRt.modelSkins[i] = (struct NativeRtModelSkin *)malloc(sizeof(struct NativeRtModelSkin) * NATIVE_RT_MODEL_TRI_CAPACITY);
		s_nativeRtLogs[i] = (struct NativeRtLog *)calloc(1, sizeof(struct NativeRtLog));
		if (s_nativeRtLogs[i] != NULL)
		{
			s_nativeRtLogs[i]->entries = (struct NativeRtLogEntry *)malloc(sizeof(struct NativeRtLogEntry) * NATIVE_RT_LOG_CAPACITY);
			s_nativeRtLogs[i]->sxy = (u32 *)malloc(sizeof(u32) * NATIVE_RT_LOG_CAPACITY);
		}
	}
	s_nativeRtDraw.tris = (struct NativeRtTri *)malloc(sizeof(struct NativeRtTri) * NATIVE_RT_TRI_CAPACITY);
	s_nativeRtDraw.casterIndex = (u32 *)malloc(sizeof(u32) * NATIVE_RT_TRI_CAPACITY);
	const size_t casters = NATIVE_RT_TRI_CAPACITY + NATIVE_RT_MODEL_TRI_CAPACITY;
	s_nativeRtDraw.nodes = (struct NativeRtNode *)malloc(sizeof(struct NativeRtNode) * (2 * casters + 2 * NATIVE_RT_MODEL_CAPACITY));
	s_nativeRtDraw.triTexels = (float *)malloc(sizeof(float) * 4 * NATIVE_RT_TRI_TEXELS * casters);
	s_nativeRt.next.modelTris = s_nativeRt.modelTris[0];
	s_nativeRt.next.modelSkins = s_nativeRt.modelSkins[0];
	s_nativeRtDraw.shapeIndex = (u32 *)malloc(sizeof(u32) * NATIVE_RT_MODEL_TRI_CAPACITY);
	s_nativeRtDraw.shapeNodes = (struct NativeRtNode *)malloc(sizeof(struct NativeRtNode) * 2 * NATIVE_RT_MODEL_TRI_CAPACITY);
	s_nativeRtDraw.normalTexels = (float *)malloc(sizeof(float) * 4 * NATIVE_RT_TRI_CAPACITY);
	s_nativeRtDraw.texTexels = (float *)malloc(sizeof(float) * 8 * casters);
	s_nativeRtDraw.cutouts = NativeRt_EnvFloat("CTR_RT_CUTOUTS", 1.0f) > 0.0f;

	b32 ok = (s_nativeRtDraw.tris != NULL) && (s_nativeRtDraw.casterIndex != NULL) && (s_nativeRtDraw.nodes != NULL) && (s_nativeRtDraw.triTexels != NULL) &&
	         (s_nativeRtDraw.normalTexels != NULL) && (s_nativeRtDraw.texTexels != NULL) && (s_nativeRtDraw.shapeIndex != NULL) &&
	         (s_nativeRtDraw.shapeNodes != NULL);
	for (int i = 0; i < 2; i++)
	{
		ok = ok && (s_nativeRtLogs[i] != NULL) && (s_nativeRtLogs[i]->entries != NULL) && (s_nativeRtLogs[i]->sxy != NULL) &&
		     (s_nativeRt.modelTris[i] != NULL) && (s_nativeRt.modelSkins[i] != NULL);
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

int NativeRt_IsEnabledByNight(void)
{
	return s_nativeRt.enabled && s_nativeRt.enabledByNight;
}

int NativeRt_IsAvailable(void)
{
	return s_nativeRt.rendererReady;
}

void NativeRt_SetEnabled(int on)
{
	const b32 enabled = on && NativeRt_Allocate();
	if (enabled != s_nativeRt.enabled)
	{
		g_nativeRtCaptureActive = 0;
		s_nativeRt.windowOpen = false;
	}
	s_nativeRt.enabled = enabled;
	s_nativeRt.enabledByNight = false;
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
	Platform_LogWarn("[Special Nights] Night: %s%s\n", on ? "on" : "off",
	                 (on && !s_nativeRt.enabled && !s_nativeRt.enableWhenReady) ? " (RT unavailable)" : "");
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
	return s_nativeRt.next.sceneScale;
}

internal void NativeRt_SetColor(float *out, float r, float g, float b);

internal void NativeRt_NightSkyScale(float *outScale)
{
	// Deep blue; CTR_RT_NIGHT_SKY scales it, and so does the night's sky setting.
	struct NativeRtLook look;
	NativeRt_GetLook(s_nativeRt.next.level, 1, &look);
	const float k = NativeRt_EnvFloat("CTR_RT_NIGHT_SKY", 1.0f) * look.sky;
	NativeRt_SetColor(outScale, 0.25f * k, 0.30f * k, 0.48f * k);
}

void NativeRt_BeginNightTint(const void *primCursor, int kind)
{
	s_nativeRt.tintOpen = NativeRt_NightActive() ? (uintptr_t)primCursor : 0;
	s_nativeRt.tintOpenKind = kind;
}

void NativeRt_EndNightTint(const void *primCursor)
{
	const uintptr_t start = s_nativeRt.tintOpen;
	s_nativeRt.tintOpen = 0;
	if ((start == 0) || ((uintptr_t)primCursor <= start) || (s_nativeRt.next.tintCount >= NATIVE_RT_TINT_RANGES))
	{
		return;
	}
	s_nativeRt.next.tintStart[s_nativeRt.next.tintCount] = start;
	s_nativeRt.next.tintEnd[s_nativeRt.next.tintCount] = (uintptr_t)primCursor;
	s_nativeRt.next.tintKind[s_nativeRt.next.tintCount] = s_nativeRt.tintOpenKind;
	s_nativeRt.next.tintCount++;
}

int NativeRt_DrawnNight(float *outScale)
{
	if (s_nativeRtDraw.now.nightSky)
	{
		memcpy(outScale, s_nativeRtDraw.now.nightSkyScale, sizeof(s_nativeRtDraw.now.nightSkyScale));
	}
	return s_nativeRtDraw.now.nightSky;
}

int NativeRt_NightTint(const void *prim, int additive, float *outScale)
{
	const uintptr_t addr = (uintptr_t)prim;
	for (s32 i = 0; i < s_nativeRtDraw.now.tintCount; i++)
	{
		if ((addr < s_nativeRtDraw.now.tintStart[i]) || (addr >= s_nativeRtDraw.now.tintEnd[i]))
		{
			continue;
		}
		if (s_nativeRtDraw.now.tintKind[i] == NATIVE_RT_TINT_SKY)
		{
			memcpy(outScale, s_nativeRtDraw.now.nightSkyScale, sizeof(s_nativeRtDraw.now.nightSkyScale));
			return 1;
		}
		if (additive)
		{
			return 0;
		}
		NativeRt_SetColor(outScale, 0.42f, 0.47f, 0.62f);
		return 1;
	}
	return 0;
}

//--------------------------------------------------------------------------------------------
// Looks

internal int NativeRt_LevelIsStudio(s32 levelId);

#define NATIVE_RT_LEVEL_DEREK   70 // SLOP_LEVEL_ID
#define NATIVE_RT_LEVEL_FACTORY 71
#define NATIVE_RT_LEVEL_EGG     72
#define NATIVE_RT_LEVEL_SEA     73

void NativeRt_DefaultLook(s32 levelId, int night, struct NativeRtLook *out)
{
	const float sunOverride = NativeRt_EnvFloat("CTR_RT_SUN", -1.0f);
	out->azimuth =
	    night ? NativeRt_EnvFloat("CTR_RT_MOON_AZIMUTH", NATIVE_RT_MOON_AZIMUTH_DEG) : NativeRt_EnvFloat("CTR_RT_SUN_AZIMUTH", NATIVE_RT_SUN_AZIMUTH_DEG);
	out->elevation = night ? NativeRt_EnvFloat("CTR_RT_MOON_ELEVATION", NATIVE_RT_MOON_ELEVATION_DEG)
	                       : NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", NATIVE_RT_SUN_ELEVATION_DEG);
	out->shadows = (sunOverride >= 0.0f) ? ((sunOverride > 0.0f) ? 1.0f : 0.0f) : (float)NativeRt_LevelHasSun(levelId);
	out->depth = 0.8f;
	out->soft = 1.0f;
	out->sun = night ? NativeRt_EnvFloat("CTR_RT_MOON", 1.0f) : 1.0f;
	// Track daylight leans on the sky, which reaches everywhere and evens a track
	// out. A night's sky setting also dims the backdrop, and menu sets have fill.
	out->sky = (night || NativeRt_LevelIsStudio(levelId)) ? 1.0f : NativeRt_EnvFloat("CTR_RT_SKY", NATIVE_RT_DAY_SKY);
	out->warmth = SDL_clamp(NativeRt_EnvFloat("CTR_RT_WARMTH", 1.0f), 0.0f, 2.0f);
	out->minimum = 1.0f;
	out->bounce = 1.0f;
	out->glow = 1.0f;
	out->lamps = 1.0f;
	out->finder = 0.5f;
	out->headlights = NATIVE_RT_HEADLIGHTS_AUTO;
	if ((levelId == NATIVE_RT_LEVEL_DEREK) && !night)
	{
		// Its own light has the sun in it already: the same place, and less on top.
		out->elevation = NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", 47.0f);
		out->sun = 0.62f;
		out->sky *= 0.95f;
	}
	if ((levelId == NATIVE_RT_LEVEL_FACTORY) && !night)
	{
		// Under smoke. The lamps, the slag and what is on the belt do it.
		out->elevation = NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", 62.0f);
		out->sun = 0.3f;
	}
	if ((levelId == NATIVE_RT_LEVEL_SEA) && !night)
	{
		// From far above, through all that water.
		out->elevation = NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", 74.0f);
		out->sun = 0.24f;
		out->minimum = 1.9f; // halls and caves, which the sky doesn't reach
	}
	if ((levelId == NATIVE_RT_LEVEL_EGG) && !night)
	{
		// As on the first lap; its weather changes it from there.
		out->azimuth = NativeRt_EnvFloat("CTR_RT_SUN_AZIMUTH", 150.0f);
		out->elevation = NativeRt_EnvFloat("CTR_RT_SUN_ELEVATION", 48.0f);
		out->sun = 0.44f;
		out->sky *= 0.84f;
	}
}

void NativeRt_SetLook(s32 levelId, int night, const struct NativeRtLook *look)
{
	night = night ? 1 : 0;
	if (s_nativeRt.lookLevel != levelId)
	{
		s_nativeRt.lookSet[0] = s_nativeRt.lookSet[1] = false;
		s_nativeRt.lookLevel = levelId;
	}
	s_nativeRt.looks[night] = *look;
	s_nativeRt.lookSet[night] = true;
}

void NativeRt_GetLook(s32 levelId, int night, struct NativeRtLook *out)
{
	night = night ? 1 : 0;
	if ((s_nativeRt.lookLevel == levelId) && s_nativeRt.lookSet[night])
	{
		*out = s_nativeRt.looks[night];
		return;
	}
	NativeRt_DefaultLook(levelId, night, out);
}

global_variable const s32 s_nativeRtBounceLevels[NATIVE_RT_BOUNCE_LEVELS] = {1, 2, 3, 4, 6, 8, 12};

void NativeRt_SetBounceLevel(int level)
{
	s_nativeRt.bounceLevel = SDL_clamp(level, 0, NATIVE_RT_BOUNCE_LEVELS - 1);
	s_nativeRt.bounceLevelSet = true;
}

int NativeRt_GetBounceLevel(void)
{
	return s_nativeRt.bounceLevelSet ? s_nativeRt.bounceLevel : NATIVE_RT_BOUNCE_LEVEL_DEFAULT;
}

int NativeRt_BounceCount(int level)
{
	return s_nativeRtBounceLevels[SDL_clamp(level, 0, NATIVE_RT_BOUNCE_LEVELS - 1)];
}

//--------------------------------------------------------------------------------------------
// Quality and timing

// The game runs at 30 frames a second. AUTO aims below that, for the frames that
// cost more than the others. It leaves some room before it steps in: a graphics
// card with little to do saves power, and takes longer for the same work.
// With more pictures a second each of them gets less of all that.
#define NATIVE_RT_FRAME_MS          33.4f
#define NATIVE_RT_AUTO_HIGH_MS      28.0f // less detail above this
#define NATIVE_RT_AUTO_LATE_MS      21.0f // or above this when frames do come late
#define NATIVE_RT_AUTO_AIM_MS       19.0f // and then as much less as this takes
#define NATIVE_RT_AUTO_LOW_MS       19.0f // more detail when it would stay below this
#define NATIVE_RT_AUTO_SETTLE       10    // frames until the times are about the new detail
#define NATIVE_RT_AUTO_PATIENCE     60u
#define NATIVE_RT_AUTO_PATIENCE_MAX 3600u

global_variable const struct NativeRtQualityStep s_nativeRtSteps[] = {
    // density, bounce divisor, sun rays, bounce rays, new, light shadows, filter, wide, bounces, cost
    {1.00f, 2, 1, 1, 4, 1, 3, 0, 1, 1.0f},     {1.25f, 2, 1, 1, 6, 1, 3, 0, 2, 1.7f},                                             // LOW
    {1.67f, 2, 1, 1, 6, 2, 3, 0, 2, 3.5f},     {1.67f, 2, 1, 2, 8, 3, 3, 1, 12, 4.8f},                                            // MEDIUM
    {2.00f, 2, 1, 2, 8, 3, 3, 1, 12, 7.0f},    {2.50f, 2, 1, 2, 8, 3, 3, 1, 12, 10.5f}, {2.50f, 2, 2, 3, 12, 4, 3, 1, 12, 14.0f}, // HIGH
    {3.40f, 2, 3, 4, 16, 24, 3, 1, 12, 30.0f},                                                                                    // MAX
};
#define NATIVE_RT_STEP_COUNT    ((s32)(sizeof(s_nativeRtSteps) / sizeof(s_nativeRtSteps[0])))
#define NATIVE_RT_STEP_START    3
#define NATIVE_RT_STEP_AUTO_MAX (NATIVE_RT_STEP_COUNT - 2)

void NativeRt_SetQuality(int mode)
{
	mode = SDL_clamp(mode, 0, NATIVE_RT_QUALITY_COUNT - 1);
	if ((mode == NATIVE_RT_QUALITY_AUTO) && (s_nativeRt.quality != mode))
	{
		s_nativeRt.autoPatience = 0;
	}
	s_nativeRt.quality = mode;
}

int NativeRt_GetQuality(void)
{
	return s_nativeRt.quality;
}

internal s32 NativeRt_StepIndex(void)
{
	static const s32 s_modeSteps[NATIVE_RT_QUALITY_COUNT] = {0, 1, 3, 6, 7};
	if (s_nativeRt.quality != NATIVE_RT_QUALITY_AUTO)
	{
		return s_modeSteps[s_nativeRt.quality];
	}
	if (s_nativeRt.autoPatience == 0)
	{
		s_nativeRt.autoPatience = NATIVE_RT_AUTO_PATIENCE;
		s_nativeRt.autoStep = NATIVE_RT_STEP_START;
		s_nativeRt.autoChanged = s_nativeRt.next.number;
	}
	return s_nativeRt.autoStep;
}

internal void NativeRt_AutoSet(s32 step)
{
	const b32 raise = step > s_nativeRt.autoStep;
	if (!raise && s_nativeRt.autoRaised && (s_nativeRt.next.number - s_nativeRt.autoChanged < 600u))
	{
		// More detail did not work out: wait longer before the next try, or the
		// picture would keep changing.
		s_nativeRt.autoPatience = SDL_min(s_nativeRt.autoPatience * 4u, NATIVE_RT_AUTO_PATIENCE_MAX);
	}
	s_nativeRt.autoStep = step;
	s_nativeRt.autoRaised = raise;
	s_nativeRt.autoChanged = s_nativeRt.next.number;
	s_nativeRt.autoCalm = 0;
}

// Once a frame. The GPU works beside the game, so either has the whole frame.
internal void NativeRt_UpdateAuto(void)
{
	if (!s_nativeRt.enabled || (s_nativeRt.quality != NATIVE_RT_QUALITY_AUTO))
	{
		return;
	}
	const s32 step = NativeRt_StepIndex();
	const u32 since = s_nativeRt.next.number - s_nativeRt.autoChanged;
	const struct NativeRtTimings *t = &s_nativeRt.timings;
	if (since < NATIVE_RT_AUTO_SETTLE)
	{
		return;
	}
	const float cost = (t->haveGpu ? t->gpu : t->work) * (float)SDL_max(s_nativeRt.pictures, 1);
	// Without the ray tracing it would be as slow: leave it.
	const float traced = t->haveGpu ? ((t->direct + t->bounce + t->filter) * (float)SDL_max(s_nativeRt.pictures, 1)) : cost;
	const float high = (s_nativeRt.autoLate > 0.15f) ? NATIVE_RT_AUTO_LATE_MS : NATIVE_RT_AUTO_HIGH_MS;
	if ((step > 0) && (cost > high) && (traced > 2.0f))
	{
		const float rest = cost - traced;
		s32 next = step - 1;
		while ((next > 0) && (rest + traced * s_nativeRtSteps[next].cost / s_nativeRtSteps[step].cost > NATIVE_RT_AUTO_AIM_MS))
		{
			next--;
		}
		NativeRt_AutoSet(next);
		return;
	}
	const b32 room = (step < NATIVE_RT_STEP_AUTO_MAX) &&
	                 ((cost - traced) + traced * s_nativeRtSteps[step + 1].cost / s_nativeRtSteps[step].cost < NATIVE_RT_AUTO_LOW_MS) &&
	                 (s_nativeRt.autoLate < 0.05f);
	s_nativeRt.autoCalm = room ? s_nativeRt.autoCalm + 1u : 0u;
	if (s_nativeRt.autoCalm > s_nativeRt.autoPatience)
	{
		NativeRt_AutoSet(step + 1);
	}
}

internal void NativeRt_Average(float *average, float value)
{
	*average += (value - *average) * ((*average > 0.0f) ? 0.125f : 1.0f);
}

void NativeRt_ReportGpuTimes(const float *milliseconds)
{
	if (s_nativeRtDraw.gpuReports < NATIVE_RT_GPU_REPORTS)
	{
		memcpy(s_nativeRtDraw.gpuTimes[s_nativeRtDraw.gpuReports++], milliseconds, sizeof(s_nativeRtDraw.gpuTimes[0]));
	}
}

internal void NativeRt_UpdateGpuTimes(const float *milliseconds)
{
	struct NativeRtTimings *t = &s_nativeRt.timings;
	float *const parts[NATIVE_RT_GPU_PARTS] = {&t->picture, &t->direct, &t->bounce, &t->filter, &t->composite};
	if (s_nativeRt.next.number - s_nativeRt.autoChanged < NATIVE_RT_AUTO_SETTLE)
	{
		// Start over: what comes in now is still about the detail before.
		t->direct = t->bounce = t->filter = 0.0f;
	}
	t->gpu = 0.0f;
	t->gpuLast = 0.0f;
	for (int i = 0; i < NATIVE_RT_GPU_PARTS; i++)
	{
		t->gpuLast += milliseconds[i];
		NativeRt_Average(parts[i], milliseconds[i]);
		t->gpu += *parts[i];
	}
	t->haveGpu = true;
}

void NativeRt_ReportWait(u64 ticks)
{
	s_nativeRt.waitTicks += ticks;
}

internal void NativeRt_UpdateTimings(void)
{
	struct NativeRtTimings *t = &s_nativeRt.timings;
	const u64 now = SDL_GetPerformanceCounter();
	const f64 toMs = 1000.0 / (f64)SDL_GetPerformanceFrequency();
	const float frame = (float)((f64)(now - s_nativeRt.frameTicks) * toMs);
	const float work = frame - (float)((f64)s_nativeRt.waitTicks * toMs);
	const b32 usable = (s_nativeRt.frameTicks != 0) && (frame < 250.0f); // else it was loading
	const u32 pictures = (u32)SDL_max(s_nativeRt.pictures, 1);
	const u32 second = (s_nativeRt.next.number / (30u * pictures)) % NATIVE_RT_LATE_SECONDS;

	if ((s_nativeRt.next.number % (30u * pictures)) == 0u)
	{
		s_nativeRt.lateBySecond[second] = 0;
		s_nativeRt.worst[1] = s_nativeRt.worst[0];
		s_nativeRt.worst[0] = 0.0f;
	}
	if (usable)
	{
		NativeRt_Average(&t->frame, frame);
		NativeRt_Average(&t->work, SDL_max(work, 0.01f));
		s_nativeRt.worst[0] = SDL_max(s_nativeRt.worst[0], frame);
		const b32 late = frame > NATIVE_RT_FRAME_MS / (float)pictures + NATIVE_RT_FRAME_MS * 0.2f;
		s_nativeRt.lateBySecond[second] += late ? 1 : 0;
		s_nativeRt.autoLate += ((late ? 1.0f : 0.0f) - s_nativeRt.autoLate) * 0.0625f;
	}
	s_nativeRt.frameTicks = now;
	s_nativeRt.waitTicks = 0;
}

void NativeRt_SetPictures(s32 count)
{
	s_nativeRt.pictures = count;
}

void NativeRt_GetTimings(struct NativeRtTimings *out)
{
	*out = s_nativeRt.timings;
	out->worst = SDL_max(s_nativeRt.worst[0], s_nativeRt.worst[1]);
	out->late = 0;
	for (int i = 0; i < NATIVE_RT_LATE_SECONDS; i++)
	{
		out->late += s_nativeRt.lateBySecond[i];
	}
	out->step = NativeRt_StepIndex() + 1;
	out->steps = NATIVE_RT_STEP_COUNT;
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

void NativeRt_SetView(int view)
{
	s_nativeRt.view = SDL_clamp(view, 0, NATIVE_RT_VIEW_COUNT - 1);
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

void NativeRt_RendererFailed(void)
{
	s_nativeRtDraw.failed = true;
}

int NativeRt_DrawsLit(void)
{
	return s_nativeRtDraw.now.enabled;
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

// The matrix the track is drawn with is rounded to whole units and to 1/4096,
// so the drawn track sits up to a few units off, in a direction that changes as
// the camera moves. This brings view positions made with it back to where the
// camera itself would see them.
internal void NativeRt_FixLevelView(struct NativeRtViewport *vp, const float *worldToView)
{
	static const float s_identity[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
	memcpy(vp->levelFix, s_identity, sizeof(vp->levelFix));
	memset(vp->levelOffset, 0, sizeof(vp->levelOffset));

	s16 rotation[9];
	s32 translation[3];
	memcpy(rotation, vp->gteWords, sizeof(rotation));
	memcpy(translation, &vp->gteWords[5], sizeof(translation));
	float drawn[9];
	float inverse[9];
	float offset[3];
	for (int row = 0; row < 3; row++)
	{
		const float unscale = (row == 1) ? NATIVE_RT_VIEW_Y_UNSCALE : 1.0f;
		float sum = 0.0f;
		for (int i = 0; i < 3; i++)
		{
			drawn[row * 3 + i] = (float)rotation[row * 3 + i] * unscale / 4096.0f;
			sum += drawn[row * 3 + i] * vp->pos[i];
		}
		offset[row] = -sum - (float)translation[row] * unscale;
		if (fabsf(offset[row]) > 32.0f)
		{
			return; // not this camera's matrix
		}
	}
	if (!NativeRt_Invert3x3(drawn, inverse))
	{
		return;
	}
	float fix[9];
	for (int row = 0; row < 3; row++)
	{
		for (int column = 0; column < 3; column++)
		{
			float sum = 0.0f;
			for (int i = 0; i < 3; i++)
			{
				sum += worldToView[row * 3 + i] * inverse[i * 3 + column];
			}
			if (fabsf(sum - s_identity[row * 3 + column]) > 0.02f)
			{
				return;
			}
			fix[row * 3 + column] = sum;
		}
	}
	memcpy(vp->levelFix, fix, sizeof(vp->levelFix));
	memcpy(vp->levelOffset, offset, sizeof(vp->levelOffset));
}

void NativeRt_SetViewport(int index, const void *cameraMatrix, const s16 *cameraPos, const void *viewProjMatrix)
{
	if (!s_nativeRt.enabled || (index < 0) || (index >= NATIVE_RT_MAX_VIEWPORTS) || (cameraMatrix == NULL) || (cameraPos == NULL))
	{
		return;
	}

	struct NativeRtViewport *vp = &s_nativeRt.next.viewports[index];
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
	NativeRt_FixLevelView(vp, worldToView);
	memcpy(vp->worldToView, worldToView, sizeof(vp->worldToView));
	vp->projDist = 0.0f;
	vp->stamp = s_nativeRt.next.number + 1;

	if (index == 0)
	{
		// The world-up axis: R * (0, 1, 0) is the matrix's middle column. View
		// space Y points down, so world +Y is up when its view Y is negative.
		s_nativeRt.next.upSign = (m[4] < 0) ? 1.0f : -1.0f;
	}
}

internal b32 NativeRt_FrameHasView(const struct NativeRtFrame *frame, int index)
{
	return (index >= 0) && (index < NATIVE_RT_MAX_VIEWPORTS) && (frame->viewports[index].stamp == frame->number + 1);
}

internal b32 NativeRt_ViewportValid(int index)
{
	return NativeRt_FrameHasView(&s_nativeRt.next, index);
}

internal b32 NativeRt_DrawsView(int index)
{
	return NativeRt_FrameHasView(&s_nativeRtDraw.now, index);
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

	if ((s_nativeRt.gteMatchCache >= 0) && (memcmp(words, s_nativeRt.gteMatchWords, sizeof(words)) == 0) && NativeRt_ViewportValid(s_nativeRt.gteMatchCache))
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
		memcpy(vpWords, s_nativeRt.next.viewports[v].gteWords, sizeof(vpWords));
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
	log->frame = s_nativeRt.next.number + 1;
	log->primStart = (uintptr_t)primStart;
	log->primEnd = (uintptr_t)primEnd;
	log->windowCount = 0;
	memset(log->heads, 0xff, sizeof(log->heads));
	log->pieceShift = 5;
	while (((log->primEnd - log->primStart) >> log->pieceShift) >= NATIVE_RT_LOG_PIECES)
	{
		log->pieceShift++;
	}
	log->pieces = 0;
	log->lastCursor = 0;
	log->inOrder = true;
}

int NativeRt_LevelHasSun(s32 levelId)
{
	switch (levelId)
	{
	case 8:  // Sewer Speedway
	case 9:  // Mystery Caves
	case 11: // N. Gin Labs
	case 71: // the Slop Factory
		return 0;
	default:
		return 1;
	}
}

// Menu scenes: models shown to the camera, not a place with a sun in the sky.
internal int NativeRt_LevelIsStudio(s32 levelId)
{
	return (levelId == 39)     // title screen, character select and the other main menu screens
	       || (levelId == 40); // adventure character garage
}

// Points the key light at the subject from above the camera's left shoulder.
internal b32 NativeRt_AimStudioLight(void)
{
	// View space: x right, y down, z into the screen.
	static const float s_toLight[3] = {-0.42f, -0.60f, -1.0f};
	if (!NativeRt_ViewportValid(0))
	{
		return false;
	}

	const float *m = s_nativeRt.next.viewports[0].viewToWorld;
	float dir[3] = {0.0f, 0.0f, 0.0f};
	for (int axis = 0; axis < 3; axis++)
	{
		// The camera matrix scales its axes for the aspect ratio; keep directions only.
		const float length = sqrtf(m[axis] * m[axis] + m[3 + axis] * m[3 + axis] + m[6 + axis] * m[6 + axis]);
		if (length < 1e-6f)
		{
			return false;
		}
		for (int i = 0; i < 3; i++)
		{
			dir[i] += m[i * 3 + axis] / length * s_toLight[axis];
		}
	}

	const float length = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	if (length < 1e-6f)
	{
		return false;
	}
	for (int i = 0; i < 3; i++)
	{
		s_nativeRt.next.sunDir[i] = dir[i] / length;
	}
	return true;
}

internal void NativeRt_SetColor(float *out, float r, float g, float b)
{
	out[0] = r;
	out[1] = g;
	out[2] = b;
}

//--------------------------------------------------------------------------------------------
// Boost pads

void NativeRt_SetPads(const struct NativeRtPad *pads, s32 count)
{
	const float reach = 32.0f;     // quads this close are one pad
	const float largest = 1100.0f; // but a light covers no more than this
	count = SDL_min(count, NATIVE_RT_PAD_CAPACITY);
	NativeDraw_Wait();
	s_nativeRtDraw.padCount = count;
	s_nativeRtDraw.padLightCount = 0;
	for (s32 i = 0; i < count; i++)
	{
		s_nativeRtDraw.pads[i] = pads[i];
		struct NativeRtPadLight *target = NULL;
		for (s32 l = 0; (l < s_nativeRtDraw.padLightCount) && (target == NULL); l++)
		{
			struct NativeRtPadLight *light = &s_nativeRtDraw.padLights[l];
			b32 touches = true;
			for (int k = 0; k < 3; k++)
			{
				const float lo = SDL_min(light->bmin[k], pads[i].bmin[k]);
				const float hi = SDL_max(light->bmax[k], pads[i].bmax[k]);
				touches = touches && (pads[i].bmin[k] <= light->bmax[k] + reach) && (pads[i].bmax[k] >= light->bmin[k] - reach) && (hi - lo <= largest);
			}
			target = touches ? light : NULL;
		}
		if (target != NULL)
		{
			for (int k = 0; k < 3; k++)
			{
				target->bmin[k] = SDL_min(target->bmin[k], pads[i].bmin[k]);
				target->bmax[k] = SDL_max(target->bmax[k], pads[i].bmax[k]);
				target->normal[k] += pads[i].normal[k];
			}
			continue;
		}
		if (s_nativeRtDraw.padLightCount >= NATIVE_RT_PAD_LIGHTS)
		{
			continue;
		}
		target = &s_nativeRtDraw.padLights[s_nativeRtDraw.padLightCount++];
		memset(target, 0, sizeof(*target));
		memcpy(target->bmin, pads[i].bmin, sizeof(target->bmin));
		memcpy(target->bmax, pads[i].bmax, sizeof(target->bmax));
		memcpy(target->normal, pads[i].normal, sizeof(target->normal));
		// Until the pad has been seen: orange, or light blue for super turbo pads.
		if (pads[i].super)
		{
			NativeRt_SetColor(target->color, 0.35f, 0.70f, 1.0f);
		}
		else
		{
			NativeRt_SetColor(target->color, 1.0f, 0.55f, 0.16f);
		}
	}
}

// Frame end: pad lights follow the colour of the pads as drawn.
internal void NativeRt_UpdatePadColors(void)
{
	for (s32 l = 0; l < s_nativeRtDraw.padLightCount; l++)
	{
		struct NativeRtPadLight *light = &s_nativeRtDraw.padLights[l];
		if (light->seenCount > 0)
		{
			float c[3];
			const float k = 1.0f / (float)light->seenCount;
			const float luma = (light->seenColor[0] * 0.299f + light->seenColor[1] * 0.587f + light->seenColor[2] * 0.114f) * k;
			float peak = 0.0f;
			for (int i = 0; i < 3; i++)
			{
				c[i] = SDL_max(luma + (light->seenColor[i] * k - luma) * 2.5f, 0.0f);
				peak = SDL_max(peak, c[i]);
			}
			const float low = SDL_min(c[0], SDL_min(c[1], c[2]));
			// Grey pictures say nothing about the light: keep the colour as it is.
			if ((peak > 0.05f) && (low < peak * 0.75f))
			{
				for (int i = 0; i < 3; i++)
				{
					light->color[i] += (c[i] / peak - light->color[i]) * 0.06f * s_nativeRtDraw.now.share;
				}
			}
		}
		light->seenCount = 0;
		light->seenColor[0] = light->seenColor[1] = light->seenColor[2] = 0.0f;
	}
}

// Only the drawing sees what colour the pads have: NativeRt_LightPads.
internal void NativeRt_AddPadLights(void)
{
	static const float s_black[3] = {0.0f, 0.0f, 0.0f};
	for (s32 l = 0; l < s_nativeRtDraw.padLightCount; l++)
	{
		const struct NativeRtPadLight *light = &s_nativeRtDraw.padLights[l];
		const float *n = light->normal;
		const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
		const s32 before = s_nativeRt.next.lightCount;
		float pos[3];
		float diagonal = 0.0f;
		for (int i = 0; i < 3; i++)
		{
			const float size = light->bmax[i] - light->bmin[i];
			diagonal += size * size;
		}
		diagonal = sqrtf(diagonal);
		// High enough to reach the road around it at an angle: from just above the
		// pad, every small bend of the road would be either lit or dark.
		const float height = SDL_clamp(diagonal * 0.45f, 90.0f, 260.0f);
		for (int i = 0; i < 3; i++)
		{
			const float up = (length > 1e-3f) ? n[i] / length : ((i == 1) ? s_nativeRt.next.upSign : 0.0f);
			pos[i] = (light->bmin[i] + light->bmax[i]) * 0.5f + up * height;
		}
		NativeRt_AddLight(pos, SDL_clamp(diagonal * 1.4f, 420.0f, 1400.0f), s_black, NULL, 0.0f, NULL, light);
		if (s_nativeRt.next.lightCount > before)
		{
			s_nativeRt.next.lights[before].pad = l + 1;
		}
	}
}

internal void NativeRt_LightPads(struct NativeRtFrame *frame)
{
	const float strength = frame->night ? 1.5f : 0.7f;
	for (s32 i = 0; i < frame->lightCount; i++)
	{
		struct NativeRtLight *light = &frame->lights[i];
		for (int k = 0; (light->pad != 0) && (k < 3); k++)
		{
			light->color[k] = s_nativeRtDraw.padLights[light->pad - 1].color[k] * strength * frame->glow;
		}
	}
}

global_variable struct
{
	b32 on;
	struct NativeRtWeather now;
} s_nativeRtWeather;

void NativeRt_SetWeather(const struct NativeRtWeather *weather)
{
	s_nativeRtWeather.on = weather != NULL;
	if (weather != NULL)
	{
		s_nativeRtWeather.now = *weather;
	}
}

internal void NativeRt_SetFrameParams(s32 levelId, s32 cameraToPlayerDistance)
{
	s_nativeRt.next.level = levelId;
	const b32 night = s_nativeRt.night;

	// The chase camera's distance tracks kart size. Fly-bys and the free camera
	// roam: they keep the usual scale.
	const float distance = (float)cameraToPlayerDistance;
	s_nativeRt.next.sceneScale = ((distance >= 150.0f) && (distance <= 420.0f)) ? distance : 256.0f;

	struct NativeRtLook look;
	NativeRt_GetLook(levelId, night, &look);
	const struct NativeRtWeather *weather = (s_nativeRtWeather.on && !night) ? &s_nativeRtWeather.now : NULL;
	if (weather != NULL)
	{
		look.azimuth = weather->turned ? weather->azimuth : look.azimuth;
		look.elevation = weather->turned ? weather->elevation : look.elevation;
		look.sun *= weather->sun;
		look.sky = look.sky * weather->sky + weather->flash;
	}
	const float deg = 3.14159265f / 180.0f;
	const float az = look.azimuth * deg;
	const float el = SDL_clamp(look.elevation, 1.0f, 90.0f) * deg;
	s_nativeRt.next.sunDir[0] = cosf(el) * cosf(az);
	s_nativeRt.next.sunDir[1] = s_nativeRt.next.upSign * sinf(el);
	s_nativeRt.next.sunDir[2] = cosf(el) * sinf(az);
	s_nativeRt.next.sunEnabled = (look.shadows > 0.5f) ? 1.0f : 0.0f;
	s_nativeRt.next.shadowDepth = SDL_clamp(look.depth, 0.0f, 1.0f);
	s_nativeRt.next.shadowSoft = SDL_max(look.soft, 0.0f) * NATIVE_RT_SUN_DISC;
	s_nativeRt.next.glow = SDL_max(look.glow, 0.0f);
	s_nativeRt.next.lampStrength = SDL_max(look.lamps, 0.0f);
	s_nativeRt.next.lampFinder = SDL_clamp(look.finder, 0.0f, 1.0f);
	s_nativeRt.next.bounceStrength = SDL_max(look.bounce, 0.0f);

	const b32 studio = NativeRt_LevelIsStudio(levelId) && (NativeRt_EnvFloat("CTR_RT_SUN", -1.0f) < 0.0f) && NativeRt_AimStudioLight();
	// Walls and ceilings of a menu set must not shade what it shows off.
	s_nativeRt.next.sunStatic = studio ? 0.0f : 1.0f;

	// Light colours. Together, full sun and open sky come to about 1.1, so a lit
	// surface keeps its PS1 colours; warmth tints the sun warm and the sky (and
	// with it the shadows) cool. Indoors the "sun" is a flat fill. The floor is
	// the least light anything gets, so a shadow is never a black hole.
	const float warmth = look.warmth;
	if (night)
	{
		// Moonlit: dark enough for headlights and flames to stand out, bright
		// enough to read the track and the karts by.
		NativeRt_SetColor(s_nativeRt.next.sunColor, 0.35f - 0.01f * warmth, 0.42f, 0.60f + 0.03f * warmth);
		NativeRt_SetColor(s_nativeRt.next.skyColor, 0.19f - 0.01f * warmth, 0.215f, 0.30f + 0.02f * warmth);
		NativeRt_SetColor(s_nativeRt.next.ambientFloor, 0.22f - 0.01f * warmth, 0.245f, 0.32f + 0.01f * warmth);
	}
	else if (studio)
	{
		// A soft key with plenty of fill.
		NativeRt_SetColor(s_nativeRt.next.sunColor, 0.50f + 0.05f * warmth, 0.50f + 0.01f * warmth, 0.50f - 0.05f * warmth);
		NativeRt_SetColor(s_nativeRt.next.skyColor, 0.60f - 0.03f * warmth, 0.60f, 0.60f + 0.04f * warmth);
		NativeRt_SetColor(s_nativeRt.next.ambientFloor, 0.36f, 0.36f, 0.38f);
	}
	else if (s_nativeRt.next.sunEnabled > 0.0f)
	{
		NativeRt_SetColor(s_nativeRt.next.sunColor, 0.60f + 0.10f * warmth, 0.60f + 0.02f * warmth, 0.60f - 0.14f * warmth);
		NativeRt_SetColor(s_nativeRt.next.skyColor, 0.50f - 0.08f * warmth, 0.50f - 0.02f * warmth, 0.50f + 0.10f * warmth);
		NativeRt_SetColor(s_nativeRt.next.ambientFloor, 0.36f - 0.03f * warmth, 0.36f - 0.01f * warmth, 0.36f + 0.05f * warmth);
	}
	else
	{
		// Indoors: an even fill (no shadow ray) and neutral ambient; the bounce
		// still carries colour between surfaces.
		NativeRt_SetColor(s_nativeRt.next.sunColor, 0.62f + 0.04f * warmth, 0.60f, 0.58f - 0.06f * warmth);
		NativeRt_SetColor(s_nativeRt.next.skyColor, 0.48f, 0.50f, 0.52f);
		NativeRt_SetColor(s_nativeRt.next.ambientFloor, 0.40f, 0.40f, 0.40f);
	}
	for (int i = 0; i < 3; i++)
	{
		s_nativeRt.next.sunColor[i] *= SDL_max(look.sun, 0.0f) * ((weather != NULL) ? weather->color[i] : 1.0f);
		s_nativeRt.next.skyColor[i] *= SDL_max(look.sky, 0.0f);
		s_nativeRt.next.ambientFloor[i] *= SDL_max(look.minimum, 0.0f);
	}

	// Rays that leave downwards without a hit: average ground lit by sun and sky.
	const float sunHeight = (s_nativeRt.next.sunEnabled > 0.0f) ? sinf(el) : 0.6f;
	for (int i = 0; i < 3; i++)
	{
		// Nothing lies below a menu scene: fill it from underneath too.
		s_nativeRt.next.groundColor[i] =
		    studio ? (0.75f * s_nativeRt.next.skyColor[i]) : (0.3f * (s_nativeRt.next.sunColor[i] * sunHeight + s_nativeRt.next.skyColor[i]));
	}

	// Bounce rays reach well past a kart, to pick up walls and the ground.
	s_nativeRt.next.bounceRange = NativeRt_EnvFloat("CTR_RT_GI_RANGE", SDL_clamp(s_nativeRt.next.sceneScale * 5.0f, 800.0f, 3000.0f));
	s_nativeRt.next.haveFrameParams = true;
	NativeRt_AddPadLights();
}

void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, s32 levelId, s32 cameraToPlayerDistance, int kind)
{
	if (!s_nativeRt.enabled || (primMemCursorPtr == NULL))
	{
		return;
	}

	if (s_nativeRt.captureFrame != s_nativeRt.next.number + 1)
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

		if (log == s_nativeRtDraw.now.log)
		{
			NativeDraw_Wait();
		}
		NativeRt_ResetLog(log, primStart, primEnd);
		s_nativeRt.captureLog = log;
		s_nativeRt.captureFrame = s_nativeRt.next.number + 1;
		NativeRt_SetFrameParams(levelId, cameraToPlayerDistance);
	}

	s_nativeRt.cursorPtr = (void *const *)primMemCursorPtr;
	if (s_nativeRt.captureLog->windowCount < NATIVE_RT_LOG_WINDOWS)
	{
		s_nativeRt.captureLog->windowFirst[s_nativeRt.captureLog->windowCount] = s_nativeRt.captureLog->count;
		s_nativeRt.captureLog->windowStart[s_nativeRt.captureLog->windowCount++] = (uintptr_t)*s_nativeRt.cursorPtr;
	}
	s_nativeRt.windowOpen = true;
	s_nativeRt.captureKind = kind;
	s_nativeRt.captureViewport = -1;
	s_nativeRt.captureOwner = 0;
	s_nativeRt.captureOwnerFlags = 0;
	s_nativeRt.captureScale = 1.0f;
	s_nativeRt.captureCoarse = false;
	NativeRt_SetVertexScale(1.0f, 1.0f, 1.0f);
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
	s_nativeRt.captureScale = 1.0f;
	// Owner keys tell copies of one instance in several viewports apart.
	const u32 key = ((u32)(uintptr_t)owner >> 2) & 0x00ffffffu;
	s_nativeRt.captureOwner = (key != 0) ? key : 1u;
	g_nativeRtCaptureActive = NativeRt_ViewportValid(viewport) ? 1 : 0;
}

void NativeRt_SetCaptureScale(float scale)
{
	s_nativeRt.captureScale = scale;
}

void NativeRt_SetCaptureCoarse(int coarse)
{
	s_nativeRt.captureCoarse = coarse != 0;
}

void NativeRt_SetVertexScale(float v0, float v1, float v2)
{
	s_nativeRt.vertexScale[0] = v0;
	s_nativeRt.vertexScale[1] = v1;
	s_nativeRt.vertexScale[2] = v2;
}

internal u32 NativeRt_Hash(u32 key, s32 window)
{
	return ((key ^ ((u32)window << 11)) * 2654435761u) >> (32 - NATIVE_RT_HASH_BITS);
}

// For numbers that fit an s32. floorf is a slow call on 32-bit builds.
internal s32 NativeRt_Floor(float v)
{
	const s32 whole = (s32)v;
	return whole - (((float)whole > v) ? 1 : 0);
}

int NativeRt_BeginProjections(void)
{
	if (s_nativeRt.captureLog == NULL)
	{
		return 0;
	}

	u32 info;
	if (s_nativeRt.captureKind == NATIVE_RT_CAPTURE_LEVEL)
	{
		// Only projections made with a player's own view matrix (the sky and
		// other camera-relative draws use different ones).
		const s32 vp = NativeRt_MatchGteViewport();
		if (vp < 0)
		{
			return 0;
		}
		info = (u32)vp | NATIVE_RT_INFO_LEVEL | (s_nativeRt.captureCoarse ? NATIVE_RT_INFO_COARSE : 0u);
	}
	else
	{
		if (!NativeRt_ViewportValid(s_nativeRt.captureViewport))
		{
			return 0;
		}
		info = (u32)s_nativeRt.captureViewport | (s_nativeRt.captureOwner << NATIVE_RT_INFO_OWNER_SHIFT);
		if ((s_nativeRt.captureOwnerFlags & NATIVE_RT_OWNER_EMISSIVE) != 0)
		{
			info |= NATIVE_RT_INFO_EMISSIVE;
		}
		if ((s_nativeRt.captureOwnerFlags & NATIVE_RT_OWNER_MODEL) != 0)
		{
			info |= NATIVE_RT_INFO_MODEL;
		}
		if ((s_nativeRt.captureOwnerFlags & NATIVE_RT_OWNER_FACING) != 0)
		{
			info |= NATIVE_RT_INFO_FACING;
		}
	}
	s_nativeRt.projInfo = info;
	s_nativeRt.projOfs[0] = (float)C2_OFX / 65536.0f;
	s_nativeRt.projOfs[1] = (float)C2_OFY / 65536.0f;
	s_nativeRt.projDist = (float)C2_H;
	return 1;
}

void NativeRt_ExpectProjection(u32 sxy)
{
	NATIVE_PREFETCH(&s_nativeRt.captureLog->heads[NativeRt_Hash(sxy, s_nativeRt.captureLog->windowCount - 1)]);
}

void NativeRt_RecordProjection(int vertex, u32 sxy, float x, float y, float z)
{
	struct NativeRtLog *log = s_nativeRt.captureLog;
	if ((log->count >= NATIVE_RT_LOG_CAPACITY) || (z < 1.0f))
	{
		return;
	}

	u32 info = s_nativeRt.projInfo;
	// Right in front of the camera the GTE's divide saturates and its screen
	// coordinates clamp, so the corner is drawn somewhere else than it projects.
	const float ofx = s_nativeRt.projOfs[0];
	const float ofy = s_nativeRt.projOfs[1];
	const float dist = s_nativeRt.projDist;
	const float whole = (z < 1e6f) ? (float)(s32)z : z; // the GTE divides by the whole number
	const float trueX = ofx + x * dist / whole;
	const float trueY = ofy + y * dist / whole;
	if ((fabsf(trueX - (float)(s16)(sxy & 0xffffu)) > 1.5f) || (fabsf(trueY - (float)(s16)(sxy >> 16)) > 1.5f))
	{
		info |= NATIVE_RT_INFO_CLAMPED;
	}
	if ((info & (NATIVE_RT_INFO_CLAMPED | NATIVE_RT_INFO_LEVEL)) != 0)
	{
		struct NativeRtViewport *viewport = &s_nativeRt.next.viewports[info & NATIVE_RT_INFO_VIEWPORT_MASK];
		viewport->projOfs[0] = ofx;
		viewport->projOfs[1] = ofy;
		viewport->projDist = dist;
	}

	const float scale = s_nativeRt.captureScale * s_nativeRt.vertexScale[vertex];
	const s32 index = log->count++;
	struct NativeRtLogEntry *entry = &log->entries[index];
	const u32 cursor = (u32)(uintptr_t)*s_nativeRt.cursorPtr;
	log->sxy[index] = sxy;
	entry->cursor = cursor;
	if (cursor != log->lastCursor)
	{
		if ((cursor < log->lastCursor) || (cursor < log->primStart) || (cursor > log->primEnd))
		{
			log->inOrder = false;
		}
		else
		{
			const s32 piece = (s32)((cursor - log->primStart) >> log->pieceShift);
			while (log->pieces <= piece)
			{
				log->upTo[log->pieces++] = index;
			}
		}
		log->lastCursor = cursor;
	}
	entry->info = info;
	entry->pos[0] = x * scale;
	entry->pos[1] = y * scale * NATIVE_RT_VIEW_Y_UNSCALE;
	entry->pos[2] = z * scale;
	if ((info & NATIVE_RT_INFO_LEVEL) != 0)
	{
		const struct NativeRtViewport *viewport = &s_nativeRt.next.viewports[info & NATIVE_RT_INFO_VIEWPORT_MASK];
		const float *m = viewport->levelFix;
		float v[3];
		for (int i = 0; i < 3; i++)
		{
			v[i] = entry->pos[i] + viewport->levelOffset[i];
		}
		for (int i = 0; i < 3; i++)
		{
			entry->pos[i] = m[i * 3 + 0] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2];
		}
	}

	const u32 hash = NativeRt_Hash(sxy, log->windowCount - 1);
	entry->next = log->heads[hash];
	log->heads[hash] = index;
}

//--------------------------------------------------------------------------------------------
// GPU parse side

int NativeRt_IsCollecting(void)
{
	return s_nativeRtDraw.now.enabled;
}

// The newest entry of this screen position logged before the address, among all of a window.
internal s32 NativeRt_FindEntry(const struct NativeRtLog *log, s32 window, u32 key, u32 addr)
{
	s32 index = log->heads[NativeRt_Hash(key, window)];
	for (int walk = 0; (index >= 0) && (walk < NATIVE_RT_CHAIN_WALK_MAX); walk++)
	{
		if ((log->sxy[index] == key) && (log->entries[index].cursor <= addr))
		{
			return index;
		}
		index = log->entries[index].next;
	}
	return -1;
}

int NativeRt_LookupCorners(const s16 *const *xy, int corners, float (*outPos)[3], u32 *outInfo)
{
	const uintptr_t first = (uintptr_t)xy[0];
	const struct NativeRtLog *log = s_nativeRtDraw.now.log;

	s_nativeRtDraw.statLookups += (u32)corners;
	if ((log == NULL) || (first < log->primStart) || (first >= log->primEnd))
	{
		return 0;
	}

	s32 window = log->windowCount - 1;
	while ((window > 0) && (first < log->windowStart[window]))
	{
		window--;
	}
	s32 last = -1; // entry logged before the polygon was allocated
	s32 oldest = 0;
	if (log->inOrder && (window >= 0))
	{
		const s32 next = (s32)((first - log->primStart) >> log->pieceShift) + 1;
		last = ((next < log->pieces) ? log->upTo[next] : log->count) - 1;
		oldest = log->windowFirst[window];
	}

	for (int i = 0; i < corners; i++)
	{
		// Read at once, as the game wrote it.
		const u32 key = (u32)(u16)xy[i][0] | ((u32)(u16)xy[i][1] << 16);
		const u32 addr = (u32)(uintptr_t)xy[i];
		s32 index = last;
		while ((index >= oldest) && (log->entries[index].cursor > addr))
		{
			index--;
		}
		const s32 end = (index - NATIVE_RT_LOG_BACK >= oldest) ? index - NATIVE_RT_LOG_BACK : oldest - 1;
		while ((index > end) && (log->sxy[index] != key))
		{
			index--;
		}
		if (index <= end)
		{
			index = NativeRt_FindEntry(log, window, key, addr);
			if (index < 0)
			{
				return 0;
			}
		}
		const struct NativeRtLogEntry *entry = &log->entries[index];
		outPos[i][0] = entry->pos[0];
		outPos[i][1] = entry->pos[1];
		outPos[i][2] = entry->pos[2];
		outInfo[i] = entry->info;
		s_nativeRtDraw.statHits++;
		// All corners must come from the same player's view.
		if ((entry->info & NATIVE_RT_INFO_VIEWPORT_MASK) != (outInfo[0] & NATIVE_RT_INFO_VIEWPORT_MASK))
		{
			return 0;
		}
	}
	return 1;
}

int NativeRt_InfoIsEmissive(u32 info)
{
	return (info & (NATIVE_RT_INFO_EMISSIVE | NATIVE_RT_INFO_LEVEL)) == NATIVE_RT_INFO_EMISSIVE;
}

void NativeRt_TriangleAttributes(const float *const pos[3], const s16 *const xy[3], const u32 info[3], float out[3][3])
{
	const struct NativeRtViewport *vp = &s_nativeRtDraw.now.viewports[info[0] & NATIVE_RT_INFO_VIEWPORT_MASK];
	b32 clamped = false;
	for (int k = 0; k < 3; k++)
	{
		const float *p = pos[k];
		out[k][0] = p[0] / p[2];
		out[k][1] = p[1] / p[2];
		out[k][2] = 1.0f / p[2];
		clamped = clamped || ((info[k] & NATIVE_RT_INFO_CLAMPED) != 0);
	}
	if (!clamped || !(vp->projDist > 0.0f))
	{
		return;
	}

	const float *p0 = pos[0];
	const float e1[3] = {pos[1][0] - p0[0], pos[1][1] - p0[1], pos[1][2] - p0[2]};
	const float e2[3] = {pos[2][0] - p0[0], pos[2][1] - p0[1], pos[2][2] - p0[2]};
	const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
	const float planeDist = n[0] * p0[0] + n[1] * p0[1] + n[2] * p0[2];
	const float size = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
	if (!(fabsf(planeDist) > size * 1e-3f))
	{
		return; // edge-on: no plane to speak of
	}
	for (int k = 0; k < 3; k++)
	{
		if ((info[k] & NATIVE_RT_INFO_CLAMPED) == 0)
		{
			continue;
		}
		// The view ray through the corner as drawn, and where it meets the plane.
		// Behind the camera 1/z comes out negative; it interpolates all the same.
		const float dx = ((float)xy[k][0] - vp->projOfs[0]) / vp->projDist;
		const float dy = ((float)xy[k][1] - vp->projOfs[1]) / vp->projDist * NATIVE_RT_VIEW_Y_UNSCALE;
		out[k][0] = dx;
		out[k][1] = dy;
		out[k][2] = (n[0] * dx + n[1] * dy + n[2]) / planeDist;
	}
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
	out[6] = (float)((tpageClut & 0x1ffu) | ((u32)NATIVE_TPAGE_BANK_OF(tpageClut) << 9));
	out[7] = (float)(tpageClut >> 16);
}

// What a triangle's texture area looks like, cached by texture and UV box: a
// slot of texAvg (average colour) and texHoles.
internal u32 NativeRt_CachedTexture(u32 tpageClut, const u8 *uv)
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
	// Any of a few slots side by side will do, or two textures that both want the same one
	// would push each other out for every triangle.
	const u32 first = (u32)((key * 0x9E3779B97F4A7C15ull) >> 50) & (NATIVE_RT_TEXAVG_SLOTS - NATIVE_RT_TEXAVG_WAYS);
	u32 slot = first;
	while ((slot < first + NATIVE_RT_TEXAVG_WAYS) && (s_nativeRtDraw.texAvgKeys[slot] != key))
	{
		slot++;
	}
	if (slot == first + NATIVE_RT_TEXAVG_WAYS)
	{
		slot = first;
		while ((slot < first + NATIVE_RT_TEXAVG_WAYS) && (s_nativeRtDraw.texAvgKeys[slot] != 0))
		{
			slot++;
		}
		if (slot == first + NATIVE_RT_TEXAVG_WAYS)
		{
			slot = first + (s_nativeRtDraw.now.number % NATIVE_RT_TEXAVG_WAYS);
		}
		const u8 corners[8] = {(u8)u0, (u8)v0, (u8)u1, (u8)v0, (u8)u0, (u8)v1, (u8)u1, (u8)v1};
		s_nativeRtDraw.texAvgKeys[slot] = key;
		s_nativeRtDraw.texHoles[slot] = (u8)NativeRt_TextureHasHoles(tpageClut, corners, 4);
		NativeRt_TextureAverage(tpageClut, corners, 4, s_nativeRtDraw.texAvg[slot]);
	}
	return slot;
}

// The triangle's bounce colour and, for see-through textures, its texture record.
internal void NativeRt_SetTriTexture(struct NativeRtTri *tri, const u8 *uv, u32 tpageClut, const float *vertexColor, b32 casts)
{
	const float white[3] = {1.0f, 1.0f, 1.0f};
	const float *texColor = white;
	tri->tex = -1;
	if (uv != NULL)
	{
		const u32 slot = NativeRt_CachedTexture(tpageClut, uv);
		texColor = s_nativeRtDraw.texAvg[slot];
		if (casts && s_nativeRtDraw.cutouts && (s_nativeRtDraw.texHoles[slot] != 0))
		{
			tri->tex = s_nativeRtDraw.texCount++;
			NativeRt_WriteTexRecord(&s_nativeRtDraw.texTexels[tri->tex * 8], uv, tpageClut);
		}
	}
	for (int i = 0; i < 3; i++)
	{
		tri->color[i] = SDL_clamp(texColor[i] * vertexColor[i], 0.0f, 1.0f);
	}
}

// Slot of an owner in the set of owners with a whole model, or its free slot.
internal u32 *NativeRt_ModelOwnerSlot(struct NativeRtFrame *frame, u32 owner)
{
	const u32 slot = (owner * 2654435761u) >> 21;
	for (u32 probe = 0; probe < NATIVE_RT_OWNER_SLOTS; probe++)
	{
		u32 *entry = &frame->modelOwners[(slot + probe) & (NATIVE_RT_OWNER_SLOTS - 1)];
		if ((*entry == owner) || (*entry == 0))
		{
			return entry;
		}
	}
	return NULL;
}

internal b32 NativeRt_OwnerHasModel(struct NativeRtFrame *frame, u32 owner)
{
	const u32 *entry = NativeRt_ModelOwnerSlot(frame, owner);
	return (entry != NULL) && (*entry == owner);
}

void NativeRt_NoteDrawOffset(u32 info, float x, float y)
{
	const u32 view = info & NATIVE_RT_INFO_VIEWPORT_MASK;
	if (((info & NATIVE_RT_INFO_LEVEL) != 0) && (s_nativeRtDraw.drawOfsStamp[view] != s_nativeRtDraw.now.number + 1))
	{
		s_nativeRtDraw.drawOfs[view][0] = x;
		s_nativeRtDraw.drawOfs[view][1] = y;
		s_nativeRtDraw.drawOfsStamp[view] = s_nativeRtDraw.now.number + 1;
	}
}

u32 NativeRt_AddTriangle(const float *p0, const float *p1, const float *p2, u32 flags, u32 info, const struct NativeRtSurface *surface)
{
	const int vpIndex = (int)(info & NATIVE_RT_INFO_VIEWPORT_MASK);
	if ((s_nativeRtDraw.triCount >= NATIVE_RT_TRI_CAPACITY) || !NativeRt_DrawsView(vpIndex))
	{
		return 0;
	}
	const struct NativeRtViewport *vp = &s_nativeRtDraw.now.viewports[vpIndex];

	// Normal facing this viewport's camera (at the view-space origin), in world space.
	const float e1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
	const float e2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
	float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
	float away = n[0] * p0[0] + n[1] * p0[1] + n[2] * p0[2];
	// The game picks the faces to draw by their corners rounded to pixels. Of a
	// nearly edge-on one it may draw the front while the camera is really just
	// behind it; that must not be lit as if seen from under the ground.
	const float edgeOn = 0.15f;
	if ((surface->winding != 0) &&
	    ((away * away) < (edgeOn * edgeOn * (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * (p0[0] * p0[0] + p0[1] * p0[1] + p0[2] * p0[2]))))
	{
		away = (float)surface->winding;
	}
	if (away > 0.0f)
	{
		n[0] = -n[0], n[1] = -n[1], n[2] = -n[2];
	}

	float w0[3];
	float w1[3];
	float w2[3];
	NativeRt_ViewToWorld(vp, p0, w0);
	NativeRt_ViewToWorld(vp, p1, w1);
	NativeRt_ViewToWorld(vp, p2, w2);

	struct NativeRtTri *tri = &s_nativeRtDraw.tris[s_nativeRtDraw.triCount];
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
		if (s_nativeRtDraw.levelMesh.loaded && (s_nativeRtDraw.levelMesh.triCount > 0))
		{
			flags &= ~NATIVE_RT_TRI_CASTS_SHADOW;
			if ((info & NATIVE_RT_INFO_COARSE) != 0)
			{
				flags |= NATIVE_RT_TRI_COARSE;
			}
		}
	}
	else if (((info & NATIVE_RT_INFO_MODEL) != 0) && NativeRt_OwnerHasModel(&s_nativeRtDraw.now, info >> NATIVE_RT_INFO_OWNER_SHIFT))
	{
		// Likewise: the whole model casts the shadow.
		flags &= ~NATIVE_RT_TRI_CASTS_SHADOW;
	}
	if (!level && ((info & NATIVE_RT_INFO_FACING) != 0))
	{
		flags |= NATIVE_RT_TRI_NO_SELF;
	}
	NativeRt_SetTriTexture(tri, surface->uv, surface->tpageClut, surface->color, (flags & NATIVE_RT_TRI_CASTS_SHADOW) != 0);
	tri->emissive = 0.0f;
	if (level)
	{
		const struct NativeRtGlowFace *glow = NativeRt_FindGlow(tri);
		struct NativeRtPadLight *pad = NativeRt_GlowPad(glow);
		if (glow != NULL)
		{
			flags |= NATIVE_RT_TRI_EMISSIVE;
			tri->emissive = 1.0f;
		}
		if (pad != NULL)
		{
			for (int i = 0; i < 3; i++)
			{
				pad->seenColor[i] += tri->color[i];
			}
			pad->seenCount++;
		}
	}
	if ((info & NATIVE_RT_INFO_EMISSIVE) != 0)
	{
		flags |= NATIVE_RT_TRI_EMISSIVE;
		tri->emissive = 1.0f;
	}
	tri->flags = flags | ((u32)vpIndex << NATIVE_RT_TRI_VIEWPORT_SHIFT);
	tri->owner = level ? 0u : (info >> NATIVE_RT_INFO_OWNER_SHIFT);

	s_nativeRtDraw.triCount++;
	return (u32)s_nativeRtDraw.triCount;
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
// Whole models
//
// Splitting thousands of triangles anew every frame would cost milliseconds.
// Moving, turning and bending a model hardly changes which of its triangles are
// neighbours, so its BVH layout is worked out once and only the boxes follow the
// pose. A small BVH over the models ties them together.

internal void NativeRt_FreeShapes(void)
{
	for (s32 i = 0; i < NATIVE_RT_SHAPE_CAPACITY; i++)
	{
		free(s_nativeRtDraw.shapes[i].order);
		free(s_nativeRtDraw.shapes[i].links);
	}
	memset(s_nativeRtDraw.shapes, 0, sizeof(s_nativeRtDraw.shapes));
}

internal u32 NativeRt_Key(const void *object)
{
	const u32 key = ((u32)(uintptr_t)object >> 2) & 0x00ffffffu;
	return (key != 0) ? key : 1u;
}

void NativeRt_AddModel(const void *owner, const void *shape, const struct NativeRtModelTri *tris, s32 count, u32 ownerFlags)
{
	if (!s_nativeRt.enabled || !s_nativeRt.allocated || (count <= 0) || (s_nativeRt.next.modelCount >= NATIVE_RT_MODEL_CAPACITY) ||
	    (count > NATIVE_RT_MODEL_TRI_CAPACITY - s_nativeRt.next.modelTriCount))
	{
		return;
	}
	const u32 key = NativeRt_Key(owner);
	u32 *slot = NativeRt_ModelOwnerSlot(&s_nativeRt.next, key);
	if ((slot == NULL) || (*slot == key))
	{
		return;
	}
	*slot = key;

	struct NativeRtModel *model = &s_nativeRt.next.models[s_nativeRt.next.modelCount++];
	model->shape = shape;
	model->first = s_nativeRt.next.modelTriCount;
	model->count = count;
	NativeRt_BoundsReset(model->bmin, model->bmax);
	for (s32 i = 0; i < count; i++)
	{
		const struct NativeRtModelTri *in = &tris[i];
		struct NativeRtTri *tri = &s_nativeRt.next.modelTris[s_nativeRt.next.modelTriCount];
		struct NativeRtModelSkin *skin = &s_nativeRt.next.modelSkins[s_nativeRt.next.modelTriCount++];
		// A triangle without area stays: no ray hits it, and the layout counts on it.
		NativeRt_FillTri(tri, in->pos[0], in->pos[1], in->pos[2]);
		// The texture is the drawing's to look up: NativeRt_SkinModels.
		memcpy(tri->color, in->color, sizeof(tri->color));
		skin->tpageClut = in->tpageClut;
		memcpy(skin->uv, in->uv, sizeof(skin->uv));
		tri->owner = key;
		tri->emissive = ((ownerFlags & NATIVE_RT_OWNER_EMISSIVE) != 0) ? 1.0f : 0.0f;
		NativeRt_BoundsGrow(model->bmin, model->bmax, tri->bmin, tri->bmax);
	}
}

internal void NativeRt_SkinModels(void)
{
	const struct NativeRtFrame *now = &s_nativeRtDraw.now;
	for (; s_nativeRtDraw.skinned < now->modelTriCount; s_nativeRtDraw.skinned++)
	{
		struct NativeRtTri *tri = &now->modelTris[s_nativeRtDraw.skinned];
		const struct NativeRtModelSkin *skin = &now->modelSkins[s_nativeRtDraw.skinned];
		NativeRt_SetTriTexture(tri, (skin->tpageClut != 0) ? skin->uv : NULL, skin->tpageClut, tri->color, true);
	}
}

int NativeRt_HasModel(const void *owner)
{
	return s_nativeRt.enabled && s_nativeRt.allocated && NativeRt_OwnerHasModel(&s_nativeRt.next, NativeRt_Key(owner));
}

// The BVH layout for a model of this frame; NULL when out of memory.
internal const struct NativeRtShape *NativeRt_GetShape(const struct NativeRtModel *model)
{
	const u32 home = (((u32)(uintptr_t)model->shape >> 2) * 2654435761u) >> 22;
	struct NativeRtShape *shape = &s_nativeRtDraw.shapes[home & (NATIVE_RT_SHAPE_CAPACITY - 1)];
	for (u32 probe = 0; probe < 32; probe++)
	{
		struct NativeRtShape *candidate = &s_nativeRtDraw.shapes[(home + probe) & (NATIVE_RT_SHAPE_CAPACITY - 1)];
		if ((candidate->key == model->shape) || (candidate->key == NULL))
		{
			shape = candidate;
			break;
		}
	}
	if ((shape->key == model->shape) && (shape->triCount == model->count))
	{
		return shape;
	}

	for (s32 i = 0; i < model->count; i++)
	{
		s_nativeRtDraw.shapeIndex[i] = (u32)i;
	}
	struct NativeRtBvhBuild bvh = {&s_nativeRtDraw.now.modelTris[model->first], s_nativeRtDraw.shapeIndex, s_nativeRtDraw.shapeNodes, 1, model->count * 2};
	NativeRt_BuildNode(&bvh, 0, 0, model->count, 0);

	free(shape->order);
	free(shape->links);
	shape->key = model->shape;
	shape->triCount = model->count;
	shape->nodeCount = bvh.nodeCount;
	shape->order = (u32 *)malloc(sizeof(u32) * (size_t)model->count);
	shape->links = (float *)malloc(sizeof(float) * 2 * (size_t)bvh.nodeCount);
	if ((shape->order == NULL) || (shape->links == NULL))
	{
		free(shape->order);
		free(shape->links);
		memset(shape, 0, sizeof(*shape));
		return NULL;
	}
	memcpy(shape->order, s_nativeRtDraw.shapeIndex, sizeof(u32) * (size_t)model->count);
	for (s32 i = 0; i < bvh.nodeCount; i++)
	{
		shape->links[i * 2 + 0] = s_nativeRtDraw.shapeNodes[i].a;
		shape->links[i * 2 + 1] = s_nativeRtDraw.shapeNodes[i].b;
	}
	return shape;
}

// Splits the models halfway along their longest spread, down to one per leaf.
// The leaves' nodes are filled in by the models themselves.
internal void NativeRt_BuildModelTree(s32 nodeIndex, s32 first, s32 count, int depth)
{
	s32 *order = &s_nativeRtDraw.modelOrder[first];
	if (count == 1)
	{
		s_nativeRtDraw.now.models[order[0]].node = nodeIndex;
		return;
	}

	struct NativeRtNode *node = &s_nativeRtDraw.nodes[nodeIndex];
	float cmin[3];
	float cmax[3];
	NativeRt_BoundsReset(node->bmin, node->bmax);
	NativeRt_BoundsReset(cmin, cmax);
	for (s32 i = 0; i < count; i++)
	{
		const struct NativeRtModel *model = &s_nativeRtDraw.now.models[order[i]];
		NativeRt_BoundsGrow(node->bmin, node->bmax, model->bmin, model->bmax);
		for (int k = 0; k < 3; k++)
		{
			const float centre = (model->bmin[k] + model->bmax[k]) * 0.5f;
			cmin[k] = SDL_min(cmin[k], centre);
			cmax[k] = SDL_max(cmax[k], centre);
		}
	}
	int axis = 0;
	axis = (cmax[1] - cmin[1] > cmax[axis] - cmin[axis]) ? 1 : axis;
	axis = (cmax[2] - cmin[2] > cmax[axis] - cmin[axis]) ? 2 : axis;
	const float middle = (cmin[axis] + cmax[axis]) * 0.5f;

	s32 left = 0;
	for (s32 i = 0; i < count; i++)
	{
		const struct NativeRtModel *model = &s_nativeRtDraw.now.models[order[i]];
		if ((model->bmin[axis] + model->bmax[axis]) * 0.5f < middle)
		{
			const s32 swap = order[i];
			order[i] = order[left];
			order[left++] = swap;
		}
	}
	// The shader's stack holds 32 levels: no lopsided splits far down.
	if ((left == 0) || (left == count) || (depth > 10))
	{
		left = count / 2;
	}

	const s32 child = s_nativeRtDraw.nodeCount;
	s_nativeRtDraw.nodeCount += 2;
	node->a = (float)child;
	node->b = 0.0f;
	NativeRt_BuildModelTree(child, first, left, depth + 1);
	NativeRt_BuildModelTree(child + 1, first + left, count - left, depth + 1);
}

// Fits the model's boxes to this frame's pose and appends its nodes and
// triangles to the frame's BVH.
internal void NativeRt_EmitModel(const struct NativeRtModel *model)
{
	const struct NativeRtShape *shape = NativeRt_GetShape(model);
	struct NativeRtNode *root = &s_nativeRtDraw.nodes[model->node];
	if (shape == NULL)
	{
		// Out of memory: an empty leaf.
		NativeRt_BoundsReset(root->bmin, root->bmax);
		root->a = 0.0f;
		root->b = 1.0f;
		return;
	}

	const struct NativeRtTri *tris = &s_nativeRtDraw.now.modelTris[model->first];
	const s32 base = s_nativeRtDraw.nodeCount - 1;  // of every node but the root
	for (s32 k = shape->nodeCount - 1; k >= 0; k--) // children come after their parents
	{
		struct NativeRtNode *node = (k == 0) ? root : &s_nativeRtDraw.nodes[base + k];
		const s32 a = (s32)shape->links[k * 2 + 0];
		const s32 b = (s32)shape->links[k * 2 + 1];
		NativeRt_BoundsReset(node->bmin, node->bmax);
		if (b > 0)
		{
			for (s32 i = a; i < a + b; i++)
			{
				const struct NativeRtTri *tri = &tris[shape->order[i]];
				NativeRt_BoundsGrow(node->bmin, node->bmax, tri->bmin, tri->bmax);
			}
			node->a = (float)(s_nativeRtDraw.casterCount + a);
		}
		else
		{
			const struct NativeRtNode *children = &s_nativeRtDraw.nodes[base + a];
			NativeRt_BoundsGrow(node->bmin, node->bmax, children[0].bmin, children[0].bmax);
			NativeRt_BoundsGrow(node->bmin, node->bmax, children[1].bmin, children[1].bmax);
			node->a = (float)(base + a);
		}
		node->b = (float)b;
	}
	NativeRt_WriteTriTexels(tris, shape->order, model->count, &s_nativeRtDraw.triTexels[(size_t)s_nativeRtDraw.casterCount * 4 * NATIVE_RT_TRI_TEXELS], false);
	s_nativeRtDraw.nodeCount += shape->nodeCount - 1;
	s_nativeRtDraw.casterCount += model->count;
}

// The frame's BVH: captured casters (wheels, and whatever no model was handed
// over for) and whole models.
internal void NativeRt_BuildCasters(void)
{
	s32 count = s_nativeRtDraw.now.modelCount;
	s_nativeRtDraw.nodeCount = 0;
	if (s_nativeRtDraw.casterCount > 0)
	{
		struct NativeRtModel *captured = &s_nativeRtDraw.now.models[count++];
		NativeRt_BoundsReset(captured->bmin, captured->bmax);
		for (s32 i = 0; i < s_nativeRtDraw.casterCount; i++)
		{
			const struct NativeRtTri *tri = &s_nativeRtDraw.tris[s_nativeRtDraw.casterIndex[i]];
			NativeRt_BoundsGrow(captured->bmin, captured->bmax, tri->bmin, tri->bmax);
		}
	}
	if (count == 0)
	{
		return;
	}

	for (s32 i = 0; i < count; i++)
	{
		s_nativeRtDraw.modelOrder[i] = i;
	}
	s_nativeRtDraw.nodeCount = 1;
	NativeRt_BuildModelTree(0, 0, count, 0);

	if (count > s_nativeRtDraw.now.modelCount)
	{
		struct NativeRtBvhBuild bvh = {s_nativeRtDraw.tris, s_nativeRtDraw.casterIndex, s_nativeRtDraw.nodes, s_nativeRtDraw.nodeCount,
		                               s_nativeRtDraw.nodeCount + 2 * s_nativeRtDraw.casterCount};
		NativeRt_BuildNode(&bvh, s_nativeRtDraw.now.models[s_nativeRtDraw.now.modelCount].node, 0, s_nativeRtDraw.casterCount, 0);
		s_nativeRtDraw.nodeCount = bvh.nodeCount;
		NativeRt_WriteTriTexels(s_nativeRtDraw.tris, s_nativeRtDraw.casterIndex, s_nativeRtDraw.casterCount, s_nativeRtDraw.triTexels, true);
	}
	for (s32 i = 0; i < s_nativeRtDraw.now.modelCount; i++)
	{
		NativeRt_EmitModel(&s_nativeRtDraw.now.models[i]);
	}
}

//--------------------------------------------------------------------------------------------
// Static level mesh

internal void NativeRt_FreeStatic(void)
{
	struct NativeRtStatic *st = &s_nativeRtDraw.levelMesh;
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
	if (!s_nativeRt.enabled || !s_nativeRt.allocated || (s_nativeRtDraw.levelMesh.key == key))
	{
		return 0;
	}
	NativeDraw_Wait();
	if (NativeRt_EnvFloat("CTR_RT_LEVEL_SHADOWS", 1.0f) <= 0.0f)
	{
		if (s_nativeRtDraw.levelMesh.loaded)
		{
			NativeRt_FreeStatic();
			s_nativeRtDraw.levelMesh.version++;
		}
		s_nativeRtDraw.levelMesh.key = key;
		return 0;
	}
	return 1;
}

void NativeRt_SetStaticGeometry(u32 key, const float *triVerts, const u8 *triUv, const u32 *triTexture, const float *triColor, s32 triCount)
{
	struct NativeRtStatic *st = &s_nativeRtDraw.levelMesh;
	NativeDraw_Wait();
	NativeRt_FreeStatic();
	st->key = key;
	st->version++;
	NativeRt_FreeShapes();
	memset(s_nativeRtDraw.texAvgKeys, 0, sizeof(s_nativeRtDraw.texAvgKeys));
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
	if ((triUv != NULL) && (triTexture != NULL) && s_nativeRtDraw.cutouts)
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
			tri->emissive = (NativeRt_FindGlow(tri) != NULL) ? 1.0f : 0.0f;
			for (int k = 0; k < 3; k++)
			{
				tri->color[k] = (triColor != NULL) ? SDL_clamp(triColor[i * 3 + k], 0.0f, 1.0f) : 0.4f;
			}
			if ((st->texTexels != NULL) && (triTexture[i] != 0))
			{
				tri->tex = st->texCount++;
				NativeRt_WriteTexRecord(&st->texTexels[tri->tex * 8], &triUv[i * 6], triTexture[i]);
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
	NativeRt_PlaceLamps();

	const f64 ms = (f64)(SDL_GetPerformanceCounter() - start) * 1000.0 / (f64)SDL_GetPerformanceFrequency();
	Platform_LogWarn("[Special Nights] RT: level shadow mesh %d triangles (%d see-through), %d BVH nodes, built in %.1f ms\n", (int)count, (int)st->texCount,
	                 (int)st->nodeCount, ms);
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
		if (s_nativeRtDraw.ownerKeys[s] == owner)
		{
			return &s_nativeRtDraw.ownerViewport[s];
		}
		if (s_nativeRtDraw.ownerKeys[s] == 0)
		{
			s_nativeRtDraw.ownerKeys[s] = owner;
			s_nativeRtDraw.ownerViewport[s] = 0xff;
			return &s_nativeRtDraw.ownerViewport[s];
		}
	}
	return NULL;
}

internal void NativeRt_FrameAddLight(struct NativeRtFrame *frame, const float *pos, float radius, const float *color, const float *spotDir, float spotCos,
                                     const void *owner, const void *source)
{
	const u32 sourceKey = (source != NULL) ? NativeRt_Key(source) : 0u;
	for (s32 i = 0; (sourceKey != 0) && (i < frame->lightCount); i++)
	{
		if (frame->lights[i].sourceKey == sourceKey)
		{
			return;
		}
	}
	if (frame->lightCount >= NATIVE_RT_LIGHT_CAPACITY)
	{
		return;
	}
	struct NativeRtLight *light = &frame->lights[frame->lightCount++];
	memcpy(light->pos, pos, sizeof(light->pos));
	for (int i = 0; i < 3; i++)
	{
		light->color[i] = color[i] * frame->glow;
	}
	light->radius = radius;
	// Same key as NativeRt_SetCaptureOwner, so the owner's own model can be told apart.
	light->ownerKey = (owner != NULL) ? NativeRt_Key(owner) : 0u;
	light->sourceKey = sourceKey;
	light->pad = 0;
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

void NativeRt_AddLight(const float *pos, float radius, const float *color, const float *spotDir, float spotCos, const void *owner, const void *source)
{
	if (s_nativeRt.enabled && (pos != NULL) && (color != NULL) && (radius > 0.0f))
	{
		NativeRt_FrameAddLight(&s_nativeRt.next, pos, radius, color, spotDir, spotCos, owner, source);
	}
}

internal b32 NativeRt_FrameShows(const struct NativeRtFrame *frame, const float *center, float radius)
{
	// A cone wider than any player's view: 70 degrees to its side.
	const float cosine = 0.342f;
	const float sine = 0.940f;
	for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
	{
		if (!NativeRt_FrameHasView(frame, v))
		{
			continue;
		}
		const struct NativeRtViewport *vp = &frame->viewports[v];
		const float *m = vp->viewToWorld;
		const float to[3] = {center[0] - vp->pos[0], center[1] - vp->pos[1], center[2] - vp->pos[2]};
		const float length = sqrtf(m[2] * m[2] + m[5] * m[5] + m[8] * m[8]);
		const float ahead = (to[0] * m[2] + to[1] * m[5] + to[2] * m[8]) / SDL_max(length, 1e-6f);
		const float aside = sqrtf(SDL_max(to[0] * to[0] + to[1] * to[1] + to[2] * to[2] - ahead * ahead, 0.0f));
		if ((aside * cosine - ahead * sine) < radius)
		{
			return true;
		}
	}
	return false;
}

int NativeRt_InView(const float *center, float radius)
{
	return NativeRt_FrameShows(&s_nativeRt.next, center, radius);
}

int NativeRt_GetSunDirection(float *out)
{
	if (!s_nativeRt.next.haveFrameParams || (s_nativeRt.next.sunEnabled <= 0.0f))
	{
		return 0;
	}
	memcpy(out, s_nativeRt.next.sunDir, sizeof(s_nativeRt.next.sunDir));
	return 1;
}

// The lights nearest to any player's camera, relative to their reach.
internal s32 NativeRt_PickLights(struct NativeRtScene *scene)
{
	float score[NATIVE_RT_LIGHT_CAPACITY];
	for (s32 i = 0; i < s_nativeRtDraw.now.lightCount; i++)
	{
		const struct NativeRtLight *light = &s_nativeRtDraw.now.lights[i];
		float best = 1e30f;
		for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
		{
			if (!NativeRt_DrawsView(v))
			{
				continue;
			}
			const float *c = s_nativeRtDraw.now.viewports[v].pos;
			const float dx = light->pos[0] - c[0], dy = light->pos[1] - c[1], dz = light->pos[2] - c[2];
			best = SDL_min(best, sqrtf(dx * dx + dy * dy + dz * dz) / light->radius);
		}
		// Light that ends outside the picture still costs every pixel a look.
		score[i] = NativeRt_FrameShows(&s_nativeRtDraw.now, light->pos, light->radius) ? best : 1e30f;
	}

	s32 count = 0;
	b32 taken[NATIVE_RT_LIGHT_CAPACITY] = {0};
	while (count < NATIVE_RT_MAX_LIGHTS)
	{
		s32 pick = -1;
		for (s32 i = 0; i < s_nativeRtDraw.now.lightCount; i++)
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
		const struct NativeRtLight *light = &s_nativeRtDraw.now.lights[pick];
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

// How much the light around a lamp or flame is not what it was, 0-1, from how
// far it goes in the time the bounce light remembers.
internal float NativeRt_LightStir(const struct NativeRtLight *light, const struct NativeRtLight *last)
{
	float changed = 0.0f;
	float peak = 0.4f; // a faint light may come and go
	for (int i = 0; i < 3; i++)
	{
		changed = SDL_max(changed, fabsf(light->color[i] - last->color[i]));
		peak = SDL_max(peak, SDL_max(light->color[i], last->color[i]));
	}
	// What bobs on the spot, and flames that flicker, do not count.
	const float moved = SDL_max(NativeRt_Distance(light->pos, last->pos) - 3.0f, 0.0f);
	const float stir = moved * 26.0f / light->radius + SDL_max(changed / peak - 0.3f, 0.0f) * 2.0f;
	return SDL_min(stir, 1.0f);
}

internal void NativeRt_AddStir(struct NativeRtScene *scene, const float *pos, float radius, float amount)
{
	if ((amount < 0.1f) || !NativeRt_FrameShows(&s_nativeRtDraw.now, pos, radius))
	{
		return;
	}
	float best = 1e30f;
	for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
	{
		if (NativeRt_DrawsView(v))
		{
			best = SDL_min(best, NativeRt_Distance(pos, s_nativeRtDraw.now.viewports[v].pos));
		}
	}
	const float weight = amount * radius / SDL_max(best, radius);
	if (weight < 0.05f)
	{
		return;
	}
	// The ones that take up the most of the picture.
	s32 at = scene->stirCount;
	while ((at > 0) && (scene->stirWeight[at - 1] < weight))
	{
		at--;
	}
	if (at >= NATIVE_RT_MAX_STIRS)
	{
		return;
	}
	scene->stirCount = SDL_min(scene->stirCount + 1, NATIVE_RT_MAX_STIRS);
	for (s32 i = scene->stirCount - 1; i > at; i--)
	{
		memcpy(scene->stirs[i], scene->stirs[i - 1], sizeof(scene->stirs[i]));
		scene->stirAmount[i] = scene->stirAmount[i - 1];
		scene->stirWeight[i] = scene->stirWeight[i - 1];
	}
	memcpy(scene->stirs[at], pos, 3 * sizeof(float));
	scene->stirs[at][3] = radius;
	scene->stirAmount[at] = amount;
	scene->stirWeight[at] = weight;
}

// Where a light moved, came or went since the last frame: the bounce light that
// is remembered there is no longer true.
internal void NativeRt_FindStirs(struct NativeRtScene *scene)
{
	const s32 lastCount = s_nativeRtDraw.lastLightCount;
	b32 found[NATIVE_RT_LIGHT_CAPACITY] = {0};
	s32 guess = 0; // mostly the same lights in the same order

	scene->stirCount = 0;
	for (s32 i = 0; i < s_nativeRtDraw.now.lightCount; i++)
	{
		const struct NativeRtLight *light = &s_nativeRtDraw.now.lights[i];
		struct NativeRtLight dark = *light;
		const struct NativeRtLight *last = &dark;
		memset(dark.color, 0, sizeof(dark.color));
		for (s32 k = 0; k < lastCount; k++)
		{
			const s32 index = (guess + k) % lastCount;
			if (s_nativeRtDraw.lastLights[index].sourceKey == light->sourceKey)
			{
				found[index] = true;
				guess = index + 1;
				last = &s_nativeRtDraw.lastLights[index];
				break;
			}
		}
		NativeRt_AddStir(scene, light->pos, light->radius, NativeRt_LightStir(light, last));
	}
	for (s32 i = 0; i < lastCount; i++)
	{
		if (!found[i])
		{
			struct NativeRtLight dark = s_nativeRtDraw.lastLights[i];
			memset(dark.color, 0, sizeof(dark.color));
			NativeRt_AddStir(scene, dark.pos, dark.radius, NativeRt_LightStir(&dark, &s_nativeRtDraw.lastLights[i]));
		}
	}
	memcpy(s_nativeRtDraw.lastLights, s_nativeRtDraw.now.lights, (size_t)s_nativeRtDraw.now.lightCount * sizeof(s_nativeRtDraw.now.lights[0]));
	s_nativeRtDraw.lastLightCount = s_nativeRtDraw.now.lightCount;
}

// Two axes across the sun's light, and what the casters cover along them.
internal void NativeRt_SunAxes(struct NativeRtScene *scene)
{
	const float *d = s_nativeRtDraw.now.sunDir;
	float *right = scene->sunRight;
	float *up = scene->sunUp;
	const float side[3] = {(fabsf(d[1]) < 0.9f) ? 0.0f : 1.0f, (fabsf(d[1]) < 0.9f) ? 1.0f : 0.0f, 0.0f};
	right[0] = d[1] * side[2] - d[2] * side[1];
	right[1] = d[2] * side[0] - d[0] * side[2];
	right[2] = d[0] * side[1] - d[1] * side[0];
	const float length = sqrtf(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]);
	for (int i = 0; i < 3; i++)
	{
		right[i] /= SDL_max(length, 1e-6f);
	}
	up[0] = d[1] * right[2] - d[2] * right[1];
	up[1] = d[2] * right[0] - d[0] * right[2];
	up[2] = d[0] * right[1] - d[1] * right[0];

	const s32 count = s_nativeRtDraw.now.modelCount + s_nativeRtDraw.casterCount;
	scene->casterRects = (count <= NATIVE_RT_CASTER_RECTS) ? &s_nativeRtDraw.casterRects[0][0] : NULL;
	scene->casterRectCount = (count <= NATIVE_RT_CASTER_RECTS) ? count : 0;
	for (s32 i = 0; i < scene->casterRectCount; i++)
	{
		const b32 model = i < s_nativeRtDraw.now.modelCount;
		const struct NativeRtTri *tri = model ? NULL : &s_nativeRtDraw.tris[s_nativeRtDraw.casterIndex[i - s_nativeRtDraw.now.modelCount]];
		const float *bmin = model ? s_nativeRtDraw.now.models[i].bmin : tri->bmin;
		const float *bmax = model ? s_nativeRtDraw.now.models[i].bmax : tri->bmax;
		float *rect = s_nativeRtDraw.casterRects[i];
		rect[0] = rect[1] = rect[2] = rect[3] = 0.0f;
		for (int k = 0; k < 3; k++)
		{
			const float center = (bmin[k] + bmax[k]) * 0.5f;
			const float half = (bmax[k] - bmin[k]) * 0.5f;
			rect[0] += center * right[k];
			rect[1] += center * up[k];
			rect[2] += half * fabsf(right[k]);
			rect[3] += half * fabsf(up[k]);
		}
	}
}

int NativeRt_BuildScene(struct NativeRtScene *scene)
{
	if (!s_nativeRtDraw.now.enabled || !s_nativeRtDraw.now.haveFrameParams || (s_nativeRtDraw.triCount == 0))
	{
		return 0;
	}

	const u64 start = SDL_GetPerformanceCounter();
	memset(s_nativeRtDraw.ownerKeys, 0, sizeof(s_nativeRtDraw.ownerKeys));

	for (s32 i = 0; i < s_nativeRtDraw.triCount; i++)
	{
		const struct NativeRtTri *tri = &s_nativeRtDraw.tris[i];
		float *normal = &s_nativeRtDraw.normalTexels[i * 4];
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

	s_nativeRtDraw.casterCount = 0;
	for (s32 i = 0; i < s_nativeRtDraw.triCount; i++)
	{
		const struct NativeRtTri *tri = &s_nativeRtDraw.tris[i];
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
			s_nativeRtDraw.casterIndex[s_nativeRtDraw.casterCount++] = (u32)i;
		}
	}

	const struct NativeRtStatic *st = &s_nativeRtDraw.levelMesh;
	if ((s_nativeRtDraw.casterCount == 0) && (s_nativeRtDraw.now.modelCount == 0) && (!st->loaded || (st->triCount == 0)))
	{
		return 0;
	}
	// Before the BVH puts the captured casters in its own order.
	NativeRt_SunAxes(scene);
	NativeRt_BuildCasters();

	s_nativeRtDraw.statBuildTicks += SDL_GetPerformanceCounter() - start;
	s_nativeRtDraw.statTris += (u32)s_nativeRtDraw.triCount;
	s_nativeRtDraw.statCasters += (u32)s_nativeRtDraw.casterCount;
	s_nativeRtDraw.statLogEntries += (s_nativeRtDraw.now.log != NULL) ? (u32)s_nativeRtDraw.now.log->count : 0u;

	scene->nodeTexels = (const float *)s_nativeRtDraw.nodes;
	scene->nodeCount = s_nativeRtDraw.nodeCount;
	scene->triTexels = s_nativeRtDraw.triTexels;
	scene->triCount = s_nativeRtDraw.casterCount;
	scene->staticNodeTexels = st->loaded ? (const float *)st->nodes : NULL;
	scene->staticNodeCount = st->loaded ? st->nodeCount : 0;
	scene->staticTriTexels = st->loaded ? st->triTexels : NULL;
	scene->staticTriCount = st->loaded ? st->triCount : 0;
	scene->staticVersion = st->version;
	scene->texTexels = s_nativeRtDraw.texTexels;
	scene->texCount = s_nativeRtDraw.texCount;
	scene->staticTexTexels = st->loaded ? st->texTexels : NULL;
	scene->staticTexCount = st->loaded ? st->texCount : 0;
	scene->normalTexels = s_nativeRtDraw.normalTexels;
	scene->normalCount = s_nativeRtDraw.triCount;
	scene->sunDir[0] = s_nativeRtDraw.now.sunDir[0];
	scene->sunDir[1] = s_nativeRtDraw.now.sunDir[1];
	scene->sunDir[2] = s_nativeRtDraw.now.sunDir[2];
	scene->sunEnabled = s_nativeRtDraw.now.sunEnabled;
	scene->sunStatic = s_nativeRtDraw.now.sunStatic;
	scene->bounceRange = s_nativeRtDraw.now.bounceRange;
	scene->bounceStrength = s_nativeRtDraw.now.bounceStrength;
	scene->bounceCount = s_nativeRtDraw.now.bounces;
	scene->quality = &s_nativeRtSteps[s_nativeRtDraw.now.step];
	scene->view = s_nativeRtDraw.now.view;
	scene->night = s_nativeRtDraw.now.night ? 1.0f : 0.0f;
	memcpy(scene->sunColor, s_nativeRtDraw.now.sunColor, sizeof(scene->sunColor));
	scene->shadowDepth = s_nativeRtDraw.now.shadowDepth;
	scene->shadowSoft = s_nativeRtDraw.now.shadowSoft;
	memcpy(scene->skyColor, s_nativeRtDraw.now.skyColor, sizeof(scene->skyColor));
	memcpy(scene->groundColor, s_nativeRtDraw.now.groundColor, sizeof(scene->groundColor));
	memcpy(scene->ambientFloor, s_nativeRtDraw.now.ambientFloor, sizeof(scene->ambientFloor));
	scene->up[0] = 0.0f;
	scene->up[1] = s_nativeRtDraw.now.upSign;
	scene->up[2] = 0.0f;
	NativeRt_AddLamps();
	scene->lightCount = NativeRt_PickLights(scene);
	NativeRt_FindStirs(scene);
	for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
	{
		const struct NativeRtViewport *vp = &s_nativeRtDraw.now.viewports[NativeRt_DrawsView(v) ? v : 0];
		memcpy(scene->viewToWorld[v], vp->viewToWorld, sizeof(scene->viewToWorld[v]));
		memcpy(scene->viewPos[v], vp->pos, sizeof(scene->viewPos[v]));
		memcpy(scene->worldToView[v], vp->worldToView, sizeof(scene->worldToView[v]));
		const s32 drawn = NativeRt_DrawsView(v) ? v : 0;
		const b32 known = NativeRt_DrawsView(v) && (vp->projDist > 0.0f) && (s_nativeRtDraw.drawOfsStamp[drawn] == s_nativeRtDraw.now.number + 1);
		scene->screen[v][0] = vp->projOfs[0] + s_nativeRtDraw.drawOfs[drawn][0];
		scene->screen[v][1] = vp->projOfs[1] + s_nativeRtDraw.drawOfs[drawn][1];
		scene->screen[v][2] = known ? vp->projDist : 0.0f;
		scene->screen[v][3] = vp->projDist / NATIVE_RT_VIEW_Y_UNSCALE;
	}
	return 1;
}

void NativeRt_ReportStats(int pixelsLit)
{
	(void)pixelsLit;
	if (!s_nativeRtDraw.now.enabled)
	{
		return;
	}

	if (++s_nativeRtDraw.statsFrames < NATIVE_RT_STATS_INTERVAL)
	{
		return;
	}

	const f64 frames = (f64)s_nativeRtDraw.statsFrames;
	const f64 buildMs = (f64)s_nativeRtDraw.statBuildTicks * 1000.0 / (f64)SDL_GetPerformanceFrequency() / frames;
	const f64 hitRate = (s_nativeRtDraw.statLookups > 0) ? 100.0 * (f64)s_nativeRtDraw.statHits / (f64)s_nativeRtDraw.statLookups : 0.0;
	Platform_LogWarn("[Special Nights] RT: %.0f tris/frame (%.0f dynamic casters, %d level), %.0f projections/frame, vertex match %.1f%%, BVH build "
	                 "%.2f ms, sun %s, %d bounces\n",
	                 (f64)s_nativeRtDraw.statTris / frames, (f64)s_nativeRtDraw.statCasters / frames, (int)s_nativeRtDraw.levelMesh.triCount,
	                 (f64)s_nativeRtDraw.statLogEntries / frames, hitRate, buildMs, s_nativeRtDraw.now.sunEnabled > 0.0f ? "on" : "off",
	                 (int)s_nativeRtDraw.now.bounces);

	s_nativeRtDraw.statsFrames = 0;
	s_nativeRtDraw.statLookups = 0;
	s_nativeRtDraw.statHits = 0;
	s_nativeRtDraw.statBuildTicks = 0;
	s_nativeRtDraw.statTris = 0;
	s_nativeRtDraw.statCasters = 0;
	s_nativeRtDraw.statLogEntries = 0;
}

//--------------------------------------------------------------------------------------------
// From the game to the drawing and back

void NativeRt_HandOver(void)
{
	struct NativeRtFrame *now = &s_nativeRtDraw.now;
	*now = s_nativeRt.next;
	now->enabled = s_nativeRt.enabled && s_nativeRt.allocated;
	now->night = s_nativeRt.night;
	now->nightSky = NativeRt_NightActive();
	if (now->nightSky)
	{
		NativeRt_NightSkyScale(now->nightSkyScale);
	}
	now->view = s_nativeRt.view;
	now->step = NativeRt_StepIndex();
	now->bounces = NativeRt_BounceCount(NativeRt_GetBounceLevel());
	now->share = 1.0f / (float)SDL_max(s_nativeRt.pictures, 1);
	// Without a capture in this frame there is only the last one's log.
	now->log = (s_nativeRt.captureFrame == now->number + 1) ? s_nativeRt.captureLog : NULL;
	NativeRt_LightPads(now);
}

void NativeRt_BeginPicture(void)
{
	NativeRt_SkinModels();
}

void NativeRt_EndPicture(void)
{
	s_nativeRtDraw.triCount = 0;
	s_nativeRtDraw.texCount = 0;
	s_nativeRtDraw.skinned = 0;
	NativeRt_UpdatePadColors();
	// VRAM changes now and then (menus, animated textures): refresh the colours,
	// a few each frame. All at once would be a hitch.
	for (u32 slot = s_nativeRtDraw.now.number % NATIVE_RT_TEXAVG_REFRESH; slot < NATIVE_RT_TEXAVG_SLOTS; slot += NATIVE_RT_TEXAVG_REFRESH)
	{
		s_nativeRtDraw.texAvgKeys[slot] = 0;
	}
}

void NativeRt_PictureDrawn(void)
{
	for (s32 i = 0; i < s_nativeRtDraw.gpuReports; i++)
	{
		NativeRt_UpdateGpuTimes(s_nativeRtDraw.gpuTimes[i]);
	}
	s_nativeRtDraw.gpuReports = 0;
	if (s_nativeRtDraw.failed)
	{
		s_nativeRtDraw.failed = false;
		NativeRt_SetRendererReady(0);
	}
}

void NativeRt_EndFrame(void)
{
	struct NativeRtFrame *next = &s_nativeRt.next;
	const s32 other = (next->modelTris == s_nativeRt.modelTris[0]) ? 1 : 0;
	NativeRt_UpdateTimings();
	NativeRt_UpdateAuto();
	next->lightCount = 0;
	next->modelCount = 0;
	next->modelTriCount = 0;
	next->modelTris = s_nativeRt.modelTris[other];
	next->modelSkins = s_nativeRt.modelSkins[other];
	memset(next->modelOwners, 0, sizeof(next->modelOwners));
	next->tintCount = 0;
	s_nativeRt.tintOpen = 0;
	next->number++;
	if (s_nativeRt.captureFrame != next->number)
	{
		// No capture happened in the frame that just ended.
		next->haveFrameParams = false;
	}
}
