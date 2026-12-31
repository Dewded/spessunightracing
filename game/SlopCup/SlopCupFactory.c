#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 2, "Slop Factory": where it goes and what stands around it. The
// lap follows one thing from the ladle to the lorry, and crosses over itself.
// The machines and those who work them are in SlopCupFactoryCast.c.

#if defined(CTR_NATIVE)

#define SLOP_SLAG_Y         -1000.0f // the slag everything stands in
#define SLOP_LINE_SPEED     0.41f    // of the production line, in units a millisecond

// The line runs with the karts first, and comes towards them later. It is as wide as
// the road, and what lies on it goes to the left and to the right of the middle by turns.
#define SLOP_LINE_LANE      330.0f
#define SLOP_LINE_FROM      9.90f
#define SLOP_LINE_TO        13.42f
#define SLOP_BACK_FROM      28.95f
#define SLOP_BACK_TO        31.85f

// Where things come out of the wall and go back into it, and where they stop on the way.
#define SLOP_HATCH_IN       10.02f
#define SLOP_HATCH_OUT      13.34f
#define SLOP_HATCH_BACK_IN  31.60f
#define SLOP_HATCH_BACK_OUT 29.14f
#define SLOP_LINE_REACH     980.0f
#define SLOP_RAM_LEFT       30.90f
#define SLOP_RAM_RIGHT      29.90f
#define SLOP_RAM_HIGH       118.0f

// The leak test: a rail along the left wall.
#define SLOP_RAIL_FROM      18.80f
#define SLOP_RAIL_TO        20.06f
#define SLOP_RAIL_IN        112.0f // from the wall
#define SLOP_RAIL_HIGH      165.0f // of the foot of a cup that hangs from it
#define SLOP_RAIL_OVER      300.0f // from there up to the rail
#define SLOP_TEST_NODE      19.14f

#define SLOP_BATH_HIGH      210.0f
#define SLOP_WHEEL_UP       410.0f // its middle, over the platform

// Great wheels that turn beside the road.
struct SlopCogPlace
{
	float node, side, out, up, size, turn, way;
};

global_variable const struct SlopCogPlace s_slopCogs[3] = {
    {3.05f, -1.0f, 620.0f, 330.0f, 1.0f, 0.0f, 1.0f},
    {3.52f, -1.0f, 640.0f, 520.0f, 1.0f, 0.24f, -1.0f},
    {26.55f, 1.0f, 640.0f, 260.0f, 1.25f, 0.0f, 1.0f},
};

// ------------------------------------------------------------------ the lap

// As on a map: east to the right. (In the game x runs the other way.)
#define PLACE(east, north, half) {-(east), north, half}

global_variable const struct SlopPlace s_slopFactoryLap[] = {
    PLACE(-4000, -9000, 780), PLACE(-1600, -9000, 800),                                                     // start line
    PLACE(500, -9100, 800),   PLACE(2600, -8900, 780),  PLACE(4600, -8200, 760),  PLACE(6200, -6900, 760),  // round the furnace
    PLACE(7200, -5100, 760),  PLACE(7400, -3000, 760),                                                      // casting
    PLACE(6900, -1000, 740),  PLACE(5600, 600, 740),                                                        // the slop gap
    PLACE(3700, 1300, 780),   PLACE(1600, 1500, 800),   PLACE(-500, 1600, 800),   PLACE(-2600, 1800, 800),  // with the line
    PLACE(-4700, 2200, 780),  PLACE(-6600, 3200, 760),                                                      // the first drop
    PLACE(-7700, 4900, 760),  PLACE(-7700, 7000, 760),  PLACE(-6600, 8800, 760),                            // stems
    PLACE(-4700, 9600, 760),  PLACE(-2600, 9700, 780),                                                      // the leak test
    PLACE(-700, 8600, 760),   PLACE(1100, 7600, 740),   PLACE(3100, 7500, 740),   PLACE(4900, 8500, 740),   // along the vat
    PLACE(7400, 8700, 740),   PLACE(8000, 6800, 740),   PLACE(6800, 5200, 740),   PLACE(5200, 4000, 760),   // up
    PLACE(3600, 2700, 780),   PLACE(2000, 1400, 780),   PLACE(400, 100, 780),     PLACE(-1200, -1200, 780), // against the line
    PLACE(-2800, -2500, 780), PLACE(-4500, -3700, 740), PLACE(-6200, -4900, 760),                           // the big drop, gold
    PLACE(-7000, -6700, 740), PLACE(-6000, -8400, 760),                                                     // shipping
};

#undef PLACE

global_variable const struct SlopHeight s_slopFactoryHeights[] = {
    {1.00f, 0, 0.00f},      {4.80f, 0, 0.00f},     {5.60f, 70, 0.09f},    {6.40f, 200, 0.06f},    {7.00f, 260, 0.02f},    {7.45f, 300, 0.10f},
    {7.76f, 445, 0.36f},    {7.91f, 280, -0.10f},  {8.40f, 270, 0.02f},   {9.10f, 470, 0.14f},    {9.70f, 560, 0.03f},    {13.45f, 790, 0.04f},
    {13.70f, 820, 0.08f},   {14.00f, 930, 0.32f},  {14.00f, 330, -0.24f}, {14.60f, 130, -0.10f},  {15.30f, 60, 0.00f},    {16.40f, 0, -0.04f},
    {17.20f, -60, 0.00f},   {18.40f, 40, 0.04f},   {19.00f, 60, 0.00f},   {20.15f, 60, 0.00f},    {20.45f, 150, 0.34f},   {20.45f, -40, -0.22f},
    {21.20f, -210, -0.06f}, {22.20f, -250, 0.00f}, {23.00f, -190, 0.06f}, {24.00f, 0, 0.12f},     {24.55f, 150, 0.30f},   {24.68f, 120, -0.18f},
    {25.20f, 150, 0.14f},   {26.00f, 560, 0.24f},  {27.00f, 1070, 0.25f}, {28.00f, 1610, 0.23f},  {28.55f, 1840, 0.16f},  {28.95f, 1890, 0.03f},
    {31.80f, 2050, 0.03f},  {32.10f, 2090, 0.10f}, {32.35f, 2200, 0.34f}, {32.35f, 1480, -0.30f}, {33.00f, 1160, -0.18f}, {33.55f, 960, 0.02f},
    {33.75f, 1020, 0.30f},  {33.90f, 960, -0.24f}, {34.60f, 600, -0.14f}, {35.20f, 440, -0.04f},  {36.30f, 400, 0.00f},   {36.85f, 420, 0.04f},
    {37.10f, 500, 0.30f},   {37.10f, 160, -0.16f}, {37.60f, 20, -0.06f},  {38.00f, 0, 0.00f},     {39.00f, 0, 0.00f},
};

global_variable const struct SlopPit s_slopFactoryPits[] = {
    {7.76f, 7.91f, 0, 0, true},
};

#define LOOK(t, left, right, road, blend, face) {t, SLOP_SIDE_##left, SLOP_SIDE_##right, SLOP_ROAD_##road, blend, SLOP_TEX_##face}

global_variable const struct SlopLook s_slopFactoryLooks[] = {
    LOOK(1.00f, GANTRY, YARD, FLOOR, 0.0f, PLATE),    LOOK(2.30f, GANTRY, PLANT, DECK, 0.0f, PLATE),    LOOK(6.10f, GANTRY, GANTRY, DECK, 0.20f, PLATE),
    LOOK(8.35f, WORKS, WORKS, DECK, 0.0f, PANEL_A),   LOOK(9.55f, PLANT, GANTRY, DECK, 0.0f, PANEL_A),  LOOK(14.00f, GANTRY, GANTRY, DECK, 0.0f, PLATE),
    LOOK(16.70f, PLANT, GANTRY, DECK, 0.20f, PLATE),  LOOK(18.70f, WORKS, WORKS, DECK, 0.0f, PANEL_B),  LOOK(20.15f, GANTRY, GANTRY, DECK, 0.0f, PANEL_B),
    LOOK(24.68f, PLANT, GANTRY, DECK, 0.0f, PLATE),   LOOK(28.00f, GANTRY, GANTRY, DECK, 0.20f, PLATE), LOOK(33.20f, GANTRY, PLANT, DECK, 0.20f, PLATE),
    LOOK(34.15f, GANTRY, GANTRY, DECK, 0.20f, PLATE), LOOK(36.32f, WORKS, WORKS, DECK, 0.0f, PANEL_A),  LOOK(37.10f, GANTRY, GANTRY, FLOOR, 0.0f, BRICK_A),
    LOOK(38.30f, GANTRY, YARD, FLOOR, 0.20f, PLATE),
};

