#ifndef CTR_SLOP_CUP_H
#define CTR_SLOP_CUP_H

// Slop Cup: tracks built from scratch by code at load (native builds only).
//
// A stock level still loads from the disc for the models, icons and sounds
// every race shares. Everything that makes up the track (mesh, collision,
// visibility, checkpoints, AI paths, sky, map, textures, characters) is made
// here, in ordinary host memory and the native texture bank.

#if defined(CTR_NATIVE)

#define SLOP_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define SLOP_MAX(a, b) (((a) > (b)) ? (a) : (b))

struct SlopV3
{
	float x, y, z;
};

struct SlopRgb
{
	float r, g, b;
};

// One painted texture in the native texture bank, with its smaller versions.
enum SlopTexture
{
	SLOP_TEX_DIRT_A,
	SLOP_TEX_DIRT_B,
	SLOP_TEX_DIRT_C,
	SLOP_TEX_DIRT_D,
	SLOP_TEX_FOOTPRINT,
	SLOP_TEX_SHOULDER,
	SLOP_TEX_STRATA,
	SLOP_TEX_GRASS_LIP,
	SLOP_TEX_GRASS,
	SLOP_TEX_TALL_GRASS,
	SLOP_TEX_BLADES,
	SLOP_TEX_FLOOR_A,
	SLOP_TEX_FLOOR_B,
	SLOP_TEX_KERB,
	SLOP_TEX_BRICK_A,
	SLOP_TEX_BRICK_B,
	SLOP_TEX_PLATE,
	SLOP_TEX_WINDOW,
	SLOP_TEX_PEEK,
	SLOP_TEX_GULLET,
	SLOP_TEX_TONGUE,
	SLOP_TEX_STOMACH,
	SLOP_TEX_FEATHER,
	SLOP_TEX_BEAK,
	SLOP_TEX_TOOTH,
	SLOP_TEX_ROCK,
	SLOP_TEX_CAVE_FLOOR,
	SLOP_TEX_PLANK,
	SLOP_TEX_FLUFF,
	SLOP_TEX_HIDE,
	SLOP_TEX_TIN,
	SLOP_TEX_IRON,
	SLOP_TEX_APRON,
	SLOP_TEX_CHECKER,
	SLOP_TEX_BANNER,
	SLOP_TEX_SHUTTER,
	SLOP_TEX_BARK,
	SLOP_TEX_LEAF,
	SLOP_TEX_CRATE,
	SLOP_TEX_SIGN_SLOP,
	SLOP_TEX_SIGN_FINGERS,
	SLOP_TEX_SIGN_STARS,
	SLOP_TEX_SIGN_BEWARE,
	SLOP_TEX_SIGN_DUCK,
	SLOP_TEX_SIGN_FEED,
	SLOP_TEX_SIGN_WANTED,
	SLOP_TEX_SIGN_LATE,
	SLOP_TEX_SIGN_EXIT,
	SLOP_TEX_SIGN_KIDS,
	SLOP_TEX_SIGN_ARROW,
	SLOP_TEX_SLOP_0, // and the next seven
	SLOP_TEX_SHORE_0 = SLOP_TEX_SLOP_0 + 8,
	SLOP_TEX_BELT_0 = SLOP_TEX_SHORE_0 + 8,
	SLOP_TEX_BELT_1,
	SLOP_TEX_BELT_2,
	SLOP_TEX_BELT_3,
	SLOP_TEX_PAD_0,
	SLOP_TEX_PAD_1,
	SLOP_TEX_EYE,
	SLOP_TEX_TEETH,
	SLOP_TEX_SHADE,
	SLOP_TEX_COUNT,
	SLOP_TEX_SIGN_FIRST = SLOP_TEX_SIGN_SLOP,
	SLOP_TEX_SIGN_LAST = SLOP_TEX_SIGN_ARROW,
};

enum SlopAnimation
{
	SLOP_ANIM_SLOP,
	SLOP_ANIM_SHORE, // where it ends, on its left
	SLOP_ANIM_BELT,
	SLOP_ANIM_PAD,
	SLOP_ANIM_COUNT,
};

// How a stretch of track is walled in, and what its road is made of.
enum SlopSide
{
	SLOP_SIDE_CANYON,
	SLOP_SIDE_BANK,
	SLOP_SIDE_YARD,
	SLOP_SIDE_HALL,
	SLOP_SIDE_CAVE,
	SLOP_SIDE_BRIDGE,
	SLOP_SIDE_DUCT,
	SLOP_SIDE_LEDGE,
	SLOP_SIDE_BEAK,
	SLOP_SIDE_GULLET,
	SLOP_SIDE_STOMACH,
	SLOP_SIDE_OPEN,
	SLOP_SIDE_COUNT,
};

enum SlopRoad
{
	SLOP_ROAD_DIRT,
	SLOP_ROAD_FLOOR,
	SLOP_ROAD_CANAL, // throat, with a stream of slop down it
	SLOP_ROAD_TONGUE,
	SLOP_ROAD_FLESH,
	SLOP_ROAD_PLANK,
	SLOP_ROAD_CAVE,
	SLOP_ROAD_MEADOW,
};

