#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 3, "Kiiltava muna": a jungle island and a giant shiny egg in its
// nest. Nobody knows who laid it. The eggplants who live here have built everything
// around it: a pilgrims' path, huts, idols with their own faces, and a guitar as
// long as the bay is wide, to play to it. The snakes from the old temple would like
// to eat it. Sun on the first lap, rain on the next, a thunderstorm on the last.
// Who does what is in SlopCupEggCast.c.

#if defined(CTR_NATIVE)

#define SLOP_WATER_Y             -160.0f

// The egg stands on its thick end, a little sunk into the nest.
#define SLOP_EGG_FOOT            150.0f
#define SLOP_EGG_HIGH            3000.0f
#define SLOP_EGG_WIDE            1150.0f // at its widest, from the middle

// The guitar lies along a straight line from here.
#define SLOP_GUITAR_X            -5700.0f
#define SLOP_GUITAR_Z            12300.0f
#define SLOP_GUITAR_DX           0.264f
#define SLOP_GUITAR_DZ           -0.964f
#define SLOP_GUITAR_FROM         20.00f
#define SLOP_NUT_NODE            20.75f
#define SLOP_NECK_END            24.35f
#define SLOP_HOLE_NODE           26.55f
#define SLOP_SADDLE_NODE         28.80f
#define SLOP_GUITAR_TO           30.20f
#define SLOP_NEST_TO             36.00f

// ------------------------------------------------------------------ the lap

// As on a map: east to the right. (In the game x runs the other way.)
#define PLACE(east, north, half) {-(east), north, half}
// So far down the guitar.
#define STRING(along, half)      {(s16)(SLOP_GUITAR_X + SLOP_GUITAR_DX * (along)), (s16)(SLOP_GUITAR_Z + SLOP_GUITAR_DZ * (along)), half}

global_variable const struct SlopPlace s_slopEggLap[] = {
    PLACE(-7040, -8470, 800),  PLACE(-6400, -7700, 820),  PLACE(-5050, -6080, 820),                             // start: straight at the egg
    PLACE(-3450, -4950, 800),  PLACE(-1500, -4700, 780),  PLACE(600, -4900, 780),    PLACE(2700, -4800, 780),   // the nursery
    PLACE(4700, -4200, 780),   PLACE(6200, -2800, 760),   PLACE(7000, -900, 760),                               // the village
    PLACE(7300, 1200, 760),    PLACE(8200, 3100, 760),    PLACE(9500, 4800, 760),    PLACE(10300, 6700, 760),   // round the bay
    PLACE(10000, 8700, 760),   PLACE(9250, 10650, 760),   PLACE(9001, 12456, 760),                              //
    PLACE(8571, 13547, 755),   PLACE(7568, 14047, 745),   PLACE(6506, 13782, 720),   PLACE(5858, 12878, 690),   // hairpin
    STRING(700, 640),          STRING(2300, 650),         STRING(3900, 690),         STRING(4950, 740),         // neck
    STRING(5500, 1080),        STRING(6150, 1290),        STRING(6950, 1040),        STRING(7700, 1400),        // and body
    STRING(8450, 1600),        STRING(9250, 1250),                                                              //
    PLACE(2850, 1500, 800),    PLACE(2560, -450, 760),    PLACE(1490, -2130, 740),   PLACE(-450, -2560, 740),   // round the nest
    PLACE(-2130, -1490, 740),  PLACE(-2650, 500, 740),                                                          //
    PLACE(-3050, 2500, 740),   PLACE(-4400, 3900, 760),   PLACE(-6300, 3900, 760),   PLACE(-7800, 2600, 760),   // the bay again
    PLACE(-8500, 600, 760),    PLACE(-8900, -1400, 760),  PLACE(-9600, -3300, 760),  PLACE(-10300, -5200, 760), // the temple
    PLACE(-10700, -7200, 760), PLACE(-10788, -8530, 770), PLACE(-10225, -9660, 775),                            // the jungle
    PLACE(-8999, -10059, 780), PLACE(-7879, -9476, 790),
};

#undef STRING
#undef PLACE

global_variable const struct SlopHeight s_slopEggHeights[] = {
    {1.00f, 0, 0.00f},     {1.70f, 10, 0.02f},    {2.50f, 140, 0.10f},   {2.86f, 240, 0.24f},   {2.86f, 110, -0.18f}, {3.40f, 10, -0.04f},
    {4.10f, 0, 0.00f},     {4.55f, 20, 0.05f},    {4.78f, 150, 0.34f},   {4.78f, 30, -0.22f},   {5.10f, 0, -0.02f},   {5.60f, 0, 0.02f},
    {6.30f, 60, 0.04f},    {6.90f, 90, 0.00f},    {7.50f, 100, 0.04f},   {7.80f, 220, 0.34f},   {7.80f, 90, -0.22f},  {8.20f, 40, -0.03f},
    {9.00f, 40, 0.00f},    {10.40f, -20, 0.00f},  {11.00f, 60, 0.10f},   {11.40f, 130, 0.00f},  {11.90f, 30, -0.06f}, {12.30f, 60, 0.12f},
    {12.55f, 180, 0.32f},  {12.55f, 40, -0.22f},  {13.00f, -20, -0.04f}, {13.80f, -20, 0.00f},  {14.30f, 60, 0.10f},  {14.70f, 110, 0.00f},
    {15.20f, 30, -0.06f},  {15.90f, 0, 0.00f},    {18.50f, 40, 0.02f},   {19.50f, 70, 0.04f},   {20.20f, 120, 0.12f}, {20.75f, 330, 0.34f},
    {20.75f, 200, -0.14f}, {21.15f, 200, 0.06f},  {23.00f, 430, 0.08f},  {24.35f, 610, 0.08f},  {25.50f, 690, 0.08f}, {28.30f, 850, 0.06f},
    {28.55f, 880, 0.14f},  {28.80f, 990, 0.38f},  {28.80f, 900, -0.10f}, {29.40f, 890, 0.04f},  {29.90f, 930, 0.12f}, {30.20f, 985, 0.24f},
    {30.20f, 640, -0.26f}, {30.60f, 500, -0.16f}, {31.20f, 420, -0.06f}, {32.00f, 380, -0.03f}, {32.60f, 370, 0.06f}, {32.86f, 460, 0.32f},
    {32.86f, 300, -0.22f}, {33.30f, 220, -0.05f}, {34.20f, 180, -0.02f}, {34.90f, 170, 0.05f},  {35.15f, 250, 0.30f}, {35.15f, 110, -0.20f},
    {35.60f, 40, -0.05f},  {36.50f, 0, 0.00f},    {37.50f, -30, -0.02f}, {38.50f, -40, 0.00f},  {39.30f, 20, 0.08f},  {40.00f, 160, 0.10f},
    {40.60f, 290, 0.12f},  {41.00f, 420, 0.32f},  {41.00f, 200, -0.28f}, {41.50f, 40, -0.12f},  {42.20f, 0, 0.00f},   {43.00f, 0, 0.00f},
    {43.27f, 95, 0.00f},   {43.54f, 0, 0.00f},    {43.81f, 95, 0.00f},   {44.08f, 0, 0.00f},    {44.35f, 95, 0.00f},  {44.62f, 0, 0.00f},
    {45.30f, 10, 0.05f},   {45.70f, 130, 0.30f},  {45.70f, 20, -0.18f},  {46.30f, -10, 0.00f},  {49.00f, 0, 0.00f},   {51.00f, 0, 0.00f},
};

#define LOOK(t, left, right, road, blend, face) {t, SLOP_SIDE_##left, SLOP_SIDE_##right, SLOP_ROAD_##road, blend, SLOP_TEX_##face}

global_variable const struct SlopLook s_slopEggLooks[] = {
    LOOK(1.00f, VERGE, VERGE, PATH, 0.0f, PLANK),
    LOOK(3.10f, VERGE, JUNGLE, PATH, 0.25f, PLANK),
    LOOK(3.95f, JUNGLE, JUNGLE, PATH, 0.25f, PLANK),
    LOOK(6.85f, VILLAGE, VILLAGE, PATH, 0.0f, BAMBOO),
    LOOK(9.05f, VERGE, JUNGLE, PATH, 0.0f, BAMBOO),
    LOOK(10.30f, VERGE, BASALT, PATH, 0.30f, PLANK),
    LOOK(11.20f, VERGE, BASALT, TEMPLE, 0.0f, BASALT),
    LOOK(12.55f, VERGE, BASALT, PATH, 0.0f, BASALT),
    LOOK(16.10f, VERGE, VERGE, PATH, 0.30f, PLANK),
    LOOK(SLOP_GUITAR_FROM, NECK, NECK, FRETS, 0.0f, MAHOGANY),
    LOOK(SLOP_NECK_END, BODY, BODY, SOUNDBOARD, 0.0f, MAHOGANY),
    LOOK(SLOP_GUITAR_TO, VERGE, NEST, PATH, 0.0f, MAHOGANY),
    LOOK(SLOP_NEST_TO, VERGE, VERGE, PATH, 0.30f, PLANK),
    LOOK(39.40f, BASALT, VERGE, PATH, 0.30f, PLANK),
    LOOK(40.00f, BASALT, BASALT, TEMPLE, 0.30f, BASALT),
    LOOK(45.00f, VERGE, BASALT, PATH, 0.30f, PLANK),
    LOOK(46.20f, VERGE, VERGE, PATH, 0.30f, PLANK),
};

