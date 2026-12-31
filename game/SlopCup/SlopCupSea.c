#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 4, "Olga's Plumbing": a pumping station at the bottom of the sea,
// where it goes and what stands around it. The lap goes through caves, a glass dome,
// from island to island through her works, and up round Olga herself in one of her
// pipes. Those who live there are in SlopCupSeaCast.c.

#if defined(CTR_NATIVE)

#define SLOP_SEA_BED             -950.0f
#define SLOP_SEA_LAP             59.0f // so many nodes
#define SLOP_CAVERN_FROM         3.35f
#define SLOP_DOME_FROM           8.42f
#define SLOP_POOL_NODE           12.12f // with a hole in its floor
#define SLOP_TUBE_FROM           14.45f
#define SLOP_HALL_FROM           19.05f
#define SLOP_LEAP_FROM           26.75f // before the last bend of the works
#define SLOP_LEAP_TO             27.05f
#define SLOP_PIPE_FROM           39.45f
#define SLOP_PIPE_TO             56.15f
#define SLOP_HOME_FROM           56.55f
#define SLOP_LEAK_FLOOR          230 // in the last gap

// She sits in the middle of the big bend.
#define SLOP_OLGA_X              -2900.0f // right behind the dome, for whoever looks up from its pool
#define SLOP_OLGA_Z              -4100.0f
#define SLOP_OLGA_Y              -430.0f // on a rock

// ------------------------------------------------------------------ the lap

// As on a map: east to the right. (In the game x runs the other way.)
#define PLACE(east, north, half) {-(east), north, half}

global_variable const struct SlopPlace s_slopSeaLap[] = {
    PLACE(4980, 9630, 920),   PLACE(3400, 9300, 1040),                                                       // start line
    PLACE(1700, 8180, 740),   PLACE(-50, 7340, 600),     PLACE(-1580, 7950, 450),                            // the cavern: round it, as the road goes,
    PLACE(-2900, 9280, 400),                                                                                 // or off to the left, across the middle
    PLACE(-4800, 10030, 390), PLACE(-6850, 8950, 390),   PLACE(-6400, 6400, 400),   PLACE(-5160, 4380, 540), // the dome
    PLACE(-4360, 2860, 1080), PLACE(-3120, 1570, 1700),  PLACE(-1790, 300, 1850),   PLACE(-510, -850, 1500),  PLACE(440, -1970, 720), // round the pool
    PLACE(560, -3290, 470),   PLACE(-270, -4370, 400),   PLACE(-1720, -4600, 380),  PLACE(-3180, -4380, 380), PLACE(-4590, -4280, 380),
    PLACE(-6350, -4500, 370),                                                       // the works: one island,
    PLACE(-7700, -5650, 370), PLACE(-8000, -7400, 360),                             // two,
    PLACE(-7250, -9050, 360), PLACE(-5650, -10100, 360), PLACE(-3900, -10300, 350), // three,
    PLACE(-2050, -9950, 370), PLACE(-1130, -8950, 430),  PLACE(-980, -7950, 500),   // and round the last bend,
    PLACE(-600, -7130, 550),                                                        // or straight across to where
    PLACE(80, -6780, 570),                                                          // it comes down again
    PLACE(760, -7130, 550),   PLACE(1120, -7950, 470),   PLACE(1040, -8980, 430),   PLACE(2250, -9900, 430),  PLACE(4600, -9700, 440),
    PLACE(5950, -8850, 460),  PLACE(6500, -7400, 460),   PLACE(6300, -5850, 440),   PLACE(5790, -4460, 440),  PLACE(5380, -3240, 440),
    PLACE(5000, -2040, 440),  PLACE(4920, -810, 440),    PLACE(5290, 310, 440),                                                        // the pipe
    PLACE(6330, 860, 440),    PLACE(7500, 360, 440),     PLACE(8020, -880, 440),    PLACE(7500, -2130, 440),  PLACE(6260, -2650, 440), // round Olga
    PLACE(5020, -2140, 440),  PLACE(4500, -840, 440),    PLACE(4730, 600, 440),     PLACE(5640, 1670, 440),   PLACE(6910, 2170, 440),
    PLACE(7860, 3240, 440),   PLACE(7810, 4860, 430),    PLACE(7420, 6490, 430),    PLACE(6960, 7970, 500),   PLACE(6240, 9150, 740), // and home
};

#undef PLACE

global_variable const struct SlopHeight s_slopSeaHeights[] = {
    {1.00f, 300, 0.00f},   {2.50f, 300, 0.00f},    {3.35f, 350, 0.14f},    {3.74f, 520, 0.30f},   {3.94f, 360, -0.05f},   {4.60f, 380, 0.03f},
    {5.60f, 420, -0.02f},  {6.80f, 380, 0.00f},    {7.60f, 430, 0.10f},    {8.15f, 590, 0.32f},   {8.42f, 340, -0.24f},   {9.60f, 120, -0.02f},
    {13.90f, 120, 0.00f},  {14.45f, 70, -0.09f},   {15.80f, -330, -0.08f}, {17.00f, -390, 0.05f}, {17.60f, -190, 0.30f},  {17.86f, -360, 0.05f},
    {18.35f, -170, 0.24f}, {19.05f, 150, 0.32f},   {19.36f, 0, -0.02f},    {20.30f, 110, 0.08f},  {21.00f, 170, 0.02f},   {21.55f, 170, 0.06f},
    {22.05f, 300, 0.30f},  {22.32f, 125, -0.02f},  {23.00f, 160, 0.05f},   {23.45f, 240, 0.06f},  {24.05f, 380, 0.30f},   {24.32f, 200, -0.02f},
    {25.60f, 270, 0.04f},  {26.20f, 330, 0.12f},   {26.75f, 490, 0.30f},   {27.05f, 380, 0.02f},  {28.20f, 470, 0.10f},   {29.50f, 600, 0.08f},
    {30.30f, 600, -0.08f}, {31.50f, 400, -0.16f},  {32.50f, 200, -0.12f},  {33.50f, 70, -0.04f},  {34.20f, 90, 0.10f},    {34.62f, 220, 0.30f},
    {34.90f, 20, -0.02f},  {36.00f, 70, 0.05f},    {37.20f, 200, 0.08f},   {38.40f, 380, 0.14f},  {39.10f, 640, 0.36f},   {39.45f, 410, -0.24f},
    {40.50f, 150, -0.04f}, {41.40f, 170, 0.11f},   {49.20f, 1880, 0.14f},  {50.90f, 2090, 0.03f}, {52.20f, 2060, -0.05f}, {53.95f, 1760, -0.05f},
    {54.35f, 1810, 0.24f}, {54.60f, 1660, -0.04f}, {55.50f, 1640, 0.08f},  {56.15f, 1800, 0.34f}, {56.55f, 1020, -0.38f}, {57.30f, 700, -0.17f},
    {57.65f, 640, 0.08f},  {57.92f, 440, -0.10f},  {58.90f, 320, -0.05f},  {60.00f, 300, 0.00f},
};

// Pieces of it have gone under, and between the buildings the sea comes in.
global_variable const struct SlopPit s_slopSeaPits[] = {
    {3.74f, 3.94f, 0, 0, SLOP_PIT_OPEN},
    {8.15f, SLOP_DOME_FROM, 0, 0, SLOP_PIT_OPEN},
    {17.60f, 17.86f, -640, -640, SLOP_PIT_OPEN},
    {SLOP_HALL_FROM, 19.36f, 0, 0, SLOP_PIT_OPEN},
    {22.05f, 22.32f, 0, 0, SLOP_PIT_OPEN},
    {24.05f, 24.32f, 0, 0, SLOP_PIT_OPEN},
    {SLOP_LEAP_FROM, SLOP_LEAP_TO, 0, 0, SLOP_PIT_OPEN},
    {34.62f, 34.82f, 0, 0, SLOP_PIT_OPEN},
    {39.10f, SLOP_PIPE_FROM, 0, 0, SLOP_PIT_OPEN},
    {54.35f, 54.60f, 1200, 1200, SLOP_PIT_OPEN},
    {SLOP_PIPE_TO, SLOP_HOME_FROM, 660, 660, SLOP_PIT_WATER},
    {57.65f, 57.92f, SLOP_LEAK_FLOOR, SLOP_LEAK_FLOOR, SLOP_PIT_WATER},
};

#define LOOK(t, side, road, face) {t, SLOP_SIDE_##side, SLOP_SIDE_##side, SLOP_ROAD_##road, 0.0f, SLOP_TEX_##face}

global_variable const struct SlopLook s_slopSeaLooks[] = {
    LOOK(1.00f, GROTTO, SAND, SEA_ROCK),
    LOOK(SLOP_CAVERN_FROM, ISLE, SAND, EMBER_ROCK),
    // Rocks on both sides lead on round the bend. The short way is a break in them.
    {3.96f, SLOP_SIDE_RIDGE, SLOP_SIDE_ISLE, SLOP_ROAD_SAND, 0.15f, SLOP_TEX_EMBER_ROCK},
    {4.12f, SLOP_SIDE_RIDGE, SLOP_SIDE_RIDGE, SLOP_ROAD_SAND, 0.60f, SLOP_TEX_EMBER_ROCK},
    {5.75f, SLOP_SIDE_ISLE, SLOP_SIDE_RIDGE, SLOP_ROAD_SAND, 0.60f, SLOP_TEX_EMBER_ROCK},
    {7.95f, SLOP_SIDE_ISLE, SLOP_SIDE_ISLE, SLOP_ROAD_SAND, 0.35f, SLOP_TEX_EMBER_ROCK},
    LOOK(SLOP_DOME_FROM, DOME, TILES, COPPER),
    LOOK(SLOP_TUBE_FROM, TUBE, TROUGH, COPPER),
    LOOK(SLOP_HALL_FROM, ISLE, CLAY, EMBER_ROCK),
    // The last bend has rocks along the outside, for whoever drives round it, and nothing to see
    // behind them. Whoever flies across leaves through the break in them and comes down where
    // there are none, except those that stand before the pipe's mouth.
    {24.75f, SLOP_SIDE_ISLE, SLOP_SIDE_RIDGE, SLOP_ROAD_CLAY, 0.45f, SLOP_TEX_EMBER_ROCK},
    {26.20f, SLOP_SIDE_ISLE, SLOP_SIDE_ISLE, SLOP_ROAD_CLAY, 0.25f, SLOP_TEX_EMBER_ROCK},
    {27.20f, SLOP_SIDE_RIDGE, SLOP_SIDE_ISLE, SLOP_ROAD_CLAY, 0.70f, SLOP_TEX_EMBER_ROCK},
    {27.62f, SLOP_SIDE_RIDGE, SLOP_SIDE_RIDGE, SLOP_ROAD_CLAY, 0.45f, SLOP_TEX_EMBER_ROCK},
    {31.60f, SLOP_SIDE_ISLE, SLOP_SIDE_ISLE, SLOP_ROAD_CLAY, 0.70f, SLOP_TEX_EMBER_ROCK},
    {33.27f, SLOP_SIDE_RIDGE, SLOP_SIDE_RIDGE, SLOP_ROAD_CLAY, 0.25f, SLOP_TEX_EMBER_ROCK},
    {33.65f, SLOP_SIDE_ISLE, SLOP_SIDE_RIDGE, SLOP_ROAD_CLAY, 0.15f, SLOP_TEX_EMBER_ROCK},
    {34.30f, SLOP_SIDE_ISLE, SLOP_SIDE_ISLE, SLOP_ROAD_CLAY, 0.70f, SLOP_TEX_EMBER_ROCK},
    // And along the outside of the bend round the broken pipe, up to where it comes out.
    {35.05f, SLOP_SIDE_ISLE, SLOP_SIDE_RIDGE, SLOP_ROAD_CLAY, 0.60f, SLOP_TEX_EMBER_ROCK},
    {37.00f, SLOP_SIDE_ISLE, SLOP_SIDE_ISLE, SLOP_ROAD_CLAY, 0.70f, SLOP_TEX_EMBER_ROCK},
    LOOK(SLOP_PIPE_FROM, PIPE, PIPE, EMBER_ROCK),
    LOOK(SLOP_PIPE_TO, GROTTO, SAND, SEA_ROCK),
};

#undef LOOK

// The pool in the dome's floor. The road goes round it on both sides. Across it there is the fast
// way: one of two ramps, set at an angle, then a landing and a narrow deck without rails.
#define SLOP_POOL_ROWS 11
global_variable const struct SlopHole s_slopMoonPool = {SLOP_POOL_NODE, SLOP_POOL_ROWS, 0.60f, 300, 950};

// A pipe across the inside of the wide bend, with a piece of it missing.
#define SLOP_CONDUIT_PARTS 12
#define SLOP_CONDUIT_FROM  5 // of them: the piece. Right behind it there is a tight bend
#define SLOP_CONDUIT_TO    7

global_variable const struct SlopHeight s_slopConduitHeights[] = {{0.20f, 210, 0.08f},
                                                                  {(float)SLOP_CONDUIT_FROM / SLOP_CONDUIT_PARTS, 330, 0.30f},
                                                                  {(float)SLOP_CONDUIT_TO / SLOP_CONDUIT_PARTS, 230, -0.06f},
                                                                  {0.80f, 210, 0.02f}};

// The short way through the cavern: deep gravel, which eats the speed of whoever has no turbo
// to burn, and then a gap nobody gets over without some.
#define SLOP_BRIDGE_PARTS 20
#define SLOP_BRIDGE_FROM  8 // of them: the gap
#define SLOP_BRIDGE_TO    11

global_variable const struct SlopHeight s_slopBridgeHeights[] = {{0.18f, 390, 0.02f},
                                                                 {(float)SLOP_BRIDGE_FROM / SLOP_BRIDGE_PARTS, 520, 0.30f},
                                                                 {(float)SLOP_BRIDGE_TO / SLOP_BRIDGE_PARTS, 390, -0.05f},
                                                                 {0.85f, 390, 0.02f}};

global_variable const struct SlopBranchPlan s_slopSeaBranches[] = {
    {33.75f, 37.25f, -1, 3, SLOP_CONDUIT_PARTS, false, 250, SLOP_SIDE_CONDUIT, SLOP_ROAD_GRATE, s_slopConduitHeights, len(s_slopConduitHeights),
     (float)SLOP_CONDUIT_FROM / SLOP_CONDUIT_PARTS, (float)SLOP_CONDUIT_TO / SLOP_CONDUIT_PARTS, 0.35f, false},
    {4.40f, 7.50f, -1, 2, SLOP_BRIDGE_PARTS, false, 260, SLOP_SIDE_ISLE, SLOP_ROAD_GRAVEL, s_slopBridgeHeights, len(s_slopBridgeHeights),
     (float)SLOP_BRIDGE_FROM / SLOP_BRIDGE_PARTS, (float)SLOP_BRIDGE_TO / SLOP_BRIDGE_PARTS, 0.80f, false},
};

#define SLOP_CONDUIT_WAY 1 // which ribbon each of them is
#define SLOP_BRIDGE_WAY  2

// A side road leaves, or runs past.
internal b32 Slop_SeaBranchAt(float t, s32 side)
{
	for (s32 k = 0; k < (s32)len(s_slopSeaBranches); k++)
	{
		const struct SlopBranchPlan *b = &s_slopSeaBranches[k];
		if ((side == b->side) && (t > b->from - 0.5f) && (t < b->to + 1.0f))
		{
			return true;
		}
	}
	return false;
}

internal b32 Slop_InGlass(float t)
{
	return ((t > SLOP_DOME_FROM) && (t < SLOP_HALL_FROM)) || ((t > SLOP_PIPE_FROM) && (t < SLOP_PIPE_TO));
}

