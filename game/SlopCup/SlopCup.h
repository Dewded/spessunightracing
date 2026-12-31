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
	// On every track.
	SLOP_TEX_FLOOR_A,
	SLOP_TEX_FLOOR_B,
	SLOP_TEX_KERB,
	SLOP_TEX_BRICK_A,
	SLOP_TEX_BRICK_B,
	SLOP_TEX_PLATE,
	SLOP_TEX_WINDOW,
	SLOP_TEX_TOOTH,
	SLOP_TEX_PLANK,
	SLOP_TEX_FLUFF,
	SLOP_TEX_TIN,
	SLOP_TEX_IRON,
	SLOP_TEX_CHECKER,
	SLOP_TEX_BANNER,
	SLOP_TEX_SHUTTER,
	SLOP_TEX_CRATE,
	SLOP_TEX_SLOP,
	SLOP_TEX_GOOP,  // the same, four times over: it flows, see SlopCup_FlowingTexture
	SLOP_TEX_SHINE, // what is added on top of anything liquid
	SLOP_TEX_DROPS, // drops, bubbles and rings
	SLOP_TEX_BELT_0,
	SLOP_TEX_BELT_1,
	SLOP_TEX_BELT_2,
	SLOP_TEX_BELT_3,
	SLOP_TEX_PAD_0,
	SLOP_TEX_PAD_1,
	SLOP_TEX_EYE,
	SLOP_TEX_TEETH,
	SLOP_TEX_SHADE,
	SLOP_TEX_SHARED,

	// Derek's Gullet.
	SLOP_TEX_DIRT_A = SLOP_TEX_SHARED,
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
	SLOP_TEX_PEEK,
	SLOP_TEX_GULLET,
	SLOP_TEX_TONGUE,
	SLOP_TEX_STOMACH,
	SLOP_TEX_FEATHER,
	SLOP_TEX_BEAK,
	SLOP_TEX_ROCK,
	SLOP_TEX_CAVE_FLOOR,
	SLOP_TEX_HIDE,
	SLOP_TEX_APRON,
	SLOP_TEX_BARK,
	SLOP_TEX_LEAF,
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
	SLOP_TEX_STREAM_0,                         // and the next fifteen
	SLOP_TEX_SHORE_0 = SLOP_TEX_STREAM_0 + 16, // and as many of these
	SLOP_TEX_DEREK_END = SLOP_TEX_SHORE_0 + 16,

	// Slop Factory (SlopCupFactoryArt.c).
	SLOP_TEX_DECK_A = SLOP_TEX_DEREK_END,
	SLOP_TEX_DECK_B,
	SLOP_TEX_PANEL_A,
	SLOP_TEX_PANEL_B,
	SLOP_TEX_PANEL_C, // with something to read
	SLOP_TEX_PIPES,
	SLOP_TEX_MOLTEN,
	SLOP_TEX_HOT,
	SLOP_TEX_SPILL,
	SLOP_TEX_HAZARD,
	SLOP_TEX_RAIL,
	SLOP_TEX_GIRDER,
	SLOP_TEX_CURTAIN,
	SLOP_TEX_GOLD,
	SLOP_TEX_SECRET,
	SLOP_TEX_SIGN_WORKS,
	SLOP_TEX_SIGN_TEST,
	SLOP_TEX_SIGN_MIND,
	SLOP_TEX_SIGN_WRONG,
	SLOP_TEX_SIGN_SECRET,
	SLOP_TEX_SIGN_DAYS,
	SLOP_TEX_SIGN_SHIP,
	SLOP_TEX_SIGN_PRIZE,
	SLOP_TEX_SIGN_WAY,
	SLOP_TEX_LINE_0, // and the next fifteen
	SLOP_TEX_FACTORY_END = SLOP_TEX_LINE_0 + 16,

	// Kiiltävä muna (SlopCupEggArt.c).
	SLOP_TEX_PATH_A = SLOP_TEX_FACTORY_END,
	SLOP_TEX_PATH_B,
	SLOP_TEX_LAWN_A,
	SLOP_TEX_LAWN_B,
	SLOP_TEX_JUNGLE,
	SLOP_TEX_BAMBOO,
	SLOP_TEX_HUT_WINDOW, // the same with somebody at home
	SLOP_TEX_THATCH,
	SLOP_TEX_BASALT,
	SLOP_TEX_TWIGS,
	SLOP_TEX_ROSEWOOD,
	SLOP_TEX_SOUNDBOARD,
	SLOP_TEX_MAHOGANY,
	SLOP_TEX_ROSETTE,
	SLOP_TEX_STRING,
	SLOP_TEX_STRING_LIVE,
	SLOP_TEX_FRET,
	SLOP_TEX_PALM_TRUNK,
	SLOP_TEX_STICK,
	SLOP_TEX_CANE,
	SLOP_TEX_HUT_DOOR,
	SLOP_TEX_EGGPLANT,
	SLOP_TEX_VIPER,
	SLOP_TEX_SHELL,
	SLOP_TEX_WOVEN,
	SLOP_TEX_SLABS, // carved long before anybody remembers
	SLOP_TEX_BEACH,
	SLOP_TEX_IDOL,
	SLOP_TEX_MASK,
	SLOP_TEX_FENCE, // cut out from here on
	SLOP_TEX_INLAY,
	SLOP_TEX_VINES,
	SLOP_TEX_FROND,
	SLOP_TEX_JUNGLE_TREE,
	SLOP_TEX_BUSH,
	SLOP_TEX_REED,
	SLOP_TEX_PUDDLE,
	SLOP_TEX_SIGN_EGG, // and signs from here on
	SLOP_TEX_SIGN_WEATHER,
	SLOP_TEX_SIGN_SNAKES,
	SLOP_TEX_SIGN_NURSERY,
	SLOP_TEX_SIGN_TOUCH,
	SLOP_TEX_SIGN_GIFTS,
	SLOP_TEX_SIGN_STAIRS,
	SLOP_TEX_SIGN_BITES,
	SLOP_TEX_WATER,
	SLOP_TEX_EGG_END,

	// Olga's Plumbing (SlopCupSeaArt.c).
	SLOP_TEX_SEA_SAND_A = SLOP_TEX_EGG_END,
	SLOP_TEX_SEA_SAND_B,
	SLOP_TEX_SEA_GRAVEL,
	SLOP_TEX_SEA_ROCK,
	SLOP_TEX_EMBER_ROCK,
	SLOP_TEX_EMBER_ROOF,
	SLOP_TEX_COPPER,
	SLOP_TEX_PLUMBING,
	SLOP_TEX_BRASS,
	SLOP_TEX_GRATE_A,
	SLOP_TEX_GRATE_B,
	SLOP_TEX_TILES_A,
	SLOP_TEX_TILES_B,
	SLOP_TEX_PIPE_BED,
	SLOP_TEX_SEA_BED,
	SLOP_TEX_REEF,
	SLOP_TEX_OLGA,
	SLOP_TEX_TENTACLE, // the same with suckers
	SLOP_TEX_OLGA_EYE,
	SLOP_TEX_BLUE_PAD_0,
	SLOP_TEX_BLUE_PAD_1,
	SLOP_TEX_STRIPES,
	SLOP_TEX_NEON,
	SLOP_TEX_LANTERN,
	SLOP_TEX_POOL,
	SLOP_TEX_ACID,
	SLOP_TEX_LAVA,
	SLOP_TEX_FALL_0,                        // water that comes down, eight of it
	SLOP_TEX_SPRAY_0 = SLOP_TEX_FALL_0 + 8, // white in front of it, cut out
	SLOP_TEX_GLASS = SLOP_TEX_SPRAY_0 + 8,  // cut out from here on
	SLOP_TEX_KELP,
	SLOP_TEX_SEA_FAN,
	SLOP_TEX_ANEMONE,
	SLOP_TEX_GAUGE,
	SLOP_TEX_SIGN_OLGA, // and signs from here on
	SLOP_TEX_SIGN_ARMS,
	SLOP_TEX_SIGN_LEAKS,
	SLOP_TEX_SIGN_FAN,
	SLOP_TEX_SIGN_GAP,
	SLOP_TEX_SIGN_KNOCK,
	SLOP_TEX_SIGN_TIPS,
	SLOP_TEX_SIGN_VALVE,
	SLOP_TEX_SEA_END,

	SLOP_TEX_COUNT = SLOP_TEX_SEA_END,
};