#undef LOOK

// Straight over the slag instead of round by the vat, with some of it missing.
global_variable const struct SlopHeight s_slopSpanHeights[] = {{0.20f, 40, 0.06f}, {6.0f / 14.0f, 210, 0.36f}, {8.0f / 14.0f, 70, 0.04f}, {0.80f, 150, 0.04f}};

// Round the line, for those who would rather not meet it.
global_variable const struct SlopHeight s_slopCatwalkHeights[] = {{0.30f, 1900, 0.00f}, {0.50f, 1960, 0.06f}, {0.75f, 2020, 0.02f}};

global_variable const struct SlopBranchPlan s_slopFactoryBranches[] = {
    {20.60f, 24.05f, -1, 3, 14, false, 380, SLOP_SIDE_GANTRY, SLOP_ROAD_DECK, s_slopSpanHeights, len(s_slopSpanHeights), 6.0f / 14.0f, 8.0f / 14.0f, 0.45f,
     false},
    {28.35f, 31.45f, 1, 3, 15, false, 330, SLOP_SIDE_GANTRY, SLOP_ROAD_DECK, s_slopCatwalkHeights, len(s_slopCatwalkHeights), 0.0f, 0.0f, 1.0f, false},
};

internal s32 Slop_FactoryBelt(float t)
{
	return ((t > SLOP_LINE_FROM - 0.12f) && (t < SLOP_LINE_TO + 0.12f)) ? 1 : (((t > SLOP_BACK_FROM) && (t < SLOP_BACK_TO)) ? -1 : 0);
}

// Glowing slop on the road: whoever drives through it goes round.
struct SlopStain
{
	float node, side, size;
};

global_variable const struct SlopStain s_slopStains[] = {
    {3.55f, 0.42f, 170.0f},  {5.05f, -0.40f, 180.0f},  {8.75f, 0.05f, 170.0f},   {15.35f, -0.36f, 180.0f}, {17.55f, 0.40f, 170.0f},
    {21.35f, 0.30f, 180.0f}, {21.95f, -0.46f, 170.0f}, {22.75f, 0.12f, 190.0f},  {23.45f, 0.62f, 160.0f},  {26.45f, -0.42f, 170.0f},
    {27.45f, 0.36f, 170.0f}, {34.55f, 0.34f, 180.0f},  {35.65f, -0.40f, 170.0f},
};

// Three lines: on the belts right through the middle and close to both walls, where nothing
// lies, and round what is spilled.
internal float Slop_FactoryLane(const struct SlopRow *row, s32 lane)
{
	local_persist const float beside[3] = {-0.81f, 0.0f, 0.81f};
	const float t = row->t;
	float side = ((float)lane - 1.0f) * 0.46f;
	const float with = Slop_Step(SLOP_LINE_FROM - 0.9f, SLOP_LINE_FROM - 0.2f, t) * (1.0f - Slop_Step(SLOP_LINE_TO + 0.1f, SLOP_LINE_TO + 0.5f, t));
	const float back = Slop_Step(SLOP_BACK_FROM - 0.9f, SLOP_BACK_FROM - 0.2f, t) * (1.0f - Slop_Step(SLOP_BACK_TO + 0.05f, SLOP_BACK_TO + 0.4f, t));
	side = Slop_Lerp(side, beside[lane], SLOP_MAX(with, back));
	for (s32 i = 0; i < (s32)len(s_slopStains); i++)
	{
		const struct SlopStain *s = &s_slopStains[i];
		const float near = 1.0f - Slop_Step(0.10f, 0.42f, fabsf(t - s->node)), clear = (s->size * 0.80f + 95.0f) / row->half;
		if ((near > 0.0f) && (fabsf(side - s->side) < clear))
		{
			// To the side with more room.
			const float away = ((side > s->side) != (fabsf(s->side + ((side > s->side) ? clear : -clear)) > 0.86f)) ? 1.0f : -1.0f;
			side = Slop_Lerp(side, Slop_Clamp(s->side + away * clear, -0.86f, 0.86f), near);
		}
	}
	return side;
}

// ------------------------------------------------------------------ things to pick up

#define ROW_OF_FOUR(at) \
	{SLOP_ITEM_WEAPON, 0, at, -0.60f, 0}, {SLOP_ITEM_WEAPON, 0, at, -0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.20f, 0}, {SLOP_ITEM_WEAPON, 0, at, 0.60f, 0}
#define ROW_OF_THREE(at, side) {SLOP_ITEM_FRUIT, 0, at, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.12f, side, 0}, {SLOP_ITEM_FRUIT, 0, at + 0.24f, side, 0}

global_variable const struct SlopItemPlan s_slopFactoryItems[] = {
    ROW_OF_FOUR(4.45f),
    ROW_OF_FOUR(15.85f),
    ROW_OF_FOUR(25.30f),
    ROW_OF_FOUR(34.20f),
    // Fruit crates over the slag, and on the catwalk.
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.26f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.70f, -0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.70f, 0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 2, 0.50f, 0.0f, 0},
    ROW_OF_THREE(1.35f, -0.45f),
    ROW_OF_THREE(10.60f, 0.0f),
    ROW_OF_THREE(17.05f, -0.40f),
    ROW_OF_THREE(26.90f, 0.40f),
    ROW_OF_THREE(35.95f, 0.50f),
    {SLOP_ITEM_BANNER, 0, SLOP_BANNER_NODE, 0.0f, 0},
};

#undef ROW_OF_FOUR
#undef ROW_OF_THREE

// ------------------------------------------------------------------ building blocks

global_variable const struct SlopV3 s_slopUp = {0.0f, 1.0f, 0.0f};

// Beside the road: this far out from its edge, on the left (-1) or right (1).
internal struct SlopV3 Slop_Beside(float node, float side, float out, float up)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	struct SlopSpot flat = s;
	flat.forward = Slop_Flatten(s.forward);
	return Slop_At(&flat, side * (s.half + out), up, 0.0f);
}

// Something turned on a lathe: how wide it is at each height, from the top down.
// (Both counts odd.)
internal void Slop_Lathe(struct SlopV3 c, const float (*ring)[2], s32 rings, s32 sides, b32 inside, const struct SlopMaterial *m, s32 segment)
{
	struct SlopV3 p[13 * 25];
	for (s32 r = 0; r < rings; r++)
	{
		for (s32 k = 0; k <= sides; k++)
		{
			const float a = (float)(inside ? k : (sides - k)) / (float)sides * 6.2831853f;
			p[r * (sides + 1) + k] = Slop_Add(c, Slop_V3(cosf(a) * ring[r][0], ring[r][1], sinf(a) * ring[r][0]));
		}
	}
	Slop_Sheet(p, sides + 1, rings, m, segment);
}