// Three lines, close together where there is something to jump, and around the pool.
internal float Slop_SeaLane(const struct SlopRow *row, s32 lane)
{
	const float t = row->t;
	local_persist const float beside[3] = {-0.83f, 0.80f, 0.86f};
	const float wide = (((t > SLOP_HALL_FROM - 1.0f) && (t < SLOP_PIPE_FROM)) || ((t > SLOP_CAVERN_FROM - 0.8f) && (t < SLOP_DOME_FROM))) ? 0.34f : 0.46f;
	const float round = Slop_Step(SLOP_POOL_NODE - 2.7f, SLOP_POOL_NODE - 1.65f, t) * (1.0f - Slop_Step(SLOP_POOL_NODE + 1.0f, SLOP_POOL_NODE + 2.0f, t));
	return Slop_Lerp(((float)lane - 1.0f) * wide, beside[lane], round);
}

// ------------------------------------------------------------------ things to pick up

#define ROW_OF_FOUR(at) \
	{SLOP_ITEM_WEAPON, 0, at, -0.60f, 0}, {SLOP_ITEM_WEAPON, 0, at, -0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.60f, 0}
#define ROW_OF_THREE(at, side) {SLOP_ITEM_FRUIT, 0, at, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.12f, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.24f, side, 0}

global_variable const struct SlopItemPlan s_slopSeaItems[] = {
    ROW_OF_FOUR(5.45f),
    // Beside the pool: whoever flies over it goes without.
    {SLOP_ITEM_WEAPON, 0, 12.10f, -0.88f, 0},
    {SLOP_ITEM_WEAPON, 0, 12.10f, -0.74f, 0},
    {SLOP_ITEM_WEAPON, 0, 12.10f, 0.74f, 0},
    {SLOP_ITEM_WEAPON, 0, 12.10f, 0.88f, 0},
    // In the air over it, one for each ramp: where to aim.
    {SLOP_ITEM_FRUIT_CRATE, 0, 11.45f, -0.13f, 355},
    {SLOP_ITEM_FRUIT_CRATE, 0, 11.45f, 0.17f, 355},
    ROW_OF_FOUR(23.25f),
    ROW_OF_FOUR(38.35f),
    ROW_OF_FOUR(51.90f),
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.26f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.72f, -0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.72f, 0.35f, 0},
    ROW_OF_THREE(4.12f, 0.45f),
    {SLOP_ITEM_FRUIT, SLOP_BRIDGE_WAY, 0.24f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, SLOP_BRIDGE_WAY, 0.74f, 0.0f, 0},
    ROW_OF_THREE(16.05f, -0.40f),
    ROW_OF_THREE(23.30f, 0.45f),
    ROW_OF_THREE(36.10f, 0.45f),
    ROW_OF_THREE(49.10f, -0.70f),
    {SLOP_ITEM_BANNER, 0, SLOP_BANNER_NODE, 0.0f, 0},
};

#undef ROW_OF_FOUR
#undef ROW_OF_THREE

// ------------------------------------------------------------------ building blocks

// The corner of a row's cross-section: how many from the edge of the road, outward and up.
internal struct SlopV3 Slop_Rim(s32 row, s32 side, s32 k)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	return SlopCup_Track()->pos[Slop_RowVertex(r, row, (side == 0) ? (SLOP_SIDE_POINTS - 1 - k) : (r->perRow - SLOP_SIDE_POINTS + k))];
}

// A hoop on the inside of whatever closes over the road there, foot to foot. first: the
// corner it starts from.
internal void Slop_ArchHoop(float node, s32 first, float deep, float half, const struct SlopMaterial *m)
{
	enum
	{
		MOST = 2 * SLOP_SIDE_POINTS - 1
	};
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const s32 row = SLOP_MIN((s32)SlopCup_NodeToRow(node), r->rows - 2) & ~1;
	const struct SlopV3 f = Slop_Flatten(r->row[row].forward);
	const struct SlopV3 heart = Slop_LerpV3(r->row[row].center, Slop_Rim(row, 0, SLOP_SIDE_POINTS - 1), 0.45f);
	const s32 columns = MOST - 2 * first;
	struct SlopV3 p[5 * MOST];
	for (s32 c = 0; c < columns; c++)
	{
		const b32 left = c < SLOP_SIDE_POINTS - first;
		const struct SlopV3 at = left ? Slop_Rim(row, 0, first + c) : Slop_Rim(row, 1, SLOP_SIDE_POINTS - 2 - (c - (SLOP_SIDE_POINTS - first)));
		const struct SlopV3 in = Slop_Unit(Slop_Sub(heart, at));
		for (s32 k = 0; k < 5; k++)
		{
			const float along = (k < 2) ? -half : ((k == 2) ? 0.0f : half), under = ((k == 0) || (k == 4)) ? -20.0f : deep;
			p[k * columns + c] = Slop_Add(at, Slop_Add(Slop_Mul(in, under), Slop_Mul(f, along)));
		}
	}
	Slop_Sheet(p, columns, 5, m, SlopCup_SpotAt(node, 0.0f).segment);
}

// Riveted, with a glowing tube round its inside.
internal void Slop_SeaGate(float node, s32 first, enum SlopTexture light)
{
	const struct SlopMaterial frame = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f);
	struct SlopMaterial tube = Slop_Material(light, 2, 2, 1.6f);
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopRgb c = (light == SLOP_TEX_NEON) ? Slop_Rgb(0.35f, 1.45f, 1.95f) : Slop_Rgb(1.95f, 1.05f, 0.42f);
	tube.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_ArchHoop(node, first, 96.0f, 84.0f, &frame);
	Slop_ArchHoop(node, first, 124.0f, 20.0f, &tube);
	for (s32 side = -1; side <= 1; side += 2)
	{
		SlopCup_AddLamp(Slop_At(&s, (float)side * s.half * 0.62f, 520.0f, 0.0f), Slop_Scale(c, 0.62f), 1500.0f);
	}
}

// What it glows with is in its lamp.
internal void Slop_SeaLantern(struct SlopV3 at, float size, struct SlopRgb light, float reach, s32 segment)
{
	const float cap[3][2] = {{10.0f * size, 62.0f * size}, {46.0f * size, 36.0f * size}, {40.0f * size, 24.0f * size}};
	const float glass[3][2] = {{34.0f * size, 24.0f * size}, {42.0f * size, -8.0f * size}, {26.0f * size, -44.0f * size}};
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopMaterial glow = Slop_Material(SLOP_TEX_LANTERN, 2, 2, 1.7f);
	glow.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_Lathe(at, cap, 3, 6, false, &brass, segment);
	Slop_Lathe(at, glass, 3, 6, false, &glow, segment);
	SlopCup_AddLamp(Slop_Sub(at, Slop_V3(0.0f, 20.0f, 0.0f)), light, reach);
}

// On a bracket off the wall.
internal void Slop_SeaLamp(float node, float side, float out, float up)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 0.9f);
	const struct SlopV3 at = Slop_Beside(node, side, out, up), arm = Slop_Mul(s.right, side);
	struct SlopV3 line[5];
	float radius[5];
	Slop_Bend(Slop_Add(at, Slop_Add(Slop_Mul(arm, 190.0f), Slop_V3(0.0f, 20.0f, 0.0f))),
	          Slop_Add(at, Slop_Add(Slop_Mul(arm, 70.0f), Slop_V3(0.0f, 190.0f, 0.0f))), Slop_Add(at, Slop_V3(0.0f, 60.0f, 0.0f)), 20.0f, 13.0f, 11.0f, 5, line,
	          radius);
	Slop_Tube(line, radius, 5, 1.0f, &brass, s.segment);
	Slop_SeaLantern(at, 1.15f, Slop_Rgb(1.95f, 1.16f, 0.52f), 1650.0f, s.segment);
}

// A pipe that runs with the road, at a height over it, with flanges on it. It hangs by
// straps that long.
internal void Slop_PipeRun(float from, float to, float across, float up, float radius, float hang, enum SlopTexture texture)
{
	enum
	{
		RINGS = 9
	};
	const s32 pieces = SLOP_MAX((s32)((to - from) / 1.1f + 0.5f), 1);
	struct SlopMaterial pipe = Slop_Material(texture, 2, 2, 0.95f), ring = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	for (s32 i = 0; i < pieces; i++)
	{
		const float a = Slop_Lerp(from, to, (float)i / (float)pieces), b = Slop_Lerp(from, to, (float)(i + 1) / (float)pieces);
		struct SlopV3 line[RINGS];
		float r[RINGS];
		for (s32 k = 0; k < RINGS; k++)
		{
			const struct SlopSpot s = SlopCup_SpotAt(Slop_Lerp(a, b, (float)k / (float)(RINGS - 1)), 0.0f);
			line[k] = Slop_At(&s, across * s.half, up, 0.0f);
			r[k] = radius;
		}
		const s32 segment = SlopCup_SpotAt(0.5f * (a + b), 0.0f).segment;
		Slop_Tube(line, r, RINGS, 1.0f, &pipe, segment);
		const struct SlopV3 way = Slop_Mul(Slop_Unit(Slop_Sub(line[1], line[0])), 34.0f);
		const struct SlopV3 flange[3] = {Slop_Sub(line[0], way), line[0], Slop_Add(line[0], way)};
		const float wide[3] = {radius * 1.24f, radius * 1.28f, radius * 1.24f};
		Slop_Tube(flange, wide, 3, 1.0f, &ring, segment);
		const struct SlopV3 strap[3] = {line[0], Slop_Add(line[0], Slop_V3(0.0f, hang * 0.5f, 0.0f)), Slop_Add(line[0], Slop_V3(0.0f, hang, 0.0f))};
		const float thin[3] = {15.0f, 15.0f, 15.0f};
		Slop_Tube(strap, thin, 3, 1.0f, &ring, segment);
	}
}

// Glowing fingers and lace, standing in a corner.
internal void Slop_SeaGrowth(struct SlopV3 foot, float size, s32 seed, s32 segment)
{
	struct SlopMaterial fingers = Slop_Material(SLOP_TEX_ANEMONE, 2, 2, 1.5f), fan = Slop_Material(SLOP_TEX_SEA_FAN, 2, 2, 1.2f);
	fingers.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_GLOW;
	fan.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	const float turn = 3.14f * Slop_Hash(seed, 1, 921);
	foot.y -= 14.0f;
	if ((seed % 3) == 0)
	{
		Slop_Card(foot, turn, 400.0f * size, 400.0f * size, 40.0f, &fan, segment);
		return;
	}
	Slop_Card(foot, turn, 250.0f * size, 230.0f * size, 0.0f, &fingers, segment);
	Slop_Card(foot, turn + 1.57f, 250.0f * size, 230.0f * size, 0.0f, &fingers, segment);
	SlopCup_AddLamp(Slop_Add(foot, Slop_V3(0.0f, 230.0f * size, 0.0f)), Slop_Rgb(1.15f, 0.42f, 0.95f), 620.0f * size);
}

// Stone hanging from the ceiling (way below 0) or standing on the ground.
internal void Slop_Spike(struct SlopV3 root, float high, float radius, enum SlopTexture texture, s32 seed, s32 segment)
{
	const struct SlopMaterial rock = Slop_Material(texture, 2, 2, 0.92f);
	struct SlopV3 line[5];
	float r[5];
	const float lean = (Slop_Hash(seed, 1, 923) - 0.5f) * 0.30f * fabsf(high), other = (Slop_Hash(seed, 2, 923) - 0.5f) * 0.30f * fabsf(high);
	Slop_Bend(root, Slop_Add(root, Slop_V3(lean * 0.2f, high * 0.5f, other * 0.2f)), Slop_Add(root, Slop_V3(lean, high, other)), radius, radius * 0.52f, 6.0f,
	          5, line, r);
	Slop_Tube(line, r, 5, 1.0f, &rock, segment);
}

// ------------------------------------------------------------------ two caves with islands in them

// Seen from above: the way round the road takes, and back behind it.
#define POINT(east, north) {-(east), north}

global_variable const s16 s_slopCavernOut[][2] = {
    POINT(-1700, 10100), POINT(-3400, 10750), POINT(-5500, 10800), POINT(-7300, 10000), POINT(-8000, 8300), POINT(-7800, 6300),
};
global_variable const s16 s_slopCavernBack[][2] = {
    POINT(-3800, 5450),
    POINT(-2400, 5500),
    POINT(-1300, 6150),
};

#define SLOP_CAVERN_FLOOR -560.0f
#define SLOP_CAVERN_TOP   2250.0f

// Everything between the glass tunnel and the pipe.
#define SLOP_WORKS_FLOOR  -900.0f
#define SLOP_WORKS_TOP    2150.0f

global_variable const s16 s_slopWorksOut[][2] = {
    POINT(-6500, -3350),  POINT(-8100, -4150),  POINT(-9150, -5700), POINT(-9500, -7500), POINT(-9000, -9600), POINT(-7500, -11150),
    POINT(-5300, -11750), POINT(-3000, -11600), POINT(-900, -10900), POINT(800, -10700),  POINT(2500, -11300), POINT(4700, -11400),
    POINT(6800, -10600),  POINT(8050, -9000),   POINT(8300, -7100),  POINT(7800, -5200),
};
global_variable const s16 s_slopWorksBack[][2] = {
    POINT(3700, -4900), POINT(2400, -5200), POINT(1100, -5050), POINT(-100, -5080), POINT(-1400, -5350), POINT(-3000, -5500),
};

#undef POINT

struct SlopHallPlan
{
	const s16 (*out)[2], (*back)[2];
	s16 outs, backs;
	float from, to; // where the road comes in, and where it leaves
	float half;     // of the flat walls round those two openings
	float floor, top;
	struct SlopRgb low, high; // the light down at its floor, and further up
	float startX, startZ;     // of the net its floor and its roof are made of
	s16 wide, deep;
	b32 works; // hers, with pipes on the walls and slop on the floor; the other one is hot
};

enum SlopHallName
{
	SLOP_CAVERN,
	SLOP_WORKS,
	SLOP_HALLS
};

#define SLOP_HALL_STEP 680.0f

global_variable const struct SlopHallPlan s_slopHallPlan[SLOP_HALLS] = {
    [SLOP_CAVERN] = {.out = s_slopCavernOut,
                     .back = s_slopCavernBack,
                     .outs = (s16)len(s_slopCavernOut),
                     .backs = (s16)len(s_slopCavernBack),
                     .from = SLOP_CAVERN_FROM,
                     .to = SLOP_DOME_FROM,
                     .half = 1000.0f,
                     .floor = SLOP_CAVERN_FLOOR,
                     .top = SLOP_CAVERN_TOP,
                     .low = {1.90f, 0.92f, 0.66f},
                     .high = {1.00f, 0.66f, 1.10f},
                     .startX = 200.0f,
                     .startZ = 4700.0f,
                     .wide = 13,
                     .deep = 11},
    [SLOP_WORKS] = {.out = s_slopWorksOut,
                    .back = s_slopWorksBack,
                    .outs = (s16)len(s_slopWorksOut),
                    .backs = (s16)len(s_slopWorksBack),
                    .from = SLOP_HALL_FROM,
                    .to = SLOP_PIPE_FROM,
                    .half = 880.0f,
                    .floor = SLOP_WORKS_FLOOR,
                    .top = SLOP_WORKS_TOP,
                    .low = {0.78f, 1.42f, 0.92f},
                    .high = {0.44f, 0.72f, 0.66f},
                    .startX = -14.0f * SLOP_HALL_STEP + 600.0f,
                    .startZ = -7.0f * SLOP_HALL_STEP - 7450.0f,
                    .wide = 29,
                    .deep = 15,
                    .works = true},
};

#define SLOP_HALL_NET  (29 * 15)
#define SLOP_HALL_MOST 32

struct SlopHallCorner
{
	struct SlopV3 pos, in; // in: into the hall
	float give;            // 0 beside a portal: the wall is flat there
};

global_variable struct SlopHallCorner s_slopHall[SLOP_HALLS][SLOP_HALL_MOST];

internal s32 Slop_HallWalls(const struct SlopHallPlan *plan)
{
	return 4 + plan->outs + plan->backs;
}

// The row on this side of where a tunnel opens into a hall.
internal s32 Slop_PortalRow(float node, b32 behind)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	s32 row = 1;
	while ((row + 2 < r->rows) && !(r->row[row].upright && (fabsf(r->row[row].t - node) < 0.01f)))
	{
		row += 2;
	}
	return behind ? row + 1 : row - 1;
}

