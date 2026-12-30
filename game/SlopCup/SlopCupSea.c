#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 4, "Olga's Plumbing": a pumping station at the bottom of the sea,
// where it goes and what stands around it. The lap goes through caves, a glass dome,
// a flooded hall, and up round Olga herself in one of her pipes. Those who live there
// are in SlopCupSeaCast.c.

#if defined(CTR_NATIVE)

#define SLOP_SEA_BED             -950.0f
#define SLOP_SEA_LAP             59.0f // so many nodes
#define SLOP_BOILER_FROM         3.60f
#define SLOP_DOME_FROM           8.42f
#define SLOP_POOL_NODE           11.75f // with a hole in its floor
#define SLOP_TUBE_FROM           14.45f
#define SLOP_HALL_FROM           19.05f
#define SLOP_CAVE_FROM           29.75f
#define SLOP_PIPE_FROM           39.45f
#define SLOP_PIPE_TO             56.15f
#define SLOP_HOME_FROM           56.55f

// She sits in the middle of the big bend.
#define SLOP_OLGA_X              -2900.0f // right behind the dome, for whoever looks up from its pool
#define SLOP_OLGA_Z              -4100.0f
#define SLOP_OLGA_Y              -430.0f // on a rock

// ------------------------------------------------------------------ the lap

// As on a map: east to the right. (In the game x runs the other way.)
#define PLACE(east, north, half) {-(east), north, half}

global_variable const struct SlopPlace s_slopSeaLap[] = {
    PLACE(4980, 9630, 1000),
    PLACE(3400, 9300, 1140),
    PLACE(1720, 8720, 1120),
    PLACE(20, 8110, 850),
    PLACE(-1730, 8160, 800), // start line
    PLACE(-3200, 8920, 880),
    PLACE(-4680, 8810, 880),
    PLACE(-5590, 7690, 800),
    PLACE(-5550, 6060, 660),
    PLACE(-5160, 4380, 760), // the hot cave, into the
                             // dome
    PLACE(-4360, 2860, 1080),
    PLACE(-3120, 1570, 1700),
    PLACE(-1790, 300, 1850),
    PLACE(-510, -850, 1300),
    PLACE(440, -1970, 900), // round the pool
    PLACE(560, -3290, 540),
    PLACE(-270, -4370, 490),
    PLACE(-1720, -4600, 480),
    PLACE(-3180, -4380, 480),
    PLACE(-4590, -4280, 650), // on the sea bed
    PLACE(-6110, -4440, 650),
    PLACE(-7390, -5340, 650),
    PLACE(-8030, -6770, 650),
    PLACE(-7940, -8400, 690),
    PLACE(-6920, -9630, 720), // the flooded hall
    PLACE(-5430, -10110, 700),
    PLACE(-4030, -10170, 680),
    PLACE(-2780, -9890, 680),
    PLACE(-1740, -9040, 660),
    PLACE(-780, -8080, 650),
    PLACE(0, -6960, 680),
    PLACE(1080, -6250, 680),
    PLACE(2370, -6550, 680),
    PLACE(3370, -7740, 700), // the machine cave
    PLACE(4240, -8970, 740),
    PLACE(5410, -9210, 760),
    PLACE(6430, -8540, 740),
    PLACE(6740, -7210, 690),
    PLACE(6280, -5770, 660),
    PLACE(5790, -4460, 640),
    PLACE(5380, -3240, 500),
    PLACE(5000, -2040, 500),
    PLACE(4920, -810, 500),
    PLACE(5290, 310, 500), // the pipe
    PLACE(6330, 860, 500),
    PLACE(7500, 360, 500),
    PLACE(8020, -880, 500),
    PLACE(7500, -2130, 500),
    PLACE(6260, -2650, 500), // round Olga
    PLACE(5020, -2140, 500),
    PLACE(4500, -840, 500),
    PLACE(4730, 600, 500),
    PLACE(5640, 1670, 500),
    PLACE(6910, 2170, 500),
    PLACE(7860, 3240, 500),
    PLACE(7810, 4860, 510),
    PLACE(7420, 6490, 580),
    PLACE(6960, 7970, 780),
    PLACE(6240, 9150, 940), // and home
};

#undef PLACE