enum SlopAnimation
{
	SLOP_ANIM_STREAM,
	SLOP_ANIM_SHORE, // where it ends, on its left
	SLOP_ANIM_BELT,
	SLOP_ANIM_PAD,
	SLOP_ANIM_LINE, // a slower belt, as fast as what lies on it, and as wide as the road
	SLOP_ANIM_BLUE_PAD,
	SLOP_ANIM_FALL,
	SLOP_ANIM_SPRAY,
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
	SLOP_SIDE_GANTRY, // a rail, and a long way down
	SLOP_SIDE_PLANT,  // machines
	SLOP_SIDE_WORKS,  // the same with a roof
	SLOP_SIDE_VERGE,  // grass, and open country
	SLOP_SIDE_JUNGLE,
	SLOP_SIDE_VILLAGE,
	SLOP_SIDE_BASALT, // black rock, overgrown
	SLOP_SIDE_NEST,
	SLOP_SIDE_NECK, // of a guitar
	SLOP_SIDE_BODY, // and the rest of it
	SLOP_SIDE_PIER,
	SLOP_SIDE_GROTTO, // a cave under the sea, high enough to jump in
	SLOP_SIDE_DOME,   // glass
	SLOP_SIDE_TUBE,   // the same, just wide enough
	SLOP_SIDE_PIPE,   // karts can drive up its sides
	SLOP_SIDE_ISLE,   // the edge of an island: no rail, and a long way down
	SLOP_SIDE_RIDGE,  // the same with rocks along it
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
	SLOP_ROAD_DECK, // steel plates
	SLOP_ROAD_PATH, // sand, with a row of white stones
	SLOP_ROAD_TEMPLE,
	SLOP_ROAD_FRETS,
	SLOP_ROAD_SOUNDBOARD,
	SLOP_ROAD_SAND,
	SLOP_ROAD_CLAY,
	SLOP_ROAD_GRAVEL, // loose: slows whoever has no turbo left
	SLOP_ROAD_TILES,
	SLOP_ROAD_TROUGH, // steel grating, curled up
	SLOP_ROAD_PIPE,   // round
};