struct SlopRowLook
{
	u8 left, right, road;
};

// The track while it is built, and what the race needs from it afterwards.
#define SLOP_MAX_VERTS    30000
#define SLOP_MAX_BLOCKS   5000
#define SLOP_MAX_TUFTS    96
#define SLOP_MAX_ROWS     520
#define SLOP_MAX_RIBBONS  4
#define SLOP_MAX_LAMPS    160
#define SLOP_MAX_CLUSTERS 200
#define SLOP_SIDE_POINTS  6
#define SLOP_ROW_CORNERS  (SLOP_SIDE_POINTS * 2 + 2 * 8 + 1)

enum SlopBlockFlag
{
	SLOP_BLOCK_HIDDEN = 1,    // collides, never drawn
	SLOP_BLOCK_NO_SHADOW = 2, // lets baked light and sight lines through
	SLOP_BLOCK_GLOW = 4,      // drawn at full brightness
	SLOP_BLOCK_DOUBLE_SIDED = 8,
	SLOP_BLOCK_LANDMARK = 32, // seen from far away
	SLOP_BLOCK_FLAT = 64,     // lies on the road, which is sorted behind it
};

struct SlopBlock
{
	u16 v[9];
	u16 quadFlags;
	u8 terrain;
	u8 flags;
	u8 cluster; // stretch of road it belongs to, for what is seen from where
	u8 ribbon;  // 0 for the main road and scenery
	u8 segment; // piece of that road
	s8 sort;    // pulls it in front of (below 0) or behind what it lies on
	void *tex[4];
	void *texLow;
};

struct SlopPit;

struct SlopRow
{
	struct SlopV3 center, right, forward;
	float half;
	float t;        // place on the control nodes
	float along;    // distance driven
	float dish;     // how far the road's sides curl up
	float bumps;    // how uneven the ground is
	float room[2];  // how far out the walls may reach, left and right; 0 for as far as they like
	b32 lowWalls;   // and where there is little room they stay low
	float verge[2]; // no wall but a rim to hop over, this much of its full size
	// What it looks like: part of the way from one look to another.
	struct SlopRowLook from, to;
	float change;
	const struct SlopPit *pit; // no road here
	float floorY;              // the bottom of it
	b32 upright;               // middle of a piece that stands up straight
	u8 face;                   // and its picture
};

struct SlopRibbon
{
	s32 firstVertex, rows, width, perRow;
	struct SlopRow *row;
	b32 closed;
	b32 ownNodes;      // a side road with checkpoints of its own
	s32 leaves, joins; // segments of the main road
};

// A clump of tall grass: nine corners, the lower three stay where they are.
struct SlopTuft
{
	struct SlopV3 foot;
	struct SlopV3 rest[6]; // tips and middles, left alone
	u16 firstVertex;
	float height;
	float bend[2]; // how far the tips are pushed over, along x and z
};

struct SlopLamp
{
	struct SlopV3 pos;
	struct SlopRgb color;
	float radius;
};

struct SlopSpot
{
	struct SlopV3 pos;
	struct SlopV3 forward, right;
	float half;
	s32 segment;
};

// The Shutter: a wall that opens for a moment.
struct SlopShutter
{
	s32 firstBlock, blocks;
	u16 verts[32];
	s32 vertCount;
	float baseY[32];
	struct SlopV3 center;
};

// A boost pad lying on the road: one pane of our own, and room for the disc's.
#define SLOP_MAX_PADS        24
#define SLOP_PAD_PANES       4
#define SLOP_PAD_HALF_WIDTH  165.0f
#define SLOP_PAD_HALF_LENGTH 145.0f
#define SLOP_PAD_APART       14.0f // half the gap between two next to each other
#define SLOP_KART_HALF_WIDTH 64.0f
#define SLOP_PAD_LIFT        5.0f
#define SLOP_UNDER_FLAT      4 // the road under pads and paint is sorted this much farther than it is

struct SlopPad
{
	float node, side;
	s32 firstBlock;
};

#define SLOP_BANNER_NODE 1.02f
#define SLOP_LAKE_Y      -1050.0f // the slop everything stands in
#define SLOP_POOL_FROM   18.20f   // the pool in the throat
#define SLOP_POOL_TO     19.60f
#define SLOP_POOL_DRY    0.72f  // where its dry side is
#define SLOP_DROWN_DEPTH 100.0f // how far under the slop karts get caught where it stands at height 0
#define SLOP_WADE_DEPTH  26.0f  // and anywhere else

struct SlopTrack
{
	struct SlopV3 pos[SLOP_MAX_VERTS];
	struct SlopRgb tint[SLOP_MAX_VERTS];
	// Baked light, and how much sun would fall here if nothing stood in its way
	// (ray tracing casts the sun's shadows itself).
	struct SlopRgb light[SLOP_MAX_VERTS];
	float sunShare[SLOP_MAX_VERTS];
	s32 vertCount;

	struct SlopBlock block[SLOP_MAX_BLOCKS];
	s32 blockCount;