// A round pool, seen from above.
internal void Slop_Pool(struct SlopV3 c, float radius, s32 pieces, enum SlopTexture still, b32 slop, u16 flags, s32 segment)
{
	const s32 n = pieces * 2 + 1;
	u16 index[17][17];
	for (s32 z = 0; z < n; z++)
	{
		for (s32 x = 0; x < n; x++)
		{
			const float u = (float)x / (float)pieces - 1.0f, v = (float)z / (float)pieces - 1.0f;
			const struct SlopV3 out = {u * sqrtf(1.0f - v * v * 0.5f) * radius, 0.0f, v * sqrtf(1.0f - u * u * 0.5f) * radius};
			// It is stirred: arms of light and dark, wound around the middle.
			const float r = hypotf(out.x, out.z) / radius, arm = 0.5f + 0.5f * sinf(3.0f * atan2f(out.z, out.x) + 5.5f * r);
			const float tone = (0.52f + 0.50f * arm) * (1.0f - 0.35f * r * r);
			const struct SlopRgb stirred = {tone * 0.86f, tone, tone * 1.12f};
			index[z][x] = (u16)SlopCup_AddVertex(Slop_Add(c, out), slop ? stirred : Slop_Rgb(1.0f, 1.0f, 1.0f));
		}
	}
	for (s32 z = 0; z + 2 < n; z += 2)
	{
		for (s32 x = 0; x + 2 < n; x += 2)
		{
			// Looking along +z, +x is on the left.
			const u16 v[9] = {index[z + 2][x + 2], index[z + 2][x],     index[z][x + 2], index[z][x],    index[z + 2][x + 1],
			                  index[z + 1][x + 2], index[z + 1][x + 1], index[z + 1][x], index[z][x + 1]};
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = slop ? SlopCup_FlowingTexture(SLOP_TEX_GOOP, 1, 1, 0, 0) : SlopCup_Texture(still, 1, 1, 0, 0);
			}
			struct SlopBlock *b = SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, segment, flags);
			if (slop)
			{
				SlopCup_Pour(b, SLOP_LIQUID_SLOP, 0);
			}
		}
	}
}

// How much room there is around a place, whatever the height; under tells of roads
// that run lower than y only.
internal float Slop_RoomAround(struct SlopV3 p, b32 under)
{
	const struct SlopTrack *t = SlopCup_Track();
	float room = 1e9f;
	for (s32 i = 0; i < t->ribbonCount; i++)
	{
		const struct SlopRibbon *r = &t->ribbon[i];
		for (s32 k = 0; k < r->rows; k++)
		{
			const struct SlopV3 d = Slop_Sub(r->row[k].center, p);
			if (!under || (d.y < -260.0f))
			{
				room = SLOP_MIN(room, hypotf(d.x, d.z) - r->row[k].half);
			}
		}
	}
	return room;
}

// A lattice wall from a road down to the slag.
internal void Slop_Trestle(const struct SlopSpot *s, float half, float from, s32 segment)
{
	struct SlopMaterial steel = Slop_Material(SLOP_TEX_GIRDER, 2, 1, 0.85f);
	struct SlopV3 p[3 * 13];
	const float deep = s->pos.y + from - SLOP_SLAG_Y;
	const s32 rows = 2 * (s32)Slop_Clamp(deep / 760.0f + 0.5f, 1.0f, 5.0f);
	steel.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	for (s32 y = 0; y <= rows; y++)
	{
		const float f = (float)y / (float)rows;
		for (s32 x = 0; x < 3; x++)
		{
			p[y * 3 + x] = Slop_At(s, (float)(x - 1) * half * (1.0f + 0.16f * f * deep / 1500.0f), from, 0.0f);
			p[y * 3 + x].y -= f * deep;
		}
	}
	Slop_Sheet(p, 3, rows + 1, &steel, segment);
}

// A lamp on a bracket, leaning over the road.
internal void Slop_FactoryLamp(float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward), r = Slop_Mul(s.right, side);
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PLATE, 4, 4, 0.75f);
	struct SlopMaterial hood = Slop_Material(SLOP_TEX_HAZARD, 2, 2, 0.95f), bulb = Slop_Material(SLOP_TEX_HOT, 2, 2, 1.5f);
	bulb.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	const struct SlopV3 foot = Slop_Beside(node, side, 24.0f, 0.0f), top = Slop_Add(foot, Slop_V3(0.0f, 700.0f, 0.0f));
	Slop_Box(Slop_Add(foot, Slop_V3(0.0f, 330.0f, 0.0f)), s.right, s_slopUp, f, 15.0f, 385.0f, 15.0f, &steel, s.segment, false);
	Slop_Box(Slop_Sub(top, Slop_Mul(r, 100.0f)), s.right, s_slopUp, f, 115.0f, 13.0f, 13.0f, &steel, s.segment, true);
	const struct SlopV3 lamp = Slop_Sub(top, Slop_Mul(r, 190.0f));
	Slop_Box(Slop_Sub(lamp, Slop_V3(0.0f, 26.0f, 0.0f)), s.right, s_slopUp, f, 56.0f, 17.0f, 56.0f, &hood, s.segment, false);
	Slop_Board(Slop_Add(Slop_Sub(lamp, Slop_Add(Slop_Mul(s.right, 46.0f), Slop_Mul(f, 46.0f))), Slop_V3(0.0f, -46.0f, 0.0f)),
	           Slop_Add(Slop_Add(lamp, Slop_Sub(Slop_Mul(s.right, 46.0f), Slop_Mul(f, 46.0f))), Slop_V3(0.0f, -46.0f, 0.0f)),
	           Slop_Add(Slop_Add(lamp, Slop_Sub(Slop_Mul(f, 46.0f), Slop_Mul(s.right, 46.0f))), Slop_V3(0.0f, -46.0f, 0.0f)),
	           Slop_Add(Slop_Add(lamp, Slop_Add(Slop_Mul(s.right, 46.0f), Slop_Mul(f, 46.0f))), Slop_V3(0.0f, -46.0f, 0.0f)), &bulb, s.segment);
	SlopCup_AddLamp(Slop_Sub(lamp, Slop_V3(0.0f, 130.0f, 0.0f)), Slop_Rgb(1.95f, 1.16f, 0.56f), 1700.0f);
}

// Where the machines beside the road stand: a platform level with it.
#define SLOP_STAND_HALF 345.0f

// Tall ones stand lower and further out, to be seen whole.
struct SlopStandPlace
{
	float node, side, out, up;
};

global_variable const struct SlopStandPlace s_slopStands[] = {
    {7.00f, 1.0f, 660.0f, -130.0f}, {16.10f, -1.0f, 600.0f, -70.0f}, {35.05f, 1.0f, 640.0f, -110.0f}, {35.95f, 1.0f, 760.0f, -260.0f},
    {37.50f, 1.0f, 500.0f, 30.0f},  {37.86f, 1.0f, 500.0f, 30.0f},   {38.22f, 1.0f, 500.0f, 30.0f},
};

internal struct SlopV3 Slop_StandAt(float node)
{
	const struct SlopStandPlace *p = s_slopStands;
	for (s32 i = 1; i < (s32)len(s_slopStands); i++)
	{
		p = (fabsf(s_slopStands[i].node - node) < fabsf(p->node - node)) ? &s_slopStands[i] : p;
	}
	return Slop_Beside(p->node, p->side, p->out, p->up);
}

internal void Slop_Stand(float node)
{
	struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 c = Slop_StandAt(node), f = Slop_Flatten(s.forward);
	const struct SlopMaterial deck = Slop_Material(SLOP_TEX_DECK_A, 2, 2, 1.0f), rim = Slop_Material(SLOP_TEX_RAIL, 2, 1, 1.0f);
	const float h = SLOP_STAND_HALF;
	const struct SlopV3 r = Slop_Mul(s.right, h), a = Slop_Mul(f, h), low = {0.0f, -120.0f, 0.0f};
	const struct SlopV3 k[4] = {Slop_Add(Slop_Sub(c, r), a), Slop_Add(Slop_Add(c, r), a), Slop_Sub(Slop_Add(c, r), a), Slop_Sub(Slop_Sub(c, r), a)};
	Slop_Board(k[0], k[1], k[3], k[2], &deck, s.segment);
	for (s32 i = 0; i < 4; i++)
	{
		// Its four sides, from the left as seen from outside.
		const struct SlopV3 left = k[(i + 1) & 3], right = k[i];
		Slop_Board(left, right, Slop_Add(left, low), Slop_Add(right, low), &rim, s.segment);
	}
	s.pos = c;
	Slop_Trestle(&s, h * 0.8f, -110.0f, s.segment);
	SlopCup_AddLamp(Slop_Add(c, Slop_V3(0.0f, 620.0f, 0.0f)), Slop_Rgb(1.5f, 1.25f, 0.95f), 1300.0f);
}