struct SlopRowLook
{
	u8 left, right, road;
};

// The track while it is built, and what the race needs from it afterwards.
#define SLOP_MAX_VERTS    62000
#define SLOP_MAX_BLOCKS   9400
#define SLOP_MAX_TUFTS    96
#define SLOP_MAX_RIPPLES  1024
#define SLOP_MAX_ROWS     520
#define SLOP_MAX_RIBBONS  4
#define SLOP_MAX_LAMPS    288
#define SLOP_MAX_CLUSTERS 200
#define SLOP_SIDE_POINTS  6
#define SLOP_ROW_CORNERS  (SLOP_SIDE_POINTS * 2 + 2 * 8 + 1)

enum SlopBlockFlag
{
	SLOP_BLOCK_HIDDEN = 1,    // collides, never drawn
	SLOP_BLOCK_NO_SHADOW = 2, // lets baked light and sight lines through
	SLOP_BLOCK_GLOW = 4,      // drawn at full brightness
	SLOP_BLOCK_DOUBLE_SIDED = 8,
	SLOP_BLOCK_SMALL = 16,    // nobody misses it from afar, so it is not drawn there
	SLOP_BLOCK_LANDMARK = 32, // seen from far away
	SLOP_BLOCK_FLAT = 64,     // lies on the road, which is sorted behind it
	SLOP_BLOCK_HARD = 128,    // rock, iron, wood: nobody gets through it, see Slop_HardenScenery
	SLOP_BLOCK_LIQUID = 256,  // rolls, see SlopCupLiquid.c
	SLOP_BLOCK_SHINE = 512,   // its shine, which the game draws the way it draws its own water's
};