	struct SlopRow rowStore[SLOP_MAX_ROWS * 2];
	s32 rowCount;
	struct SlopRibbon ribbon[SLOP_MAX_RIBBONS];
	s32 ribbonCount;

	struct SlopLamp lamp[SLOP_MAX_LAMPS];
	s32 lampCount;

	s32 mainSegments;
	float mainLength;
	struct SlopShutter shutter;
	struct SlopTuft tuft[SLOP_MAX_TUFTS];
	s32 tuftCount;
	struct SlopPad pad[SLOP_MAX_PADS];
	s32 padCount;
	s32 bannerVertex, bannerVertices; // our own banner
};

// Where the sun stands, in degrees, as the ray tracer counts them.
#define SLOP_SUN_AZIMUTH   35.0f
#define SLOP_SUN_ELEVATION 47.0f
#define SLOP_SUN_RED       0.94f
#define SLOP_SUN_GREEN     0.80f
#define SLOP_SUN_BLUE      0.60f

struct SlopTrack *SlopCup_Track(void);
// A place on the main road: node counts control nodes along the lap, side runs
// from -1 (left edge) to 1 (right edge).
struct SlopSpot SlopCup_SpotAt(float node, float side);
float SlopCup_NodeToRow(float node);
struct SlopV3 SlopCup_RoadPoint(const struct SlopRibbon *r, s32 row, float side);
float SlopCup_SlopMiddle(float node);
b32 SlopCup_StreamPoint(const struct SlopRibbon *r, s32 row, float part, struct SlopV3 *out);
struct SlopV3 SlopCup_DerekEye(float side, struct SlopV3 *way);
b32 SlopCup_SlopStream(float node);
u8 SlopCup_LaneTerrain(const struct SlopRow *row);
b32 SlopCup_BuildMesh(void);
b32 SlopCup_BuildLevelData(void);
void SlopCup_WriteLevel(struct Level *lev);
void SlopCup_WriteColors(b32 rayTraced);
void SlopCup_MoveShutter(float open);
void SlopCup_BendTuft(struct SlopTuft *tuft);
void SlopCup_BuildProps(void);
// A point on the main road, across and along from a place, following its bumps.
struct SlopV3 SlopCup_Drape(float node, float side, float across, float along, float lift);
struct SlopV3 SlopCup_PadPoint(const struct SlopPad *pad, s32 corner);
// What the stock level underneath lends (SlopCupItems.c).
void SlopCup_Borrow(struct Level *lev);
s32 SlopCup_RespawnNode(s32 node);
void SlopCup_BakeLight(void);

// Building blocks for scenery (SlopCupTrack.c).
s32 SlopCup_AddVertex(struct SlopV3 pos, struct SlopRgb tint);
struct SlopBlock *SlopCup_AddBlock(const u16 *index, void *const *tex, u16 quadFlags, u8 terrain, s32 segment, u8 flags);
void SlopCup_AddCatcher(const u16 *surface, s32 segment);
void SlopCup_AddLamp(struct SlopV3 pos, struct SlopRgb color, float radius);

// Rays through the finished mesh (SlopCupLight.c).
b32 SlopCup_RayBlocked(struct SlopV3 from, struct SlopV3 to);
void SlopCup_BuildRays(void);
struct SlopV3 SlopCup_SunDirection(void);
struct SlopRgb SlopCup_LightAt(struct SlopV3 pos, struct SlopV3 n, u8 kind, b32 castSun, float *sunShare);

// Flags in game/SlopCup/SlopCup.c.
void *SlopCup_Alloc(u32 bytes);
// Whether the own track is the one loaded (the level ID stays the donor's).
b32 SlopCup_Active(void);
// The next race loads the own track in place of its donor.
void SlopCup_Request(b32 request);
b32 SlopCup_Requested(void);
// Native texture and level pointers the level drawer may follow.
b32 SlopCup_OwnsSpan(u32 ptr, u32 size);

// Textures (SlopCupArt.c). Layouts are one face's window on a texture: tile
// (tu, tv) of nu x nv, seen in a mirror when nu is negative.
b32 SlopCup_PaintTextures(void);
struct IconGroup4 *SlopCup_Texture(enum SlopTexture texture, s32 nu, s32 nv, s32 tu, s32 tv);
void *SlopCup_AnimatedTexture(enum SlopAnimation animation, s32 nu, s32 nv, s32 tu, s32 tv);
struct AnimTex *SlopCup_AnimationList(void);
// Runs a moving texture of the loaded level along with ours; NULL when there is no room.
void *SlopCup_GuestAnimation(const void *tex);
void SlopCup_ForgetGuestAnimations(void);

// The menu's pictures (SlopCupPreview.c), and what the race draws of the map.
#define SLOP_PREVIEW_COUNT  3
#define SLOP_PREVIEW_WIDTH  256
#define SLOP_PREVIEW_HEIGHT 107
#define SLOP_PREVIEW_COLORS 64

void SlopCup_WriteMap(struct UIMapSpawnMetadata *out);

#endif

#endif