internal void Slop_Barrel(struct SlopV3 foot, float turn, s32 segment)
{
	struct SlopMaterial steel = Slop_Material((turn > 0.5f) ? SLOP_TEX_HAZARD : SLOP_TEX_PLATE, 2, 2, 0.95f);
	const float ring[3][2] = {{62.0f, 170.0f}, {68.0f, 85.0f}, {62.0f, 0.0f}};
	Slop_Lathe(foot, ring, 3, 6, false, &steel, segment);
	Slop_Pool(Slop_Add(foot, Slop_V3(0.0f, 160.0f, 0.0f)), 60.0f, 1, SLOP_TEX_MOLTEN, true, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW, segment);
}

// ------------------------------------------------------------------ the hall around it

#define SLOP_FURNACE_X -1500.0f
#define SLOP_FURNACE_Z -4300.0f
#define SLOP_VAT_X     2250.0f
#define SLOP_VAT_Z     5600.0f
#define SLOP_VAT_WIDE  2350.0f
#define SLOP_VAT_RIM   -300.0f

// Slag as far as the eye goes, dark and cold towards the walls.
internal void Slop_SlagSea(void)
{
	enum
	{
		PIECES = 14,
		GLOWING = 5, // from the middle
	};
	const float step = 1150.0f;
	const s32 home = SlopCup_SpotAt(23.5f, 0.0f).segment;
	u16 index[PIECES * 2 + 1][PIECES * 2 + 1];
	for (s32 z = 0; z <= PIECES * 2; z++)
	{
		for (s32 x = 0; x <= PIECES * 2; x++)
		{
			const float far = (float)SLOP_MAX(abs(x - PIECES), abs(z - PIECES)) / (float)PIECES;
			// Rivers of it, and cold places in between.
			const float hot = Slop_Noise((float)x / 3.7f + 20.0f, (float)z / 3.7f + 20.0f, 64, 64, 711);
			const float tone = Slop_Lerp(0.95f + 1.05f * Slop_Step(0.34f, 0.74f, hot), 0.55f, Slop_Step(0.7f, 1.0f, far));
			index[z][x] = (u16)SlopCup_AddVertex(Slop_V3((float)(x - PIECES) * step, SLOP_SLAG_Y, (float)(z - PIECES) * step), Slop_Rgb(tone, tone, tone));
		}
	}
	for (s32 z = 0; z < PIECES * 2; z += 2)
	{
		for (s32 x = 0; x < PIECES * 2; x += 2)
		{
			const u16 v[9] = {index[z + 2][x + 2], index[z + 2][x],     index[z][x + 2], index[z][x],    index[z + 2][x + 1],
			                  index[z + 1][x + 2], index[z + 1][x + 1], index[z + 1][x], index[z][x + 1]};
			const b32 glows = (abs(x + 1 - PIECES) <= GLOWING * 2) && (abs(z + 1 - PIECES) <= GLOWING * 2);
			const u16 flags = SLOP_BLOCK_LANDMARK | (glows ? SLOP_BLOCK_GLOW : 0);
			if (glows)
			{
				Slop_PourSheet(v, 2, SLOP_TEX_MOLTEN, SLOP_LIQUID_LAVA, SLOP_POUR_CATCHES, home, flags, 0);
				continue;
			}
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_FlowingTexture(SLOP_TEX_MOLTEN, 1, 1, 0, 0);
			}
			SlopCup_Pour(SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, home, flags), SLOP_LIQUID_LAVA, SLOP_POUR_CATCHES | SLOP_POUR_FAR);
		}
	}
}

// Where it all comes from.
internal void Slop_Furnace(void)
{
	const s32 home = SlopCup_SpotAt(3.0f, 0.0f).segment;
	const struct SlopV3 c = {SLOP_FURNACE_X, SLOP_SLAG_Y, SLOP_FURNACE_Z};
	struct SlopMaterial shell = Slop_Material(SLOP_TEX_PANEL_A, 2, 2, 0.95f), hoop = Slop_Material(SLOP_TEX_HAZARD, 2, 2, 0.95f),
	                    hot = Slop_Material(SLOP_TEX_HOT, 1, 1, 1.3f), pipe = Slop_Material(SLOP_TEX_PLATE, 2, 2, 0.85f);
	shell.flags = hoop.flags = pipe.flags = SLOP_BLOCK_LANDMARK;
	hot.flags = SLOP_BLOCK_LANDMARK | SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	const float body[9][2] = {{800.0f, 4600.0f},  {900.0f, 4100.0f},  {1180.0f, 3500.0f}, {1520.0f, 2800.0f}, {1800.0f, 2050.0f},
	                          {1880.0f, 1500.0f}, {1740.0f, 1000.0f}, {1600.0f, 620.0f},  {1700.0f, 0.0f}};
	Slop_Lathe(c, body, 9, 12, false, &shell, home);
	const float crown[3][2] = {{1120.0f, 5000.0f}, {980.0f, 4750.0f}, {760.0f, 4560.0f}},
	            throat[3][2] = {{1120.0f, 5000.0f}, {900.0f, 4900.0f}, {300.0f, 4700.0f}};
	Slop_Lathe(c, crown, 3, 12, false, &hoop, home);
	Slop_Lathe(c, throat, 3, 12, true, &hot, home);
	const float belt[3][2] = {{1960.0f, 1640.0f}, {1990.0f, 1530.0f}, {1960.0f, 1420.0f}},
	            neck[3][2] = {{960.0f, 4180.0f}, {990.0f, 4090.0f}, {1010.0f, 4000.0f}};
	Slop_Lathe(c, belt, 3, 12, false, &hoop, home);
	Slop_Lathe(c, neck, 3, 12, false, &hoop, home);
	for (s32 i = 0; i < 8; i++)
	{
		// Tap holes all round, with the heat behind them, and pipes down the sides.
		const float a = ((float)i + 0.5f) / 8.0f * 6.2831853f;
		const struct SlopV3 out = {cosf(a), 0.0f, sinf(a)}, right = {sinf(a), 0.0f, -cosf(a)};
		const struct SlopV3 low = Slop_Add(c, Slop_Add(Slop_Mul(out, 1790.0f), Slop_V3(0.0f, 420.0f, 0.0f)));
		Slop_Board(Slop_Add(Slop_Sub(low, Slop_Mul(right, 210.0f)), Slop_V3(0.0f, 330.0f, 0.0f)),
		           Slop_Add(Slop_Add(low, Slop_Mul(right, 210.0f)), Slop_V3(0.0f, 330.0f, 0.0f)),
		           Slop_Sub(Slop_Sub(low, Slop_Mul(right, 260.0f)), Slop_V3(0.0f, 330.0f, 0.0f)),
		           Slop_Sub(Slop_Add(low, Slop_Mul(right, 260.0f)), Slop_V3(0.0f, 330.0f, 0.0f)), &hot, home);
		SlopCup_AddLamp(Slop_Add(c, Slop_Add(Slop_Mul(out, 2500.0f), Slop_V3(0.0f, 700.0f, 0.0f))), Slop_Rgb(2.6f, 0.95f, 0.26f), 3400.0f);
		if ((i & 1) == 0)
		{
			const float b = a + 0.39f;
			const struct SlopV3 way = {cosf(b), 0.0f, sinf(b)};
			struct SlopV3 line[7];
			float radius[7];
			Slop_Bend(Slop_Add(c, Slop_Add(Slop_Mul(way, 700.0f), Slop_V3(0.0f, 4300.0f, 0.0f))),
			          Slop_Add(c, Slop_Add(Slop_Mul(way, 2900.0f), Slop_V3(0.0f, 5200.0f, 0.0f))),
			          Slop_Add(c, Slop_Add(Slop_Mul(way, 2500.0f), Slop_V3(0.0f, -50.0f, 0.0f))), 190.0f, 220.0f, 250.0f, 7, line, radius);
			Slop_Tube(line, radius, 7, 1.0f, &pipe, home);
		}
	}
	// It is never turned off.
	Slop_Pool(Slop_Add(c, Slop_V3(0.0f, 12.0f, 0.0f)), 3000.0f, 2, SLOP_TEX_HOT, false, SLOP_BLOCK_LANDMARK | SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW, home);
}