global_variable const struct SlopHeight s_slopSeaHeights[] = {
    {1.00f, 300, 0.00f},   {2.60f, 300, 0.00f},   {3.60f, 330, 0.05f},    {4.30f, 430, 0.12f},   {4.62f, 560, 0.30f},    {4.62f, 430, -0.16f},
    {5.60f, 330, -0.02f},  {7.00f, 350, 0.05f},   {7.75f, 410, 0.12f},    {8.15f, 560, 0.35f},   {8.42f, 340, -0.24f},   {9.60f, 120, -0.02f},
    {13.90f, 120, 0.00f},  {14.45f, 70, -0.09f},  {15.80f, -330, -0.08f}, {17.00f, -390, 0.02f}, {18.30f, -150, 0.13f},  {19.05f, 150, 0.36f},
    {19.36f, 40, -0.08f},  {20.20f, 110, 0.12f},  {20.80f, 190, 0.00f},   {21.50f, 110, 0.02f},  {22.05f, 180, 0.18f},   {22.40f, 310, 0.35f},
    {22.60f, 235, -0.12f}, {23.50f, 170, 0.08f},  {24.40f, 310, 0.02f},   {25.20f, 230, 0.02f},  {25.80f, 300, 0.18f},   {26.15f, 430, 0.35f},
    {26.45f, 330, -0.10f}, {27.30f, 300, 0.06f},  {28.40f, 380, 0.10f},   {28.75f, 440, 0.20f},  {29.05f, 555, 0.35f},   {29.37f, 450, -0.10f},
    {29.75f, 420, -0.04f}, {30.60f, 420, 0.06f},  {31.30f, 520, 0.18f},   {31.62f, 630, 0.32f},  {31.62f, 500, -0.18f},  {32.80f, 320, -0.08f},
    {34.20f, 190, -0.02f}, {35.50f, 200, 0.04f},  {37.20f, 330, 0.08f},   {38.50f, 450, 0.12f},  {39.10f, 660, 0.36f},   {39.45f, 410, -0.24f},
    {40.50f, 150, -0.04f}, {41.40f, 170, 0.11f},  {49.20f, 1880, 0.14f},  {50.90f, 2090, 0.03f}, {52.20f, 2060, -0.05f}, {54.40f, 1720, -0.08f},
    {55.50f, 1640, 0.08f}, {56.15f, 1800, 0.34f}, {56.55f, 1020, -0.38f}, {57.80f, 470, -0.18f}, {58.90f, 320, -0.05f},  {60.00f, 300, 0.00f},
};

// Pieces of it have gone under, and between the buildings the sea comes in.
global_variable const struct SlopPit s_slopSeaPits[] = {
    {8.15f, SLOP_DOME_FROM, 60, 60, SLOP_PIT_WATER},
    {SLOP_HALL_FROM, 19.36f, (s16)SLOP_SUMP_Y, (s16)SLOP_SUMP_Y, SLOP_PIT_SLOP},
    {22.40f, 22.60f, (s16)SLOP_SUMP_Y, (s16)SLOP_SUMP_Y, SLOP_PIT_SLOP},
    {26.15f, 26.45f, (s16)SLOP_SUMP_Y, (s16)SLOP_SUMP_Y, SLOP_PIT_SLOP},
    {29.05f, 29.37f, (s16)SLOP_SUMP_Y, (s16)SLOP_SUMP_Y, SLOP_PIT_SLOP},
    {39.10f, SLOP_PIPE_FROM, 130, 130, SLOP_PIT_WATER},
    {SLOP_PIPE_TO, SLOP_HOME_FROM, 660, 660, SLOP_PIT_WATER},
};

#define LOOK(t, side, road, face) {t, SLOP_SIDE_##side, SLOP_SIDE_##side, SLOP_ROAD_##road, 0.0f, SLOP_TEX_##face}

global_variable const struct SlopLook s_slopSeaLooks[] = {
    LOOK(1.00f, GROTTO, SAND, SEA_ROCK),          LOOK(SLOP_BOILER_FROM, BOILER, SAND, EMBER_ROCK), LOOK(SLOP_DOME_FROM, DOME, TILES, COPPER),
    LOOK(SLOP_TUBE_FROM, TUBE, TROUGH, COPPER),   LOOK(SLOP_HALL_FROM, SUMP, GRATE, COPPER),        LOOK(SLOP_CAVE_FROM, ENGINE, SAND, COPPER),
    LOOK(SLOP_PIPE_FROM, PIPE, PIPE, EMBER_ROCK), LOOK(SLOP_PIPE_TO, GROTTO, SAND, SEA_ROCK),
};

#undef LOOK