#undef LOOK

// The long way round, under a roof of creepers.
global_variable const struct SlopHeight s_slopArbourHeights[] = {{0.25f, -20, 0.00f}, {0.75f, -20, 0.00f}};

// Straight across the bay, on what is left of a bridge. One stretch of planks is
// missing: full speed carries a kart over it, less does not.
global_variable const struct SlopHeight s_slopJettyHeights[] = {{0.20f, 30, 0.02f}, {7.0f / 18.0f, 200, 0.32f}, {8.0f / 18.0f, 30, -0.02f}, {0.80f, 40, 0.02f}};

global_variable const struct SlopBranchPlan s_slopEggBranches[] = {
    {4.15f, 6.45f, 1, 3, 16, false, 350, SLOP_SIDE_JUNGLE, SLOP_ROAD_PATH, s_slopArbourHeights, len(s_slopArbourHeights), 0.0f, 0.0f, 2.1f, false},
    {10.55f, 15.55f, -1, 3, 18, false, 340, SLOP_SIDE_PIER, SLOP_ROAD_PLANK, s_slopJettyHeights, len(s_slopJettyHeights), 7.0f / 18.0f, 8.0f / 18.0f, 0.55f,
     false},
};

global_variable const struct SlopHole s_slopSoundHole = {SLOP_HOLE_NODE, 3, 0.0f, 0, 0};

// Three lines, and around the hole.
internal float Slop_EggLane(const struct SlopRow *row, s32 lane)
{
	local_persist const float beside[3] = {-0.72f, 0.72f, 0.80f};
	const float t = row->t;
	const float round = Slop_Step(SLOP_NECK_END, SLOP_HOLE_NODE - 0.75f, t) * (1.0f - Slop_Step(SLOP_HOLE_NODE + 0.8f, SLOP_HOLE_NODE + 1.7f, t));
	return Slop_Lerp(((float)lane - 1.0f) * 0.46f, beside[lane], round);
}

// The road's own pictures: the head has none of the frets.
internal enum SlopTexture Slop_EggPaving(const struct SlopRow *row, s32 strip, enum SlopTexture usual)
{
	(void)strip;
	return ((row->t >= SLOP_GUITAR_FROM) && (row->t < SLOP_NUT_NODE - 0.05f)) ? SLOP_TEX_MAHOGANY : usual;
}

// ------------------------------------------------------------------ things to pick up

#define ROW_OF_FOUR(at) \
	{SLOP_ITEM_WEAPON, 0, at, -0.60f, 0}, {SLOP_ITEM_WEAPON, 0, at, -0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.60f, 0}
#define ROW_OF_THREE(at, side) {SLOP_ITEM_FRUIT, 0, at, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.12f, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.24f, side, 0}

global_variable const struct SlopItemPlan s_slopEggItems[] = {
    ROW_OF_FOUR(3.80f),
    ROW_OF_FOUR(10.10f),
    ROW_OF_FOUR(19.30f),
    ROW_OF_FOUR(31.70f),
    ROW_OF_FOUR(38.60f),
    // Fruit crates under the creepers, and at the end of the bridge.
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.35f, -0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.50f, 0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.65f, -0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 2, 0.70f, 0.0f, 0},
    ROW_OF_THREE(2.10f, 0.45f),
    ROW_OF_THREE(8.50f, -0.45f),
    ROW_OF_THREE(22.20f, 0.50f),
    ROW_OF_THREE(34.40f, -0.40f),
    ROW_OF_THREE(47.40f, 0.40f),
    {SLOP_ITEM_BANNER, 0, SLOP_BANNER_NODE, 0.0f, 0},
};

#undef ROW_OF_FOUR
#undef ROW_OF_THREE

// ------------------------------------------------------------------ the lie of the land

#define SLOP_LAND_STEP 450.0f // between corners, two to a block
#define SLOP_LAND_WIDE 69     // corners, odd both ways
#define SLOP_LAND_DEEP 77
#define SLOP_LAND_X    -14600.0f
#define SLOP_LAND_Z    -14700.0f

struct SlopLand
{
	float height;
	float road; // how far from the nearest road's edge; below 0 is under it
	s32 segment;
};

internal b32 Slop_EggAirborne(float t)
{
	return (t > SLOP_GUITAR_FROM + 0.1f) && (t < SLOP_GUITAR_TO);
}

// 1 far out in the bay, 0 ashore.
internal float Slop_LakeAt(float x, float z)
{
	const float a = hypotf((x + 3600.0f) / 7000.0f, (z - 9700.0f) / 6700.0f), b = hypotf((x - 3600.0f) / 7400.0f, (z - 10000.0f) / 5600.0f);
	const float wave = 0.06f * (Slop_Noise(x / 1900.0f + 40.0f, z / 1900.0f + 40.0f, 64, 64, 831) - 0.5f);
	return 1.0f - Slop_Step(0.86f, 1.04f, SLOP_MIN(a, b) + wave);
}

// Land as it was before anybody built a road.
internal float Slop_WildLand(float x, float z)
{
	const float roll = Slop_Noise(x / 2600.0f + 30.0f, z / 2600.0f + 30.0f, 64, 64, 833),
	            fine = Slop_Noise(x / 900.0f + 60.0f, z / 900.0f + 60.0f, 128, 128, 835);
	const float land = -70.0f + 190.0f * roll + 60.0f * fine;
	// It rises all round, so that nobody sees where it ends.
	const float out = SLOP_MAX(SLOP_MAX(-11300.0f - x, x - 12300.0f), SLOP_MAX(-11900.0f - z, z - 15900.0f));
	const float rim = Slop_Clamp((out + 700.0f) / 2300.0f, 0.0f, 1.0f);
	return Slop_Lerp(land, -520.0f, Slop_LakeAt(x, z)) + rim * rim * (760.0f + 620.0f * fine + 460.0f * roll);
}

internal struct SlopLand Slop_LandAt(float x, float z)
{
	const struct SlopTrack *t = SlopCup_Track();
	struct SlopLand land = {0.0f, 1e9f, 0};
	float sum = 0.0f, weight = 0.0f, close = 1e9f, strong = 0.0f;
	for (s32 i = 0; i < t->ribbonCount; i++)
	{
		const struct SlopRibbon *r = &t->ribbon[i];
		for (s32 k = 0; k < r->rows; k++)
		{
			const struct SlopRow *row = &r->row[k];
			const float d = hypotf(row->center.x - x, row->center.z - z) - row->half;
			if (d < close)
			{
				close = d;
				// A side road belongs to the stretch of lap it runs past.
				land.segment = (i == 0) ? SLOP_MIN(k / 2, (r->rows - 3) / 2) : (r->leaves + (r->joins - r->leaves) * k / SLOP_MAX(r->rows - 1, 1));
			}
			if (((i == 0) && Slop_EggAirborne(row->t)) || ((i == 2) && (row->center.y > SLOP_WATER_Y) && (row->t > 0.12f) && (row->t < 0.88f)))
			{
				continue;
			}
			land.road = SLOP_MIN(land.road, d);
			if (d < 1500.0f)
			{
				// Low enough beside a road to come out from under its verge.
				const float under = (d < 260.0f) ? Slop_Lerp(300.0f, 90.0f, Slop_Clamp(d / 260.0f, 0.0f, 1.0f)) : 90.0f;
				const float w = 1.0f - Slop_Step(320.0f, 1500.0f, d), pull = w / (60.0f + SLOP_MAX(d, 0.0f));
				sum += pull * pull * (row->center.y - under);
				weight += pull * pull;
				strong = SLOP_MAX(strong, w);
			}
		}
	}
	land.height = Slop_WildLand(x, z);
	if (weight > 0.0f)
	{
		land.height = Slop_Lerp(land.height, sum / weight, strong);
	}
	return land;
}

