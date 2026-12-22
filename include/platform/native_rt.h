#ifndef NATIVE_RT_H
#define NATIVE_RT_H

#include <ctr_types.h>

// NOTE: Special Nights ray traced lighting ("RT"). Optional and off by
// default; PageUp toggles it, PageDown cycles debug views, --rt starts with it
// on. The PS1 raster output (snapped vertices, affine textures, dithering) is
// untouched; RT relights it with a warm sun and its shadows, cool sky light,
// and one bounce of coloured light off nearby surfaces. Spessu Night mode
// swaps the sun for the moon and adds kart headlights and glowing pickups.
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
	NATIVE_RT_VIEW_LIGHTING, // the light only (direct + bounce), in colour
	NATIVE_RT_VIEW_COVERAGE, // green: pixel has 3D data, red: no 3D data
	NATIVE_RT_VIEW_NORMALS,  // face normals
	NATIVE_RT_VIEW_BOUNCE,   // sky and bounce light only
	NATIVE_RT_VIEW_COUNT
};

#define NATIVE_RT_MAX_VIEWPORTS 4
#define NATIVE_RT_MAX_LIGHTS    16

// Triangle flags (also read by the shaders).
#define NATIVE_RT_TRI_CASTS_SHADOW    1u
#define NATIVE_RT_TRI_EMISSIVE        2u // glows (Spessu Night pickups)
#define NATIVE_RT_TRI_VIEWPORT_SHIFT  4  // 2 bits: which player's view the triangle came from
#define NATIVE_RT_TRI_LEVEL           64u
#define NATIVE_RT_TRI_CUTOUT          128u // alpha-tested against its PS1 texture

// What a capture window draws.
#define NATIVE_RT_CAPTURE_LEVEL     0 // track geometry, drawn with each player's view matrix
#define NATIVE_RT_CAPTURE_INSTANCES 1 // models; the viewport comes from NativeRt_SetCaptureOwner

// NativeRt_SetCaptureOwner flags.
#define NATIVE_RT_OWNER_EMISSIVE 1u

// Configuration.
void NativeRt_ConfigureFromArgs(int argc, char **argv);
int NativeRt_IsEnabled(void);
void NativeRt_Toggle(void);
void NativeRt_CycleView(void);
int NativeRt_GetView(void);

// Spessu Night: moonlight, headlights and glowing pickups. Turning it on also
// turns RT on (when the GPU can run it).
void NativeRt_SetNightMode(int on);
int NativeRt_GetNightMode(void);
// Whether the frame is being lit as night (night mode and RT both active).
int NativeRt_NightActive(void);
// The night sky: what the game writes to prim memory between these two calls
// (sky box, horizon glow, clear fills) is dimmed when the GPU parses it.
void NativeRt_BeginSky(const void *primCursor);
void NativeRt_EndSky(const void *primCursor);
// GPU side: the colour scale for a primitive in a sky range, or 0.
int NativeRt_SkyTint(const void *prim, float *outScale);
// The night sky colour scale (for the frame's background clear too).
void NativeRt_NightSkyScale(float *outScale);

// Game side. Capture brackets the track and instance draws of every player.
// Each frame, before capturing: every player's camera. cameraMatrix is the
// world-to-view rotation (MATRIX, 4.12), viewProjMatrix the matrix the track
// renderer loads into the GTE for that player.
void NativeRt_SetViewport(int index, const void *cameraMatrix, const s16 *cameraPos, const void *viewProjMatrix);
void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, s32 levelId, s32 cameraToPlayerDistance, int kind);
void NativeRt_EndCapture(void);
// Instance captures: the viewport the next draws belong to (-1: skip them) and
// the instance, so one seen by several players casts a single shadow.
// ownerFlags: NATIVE_RT_OWNER_*.
void NativeRt_SetCaptureOwner(int viewport, const void *owner, u32 ownerFlags);