// The pool in the dome's floor: out to sea.
global_variable const struct SlopHole s_slopMoonPool = {SLOP_POOL_NODE, 5, 0.54f, 340};

// A drain on the inside of the long bend, with a piece of it missing.
global_variable const struct SlopHeight s_slopDrainHeights[] = {
    {0.20f, 320, 0.10f}, {5.0f / 12.0f, 520, 0.34f}, {7.0f / 12.0f, 410, -0.08f}, {0.80f, 330, 0.02f}};

global_variable const struct SlopBranchPlan s_slopSeaBranches[] = {
    {33.30f, 37.30f, -1, 3, 12, true, 330, SLOP_SIDE_DRAIN, SLOP_ROAD_GRATE, s_slopDrainHeights, len(s_slopDrainHeights), 5.0f / 12.0f, 7.0f / 12.0f, 1.0f,
     false},
};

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
	local_persist const float beside[3] = {-0.76f, 0.76f, 0.80f};
	const float wide = ((t > SLOP_HALL_FROM - 1.0f) && (t < SLOP_CAVE_FROM)) ? 0.36f : 0.46f;
	const float round = Slop_Step(SLOP_POOL_NODE - 2.3f, SLOP_POOL_NODE - 1.2f, t) * (1.0f - Slop_Step(SLOP_POOL_NODE + 1.0f, SLOP_POOL_NODE + 2.0f, t));
	return Slop_Lerp(((float)lane - 1.0f) * wide, beside[lane], round);
}

// ------------------------------------------------------------------ things to pick up

#define ROW_OF_FOUR(at) \
	{SLOP_ITEM_WEAPON, 0, at, -0.60f, 0}, {SLOP_ITEM_WEAPON, 0, at, -0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.60f, 0}
#define ROW_OF_THREE(at, side) {SLOP_ITEM_FRUIT, 0, at, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.12f, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.24f, side, 0}

global_variable const struct SlopItemPlan s_slopSeaItems[] = {
    ROW_OF_FOUR(5.10f),
    ROW_OF_FOUR(17.40f),
    ROW_OF_FOUR(30.30f),
    ROW_OF_FOUR(45.60f),
    ROW_OF_FOUR(53.60f),
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.26f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.72f, -0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.72f, 0.35f, 0},
    ROW_OF_THREE(2.30f, 0.45f),
    ROW_OF_THREE(15.60f, -0.40f),
    ROW_OF_THREE(24.10f, 0.45f),
    ROW_OF_THREE(35.20f, 0.60f),
    ROW_OF_THREE(48.40f, -0.70f),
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

// ------------------------------------------------------------------ the sea

struct SlopDepth
{
	float height, road; // how far the next road is from there
	s32 segment;
	b32 glass; // that one can be looked out of
};

internal struct SlopDepth Slop_DepthAt(float x, float z)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	struct SlopDepth d = {0.0f, 1e9f, 0, false};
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
			const enum SlopTexture kind = (Slop_Hash(x, z, 941) < 0.30f) ? SLOP_TEX_REEF : SLOP_TEX_SEA_BED;
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_Texture(kind, 2, 2, f & 1, f >> 1);
			}
			// Whoever gets here is fetched.
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE,
			                                       TERRAIN_NONE, bed[z + 1][x + 1].segment, SLOP_BLOCK_LANDMARK);
			b->sort = 3;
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
		if (r->row[i + 1].upright || r->row[i + 3].upright || (kind == SLOP_SIDE_TUBE) || (kind == SLOP_SIDE_PIPE) || (r->row[i + 4].to.left != row->to.left))
		{
			continue;
		}
		const b32 built = (kind == SLOP_SIDE_DOME) || (kind == SLOP_SIDE_SUMP);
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
		if (row->upright || ((kind != SLOP_SIDE_TUBE) && (kind != SLOP_SIDE_PIPE)))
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
	Slop_PipeRun(1.35f, 3.54f, -0.62f, 1090.0f, 92.0f, 390.0f, SLOP_TEX_COPPER);
	Slop_PipeRun(1.35f, 3.54f, -0.28f, 1230.0f, 58.0f, 250.0f, SLOP_TEX_BRASS);
	Slop_PipeRun(SLOP_HOME_FROM + 0.35f, SLOP_SEA_LAP + 0.80f, 0.60f, 1130.0f, 92.0f, 350.0f, SLOP_TEX_COPPER);
	s32 seed = 0;
	for (float t = SLOP_HOME_FROM + 0.30f; t < SLOP_SEA_LAP + SLOP_BOILER_FROM; t += 0.19f, seed++)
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
	local_persist const float lamps[] = {1.45f, 2.25f, 3.05f, 57.05f, 57.75f, 58.55f, 59.35f};
	for (s32 i = 0; i < (s32)len(lamps); i++)
	{
		Slop_SeaLamp(lamps[i], (i & 1) ? 1.0f : -1.0f, 60.0f, 520.0f);
	}
}