// The slop itself, in a vat the size of a village.
internal void Slop_Vat(void)
{
	const s32 home = SlopCup_SpotAt(22.0f, 0.0f).segment;
	const struct SlopV3 c = {SLOP_VAT_X, 0.0f, SLOP_VAT_Z};
	const float w = SLOP_VAT_WIDE, y = SLOP_VAT_RIM;
	struct SlopMaterial wall = Slop_Material(SLOP_TEX_PANEL_B, 2, 2, 0.95f), rim = Slop_Material(SLOP_TEX_HAZARD, 2, 2, 1.0f),
	                    inner = Slop_Material(SLOP_TEX_PLATE, 2, 2, 0.8f);
	wall.flags = rim.flags = inner.flags = SLOP_BLOCK_LANDMARK;
	const float out[3][2] = {{w + 30.0f, y - 60.0f}, {w - 40.0f, y - 330.0f}, {w - 260.0f, SLOP_SLAG_Y}};
	const float top[3][2] = {{w - 40.0f, y}, {w + 70.0f, y - 10.0f}, {w + 90.0f, y - 110.0f}};
	const float in[3][2] = {{w - 40.0f, y}, {w - 60.0f, y - 70.0f}, {w - 80.0f, y - 160.0f}};
	Slop_Lathe(c, out, 3, 16, false, &wall, home);
	Slop_Lathe(c, top, 3, 16, false, &rim, home);
	Slop_Lathe(c, in, 3, 16, true, &inner, home);
	Slop_Pool(Slop_V3(c.x, y - 90.0f, c.z), w - 62.0f, 4, SLOP_TEX_MOLTEN, true, SLOP_BLOCK_LANDMARK | SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW, home);
	for (s32 i = 0; i < 9; i++)
	{
		const float a = (float)i / 8.0f * 6.2831853f, r = (i < 8) ? 1500.0f : 0.0f;
		SlopCup_AddLamp(Slop_Add(c, Slop_V3(cosf(a) * r, y + 330.0f, sinf(a) * r)), Slop_Rgb(0.42f, 1.45f, 0.40f), 2500.0f);
	}
}

// Pillars up into the dark, wherever there is room, and trusses from one to the next.
internal void Slop_Pillars(void)
{
	enum
	{
		GRID = 8
	};
	const float step = 3300.0f, top = 3900.0f;
	const s32 home = SlopCup_SpotAt(30.0f, 0.0f).segment;
	struct SlopMaterial plate = Slop_Material(SLOP_TEX_PLATE, 4, 1, 0.8f), truss = Slop_Material(SLOP_TEX_GIRDER, 2, 1, 0.8f),
	                    lit = Slop_Material(SLOP_TEX_WINDOW, 1, 1, 1.2f), band = Slop_Material(SLOP_TEX_HAZARD, 2, 2, 0.95f);
	plate.flags = band.flags = SLOP_BLOCK_LANDMARK;
	truss.flags = SLOP_BLOCK_LANDMARK | SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	lit.flags = SLOP_BLOCK_LANDMARK | SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	struct SlopV3 foot[GRID][GRID];
	b32 stands[GRID][GRID];
	for (s32 z = 0; z < GRID; z++)
	{
		for (s32 x = 0; x < GRID; x++)
		{
			const struct SlopV3 east = {1.0f, 0.0f, 0.0f}, north = {0.0f, 0.0f, 1.0f};
			struct SlopV3 *p = &foot[z][x];
			*p = Slop_V3(((float)x - (GRID - 1) * 0.5f) * step + 500.0f * (Slop_Hash(x, z, 701) - 0.5f), SLOP_SLAG_Y,
			             ((float)z - (GRID - 1) * 0.5f) * step + 500.0f * (Slop_Hash(x, z, 703) - 0.5f));
			const float vat = hypotf(p->x - SLOP_VAT_X, p->z - SLOP_VAT_Z), fire = hypotf(p->x - SLOP_FURNACE_X, p->z - SLOP_FURNACE_Z);
			stands[z][x] = (Slop_RoomAround(*p, false) > 620.0f) && (vat > SLOP_VAT_WIDE + 400.0f) && (fire > 3300.0f);
			if (!stands[z][x])
			{
				continue;
			}
			const float half = 150.0f + 60.0f * Slop_Hash(x, z, 705), up = (top - SLOP_SLAG_Y) * 0.5f;
			for (s32 part = 0; part < 2; part++)
			{
				const struct SlopV3 at = Slop_Add(*p, Slop_V3(0.0f, up * ((part == 0) ? 0.5f : 1.5f), 0.0f));
				Slop_Box(at, Slop_Mul(east, -1.0f), s_slopUp, north, half * (part ? 0.8f : 1.0f), up * 0.5f, half * (part ? 0.8f : 1.0f), &plate, home, false);
			}
			Slop_Box(Slop_Add(*p, Slop_V3(0.0f, up, 0.0f)), Slop_Mul(east, -1.0f), s_slopUp, north, half * 1.16f, 70.0f, half * 1.16f, &band, home, true);
			// Somebody works in there as well.
			for (s32 k = 0; k < 2; k++)
			{
				const float a = (float)(s32)(Slop_Hash(x, z * 2 + k, 707) * 4.0f) * 1.5707963f, y = up * (0.35f + 0.42f * Slop_Hash(x, z * 2 + k, 709));
				const struct SlopV3 out = {cosf(a), 0.0f, sinf(a)}, right = {sinf(a), 0.0f, -cosf(a)};
				const struct SlopV3 c = Slop_Add(*p, Slop_Add(Slop_Mul(out, half + 8.0f), Slop_V3(0.0f, y, 0.0f))), r = Slop_Mul(right, half * 0.55f),
				                    h = {0.0f, 120.0f, 0.0f};
				Slop_Board(Slop_Add(Slop_Sub(c, r), h), Slop_Add(Slop_Add(c, r), h), Slop_Sub(Slop_Sub(c, r), h), Slop_Sub(Slop_Add(c, r), h), &lit, home);
			}
		}
	}
	for (s32 z = 0; z < GRID; z++)
	{
		for (s32 x = 0; x < GRID; x++)
		{
			for (s32 way = 0; way < 2; way++)
			{
				const s32 nx = x + ((way == 0) ? 1 : 0), nz = z + ((way == 0) ? 0 : 1);
				if (!stands[z][x] || (nx >= GRID) || (nz >= GRID) || !stands[nz][nx])
				{
					continue;
				}
				struct SlopV3 p[5 * 3];
				for (s32 j = 0; j < 3; j++)
				{
					for (s32 i = 0; i < 5; i++)
					{
						p[j * 5 + i] = Slop_LerpV3(foot[z][x], foot[nz][nx], (float)i * 0.25f);
						p[j * 5 + i].y = top - 420.0f - (float)j * 190.0f;
					}
				}
				Slop_Sheet(p, 5, 3, &truss, home);
			}
		}
	}
}

// ------------------------------------------------------------------ the line

// A gate over the line for a press to hang in: it runs along a rail under the beam.
global_variable const float s_slopPresses[3] = {10.75f, 11.95f, 13.05f};

internal void Slop_PressGate(float node)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward);
	const struct SlopMaterial plate = Slop_Material(SLOP_TEX_PLATE, 2, 2, 0.95f), stripe = Slop_Material(SLOP_TEX_HAZARD, 1, 1, 1.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Box(Slop_At(&s, (float)side * (s.half + 40.0f), 520.0f, 0.0f), s.right, s_slopUp, f, 58.0f, 640.0f, 90.0f, &plate, s.segment, false);
	}
	Slop_Box(Slop_At(&s, 0.0f, 1140.0f, 0.0f), s.right, s_slopUp, f, s.half + 130.0f, 90.0f, 110.0f, &stripe, s.segment, true);
	Slop_Box(Slop_At(&s, 0.0f, 1010.0f, 0.0f), s.right, s_slopUp, f, s.half - 20.0f, 44.0f, 96.0f, &plate, s.segment, true);
	SlopCup_AddLamp(Slop_At(&s, 0.0f, 640.0f, -260.0f), Slop_Rgb(2.3f, 0.72f, 0.34f), 1300.0f);
}