internal void Slop_EggLand(void)
{
	local_persist struct SlopLand land[SLOP_LAND_DEEP][SLOP_LAND_WIDE];
	u16 index[SLOP_LAND_DEEP][SLOP_LAND_WIDE];
	for (s32 z = 0; z < SLOP_LAND_DEEP; z++)
	{
		for (s32 x = 0; x < SLOP_LAND_WIDE; x++)
		{
			// Not quite on a grid.
			const float px = SLOP_LAND_X + SLOP_LAND_STEP * ((float)x + 0.36f * (Slop_Hash(x, z, 841) - 0.5f)),
			            pz = SLOP_LAND_Z + SLOP_LAND_STEP * ((float)z + 0.36f * (Slop_Hash(x, z, 843) - 0.5f));
			struct SlopLand *l = &land[z][x];
			*l = Slop_LandAt(px, pz);
			// Wet at the water, dark jungle on the hills.
			const float shore = Slop_Step(120.0f, 10.0f, fabsf(l->height - SLOP_WATER_Y - 10.0f)),
			            high = Slop_Step(500.0f, 1100.0f, l->height) * Slop_Step(1800.0f, 3200.0f, l->road);
			const float tone = 0.82f + 0.36f * Slop_Noise(px / 1500.0f + 50.0f, pz / 1500.0f + 50.0f, 64, 64, 845);
			struct SlopRgb c = Slop_Rgb(tone, tone, tone);
			c = Slop_Mix(c, Slop_Rgb(0.80f, 0.74f, 0.72f), shore * 0.40f);
			c = Slop_Mix(c, Slop_Rgb(0.40f, 0.52f, 0.52f), high);
			index[z][x] = (u16)SlopCup_AddVertex(Slop_V3(px, SLOP_MAX(l->height, SLOP_WATER_Y), pz), c);
		}
	}
	for (s32 z = 0; z + 2 < SLOP_LAND_DEEP; z += 2)
	{
		for (s32 x = 0; x + 2 < SLOP_LAND_WIDE; x += 2)
		{
			float top = -1e9f, road = -1e9f, near = 1e9f, low = 1e9f;
			for (s32 k = 0; k < 9; k++)
			{
				const struct SlopLand *l = &land[z + k / 3][x + k % 3];
				top = SLOP_MAX(top, l->height);
				low = SLOP_MIN(low, l->height);
				road = SLOP_MAX(road, l->road);
				near = SLOP_MIN(near, l->road);
			}
			if ((top <= SLOP_WATER_Y) || (road < 60.0f))
			{
				continue; // under water, or under a road
			}
			// Looking along +z, +x is on the left.
			const u16 v[9] = {index[z + 2][x + 2], index[z + 2][x],     index[z][x + 2], index[z][x],    index[z + 2][x + 1],
			                  index[z + 1][x + 2], index[z + 1][x + 1], index[z + 1][x], index[z][x + 1]};
			void *tex[4];
			// A beach all round the bay.
			const enum SlopTexture lawn = ((top < SLOP_WATER_Y + 190.0f) && (low < SLOP_WATER_Y + 30.0f))
			                                  ? SLOP_TEX_BEACH
			                                  : ((Slop_Hash(x, z, 847) < 0.6f) ? SLOP_TEX_LAWN_A : SLOP_TEX_LAWN_B);
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_Texture(lawn, 2, 2, f & 1, f >> 1);
			}
			// Whoever gets here is fetched.
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE,
			                                       TERRAIN_GRASS, land[z + 1][x + 1].segment, 0);
			b->flags |= (near > 1400.0f) ? SLOP_BLOCK_LANDMARK : 0;
			b->sort = 3; // roads and their verges win where they meet
		}
	}
}

// ------------------------------------------------------------------ the bay

// What the roads' verges have under water is cut off there.
internal void Slop_EggShore(void)
{
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	for (s32 i = r->firstVertex; i < r->firstVertex + r->rows * r->perRow; i++)
	{
		t->pos[i].y = SLOP_MAX(t->pos[i].y, SLOP_WATER_Y);
	}
	for (s32 i = 0; i < t->blockCount; i++)
	{
		struct SlopBlock *b = &t->block[i];
		float top = -1e9f;
		for (s32 k = 0; k < 9; k++)
		{
			top = SLOP_MAX(top, t->pos[b->v[k]].y);
		}
		b->flags |= ((b->ribbon == 0) && (top <= SLOP_WATER_Y)) ? (SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW) : 0;
	}
}

internal void Slop_EggLake(void)
{
	enum
	{
		WIDE = 33,
		DEEP = 25
	};
	const float step = 620.0f, x0 = -10800.0f, z0 = 2600.0f;
	u16 index[DEEP][WIDE];
	float depth[DEEP][WIDE], road[DEEP][WIDE];
	s32 home[DEEP][WIDE];
	for (s32 z = 0; z < DEEP; z++)
	{
		for (s32 x = 0; x < WIDE; x++)
		{
			const float px = x0 + step * (float)x, pz = z0 + step * (float)z;
			const struct SlopLand land = Slop_LandAt(px, pz);
			depth[z][x] = SLOP_WATER_Y - land.height;
			road[z][x] = land.road;
			home[z][x] = land.segment;
			// Pale and shallow at the edge, blue further out.
			const float deep = Slop_Step(0.0f, 330.0f, depth[z][x]);
			const float tone = 0.90f + 0.24f * Slop_Noise((float)x / 3.1f + 10.0f, (float)z / 3.1f + 10.0f, 32, 32, 851);
			index[z][x] = (u16)SlopCup_AddVertex(Slop_V3(px, SLOP_WATER_Y, pz),
			                                     Slop_Scale(Slop_Mix(Slop_Rgb(1.90f, 1.44f, 0.90f), Slop_Rgb(0.92f, 1.00f, 0.92f), deep), tone));
		}
	}
	for (s32 z = 0; z + 2 < DEEP; z += 2)
	{
		for (s32 x = 0; x + 2 < WIDE; x += 2)
		{
			float most = -1e9f, clear = -1e9f;
			for (s32 k = 0; k < 9; k++)
			{
				most = SLOP_MAX(most, depth[z + k / 3][x + k % 3]);
				clear = SLOP_MAX(clear, road[z + k / 3][x + k % 3]);
			}
			if ((most < -10.0f) || (clear < 200.0f))
			{
				continue;
			}
			const u16 v[9] = {index[z + 2][x + 2], index[z + 2][x],     index[z][x + 2], index[z][x],    index[z + 2][x + 1],
			                  index[z + 1][x + 2], index[z + 1][x + 1], index[z + 1][x], index[z][x + 1]};
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_FlowingTexture(SLOP_TEX_WATER, 2, 2, f & 1, f >> 1);
			}
			// Nothing is ever below it, so everything goes before it.
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, home[z + 1][x + 1], SLOP_BLOCK_LANDMARK | SLOP_BLOCK_NO_SHADOW);
			b->sort = 127;
			SlopCup_Pour(b, SLOP_LIQUID_WATER, SLOP_POUR_CATCHES);
		}
	}
}

// ------------------------------------------------------------------ fences and trees

// Along the verge: crossed canes between posts, and nobody gets past.
// end: how far from the road it stops, so that it leads into what comes there.
// Next to a side road it keeps to the middle between the two, and where they part
// there is none: it would stand across the way in.
#define SLOP_FENCE_ROOM 80.0f

internal void Slop_EggFence(float from, float to, float side, float end, b32 seen)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	struct SlopMaterial poles = Slop_Material(SLOP_TEX_FENCE, 2, 2, 1.0f), air = Slop_Material(SLOP_TEX_PLANK, 1, 1, 1.0f);
	poles.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	air.quadFlags = QUADBLOCK_FLAG_COLLISION_SURFACE;
	air.flags = SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW;
	for (s32 i = 0; i + 2 < r->rows; i += 2)
	{
		if ((r->row[i].t < from - SLOP_SAME) || (r->row[i + 2].t > to + SLOP_SAME) || r->row[i + 1].upright)
		{
			continue;
		}
		struct SlopV3 foot[2];
		b32 tight = false;
		for (s32 k = 0; k < 2; k++)
		{
			const struct SlopRow *row = &r->row[i + k * 2];
			const float out = Slop_Lerp(end, 150.0f, Slop_Clamp((to - row->t) / 1.3f, 0.0f, 1.0f));
			const float room = row->room[(side > 0.0f) ? 1 : 0];
			foot[k] = Slop_Add(row->center, Slop_Mul(row->right, side * (row->half + ((room > 0.0f) ? SLOP_MIN(out, room) : out))));
			foot[k].y += row->dish;
			tight = tight || ((room > 0.0f) && (room < SLOP_FENCE_ROOM));
		}
		if (tight)
		{
			continue;
		}
		const struct SlopV3 left = foot[(side > 0.0f) ? 1 : 0], right = foot[(side > 0.0f) ? 0 : 1];
		const struct SlopV3 low = {0.0f, -10.0f, 0.0f}, top = {0.0f, 178.0f, 0.0f}, high = {0.0f, 1200.0f, 0.0f};
		if (seen)
		{
			Slop_Board(Slop_Add(left, top), Slop_Add(right, top), Slop_Add(left, low), Slop_Add(right, low), &poles, i / 2);
		}
		Slop_Board(Slop_Add(left, high), Slop_Add(right, high), Slop_Add(left, low), Slop_Add(right, low), &air, i / 2);
	}
}