// A boiler as tall as the cave, with its door open.
internal void Slop_Boiler(float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 foot = Slop_Beside(node, side, 290.0f, 0.0f), f = Slop_Flatten(s.forward), in = Slop_Mul(s.right, -side);
	const struct SlopMaterial shell = Slop_Material(SLOP_TEX_COPPER, 1, 1, 1.0f), hoop = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopMaterial fire = Slop_Material(SLOP_TEX_LANTERN, 1, 1, 1.7f);
	const float body[5][2] = {{70.0f, 760.0f}, {190.0f, 690.0f}, {236.0f, 560.0f}, {240.0f, 260.0f}, {232.0f, -40.0f}},
	            band[3][2] = {{246.0f, 600.0f}, {254.0f, 574.0f}, {246.0f, 548.0f}}, low[3][2] = {{250.0f, 90.0f}, {258.0f, 60.0f}, {250.0f, 30.0f}};
	fire.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_Lathe(foot, body, 5, 8, false, &shell, s.segment);
	Slop_Lathe(foot, band, 3, 8, false, &hoop, s.segment);
	Slop_Lathe(foot, low, 3, 8, false, &hoop, s.segment);
	const struct SlopV3 door = Slop_Add(foot, Slop_Add(Slop_Mul(in, 236.0f), Slop_V3(0.0f, 250.0f, 0.0f)));
	Slop_Box(door, f, s_slopUp, in, 96.0f, 82.0f, 16.0f, &hoop, s.segment, true);
	Slop_Box(Slop_Add(door, Slop_Mul(in, 12.0f)), f, s_slopUp, in, 70.0f, 56.0f, 10.0f, &fire, s.segment, true);
	SlopCup_AddLamp(Slop_Add(door, Slop_Mul(in, 150.0f)), Slop_Rgb(2.1f, 0.95f, 0.30f), 1500.0f);
	struct SlopV3 line[3];
	float radius[3];
	Slop_Bend(Slop_Add(foot, Slop_V3(0.0f, 740.0f, 0.0f)), Slop_Add(foot, Slop_V3(0.0f, 900.0f, 0.0f)), Slop_Add(foot, Slop_V3(0.0f, 1160.0f, 0.0f)), 72.0f,
	          64.0f, 64.0f, 3, line, radius);
	Slop_Tube(line, radius, 3, 1.0f, &hoop, s.segment);
}

internal void Slop_BoilerCave(void)
{
	local_persist const float boilers[][2] = {{4.20f, 1.0f}, {5.10f, 1.0f}, {5.75f, 1.0f}, {6.40f, 1.0f}, {7.05f, 1.0f}, {7.75f, 1.0f}};
	for (s32 i = 0; i < (s32)len(boilers); i++)
	{
		Slop_Boiler(boilers[i][0], boilers[i][1]);
	}
	Slop_PipeRun(3.72f, 8.05f, 0.55f, 820.0f, 74.0f, 300.0f, SLOP_TEX_COPPER);
	Slop_PipeRun(3.72f, 8.05f, -0.45f, 870.0f, 52.0f, 250.0f, SLOP_TEX_BRASS);
	local_persist const float lamps[] = {3.90f, 5.40f, 7.60f};
	for (s32 i = 0; i < (s32)len(lamps); i++)
	{
		Slop_SeaLamp(lamps[i], -1.0f, 50.0f, 470.0f);
	}
	for (s32 i = 0; i < 14; i++)
	{
		// The ceiling gives light as well.
		const struct SlopSpot s = SlopCup_SpotAt(3.75f + 0.32f * (float)i, 0.0f);
		SlopCup_AddLamp(Slop_At(&s, (i & 1) ? 260.0f : -260.0f, 800.0f, 0.0f), Slop_Rgb(1.15f, 0.42f, 0.14f), 1500.0f);
		if (Slop_Hash(i, 1, 953) < 0.6f)
		{
			Slop_Spike(Slop_At(&s, (Slop_Hash(i, 2, 953) - 0.5f) * 1.2f * s.half, 1120.0f, 0.0f), -170.0f - 200.0f * Slop_Hash(i, 3, 953), 90.0f,
			           SLOP_TEX_EMBER_ROCK, i + 80, s.segment);
		}
	}
}

