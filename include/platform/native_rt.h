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
// was allocated), which yields per-vertex 3D positions. Those triangles form
// a per-frame BVH that a fragment shader traces against.

enum NativeRtView
{
	NATIVE_RT_VIEW_LIT,      // final image
	NATIVE_RT_VIEW_LIGHTING, // shadow and AO only, in grey
	NATIVE_RT_VIEW_COVERAGE, // green: pixel has 3D data, red: no 3D data
	NATIVE_RT_VIEW_NORMALS,  // face normals
	NATIVE_RT_VIEW_COUNT
};

// Triangle flags.
#define NATIVE_RT_TRI_CASTS_SHADOW 1u

// Configuration.
void NativeRt_ConfigureFromArgs(int argc, char **argv);
int NativeRt_IsEnabled(void);
void NativeRt_Toggle(void);
void NativeRt_CycleView(void);
int NativeRt_GetView(void);

// Game side. Capture brackets the 1P track and instance draws. The rotation
// is the pushbuffer's world-to-view camera matrix (4.12 fixed point).
void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, const s16 *worldToView3x3, s32 levelId,
                           s32 cameraToPlayerDistance);
void NativeRt_EndCapture(void);
// Within a capture window, 0 pauses logging (reflections, other cameras).
void NativeRt_SetCaptureFilter(int capture);
// RT replaces the game's blob shadows under karts while it is active.
int NativeRt_HideBlobShadows(void);

// GTE side.
extern int g_nativeRtCaptureActive;
void NativeRt_RecordProjection(u32 sxy, s32 x, s32 y, s32 z);

// GPU side.
int NativeRt_IsCollecting(void);
int NativeRt_LookupVertex(const void *xyAddr, float *outPos);
u32 NativeRt_AddTriangle(const float *p0, const float *p1, const float *p2, u32 flags);

// Renderer side: scene for the frame being presented.
struct NativeRtScene
{
	const float *nodeTexels; // 2 RGBA32F texels per BVH node
	s32 nodeCount;
	const float *triTexels; // 3 RGBA32F texels per caster triangle, BVH order
	s32 triCount;
	const float *normalTexels; // 1 RGBA32F texel per triangle id - 1
	s32 normalCount;
	float sunDir[3]; // view space, towards the sun
	float sunEnabled;
	float aoRadius;
};

// The renderer reports whether it can run the ray tracer (GL 3.1+, float
// render targets, buffer textures). Without it RT stays off.
void NativeRt_SetRendererReady(int ready);
int NativeRt_BuildScene(struct NativeRtScene *scene);
void NativeRt_EndFrame(void);
void NativeRt_ReportStats(int pixelsLit);

#endif