// Where the bridge leaves the road: grass fills the corner between its rail and the
// verge, so that whoever turns in late rolls over it instead of into a hole.
internal void Slop_JettyCorner(void)
{
	enum
	{
		ROWS = 7
	};
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *m = &t->ribbon[0], *r = &t->ribbon[2];
	const s32 first = (r->leaves + r->width) * 2, rail = r->perRow - SLOP_SIDE_POINTS + 1;
	struct SlopV3 p[ROWS * 3];
	for (s32 i = 0; i < ROWS; i++)
	{
		const struct SlopV3 near = t->pos[Slop_RowVertex(m, first + i, SLOP_SIDE_POINTS - 2)];
		struct SlopV3 far = near;
		float best = 1e9f;
		for (s32 k = 0; k < 12 * 8; k++)
		{
			const struct SlopV3 at = Slop_LerpV3(t->pos[Slop_RowVertex(r, k / 8, rail)], t->pos[Slop_RowVertex(r, k / 8 + 1, rail)], (float)(k % 8) / 8.0f);
			const float gap = hypotf(at.x - near.x, at.z - near.z);
			if (gap < best)
			{
				best = gap;
				far = at;
			}
		}
		// It runs out into the bay.
		const float sinks = Slop_Step(3.0f, (float)(ROWS - 1), (float)i);
		struct SlopV3 *row = &p[(ROWS - 1 - i) * 3];
		row[0] = Slop_Sub(far, Slop_V3(0.0f, 4.0f + 130.0f * sinks, 0.0f));
		row[1] = Slop_Sub(Slop_LerpV3(far, near, 0.5f), Slop_V3(0.0f, 170.0f * sinks, 0.0f));
		row[2] = near;
	}
	struct SlopMaterial grass = Slop_Material(SLOP_TEX_LAWN_A, 2, 2, 1.0f);
	grass.quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE;
	const s32 firstBlock = t->blockCount;
	Slop_Sheet(p, 3, ROWS, &grass, r->leaves + r->width);
	for (s32 i = firstBlock; i < t->blockCount; i++)
	{
		t->block[i].terrain = TERRAIN_GRASS;
	}
}

// Something flat and cut out, standing up and turned this way.
internal void Slop_Card(struct SlopV3 foot, float turn, float wide, float high, float lean, const struct SlopMaterial *m, s32 segment)
{
	const struct SlopV3 across = {cosf(turn) * wide * 0.5f, 0.0f, sinf(turn) * wide * 0.5f}, top = {sinf(turn) * lean, high, -cosf(turn) * lean};
	Slop_Board(Slop_Add(Slop_Sub(foot, across), top), Slop_Add(Slop_Add(foot, across), top), Slop_Sub(foot, across), Slop_Add(foot, across), m, segment);
}

// What a tree keeps the sun from: nobody sees it.
internal void Slop_TreeShade(struct SlopV3 c, float radius, s32 segment)
{
	struct SlopMaterial shade = Slop_Material(SLOP_TEX_JUNGLE, 1, 1, 1.0f);
	shade.flags = SLOP_BLOCK_HIDDEN;
	Slop_Board(Slop_Add(c, Slop_V3(radius, 0.0f, radius)), Slop_Add(c, Slop_V3(-radius, 0.0f, radius)), Slop_Add(c, Slop_V3(radius, 0.0f, -radius)),
	           Slop_Add(c, Slop_V3(-radius, 0.0f, -radius)), &shade, segment);
}

// A palm: a trunk that leans to the light, and a crown of fronds that hang.
internal void Slop_Palm(struct SlopV3 foot, float size, s32 seed, s32 segment)
{
	struct SlopMaterial bark = Slop_Material(SLOP_TEX_PALM_TRUNK, 6, 1, 1.05f), leaf = Slop_Material(SLOP_TEX_FROND, 2, 2, 1.0f);
	bark.flags = SLOP_BLOCK_NO_SHADOW;
	leaf.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED;
	const float way = Slop_Hash(seed, 1, 861) * 6.2832f, lean = (120.0f + 260.0f * Slop_Hash(seed, 2, 861)) * size,
	            tall = (820.0f + 260.0f * Slop_Hash(seed, 5, 861)) * size;
	const float tone = 0.94f + 0.30f * Slop_Hash(seed, 3, 861);
	const struct SlopV3 off = {cosf(way) * lean, 0.0f, sinf(way) * lean};
	struct SlopV3 line[3];
	float radius[3];
	Slop_Bend(Slop_Sub(foot, Slop_V3(0.0f, 60.0f, 0.0f)), Slop_Add(foot, Slop_V3(off.x * 0.8f, tall * 0.5f, off.z * 0.8f)),
	          Slop_Add(foot, Slop_V3(off.x, tall, off.z)), 46.0f * size, 28.0f * size, 24.0f * size, 3, line, radius);
	Slop_Tube(line, radius, 3, 1.0f, &bark, segment);
	const struct SlopV3 top = Slop_Add(line[2], Slop_V3(0.0f, 6.0f * size, 0.0f));
	const s32 fronds = 6;
	for (s32 k = 0; k < fronds; k++)
	{
		// Out, up a little, and down again under its own weight.
		const float a = way + ((float)k + 0.5f * Slop_Hash(seed, 20 + k, 861)) / (float)fronds * 6.2832f,
		            reach = (440.0f + 90.0f * Slop_Hash(seed, 40 + k, 861)) * size;
		const float rise = (110.0f + 90.0f * Slop_Hash(seed, 60 + k, 861)) * size, half = 142.0f * size, shade = tone * (0.90f + 0.18f * (float)(k & 1));
		const struct SlopV3 out = {cosf(a), 0.0f, sinf(a)}, side = {out.z, 0.0f, -out.x};
		struct SlopV3 p[9];
		for (s32 y = 0; y < 3; y++)
		{
			const float t = (float)y * 0.5f;
			const struct SlopV3 rib =
			    Slop_Add(top, Slop_Add(Slop_Mul(out, reach * (t - 0.12f * t * t)), Slop_V3(0.0f, rise * 4.0f * t * (1.0f - t) - 210.0f * size * t * t, 0.0f)));
			for (s32 x = 0; x < 3; x++)
			{
				// Both halves hang from the rib.
				p[y * 3 + x] = Slop_Add(rib, Slop_Add(Slop_Mul(side, half * (float)(x - 1)), Slop_V3(0.0f, (x == 1) ? 0.0f : -64.0f * size, 0.0f)));
			}
		}
		leaf.tint = Slop_Rgb(shade * 1.08f, shade * 1.10f, shade * 0.86f);
		Slop_Sheet(p, 3, 3, &leaf, segment);
	}
	Slop_TreeShade(top, 300.0f * size, segment);
}

// Taller, with a crown like a cloud, and creepers.
internal void Slop_JungleTree(struct SlopV3 foot, float size, s32 seed, s32 segment)
{
	struct SlopMaterial tree = Slop_Material(SLOP_TEX_JUNGLE_TREE, 2, 2, 1.0f);
	tree.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED;
	const float turn = Slop_Hash(seed, 1, 863) * 3.14f, tone = 0.92f + 0.36f * Slop_Hash(seed, 3, 863);
	tree.tint = Slop_Rgb(tone * (0.94f + 0.2f * Slop_Hash(seed, 4, 863)), tone, tone * 0.92f);
	for (s32 k = 0; k < 2; k++)
	{
		Slop_Card(Slop_Sub(foot, Slop_V3(0.0f, 40.0f, 0.0f)), turn + (float)k * 1.5708f, 1150.0f * size, 1500.0f * size, 0.0f, &tree, segment);
	}
	Slop_TreeShade(Slop_Add(foot, Slop_V3(0.0f, 1000.0f * size, 0.0f)), 330.0f * size, segment);
}

// Fronds straight out of the ground.
internal void Slop_Fern(struct SlopV3 foot, float size, s32 seed, s32 segment)
{
	struct SlopMaterial leaf = Slop_Material(SLOP_TEX_FROND, 2, 2, 1.0f);
	leaf.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED;
	const float turn = Slop_Hash(seed, 1, 865) * 6.28f, tone = 0.86f + 0.34f * Slop_Hash(seed, 2, 865);
	leaf.tint = Slop_Rgb(tone * 0.96f, tone, tone * 0.86f);
	for (s32 k = 0; k < 3; k++)
	{
		const float a = turn + (float)k * 2.0944f + 0.5f * Slop_Hash(seed, 5 + k, 865), reach = (210.0f + 60.0f * Slop_Hash(seed, 9 + k, 865)) * size,
		            half = 78.0f * size;
		const struct SlopV3 out = {cosf(a), 0.0f, sinf(a)}, side = {out.z, 0.0f, -out.x};
		struct SlopV3 p[9];
		for (s32 y = 0; y < 3; y++)
		{
			local_persist const float at[3][2] = {{0.04f, -0.10f}, {0.52f, 0.92f}, {1.00f, 0.62f}};
			const struct SlopV3 rib = Slop_Add(foot, Slop_Add(Slop_Mul(out, reach * at[y][0]), Slop_V3(0.0f, 210.0f * size * at[y][1], 0.0f)));
			for (s32 x = 0; x < 3; x++)
			{
				p[y * 3 + x] = Slop_Add(rib, Slop_Add(Slop_Mul(side, half * (float)(x - 1)), Slop_V3(0.0f, (x == 1) ? 0.0f : -34.0f * size, 0.0f)));
			}
		}
		Slop_Sheet(p, 3, 3, &leaf, segment);
	}
}

internal void Slop_Bush(struct SlopV3 foot, float size, enum SlopTexture texture, s32 seed, s32 segment)
{
	struct SlopMaterial m = Slop_Material(texture, 2, 2, 0.95f + 0.2f * Slop_Hash(seed, 2, 865));
	m.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED;
	const float turn = Slop_Hash(seed, 1, 865) * 3.14f;
	for (s32 k = 0; k < 2; k++)
	{
		Slop_Card(Slop_Sub(foot, Slop_V3(0.0f, 16.0f, 0.0f)), turn + (float)k * 1.5708f, 330.0f * size, 260.0f * size, 0.0f, &m, segment);
	}
}