// Where one of her arms comes up: a pipe that stands in the pool, near its edge.
#define SLOP_ARM_A_NODE 0.10f
#define SLOP_ARM_B_NODE -0.12f

internal struct SlopV3 Slop_ArmFoot(float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	return Slop_Add(s.pos, Slop_Mul(s.right, side * (s.half * SlopCup_Course()->hole->wide - 150.0f)));
}

// The pool in the dome: a striped edge, and black water that something lives in.
#define SLOP_POOL_DEPTH 190.0f

internal void Slop_MoonPool(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	const s32 first = s_slopHole - SLOP_HOLE_ROWS, last = s_slopHole + SLOP_HOLE_ROWS, home = s_slopHole / 2;
	const float level = r->row[s_slopHole].center.y - SLOP_POOL_DEPTH;
	struct SlopV3 wall[3 * 45], water[23 * 5];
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
				tex[f] = SlopCup_AnimatedTexture(SLOP_ANIM_POOL, 2, 2, f & 1, f >> 1);
			}
			SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, home, SLOP_BLOCK_NO_SHADOW)->sort = 2;
			SlopCup_AddCatcher(v, home);
		}
	}
	for (s32 side = -1; side <= 1; side += 2)
	{
		const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
		struct SlopV3 foot = Slop_ArmFoot(SLOP_POOL_NODE + ((side < 0) ? SLOP_ARM_A_NODE : SLOP_ARM_B_NODE), (float)side);
		const float body[3][2] = {{104.0f, -40.0f}, {100.0f, -120.0f}, {100.0f, -240.0f}},
		            collar[5][2] = {{84.0f, -14.0f}, {124.0f, -12.0f}, {128.0f, -28.0f}, {126.0f, -44.0f}, {100.0f, -48.0f}},
		            inside[3][2] = {{86.0f, -14.0f}, {82.0f, -60.0f}, {20.0f, -110.0f}};
		const struct SlopMaterial dark = Slop_Material(SLOP_TEX_COPPER, 2, 2, 0.25f);
		Slop_Lathe(foot, body, 3, 8, false, &iron, home);
		Slop_Lathe(foot, collar, 5, 8, false, &brass, home);
		Slop_Lathe(foot, inside, 3, 8, true, &dark, home);
	}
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

// A pump in the flooded hall: this is its cylinder, the rest goes up and down.
#define SLOP_PUMP_HIGH 620.0f

internal struct SlopV3 Slop_PumpFoot(float node, float side)
{
	struct SlopV3 foot = Slop_Beside(node, side, 350.0f, 0.0f);
	foot.y = SLOP_SUMP_Y - 20.0f;
	return foot;
}

internal void Slop_Pump(float node, float side)
{
	const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	const struct SlopV3 foot = Slop_PumpFoot(node, side);
	const s32 home = SlopCup_SpotAt(node, 0.0f).segment;
	const float body[3][2] = {{128.0f, SLOP_PUMP_HIGH - 30.0f}, {132.0f, 330.0f}, {132.0f, 0.0f}},
	            lid[5][2] = {{34.0f, SLOP_PUMP_HIGH + 34.0f},
	                         {96.0f, SLOP_PUMP_HIGH + 22.0f},
	                         {150.0f, SLOP_PUMP_HIGH},
	                         {152.0f, SLOP_PUMP_HIGH - 40.0f},
	                         {128.0f, SLOP_PUMP_HIGH - 52.0f}},
	            ring[3][2] = {{140.0f, 262.0f}, {150.0f, 236.0f}, {140.0f, 210.0f}};
	Slop_Lathe(foot, body, 3, 10, false, &iron, home);
	Slop_Lathe(foot, lid, 5, 10, false, &brass, home);
	Slop_Lathe(foot, ring, 3, 10, false, &brass, home);
}