// A light for this frame, world space. spotDir NULL for a light that shines
// all round, else the direction and the cosine of the cone's half angle. The
// owner's own model does not shadow it (a headlight inside its kart). Lights
// added twice for one owner (drawn for several players) count once.
void NativeRt_AddLight(const float *pos, float radius, const float *color, const float *spotDir, float spotCos, const void *owner);
// World units of the chase camera's distance to player 1's kart this frame
// (scale for light sizes), 0 when unknown.
float NativeRt_SceneScale(void);

// Static level mesh: the whole track casts shadows, not just what is on screen.
// The game side builds it once per level (9 floats per triangle, world space).
int NativeRt_WantsStaticGeometry(u32 key);
u32 NativeRt_LevelExcludeFlags(void);
// triUv (6 bytes per triangle) and triTexture (tpage | clut << 16) may be NULL;
// a triangle with texture 0 is opaque. Only pass textures with see-through
// texels (NativeRt_TextureHasHoles), the rest are cheaper as solid.
// triColor (3 floats per triangle, 0-1) is the colour light bounces off with,
// NULL for grey.
void NativeRt_SetStaticGeometry(u32 key, const float *triVerts, const u8 *triUv, const u32 *triTexture, const float *triColor, s32 triCount);
// From the CPU copy of VRAM: whether the PS1 texture under these UVs has
// transparent (0) texels, and its average colour (0-1) without them.
int NativeRt_TextureHasHoles(u32 tpageClut, const u8 *uv, int corners);
void NativeRt_TextureAverage(u32 tpageClut, const u8 *uv, int corners, float *outRgb);
// RT replaces the game's blob shadows under karts while it is active.
int NativeRt_HideBlobShadows(void);

// GTE side.
extern int g_nativeRtCaptureActive;
void NativeRt_RecordProjection(u32 sxy, s32 x, s32 y, s32 z);

// GPU side.
int NativeRt_IsCollecting(void);
int NativeRt_LookupVertex(const void *xyAddr, float *outPos, u32 *outInfo);

// What a polygon looks like, for alpha testing and bounce colour.
struct NativeRtSurface
{
	const u8 *uv;   // u0 v0 u1 v1 u2 v2 when textured from VRAM, else NULL
	u32 tpageClut;  // tpage | clut << 16
	float color[3]; // vertex colour, 1 = neutral (PS1 128 when textured, 255 when not)
};
u32 NativeRt_AddTriangle(const float *p0, const float *p1, const float *p2, u32 flags, u32 info, const struct NativeRtSurface *surface);

// Renderer side: scene for the frame being presented.
struct NativeRtScene
{
	// Per-frame casters (models), world space.
	const float *nodeTexels; // 2 RGBA32F texels per BVH node
	s32 nodeCount;
	const float *triTexels; // NATIVE_RT_TRI_TEXELS RGBA32F texels per caster triangle, BVH order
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

	float sunDir[3]; // world space, towards the sun (or moon)
	float sunEnabled;
	float sunColor[3];
	float skyColor[3];
	float groundColor[3]; // light from below the horizon beyond the bounce range
	float up[3];
	float aoRadius;
	float bounceRange;
	float night;

	// Lights: (pos, radius), (colour, owner tag), (spot direction, cos), 12 floats each.
	s32 lightCount;
	float lights[NATIVE_RT_MAX_LIGHTS][12];

	// Per player: view space (what the G-buffer holds) to world.
	float viewToWorld[NATIVE_RT_MAX_VIEWPORTS][9];
	float viewPos[NATIVE_RT_MAX_VIEWPORTS][3];
};

// Triangle texels: (v0, id), (e1, owner tag), (e2, texture record + 1),
// (bounce colour, emissive strength).
#define NATIVE_RT_TRI_TEXELS 4

// The renderer reports whether it can run the ray tracer (GL 3.1+, float
// render targets, buffer textures). Without it RT stays off.
void NativeRt_SetRendererReady(int ready);
int NativeRt_BuildScene(struct NativeRtScene *scene);
void NativeRt_EndFrame(void);
void NativeRt_ReportStats(int pixelsLit);

#endif