// Somewhere beside the road, on the ground.
internal struct SlopV3 Slop_EggGround(float node, float side, float out, s32 *segment)
{
	struct SlopV3 p = Slop_Beside(node, side, out, 0.0f);
	const struct SlopLand land = Slop_LandAt(p.x, p.z);
	p.y = land.height;
	*segment = SlopCup_SpotAt(node, 0.0f).segment;
	return p;
}

internal void Slop_EggWoods(void)
{
	// Each stretch: from, to, side, how far out, how far apart, and how many of ten
	// are palms.
	local_persist const float stretch[][6] = {
	    {0.05f, 1.45f, 1.0f, 480.0f, 0.24f, 8.0f},     {0.05f, 0.75f, -1.0f, 560.0f, 0.24f, 8.0f},   {9.20f, 10.30f, 1.0f, 640.0f, 0.30f, 6.0f},
	    {9.30f, 11.00f, -1.0f, 330.0f, 0.42f, 10.0f},  {10.60f, 16.00f, 1.0f, 1150.0f, 0.30f, 3.0f}, {16.10f, 19.90f, 1.0f, 440.0f, 0.24f, 5.0f},
	    {31.00f, 35.60f, -1.0f, 500.0f, 0.36f, 7.0f},  {36.30f, 37.90f, -1.0f, 500.0f, 0.34f, 7.0f}, {39.60f, 45.00f, 1.0f, 1150.0f, 0.33f, 2.0f},
	    {40.20f, 44.80f, -1.0f, 1150.0f, 0.44f, 2.0f}, {45.40f, 49.90f, 1.0f, 420.0f, 0.24f, 5.0f},  {45.60f, 49.80f, -1.0f, 760.0f, 0.36f, 6.0f},
	    {46.00f, 49.50f, 1.0f, 900.0f, 0.30f, 2.0f},
	};
	s32 seed = 0, segment;
	for (s32 i = 0; i < (s32)len(stretch); i++)
	{
		const float *w = stretch[i];
		for (float t = w[0]; t < w[1]; t += w[4], seed++)
		{
			const float at = t + 0.10f * (Slop_Hash(seed, 1, 867) - 0.5f), out = w[3] + 420.0f * Slop_Hash(seed, 2, 867),
			            size = 0.80f + 0.45f * Slop_Hash(seed, 3, 867);
			const struct SlopV3 foot = Slop_EggGround(at, w[2], out, &segment);
			// The view of the egg from the start stays open.
			const float sight = fabsf(foot.x * 0.769f + foot.z * 0.639f), before = foot.x * 0.639f - foot.z * 0.769f;
			if (((before > 1500.0f) && (sight < 1500.0f - 0.06f * before) && (at > 3.0f)) || (foot.y < SLOP_WATER_Y + 20.0f) ||
			    (Slop_LandAt(foot.x, foot.z).road < 230.0f))
			{
				continue;
			}
			if (Slop_Hash(seed, 4, 867) * 10.0f < w[5])
			{
				Slop_Palm(foot, size, seed, segment);
			}
			else
			{
				Slop_JungleTree(foot, size, seed, segment);
			}
		}
	}
	SlopCup_Track()->also = SLOP_BLOCK_SMALL;
	// Ferns closer to the road: where from, where to, side, and how far apart.
	local_persist const float fern[][4] = {{0.10f, 1.10f, -1.0f, 0.17f},   {0.20f, 1.50f, 1.0f, 0.21f},    {9.40f, 11.80f, -1.0f, 0.24f},
	                                       {16.20f, 19.90f, 1.0f, 0.22f},  {16.30f, 19.90f, -1.0f, 0.31f}, {30.60f, 35.90f, -1.0f, 0.24f},
	                                       {36.20f, 39.40f, -1.0f, 0.22f}, {36.40f, 39.80f, 1.0f, 0.30f},  {45.30f, 50.60f, 1.0f, 0.22f},
	                                       {45.40f, 46.20f, -1.0f, 0.20f}, {49.20f, 50.80f, -1.0f, 0.20f}};
	for (s32 i = 0; i < (s32)len(fern); i++)
	{
		for (float t = fern[i][0]; t < fern[i][1]; t += fern[i][3] * (0.6f + 0.8f * Slop_Hash(seed, 1, 873)), seed++)
		{
			const struct SlopV3 foot = Slop_EggGround(t, fern[i][2], 230.0f + 190.0f * Slop_Hash(seed, 2, 873), &segment);
			if ((foot.y > SLOP_WATER_Y + 10.0f) && (Slop_LandAt(foot.x, foot.z).road > 170.0f))
			{
				Slop_Fern(foot, 0.75f + 0.7f * Slop_Hash(seed, 3, 873), seed, segment);
			}
		}
	}
	SlopCup_Track()->also = 0;
	// And the jungle on the hills all round.
	for (s32 i = 0; i < 150; i++)
	{
		const float a = ((float)i + 0.7f * Slop_Hash(i, 1, 869)) / 150.0f * 6.2832f;
		const float c = cosf(a), s = sinf(a), far = 1.0f / SLOP_MAX(fabsf(c) / 12900.0f, fabsf(s) / 15000.0f) + 900.0f * Slop_Hash(i, 2, 869);
		struct SlopV3 foot = {500.0f + c * far, 0.0f, 1700.0f + s * far};
		const struct SlopLand land = Slop_LandAt(foot.x, foot.z);
		foot.y = land.height;
		if ((land.road > 1300.0f) && (foot.y > SLOP_WATER_Y + 60.0f))
		{
			// These face the middle.
			struct SlopMaterial wood = Slop_Material(SLOP_TEX_JUNGLE_TREE, 1, 2, 0.78f + 0.24f * Slop_Hash(i, 3, 869));
			wood.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_LANDMARK;
			Slop_Card(Slop_Sub(foot, Slop_V3(0.0f, 240.0f, 0.0f)), a + 1.5708f, 1900.0f, 1500.0f + 500.0f * Slop_Hash(i, 4, 869), 0.0f, &wood, land.segment);
		}
	}
}

// ------------------------------------------------------------------ the nest

// How wide the egg is, so much of the way up.
internal float Slop_EggGirth(float up)
{
	// Thicker below the middle.
	const float a = acosf(Slop_Clamp(1.0f - 2.0f * up, -1.0f, 1.0f));
	return SLOP_EGG_WIDE * sinf(a) * (1.0f + 0.16f * cosf(a)) / 1.013f;
}

internal void Slop_EggNest(void)
{
	const s32 home = SlopCup_SpotAt(33.0f, 0.0f).segment;
	struct SlopMaterial twigs = Slop_Material(SLOP_TEX_TWIGS, 2, 2, 0.95f), stick = Slop_Material(SLOP_TEX_STICK, 2, 2, 1.0f), shade = twigs;
	twigs.flags = stick.flags = SLOP_BLOCK_LANDMARK;
	shade.flags = SLOP_BLOCK_HIDDEN;
	const float bowl[7][2] = {{820.0f, 380.0f},  {1010.0f, 640.0f}, {1190.0f, 800.0f}, {1390.0f, 790.0f},
	                          {1580.0f, 600.0f}, {1740.0f, 300.0f}, {1860.0f, -80.0f}};
	Slop_Lathe(Slop_V3(0.0f, 0.0f, 0.0f), bowl, 7, 20, false, &twigs, home);
	for (s32 i = 0; i < 54; i++)
	{
		// Whatever a very big bird could find.
		const float a = ((float)i + 0.6f * Slop_Hash(i, 1, 871)) / 54.0f * 6.2832f * 3.0f, r = 1180.0f + 430.0f * Slop_Hash(i, 2, 871);
		const float turn = a + 1.5708f + (Slop_Hash(i, 3, 871) - 0.5f) * 1.3f, reach = 420.0f + 430.0f * Slop_Hash(i, 4, 871),
		            tilt = 0.55f * (Slop_Hash(i, 5, 871) - 0.35f);
		const struct SlopV3 c = {cosf(a) * r, 800.0f - (r - 1180.0f) * 0.75f, sinf(a) * r}, way = {cosf(turn) * reach, tilt * reach, sinf(turn) * reach};
		struct SlopV3 line[3];
		float radius[3];
		const float thick = 26.0f + 34.0f * Slop_Hash(i, 6, 871);
		Slop_Bend(Slop_Sub(c, way), Slop_Add(c, Slop_V3(0.0f, 70.0f, 0.0f)), Slop_Add(c, way), thick, thick * 0.9f, thick * 0.4f, 3, line, radius);
		stick.tint = Slop_Rgb(0.75f + 0.4f * Slop_Hash(i, 7, 871), 0.72f + 0.36f * Slop_Hash(i, 7, 871), 0.70f + 0.34f * Slop_Hash(i, 7, 871));
		Slop_Tube(line, radius, 3, 1.0f, &stick, home);
	}
	// The egg is drawn elsewhere (SlopCupMirror.c); here it only casts its shadow.
	float ring[9][2];
	for (s32 k = 0; k < 9; k++)
	{
		const float up = 1.0f - (float)k / 8.0f;
		ring[k][0] = SLOP_MAX(Slop_EggGirth(up), 8.0f);
		ring[k][1] = SLOP_EGG_FOOT + up * SLOP_EGG_HIGH;
	}
	Slop_Lathe(Slop_V3(0.0f, 0.0f, 0.0f), ring, 9, 12, false, &shade, home);
}

