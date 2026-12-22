#ifndef NATIVE_RT_H
#define NATIVE_RT_H

#include <ctr_types.h>

// NOTE: Special Nights ray traced lighting ("RT"). Optional and off by
// default; PageUp toggles it, PageDown cycles debug views, --rt starts with it
// on. The PS1 raster output (snapped vertices, affine textures, dithering) is
// untouched; RT adds sun shadows and ambient occlusion on top of it.
//
// How the 3D scene is recovered: the game hands the GPU 2D screen positions
// only. While the track and the 3D instances (karts, items, scenery) render,
// every GTE perspective projection is logged with its exact camera-space
// position. When the GPU parses a polygon, each vertex's screen position is
// matched against that log (the newest projection made before the polygon
// was allocated), which yields per-vertex 3D positions in that player's view
// space, converted to world space with the player's camera. Models form a
// per-frame BVH; the track itself is a static BVH built once per level from
// its quad blocks, so geometry off screen or facing away still casts shadows.
// Split screen works the same way, each viewport with its own camera.

enum NativeRtView
{
	NATIVE_RT_VIEW_LIT,      // final image
	NATIVE_RT_VIEW_LIGHTING, // shadow and AO only, in grey
	NATIVE_RT_VIEW_COVERAGE, // green: pixel has 3D data, red: no 3D data
	NATIVE_RT_VIEW_NORMALS,  // face normals
	NATIVE_RT_VIEW_COUNT
};

#define NATIVE_RT_MAX_VIEWPORTS 4

// Triangle flags (also read by the shaders).
#define NATIVE_RT_TRI_CASTS_SHADOW    1u
#define NATIVE_RT_TRI_VIEWPORT_SHIFT  4 // 2 bits: which player's view the triangle came from
#define NATIVE_RT_TRI_LEVEL           64u
#define NATIVE_RT_TRI_CUTOUT          128u // alpha-tested against its PS1 texture

// What a capture window draws.
#define NATIVE_RT_CAPTURE_LEVEL     0 // track geometry, drawn with each player's view matrix
#define NATIVE_RT_CAPTURE_INSTANCES 1 // models; the viewport comes from NativeRt_SetCaptureOwner

// Configuration.
void NativeRt_ConfigureFromArgs(int argc, char **argv);
int NativeRt_IsEnabled(void);
void NativeRt_Toggle(void);
void NativeRt_CycleView(void);
int NativeRt_GetView(void);

// Game side. Capture brackets the track and instance draws of every player.
// Each frame, before capturing: every player's camera. cameraMatrix is the
// world-to-view rotation (MATRIX, 4.12), viewProjMatrix the matrix the track
// renderer loads into the GTE for that player.
void NativeRt_SetViewport(int index, const void *cameraMatrix, const s16 *cameraPos, const void *viewProjMatrix);
void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, s32 levelId, s32 cameraToPlayerDistance, int kind);
void NativeRt_EndCapture(void);
// Instance captures: the viewport the next draws belong to (-1: skip them) and
// the instance, so one seen by several players casts a single shadow.
void NativeRt_SetCaptureOwner(int viewport, const void *owner);

// Static level mesh: the whole track casts shadows, not just what is on screen.
// The game side builds it once per level (9 floats per triangle, world space).
int NativeRt_WantsStaticGeometry(u32 key);
u32 NativeRt_LevelExcludeFlags(void);
// triUv (6 bytes per triangle) and triTexture (tpage | clut << 16) may be NULL;
// a triangle with texture 0 is opaque. Only pass textures with see-through
// texels (NativeRt_TextureHasHoles), the rest are cheaper as solid.
void NativeRt_SetStaticGeometry(u32 key, const float *triVerts, const u8 *triUv, const u32 *triTexture, s32 triCount);
// Whether the PS1 texture under these UVs has transparent (0) texels, from the
// CPU copy of VRAM.
int NativeRt_TextureHasHoles(u32 tpageClut, const u8 *uv, int corners);
// RT replaces the game's blob shadows under karts while it is active.
int NativeRt_HideBlobShadows(void);

// GTE side.
extern int g_nativeRtCaptureActive;
void NativeRt_RecordProjection(u32 sxy, s32 x, s32 y, s32 z);

// GPU side.
int NativeRt_IsCollecting(void);
int NativeRt_LookupVertex(const void *xyAddr, float *outPos, u32 *outInfo);
// uv (u0 v0 u1 v1 u2 v2) with tpageClut (tpage | clut << 16) for textured
// triangles, so see-through texels do not cast; NULL for untextured ones.
u32 NativeRt_AddTriangle(const float *p0, const float *p1, const float *p2, u32 flags, u32 info, const u8 *uv, u32 tpageClut);

// Renderer side: scene for the frame being presented.
struct NativeRtScene
{
	// Per-frame casters (models), world space.
	const float *nodeTexels; // 2 RGBA32F texels per BVH node
	s32 nodeCount;
	const float *triTexels; // 3 RGBA32F texels per caster triangle, BVH order
	s32 triCount;

	// The level mesh, world space; re-upload when staticVersion changes.
	const float *staticNodeTexels;
	s32 staticNodeCount;
	const float *staticTriTexels;
	s32 staticTriCount;
	u32 staticVersion;

	// Texture records for alpha-tested casters: 2 texels each, (u0 v0 u1 v1),
	// (u2 v2 tpage clut).
	const float *texTexels;
	s32 texCount;
	const float *staticTexTexels;
	s32 staticTexCount;

	// Every triangle drawn this frame: world normal, flags.
	const float *normalTexels; // 1 RGBA32F texel per triangle id - 1
	s32 normalCount;

	float sunDir[3]; // world space, towards the sun
	float sunEnabled;
	float aoRadius;

	// Per player: view space (what the G-buffer holds) to world.
	float viewToWorld[NATIVE_RT_MAX_VIEWPORTS][9];
	float viewPos[NATIVE_RT_MAX_VIEWPORTS][3];
};

// The renderer reports whether it can run the ray tracer (GL 3.1+, float
// render targets, buffer textures). Without it RT stays off.
void NativeRt_SetRendererReady(int ready);
int NativeRt_BuildScene(struct NativeRtScene *scene);
void NativeRt_EndFrame(void);
void NativeRt_ReportStats(int pixelsLit);

#endif