internal void Slop_PlanHall(enum SlopHallName name)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const struct SlopHallPlan *plan = &s_slopHallPlan[name];
	struct SlopHallCorner *corner = s_slopHall[name];
	const struct SlopRow *in = &r->row[Slop_PortalRow(plan->from, false)], *out = &r->row[Slop_PortalRow(plan->to, true)];
	const s32 bend = plan->outs, count = Slop_HallWalls(plan);
	for (s32 i = 0; i < count; i++)
	{
		struct SlopHallCorner *c = &corner[i];
		const s32 a = i - 1, b = i - bend - 3;
		const s16 *from = ((a >= 0) && (a < bend)) ? plan->out[a] : plan->back[SLOP_MIN(SLOP_MAX(b, 0), plan->backs - 1)];
		c->pos = Slop_V3((float)from[0], 0.0f, (float)from[1]);
		c->give = 1.0f;
		if ((i == 0) || (i == count - 1) || (i == bend + 1) || (i == bend + 2))
		{
			const struct SlopRow *row = ((i == 0) || (i == count - 1)) ? in : out;
			c->pos = Slop_Add(row->center, Slop_Mul(Slop_Flatten(row->right), ((i == 0) || (i == bend + 1)) ? plan->half : -plan->half));
			c->pos.y = 0.0f;
			c->give = 0.0f;
		}
	}
	for (s32 i = 0; i < count; i++)
	{
		// In is to the left, on the way round.
		const struct SlopV3 way = Slop_Unit(Slop_Sub(corner[(i + 1) % count].pos, corner[(i + count - 1) % count].pos));
		corner[i].in = Slop_V3(way.z, 0.0f, -way.x);
	}
}

// How far inside a place is (below 0: outside), the wall next to it, and which way in is from there.
internal float Slop_InHall(enum SlopHallName name, float x, float z, struct SlopV3 *wall, struct SlopV3 *in, float *give)
{
	const s32 count = Slop_HallWalls(&s_slopHallPlan[name]);
	float best = 1e9f;
	b32 inside = false;
	for (s32 i = 0; i < count; i++)
	{
		const struct SlopHallCorner *a = &s_slopHall[name][i], *b = &s_slopHall[name][(i + 1) % count];
		const float dx = b->pos.x - a->pos.x, dz = b->pos.z - a->pos.z;
		const float f = Slop_Clamp(((x - a->pos.x) * dx + (z - a->pos.z) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
		const float away = hypotf(a->pos.x + dx * f - x, a->pos.z + dz * f - z);
		if (((a->pos.z > z) != (b->pos.z > z)) && (x < a->pos.x + dx * (z - a->pos.z) / dz))
		{
			inside = !inside;
		}
		if (away < best)
		{
			best = away;
			*wall = Slop_LerpV3(a->pos, b->pos, f);
			*in = Slop_Unit(Slop_LerpV3(a->in, b->in, f));
			*give = Slop_Lerp(a->give, b->give, f);
		}
	}
	return inside ? best : -best;
}

// ------------------------------------------------------------------ the sea

struct SlopDepth
{
	float height, road; // how far the next road is from there
	s32 segment;
	b32 glass;  // that one can be looked out of
	float hall; // how far inside one of the two caves it is
};

internal struct SlopDepth Slop_DepthAt(float x, float z)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	struct SlopDepth d = {0.0f, 1e9f, 0, false, -1e9f};
	float over = 1e9f;
	for (s32 k = 0; k < r->rows; k++)
	{
		const struct SlopRow *row = &r->row[k];
		const float away = hypotf(row->center.x - x, row->center.z - z) - row->half;
		if (away < d.road)
		{
			d.road = away;
			d.segment = SLOP_MIN(k / 2, (r->rows - 3) / 2);
			d.glass = Slop_InGlass(row->t);
		}
		over = (away < 700.0f) ? SLOP_MIN(over, row->center.y) : over;
	}
	const float roll = Slop_Noise(x / 2300.0f + 30.0f, z / 2300.0f + 30.0f, 64, 64, 931),
	            fine = Slop_Noise(x / 800.0f + 60.0f, z / 800.0f + 60.0f, 128, 128, 933);
	// Up all round, where it gets too dark to see.
	const float out = SLOP_MAX(fabsf(x) - 9600.0f, fabsf(z + 270.0f) - 11500.0f), rim = Slop_Clamp((out + 1500.0f) / 2600.0f, 0.0f, 1.0f);
	d.height = SLOP_SEA_BED - 70.0f + 230.0f * roll + 90.0f * fine + rim * rim * (900.0f + 500.0f * fine);
	d.height = SLOP_MIN(d.height, over - 330.0f);
	for (s32 name = 0; name < SLOP_HALLS; name++)
	{
		// Under a cave it stays under it.
		struct SlopV3 wall, in;
		float give;
		const float inside = Slop_InHall((enum SlopHallName)name, x, z, &wall, &in, &give);
		d.height = SLOP_MIN(d.height, Slop_Lerp(s_slopHallPlan[name].floor - 120.0f, 1000.0f, Slop_Step(-500.0f, -2600.0f, inside)));
		d.hall = SLOP_MAX(d.hall, inside);
	}
	return d;
}

#define SLOP_BED_STEP 640.0f
#define SLOP_BED_WIDE 37
#define SLOP_BED_DEEP 43

internal void Slop_SeaFloor(void)
{
	local_persist struct SlopDepth bed[SLOP_BED_DEEP][SLOP_BED_WIDE];
	u16 index[SLOP_BED_DEEP][SLOP_BED_WIDE];
	for (s32 z = 0; z < SLOP_BED_DEEP; z++)
	{
		for (s32 x = 0; x < SLOP_BED_WIDE; x++)
		{
			const float px = SLOP_BED_STEP * ((float)(x - SLOP_BED_WIDE / 2) + 0.36f * (Slop_Hash(x, z, 935) - 0.5f)),
			            pz = -270.0f + SLOP_BED_STEP * ((float)(z - SLOP_BED_DEEP / 2) + 0.36f * (Slop_Hash(x, z, 937) - 0.5f));
			struct SlopDepth *d = &bed[z][x];
			*d = Slop_DepthAt(px, pz);
			// The water takes the red first, then the rest.
			const float away = Slop_Step(300.0f, 5200.0f, d->road), tone = 0.78f + 0.44f * Slop_Noise(px / 1300.0f + 50.0f, pz / 1300.0f + 50.0f, 64, 64, 939);
			const struct SlopRgb c = Slop_Mix(Slop_Rgb(0.80f, 1.10f, 1.22f), Slop_Rgb(0.12f, 0.34f, 0.62f), away);
			index[z][x] = (u16)SlopCup_AddVertex(Slop_V3(px, d->height, pz), Slop_Scale(c, tone));
		}
	}
	for (s32 z = 0; z + 2 < SLOP_BED_DEEP; z += 2)
	{
		for (s32 x = 0; x + 2 < SLOP_BED_WIDE; x += 2)
		{
			// Looking along +z, +x is on the left.
			const u16 v[9] = {index[z + 2][x + 2], index[z + 2][x],     index[z][x + 2], index[z][x],    index[z + 2][x + 1],
			                  index[z + 1][x + 2], index[z + 1][x + 1], index[z + 1][x], index[z][x + 1]};
			if (bed[z + 1][x + 1].hall > 960.0f)
			{
				continue; // never to be seen
			}
			const enum SlopTexture kind = (Slop_Hash(x, z, 941) < 0.30f) ? SLOP_TEX_REEF : SLOP_TEX_SEA_BED;
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_Texture(kind, 2, 2, f & 1, f >> 1);
			}
			// Whoever gets here is fetched.
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE,
			                                       TERRAIN_NONE, bed[z + 1][x + 1].segment, SLOP_BLOCK_LANDMARK);
			b->sort = (bed[z + 1][x + 1].hall > -700.0f) ? 24 : 3; // behind the floor in there
		}
	}
}

// From what is closed in down to the sea bed: a bank of rock under a cave, a wall under
// a building.
internal void Slop_Foundations(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	struct SlopMaterial reef = Slop_Material(SLOP_TEX_REEF, 2, 2, 0.80f), wall = Slop_Material(SLOP_TEX_COPPER, 2, 2, 0.70f);
	for (s32 i = 0; i + 4 < r->rows; i += 4)
	{
		const struct SlopRow *row = &r->row[i];
		const enum SlopSide kind = (enum SlopSide)row->to.left;
		if (r->row[i + 1].upright || r->row[i + 3].upright || (kind == SLOP_SIDE_TUBE) || (kind == SLOP_SIDE_PIPE) || (kind == SLOP_SIDE_ISLE) ||
		    (kind == SLOP_SIDE_RIDGE) || (r->row[i + 4].to.left != row->to.left))
		{
			continue;
		}
		const b32 built = kind == SLOP_SIDE_DOME;
		const s32 from = (kind == SLOP_SIDE_DOME) ? 1 : 3;
		for (s32 side = 0; side < 2; side++)
		{
			struct SlopV3 p[9];
			if (Slop_SeaBranchAt(row->t, side ? 1 : -1))
			{
				continue;
			}
			for (s32 c = 0; c < 3; c++)
			{
				const struct SlopRow *at = &r->row[i + c * 2];
				const struct SlopV3 top = Slop_Rim(i + c * 2, side, from), out = Slop_Mul(at->right, side ? 1.0f : -1.0f);
				// Seen from outside, the left one of them runs the other way.
				const s32 x = side ? c : (2 - c);
				p[x] = top;
				p[3 + x] = Slop_Add(top, Slop_Mul(out, built ? 20.0f : 330.0f));
				p[6 + x] = Slop_Add(top, Slop_Mul(out, built ? 20.0f : 900.0f));
				p[3 + x].y = Slop_Lerp(top.y, SLOP_SEA_BED, 0.45f);
				p[6 + x].y = SLOP_SEA_BED - 60.0f;
			}
			Slop_Sheet(p, 3, 3, built ? &wall : &reef, i / 2);
		}
	}
}

// Legs under the pipes, down to the sea bed.
internal void Slop_PipeLegs(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 0.80f);
	struct SlopMaterial ring = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	for (s32 i = 4; i < r->rows - 4; i += 12)
	{
		const struct SlopRow *row = &r->row[i];
		const enum SlopSide kind = (enum SlopSide)row->to.left;
		// Not at the edge of a gap, where one row lies on top of the next.
		if (row->upright || r->row[i - 1].upright || (row->pit != NULL) || ((kind != SLOP_SIDE_TUBE) && (kind != SLOP_SIDE_PIPE)))
		{
			continue;
		}
		struct SlopV3 foot = row->center;
		foot.y = SLOP_SEA_BED - 120.0f;
		if ((Slop_RoomAround(row->center, true) > 260.0f) && (hypotf(foot.x - SLOP_OLGA_X, foot.z - SLOP_OLGA_Z) > 1500.0f))
		{
			struct SlopV3 line[3];
			float radius[3];
			const struct SlopV3 top = Slop_Sub(row->center, Slop_V3(0.0f, 135.0f, 0.0f)); // the road climbs, and its edge must not show
			Slop_Bend(foot, Slop_LerpV3(foot, top, 0.5f), top, 150.0f, 92.0f, 120.0f, 3, line, radius);
			Slop_Tube(line, radius, 3, 1.0f, &iron, i / 2);
		}
		// And a cradle under it.
		if (kind == SLOP_SIDE_PIPE)
		{
			struct SlopV3 p[3 * 5];
			// Level with the floor itself, which climbs more steeply on the inside of a
			// bend: whoever sees the floor from above sees the back of this, and that is
			// not drawn.
			const float apart = 120.0f / SLOP_MAX(row->along - r->row[i - 1].along, 1.0f);
			for (s32 k = 0; k < 5; k++)
			{
				const float x = (float)(k - 2) * 0.5f;
				const struct SlopV3 last = SlopCup_RoadPoint(r, i, x), first = Slop_LerpV3(last, SlopCup_RoadPoint(r, i - 1, x), apart);
				for (s32 j = 0; j < 3; j++)
				{
					// From below: the far edge comes first. Between its corners the floor hangs lower.
					p[j * 5 + k] = Slop_LerpV3(first, last, 0.5f * (float)j);
					p[j * 5 + k].y -= row->dish / 16.0f + 24.0f;
				}
			}
			Slop_Sheet(p, 5, 3, &ring, i / 2);
		}
	}
}

// Kelp, lace and fingers where somebody can see them through the glass.
internal void Slop_SeaGarden(void)
{
	struct SlopMaterial kelp = Slop_Material(SLOP_TEX_KELP, 2, 2, 1.0f), fan = Slop_Material(SLOP_TEX_SEA_FAN, 2, 2, 1.1f);
	kelp.flags = fan.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	s32 seed = 0;
	for (float t = SLOP_DOME_FROM + 0.4f; t < SLOP_PIPE_TO; t += 0.21f, seed++)
	{
		if (!Slop_InGlass(t))
		{
			continue;
		}
		const float side = (seed & 1) ? 1.0f : -1.0f, out = 260.0f + 1500.0f * Slop_Hash(seed, 1, 943);
		const struct SlopSpot s = SlopCup_SpotAt(t, 0.0f);
		struct SlopV3 foot = Slop_Beside(t, side, out, 0.0f);
		const struct SlopDepth d = Slop_DepthAt(foot.x, foot.z);
		if ((d.road < 190.0f) || !d.glass || (hypotf(foot.x - SLOP_OLGA_X, foot.z - SLOP_OLGA_Z) < 1500.0f))
		{
			continue;
		}
		foot.y = d.height - 40.0f;
		const float turn = 3.14f * Slop_Hash(seed, 2, 943), size = 0.8f + 0.6f * Slop_Hash(seed, 3, 943);
		const s32 kind = (s32)(Slop_Hash(seed, 4, 943) * 5.0f);
		if (kind < 3)
		{
			const float high = 1150.0f * size;
			kelp.tint = Slop_Mix(Slop_Rgb(1.1f, 1.2f, 1.1f), Slop_Rgb(0.42f, 0.72f, 0.86f), Slop_Step(300.0f, 1900.0f, d.road));
			Slop_Card(foot, turn, high * 0.5f, high, 90.0f, &kelp, s.segment);
			Slop_Card(foot, turn + 1.5f, high * 0.46f, high * 0.86f, -70.0f, &kelp, s.segment);
		}
		else if (kind == 3)
		{
			Slop_Card(foot, turn, 620.0f * size, 620.0f * size, 60.0f, &fan, s.segment);
		}
		else
		{
			Slop_SeaGrowth(foot, 1.9f * size, seed * 3 + 1, s.segment);
		}
	}
}

// ------------------------------------------------------------------ inside