// ------------------------------------------------------------------ the guitar

#define SLOP_STRINGS       6
#define SLOP_STRING_LIFT   34.0f
#define SLOP_STRING_PIECES 26

// Where each string is: its first corner, and how many there are across and along.
global_variable s32 s_slopStringVertex[SLOP_STRINGS];

// Across the guitar, the same on the neck and on the body.
internal float Slop_StringOut(s32 string)
{
	return ((float)string - 2.5f) * 172.0f;
}

internal struct SlopV3 Slop_StringPoint(s32 string, float part)
{
	const float node = Slop_NodeOfReach(Slop_Lerp(Slop_ReachOf(SLOP_NUT_NODE - 0.02f), Slop_ReachOf(SLOP_SADDLE_NODE - 0.02f), part));
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	struct SlopV3 p = Slop_At(&s, Slop_StringOut(string), 0.0f, 0.0f);
	// Straight from the nut to the saddle, whatever the wood does below.
	const float from = SlopCup_SpotAt(SLOP_NUT_NODE - 0.02f, 0.0f).pos.y, to = SlopCup_SpotAt(SLOP_SADDLE_NODE - 0.02f, 0.0f).pos.y;
	p.y = SLOP_MAX(Slop_Lerp(from, to, part) - 60.0f * sinf(part * 3.1416f), s.pos.y) + SLOP_STRING_LIFT;
	return p;
}

// Where they are while nobody touches them.
global_variable struct SlopV3 s_slopStringRest[SLOP_STRINGS][SLOP_STRING_PIECES * 3];

internal void Slop_GuitarStrings(void)
{
	for (s32 k = 0; k < SLOP_STRINGS; k++)
	{
		struct SlopMaterial wire = Slop_Material(SLOP_TEX_STRING, 2, 2, 1.0f);
		wire.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED;
		wire.sort = -2;
		const float half = 15.0f - 1.7f * (float)k;
		s_slopStringVertex[k] = SlopCup_Track()->vertCount;
		for (s32 i = 0; i < SLOP_STRING_PIECES; i++)
		{
			struct SlopV3 p[9];
			for (s32 y = 0; y < 3; y++)
			{
				// The first row is the far one.
				const struct SlopV3 at = Slop_StringPoint(k, ((float)i + (float)(2 - y) * 0.5f) / (float)SLOP_STRING_PIECES);
				s_slopStringRest[k][i * 3 + y] = at;
				for (s32 x = 0; x < 3; x++)
				{
					p[y * 3 + x] = Slop_Add(at, Slop_V3((float)(x - 1) * half * SLOP_GUITAR_DZ, 0.0f, (float)(x - 1) * half * -SLOP_GUITAR_DX));
				}
			}
			const float reach = Slop_Lerp(Slop_ReachOf(SLOP_NUT_NODE), Slop_ReachOf(SLOP_SADDLE_NODE), ((float)i + 0.5f) / (float)SLOP_STRING_PIECES);
			Slop_Sheet(p, 3, 3, &wire, SlopCup_SpotAt(Slop_NodeOfReach(reach), 0.0f).segment);
		}
	}
}

// The board with the frets: where the next note begins, counted from the nut.
internal float Slop_FretNode(s32 fret)
{
	const float nut = Slop_ReachOf(SLOP_NUT_NODE), saddle = Slop_ReachOf(SLOP_SADDLE_NODE);
	return Slop_NodeOfReach(nut + (saddle - nut) * (1.0f - powf(2.0f, -(float)fret / 12.0f)));
}

internal void Slop_GuitarFrets(void)
{
	struct SlopMaterial brass = Slop_Material(SLOP_TEX_FRET, 4, 1, 1.0f);
	brass.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_FLAT;
	for (s32 fret = 1; Slop_FretNode(fret) < SLOP_NECK_END - 0.06f; fret++)
	{
		const float node = Slop_FretNode(fret);
		const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
		struct SlopV3 p[5 * 3];
		for (s32 y = 0; y < 3; y++)
		{
			for (s32 x = 0; x < 5; x++)
			{
				p[y * 5 + x] = Slop_At(&s, ((float)x * 0.5f - 1.0f) * (s.half - 4.0f), (y == 1) ? 9.0f : 2.0f, (float)(1 - y) * 15.0f);
			}
		}
		Slop_Sheet(p, 5, 3, &brass, s.segment);
		// Mother-of-pearl eggs, where a guitar has its dots.
		const s32 place = fret % 12;
		if ((place == 3) || (place == 5) || (place == 7) || (place == 9) || (place == 0))
		{
			const float middle = Slop_NodeOfReach(0.5f * (Slop_ReachOf(Slop_FretNode(fret - 1)) + Slop_ReachOf(node)));
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_Texture(SLOP_TEX_INLAY, 2, 2, f & 1, f >> 1);
			}
			for (s32 k = -1; k <= 1; k++)
			{
				if ((place == 0) ? (k != 0) : (k == 0))
				{
					Slop_Decal(middle, (float)k * 0.42f, 96.0f, 122.0f, 4.0f, tex, 0, TERRAIN_NONE, SLOP_BLOCK_NO_SHADOW);
				}
			}
		}
	}
}

internal void Slop_EggGuitar(void)
{
	const struct SlopMaterial bone = Slop_Material(SLOP_TEX_FRET, 4, 1, 1.25f), wood = Slop_Material(SLOP_TEX_MAHOGANY, 4, 2, 1.0f),
	                          dark = Slop_Material(SLOP_TEX_ROSEWOOD, 4, 4, 0.9f);
	struct SlopMaterial inside = Slop_Material(SLOP_TEX_MAHOGANY, 4, 2, 0.55f), rose = Slop_Material(SLOP_TEX_ROSETTE, 1, 2, 1.0f);
	const struct SlopV3 way = {SLOP_GUITAR_DX, 0.0f, SLOP_GUITAR_DZ}, right = {SLOP_GUITAR_DZ, 0.0f, -SLOP_GUITAR_DX};
	struct SlopSpot s;

	// ---- head: three pegs a side
	for (s32 i = 0; i < 6; i++)
	{
		s = SlopCup_SpotAt(20.14f + 0.20f * (float)(i / 2), 0.0f);
		const float side = (i & 1) ? 1.0f : -1.0f;
		const struct SlopV3 peg = Slop_At(&s, side * (s.half + 165.0f), -70.0f, 0.0f);
		Slop_Box(peg, right, s_slopUp, way, 118.0f, 16.0f, 16.0f, &bone, s.segment, true);
		Slop_Box(Slop_Add(peg, Slop_Mul(right, side * 180.0f)), right, s_slopUp, way, 74.0f, 24.0f, 104.0f, &bone, s.segment, true);
		// And the post the string is wound around, clear of the road.
		Slop_Box(Slop_At(&s, side * (s.half + 64.0f), 60.0f, 0.0f), right, s_slopUp, way, 24.0f, 90.0f, 24.0f, &bone, s.segment, false);
	}
	Slop_GuitarFrets();
	Slop_GuitarStrings();

	// ---- the hole: a wall all round, and the dark below
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const struct SlopRow *middle = &r->row[s_slopHole];
	const float radius = 0.5f * (r->row[s_slopHole + SLOP_HOLE_ROWS].along - r->row[s_slopHole - SLOP_HOLE_ROWS].along);
	const float slope = (r->row[s_slopHole + SLOP_HOLE_ROWS].center.y - r->row[s_slopHole - SLOP_HOLE_ROWS].center.y) / (2.0f * radius);
	const s32 home = s_slopHole / 2;
	{
		enum
		{
			SIDES = 16
		};
		struct SlopV3 wall[3 * (SIDES + 1)], ring[3 * (SIDES + 1)];
		for (s32 k = 0; k <= SIDES; k++)
		{
			const float a = (float)k / SIDES * 6.2832f, across = cosf(a), along = sinf(a);
			for (s32 y = 0; y < 3; y++)
			{
				struct SlopV3 p = Slop_Add(middle->center, Slop_Add(Slop_Mul(right, across * radius * 1.01f), Slop_Mul(way, along * radius * 1.01f)));
				p.y += slope * along * radius + 1.0f - 230.0f * (float)y;
				wall[y * (SIDES + 1) + k] = p;
				const float out = radius * (1.0f + 0.13f * (float)(2 - y));
				p = Slop_Add(middle->center, Slop_Add(Slop_Mul(right, across * out), Slop_Mul(way, along * out)));
				p.y += slope * along * out + 5.0f;
				ring[y * (SIDES + 1) + k] = p;
			}
		}
		// Seen from within, and from above.
		Slop_Sheet(wall, SIDES + 1, 3, &inside, home);
		rose.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_FLAT;
		Slop_Sheet(ring, SIDES + 1, 3, &rose, home);
		u16 floor[9];
		for (s32 k = 0; k < 9; k++)
		{
			const float x = (float)(s_slopCorner[k] % 3 - 1) * radius * 1.1f, z = (float)(1 - s_slopCorner[k] / 3) * radius * 1.1f;
			struct SlopV3 p = Slop_Add(middle->center, Slop_Add(Slop_Mul(right, x), Slop_Mul(way, z)));
			p.y -= 400.0f;
			floor[k] = (u16)SlopCup_AddVertex(p, Slop_Rgb(0.22f, 0.17f, 0.15f));
		}
		void *tex[4];
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = SlopCup_Texture(SLOP_TEX_MAHOGANY, 2, 2, f & 1, f >> 1);
		}
		SlopCup_AddBlock(floor, tex, 0, TERRAIN_NONE, home, 0);
		SlopCup_AddCatcher(floor, home);
	}

	// ---- the bridge: the ramp is the road's own, this is what stands beside it
	s = SlopCup_SpotAt(SLOP_SADDLE_NODE - 0.10f, 0.0f);
	for (s32 k = -1; k <= 1; k += 2)
	{
		Slop_Box(Slop_At(&s, (float)k * 760.0f, 6.0f, 0.0f), right, s_slopUp, way, 220.0f, 66.0f, 150.0f, &dark, s.segment, false);
	}

	// ---- what it rests on: rocks in the bay under the neck
	struct SlopMaterial rock = Slop_Material(SLOP_TEX_BASALT, 4, 2, 0.95f);
	for (s32 i = 0; i < 3; i++)
	{
		s = SlopCup_SpotAt(21.6f + 1.25f * (float)i, 0.0f);
		const float high = s.pos.y - 330.0f - SLOP_WATER_Y, wide = 380.0f + 60.0f * (float)i;
		const float body[5][2] = {{wide * 0.4f, high}, {wide * 0.8f, high * 0.82f}, {wide, high * 0.45f}, {wide * 1.12f, 40.0f}, {wide * 1.2f, -220.0f}};
		Slop_Lathe(Slop_V3(s.pos.x, SLOP_WATER_Y, s.pos.z), body, 5, 8, false, &rock, s.segment);
	}
	// And its back, which nobody looks at for long.
	for (s32 i = 0; i < 4; i++)
	{
		const struct SlopSpot a = SlopCup_SpotAt(SLOP_NECK_END + 0.05f + 1.45f * (float)i, 0.0f),
		                      b = SlopCup_SpotAt(SLOP_NECK_END + 0.05f + 1.45f * (float)(i + 1), 0.0f);
		Slop_Board(Slop_At(&a, -a.half * 0.92f, -545.0f, 0.0f), Slop_At(&a, a.half * 0.92f, -545.0f, 0.0f), Slop_At(&b, -b.half * 0.92f, -545.0f, 0.0f),
		           Slop_At(&b, b.half * 0.92f, -545.0f, 0.0f), &wood, a.segment);
	}
}