struct SlopBlock
{
	u16 v[9];
	u16 quadFlags;
	u16 flags;
	u8 terrain;
	u8 cluster; // stretch of road it belongs to, for what is seen from where
	u8 ribbon;  // 0 for the main road and scenery
	u8 segment; // piece of that road
	s8 sort;    // pulls it in front of (below 0) or behind what it lies on
	void *tex[4];
	void *texLow;
};

// ------------------------------------------------------------------ what a track is made of

struct SlopPlace
{
	s16 x, z, half;
};

struct SlopHeight
{
	float t;
	s16 y;
	float grade;
};

enum SlopPitKind
{
	SLOP_PIT_OPEN, // nothing at all, a long way down
	SLOP_PIT_SLOP,
	SLOP_PIT_WATER,
};

// Holes in the road, to be jumped: narrow enough for a kart at half speed. The floor runs from one depth to the other.
struct SlopPit
{
	float from, to;
	s16 floorFrom, floorTo;
	u8 filled;
};

// What the road looks like from here on. A blend of 0 is a hard edge, closed by
// an upright face.
struct SlopLook
{
	float from;
	u8 left, right, road;
	float blend;
	u8 face;
};

// Side roads: slip roads that peel off the main road at an angle a kart can take
// without lifting, run in one bend, and slip back in.
struct SlopBranchPlan
{
	float from, to; // control nodes of the main road where it leaves and joins
	s8 side;        // -1 left, 1 right
	u8 width;       // quadblocks across, and segments of wall it opens
	u8 segments;    // quadblocks on the way
	b32 roofed;
	s16 half;
	u8 wall, road;
	const struct SlopHeight *height; // on the way, by the part of it that is done
	s32 heights;
	float gapFrom, gapTo; // part of the way with nothing underneath
	float swing;          // how wide the bend is
	b32 open;             // no walls towards the main road: a slope down to it
};

enum SlopItemKind
{
	SLOP_ITEM_WEAPON,
	SLOP_ITEM_FRUIT_CRATE,
	SLOP_ITEM_FRUIT,
	SLOP_ITEM_BANNER,
	SLOP_ITEM_KINDS,
};

struct SlopItemPlan
{
	u8 kind;
	u8 ribbon; // 0 the main road, by control node; else a side road, by how far along (0 to 1)
	float at, side;
	s16 lift;
};

struct SlopActor
{
	u8 role;
	u8 job; // what it does, where its role does not tell
	u8 state;
	b32 aloft;        // off somewhere else
	b32 away;         // nobody sees it
	b32 landmark;     // seen from anywhere
	float node, side; // home
	float turn;       // which way it looks, away from facing the karts
	float phase;
	// While racing:
	struct Instance *inst;
	struct SlopV3 pos;
	float yaw, size;
	struct SlopV3 speed;
	float clock; // milliseconds in this state
	s32 leaf;
	u32 hitNow; // drivers that are touching it
};

// A round hole in the middle of the road.
struct SlopHole
{
	float node; // around this one
	s32 rows;   // from there to where it ends: an odd number
	float wide; // part of the road's half width, or 0 for as wide as it is long
	s16 quay;   // half the width of a straight edge at its far end, or 0
	s16 brink;  // and at its near end
};

struct SlopSculpt;
typedef void (*SlopShape)(struct SlopSculpt *s, s32 frame);

// What an actor looks like: one model for each role. Without a shape it looks like
// the role in frames.
struct SlopSitter
{
	const char *name;
	SlopShape shape;
	s32 frames;
	b32 stands; // on the ground, which keeps light from it
	u8 role;
	struct SlopRgb light;
};

// The light a track is baked in, and its sky.
#define SLOP_SKY_STEPS 7
struct SlopDaylight
{
	struct SlopRgb below, horizon, zenith; // what comes from the open sky
	struct SlopRgb close, away;            // and off the rock around, near and further off
	struct SlopRgb sun;
	float azimuth, elevation;           // of the sun, in degrees, as the ray tracer counts them
	struct SlopRgb sky[SLOP_SKY_STEPS]; // from the ground up
	struct SlopRgb cloud;
	float clouds;
	struct SlopRgb hillLit, hillDark;
	float hills;                             // how high they are; 0 for none
	b32 works;                               // towers and chimneys instead
	struct SlopRgb top, middle, low, ground; // in split screens, which get no dome
};