// The start, in a cave the sea made and she moved into.
internal void Slop_StartCave(void)
{
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopSpot s = SlopCup_SpotAt(SLOP_BANNER_NODE, 0.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Box(Slop_At(&s, (float)side * (s.half + 34.0f), 360.0f, 0.0f), s.right, s_slopUp, Slop_Flatten(s.forward), 22.0f, 460.0f, 22.0f, &brass, s.segment,
		         true);
	}
	Slop_StartBanner();
	Slop_PipeRun(1.35f, 3.28f, -0.62f, 1090.0f, 92.0f, 390.0f, SLOP_TEX_COPPER);
	Slop_PipeRun(1.35f, 3.28f, -0.28f, 1230.0f, 58.0f, 250.0f, SLOP_TEX_BRASS);
	Slop_PipeRun(SLOP_HOME_FROM + 0.35f, SLOP_SEA_LAP + 0.80f, 0.60f, 1130.0f, 92.0f, 350.0f, SLOP_TEX_COPPER);
	s32 seed = 0;
	for (float t = SLOP_HOME_FROM + 0.30f; t < SLOP_SEA_LAP + SLOP_CAVERN_FROM; t += 0.19f, seed++)
	{
		const float at = (t < SLOP_SEA_LAP + 1.0f) ? t : (t - SLOP_SEA_LAP), side = (seed & 1) ? 1.0f : -1.0f;
		if ((at > 0.9f) && (at < 1.25f))
		{
			continue;
		}
		s = SlopCup_SpotAt(at, 0.0f);
		const float pick = Slop_Hash(seed, 1, 951);
		if (pick < 0.42f)
		{
			Slop_SeaGrowth(Slop_Beside(at, side, 88.0f, 44.0f), 0.8f + 0.5f * Slop_Hash(seed, 2, 951), seed, s.segment);
		}
		else if (pick < 0.62f)
		{
			Slop_Spike(Slop_Beside(at, side, 150.0f, 40.0f), 300.0f + 260.0f * Slop_Hash(seed, 3, 951), 90.0f, SLOP_TEX_SEA_ROCK, seed, s.segment);
		}
		if (Slop_Hash(seed, 4, 951) < 0.55f)
		{
			const float across = (Slop_Hash(seed, 5, 951) - 0.5f) * 1.3f;
			Slop_Spike(Slop_At(&s, across * s.half, 1500.0f, 0.0f), -260.0f - 330.0f * Slop_Hash(seed, 6, 951), 105.0f, SLOP_TEX_SEA_ROCK, seed + 40,
			           s.segment);
		}
	}
	local_persist const float lamps[] = {1.45f, 2.15f, 2.85f, 57.05f, 58.05f, 58.75f, 59.45f};
	for (s32 i = 0; i < (s32)len(lamps); i++)
	{
		Slop_SeaLamp(lamps[i], (i & 1) ? 1.0f : -1.0f, 60.0f, 520.0f);
	}
}

// Where her arms come up: which one, how far on from the middle of the pool and to which side.
// They stand between the ramps, left and right of the landing, and where the deck bends.
#define SLOP_ARMS(ARM)       \
	ARM(0, -1750.0f, 0.0f)   \
	ARM(1, -900.0f, -620.0f) \
	ARM(2, -480.0f, 620.0f)  \
	ARM(3, 740.0f, -390.0f)  \
	ARM(4, 1600.0f, 480.0f)

#define SPOT(which, ahead, side) {ahead, side},
global_variable const float s_slopArmSpot[][2] = {SLOP_ARMS(SPOT)};
#undef SPOT

#define SLOP_POOL_DEPTH 190.0f

// A place in the pool: so far on from its middle along the road, and so far to the side.
internal struct SlopV3 Slop_PoolPlace(float ahead, float across, float height)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const struct SlopRow *middle = &r->row[s_slopHole], *row = middle;
	for (s32 i = s_slopHole - SLOP_POOL_ROWS - 4; i <= s_slopHole + SLOP_POOL_ROWS + 1; i++)
	{
		const float off = middle->along + ahead - r->row[i].along;
		row = (fabsf(off) < fabsf(middle->along + ahead - row->along)) ? &r->row[i] : row;
	}
	struct SlopV3 p =
	    Slop_Add(row->center, Slop_Add(Slop_Mul(Slop_Flatten(row->forward), middle->along + ahead - row->along), Slop_Mul(Slop_Flatten(row->right), across)));
	p.y = middle->center.y + height;
	return p;
}

internal struct SlopV3 Slop_ArmFoot(s32 which)
{
	return Slop_PoolPlace(s_slopArmSpot[which][0], s_slopArmSpot[which][1], -SLOP_POOL_DEPTH);
}

// Water that something is thrashing about in.
internal void Slop_Foam(struct SlopV3 middle, float from, float to, enum SlopTexture texture, s32 segment)
{
	enum
	{
		AROUND = 16
	};
	u16 index[3][AROUND + 1];
	for (s32 r = 0; r < 3; r++)
	{
		for (s32 i = 0; i <= AROUND; i++)
		{
			const float a = (float)i / (float)AROUND * 6.2831853f, ragged = (r == 1) ? 1.0f : (0.90f + 0.20f * Slop_Hash(i % AROUND, r, 971)),
			            out = Slop_Lerp(from, to, (float)r * 0.5f) * ragged, white = (r == 0) ? 1.99f : ((r == 1) ? 1.70f : 0.95f);
			index[r][i] =
			    (u16)SlopCup_AddVertex(Slop_Add(middle, Slop_V3(sinf(a) * out, 14.0f - 5.0f * (float)r, cosf(a) * out)), Slop_Rgb(white, white, white));
			SlopCup_AddRipple(index[r][i], 2.0f * a / 6.2831853f - 0.35f * (float)r, r < 2);
		}
	}
	for (s32 i = 0; i < AROUND; i += 2)
	{
		const u16 *a = &index[2][i], *b = &index[1][i], *c = &index[0][i];
		const u16 v[9] = {a[0], a[2], c[0], c[2], a[1], b[0], b[1], b[2], c[1]};
		void *tex[4];
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = SlopCup_FlowingTexture(texture, 2, 2, f & 1, f >> 1);
		}
		SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, segment, SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_GLOW | SLOP_BLOCK_DOUBLE_SIDED)->sort = 1;
	}
}

// The two ramps at the near edge, each turned towards the landing, with a super turbo pad on it.
// Whoever does not come up one of them straight does not come down on the deck.
#define SLOP_RAMP_LONG       620.0f
#define SLOP_RAMP_HALF       215.0f
#define SLOP_RAMP_HIGH       240.0f
#define SLOP_RAMP_OVER       60.0f  // it stands out over the water
#define SLOP_RAMP_SIDE       500.0f // how far to the side its end is
// Degrees. The road comes in bending to the left: the left one lies nearly ahead, the right one
// takes a wide swing, and is turned a little less for it.
#define SLOP_RAMP_TURN(side) (((side) < 0.0f) ? 16.0f : 11.0f)

internal void Slop_PoolRamp(float side)
{
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopRow *edge = &t->ribbon[0].row[s_slopHole - SLOP_POOL_ROWS];
	const s32 home = (s_slopHole - SLOP_POOL_ROWS) / 2 - 1;
	const struct SlopV3 on = Slop_Flatten(edge->forward), over = Slop_Flatten(edge->right);
	const float turn = SLOP_RAMP_TURN(side) * 0.0174533f * side;
	const struct SlopV3 ahead = Slop_Add(Slop_Mul(on, cosf(turn)), Slop_Mul(over, -sinf(turn))),
	                    right = Slop_Add(Slop_Mul(over, cosf(turn)), Slop_Mul(on, sinf(turn)));
	const struct SlopV3 lip = Slop_Add(edge->center, Slop_Add(Slop_Mul(on, SLOP_RAMP_OVER), Slop_Mul(over, SLOP_RAMP_SIDE * side)));
	struct SlopMaterial deck = Slop_Material(SLOP_TEX_GRATE_A, 1, 1, 1.05f), wall = Slop_Material(SLOP_TEX_STRIPES, 1, 1, 0.95f);
	struct SlopV3 top[5 * 3], low[5 * 3];
	for (s32 j = 0; j < 5; j++)
	{
		const float back = (float)j * 0.25f * SLOP_RAMP_LONG;
		for (s32 i = 0; i < 3; i++)
		{
			struct SlopV3 p = Slop_Add(lip, Slop_Add(Slop_Mul(ahead, -back), Slop_Mul(right, (float)(i - 1) * SLOP_RAMP_HALF)));
			p.y = edge->center.y;
			low[j * 3 + i] = p;
			p.y += SLOP_RAMP_HIGH * (1.0f - (float)j * 0.25f) + 3.0f;
			top[j * 3 + i] = p;
		}
	}
	deck.quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE;
	Slop_Sheet(top, 3, 5, &deck, home);
	// Its end, down into the water, and its sides.
	const struct SlopV3 deep = {0.0f, -SLOP_POOL_DEPTH - 30.0f, 0.0f};
	Slop_Board(top[2], top[0], Slop_Add(low[2], deep), Slop_Add(low[0], deep), &wall, home);
	for (s32 j = 0; j < 4; j += 2)
	{
		wall.quadFlags = (j == 0) ? QUADBLOCK_FLAG_COLLISION_SURFACE : 0;
		Slop_Board(top[j * 3], top[(j + 2) * 3], low[j * 3], low[(j + 2) * 3], &wall, home);
		Slop_Board(top[(j + 2) * 3 + 2], top[j * 3 + 2], low[(j + 2) * 3 + 2], low[j * 3 + 2], &wall, home);
	}
	// The road under it goes behind it.
	struct SlopV3 from = {1e9f, 1e9f, 1e9f}, to = {-1e9f, -1e9f, -1e9f};
	for (s32 i = 0; i < 5 * 3; i++)
	{
		from = Slop_Min3(from, low[i]);
		to = Slop_Max3(to, low[i]);
	}
	for (s32 i = 0; i < t->blockCount; i++)
	{
		struct SlopBlock *road = &t->block[i];
		if ((road->ribbon != 0) || ((road->quadFlags & QUADBLOCK_FLAG_GROUND) == 0) || (abs(road->segment - home) > 3) || (t->pos[road->v[6]].y > to.y + 15.0f))
		{
			continue;
		}
		struct SlopV3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
		for (s32 c = 0; c < 4; c++)
		{
			lo = Slop_Min3(lo, t->pos[road->v[c]]);
			hi = Slop_Max3(hi, t->pos[road->v[c]]);
		}
		if ((lo.x < to.x) && (hi.x > from.x) && (lo.z < to.z) && (hi.z > from.z))
		{
			road->sort = 7;
		}
	}
	struct SlopPad pad;
	memset(&pad, 0, sizeof(pad));
	pad.node = SLOP_POOL_NODE - 1.45f;
	pad.side = 0.5f * side;
	pad.blue = true;
	pad.stands = true;
	pad.at = Slop_LerpV3(top[1], top[2 * 3 + 1], 0.52f);
	pad.right = right;
	pad.along = Slop_Unit(Slop_Sub(top[1], top[4 * 3 + 1]));
	Slop_LayPad(pad);
}

// An iron plate on the ground from one ramp to the other. The road there is drawn behind the
// ramps, and so behind the arm in the water as well; this is in front of it.
internal void Slop_RampPlate(void)
{
	const struct SlopRow *edge = &SlopCup_Track()->ribbon[0].row[s_slopHole - SLOP_POOL_ROWS];
	const struct SlopV3 on = Slop_Flatten(edge->forward), over = Slop_Flatten(edge->right);
	struct SlopMaterial plate = Slop_Material(SLOP_TEX_GRATE_A, 1, 1, 0.95f);
	struct SlopV3 p[5 * 3];
	for (s32 j = 0; j < 5; j++)
	{
		const float back = (float)j * 0.25f * (SLOP_RAMP_LONG - SLOP_RAMP_OVER);
		for (s32 i = 0; i < 3; i++)
		{
			// Up to the sides of the ramps, which stand wider apart further back.
			const float side = (float)(i - 1), wide = SLOP_RAMP_SIDE - SLOP_RAMP_HALF + (back + SLOP_RAMP_OVER) * tanf(SLOP_RAMP_TURN(side) * 0.0174533f);
			p[j * 3 + i] = Slop_Add(edge->center, Slop_Add(Slop_Mul(on, -back), Slop_Mul(over, wide * side)));
			p[j * 3 + i].y += 3.0f;
		}
	}
	Slop_Sheet(p, 3, 5, &plate, (s_slopHole - SLOP_POOL_ROWS) / 2 - 1);
}

// The landing in the middle of the pool, and the deck from there to the far edge: narrow, bending
// and leaning the wrong way, and nothing to hold a kart on it.
#define SLOP_DECK_FROM (-5) // rows from the middle

#define SLOP_DECK_ROWS (SLOP_POOL_ROWS - SLOP_DECK_FROM + 1)
// On each of them: how far to the right its middle is, half its width, and how much higher than the
// middle its right edge is.
global_variable const float s_slopDeck[SLOP_DECK_ROWS][3] = {
    {0.0f, 370.0f, 0.0f},    {0.0f, 385.0f, 0.0f},     {0.0f, 385.0f, 0.0f},     {0.0f, 380.0f, 0.0f},     {0.0f, 360.0f, 0.0f},    {4.0f, 330.0f, 0.0f},
    {24.0f, 296.0f, 8.0f},   {62.0f, 262.0f, 20.0f},   {106.0f, 236.0f, 32.0f},  {132.0f, 220.0f, 36.0f},  {126.0f, 212.0f, 28.0f}, {88.0f, 208.0f, 10.0f},
    {34.0f, 208.0f, -10.0f}, {-22.0f, 210.0f, -26.0f}, {-52.0f, 220.0f, -30.0f}, {-36.0f, 248.0f, -14.0f}, {0.0f, 300.0f, 0.0f},
};

internal void Slop_PoolDeck(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	struct SlopMaterial deck = Slop_Material(SLOP_TEX_GRATE_A, 2, 2, 1.05f), edge = Slop_Material(SLOP_TEX_STRIPES, 1, 1, 0.95f),
	                    iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 0.95f);
	struct SlopV3 p[SLOP_DECK_ROWS][5], under[SLOP_DECK_ROWS][5];
	for (s32 i = 0; i < SLOP_DECK_ROWS; i++)
	{
		const struct SlopRow *row = &r->row[s_slopHole + SLOP_DECK_FROM + i];
		const struct SlopV3 right = Slop_Flatten(row->right);
		for (s32 c = 0; c < 5; c++)
		{
			const float across = (float)c * 0.5f - 1.0f;
			p[i][c] = Slop_Add(row->center, Slop_Mul(right, s_slopDeck[i][0] + across * s_slopDeck[i][1]));
			p[i][c].y = r->row[s_slopHole].center.y + across * s_slopDeck[i][2];
			if (i == SLOP_DECK_ROWS - 1)
			{
				p[i][c] = t->pos[Slop_RowVertex(r, s_slopHole + SLOP_POOL_ROWS, SLOP_SIDE_POINTS + 2 + c)];
			}
			under[i][c] = Slop_Add(p[i][c], Slop_V3(0.0f, -84.0f, 0.0f));
		}
	}
	deck.quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE;
	iron.sort = 8; // the legs stay under it
	for (s32 i = 0; i + 2 < SLOP_DECK_ROWS; i += 2)
	{
		// Far end first, as sheets go. Each piece belongs to the road beside it.
		const s32 home = (s_slopHole + SLOP_DECK_FROM + i) / 2;
		struct SlopV3 top[3 * 5];
		for (s32 k = 0; k < 3; k++)
		{
			memcpy(&top[k * 5], p[i + 2 - k], sizeof(p[0]));
		}
		Slop_Sheet(top, 5, 3, &deck, home);
		Slop_Board(p[i + 2][0], p[i][0], under[i + 2][0], under[i][0], &edge, home);
		Slop_Board(p[i][4], p[i + 2][4], under[i][4], under[i + 2][4], &edge, home);
		if ((i % 4) == 0)
		{
			for (s32 c = 0; c < 5; c += 4)
			{
				const float leg[3][2] = {{40.0f, -60.0f}, {40.0f, -140.0f}, {40.0f, -230.0f}};
				Slop_Lathe(Slop_LerpV3(p[i + 1][c], p[i + 1][2], 0.35f), leg, 3, 8, false, &iron, home);
			}
		}
	}
	Slop_Board(p[0][0], p[0][4], under[0][0], under[0][4], &edge, (s_slopHole + SLOP_DECK_FROM) / 2);
}

// The pool in the dome: a striped edge, and black water that something lives in.