// ------------------------------------------------------------------ huts

// Walls or roofs all round, so many sides to a hut, one of them square to the front.
// ring: how wide and how high, from the top down.
#define SLOP_HUT_SIDES 8

internal void Slop_Around(struct SlopV3 foot, float turn, const float (*ring)[2], s32 rings, const struct SlopMaterial *m, s32 segment)
{
	struct SlopV3 p[5 * (SLOP_HUT_SIDES + 1)];
	for (s32 r = 0; r < rings; r++)
	{
		for (s32 k = 0; k <= SLOP_HUT_SIDES; k++)
		{
			const float a = turn + ((float)k + 0.5f) / SLOP_HUT_SIDES * 6.2831853f;
			p[r * (SLOP_HUT_SIDES + 1) + k] = Slop_Add(foot, Slop_V3(sinf(a) * ring[r][0], ring[r][1], cosf(a) * ring[r][0]));
		}
	}
	Slop_Sheet(p, SLOP_HUT_SIDES + 1, rings, m, segment);
}

// Round, on short stilts, under a hat of straw with an egg on top. The door is where
// it is turned to.
internal void Slop_Hut(struct SlopV3 foot, float turn, float wide, float high, float stilts, s32 segment)
{
	const struct SlopV3 f = {sinf(turn), 0.0f, cosf(turn)}, r = {-f.z, 0.0f, f.x}; // right, looking along f
	const struct SlopMaterial wall = Slop_Material(SLOP_TEX_BAMBOO, 2, 2, 1.0f), post = Slop_Material(SLOP_TEX_CANE, 2, 2, 0.8f),
	                          floor = Slop_Material(SLOP_TEX_PLANK, 4, 4, 0.9f), step = Slop_Material(SLOP_TEX_PLANK, 2, 2, 1.0f);
	struct SlopMaterial roof = Slop_Material(SLOP_TEX_THATCH, 2, 2, 1.05f), door = Slop_Material(SLOP_TEX_HUT_DOOR, 2, 2, 1.0f),
	                    window = Slop_Material(SLOP_TEX_HUT_WINDOW, 2, 2, 1.0f), shell = Slop_Material(SLOP_TEX_SHELL, 4, 4, 1.05f);
	roof.flags = SLOP_BLOCK_DOUBLE_SIDED;
	door.sort = window.sort = -4;
	const float base = stilts, flat = wide * 0.9239f; // from the middle to the middle of a side
	for (s32 k = 0; k < 4; k++)
	{
		const float a = turn + 0.7854f + 1.5708f * (float)k;
		Slop_Box(Slop_Add(foot, Slop_V3(sinf(a) * wide * 0.80f, base * 0.5f - 60.0f, cosf(a) * wide * 0.80f)), r, s_slopUp, f, 15.0f, base * 0.5f + 60.0f,
		         15.0f, &post, segment, false);
	}
	const float deck[3][2] = {{wide * 1.16f, base + 12.0f}, {wide * 1.18f, base - 2.0f}, {wide * 1.10f, base - 16.0f}},
	            boards[3][2] = {{wide * 0.6f, base + 12.0f}, {wide * 0.9f, base + 12.0f}, {wide * 1.16f, base + 12.0f}},
	            side[3][2] = {{wide * 0.96f, base + high}, {wide, base + high * 0.5f}, {wide, base}};
	Slop_Around(foot, turn, deck, 3, &floor, segment);
	Slop_Around(foot, turn, boards, 3, &floor, segment);
	Slop_Around(foot, turn, side, 3, &wall, segment);
	const float hat[5][2] = {{8.0f, base + high + wide * 1.30f},
	                         {wide * 0.36f, base + high + wide * 0.78f},
	                         {wide * 0.80f, base + high + wide * 0.34f},
	                         {wide * 1.24f, base + high + wide * 0.02f},
	                         {wide * 1.40f, base + high - wide * 0.24f}};
	Slop_Around(foot, turn, hat, 5, &roof, segment);
	const float egg[5][2] = {{1.0f, 96.0f}, {22.0f, 80.0f}, {33.0f, 46.0f}, {26.0f, 16.0f}, {8.0f, -6.0f}};
	Slop_Lathe(Slop_Add(foot, Slop_V3(0.0f, base + high + wide * 1.24f, 0.0f)), egg, 5, 6, false, &shell, segment);
	// Door in front, windows to both sides, and steps up to it.
	for (s32 k = -1; k <= 1; k++)
	{
		const float a = turn + 1.5708f * (float)k, half = (k == 0) ? 62.0f : wide * 0.36f, low = base + ((k == 0) ? 12.0f : high * 0.22f),
		            top = base + ((k == 0) ? SLOP_MIN(high - 20.0f, 236.0f) : high * 0.22f + wide * 0.72f);
		const struct SlopV3 out = {sinf(a), 0.0f, cosf(a)}, along = {out.z, 0.0f, -out.x}, mid = Slop_Add(foot, Slop_Mul(out, flat + 7.0f));
		// Seen from outside, along points to the right.
		Slop_Board(Slop_Add(Slop_Sub(mid, Slop_Mul(along, half)), Slop_V3(0.0f, top, 0.0f)),
		           Slop_Add(Slop_Add(mid, Slop_Mul(along, half)), Slop_V3(0.0f, top, 0.0f)),
		           Slop_Add(Slop_Sub(mid, Slop_Mul(along, half)), Slop_V3(0.0f, low, 0.0f)),
		           Slop_Add(Slop_Add(mid, Slop_Mul(along, half)), Slop_V3(0.0f, low, 0.0f)), (k == 0) ? &door : &window, segment);
	}
	for (s32 k = 0; (k < 3) && (base > 50.0f) && (base < 150.0f); k++)
	{
		const float t = ((float)k + 0.5f) / 3.0f;
		Slop_Box(Slop_Add(foot, Slop_Add(Slop_Mul(f, wide * 1.12f + 130.0f * (1.0f - t)), Slop_V3(0.0f, base * t - 10.0f, 0.0f))), r, s_slopUp, f, 66.0f, 8.0f,
		         24.0f, &step, segment, false);
	}
}