struct SlopRow;

// An egg that mirrors the track. In the last kind of weather it opens.
struct SlopMirror
{
	struct SlopV3 foot;
	float high;
	float (*girth)(float up); // its radius, 0 at the foot to 1 at the top
	float crack;              // how far up
	float lift;               // of the part above it
	struct SlopV3 lean;       // which way that leans
};

// One track: where it goes, what it looks like and who is about. All other code
// builds whichever one is asked for.
struct SlopCourse
{
	const char *name;
	const char *banner; // over the start line, when the disc's own is not there

	const struct SlopPlace *place;
	s32 places;
	const struct SlopHeight *height;
	s32 heights;
	const struct SlopPit *pit;
	s32 pits;
	const struct SlopLook *look;
	s32 looks;
	const struct SlopBranchPlan *branch;
	s32 branches;
	float poolFrom, poolTo;    // a stretch with a stream of slop down it, or 0 and 0
	b32 shutter;               // the first side road has a door
	s32 (*beltAt)(float node); // a conveyor belt there runs with the karts (1) or against them (-1)
	enum SlopAnimation belt;
	const struct SlopHole *hole;                                                              // or none
	enum SlopTexture (*paving)(const struct SlopRow *row, s32 strip, enum SlopTexture usual); // where the road has a picture of its own; may be missing
	float (*laneSide)(const struct SlopRow *row, s32 lane);                                   // where the computer's three lines run
	void (*scenery)(void);
	const struct SlopDaylight *light;
	const struct SlopDaylight *const *weather; // how the light changes from lap to lap, the first as above; or none
	s32 weathers;
	struct SlopV3 (*strike)(u32 number); // where lightning goes; may be missing
	const struct SlopMirror *mirror;     // or none
	s32 firstTexture, lastTexture;       // its own, besides those every track has

	const struct SlopItemPlan *item;
	s32 items;

	const struct SlopActor *cast;
	s32 actors;
	const struct SlopSitter *sitter;
	s32 sitters;
	void (*dress)(struct SlopActor *a);                           // to its mark
	void (*play)(struct SlopActor *a, float ms);                  // what it does
	void (*tick)(float ms);                                       // everything that is not somebody's
	void (*stir)(float ms);                                       // and what moves by itself, in replays too; NULL for nothing
	void (*glow)(struct PushBuffer *pb, struct PrimMem *primMem); // light that is added to a picture; may be missing
	float (*stature)(const struct SlopActor *a);                  // how much of a picture it fills; 0 when it can't be in the way

	const u16 (*pictureColors)[64];
	const char *const (*pictureRows)[107];
	float markFrom, markTo; // this stretch has a colour of its own on the map
	struct SlopRgb mark;
	const float *show; // places worth a look, for the settings screen
	s32 shows;
};

// The one that is built, or being built.
const struct SlopCourse *SlopCup_Course(void);
const struct SlopCourse *SlopCup_CourseOf(s32 levelID);
s32 SlopCup_BuiltLevel(void);

#define SLOP_MAX_PLACES 64
#define SLOP_MAX_ITEMS  64
#define SLOP_MAX_ACTORS 56
#define SLOP_MAX_ROLES  40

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
	float since;               // how far back that was, where it changed at once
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
	b32 ownNodes;         // a side road with checkpoints of its own
	s32 leaves, joins;    // segments of the main road
	s32 goneFrom, goneTo; // rows of a side road that has a gap: nothing there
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
	u8 ribbon;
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
#define SLOP_MAX_PADS        32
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
	b32 blue;                       // a super turbo pad
	b32 stands;                     // on something of its own instead of the road:
	struct SlopV3 at, right, along; // its middle and which way it lies
};

#define SLOP_BANNER_NODE 1.02f

// A corner of the track that moves the way the game's own water does.
struct SlopRipple
{
	u16 vertex;
	u16 flags; // as in struct SCVert: 0x8000 sways, 0x4000 goes light and dark, and how far on it is
};