internal void Slop_MoonPool(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	const s32 first = s_slopHole - SLOP_HOLE_ROWS, last = s_slopHole + SLOP_HOLE_ROWS, home = s_slopHole / 2;
	const float level = r->row[s_slopHole].center.y - SLOP_POOL_DEPTH;
	struct SlopV3 wall[3 * (4 * SLOP_POOL_ROWS + 9)], water[(2 * SLOP_POOL_ROWS + 1) * 5];
	const s32 around = 2 * (last - first) + 9;
	s32 k = 0;
	// Up along its left edge, back down along its right one.
	for (s32 i = first; i <= last; i++)
	{
		wall[k++] = t->pos[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + 2)];
	}
	for (s32 c = 3; c <= 6; c++)
	{
		wall[k++] = t->pos[Slop_RowVertex(r, last, SLOP_SIDE_POINTS + c)];
	}
	for (s32 i = last - 1; i >= first; i--)
	{
		wall[k++] = t->pos[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + 6)];
	}
	for (s32 c = 5; c >= 2; c--)
	{
		wall[k++] = t->pos[Slop_RowVertex(r, first, SLOP_SIDE_POINTS + c)];
	}
	for (k = 0; k < around; k++)
	{
		wall[around + k] = wall[2 * around + k] = wall[k];
		wall[around + k].y = level + 96.0f;
		wall[2 * around + k].y = level - 40.0f;
	}
	struct SlopMaterial edge = Slop_Material(SLOP_TEX_STRIPES, 2, 2, 0.95f);
	edge.sort = 11; // what is in front of it hides it
	Slop_Sheet(wall, around, 3, &edge, home);

	const s32 rows = last - first + 1;
	for (s32 i = 0; i < rows; i++)
	{
		for (s32 c = 0; c < 5; c++)
		{
			water[i * 5 + c] = Slop_LerpV3(t->pos[Slop_RowVertex(r, last - i, SLOP_SIDE_POINTS + 2)], t->pos[Slop_RowVertex(r, last - i, SLOP_SIDE_POINTS + 6)],
			                               (float)c * 0.25f);
			water[i * 5 + c].y = level;
		}
	}
	for (s32 i = 0; i + 2 < rows; i += 2)
	{
		for (s32 c = 0; c < 4; c += 2)
		{
			u16 v[9];
			void *tex[4];
			for (s32 n = 0; n < 9; n++)
			{
				const s32 g = s_slopCorner[n], x = c + g % 3, y = i + g / 3;
				const float in = 0.75f + 0.35f * Slop_Hash(x, y, 957);
				v[n] = (u16)SlopCup_AddVertex(water[y * 5 + x], Slop_Rgb(in, in, in));
			}
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_FlowingTexture(SLOP_TEX_POOL, 2, 2, f & 1, f >> 1);
			}
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, (last - i) / 2 - 1, SLOP_BLOCK_NO_SHADOW);
			b->sort = 14;
			SlopCup_Pour(b, SLOP_LIQUID_POOL, SLOP_POUR_CATCHES);
		}
	}
	for (s32 i = 0; i < (s32)len(s_slopArmSpot); i++)
	{
		Slop_Foam(Slop_Add(Slop_ArmFoot(i), Slop_V3(0.0f, 4.0f, 0.0f)), 150.0f, 430.0f, SLOP_TEX_POOL, home);
	}
	Slop_PoolRamp(-1.0f);
	Slop_PoolRamp(1.0f);
	Slop_RampPlate();
	Slop_PoolDeck();
	for (s32 i = first + 2; i <= last; i += 4)
	{
		struct SlopV3 at = r->row[i].center;
		at.y = level + 90.0f;
		SlopCup_AddLamp(at, Slop_Rgb(0.20f, 0.95f, 1.20f), 1300.0f);
	}
}

// Ribs in the glass, every other one lit.
internal void Slop_GlassRibs(void)
{
	struct SlopMaterial rib = Slop_Material(SLOP_TEX_COPPER, 4, 2, 0.95f), tube = Slop_Material(SLOP_TEX_LANTERN, 2, 2, 1.5f);
	tube.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	rib.flags = SLOP_BLOCK_NO_SHADOW;
	for (float t = SLOP_DOME_FROM + 0.42f; t < SLOP_TUBE_FROM - 0.2f; t += 0.40f)
	{
		Slop_ArchHoop(t, 1, 64.0f, 34.0f, &rib);
	}
	s32 i = 0;
	for (float t = SLOP_TUBE_FROM + 0.45f; t < SLOP_HALL_FROM - 0.2f; t += 0.50f, i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(t, 0.0f);
		Slop_ArchHoop(t, 1, 38.0f, 22.0f, &tube);
		SlopCup_AddLamp(Slop_At(&s, 0.0f, 760.0f, 0.0f), Slop_Rgb(1.75f, 0.92f, 0.34f), 1500.0f);
	}
	for (float t = SLOP_PIPE_FROM + 0.55f; t < SLOP_PIPE_TO - 0.2f; t += 0.75f, i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(t, 0.0f);
		const b32 cold = (i % 3) == 0;
		tube.texture = cold ? SLOP_TEX_NEON : SLOP_TEX_LANTERN;
		Slop_ArchHoop(t, 1, 34.0f, 20.0f, &tube);
		SlopCup_AddLamp(Slop_At(&s, 0.0f, 900.0f, 0.0f), cold ? Slop_Rgb(0.52f, 1.55f, 2.05f) : Slop_Rgb(2.10f, 1.16f, 0.50f), 1900.0f);
	}
}

// The saws in the pipes: where the hub is, and how far a spoke may reach.
struct SlopSaw
{
	struct SlopSpot at;
	struct SlopV3 hub, up;
	float reach;
};

#define SLOP_SAW_FREE 16.0f // under the lowest tooth
#define SLOP_SAW_RING 62.0f // how thick the ring is that it hangs in

internal struct SlopSaw Slop_SawAt(float node)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const s32 row = SLOP_MIN((s32)SlopCup_NodeToRow(node), r->rows - 2) & ~1;
	const struct SlopV3 low = r->row[row].center, way = Slop_Sub(Slop_Rim(row, 0, SLOP_SIDE_POINTS - 1), low);
	const float high = Slop_Length(way);
	struct SlopSaw saw;
	saw.at = SlopCup_SpotAt(node, 0.0f);
	saw.up = Slop_Unit(way);
	saw.reach = 0.5f * (high - SLOP_SAW_FREE - SLOP_SAW_RING - 10.0f);
	saw.hub = Slop_Add(low, Slop_Mul(saw.up, SLOP_SAW_FREE + saw.reach));
	return saw;
}

// Where they are, which way round they go, and how far round they are when it starts.
#define SLOP_SAWS(SAW)        \
	SAW(15.55f, 1.0f, 0.00f)  \
	SAW(16.75f, -1.0f, 0.15f) \
	SAW(42.70f, 1.0f, 0.05f)  \
	SAW(45.30f, -1.0f, 0.22f) \
	SAW(48.10f, 1.0f, 0.12f)  \
	SAW(50.70f, -1.0f, 0.28f) \
	SAW(53.10f, 1.0f, 0.18f)

#define NODE(at, way, later) at,
global_variable const float s_slopSaws[] = {SLOP_SAWS(NODE)};
#undef NODE

// What stays where it is: a red ring, and stripes on the floor.
internal void Slop_SawRings(void)
{
	struct SlopMaterial red = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f);
	red.tint = Slop_Rgb(2.0f, 0.34f, 0.26f);
	void *tex[4];
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_Texture(SLOP_TEX_STRIPES, 2, 1, f & 1, 0);
	}
	for (s32 i = 0; i < (s32)len(s_slopSaws); i++)
	{
		const struct SlopSaw saw = Slop_SawAt(s_slopSaws[i]);
		Slop_ArchHoop(s_slopSaws[i], 0, SLOP_SAW_RING, 46.0f, &red);
		for (s32 k = 0; k < 4; k++)
		{
			Slop_Decal(s_slopSaws[i], -0.75f + 0.5f * (float)k, 0.25f * saw.at.half, 52.0f, 5.0f, tex, 0, TERRAIN_NONE, SLOP_BLOCK_NO_SHADOW);
		}
		SlopCup_AddLamp(Slop_Add(saw.hub, Slop_Mul(Slop_Flatten(saw.at.forward), -220.0f)), Slop_Rgb(1.60f, 0.62f, 0.46f), 1200.0f);
	}
}

// Where a piece of the floor is missing: stripes on the edge, and a lamp on either side.
internal void Slop_GapEdge(float node)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	void *tex[4];
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_Texture(SLOP_TEX_STRIPES, 2, 1, f & 1, 0);
	}
	for (s32 k = 0; k < 4; k++)
	{
		Slop_Decal(node, -0.75f + 0.5f * (float)k, 0.25f * s.half, 74.0f, 5.0f, tex, 0, TERRAIN_NONE, SLOP_BLOCK_NO_SHADOW);
	}
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_SeaLamp(node, (float)side, -40.0f, 330.0f);
	}
}

// Water out of a burst pipe: a body with streaks in it, and white drops in front that are
// quicker. mouth: where it comes out, out: the way it does.
internal void Slop_Fall(struct SlopV3 mouth, struct SlopV3 out, float ground, float radius, s32 segment)
{
	enum
	{
		AROUND = 8,
		ROWS = 9
	};
	const float speed = 210.0f, pull = 3160.0f, time = sqrtf(2.0f * (mouth.y - ground) / pull);
	const struct SlopV3 along = Slop_Unit(Slop_Cross(out, Slop_V3(0.0f, 1.0f, 0.0f)));
	for (s32 layer = 0; layer < 2; layer++)
	{
		u16 index[ROWS][AROUND + 1];
		for (s32 r = 0; r < ROWS; r++)
		{
			const float part = (float)r / (float)(ROWS - 1), t = time * powf(part, 0.62f);
			const struct SlopV3 way = Slop_Unit(Slop_Add(Slop_Mul(out, speed), Slop_V3(0.0f, -pull * t, 0.0f))), up = Slop_Cross(along, way);
			const struct SlopV3 middle = Slop_Add(mouth, Slop_Add(Slop_Mul(out, speed * t), Slop_V3(0.0f, -0.5f * pull * t * t, 0.0f)));
			const float more = (layer == 0) ? 1.0f : 1.13f, wide = radius * more * (1.0f + 0.75f * part), thick = radius * more * (1.0f - 0.30f * part);
			for (s32 i = 0; i <= AROUND; i++)
			{
				const float a = (float)i / (float)AROUND * 6.2831853f, ragged = (r == 0) ? 1.0f : (0.90f + 0.20f * Slop_Hash(i % AROUND, r, 975));
				const struct SlopV3 p = Slop_Add(middle, Slop_Add(Slop_Mul(along, cosf(a) * wide * ragged), Slop_Mul(up, sinf(a) * thick * ragged)));
				const float light = (layer == 0) ? (0.85f + 0.45f * part) : 1.55f;
				index[r][i] = (u16)SlopCup_AddVertex(p, Slop_Rgb(light, light, light));
				// Light and dark run down with it.
				SlopCup_AddRipple(index[r][i], (p.y - ground) / 620.0f + 0.12f * sinf(a), r > 0);
			}
		}
		for (s32 r = 0; r + 2 < ROWS; r += 2)
		{
			for (s32 i = 0; i < AROUND; i += 2)
			{
				const u16 *a = &index[r][i], *b = &index[r + 1][i], *c = &index[r + 2][i];
				const u16 v[9] = {a[0], a[2], c[0], c[2], a[1], b[0], b[1], b[2], c[1]};
				void *tex[4];
				for (s32 f = 0; f < 4; f++)
				{
					tex[f] = SlopCup_AnimatedTexture((layer == 0) ? SLOP_ANIM_FALL : SLOP_ANIM_SPRAY, 2, 2, f & 1, f >> 1);
				}
				SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, segment, SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_GLOW)->sort = (s8)((layer == 0) ? 3 : 1);
			}
		}
	}
}

// The last leak before the finish: two pipes have burst, and the floor has gone with it.
internal void Slop_Leak(float node)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopMaterial copper = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float radius = (side < 0) ? 92.0f : 74.0f;
		const struct SlopV3 mouth = Slop_Beside(node, (float)side, 30.0f, (side < 0) ? 700.0f : 560.0f), out = Slop_Mul(Slop_Flatten(s.right), (float)-side);
		const struct SlopV3 pipe[3] = {Slop_Sub(mouth, Slop_Mul(out, 420.0f)), Slop_Sub(mouth, Slop_Mul(out, 200.0f)), Slop_Add(mouth, Slop_Mul(out, 10.0f))};
		const struct SlopV3 flange[3] = {Slop_Sub(mouth, Slop_Mul(out, 34.0f)), Slop_Sub(mouth, Slop_Mul(out, 8.0f)), Slop_Add(mouth, Slop_Mul(out, 22.0f))};
		const float wide[3] = {radius * 1.16f, radius * 1.16f, radius * 1.16f}, ring[3] = {radius * 1.36f, radius * 1.46f, radius * 1.36f};
		Slop_Tube(pipe, wide, 3, 1.0f, &copper, s.segment);
		Slop_Tube(flange, ring, 3, 1.0f, &brass, s.segment);
		Slop_Fall(mouth, out, (float)SLOP_LEAK_FLOOR, radius, s.segment);
		struct SlopV3 foot = Slop_Add(mouth, Slop_Mul(out, 210.0f * sqrtf(2.0f * (mouth.y - (float)SLOP_LEAK_FLOOR) / 3160.0f)));
		foot.y = (float)SLOP_LEAK_FLOOR;
		Slop_Foam(foot, radius * 0.9f, radius * 2.7f, SLOP_TEX_POOL, s.segment);
		SlopCup_AddLamp(Slop_Add(foot, Slop_V3(0.0f, 420.0f, 0.0f)), Slop_Rgb(0.30f, 0.95f, 1.35f), 1100.0f);
	}
}

// What she sits on, with her arms in under the dome.
internal void Slop_OlgasRock(void)
{
	const struct SlopMaterial reef = Slop_Material(SLOP_TEX_REEF, 2, 2, 0.95f);
	const float rock[5][2] = {
	    {300.0f, SLOP_OLGA_Y + 6.0f}, {860.0f, SLOP_OLGA_Y}, {1180.0f, SLOP_OLGA_Y - 70.0f}, {1360.0f, SLOP_OLGA_Y - 260.0f}, {1700.0f, SLOP_SEA_BED - 120.0f}};
	const s32 home = SlopCup_SpotAt(13.5f, 0.0f).segment;
	struct SlopTrack *t = SlopCup_Track();
	t->also |= SLOP_BLOCK_LANDMARK;
	Slop_Lathe(Slop_V3(SLOP_OLGA_X, 0.0f, SLOP_OLGA_Z), rock, 5, 14, false, &reef, home);
	t->also &= (u8)~SLOP_BLOCK_LANDMARK;
	SlopCup_AddLamp(Slop_V3(SLOP_OLGA_X, SLOP_OLGA_Y + 2100.0f, SLOP_OLGA_Z), Slop_Rgb(1.6f, 1.2f, 1.7f), 2600.0f);
}

// A pump in the works: this is its cylinder, the rest goes up and down.
#define SLOP_PUMP_HIGH 1130.0f

internal struct SlopV3 Slop_PumpFoot(float node, float side)
{
	struct SlopV3 foot = Slop_Beside(node, side, 380.0f, 0.0f);
	foot.y = SLOP_WORKS_FLOOR - 20.0f;
	return foot;
}

internal void Slop_Pump(float node, float side)
{
	const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	const struct SlopV3 foot = Slop_PumpFoot(node, side);
	const s32 home = SlopCup_SpotAt(node, 0.0f).segment;
	const float body[3][2] = {{128.0f, SLOP_PUMP_HIGH - 30.0f}, {132.0f, SLOP_PUMP_HIGH - 400.0f}, {150.0f, 0.0f}},
	            lid[5][2] = {{34.0f, SLOP_PUMP_HIGH + 34.0f},
	                         {96.0f, SLOP_PUMP_HIGH + 22.0f},
	                         {150.0f, SLOP_PUMP_HIGH},
	                         {152.0f, SLOP_PUMP_HIGH - 40.0f},
	                         {128.0f, SLOP_PUMP_HIGH - 52.0f}},
	            ring[3][2] = {{140.0f, SLOP_PUMP_HIGH - 358.0f}, {152.0f, SLOP_PUMP_HIGH - 384.0f}, {140.0f, SLOP_PUMP_HIGH - 410.0f}};
	Slop_Lathe(foot, body, 3, 10, false, &iron, home);
	Slop_Lathe(foot, lid, 5, 10, false, &brass, home);
	Slop_Lathe(foot, ring, 3, 10, false, &brass, home);
}