// The far half of the long houses' roofs, and the walls under them.
internal void Slop_LongHouseBack(float from, float to, float side)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const struct SlopMaterial red = Slop_Material(SLOP_TEX_BAMBOO, 4, 2, 0.95f), roof = Slop_Material(SLOP_TEX_THATCH, 2, 2, 1.0f);
	for (s32 i = 0; i + 2 < r->rows; i += 2)
	{
		if ((r->row[i].t < from - SLOP_SAME) || (r->row[i + 2].t > to + SLOP_SAME) || r->row[i + 1].upright)
		{
			continue;
		}
		struct SlopV3 p[2][3]; // ridge, eave, foot
		for (s32 k = 0; k < 2; k++)
		{
			const struct SlopRow *row = &r->row[i + k * 2];
			local_persist const float at[3][2] = {{560.0f, 860.0f}, {1040.0f, 520.0f}, {1010.0f, -120.0f}};
			for (s32 n = 0; n < 3; n++)
			{
				p[k][n] = Slop_Add(row->center, Slop_Add(Slop_Mul(row->right, side * (row->half + at[n][0])), Slop_V3(0.0f, at[n][1], 0.0f)));
			}
		}
		const s32 a = (side > 0.0f) ? 0 : 1, b = a ^ 1; // seen from outside
		Slop_Board(p[a][0], p[b][0], p[a][1], p[b][1], &roof, i / 2);
		Slop_Board(p[a][1], p[b][1], p[a][2], p[b][2], &red, i / 2);
	}
}

// ------------------------------------------------------------------ everything

internal void Slop_EggVillage(void);
internal void Slop_Totem(struct SlopV3 foot, float turn, s32 heads, float size, s32 segment);

internal void Slop_EggScenery(void)
{
	struct SlopSpot s;

	Slop_EggShore();
	Slop_EggLand();
	Slop_EggLake();
	Slop_EggNest();
	Slop_EggGuitar();
	Slop_EggWoods();
	Slop_EggVillage();

	// ---- start: a totem on each side for the banner
	s = SlopCup_SpotAt(SLOP_BANNER_NODE, 0.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Totem(Slop_At(&s, (float)side * (s.half + 210.0f), -30.0f, 0.0f), atan2f(-s.forward.x, -s.forward.z), 3, 1.22f, s.segment);
	}
	Slop_StartBanner();

	// ---- fences, wherever there is open country, and what nobody sees beside the drops
	Slop_EggFence(0.0f, 3.35f, 1.0f, 90.0f, true);
	Slop_EggFence(0.0f, 4.20f, -1.0f, 90.0f, true);
	Slop_EggFence(9.05f, 10.50f, -1.0f, 150.0f, true);
	Slop_EggFence(10.80f, 15.50f, -1.0f, 150.0f, false);
	Slop_JettyCorner();
	Slop_EggFence(16.10f, SLOP_GUITAR_FROM, -1.0f, -56.0f, true);
	Slop_EggFence(16.00f, SLOP_GUITAR_FROM, 1.0f, -56.0f, true);
	Slop_EggFence(SLOP_GUITAR_TO, 39.60f, -1.0f, 150.0f, true);
	Slop_EggFence(SLOP_NEST_TO, 40.30f, 1.0f, 150.0f, true);
	Slop_EggFence(45.00f, 51.00f, -1.0f, 150.0f, true);
	Slop_EggFence(46.10f, 51.00f, 1.0f, 150.0f, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Guard(SLOP_GUITAR_FROM, SLOP_GUITAR_TO, (float)side);
		Slop_LongHouseBack(6.85f, 9.05f, (float)side);
	}

	// ---- boosts
	Slop_BoostPads(4.62f, 1);
	Slop_BoostPads(12.40f, 1);
	// On the bridge for whoever makes the jump, on the half the big snake leaves alone.
	Slop_BoostPad(SLOP_ON_SIDE_ROAD(2, 0.58f), 0.42f, 1);
	Slop_BoostPads(20.45f, 1);
	Slop_BoostPads(29.95f, 1);
	Slop_BoostPads(40.75f, 1);
	Slop_SortFlat();
}

// ------------------------------------------------------------------ the light

// Noon.
global_variable const struct SlopDaylight s_slopEggSun = {
    .below = {0.28f, 0.33f, 0.22f},
    .horizon = {0.52f, 0.62f, 0.72f},
    .zenith = {0.40f, 0.56f, 0.82f},
    .close = {0.24f, 0.28f, 0.20f},
    .away = {0.42f, 0.50f, 0.42f},
    .sun = {0.94f, 0.82f, 0.58f},
    .azimuth = 150.0f,
    .elevation = 48.0f,
    .sky = {{0.42f, 0.56f, 0.50f},
            {0.86f, 0.94f, 0.90f},
            {0.62f, 0.84f, 0.96f},
            {0.42f, 0.70f, 0.94f},
            {0.28f, 0.56f, 0.88f},
            {0.20f, 0.44f, 0.80f},
            {0.16f, 0.36f, 0.72f}},
    .cloud = {1.00f, 1.00f, 0.98f},
    .clouds = 0.62f,
    .hillLit = {0.36f, 0.52f, 0.42f},
    .hillDark = {0.20f, 0.36f, 0.36f},
    .hills = 0.0f,
    .top = {0.22f, 0.48f, 0.84f},
    .middle = {0.52f, 0.78f, 0.95f},
    .low = {0.86f, 0.94f, 0.90f},
    .ground = {0.36f, 0.52f, 0.40f},
};

// Grey from one end to the other, and it pours.
global_variable const struct SlopDaylight s_slopEggRain = {
    .below = {0.17f, 0.21f, 0.18f},
    .horizon = {0.52f, 0.58f, 0.64f},
    .zenith = {0.50f, 0.56f, 0.64f},
    .close = {0.17f, 0.20f, 0.18f},
    .away = {0.32f, 0.37f, 0.37f},
    .sun = {0.10f, 0.11f, 0.12f},
    .azimuth = 150.0f,
    .elevation = 60.0f,
    .sky = {{0.34f, 0.40f, 0.40f},
            {0.66f, 0.72f, 0.74f},
            {0.54f, 0.61f, 0.66f},
            {0.44f, 0.51f, 0.58f},
            {0.37f, 0.44f, 0.51f},
            {0.32f, 0.38f, 0.45f},
            {0.28f, 0.34f, 0.41f}},
    .cloud = {0.30f, 0.35f, 0.42f},
    .clouds = 0.55f,
    .top = {0.32f, 0.38f, 0.45f},
    .middle = {0.50f, 0.57f, 0.63f},
    .low = {0.66f, 0.72f, 0.74f},
    .ground = {0.26f, 0.32f, 0.30f},
};

// A thunderstorm, with the sun going down under it.
global_variable const struct SlopDaylight s_slopEggStorm = {
    .below = {0.22f, 0.19f, 0.20f},
    .horizon = {0.68f, 0.50f, 0.42f},
    .zenith = {0.36f, 0.37f, 0.50f},
    .close = {0.20f, 0.18f, 0.20f},
    .away = {0.36f, 0.30f, 0.31f},
    .sun = {1.10f, 0.58f, 0.24f},
    .azimuth = 28.0f,
    .elevation = 15.0f,
    .sky = {{0.32f, 0.18f, 0.20f},
            {1.00f, 0.64f, 0.26f},
            {0.42f, 0.24f, 0.32f},
            {0.23f, 0.19f, 0.30f},
            {0.17f, 0.16f, 0.27f},
            {0.13f, 0.13f, 0.24f},
            {0.10f, 0.10f, 0.20f}},
    .cloud = {0.13f, 0.12f, 0.20f},
    .clouds = 0.85f,
    .top = {0.16f, 0.15f, 0.27f},
    .middle = {0.40f, 0.23f, 0.31f},
    .low = {1.00f, 0.56f, 0.27f},
    .ground = {0.28f, 0.17f, 0.21f},
};

global_variable const struct SlopDaylight *const s_slopEggWeather[SLOP_WEATHERS] = {&s_slopEggSun, &s_slopEggRain, &s_slopEggStorm};

global_variable const struct SlopMirror s_slopEggMirror = {
    .foot = {0.0f, SLOP_EGG_FOOT, 0.0f}, .high = SLOP_EGG_HIGH, .girth = Slop_EggGirth, .crack = 0.55f, .lift = 420.0f, .lean = {1.0f, 0.0f, 0.0f}};

// The first goes into the guitar, and wakes it up.
internal struct SlopV3 Slop_EggStrike(u32 number)
{
	local_persist const float places[5][2] = {{4200.0f, 9400.0f}, {-9200.0f, 7600.0f}, {9800.0f, -5200.0f}, {-1500.0f, 15800.0f}, {-11800.0f, -3400.0f}};
	if (number == 0)
	{
		return Slop_Add(SlopCup_SpotAt(SLOP_NUT_NODE, 0.0f).pos, Slop_V3(0.0f, 60.0f, 0.0f));
	}
	const float *p = places[number % 5u];
	return Slop_V3(p[0], SLOP_WATER_Y, p[1]);
}

global_variable const float s_slopEggShow[] = {0.4f, 6.4f, 11.4f, 15.6f, 21.4f, 26.6f, 30.6f};

#endif