struct SlopTrack
{
	struct SlopV3 pos[SLOP_MAX_VERTS];
	struct SlopRgb tint[SLOP_MAX_VERTS];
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
	struct SlopRipple ripple[SLOP_MAX_RIPPLES];
	s32 rippleCount;
	struct SlopPad pad[SLOP_MAX_PADS];
	s32 padCount;
	s32 bannerVertex, bannerVertices; // our own banner
	u16 also;                         // flags for whatever is built next
};

struct SlopTrack *SlopCup_Track(void);
// A place on the main road: node counts control nodes along the lap, side runs
// from -1 (left edge) to 1 (right edge).
struct SlopSpot SlopCup_SpotAt(float node, float side);
float SlopCup_NodeToRow(float node);
// A place on a side road, for all that asks for a node: how far along it is, 0 to 1.
#define SLOP_ON_SIDE_ROAD(ribbon, part) ((float)(ribbon) * 1000.0f + (part))
const struct SlopRibbon *SlopCup_RoadOf(float node, float *row);
struct SlopV3 SlopCup_RoadPoint(const struct SlopRibbon *r, s32 row, float side);
float SlopCup_SlopMiddle(float node);
b32 SlopCup_StreamPoint(const struct SlopRibbon *r, s32 row, float part, struct SlopV3 *out);
struct SlopV3 SlopCup_DerekEye(float side, struct SlopV3 *way);
b32 SlopCup_SlopStream(float node);
u8 SlopCup_LaneTerrain(const struct SlopRow *row);
b32 SlopCup_BuildMesh(void);
b32 SlopCup_BuildLevelData(void);
void SlopCup_WriteLevel(struct Level *lev);
void SlopCup_MoveShutter(float open);
void SlopCup_BendTuft(struct SlopTuft *tuft);
// A point on the main road, across and along from a place, following its bumps.
struct SlopV3 SlopCup_Drape(float node, float side, float across, float along, float lift);
struct SlopV3 SlopCup_PadPoint(const struct SlopPad *pad, s32 corner);
// The same for any place on a pad.
struct SlopV3 SlopCup_PadSurface(const struct SlopPad *pad, float across, float along, float lift);
// What the stock level underneath lends (SlopCupItems.c).
void SlopCup_Borrow(struct Level *lev);
s32 SlopCup_RespawnNode(s32 node);
void SlopCup_BakeLight(void);

// Building blocks for scenery (SlopCupTrack.c).
s32 SlopCup_AddVertex(struct SlopV3 pos, struct SlopRgb tint);
// Makes it shimmer like water. turns: how far on it is in that, 1 a whole round (32 frames).
void SlopCup_AddRipple(s32 vertex, float turns, b32 sways);
struct SlopBlock *SlopCup_AddBlock(const u16 *index, void *const *tex, u16 quadFlags, u8 terrain, s32 segment, u16 flags);
void SlopCup_AddCatcher(const u16 *surface, s32 segment);
void SlopCup_AddLamp(struct SlopV3 pos, struct SlopRgb color, float radius);

// Anything liquid (SlopCupLiquid.c).
enum SlopLiquid
{
	SLOP_LIQUID_WATER, // in the open
	SLOP_LIQUID_POOL,  // where hardly any light gets to it
	SLOP_LIQUID_SLOP,
	SLOP_LIQUID_ACID,
	SLOP_LIQUID_LAVA,
	SLOP_LIQUID_COUNT,
};
void SlopCup_DrainLiquids(void);
enum SlopPour
{
	SLOP_POUR_CATCHES = 1, // karts that fall in sink, and the mask comes
	SLOP_POUR_FAR = 2,     // lies so far out that nobody sees it roll
	SLOP_POUR_WIDE = 4,    // Slop_PourSheet: its picture is there once on all of it, not on each part
};
// Makes a liquid of a piece that has just been added.
void SlopCup_Pour(struct SlopBlock *surface, enum SlopLiquid kind, u32 how);
void SlopCup_SettleLiquids(void);
// What it lights up around it, for a corner there that looks that way.
struct SlopRgb SlopCup_LiquidGlow(struct SlopV3 pos, struct SlopV3 n);
void SlopCup_CalmLiquids(void);
void SlopCup_StillLiquids(void);
void SlopCup_StirLiquids(float ms);
void SlopCup_DrawLiquids(struct PushBuffer *pb, struct PrimMem *primMem);

