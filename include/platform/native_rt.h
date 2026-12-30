#ifndef NATIVE_RT_H
#define NATIVE_RT_H

#include <ctr_types.h>

// NOTE: Special Nights ray traced lighting ("RT"). Optional and off by
// default; PageUp toggles it, PageDown cycles debug views, --rt starts with it
// on. The PS1 raster output (snapped vertices, affine textures, dithering) is
// untouched; RT relights it with a warm sun and its shadows, cool sky light,
// coloured light bouncing between surfaces, and the light of flames, rockets,
// explosions, portals, nitro crates and boost pads. Night mode swaps the
// sun for the moon and adds kart headlights and glowing pickups. The HUD,
// smoke and flames are never shaded.
//
// How the 3D scene is recovered: the game hands the GPU 2D screen positions
// only. While the track and the 3D instances (karts, items, scenery) render,
// every GTE perspective projection is logged with its exact camera-space
// position. When the GPU parses a polygon, each vertex's screen position is
// matched against that log (the newest projection made before the polygon
// was allocated), which yields per-vertex 3D positions in that player's view
// space, converted to world space with the player's camera. Split screen works
// the same way, each viewport with its own camera.
//
// What casts shadows does not depend on what is drawn, so that shadows hold
// still while the camera moves: the track is a static BVH built once per level
// from the full detail of its quad blocks, models are decoded whole every frame
// (sides facing away and models off screen too). Pixels of the track are lit
// from that static mesh as well, whatever detail level they were drawn with.

enum NativeRtView
{
	NATIVE_RT_VIEW_LIT,      // final image
	NATIVE_RT_VIEW_LIGHTING, // the light only (direct + bounce), in colour
	NATIVE_RT_VIEW_COVERAGE, // green: pixel has 3D data, red: no 3D data
	NATIVE_RT_VIEW_NORMALS,  // face normals
	NATIVE_RT_VIEW_BOUNCE,   // sky and bounce light only
	NATIVE_RT_VIEW_COUNT
};

#define NATIVE_RT_MAX_VIEWPORTS      4
#define NATIVE_RT_MAX_LIGHTS         24
#define NATIVE_RT_MAX_STIRS          12

// Triangle flags (also read by the shaders).
#define NATIVE_RT_TRI_CASTS_SHADOW   1u
#define NATIVE_RT_TRI_EMISSIVE       2u // glows
#define NATIVE_RT_TRI_NO_SELF        8u // its own model casts no shadow on it
#define NATIVE_RT_TRI_VIEWPORT_SHIFT 4  // 2 bits: which player's view the triangle came from
#define NATIVE_RT_TRI_LEVEL          64u
#define NATIVE_RT_TRI_COARSE         128u // see NativeRt_SetCaptureCoarse

// What a capture window draws.
#define NATIVE_RT_CAPTURE_LEVEL      0 // track geometry, drawn with each player's view matrix
#define NATIVE_RT_CAPTURE_INSTANCES  1 // models; the viewport comes from NativeRt_SetCaptureOwner

// NativeRt_SetCaptureOwner flags.
#define NATIVE_RT_OWNER_EMISSIVE     1u
#define NATIVE_RT_OWNER_MODEL        2u // drawn from its model data: NativeRt_AddModel has its shadow
#define NATIVE_RT_OWNER_FACING       4u // turns to face the camera

// Configuration.
void NativeRt_ConfigureFromArgs(int argc, char **argv);
int NativeRt_IsEnabled(void);
void NativeRt_Toggle(void);
void NativeRt_SetEnabled(int on);
// On only because it is night: it goes off with it.
int NativeRt_IsEnabledByNight(void);
// Whether this graphics card can do it.
int NativeRt_IsAvailable(void);
void NativeRt_CycleView(void);
int NativeRt_GetView(void);
void NativeRt_SetView(int view);

// Night mode: moonlight, headlights and glowing pickups. Turning it on also
// turns RT on (when the GPU can run it).
void NativeRt_SetNightMode(int on);
int NativeRt_GetNightMode(void);
// Whether the frame is being lit as night (night mode and RT both active).
int NativeRt_NightActive(void);
// How a place is lit, by day and by night.
struct NativeRtLook
{
	float azimuth;    // where the sun (or moon) stands, degrees
	float elevation;  // degrees above the horizon
	float shadows;    // 1: it shines from there and casts shadows, 0: an even fill (caves)
	float depth;      // how much of the sun a shadow takes away, 1 = all of it
	float soft;       // width of the shadows' soft edges, 1 = default, 0 = sharp
	float sun;        // its strength, 1 = default
	float sky;        // strength of the light from the sky
	float warmth;     // 0 neutral, 1 default: warm sun and cool sky
	float minimum;    // light level nothing gets darker than, 1 = default
	float bounce;     // strength of the light surfaces pass on, 1 = default
	float glow;       // strength of flames, rockets, pads, headlights
	float lamps;      // strength of the lamps found on the track, 1 = default
	float finder;     // how readily something bright counts as a lamp: 0 never, 1 nearly always
	float headlights; // enum NativeRtHeadlights
};