// Pillars in the flooded hall, with a lantern on each.
internal void Slop_FloodedHall(void)
{
	const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	s32 i = 0;
	Slop_Pump(20.82f, 1.0f);
	Slop_Pump(23.46f, 1.0f);
	Slop_Pump(27.86f, -1.0f);
	for (float t = SLOP_HALL_FROM + 0.45f; t < SLOP_CAVE_FROM - 0.3f; t += 0.88f, i++)
	{
		const struct SlopSpot s = SlopCup_SpotAt(t, 0.0f);
		for (s32 side = -1; side <= 1; side += 2)
		{
			struct SlopV3 foot = Slop_Beside(t, (float)side, 330.0f, 0.0f);
			foot.y = SLOP_SUMP_Y - 20.0f;
			const struct SlopV3 line[3] = {foot, Slop_Add(foot, Slop_V3(0.0f, 800.0f, 0.0f)), Slop_Add(foot, Slop_V3(0.0f, 1640.0f, 0.0f))};
			const float radius[3] = {92.0f, 78.0f, 86.0f};
			const float low[3][2] = {{96.0f, 190.0f}, {122.0f, 120.0f}, {128.0f, 0.0f}}, high[3][2] = {{132.0f, 1500.0f}, {112.0f, 1440.0f}, {88.0f, 1390.0f}};
			Slop_Tube(line, radius, 3, 1.0f, &iron, s.segment);
			Slop_Lathe(foot, low, 3, 6, false, &brass, s.segment);
			Slop_Lathe(foot, high, 3, 6, false, &brass, s.segment);
			const struct SlopV3 in = Slop_Mul(s.right, (float)-side);
			struct SlopV3 at = Slop_Add(foot, Slop_Mul(in, 170.0f));
			at.y = s.pos.y + 430.0f;
			const struct SlopV3 arm[3] = {Slop_Add(Slop_Sub(at, Slop_Mul(in, 170.0f)), Slop_V3(0.0f, 60.0f, 0.0f)),
			                              Slop_Add(Slop_Sub(at, Slop_Mul(in, 60.0f)), Slop_V3(0.0f, 110.0f, 0.0f)), Slop_Add(at, Slop_V3(0.0f, 60.0f, 0.0f))};
			const float thin[3] = {18.0f, 14.0f, 11.0f};
			Slop_Tube(arm, thin, 3, 1.0f, &brass, s.segment);
			Slop_SeaLantern(at, 1.15f, Slop_Rgb(1.95f, 1.16f, 0.52f), 1700.0f, s.segment);
		}
		// What lies in it glows.
		SlopCup_AddLamp(Slop_V3(s.pos.x + s.right.x * (s.half + 300.0f), SLOP_SUMP_Y + 130.0f, s.pos.z + s.right.z * (s.half + 300.0f)),
		                Slop_Rgb(0.36f, 1.15f, 0.34f), 1300.0f);
		SlopCup_AddLamp(Slop_V3(s.pos.x - s.right.x * (s.half + 300.0f), SLOP_SUMP_Y + 130.0f, s.pos.z - s.right.z * (s.half + 300.0f)),
		                Slop_Rgb(0.36f, 1.15f, 0.34f), 1300.0f);
	}
}

// Behind the walls of the machine cave there is a fire in everything.
internal void Slop_Stove(float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 foot = Slop_Beside(node, side, 200.0f, 94.0f), f = Slop_Flatten(s.forward), in = Slop_Mul(s.right, -side);
	const struct SlopMaterial iron = Slop_Material(SLOP_TEX_COPPER, 2, 2, 1.0f), brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 1.0f);
	struct SlopMaterial fire = Slop_Material(SLOP_TEX_LANTERN, 1, 1, 1.6f);
	const float body[4][2] = {{52.0f, 700.0f}, {118.0f, 610.0f}, {126.0f, 300.0f}, {122.0f, 0.0f}},
	            ring[3][2] = {{130.0f, 520.0f}, {138.0f, 500.0f}, {130.0f, 480.0f}}, pipe[3][2] = {{46.0f, 1130.0f}, {46.0f, 900.0f}, {50.0f, 690.0f}};
	fire.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	Slop_Lathe(foot, pipe, 3, 6, false, &brass, s.segment);
	Slop_Lathe(foot, body, 4, 8, false, &iron, s.segment);
	Slop_Lathe(foot, ring, 3, 8, false, &brass, s.segment);
	const struct SlopV3 door = Slop_Add(foot, Slop_Add(Slop_Mul(in, 122.0f), Slop_V3(0.0f, 210.0f, 0.0f)));
	Slop_Box(door, f, s_slopUp, in, 74.0f, 92.0f, 14.0f, &brass, s.segment, true);
	Slop_Box(Slop_Add(door, Slop_Mul(in, 10.0f)), f, s_slopUp, in, 52.0f, 68.0f, 10.0f, &fire, s.segment, true);
	SlopCup_AddLamp(Slop_Add(door, Slop_Mul(in, 130.0f)), Slop_Rgb(2.10f, 1.00f, 0.34f), 1500.0f);
}