// Beside a drop nobody sees it, but nobody flies over the rail there either.
internal void Slop_Guard(float from, float to, float side)
{
	struct SlopMaterial air = Slop_Material(SLOP_TEX_PLATE, 1, 1, 1.0f);
	air.quadFlags = QUADBLOCK_FLAG_COLLISION_SURFACE;
	air.flags = SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW;
	const s32 pieces = SLOP_MAX((s32)((to - from) / 0.2f + 0.5f), 1);
	for (s32 i = 0; i < pieces; i++)
	{
		const float a = Slop_Lerp(from, to, (float)i / (float)pieces), b = Slop_Lerp(from, to, (float)(i + 1) / (float)pieces);
		const struct SlopV3 near = Slop_Beside(a, side, 26.0f, 0.0f), far = Slop_Beside(b, side, 26.0f, 0.0f);
		const struct SlopV3 left = (side > 0.0f) ? far : near, right = (side > 0.0f) ? near : far, high = {0.0f, 1300.0f, 0.0f}, low = {0.0f, 60.0f, 0.0f};
		Slop_Board(Slop_Add(left, high), Slop_Add(right, high), Slop_Add(left, low), Slop_Add(right, low), &air, SlopCup_SpotAt(0.5f * (a + b), 0.0f).segment);
	}
}

// Round the mouth of a hall.
internal void Slop_Gateway(float node)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward);
	const struct SlopMaterial plate = Slop_Material(SLOP_TEX_PLATE, 2, 2, 0.95f), stripe = Slop_Material(SLOP_TEX_HAZARD, 1, 1, 1.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Box(Slop_At(&s, (float)side * (s.half + 122.0f), 470.0f, 0.0f), s.right, s_slopUp, f, 60.0f, 620.0f, 54.0f, &plate, s.segment, false);
	}
	Slop_Box(Slop_At(&s, 0.0f, 1080.0f, 0.0f), s.right, s_slopUp, f, s.half + 190.0f, 96.0f, 70.0f, &stripe, s.segment, true);
}

// Strips of rubber from a beam: karts go under, and nobody sees what is behind.
internal void Slop_Curtain(float node, float low)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	struct SlopMaterial rubber = Slop_Material(SLOP_TEX_CURTAIN, 2, 1, 1.0f);
	struct SlopV3 p[7 * 3];
	rubber.flags = SLOP_BLOCK_DOUBLE_SIDED;
	for (s32 j = 0; j < 3; j++)
	{
		for (s32 i = 0; i < 7; i++)
		{
			p[j * 7 + i] = Slop_At(&s, ((float)i / 3.0f - 1.0f) * (s.half + 100.0f), Slop_Lerp(1000.0f, low, (float)j * 0.5f), 0.0f);
		}
	}
	Slop_Sheet(p, 7, 3, &rubber, s.segment);
}

internal void Slop_Spill(const struct SlopStain *stain)
{
	void *tex[4];
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_Texture(SLOP_TEX_SPILL, 2, 2, f & 1, f >> 1);
	}
	Slop_Decal(stain->node, stain->side, stain->size, stain->size, 4.0f, tex, 0, TERRAIN_NONE, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW);
	SlopCup_AddLamp(Slop_Add(SlopCup_SpotAt(stain->node, stain->side).pos, Slop_V3(0.0f, 70.0f, 0.0f)), Slop_Rgb(0.42f, 1.30f, 0.34f), 560.0f);
}

// A box beside the line with a curtain in front: what is on the line comes from there.
internal void Slop_Hatch(float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward), in = Slop_Mul(s.right, -side);
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PANEL_A, 1, 1, 0.95f), stripe = Slop_Material(SLOP_TEX_HAZARD, 1, 1, 1.0f),
	                          rubber = Slop_Material(SLOP_TEX_CURTAIN, 1, 1, 1.0f);
	const struct SlopV3 c = Slop_Beside(node, side, 190.0f, 0.0f);
	Slop_Box(Slop_Add(c, Slop_V3(0.0f, 215.0f, 0.0f)), s.right, s_slopUp, f, 260.0f, 335.0f, 330.0f, &steel, s.segment, true);
	// Its frame, and the curtain a little in front of the dark.
	const struct SlopV3 front = Slop_Add(c, Slop_Mul(in, 272.0f)), left = Slop_Mul(f, -side * 262.0f);
	for (s32 k = -1; k <= 1; k += 2)
	{
		Slop_Box(Slop_Add(Slop_Add(front, Slop_Mul(left, (float)k * 1.12f)), Slop_V3(0.0f, 230.0f, 0.0f)), s.right, s_slopUp, f, 22.0f, 260.0f, 34.0f, &stripe,
		         s.segment, true);
	}
	Slop_Box(Slop_Add(front, Slop_V3(0.0f, 512.0f, 0.0f)), s.right, s_slopUp, f, 24.0f, 40.0f, 326.0f, &stripe, s.segment, true);
	const struct SlopV3 lower = Slop_V3(0.0f, 12.0f, 0.0f), upper = Slop_V3(0.0f, 476.0f, 0.0f);
	Slop_Board(Slop_Add(Slop_Add(front, left), upper), Slop_Add(Slop_Sub(front, left), upper), Slop_Add(Slop_Add(front, left), lower),
	           Slop_Add(Slop_Sub(front, left), lower), &rubber, s.segment);
}

// What a ram comes out of: a long barrel on a frame of its own.
internal void Slop_RamBarrel(float node, float side)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward), mid = Slop_Beside(node, side, 780.0f, SLOP_RAM_HIGH);
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PLATE, 1, 4, 0.95f), stripe = Slop_Material(SLOP_TEX_HAZARD, 2, 2, 1.0f);
	const struct SlopV3 from = Slop_Beside(node, side, 380.0f, SLOP_RAM_HIGH), to = Slop_Beside(node, side, 1330.0f, SLOP_RAM_HIGH);
	struct SlopV3 line[5];
	float radius[5];
	Slop_Bend(from, Slop_Mul(Slop_Add(from, to), 0.5f), to, 82.0f, 90.0f, 82.0f, 5, line, radius);
	Slop_Tube(line, radius, 5, 1.0f, &stripe, s.segment);
	for (s32 k = 0; k < 2; k++)
	{
		const struct SlopV3 c = (k == 0) ? Slop_LerpV3(mid, from, 0.86f) : Slop_LerpV3(mid, to, 0.86f);
		Slop_Box(Slop_Add(c, Slop_V3(0.0f, -230.0f, 0.0f)), s.right, s_slopUp, f, 34.0f, 330.0f, 118.0f, &steel, s.segment, true);
	}
	struct SlopSpot below = s;
	below.pos = Slop_Add(mid, Slop_V3(0.0f, -SLOP_RAM_HIGH, 0.0f));
	Slop_Trestle(&below, 380.0f, -300.0f, s.segment);
	SlopCup_AddLamp(Slop_At(&s, side * (s.half - 160.0f), 420.0f, 0.0f), Slop_Rgb(1.7f, 0.9f, 0.45f), 1100.0f);
}

// The rail that cups hang from at the leak test, and the cupboards at its ends.
internal void Slop_TestRail(void)
{
	const struct SlopMaterial rail = Slop_Material(SLOP_TEX_RAIL, 2, 1, 1.0f), steel = Slop_Material(SLOP_TEX_PLATE, 2, 2, 0.95f),
	                          rubber = Slop_Material(SLOP_TEX_CURTAIN, 1, 1, 0.9f);
	enum
	{
		STEPS = 9
	};
	struct SlopV3 line[STEPS];
	float radius[STEPS];
	const s32 home = SlopCup_SpotAt(0.5f * (SLOP_RAIL_FROM + SLOP_RAIL_TO), 0.0f).segment;
	for (s32 i = 0; i < STEPS; i++)
	{
		const float node = Slop_Lerp(SLOP_RAIL_FROM - 0.02f, SLOP_RAIL_TO + 0.02f, (float)i / (STEPS - 1));
		line[i] = Slop_Beside(node, -1.0f, -SLOP_RAIL_IN, SLOP_RAIL_HIGH + SLOP_RAIL_OVER);
		radius[i] = 13.0f;
	}
	Slop_Tube(line, radius, STEPS, 1.0f, &rail, home);
	for (s32 k = 0; k < 2; k++)
	{
		const float node = (k == 0) ? SLOP_RAIL_FROM : SLOP_RAIL_TO, way = (k == 0) ? 1.0f : -1.0f;
		const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
		const struct SlopV3 f = Slop_Flatten(s.forward), c = Slop_Beside(node, -1.0f, -112.0f, SLOP_RAIL_HIGH + 150.0f);
		Slop_Box(Slop_Sub(c, Slop_Mul(f, way * 96.0f)), s.right, s_slopUp, f, 122.0f, 235.0f, 92.0f, &steel, s.segment, true);
		const struct SlopV3 front = Slop_Add(c, Slop_Mul(f, way * 4.0f)), left = Slop_Mul(s.right, way * 104.0f), h = {0.0f, 212.0f, 0.0f};
		Slop_Board(Slop_Add(Slop_Add(front, left), h), Slop_Add(Slop_Sub(front, left), h), Slop_Sub(Slop_Add(front, left), h),
		           Slop_Sub(Slop_Sub(front, left), h), &rubber, s.segment);
	}
}