enum NativeRtHeadlights
{
	NATIVE_RT_HEADLIGHTS_OFF,
	NATIVE_RT_HEADLIGHTS_AUTO, // at night, and by day where it is dark
	NATIVE_RT_HEADLIGHTS_ON,
};
void NativeRt_DefaultLook(s32 levelId, int night, struct NativeRtLook *out);
// The look in use for the level being played (day or night); defaults until set.
void NativeRt_SetLook(s32 levelId, int night, const struct NativeRtLook *look);
void NativeRt_GetLook(s32 levelId, int night, struct NativeRtLook *out);

// Weather that comes and goes over the look above, by day; NULL: none.
struct NativeRtWeather
{
	float azimuth, elevation; // where the sun is, once it has turned
	b32 turned;
	float sun; // what is left of its strength
	float sky; // how much more comes from the sky instead
	float color[3];
	float flash; // of lightning, 0-1
};
void NativeRt_SetWeather(const struct NativeRtWeather *weather);

// How far light bounces: each level adds surfaces per ray and rays per pixel.
#define NATIVE_RT_BOUNCE_LEVELS        7
#define NATIVE_RT_BOUNCE_LEVEL_DEFAULT 3
void NativeRt_SetBounceLevel(int level);
int NativeRt_GetBounceLevel(void);
// How many surfaces a ray visits at that level.
int NativeRt_BounceCount(int level);

// How finely the light is traced. AUTO goes up and down by itself, so that a frame
// is done in time.
enum NativeRtQualityMode
{
	NATIVE_RT_QUALITY_AUTO,
	NATIVE_RT_QUALITY_LOW,
	NATIVE_RT_QUALITY_MEDIUM,
	NATIVE_RT_QUALITY_HIGH,
	NATIVE_RT_QUALITY_MAX,
	NATIVE_RT_QUALITY_COUNT,
};
void NativeRt_SetQuality(int mode);
int NativeRt_GetQuality(void);

// One step of the ladder the modes above stand on.
struct NativeRtQualityStep
{
	float density;    // light pixels per PS1 pixel, at most
	s32 giDivisor;    // how much coarser the bounce light is
	s32 sunRays;      // per light pixel, where a shadow's edge may be
	s32 giRays;       // per bounce pixel that was in the last frame too
	s32 giRaysNew;    // per bounce pixel that was not
	s32 lightShadows; // so many lights cast shadows on a pixel: the strongest
	s32 filterPasses;
	s32 wideUpsample;
	s32 maxBounces;
	float cost; // relative
};

// Where the time goes, averaged over the last half second or so. Milliseconds.
struct NativeRtTimings
{
	b32 haveGpu; // the driver can time the GPU: the first five are real
	float picture;
	float direct;
	float bounce;
	float filter;
	float composite;
	float gpuLast; // of one picture, the others are averages
	float gpu;   // all of the above
	float work;  // the game's side of a frame, without the wait for its turn
	float frame; // from frame to frame
	float worst; // the longest such stretch
	s32 late;    // frames that came late in the last ten seconds
	s32 step;    // of the ladder, from 1
	s32 steps;
};
void NativeRt_GetTimings(struct NativeRtTimings *out);
// How many pictures there are for each step of the game: 1, 2 or 4.
void NativeRt_SetPictures(s32 count);
// Renderer side: the GPU's times for one frame (picture .. composite).
void NativeRt_ReportGpuTimes(const float *milliseconds);
// Platform side: time spent waiting for the frame's turn.
void NativeRt_ReportWait(u64 ticks);

// Night colours for what stays outside the lighting: what the game writes to
// prim memory between these two calls is dimmed when the GPU parses it.
enum NativeRtNightTint
{
	NATIVE_RT_TINT_SKY,       // sky box, horizon glow, clear fills
	NATIVE_RT_TINT_PARTICLES, // smoke and dust; additive ones (fire, sparks) stay bright
};
void NativeRt_BeginNightTint(const void *primCursor, int kind);
void NativeRt_EndNightTint(const void *primCursor);
// GPU side: the colour scale for a primitive in such a range, or 0. additive:
// whether the primitive adds light.
int NativeRt_NightTint(const void *prim, int additive, float *outScale);
// The night sky colour scale (for the frame's background clear too).
int NativeRt_DrawnNight(float *outScale);