// Where the floor of the drain has gone, the sea is all round.
internal void Slop_DrainWindow(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[1];
	const struct SlopBranchPlan *plan = &s_slopSeaBranches[0];
	const s32 segments = (r->rows - 1) / 2;
	for (s32 segment = 0; segment < segments; segment++)
	{
		const float place = ((float)segment + 0.5f) / (float)segments;
		for (s32 k = 0; (place >= plan->gapFrom) && (place <= plan->gapTo) && (k < SLOP_SIDE_POINTS); k++)
		{
			const b32 left = k < SLOP_SIDE_POINTS / 2;
			u16 v[9];
			void *tex[4];
			Slop_StripIndex(r, segment * 2, (left ? k : (k + r->width)) * 2, left ? -1 : 1, v);
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_Texture(SLOP_TEX_GLASS, 2, 2, f & 1, f >> 1);
			}
			struct SlopBlock *b =
			    SlopCup_AddBlock(v, tex, QUADBLOCK_FLAG_COLLISION_SURFACE, TERRAIN_NONE, segment, SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW);
			b->ribbon = 1;
		}
	}
}

// Lanterns under the ceiling of a side road.
internal void Slop_DrainLamps(s32 ribbon)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[ribbon];
	const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 0.9f);
	for (s32 i = 5; i < r->rows - 4; i += 7)
	{
		const struct SlopRow *row = &r->row[i];
		const float side = ((i / 7) & 1) ? 0.72f : -0.72f;
		const struct SlopV3 at = Slop_Add(Slop_Add(row->center, Slop_Mul(row->right, side * row->half)), Slop_V3(0.0f, 385.0f, 0.0f));
		const struct SlopV3 cord[3] = {Slop_Add(at, Slop_V3(0.0f, 50.0f, 0.0f)), Slop_Add(at, Slop_V3(0.0f, 110.0f, 0.0f)),
		                               Slop_Add(at, Slop_V3(0.0f, 180.0f, 0.0f))};
		const float thin[3] = {8.0f, 8.0f, 8.0f};
		const s32 home = r->leaves + (r->joins - r->leaves) * i / r->rows;
		Slop_Tube(cord, thin, 3, 1.0f, &brass, home);
		Slop_SeaLantern(at, 0.95f, Slop_Rgb(1.75f, 1.02f, 0.46f), 1250.0f, home);
	}
}

internal void Slop_MachineCave(void)
{
	s32 seed = 0;
	for (float t = SLOP_CAVE_FROM + 0.35f; t < SLOP_PIPE_FROM - 0.7f; t += 0.70f, seed++)
	{
		for (s32 side = -1; side <= 1; side += 2)
		{
			if (!Slop_SeaBranchAt(t, side) && (((seed + side) & 3) != 0))
			{
				Slop_Stove(t, (float)side);
			}
		}
	}
	for (s32 i = 0; i < 9; i++)
	{
		const float t = SLOP_CAVE_FROM + 0.55f + 0.96f * (float)i;
		const struct SlopSpot s = SlopCup_SpotAt(t, 0.0f);
		Slop_SeaLantern(Slop_At(&s, (i & 1) ? 190.0f : -190.0f, 720.0f, 0.0f), 1.5f, Slop_Rgb(2.05f, 1.10f, 0.42f), 2100.0f, s.segment);
		const struct SlopV3 cord[3] = {Slop_At(&s, (i & 1) ? 190.0f : -190.0f, 800.0f, 0.0f), Slop_At(&s, (i & 1) ? 190.0f : -190.0f, 1000.0f, 0.0f),
		                               Slop_At(&s, (i & 1) ? 190.0f : -190.0f, 1230.0f, 0.0f)};
		const float thin[3] = {9.0f, 9.0f, 9.0f};
		const struct SlopMaterial brass = Slop_Material(SLOP_TEX_BRASS, 2, 2, 0.9f);
		Slop_Tube(cord, thin, 3, 1.0f, &brass, s.segment);
	}
	Slop_DrainWindow();
	Slop_DrainLamps(1);
	Slop_PipeRun(SLOP_CAVE_FROM + 0.20f, 38.95f, 0.60f, 960.0f, 110.0f, 270.0f, SLOP_TEX_COPPER);
	Slop_PipeRun(SLOP_CAVE_FROM + 0.20f, 38.95f, -0.20f, 1080.0f, 62.0f, 150.0f, SLOP_TEX_BRASS);
	for (s32 side = -1; side <= 1; side += 2)
	{
		// Nobody gets up to the fires.
		if (side > 0)
		{
			Slop_Guard(SLOP_CAVE_FROM + 0.02f, 39.08f, (float)side);
		}
		else
		{
			Slop_Guard(SLOP_CAVE_FROM + 0.02f, 33.20f, (float)side);
			Slop_Guard(34.40f, 37.20f, (float)side);
			Slop_Guard(38.25f, 39.08f, (float)side);
		}
	}
}