// Liquid gold in a tub.
internal void Slop_GoldBath(void)
{
	const struct SlopV3 c = Slop_StandAt(35.05f);
	const s32 home = SlopCup_SpotAt(35.05f, 0.0f).segment;
	const struct SlopMaterial tub = Slop_Material(SLOP_TEX_PLATE, 2, 2, 1.0f), stripe = Slop_Material(SLOP_TEX_HAZARD, 2, 2, 1.0f),
	                          inner = Slop_Material(SLOP_TEX_GOLD, 2, 2, 0.9f);
	const float out[3][2] = {{330.0f, SLOP_BATH_HIGH - 34.0f}, {338.0f, 96.0f}, {306.0f, 0.0f}},
	            rim[3][2] = {{322.0f, SLOP_BATH_HIGH}, {348.0f, SLOP_BATH_HIGH - 6.0f}, {348.0f, SLOP_BATH_HIGH - 40.0f}},
	            in[3][2] = {{322.0f, SLOP_BATH_HIGH}, {316.0f, SLOP_BATH_HIGH - 20.0f}, {312.0f, SLOP_BATH_HIGH - 42.0f}};
	Slop_Lathe(c, out, 3, 12, false, &tub, home);
	Slop_Lathe(c, rim, 3, 12, false, &stripe, home);
	Slop_Lathe(c, in, 3, 12, true, &inner, home);
	Slop_Pool(Slop_Add(c, Slop_V3(0.0f, SLOP_BATH_HIGH - 26.0f, 0.0f)), 316.0f, 2, SLOP_TEX_GOLD, false, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW, home);
	SlopCup_AddLamp(Slop_Add(c, Slop_V3(0.0f, SLOP_BATH_HIGH + 160.0f, 0.0f)), Slop_Rgb(2.1f, 1.5f, 0.5f), 1200.0f);
}

// Two posts for the wheel, and the pipe over it.
internal void Slop_FillingStand(void)
{
	const struct SlopSpot s = SlopCup_SpotAt(35.95f, 0.0f);
	const struct SlopV3 c = Slop_StandAt(35.95f), f = Slop_Flatten(s.forward);
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PLATE, 2, 2, 0.95f), pipe = Slop_Material(SLOP_TEX_PIPES, 1, 2, 1.0f);
	for (s32 k = -1; k <= 1; k += 2)
	{
		// It rolls on these.
		const struct SlopV3 foot = Slop_Add(c, Slop_Mul(Slop_Unit(Slop_Add(Slop_Mul(f, 0.75f), Slop_Mul(s.right, 0.45f))), (float)k * 232.0f));
		Slop_Box(Slop_Add(foot, Slop_V3(0.0f, 40.0f, 0.0f)), s.right, s_slopUp, f, 46.0f, 62.0f, 46.0f, &steel, s.segment, false);
	}
	struct SlopV3 line[7];
	float radius[7];
	const float mouth = SLOP_WHEEL_UP + 0.5f * 413.0f + 505.0f;
	const struct SlopV3 back = Slop_Add(c, Slop_Mul(s.right, 300.0f));
	Slop_Bend(Slop_Add(back, Slop_V3(0.0f, -100.0f, 0.0f)), Slop_Add(back, Slop_V3(0.0f, mouth + 620.0f, 0.0f)), Slop_Add(c, Slop_V3(0.0f, mouth, 0.0f)), 70.0f,
	          74.0f, 78.0f, 7, line, radius);
	Slop_Tube(line, radius, 7, 1.0f, &pipe, s.segment);
	SlopCup_AddLamp(Slop_Add(c, Slop_Add(Slop_Mul(s.right, -260.0f), Slop_V3(0.0f, 700.0f, 0.0f))), Slop_Rgb(0.7f, 1.5f, 0.5f), 1200.0f);
}

internal struct SlopV3 Slop_CogAt(const struct SlopCogPlace *c)
{
	return Slop_Beside(c->node, c->side, c->out, c->up);
}

// An axle and a pillar for each of the great wheels.
internal void Slop_CogPost(const struct SlopCogPlace *c)
{
	const struct SlopSpot s = SlopCup_SpotAt(c->node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward), at = Slop_CogAt(c), back = Slop_Add(at, Slop_Mul(s.right, c->side * 210.0f));
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PLATE, 2, 4, 0.85f);
	const float deep = 0.5f * (at.y + 160.0f - SLOP_SLAG_Y);
	Slop_Box(Slop_V3(back.x, SLOP_SLAG_Y + deep, back.z), s.right, s_slopUp, f, 90.0f, deep, 120.0f, &steel, s.segment, true);
	Slop_Box(Slop_LerpV3(at, back, 0.45f), s.right, s_slopUp, f, 110.0f, 46.0f, 46.0f, &steel, s.segment, true);
}

// ------------------------------------------------------------------ everything