// Game side. Capture brackets the track and instance draws of every player.
// Each frame, before capturing: every player's camera. cameraMatrix is the
// world-to-view rotation (MATRIX, 4.12), viewProjMatrix the matrix the track
// renderer loads into the GTE for that player.
void NativeRt_SetViewport(int index, const void *cameraMatrix, const s16 *cameraPos, const void *viewProjMatrix);
void NativeRt_BeginCapture(void *primMemCursorPtr, const void *primStart, const void *primEnd, s32 levelId, s32 cameraToPlayerDistance, int kind);
void NativeRt_EndCapture(void);
// Instance captures: the viewport the next draws belong to (-1: skip them) and
// the instance, so one seen by several players casts a single shadow.
// ownerFlags: NATIVE_RT_OWNER_*. Resets the capture scale to 1.
void NativeRt_SetCaptureOwner(int viewport, const void *owner, u32 ownerFlags);
// Some draws hand the GTE enlarged coordinates (nearby models and all wheels
// come 4 times as big and 4 times as far away, for precision): the factor that
// brings them back to world size, for the current owner's draws.
void NativeRt_SetCaptureScale(float scale);
// The same per GTE input vertex, for the track's near-plane clip pass, which
// doubles some of a triangle's corners. Callers put it back to 1 afterwards.
void NativeRt_SetVertexScale(float v0, float v1, float v2);
// Track captures: whether the next draws lie over or under the full-detail track
// (far pieces, drawn with fewer corners). They are lit where that track is.
void NativeRt_SetCaptureCoarse(int coarse);

// A light for this frame, world space. spotDir NULL for a light that shines
// all round, else the direction and the cosine of the cone's half angle. The
// owner's own model does not shadow it (a headlight inside its kart). Lights
// added twice for one source (drawn for several players) count once.
void NativeRt_AddLight(const float *pos, float radius, const float *color, const float *spotDir, float spotCos, const void *owner, const void *source);
// Whether a sphere reaches into any player's picture.
int NativeRt_InView(const float *center, float radius);
// The direction towards the sun or moon, for models that face the camera: their
// shadows face the light instead. 0 when it does not shine.
int NativeRt_GetSunDirection(float *out);

// A whole model as a shadow caster for this frame, world space: every opaque
// triangle, whichever way it faces. While the owner has one, its captured
// triangles (NATIVE_RT_OWNER_MODEL) receive light but cast nothing. shape: what
// the triangles were decoded from; its BVH is kept and refitted to each pose.
struct NativeRtModelTri
{
	float pos[3][3];
	u8 uv[6];
	u32 tpageClut;  // tpage | clut << 16, 0 when not textured
	float color[3]; // vertex colour, 1 = neutral
};
void NativeRt_AddModel(const void *owner, const void *shape, const struct NativeRtModelTri *tris, s32 count, u32 ownerFlags);
int NativeRt_HasModel(const void *owner);

// World units of the chase camera's usual distance to a kart (scale for light sizes).
float NativeRt_SceneScale(void);

// Boost pads: one per track quad, handed over before the level mesh. Quads that
// touch act as one light, in the colour of the pad's texture.
struct NativeRtPad
{
	float bmin[3];
	float bmax[3];
	float normal[3];
	float corner[4][3]; // top left, top right, bottom left, bottom right
	int super;          // super turbo pad
};
void NativeRt_SetPads(const struct NativeRtPad *pads, s32 count);

// A piece of the track's surface, a quarter of a track quad. After the pads and
// before the level mesh: tells what is a pad's picture, and where lamps are
// (platform/native_rt_track.c).
struct NativeRtFace
{
	float pos[4][3]; // top left, top right, bottom left, bottom right
	float light[3];  // the light painted into its corners' colours, 1 = neutral
	u32 texture;     // tpage | clut << 16
	u8 uv[8];
	u32 picture; // the same for all pieces that show the same picture, 0: none
	int ground;  // karts drive on it
};
void NativeRt_SetFaces(const struct NativeRtFace *faces, s32 count);
// Lamps in use on this track, by the LAMP FINDER setting.
s32 NativeRt_LampCount(void);
// How much of the sky can be seen from a place, 0-1; -1: not known.
float NativeRt_SkyOpen(const float *pos);
// 0: a level that lies indoors.
int NativeRt_LevelHasSun(s32 levelId);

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
// The same of its brightest eighth.
void NativeRt_TextureBright(u32 tpageClut, const u8 *uv, int corners, float *outRgb);

// GTE side.
extern int g_nativeRtCaptureActive;
// Before the corners of one GTE command: whether they are to be logged at all.
int NativeRt_BeginProjections(void);
void NativeRt_RecordProjection(int vertex, u32 sxy, float x, float y, float z);
// Only for speed: a corner with this screen position is about to be recorded.
void NativeRt_ExpectProjection(u32 sxy);