// ------------------------------------------------------------------ everything

internal void Slop_SeaScenery(void)
{
	Slop_SeaFloor();
	Slop_Foundations();
	Slop_PipeLegs();
	Slop_SeaGarden();
	Slop_StartCave();
	Slop_BoilerCave();
	Slop_GlassRibs();
	Slop_MoonPool();
	Slop_OlgasRock();
	Slop_FloodedHall();
	Slop_MachineCave();
	Slop_SawRings();

	Slop_SeaGate(SLOP_BOILER_FROM, 1, SLOP_TEX_NEON);
	Slop_SeaGate(8.09f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_DOME_FROM + 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_TUBE_FROM + 0.08f, 1, SLOP_TEX_NEON);
	Slop_SeaGate(SLOP_HALL_FROM - 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_CAVE_FROM + 0.10f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(39.04f, 1, SLOP_TEX_NEON);
	Slop_SeaGate(SLOP_PIPE_FROM + 0.08f, 1, SLOP_TEX_LANTERN);
	Slop_SeaGate(SLOP_PIPE_TO - 0.08f, 1, SLOP_TEX_NEON);

	// ---- signs
	struct SlopSpot s = SlopCup_SpotAt(2.45f, 0.0f);
	Slop_SignOver(&s, 0.0f, 860.0f, 430.0f, 16.0f, SLOP_TEX_SIGN_OLGA, false);
	s = SlopCup_SpotAt(58.35f, 0.0f);
	Slop_SignPost(&s, -s.half - 20.0f, -s.half + 90.0f, 470.0f, 230.0f, -0.40f, SLOP_TEX_SIGN_LEAKS);
	s = SlopCup_SpotAt(9.35f, 0.0f);
	Slop_SignOver(&s, 0.0f, 800.0f, 340.0f, -12.0f, SLOP_TEX_SIGN_ARMS, false);
	s = SlopCup_SpotAt(14.10f, 0.0f);
	Slop_SignPost(&s, s.half + 10.0f, s.half - 110.0f, 470.0f, 220.0f, 0.40f, SLOP_TEX_SIGN_FAN);
	s = SlopCup_SpotAt(18.10f, 0.0f);
	Slop_SignOver(&s, 0.0f, 640.0f, 260.0f, 10.0f, SLOP_TEX_SIGN_KNOCK, false);
	s = SlopCup_SpotAt(40.75f, 0.0f);
	Slop_SignOver(&s, 0.0f, 900.0f, 320.0f, 12.0f, SLOP_TEX_SIGN_TIPS, false);
	s = SlopCup_SpotAt(30.75f, 0.0f);
	Slop_SignOver(&s, 0.0f, 660.0f, 300.0f, -14.0f, SLOP_TEX_SIGN_VALVE, false);

	// ---- boosts
	Slop_BoostPads(7.93f, 1);
	Slop_BoostPads(SLOP_POOL_NODE - 0.83f, 2);
	Slop_BoostPads(18.86f, 1);
	Slop_BoostPads(22.22f, 1);
	Slop_BoostPads(25.96f, 1);
	Slop_BoostPads(28.86f, 1);
	Slop_BoostPads(38.90f, 2);
	Slop_BoostPad(41.60f, 0.0f, 2);
	Slop_BoostPad(44.10f, 0.45f, 2);
	Slop_BoostPad(46.90f, -0.45f, 2);
	Slop_BoostPad(49.60f, 0.45f, 2);
	Slop_BoostPad(52.20f, -0.45f, 2);
	Slop_BoostPads(55.96f, 2);
	Slop_BoostPad(SLOP_ON_SIDE_ROAD(1, 0.33f), 0.0f, 1);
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
global_variable const float s_slopSeaShow[] = {0.6f, 6.0f, 10.4f, 17.2f, 23.6f, 32.4f, 44.0f, 50.0f};

#endif