internal void Slop_FactoryScenery(void)
{
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PLATE, 4, 2, 0.95f);
	struct SlopSpot s;

	Slop_SlagSea();
	Slop_Furnace();
	Slop_Vat();
	Slop_Pillars();

	// ---- what holds the roads up
	for (s32 r = 0; r < SlopCup_Track()->ribbonCount; r++)
	{
		const struct SlopRibbon *ribbon = &SlopCup_Track()->ribbon[r];
		for (s32 i = 5; i < ribbon->rows - 4; i += 10)
		{
			const struct SlopRow *row = &ribbon->row[i];
			s = (struct SlopSpot){row->center, row->forward, row->right, row->half, 0, 0};
			if (!row->upright && (row->pit == NULL) && (Slop_RoomAround(row->center, true) > 300.0f))
			{
				Slop_Trestle(&s, row->half * 0.9f, -210.0f, (r == 0) ? (i / 2) : SlopCup_SpotAt((r == 1) ? 22.3f : 30.0f, 0.0f).segment);
			}
		}
	}

	// ---- start: two poles for the banner
	s = SlopCup_SpotAt(SLOP_BANNER_NODE, 0.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Box(Slop_At(&s, (float)side * (s.half + 34.0f), 360.0f, 0.0f), s.right, s_slopUp, Slop_Flatten(s.forward), 22.0f, 460.0f, 22.0f, &steel, s.segment,
		         true);
	}
	Slop_StartBanner();
	s = SlopCup_SpotAt(2.32f, 0.0f);
	Slop_SignOver(&s, 0.0f, 760.0f, 620.0f, 0.0f, SLOP_TEX_SIGN_WORKS, true);

	// ---- lamps, one side and then the other, but never where a side road leaves
	local_persist const float lamps[] = {1.70f,  3.10f,  4.00f,  5.45f,  6.25f,  9.75f,  11.35f, 12.55f, 14.45f, 15.55f,
	                                     17.10f, 18.10f, 20.80f, 22.00f, 23.20f, 24.40f, 25.80f, 26.70f, 27.70f, 29.40f,
	                                     30.40f, 31.30f, 33.30f, 34.05f, 34.70f, 35.45f, 36.10f, 37.40f, 38.30f, 38.90f};
	for (s32 i = 0; i < (s32)len(lamps); i++)
	{
		float side = (i & 1) ? 1.0f : -1.0f;
		for (s32 k = 0; k < (s32)len(s_slopFactoryBranches); k++)
		{
			const struct SlopBranchPlan *b = &s_slopFactoryBranches[k];
			side = ((lamps[i] > b->from - 0.5f) && (lamps[i] < b->to + 0.5f)) ? (float)-b->side : side;
		}
		Slop_FactoryLamp(lamps[i], side);
	}

	// ---- stands for the machines beside the road
	for (s32 i = 0; i < (s32)len(s_slopStands); i++)
	{
		Slop_Stand(s_slopStands[i].node);
	}
	for (s32 i = 0; i < 3; i++)
	{
		Slop_PressGate(s_slopPresses[i]);
	}
	Slop_Hatch(SLOP_HATCH_IN, -1.0f);
	Slop_Hatch(SLOP_HATCH_OUT, -1.0f);
	Slop_Hatch(SLOP_HATCH_BACK_IN, -1.0f);
	Slop_Hatch(SLOP_HATCH_BACK_OUT, -1.0f);
	Slop_RamBarrel(SLOP_RAM_LEFT, -1.0f);
	Slop_RamBarrel(SLOP_RAM_RIGHT, 1.0f);
	Slop_TestRail();
	Slop_GoldBath();
	Slop_FillingStand();
	for (s32 i = 0; i < (s32)len(s_slopCogs); i++)
	{
		Slop_CogPost(&s_slopCogs[i]);
	}
	local_persist const float guards[][3] = {
	    {7.70f, 8.30f, 0.0f}, {13.95f, 15.10f, 0.0f}, {20.44f, 21.30f, 1.0f}, {24.54f, 25.10f, 1.0f}, {32.28f, 34.60f, 0.0f}, {37.08f, 37.90f, 0.0f},
	};
	for (s32 i = 0; i < (s32)len(guards); i++)
	{
		for (s32 side = -1; side <= 1; side += 2)
		{
			if (guards[i][2] * (float)side >= 0.0f)
			{
				Slop_Guard(guards[i][0], guards[i][1], (float)side);
			}
		}
	}
	local_persist const float mouths[] = {8.35f, 9.55f, 18.70f, 20.15f, 36.32f, 37.10f};
	for (s32 i = 0; i < (s32)len(mouths); i++)
	{
		Slop_Gateway(mouths[i]);
	}
	Slop_Curtain(8.38f, 430.0f);
	Slop_Curtain(36.36f, 430.0f);

	// ---- signs
	s = SlopCup_SpotAt(8.18f, 0.0f);
	Slop_SignPost(&s, -s.half - 30.0f, -s.half + 70.0f, 470.0f, 210.0f, -0.40f, SLOP_TEX_SIGN_SECRET);
	s = SlopCup_SpotAt(10.15f, 0.0f);
	Slop_SignPost(&s, s.half + 26.0f, s.half - 90.0f, 460.0f, 200.0f, 0.40f, SLOP_TEX_SIGN_MIND);
	s = SlopCup_SpotAt(15.15f, 0.0f);
	Slop_SignPost(&s, -s.half - 26.0f, -s.half + 70.0f, 440.0f, 210.0f, -0.45f, SLOP_TEX_SIGN_WAY);
	s = SlopCup_SpotAt(18.52f, 0.0f);
	Slop_SignOver(&s, 0.0f, 640.0f, 330.0f, 14.0f, SLOP_TEX_SIGN_TEST, true);
	s = SlopCup_SpotAt(20.95f, 0.0f);
	Slop_SignPost(&s, s.half + 26.0f, s.half - 80.0f, 450.0f, 210.0f, 0.40f, SLOP_TEX_SIGN_DAYS);
	s = SlopCup_SpotAt(25.05f, 0.0f);
	Slop_SignPost(&s, -s.half - 30.0f, -s.half + 70.0f, 450.0f, 210.0f, -0.45f, SLOP_TEX_SIGN_WAY);
	s = SlopCup_SpotAt(28.55f, 0.0f);
	Slop_SignPost(&s, -s.half - 26.0f, -s.half + 80.0f, 450.0f, 220.0f, -0.40f, SLOP_TEX_SIGN_WRONG);
	s = SlopCup_SpotAt(36.22f, 0.0f);
	Slop_SignOver(&s, 0.0f, 700.0f, 330.0f, -10.0f, SLOP_TEX_SIGN_SHIP, true);
	s = SlopCup_SpotAt(38.05f, 0.0f);
	Slop_SignPost(&s, -s.half - 26.0f, -s.half + 90.0f, 480.0f, 230.0f, -0.40f, SLOP_TEX_SIGN_PRIZE);

	// ---- odds and ends
	for (s32 i = 0; i < 10; i++)
	{
		local_persist const float at[10] = {2.75f, 4.75f, 6.45f, 14.85f, 17.75f, 24.95f, 27.15f, 33.45f, 35.45f, 38.75f};
		const float side = (Slop_Hash(i, 1, 721) < 0.5f) ? -1.0f : 1.0f;
		s = SlopCup_SpotAt(at[i], 0.0f);
		for (s32 k = 0; k < 2; k++)
		{
			Slop_Barrel(Slop_At(&s, side * (s.half - 70.0f - 60.0f * (float)k), -4.0f, (float)k * 150.0f), Slop_Hash(i, k, 723), s.segment);
		}
	}
	for (s32 i = 0; i < 7; i++)
	{
		// Girders over the closed parts.
		s = SlopCup_SpotAt((i < 3) ? (8.60f + (float)i * 0.32f) : ((i < 5) ? (18.95f + (float)(i - 3) * 0.80f) : (36.55f + (float)(i - 5) * 0.30f)), 0.0f);
		Slop_Beam(&s, 860.0f, &steel);
	}
	for (s32 i = 0; i < (s32)len(s_slopStains); i++)
	{
		Slop_Spill(&s_slopStains[i]);
	}

	// ---- boosts
	Slop_BoostPads(7.38f, 1);
	Slop_BoostPad(9.35f, 0.0f, 1);
	Slop_BoostPads(13.72f, 1);
	Slop_BoostPads(20.22f, 1);
	Slop_BoostPad(24.28f, 0.0f, 1);
	Slop_BoostPad(27.80f, -0.40f, 1);
	Slop_BoostPads(32.08f, 1);
	Slop_BoostPad(33.62f, -0.30f, 1);
	Slop_BoostPads(36.92f, 1);
	Slop_SortFlat();
}

// ------------------------------------------------------------------ the light

// No sky to speak of. What light there is comes from below.
global_variable const struct SlopDaylight s_slopFactoryLight = {
    .below = {0.92f, 0.40f, 0.20f},
    .horizon = {0.86f, 0.52f, 0.40f},
    .zenith = {0.46f, 0.37f, 0.46f},
    .close = {0.30f, 0.22f, 0.22f},
    .away = {0.50f, 0.31f, 0.25f},
    .sun = {0.44f, 0.38f, 0.44f},
    .azimuth = 70.0f,
    .elevation = 62.0f,
    .sky = {{0.21f, 0.07f, 0.05f},
            {0.70f, 0.27f, 0.10f},
            {0.27f, 0.10f, 0.09f},
            {0.13f, 0.06f, 0.09f},
            {0.08f, 0.05f, 0.09f},
            {0.05f, 0.04f, 0.08f},
            {0.04f, 0.03f, 0.07f}},
    .cloud = {0.36f, 0.17f, 0.14f},
    .clouds = 0.50f,
    .hillLit = {0.17f, 0.08f, 0.09f},
    .hillDark = {0.10f, 0.05f, 0.08f},
    .hills = 0.72f,
    .works = true,
    .top = {0.06f, 0.04f, 0.09f},
    .middle = {0.26f, 0.11f, 0.11f},
    .low = {0.66f, 0.26f, 0.10f},
    .ground = {0.21f, 0.07f, 0.05f},
};

// Stops along the lap worth looking at. Not the last stretch: that would tell.
global_variable const float s_slopFactoryShow[] = {0.4f, 6.4f, 11.4f, 15.6f, 21.4f, 26.6f, 30.6f};

#endif