// Down there everything is lit by what is on the floor, further up by hardly anything.
internal void Slop_HallTint(enum SlopHallName name, s32 first)
{
	const struct SlopHallPlan *plan = &s_slopHallPlan[name];
	struct SlopTrack *t = SlopCup_Track();
	for (s32 i = first; i < t->vertCount; i++)
	{
		const float up = Slop_Step(plan->floor, 1500.0f, t->pos[i].y);
		const struct SlopRgb c = Slop_Mix(plan->low, plan->high, up), patch = Slop_Patchy(t->pos[i], 0.7f);
		t->tint[i] = Slop_Rgb(c.r * patch.r, c.g * patch.g, c.b * patch.b);
	}
}

// The rock all round.
internal void Slop_HallRock(enum SlopHallName name)
{
	enum
	{
		RINGS = 5
	};
	const struct SlopHallPlan *plan = &s_slopHallPlan[name];
	const float high = plan->top - plan->floor;
	const float ring[RINGS][2] = {{plan->top, 480.0f},
	                              {plan->floor + 0.787f * high, -30.0f},
	                              {plan->floor + 0.525f * high, -150.0f},
	                              {plan->floor + 0.262f * high, 0.0f},
	                              {plan->floor - 90.0f, 130.0f}};
	const s32 count = Slop_HallWalls(plan), bend = plan->outs;
	for (s32 i = 0; i + 1 < count; i++)
	{
		if (i == bend + 1)
		{
			continue; // where the road leaves
		}
		const struct SlopHallCorner *a = &s_slopHall[name][i], *b = &s_slopHall[name][i + 1];
		const b32 pipes = plan->works && ((i % 5) == 2);
		struct SlopV3 p[3 * RINGS];
		for (s32 k = 0; k < RINGS; k++)
		{
			for (s32 c = 0; c < 3; c++)
			{
				const float f = (float)c * 0.5f, give = Slop_Lerp(a->give, b->give, f);
				struct SlopV3 at = Slop_Add(Slop_LerpV3(a->pos, b->pos, f), Slop_Mul(Slop_Unit(Slop_LerpV3(a->in, b->in, f)), ring[k][1] * give));
				at.y = ring[k][0];
				p[k * 3 + c] = Slop_Add(at, Slop_Wander(at, ((k > 0) && (k < RINGS - 1)) ? 190.0f * give : 0.0f, 961));
			}
		}
		const struct SlopV3 middle = Slop_LerpV3(a->pos, b->pos, 0.5f);
		struct SlopMaterial rock = Slop_Material(pipes ? SLOP_TEX_PLUMBING : SLOP_TEX_SEA_ROCK, 2, 2, 1.0f);
		rock.flags = SLOP_BLOCK_DOUBLE_SIDED;
		rock.sort = 2;
		const s32 first = SlopCup_Track()->vertCount, home = Slop_DepthAt(middle.x, middle.z).segment;
		Slop_Sheet(p, 3, RINGS, &rock, home);
		if (pipes)
		{
			// Where her pipes end and the rock goes on, the thickest of them goes up.
			const struct SlopMaterial copper = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
			for (s32 c = 0; c < 3; c += 2)
			{
				struct SlopV3 line[RINGS];
				float thick[RINGS];
				for (s32 k = 0; k < RINGS; k++)
				{
					line[k] = Slop_Add(p[k * 3 + c], Slop_Mul((c == 0) ? a->in : b->in, 50.0f));
					thick[k] = 190.0f;
				}
				Slop_Tube(line, thick, RINGS, 1.0f, &copper, home);
				const struct SlopV3 way = Slop_Unit(Slop_Sub(line[3], line[2]));
				const struct SlopV3 collar[3] = {Slop_Sub(line[2], Slop_Mul(way, 90.0f)), line[2], Slop_Add(line[2], Slop_Mul(way, 90.0f))};
				const float wide[3] = {226.0f, 236.0f, 226.0f};
				Slop_Tube(collar, wide, 3, 1.0f, &brass, home);
			}
		}
		Slop_HallTint(name, first);
	}
}

// Its floor, or its roof: a net over all of it, drawn in to the walls at its edge.
internal void Slop_HallLevel(enum SlopHallName name, b32 roof)
{
	const struct SlopHallPlan *plan = &s_slopHallPlan[name];
	const float step = SLOP_HALL_STEP;
	const s32 wide = plan->wide, deep = plan->deep;
	u16 index[SLOP_HALL_NET];
	float in[SLOP_HALL_NET];
	const s32 first = SlopCup_Track()->vertCount;
	for (s32 z = 0; z < deep; z++)
	{
		for (s32 x = 0; x < wide; x++)
		{
			struct SlopV3 pos = {plan->startX + step * (float)x, 0.0f, plan->startZ + step * (float)z}, wall, way;
			float give;
			const float inside = Slop_InHall(name, pos.x, pos.z, &wall, &way, &give);
			in[z * wide + x] = inside;
			const float edge = (roof ? 480.0f : 130.0f) * give - 60.0f;
			if (inside < edge)
			{
				pos = Slop_Add(wall, Slop_Mul(way, edge));
			}
			const float open = Slop_Step(300.0f, 2300.0f, inside);
			pos.y = roof ? (plan->top - 20.0f + open * (260.0f + 520.0f * (Slop_Hash(x, z, 963) - 0.45f))) : plan->floor;
			const float tone = (roof || plan->works) ? 1.0f : (0.62f + 0.62f * Slop_Noise(pos.x / 900.0f + 40.0f, pos.z / 900.0f + 40.0f, 64, 64, 967));
			index[z * wide + x] = (u16)SlopCup_AddVertex(pos, Slop_Rgb(tone, tone, tone));
		}
	}
	if (roof)
	{
		Slop_HallTint(name, first);
	}
	for (s32 z = 0; z + 2 < deep; z += 2)
	{
		for (s32 x = 0; x + 2 < wide; x += 2)
		{
			float most = -1e9f;
			for (s32 k = 0; k < 9; k++)
			{
				most = SLOP_MAX(most, in[(z + k / 3) * wide + x + k % 3]);
			}
			if (most < 0.0f)
			{
				continue;
			}
			// Looking along +z, +x is on the left.
			local_persist const u8 at[9][2] = {{2, 2}, {2, 0}, {0, 2}, {0, 0}, {2, 1}, {1, 2}, {1, 1}, {1, 0}, {0, 1}};
			u16 v[9];
			void *tex[4];
			for (s32 k = 0; k < 9; k++)
			{
				v[k] = index[(z + at[k][0]) * wide + x + at[k][1]];
			}
			const s32 segment = Slop_DepthAt(plan->startX + step * (float)(x + 1), plan->startZ + step * (float)(z + 1)).segment;
			if (!roof && plan->works)
			{
				Slop_PourSheet(v, 2, SLOP_TEX_ACID, SLOP_LIQUID_ACID, SLOP_POUR_CATCHES, segment, SLOP_BLOCK_GLOW, 3);
				continue;
			}
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_Texture(roof ? SLOP_TEX_SEA_ROCK : SLOP_TEX_EMBER_ROOF, 2, 2, f & 1, f >> 1);
			}
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, segment, roof ? SLOP_BLOCK_DOUBLE_SIDED : SLOP_BLOCK_GLOW);
			b->sort = 3;
			if (!roof)
			{
				SlopCup_AddCatcher(v, segment);
			}
		}
	}
}

// The wall round the opening of a tunnel, from the floor of the hall to its roof.
internal void Slop_Portal(enum SlopHallName name, s32 row)
{
	enum
	{
		ROAD = SLOP_MAIN_WIDTH * 2 + 1,
		ROUND = ROAD + 2 * SLOP_SIDE_POINTS - 1 + 1,
		HALF = ROUND / 2 + 1
	};
	const struct SlopHallPlan *plan = &s_slopHallPlan[name];
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const struct SlopRow *at = &r->row[row];
	const struct SlopV3 right = Slop_Flatten(at->right), *pos = SlopCup_Track()->pos;
	struct SlopV3 in[ROUND], p[3 * ROUND];
	float angle[ROUND];
	s32 n = 0;
	for (s32 k = 0; k < SLOP_SIDE_POINTS; k++)
	{
		in[n++] = Slop_Rim(row, 0, k);
	}
	for (s32 k = SLOP_SIDE_POINTS - 2; k >= 0; k--)
	{
		in[n++] = Slop_Rim(row, 1, k);
	}
	for (s32 c = ROAD - 1; c >= 0; c--)
	{
		in[n++] = pos[Slop_RowVertex(r, row, SLOP_SIDE_POINTS + c)];
	}
	in[n++] = in[0];
	const float middle = at->center.y + 0.9f * at->half;
	for (s32 i = 0; i < ROUND; i++)
	{
		// Straight out from the middle, as far as that wall goes.
		const float x = Slop_Dot(Slop_Sub(in[i], at->center), right), y = in[i].y - middle;
		const float wide = plan->half / SLOP_MAX(fabsf(x), 1.0f),
		            high = ((y > 0.0f) ? (plan->top - middle) : (middle - plan->floor + 90.0f)) / SLOP_MAX(fabsf(y), 1.0f);
		const float far = SLOP_MIN(wide, high);
		angle[i] = atan2f(y, x);
		p[2 * ROUND + i] = Slop_Add(at->center, Slop_Mul(right, x * far));
		p[2 * ROUND + i].y = middle + y * far;
		p[i] = in[i];
	}
	for (s32 k = 0; k < 4; k++)
	{
		// Its corners.
		const float x = (k & 1) ? plan->half : -plan->half, y = (k & 2) ? plan->top : (plan->floor - 90.0f);
		s32 best = 0;
		for (s32 i = 1; i < ROUND - 1; i++)
		{
			best = (fabsf(angle[i] - atan2f(y - middle, x)) < fabsf(angle[best] - atan2f(y - middle, x))) ? i : best;
		}
		p[2 * ROUND + best] = Slop_Add(at->center, Slop_Mul(right, x));
		p[2 * ROUND + best].y = y;
	}
	p[3 * ROUND - 1] = p[2 * ROUND];
	for (s32 i = 0; i < ROUND; i++)
	{
		p[ROUND + i] = Slop_LerpV3(p[i], p[2 * ROUND + i], 0.36f);
	}
	struct SlopMaterial plate = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f);
	plate.flags = SLOP_BLOCK_DOUBLE_SIDED;
	plate.sort = 1;
	const s32 first = SlopCup_Track()->vertCount;
	// Round the way through, and below the road: nothing to bump into there, or a kart would catch on the edge.
	for (s32 half = 0; half < 2; half++)
	{
		struct SlopV3 part[3 * HALF];
		for (s32 i = 0; i < 3 * HALF; i++)
		{
			part[i] = p[(i / HALF) * ROUND + (i % HALF) + half * (HALF - 1)];
		}
		plate.quadFlags = half ? 0 : QUADBLOCK_FLAG_COLLISION_SURFACE;
		Slop_Sheet(part, HALF, 3, &plate, row / 2);
	}
	Slop_HallTint(name, first);
}

internal void Slop_HallShell(enum SlopHallName name)
{
	Slop_HallLevel(name, false);
	Slop_HallLevel(name, true);
	Slop_HallRock(name);
	Slop_Portal(name, Slop_PortalRow(s_slopHallPlan[name].from, false));
	Slop_Portal(name, Slop_PortalRow(s_slopHallPlan[name].to, true));
}

// The open end of a pipe that looks that way, with a flange round it. It is dark in there.
internal void Slop_PipeMouth(struct SlopV3 c, struct SlopV3 way, float radius, s32 segment)
{
	enum
	{
		RINGS = 5
	};
	local_persist const float ring[RINGS][3] = {
	    {1.24f, 14.0f, 1.0f}, {0.94f, 14.0f, 1.0f}, {0.90f, 10.0f, 0.10f}, {0.86f, -30.0f, 0.02f}, {0.0f, -60.0f, 0.0f}};
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	const struct SlopV3 x = Slop_Unit(Slop_Cross((fabsf(way.y) > 0.8f) ? Slop_V3(1.0f, 0.0f, 0.0f) : s_slopUp, way)), y = Slop_Cross(way, x);
	struct SlopV3 p[RINGS * 9];
	for (s32 i = 0; i < RINGS * 9; i++)
	{
		const float a = (float)(i % 9) * -0.7853982f, *r = ring[i / 9];
		p[i] = Slop_Add(Slop_Add(c, Slop_Mul(way, r[1])), Slop_Add(Slop_Mul(x, radius * r[0] * cosf(a)), Slop_Mul(y, radius * r[0] * sinf(a))));
	}
	const s32 first = SlopCup_Track()->vertCount;
	Slop_Sheet(p, 9, RINGS, &brass, segment);
	for (s32 i = 0; i < RINGS * 9; i++)
	{
		SlopCup_Track()->tint[first + i] = Slop_Rgb(ring[i / 9][2], ring[i / 9][2], ring[i / 9][2]);
	}
}

// A big pipe out of the slop, open at its other end: from there up, over, and to where it looks.
internal void Slop_OpenPipe(struct SlopV3 foot, float high, struct SlopV3 way, float reach, float radius, s32 segment)
{
	enum
	{
		RINGS = 9
	};
	const struct SlopMaterial pipe = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f);
	struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopV3 line[RINGS];
	float r[RINGS];
	const struct SlopV3 bend = Slop_Add(foot, Slop_V3(0.0f, high, 0.0f)), end = Slop_Add(bend, Slop_Mul(way, reach));
	Slop_Bend(foot, bend, end, radius, radius, radius, RINGS, line, r);
	Slop_Tube(line, r, RINGS, 1.0f, &pipe, segment);
	const struct SlopV3 out = Slop_Unit(Slop_Sub(line[RINGS - 1], line[RINGS - 2]));
	const struct SlopV3 flange[3] = {Slop_Sub(end, Slop_Mul(out, 90.0f)), Slop_Sub(end, Slop_Mul(out, 40.0f)), Slop_Add(end, Slop_Mul(out, 14.0f))};
	const float wide[3] = {radius * 1.02f, radius * 1.24f, radius * 1.24f};
	brass.sort = 5; // from behind, the pipe is in front of it
	Slop_Tube(flange, wide, 3, 1.0f, &brass, segment);
	Slop_PipeMouth(end, out, radius, segment);
}

// Red, with five spokes, for turning something off. It looks that way.
internal void Slop_HandWheel(struct SlopV3 c, struct SlopV3 way, float radius, s32 segment)
{
	enum
	{
		RINGS = 11
	};
	struct SlopMaterial red = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f);
	red.tint = Slop_Rgb(1.75f, 0.42f, 0.34f);
	const struct SlopV3 x = Slop_Unit(Slop_Cross(s_slopUp, way)), y = Slop_Cross(way, x);
	struct SlopV3 rim[RINGS];
	float thick[RINGS];
	for (s32 i = 0; i < RINGS; i++)
	{
		const float a = 6.2831853f * (float)i / (float)(RINGS - 1);
		rim[i] = Slop_Add(c, Slop_Add(Slop_Mul(x, radius * cosf(a)), Slop_Mul(y, radius * sinf(a))));
		thick[i] = radius * 0.13f;
	}
	Slop_Tube(rim, thick, RINGS, 1.0f, &red, segment);
	for (s32 i = 0; i < 5; i++)
	{
		const struct SlopV3 spoke[3] = {c, Slop_LerpV3(c, rim[i * 2], 0.5f), rim[i * 2]};
		const float thin[3] = {radius * 0.11f, radius * 0.08f, radius * 0.07f};
		Slop_Tube(spoke, thin, 3, 1.0f, &red, segment);
	}
	const struct SlopV3 stem[3] = {Slop_Add(c, Slop_Mul(way, 40.0f)), Slop_Sub(c, Slop_Mul(way, 60.0f)), Slop_Sub(c, Slop_Mul(way, 260.0f))};
	const float hub[3] = {radius * 0.20f, radius * 0.17f, radius * 0.15f};
	Slop_Tube(stem, hub, 3, 1.0f, &red, segment);
}