// GPU side.
int NativeRt_IsCollecting(void);
// The view-space positions behind a polygon's corners, given where it keeps their screen
// positions. False if one is not known or they are of different views.
int NativeRt_LookupCorners(const s16 *const *xy, int corners, float (*outPos)[3], u32 *outInfo);
// Whether a polygon with this info belongs to a glowing owner (its blended
// polygons are light themselves: drawn over the lit picture, never shaded).
int NativeRt_InfoIsEmissive(u32 info);
// The G-buffer attributes (x/z, y/z, 1/z) of a triangle's corners. xy: the
// corners as drawn. A corner the GTE could not put where it belongs (its screen
// coordinates clamp at 1023) takes the values the triangle's plane has there.
void NativeRt_TriangleAttributes(const float *const pos[3], const s16 *const xy[3], const u32 info[3], float out[3][3]);

// What a polygon looks like, for alpha testing and bounce colour.
struct NativeRtSurface
{
	const u8 *uv;   // u0 v0 u1 v1 u2 v2 when textured from VRAM, else NULL
	u32 tpageClut;  // tpage | clut << 16
	float color[3]; // vertex colour, 1 = neutral (PS1 128 when textured, 255 when not)
	s32 winding;    // twice the signed area on screen, as the game's facing test sees it; 0 = unknown
};
// Where the draws of the view in info land on screen: added to the GTE's coordinates.
void NativeRt_NoteDrawOffset(u32 info, float x, float y);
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

	float sunDir[3];   // world space, towards the sun (or moon)
	float sunRight[3]; // two more axes, for maps drawn from the sun
	float sunUp[3];
	// What casters cover seen from the sun, along those axes: centre and half size.
	// NULL when they are too many to tell apart.
	const float *casterRects;
	s32 casterRectCount;
	float sunEnabled;
	float sunStatic; // 1: the level mesh blocks the sun; 0: only models do (menu scenes)
	float sunColor[3];
	float shadowDepth; // how much of the sun a shadow takes away
	float shadowSoft;  // radius of the sun's disc as a tangent
	float skyColor[3];
	float groundColor[3];  // light from below the horizon beyond the bounce range
	float ambientFloor[3]; // nothing gets darker than this
	float up[3];
	float bounceRange;
	s32 bounceCount;      // surfaces per ray
	float bounceStrength; // 1 = default
	float night;
	const struct NativeRtQualityStep *quality;
	s32 view;

	// Lights: (pos, radius), (colour, owner tag), (spot direction, cos), 12 floats each.
	s32 lightCount;
	float lights[NATIVE_RT_MAX_LIGHTS][12];

	// Around lights that moved, came or went since the last frame, (pos, radius), and how much
	// of the bounce light there is out of date (0-1). Biggest in the picture first.
	s32 stirCount;
	float stirs[NATIVE_RT_MAX_STIRS][4];
	float stirAmount[NATIVE_RT_MAX_STIRS];
	float stirWeight[NATIVE_RT_MAX_STIRS];

	// Per player: view space (what the G-buffer holds) to world.
	float viewToWorld[NATIVE_RT_MAX_VIEWPORTS][9];
	float viewPos[NATIVE_RT_MAX_VIEWPORTS][3];
	// And back: world to view space, and from there to display pixels
	// (x0 + x / z * fx, y0 + y / z * fy). fx is 0 where the view is not known.
	float worldToView[NATIVE_RT_MAX_VIEWPORTS][9];
	float screen[NATIVE_RT_MAX_VIEWPORTS][4];
};

// Triangle texels: (v0, id), (e1, owner tag), (e2, texture record + 1),
// (bounce colour, emissive strength).
#define NATIVE_RT_TRI_TEXELS 4

// The renderer reports whether it can run the ray tracer (GL 3.1+, float
// render targets, buffer textures). Without it RT stays off.
void NativeRt_SetRendererReady(int ready);
void NativeRt_RendererFailed(void); // the same, while drawing
int NativeRt_DrawsLit(void);
int NativeRt_BuildScene(struct NativeRtScene *scene);

// The game goes on while a frame is drawn (platform/native_draw.h), so the lighting has a
// side for each. The game hands its frame over, as often as it likes; the drawing works
// between BeginPicture (after each time) and EndPicture; then the game takes in what the
// drawing has to say with PictureDrawn, and ends its frame.
void NativeRt_HandOver(void);
void NativeRt_BeginPicture(void);
void NativeRt_EndPicture(void);
void NativeRt_PictureDrawn(void);
void NativeRt_EndFrame(void);
void NativeRt_ReportStats(int pixelsLit);

#endif