// Rays through the finished mesh (SlopCupLight.c).
b32 SlopCup_RayBlocked(struct SlopV3 from, struct SlopV3 to);
void SlopCup_BuildRays(b32 all);
struct SlopHit
{
	s32 block;
	float across, down; // 0 to 1
	float away;
	struct SlopRgb color; // of its picture there
};
b32 SlopCup_RayHit(struct SlopV3 from, struct SlopV3 dir, float reach, struct SlopHit *hit);
struct SlopV3 SlopCup_SunDirection(const struct SlopDaylight *day);

// The weather (SlopCupWeather.c).
#define SLOP_WEATHERS 3
s32 SlopCup_Weathers(void);
void SlopCup_WeatherRoom(void);
struct SlopRgb *SlopCup_SkyRoom(s32 kind, s32 corners);
const struct SlopDaylight *SlopCup_DaylightOf(s32 kind);
struct SlopRgb *SlopCup_LightOf(s32 kind); // of every corner of the track
void SlopCup_SetCornerLight(s32 corner, struct SlopRgb c);
void SlopCup_WeatherFor(struct Level *lev);
void SlopCup_SetWeather(float at);
float SlopCup_Rain(void);
float SlopCup_Flash(void);

// Drawing without the level drawer's help (SlopCupMirror.c).
struct SlopSeen
{
	u32 xy;
	s32 z;
	b32 ok;
};
void SlopCup_LoadCamera(struct PushBuffer *pb);
struct SlopSeen SlopCup_Project(struct SlopV3 fromEye);
void SlopCup_BakeMirror(void);

// Flags in game/SlopCup/SlopCup.c.
void *SlopCup_Alloc(u32 bytes);
// Whether the own track is the one loaded (the level ID stays the donor's).
b32 SlopCup_Active(void);
// The next race loads this track of ours in place of its donor; 0 for none.
void SlopCup_Request(s32 levelID);
s32 SlopCup_Requested(void);
// Native texture and level pointers the level drawer may follow.
b32 SlopCup_OwnsSpan(u32 ptr, u32 size);

// Textures (SlopCupArt.c). Layouts are one face's window on a texture: tile
// (tu, tv) of nu x nv, seen in a mirror when nu is negative, upside down when nv is.
b32 SlopCup_PaintTextures(void);
void SlopCup_ForgetTextures(void);
struct IconGroup4 *SlopCup_Texture(enum SlopTexture texture, s32 nu, s32 nv, s32 tu, s32 tv);
void *SlopCup_AnimatedTexture(enum SlopAnimation animation, s32 nu, s32 nv, s32 tu, s32 tv);
// The same window on a picture that flows and sways: one that shows its tile twice each way.
struct IconGroup4 *SlopCup_FlowingTexture(enum SlopTexture texture, s32 nu, s32 nv, s32 tu, s32 tv);
void SlopCup_MoveTextures(float seconds);
struct TextureLayout *SlopCup_ShinePicture(void);
enum SlopDropTile
{
	SLOP_DROP_TILE_DROP,
	SLOP_DROP_TILE_BUBBLE,
	SLOP_DROP_TILE_PUFF,
	SLOP_DROP_TILE_RING,
	SLOP_DROP_TILE_RING_THIN,
	SLOP_DROP_TILES,
};
const struct TextureLayout *SlopCup_DropPicture(s32 tile);
struct AnimTex *SlopCup_AnimationList(void);
// Runs a moving texture of the loaded level along with ours; NULL when there is no room.
void *SlopCup_GuestAnimation(const void *tex);
void *SlopCup_BlueGuest(const void *tex);
const void *SlopCup_StillTexture(const void *tex);
void SlopCup_ForgetGuestAnimations(void);

// The menu's pictures (SlopCupPreview.c), and what the race draws of the map.
#define SLOP_PREVIEW_COUNT  3
#define SLOP_PREVIEW_WIDTH  256
#define SLOP_PREVIEW_HEIGHT 107
#define SLOP_PREVIEW_COLORS 64

void SlopCup_WriteMap(struct UIMapSpawnMetadata *out);

#endif

#endif