// On a stalk out of the slop, turned towards the road.
internal void Slop_Gauge(float node, float side, float out, float up, float size)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopMaterial face = Slop_Material(SLOP_TEX_GAUGE, 2, 2, 1.25f);
	const struct SlopV3 at = Slop_Beside(node, side, out, up);
	const struct SlopV3 way = Slop_Unit(Slop_Add(Slop_Mul(s.right, -side), Slop_Mul(Slop_Flatten(s.forward), -1.6f)));
	const struct SlopV3 right = Slop_Unit(Slop_Cross(s_slopUp, way)), x = Slop_Mul(right, size), y = {0.0f, size, 0.0f};
	struct SlopV3 foot = Slop_Sub(at, Slop_Mul(way, 40.0f));
	foot.y = SLOP_WORKS_FLOOR - 20.0f;
	const struct SlopV3 neck = Slop_Sub(at, Slop_Mul(way, 40.0f)), stalk[3] = {foot, Slop_LerpV3(foot, neck, 0.5f), neck};
	const float thin[3] = {size * 0.34f, size * 0.22f, size * 0.22f};
	Slop_Tube(stalk, thin, 3, 1.0f, &brass, s.segment);
	const struct SlopV3 can[3] = {Slop_Sub(at, Slop_Mul(way, 90.0f)), Slop_Sub(at, Slop_Mul(way, 80.0f)), at};
	const float wide[3] = {size * 0.2f, size, size * 1.02f};
	Slop_Tube(can, wide, 3, 1.0f, &brass, s.segment);
	face.sort = -3;
	const struct SlopV3 front = Slop_Add(at, Slop_Mul(way, 6.0f));
	Slop_Board(Slop_Add(Slop_Sub(front, x), y), Slop_Add(Slop_Add(front, x), y), Slop_Sub(Slop_Sub(front, x), y), Slop_Sub(Slop_Add(front, x), y), &face,
	           s.segment);
}

// What keeps the works warm hangs from their roof, over the short way.
internal void Slop_HangingBoiler(struct SlopV3 at, s32 segment)
{
	const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopMaterial fire = Slop_Material(SLOP_TEX_LANTERN, 1, 1, 1.7f);
	const float rod[3][2] = {{90.0f, 1500.0f}, {90.0f, 1100.0f}, {110.0f, 760.0f}},
	            top[5][2] = {{100.0f, 800.0f}, {300.0f, 740.0f}, {340.0f, 640.0f}, {340.0f, 560.0f}, {290.0f, 540.0f}},
	            glow[3][2] = {{262.0f, 560.0f}, {270.0f, 360.0f}, {262.0f, 160.0f}},
	            low[7][2] = {{290.0f, 180.0f}, {345.0f, 160.0f}, {345.0f, 90.0f}, {270.0f, 20.0f}, {280.0f, -40.0f}, {150.0f, -130.0f}, {20.0f, -150.0f}};
	fire.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_Lathe(at, rod, 3, 6, false, &iron, segment);
	Slop_Lathe(at, top, 5, 10, false, &brass, segment);
	Slop_Lathe(at, glow, 3, 10, false, &fire, segment);
	Slop_Lathe(at, low, 7, 10, false, &iron, segment);
	for (s32 i = 0; i < 6; i++)
	{
		// Bars in front of the fire.
		const float a = 1.0471976f * (float)i;
		const struct SlopV3 out = {292.0f * cosf(a), 0.0f, 292.0f * sinf(a)};
		const struct SlopV3 bar[3] = {Slop_Add(at, Slop_Add(out, Slop_V3(0.0f, 560.0f, 0.0f))), Slop_Add(at, Slop_Add(out, Slop_V3(0.0f, 360.0f, 0.0f))),
		                              Slop_Add(at, Slop_Add(out, Slop_V3(0.0f, 160.0f, 0.0f)))};
		const float thin[3] = {26.0f, 26.0f, 26.0f};
		Slop_Tube(bar, thin, 3, 1.0f, &iron, segment);
	}
	SlopCup_AddLamp(Slop_Add(at, Slop_V3(0.0f, -260.0f, 0.0f)), Slop_Rgb(2.6f, 1.6f, 0.60f), 3000.0f);
}

// From the floor to the roof.
internal void Slop_WorksPillar(float x, float z, float radius)
{
	struct SlopMaterial rock = Slop_Material(SLOP_TEX_SEA_ROCK, 2, 2, 1.0f);
	const float ring[7][2] = {{radius * 1.90f, SLOP_WORKS_TOP + 200.0f},
	                          {radius * 1.15f, 1500.0f},
	                          {radius * 0.86f, 950.0f},
	                          {radius * 0.80f, 400.0f},
	                          {radius * 0.92f, -150.0f},
	                          {radius * 1.20f, -600.0f},
	                          {radius * 1.75f, SLOP_WORKS_FLOOR - 4.0f}};
	const s32 first = SlopCup_Track()->vertCount;
	Slop_Lathe(Slop_V3(x, 0.0f, z), ring, 7, 10, false, &rock, Slop_DepthAt(x, z).segment);
	Slop_HallTint(SLOP_WORKS, first);
	Slop_Foam(Slop_V3(x, SLOP_WORKS_FLOOR + 4.0f, z), radius * 1.62f, radius * 2.3f, SLOP_TEX_ACID, Slop_DepthAt(x, z).segment);
}

// What an island stands on.
internal void Slop_IsleLeg(enum SlopHallName name, float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	struct SlopMaterial rock = Slop_Material(SLOP_TEX_EMBER_ROCK, 2, 2, 1.0f);
	const float top = s.pos.y - 330.0f, low = s_slopHallPlan[name].floor - (s_slopHallPlan[name].works ? 4.0f : 40.0f),
	            wide = 0.62f * s.half * (0.85f + 0.3f * Slop_Hash((s32)(node * 10.0f), 1, 965));
	const float ring[5][2] = {{wide * 1.15f, top},
	                          {wide * 0.80f, Slop_Lerp(top, low, 0.25f)},
	                          {wide * 0.62f, Slop_Lerp(top, low, 0.55f)},
	                          {wide * 0.80f, Slop_Lerp(top, low, 0.8f)},
	                          {wide * 1.40f, low}};
	const struct SlopV3 foot = {s.pos.x + s.right.x * side * s.half, 0.0f, s.pos.z + s.right.z * side * s.half};
	Slop_Lathe(foot, ring, 5, 8, false, &rock, s.segment);
	if (s_slopHallPlan[name].works)
	{
		// It seethes where it eats into the rock.
		Slop_Foam(Slop_V3(foot.x, low + 8.0f, foot.z), wide * 1.24f, wide * 2.1f, SLOP_TEX_ACID, s.segment);
	}
}

// The end of what a short way runs on, where a piece of it is gone: way is 1 or -1.
internal void Slop_ShortWayEnd(const struct SlopRibbon *r, s32 row, float way)
{
	enum
	{
		MOST = 2 * SLOP_SIDE_POINTS - 1 + 7 + 1
	};
	const b32 pipe = r->row[row].to.left == SLOP_SIDE_CONDUIT;
	struct SlopMaterial edge = Slop_Material(pipe ? SLOP_TEX_BRASS : SLOP_TEX_EMBER_ROCK, 2, 2, 1.0f);
	const struct SlopV3 *pos = SlopCup_Track()->pos;
	struct SlopV3 p[3 * MOST], heart = r->row[row].center;
	const struct SlopV3 out = Slop_Mul(Slop_Flatten(r->row[row].forward), way);
	const s32 round = MOST - 1;
	heart.y -= 220.0f;
	for (s32 i = 0; i < MOST; i++)
	{
		// All round it: the road, the right side down to the middle, and the left one up again.
		const s32 c = i % round, road = r->width * 2 + 1;
		const s32 column = (c < road + SLOP_SIDE_POINTS) ? (SLOP_SIDE_POINTS + c) : (c - road - SLOP_SIDE_POINTS + 1);
		p[i] = pos[Slop_RowVertex(r, row, column)];
		p[MOST + i] = Slop_Add(Slop_LerpV3(p[i], heart, 0.24f), Slop_Mul(out, 10.0f));
		p[2 * MOST + i] = Slop_Sub(heart, Slop_Mul(out, pipe ? 60.0f : -30.0f));
	}
	edge.flags = SLOP_BLOCK_DOUBLE_SIDED;
	const s32 first = SlopCup_Track()->vertCount;
	Slop_Sheet(p, MOST, 3, &edge, r->leaves + (r->joins - r->leaves) * row / r->rows);
	for (s32 i = first + 2 * MOST; pipe && (i < SlopCup_Track()->vertCount); i++)
	{
		SlopCup_Track()->tint[i] = Slop_Rgb(0.0f, 0.0f, 0.0f); // dark in there
	}
}

internal void Slop_Works(void)
{
	const struct SlopRibbon *conduit = &SlopCup_Track()->ribbon[SLOP_CONDUIT_WAY];
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	Slop_HallShell(SLOP_WORKS);
	Slop_ShortWayEnd(conduit, SLOP_CONDUIT_FROM * 2, 1.0f);
	Slop_ShortWayEnd(conduit, SLOP_CONDUIT_TO * 2, -1.0f);

	local_persist const float legs[] = {19.95f, 20.80f, 21.60f, 22.90f, 23.95f, 25.20f, 26.25f, 27.70f,
	                                    29.20f, 30.60f, 31.80f, 33.00f, 34.05f, 35.60f, 36.90f, 38.10f};
	for (s32 i = 0; i < (s32)len(legs); i++)
	{
		Slop_IsleLeg(SLOP_WORKS, legs[i], (i & 1) ? 0.22f : -0.18f);
	}
	local_persist const float pillars[][3] = {
	    {5500.0f, -7300.0f, 520.0f}, {3300.0f, -7050.0f, 330.0f}, {-4150.0f, -7000.0f, 480.0f}, {-2900.0f, -6350.0f, 340.0f}, {-150.0f, -9950.0f, 300.0f}};
	for (s32 i = 0; i < (s32)len(pillars); i++)
	{
		Slop_WorksPillar(pillars[i][0], pillars[i][1], pillars[i][2]);
	}

	Slop_Pump(20.60f, 1.0f);
	Slop_Pump(23.60f, -1.0f);
	Slop_Pump(35.55f, 1.0f);

	// Lanterns on long cords, first on one side of the road, then on the other.
	s32 i = 0;
	for (float t = SLOP_HALL_FROM + 0.75f; t < SLOP_PIPE_FROM - 0.5f; t += 1.02f, i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(t, 0.0f);
		const float side = (i & 1) ? 0.75f : -0.75f;
		const struct SlopV3 at = Slop_At(&s, side * s.half, 640.0f, 0.0f);
		const struct SlopV3 cord[3] = {Slop_Add(at, Slop_V3(0.0f, 80.0f, 0.0f)), Slop_V3(at.x, 1200.0f, at.z), Slop_V3(at.x, SLOP_WORKS_TOP + 60.0f, at.z)};
		const float thin[3] = {9.0f, 9.0f, 9.0f};
		Slop_Tube(cord, thin, 3, 1.0f, &brass, s.segment);
		Slop_SeaLantern(at, 1.5f, Slop_Rgb(2.10f, 1.30f, 0.58f), 2100.0f, s.segment);
		// The slop shines up at them.
		SlopCup_AddLamp(Slop_V3(s.pos.x + s.right.x * (s.half + 520.0f), SLOP_WORKS_FLOOR + 260.0f, s.pos.z + s.right.z * (s.half + 520.0f)),
		                Slop_Rgb(0.42f, 1.55f, 0.62f), 1900.0f);
		SlopCup_AddLamp(Slop_V3(s.pos.x - s.right.x * (s.half + 520.0f), SLOP_WORKS_FLOOR + 260.0f, s.pos.z - s.right.z * (s.half + 520.0f)),
		                Slop_Rgb(0.42f, 1.55f, 0.62f), 1900.0f);
	}
	Slop_HangingBoiler(Slop_V3(2450.0f, 760.0f, -7650.0f), SlopCup_SpotAt(SLOP_LEAP_FROM, 0.0f).segment); // lights the way round the bend

	// Her pipes.
	local_persist const struct
	{
		float node, side, out, high, turn, reach, radius;
	} pipes[] = {
	    {20.05f, 1.0f, 620.0f, 1350.0f, 0.4f, 620.0f, 190.0f},   {21.75f, -1.0f, 720.0f, 1250.0f, -0.7f, 560.0f, 170.0f},
	    {22.90f, 1.0f, 640.0f, 1500.0f, 0.2f, 700.0f, 210.0f},   {24.90f, 1.0f, 660.0f, 1300.0f, 0.8f, 520.0f, 180.0f},
	    {26.35f, -1.0f, 760.0f, 1450.0f, -0.3f, 640.0f, 200.0f}, {33.90f, 1.0f, 640.0f, 1350.0f, 0.5f, 600.0f, 190.0f},
	    {36.60f, 1.0f, 660.0f, 1500.0f, 0.3f, 660.0f, 200.0f},   {38.55f, -1.0f, 700.0f, 1400.0f, -0.6f, 560.0f, 170.0f},
	};
	for (i = 0; i < (s32)len(pipes); i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(pipes[i].node, 0.0f);
		struct SlopV3 foot = Slop_Beside(pipes[i].node, pipes[i].side, pipes[i].out, 0.0f);
		foot.y = SLOP_WORKS_FLOOR - 20.0f;
		const struct SlopV3 in = Slop_Mul(s.right, -pipes[i].side);
		const struct SlopV3 way = Slop_Unit(Slop_Add(Slop_Mul(in, 0.35f), Slop_Mul(Slop_Flatten(s.forward), (i & 1) ? -1.0f : 1.0f)));
		Slop_OpenPipe(foot, pipes[i].high, Slop_Unit(Slop_Add(way, Slop_V3(0.0f, pipes[i].turn * 0.4f, 0.0f))), pipes[i].reach, pipes[i].radius, s.segment);
		if ((i % 3) == 0)
		{
			Slop_HandWheel(Slop_Add(Slop_Add(foot, Slop_V3(0.0f, pipes[i].high * 0.62f, 0.0f)), Slop_Mul(in, pipes[i].radius + 190.0f)), in, 150.0f, s.segment);
		}
	}
	Slop_Gauge(21.10f, 1.0f, 330.0f, 260.0f, 130.0f);
	Slop_Gauge(24.20f, -1.0f, 300.0f, 330.0f, 150.0f);
	Slop_Gauge(26.60f, 1.0f, 330.0f, 260.0f, 140.0f);
	Slop_Gauge(37.60f, 1.0f, 320.0f, 330.0f, 150.0f);
}

// ------------------------------------------------------------------ the cavern

#define SLOP_BELLY_X    4100.0f
#define SLOP_BELLY_Z    7750.0f
#define SLOP_BELLY_LOW  1010.0f
#define SLOP_BELLY_WIDE 1650.0f

// What hangs down from the roof there, still hot, on its own legs.
internal void Slop_Belly(void)
{
	struct SlopMaterial hot = Slop_Material(SLOP_TEX_EMBER_ROOF, 2, 2, 1.55f);
	const struct SlopV3 heart = {SLOP_BELLY_X, 0.0f, SLOP_BELLY_Z};
	const float ring[9][2] = {{SLOP_BELLY_WIDE * 1.02f, SLOP_CAVERN_TOP + 360.0f},
	                          {SLOP_BELLY_WIDE * 1.05f, 2050.0f},
	                          {SLOP_BELLY_WIDE, 1800.0f},
	                          {SLOP_BELLY_WIDE * 0.90f, 1540.0f},
	                          {SLOP_BELLY_WIDE * 0.74f, 1310.0f},
	                          {SLOP_BELLY_WIDE * 0.54f, 1140.0f},
	                          {SLOP_BELLY_WIDE * 0.34f, 1050.0f},
	                          {SLOP_BELLY_WIDE * 0.16f, 1015.0f},
	                          {0.0f, SLOP_BELLY_LOW}};
	const s32 home = SlopCup_SpotAt(SLOP_ON_SIDE_ROAD(SLOP_BRIDGE_WAY, 0.5f), 0.0f).segment, first = SlopCup_Track()->vertCount;
	hot.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_Lathe(heart, ring, 9, 16, false, &hot, home);
	for (s32 i = first; i < SlopCup_Track()->vertCount; i++)
	{
		// Not all of it is as hot.
		const struct SlopV3 p = SlopCup_Track()->pos[i];
		const float tone = 0.55f + 0.75f * Slop_Noise(p.x / 620.0f + 40.0f, p.z / 620.0f + p.y / 500.0f + 40.0f, 64, 64, 969);
		SlopCup_Track()->tint[i] = Slop_Rgb(1.5f * tone, 1.35f * tone, 1.2f * tone);
	}
	// Out from its side, over, and down into what is under everything there: two of them on
	// either side of the short way, twice.
	local_persist const s16 leg[][3] = {{5650, 9010, 190}, {3500, 7560, 200}, {4550, 9230, 200}, {4750, 7180, 190}, {2950, 6900, 230}, {5250, 6500, 210}};
	const struct SlopMaterial rock = Slop_Material(SLOP_TEX_EMBER_ROCK, 2, 2, 1.0f);
	for (s32 i = 0; i < (s32)len(leg); i++)
	{
		enum
		{
			RINGS = 9
		};
		const struct SlopV3 foot = {(float)leg[i][0], SLOP_CAVERN_FLOOR - 40.0f, (float)leg[i][1]};
		const struct SlopV3 out = Slop_Unit(Slop_V3(foot.x - heart.x, 0.0f, foot.z - heart.z));
		const struct SlopV3 top = Slop_V3(heart.x + out.x * 620.0f, 1420.0f, heart.z + out.z * 620.0f),
		                    knee = Slop_Add(foot, Slop_V3(out.x * 260.0f, 1500.0f, out.z * 260.0f));
		struct SlopV3 line[RINGS];
		float radius[RINGS];
		const float thick = (float)leg[i][2];
		Slop_Bend(top, knee, foot, thick * 2.3f, thick * 0.92f, thick * 1.7f, RINGS, line, radius);
		const s32 from = SlopCup_Track()->vertCount;
		Slop_Tube(line, radius, RINGS, 1.0f, &rock, SlopCup_SpotAt(SLOP_ON_SIDE_ROAD(SLOP_BRIDGE_WAY, (i & 2) ? 0.62f : 0.28f), 0.0f).segment);
		for (s32 k = from; k < SlopCup_Track()->vertCount; k++)
		{
			const float warm = Slop_Step(500.0f, 1350.0f, SlopCup_Track()->pos[k].y);
			SlopCup_Track()->tint[k] = Slop_Mix(Slop_Rgb(1.0f, 0.80f, 0.74f), Slop_Rgb(1.7f, 0.95f, 0.62f), warm);
		}
	}
	SlopCup_AddLamp(Slop_V3(heart.x, SLOP_BELLY_LOW - 160.0f, heart.z), Slop_Rgb(1.9f, 0.78f, 0.36f), 2900.0f);
}

// Taller than anybody down there, and lit from inside.
internal void Slop_Toadstool(struct SlopV3 foot, float size, struct SlopRgb color, s32 seed, s32 segment)
{
	struct SlopMaterial skin = Slop_Material(SLOP_TEX_SEA_SAND_A, 2, 2, 1.0f), gills = Slop_Material(SLOP_TEX_LANTERN, 2, 2, 1.0f);
	const float lean = (Slop_Hash(seed, 1, 971) - 0.5f) * 260.0f * size, other = (Slop_Hash(seed, 2, 971) - 0.5f) * 260.0f * size, high = 1000.0f * size;
	const struct SlopV3 top = Slop_Add(foot, Slop_V3(lean, high, other));
	struct SlopV3 line[7];
	float radius[7];
	skin.tint = Slop_Scale(color, 0.9f);
	gills.tint = Slop_Scale(color, 1.5f);
	gills.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_Bend(foot, Slop_Add(foot, Slop_V3(-lean * 0.4f, high * 0.55f, -other * 0.4f)), top, 150.0f * size, 84.0f * size, 96.0f * size, 7, line, radius);
	Slop_Tube(line, radius, 7, 1.0f, &skin, segment);
	const float cap[7][2] = {{0.0f, 250.0f * size},          {170.0f * size, 232.0f * size}, {330.0f * size, 160.0f * size}, {430.0f * size, 40.0f * size},
	                         {452.0f * size, -50.0f * size}, {440.0f * size, -84.0f * size}, {400.0f * size, -74.0f * size}},
	            under[3][2] = {{402.0f * size, -72.0f * size}, {240.0f * size, -26.0f * size}, {80.0f * size, -10.0f * size}};
	skin.tint = Slop_Scale(color, 1.5f);
	Slop_Lathe(top, cap, 7, 10, false, &skin, segment);
	Slop_Lathe(top, under, 3, 10, false, &gills, segment);
	SlopCup_AddLamp(Slop_Sub(top, Slop_V3(0.0f, 260.0f * size, 0.0f)), Slop_Scale(color, 1.5f), 1500.0f * size);
}

internal void Slop_Cavern(void)
{
	const struct SlopRibbon *bridge = &SlopCup_Track()->ribbon[SLOP_BRIDGE_WAY];
	Slop_HallShell(SLOP_CAVERN);
	Slop_ShortWayEnd(bridge, SLOP_BRIDGE_FROM * 2, 1.0f);
	Slop_ShortWayEnd(bridge, SLOP_BRIDGE_TO * 2, -1.0f);
	Slop_Belly();

	local_persist const float legs[] = {3.52f, 4.25f, 4.90f, 5.55f, 6.20f, 6.85f, 7.50f, 8.00f};
	for (s32 i = 0; i < (s32)len(legs); i++)
	{
		Slop_IsleLeg(SLOP_CAVERN, legs[i], (i & 1) ? 0.22f : -0.18f);
	}
	Slop_HangingBoiler(Slop_V3(2350.0f, 1000.0f, 9750.0f), SlopCup_SpotAt(4.4f, 0.0f).segment);
	Slop_HangingBoiler(Slop_V3(6500.0f, 1050.0f, 9750.0f), SlopCup_SpotAt(6.4f, 0.0f).segment);
	Slop_HangingBoiler(Slop_V3(5100.0f, 1000.0f, 6050.0f), SlopCup_SpotAt(8.0f, 0.0f).segment);

	const struct SlopRgb pink = {1.15f, 0.42f, 1.10f}, violet = {0.72f, 0.46f, 1.45f}, green = {0.52f, 1.30f, 0.62f};
	local_persist const struct
	{
		s16 x, z;
		float size;
		u8 color;
		float node;
	} stools[] = {
	    {1500, 6420, 1.25f, 0, 3.6f}, {2500, 6750, 1.60f, 1, 3.8f}, {3700, 5950, 1.45f, 0, 8.0f}, {4000, 7960, 1.50f, 2, 4.4f}, {1600, 9300, 1.05f, 1, 3.6f},
	};
	for (s32 i = 0; i < (s32)len(stools); i++)
	{
		const struct SlopRgb color = (stools[i].color == 0) ? pink : ((stools[i].color == 1) ? violet : green);
		Slop_Toadstool(Slop_V3((float)stools[i].x, SLOP_CAVERN_FLOOR - 30.0f, (float)stools[i].z), stools[i].size, color, i,
		               SlopCup_SpotAt(stools[i].node, 0.0f).segment);
	}
	for (s32 i = 0; i < 26; i++)
	{
		// Teeth, up from the floor and down from the roof.
		const float x = 1000.0f + 6600.0f * Slop_Hash(i, 1, 973), z = 5700.0f + 4900.0f * Slop_Hash(i, 2, 973);
		struct SlopV3 wall, in;
		float give;
		if (Slop_InHall(SLOP_CAVERN, x, z, &wall, &in, &give) < 380.0f)
		{
			continue;
		}
		const struct SlopV3 at = {x, 0.0f, z};
		const s32 home = Slop_DepthAt(x, z).segment;
		const float size = 0.7f + 0.6f * Slop_Hash(i, 3, 973);
		if (Slop_RoomAround(at, false) > 260.0f)
		{
			Slop_Spike(Slop_V3(x, SLOP_CAVERN_FLOOR - 20.0f, z), 780.0f * size, 190.0f * size, SLOP_TEX_EMBER_ROCK, i + 80, home);
		}
		if (hypotf(x - SLOP_BELLY_X, z - SLOP_BELLY_Z) > SLOP_BELLY_WIDE * 1.15f)
		{
			Slop_Spike(Slop_V3(x, SLOP_CAVERN_TOP + 260.0f, z), -900.0f * size, 210.0f * size, SLOP_TEX_SEA_ROCK, i + 120, home);
		}
	}
	for (s32 i = 2; i < Slop_HallWalls(&s_slopHallPlan[SLOP_CAVERN]); i++)
	{
		// And whatever glows back there.
		const struct SlopHallCorner *c = &s_slopHall[SLOP_CAVERN][i];
		const struct SlopRgb color = ((i % 3) == 0) ? green : (((i % 3) == 1) ? pink : violet);
		SlopCup_AddLamp(Slop_Add(c->pos, Slop_Add(Slop_Mul(c->in, 420.0f), Slop_V3(0.0f, 500.0f, 0.0f))), Slop_Scale(color, 1.7f), 2300.0f);
	}
	for (s32 i = 0; i < 4; i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(SLOP_ON_SIDE_ROAD(SLOP_BRIDGE_WAY, 0.16f + 0.22f * (float)i), 0.0f);
		// And under what hangs over the short way.
		SlopCup_AddLamp(Slop_At(&s, 0.0f, 520.0f, 0.0f), Slop_Rgb(1.05f, 0.56f, 0.38f), 1400.0f);
	}
	local_persist const float lamps[] = {4.15f, 4.70f, 5.25f, 5.85f, 6.55f};
	for (s32 i = 0; i < (s32)len(lamps); i++)
	{
		Slop_SeaLamp(lamps[i], 1.0f, 10.0f, 620.0f);
	}
	for (s32 i = 0; i < 9; i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(3.65f + 0.55f * (float)i, 0.0f);
		// All that heat, from the middle.
		SlopCup_AddLamp(Slop_At(&s, -0.5f * s.half, 760.0f, 0.0f), Slop_Rgb(0.95f, 0.47f, 0.36f), 1900.0f);
		// The floor shines up at them.
		SlopCup_AddLamp(Slop_V3(s.pos.x - s.right.x * (s.half + 420.0f), SLOP_CAVERN_FLOOR + 240.0f, s.pos.z - s.right.z * (s.half + 420.0f)),
		                Slop_Rgb(1.9f, 0.66f, 0.22f), 1700.0f);
	}
}

// ------------------------------------------------------------------ everything

internal void Slop_SeaScenery(void)
{
	Slop_PlanHall(SLOP_CAVERN);
	Slop_PlanHall(SLOP_WORKS);
	Slop_SeaFloor();
	Slop_Foundations();
	Slop_PipeLegs();
	Slop_SeaGarden();
	Slop_StartCave();
	Slop_GlassRibs();
	Slop_MoonPool();
	Slop_OlgasRock();
	Slop_Works();
	Slop_Cavern();
	Slop_SawRings();
	Slop_GapEdge(17.52f);
	Slop_GapEdge(54.27f);
	Slop_GapEdge(57.57f);
	Slop_Leak(57.785f);

	Slop_SeaGate(SLOP_CAVERN_FROM - 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_DOME_FROM + 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_TUBE_FROM + 0.08f, 1, SLOP_TEX_NEON);
	Slop_SeaGate(SLOP_HALL_FROM - 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_PIPE_FROM + 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_PIPE_TO - 0.08f, 1, SLOP_TEX_NEON);

	// ---- signs
	struct SlopSpot s = SlopCup_SpotAt(2.45f, 0.0f);
	Slop_SignOver(&s, 0.0f, 860.0f, 430.0f, 16.0f, SLOP_TEX_SIGN_OLGA, false);
	s = SlopCup_SpotAt(57.42f, 0.0f);
	Slop_SignPost(&s, -s.half - 20.0f, -s.half + 90.0f, 470.0f, 230.0f, -0.40f, SLOP_TEX_SIGN_LEAKS);
	s = SlopCup_SpotAt(9.35f, 0.0f);
	Slop_SignOver(&s, 0.0f, 800.0f, 340.0f, -12.0f, SLOP_TEX_SIGN_ARMS, false);
	s = SlopCup_SpotAt(14.10f, 0.0f);
	Slop_SignPost(&s, s.half + 10.0f, s.half - 110.0f, 470.0f, 220.0f, 0.40f, SLOP_TEX_SIGN_FAN);
	s = SlopCup_SpotAt(18.10f, 0.0f);
	Slop_SignOver(&s, 0.0f, 640.0f, 260.0f, 10.0f, SLOP_TEX_SIGN_KNOCK, false);
	s = SlopCup_SpotAt(40.75f, 0.0f);
	Slop_SignOver(&s, 0.0f, 900.0f, 320.0f, 12.0f, SLOP_TEX_SIGN_TIPS, false);
	s = SlopCup_SpotAt(23.50f, 0.0f);
	Slop_SignPost(&s, -s.half - 60.0f, -s.half + 40.0f, 430.0f, 210.0f, -0.40f, SLOP_TEX_SIGN_GAP);
	s = SlopCup_SpotAt(37.85f, 0.0f);
	Slop_SignPost(&s, -s.half - 60.0f, -s.half + 40.0f, 430.0f, 210.0f, -0.40f, SLOP_TEX_SIGN_VALVE);

	// ---- boosts
	Slop_BoostPads(7.93f, 1);
	Slop_BoostPads(18.86f, 1);
	Slop_BoostPads(21.87f, 1);
	// A pad gives a second of fire. These lie more than that from the edge: it has gone out by
	// then, except for whoever brought some of their own along. They can make it across the bend.
	Slop_BoostPads(24.95f, 1);
	Slop_BoostPads(34.43f, 1);
	Slop_BoostPads(36.60f, 1);
	Slop_BoostPads(38.90f, 2);
	Slop_BoostPad(41.60f, 0.0f, 2);
	Slop_BoostPad(44.10f, 0.0f, 2);
	Slop_BoostPad(46.90f, 0.0f, 2);
	Slop_BoostPad(49.60f, 0.0f, 2);
	Slop_BoostPad(52.20f, 0.0f, 2);
	Slop_BoostPads(55.96f, 2);
	Slop_SortFlat();
}

// ------------------------------------------------------------------ the light

// What gets down here is blue, and comes from straight above.
global_variable const struct SlopDaylight s_slopSeaLight = {
    .below = {0.08f, 0.24f, 0.34f},
    .horizon = {0.14f, 0.42f, 0.58f},
    .zenith = {0.24f, 0.62f, 0.80f},
    .close = {0.30f, 0.37f, 0.45f},
    .away = {0.34f, 0.49f, 0.58f},
    .sun = {0.40f, 0.66f, 0.72f},
    .azimuth = 110.0f,
    .elevation = 74.0f,
    .sky = {{0.03f, 0.12f, 0.20f},
            {0.05f, 0.24f, 0.36f},
            {0.05f, 0.28f, 0.42f},
            {0.05f, 0.31f, 0.47f},
            {0.07f, 0.38f, 0.55f},
            {0.12f, 0.50f, 0.66f},
            {0.26f, 0.70f, 0.80f}},
    .cloud = {0.10f, 0.42f, 0.56f},
    .clouds = 0.22f,
    .hillLit = {0.05f, 0.20f, 0.30f},
    .hillDark = {0.03f, 0.14f, 0.23f},
    .top = {0.10f, 0.42f, 0.58f},
    .middle = {0.05f, 0.29f, 0.44f},
    .low = {0.05f, 0.24f, 0.36f},
    .ground = {0.03f, 0.12f, 0.20f},
};

// Stops along the lap worth looking at.
global_variable const float s_slopSeaShow[] = {0.6f, 6.0f, 10.4f, 17.2f, 23.0f, 31.2f, 44.0f, 50.0f};

#endif
