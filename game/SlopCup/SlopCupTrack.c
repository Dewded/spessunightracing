#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 1, "Derek's Gullet": the shape of it. The lap is drawn as a
// goose. Roads are ribbons swept along a curve, with the walls as part of the
// same cross-section. Heights, looks and holes in the road are lists of their
// own, all measured in control nodes along the lap (it starts at node 1).

#if defined(CTR_NATIVE)

#define SLOP_SEGMENT_LENGTH 420.0f
#define SLOP_MAIN_WIDTH     4
#define SLOP_LAP_START      1.0f
#define SLOP_LINE_LENGTH    200.0f // the checkered band

// ------------------------------------------------------------------ the lap

struct SlopPlace
{
	s16 x, z, half;
};

global_variable const struct SlopPlace s_slopMain[] = {
    {7810, 1470, 780},    {5040, 1130, 800},                                                                                     // start line
    {2180, 1050, 800},    {-590, 1260, 780},                                                                                     // yard
    {-2520, 2310, 760},   {-3320, 4370, 760},                                                                                    // factory hall
    {-3360, 6640, 760},   {-3360, 8740, 740},                                                                                    // loading dock
    {-3700, 10670, 720},  {-4790, 12770, 700},                                                                                   // cliff road
    {-6890, 13610, 680},                                                                                                         // bridge
    {-9070, 12600, 700},  {-11000, 11680, 740},                                                                                  // the big drop
    {-12680, 10880, 760}, {-13020, 9410, 760},  {-11510, 8570, 760}, {-9490, 8690, 720},                                         // into the beak
    {-7730, 8320, 720},   {-6760, 6720, 720},                                                                                    // down the gullet
    {-6550, 4620, 720},   {-6800, 2520, 740},   {-7560, 500, 860},                                                               // stomach
    {-7390, -1850, 900},  {-5630, -3780, 820},  {-3280, -5040, 760},                                                             // out the back
    {-1010, -5960, 800},  {500, -7560, 780},                                                                                     // meadow, round the foot
    {1260, -9580, 780},   {3110, -10330, 780},  {4700, -9240, 780},  {4960, -7310, 780}, {6470, -5880, 780}, {8570, -4790, 760}, // cave
    {10330, -2940, 740},  {11090, -670, 740},                                                                                    // the last jump
    {10330, 1090, 760},
};

struct SlopHeight
{
	float t;
	s16 y;
	float grade;
};

// Two entries at the same place: a lip with a drop behind it.
global_variable const struct SlopHeight s_slopHeights[] = {
    {1.00f, 0, 0.00f},      {1.70f, 0, 0.00f},      {2.25f, 170, 0.38f},    {2.25f, -60, -0.20f},    {2.80f, -260, -0.03f},   {3.50f, -260, 0.00f},
    {4.60f, 60, 0.16f},     {5.00f, 160, 0.10f},    {5.60f, 290, 0.06f},    {6.00f, 330, 0.10f},     {6.30f, 470, 0.42f},     {6.55f, 390, -0.12f},
    {6.85f, 350, 0.00f},    {7.40f, 560, 0.24f},    {7.72f, 740, 0.30f},    {7.72f, 470, -0.14f},    {8.00f, 440, 0.00f},     {8.50f, 640, 0.20f},
    {9.30f, 1050, 0.16f},   {9.90f, 1240, 0.10f},   {10.60f, 1480, 0.30f},  {10.60f, 1380, -0.16f},  {11.30f, 1270, -0.08f},  {11.95f, 1240, 0.14f},
    {11.95f, 760, -0.30f},  {12.50f, 480, -0.12f},  {13.00f, 400, 0.00f},   {14.00f, 380, 0.00f},    {15.00f, 420, 0.06f},    {16.20f, 640, 0.42f},
    {16.50f, 540, -0.16f},  {17.40f, 400, -0.08f},  {17.90f, 330, -0.08f},  {18.20f, 330, 0.20f},    {18.35f, 340, -0.35f},   {18.80f, 60, -0.20f},
    {19.10f, 40, 0.18f},    {19.25f, 50, -0.36f},   {19.80f, -260, -0.18f}, {20.10f, -280, 0.18f},   {20.25f, -275, -0.36f},  {20.80f, -560, -0.16f},
    {21.30f, -660, 0.00f},  {21.75f, -520, 0.40f},  {22.02f, -620, -0.12f}, {22.40f, -680, 0.00f},   {23.20f, -420, 0.24f},   {23.75f, -140, 0.22f},
    {24.05f, -20, 0.24f},   {24.05f, -620, -0.34f}, {24.70f, -960, -0.14f}, {25.00f, -1000, 0.00f},  {25.15f, -960, 0.22f},   {25.30f, -960, -0.22f},
    {25.45f, -1000, 0.00f}, {25.60f, -960, 0.22f},  {25.75f, -960, -0.24f}, {26.00f, -1030, -0.06f}, {26.60f, -1160, -0.16f}, {27.30f, -1300, 0.00f},
    {28.60f, -1320, 0.02f}, {29.30f, -1200, 0.16f}, {29.70f, -980, 0.36f},  {29.70f, -1130, -0.04f}, {30.40f, -1120, 0.06f},  {31.20f, -860, 0.16f},
    {32.00f, -600, 0.14f},  {33.00f, -260, 0.16f},  {33.70f, 0, 0.16f},     {34.30f, 230, 0.18f},    {35.00f, 420, 0.20f},    {35.25f, 540, 0.34f},
    {35.25f, 330, -0.18f},  {35.70f, 120, -0.16f},  {36.30f, 0, 0.00f},     {37.00f, 0, 0.00f},
};

// Holes in the road, to be jumped. The floor runs from one depth to the other.
struct SlopPit
{
	float from, to;
	s16 floorFrom, floorTo;
	b32 slop; // or nothing at all, a long way down
};

global_variable const struct SlopPit s_slopPits[] = {
    {6.30f, 6.55f, 130, 130, true},
    {16.20f, 16.50f, -900, 330, false},
    {21.75f, 22.02f, -930, -930, true},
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

#define LOOK(t, side, road, blend, face) {t, SLOP_SIDE_##side, SLOP_SIDE_##side, SLOP_ROAD_##road, blend, SLOP_TEX_##face}

global_variable const struct SlopLook s_slopLooks[] = {
    LOOK(1.00f, CANYON, DIRT, 0.0f, STRATA),     LOOK(2.40f, YARD, DIRT, 0.35f, BRICK_A),   LOOK(3.70f, YARD, FLOOR, 0.20f, BRICK_A),
    LOOK(4.85f, HALL, FLOOR, 0.0f, BRICK_A),     LOOK(7.95f, CANYON, DIRT, 0.0f, BRICK_A),  LOOK(8.85f, LEDGE, DIRT, 0.45f, STRATA),
    LOOK(9.90f, BRIDGE, PLANK, 0.12f, PLANK),    LOOK(11.75f, LEDGE, DIRT, 0.12f, STRATA),  LOOK(16.20f, OPEN, DIRT, 0.0f, STRATA),
    LOOK(16.50f, BEAK, TONGUE, 0.0f, BEAK),      LOOK(17.05f, GULLET, CANAL, 0.0f, TONGUE), LOOK(21.05f, STOMACH, FLESH, 0.45f, STOMACH),
    LOOK(23.10f, GULLET, CANAL, 0.45f, STOMACH), LOOK(24.05f, CANYON, DIRT, 0.0f, FEATHER), LOOK(24.90f, BANK, DIRT, 0.40f, GRASS),
    LOOK(29.70f, CANYON, DIRT, 0.60f, STRATA),   LOOK(31.90f, CAVE, CAVE, 0.0f, STRATA),    LOOK(33.90f, CANYON, DIRT, 0.0f, STRATA),
};

#undef LOOK

// Side roads. The ends come from the main road; these are the bends between.
struct SlopBranchPlan
{
	const struct SlopPathNode *node;
	s32 nodes;
	float from, to;      // control nodes of the main road where it leaves and joins
	s8 sideFrom, sideTo; // -1 left, 1 right
	u8 width;            // quadblocks across, and segments of wall it opens
	b32 roofed;
	float gapFrom, gapTo; // part of the way with nothing underneath
};

// The factory's back door, while it is open.
global_variable const struct SlopPathNode s_slopDuct[] = {
    {-760, -130, 2700, 400, SLOP_SIDE_DUCT, SLOP_SIDE_DUCT, SLOP_ROAD_FLOOR},
    {-1390, 30, 3700, 400, SLOP_SIDE_DUCT, SLOP_SIDE_DUCT, SLOP_ROAD_FLOOR},
    {-1980, 170, 4700, 400, SLOP_SIDE_DUCT, SLOP_SIDE_DUCT, SLOP_ROAD_FLOOR},
};

// Planks over the lake, with some of them missing.
global_variable const struct SlopPathNode s_slopLeap[] = {
    {-5100, 760, 11150, 330, SLOP_SIDE_BRIDGE, SLOP_SIDE_BRIDGE, SLOP_ROAD_PLANK},
    {-6500, 1060, 11050, 300, SLOP_SIDE_BRIDGE, SLOP_SIDE_BRIDGE, SLOP_ROAD_PLANK},
    {-7900, 1190, 11350, 330, SLOP_SIDE_BRIDGE, SLOP_SIDE_BRIDGE, SLOP_ROAD_PLANK},
};

// Across the goose's leg, through the tall grass.
global_variable const struct SlopPathNode s_slopMeadow[] = {
    {2100, -1080, -8300, 620, SLOP_SIDE_BANK, SLOP_SIDE_BANK, SLOP_ROAD_MEADOW},
    {3050, -1010, -8420, 620, SLOP_SIDE_BANK, SLOP_SIDE_BANK, SLOP_ROAD_MEADOW},
};

global_variable const struct SlopBranchPlan s_slopBranches[] = {
    {s_slopDuct, len(s_slopDuct), 2.85f, 5.30f, -1, -1, 2, true, 0.0f, 0.0f},
    {s_slopLeap, len(s_slopLeap), 8.22f, 11.12f, 1, 1, 3, false, 0.46f, 0.60f},
    {s_slopMeadow, len(s_slopMeadow), 26.30f, 28.95f, 1, 1, 3, false, 0.0f, 0.0f},
};

global_variable struct SlopTrack s_slopTrack;

struct SlopTrack *SlopCup_Track(void)
{
	return &s_slopTrack;
}

// ------------------------------------------------------------------ vectors

internal struct SlopV3 Slop_V3(float x, float y, float z)
{
	const struct SlopV3 v = {x, y, z};
	return v;
}

internal struct SlopV3 Slop_Add(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(a.x + b.x, a.y + b.y, a.z + b.z);
}

internal struct SlopV3 Slop_Sub(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(a.x - b.x, a.y - b.y, a.z - b.z);
}

internal struct SlopV3 Slop_Mul(struct SlopV3 a, float s)
{
	return Slop_V3(a.x * s, a.y * s, a.z * s);
}

internal float Slop_Dot(struct SlopV3 a, struct SlopV3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

internal struct SlopV3 Slop_Cross(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

internal float Slop_Length(struct SlopV3 a)
{
	return sqrtf(Slop_Dot(a, a));
}

internal struct SlopV3 Slop_Unit(struct SlopV3 a)
{
	const float l = Slop_Length(a);
	return (l > 1e-6f) ? Slop_Mul(a, 1.0f / l) : Slop_V3(0.0f, 1.0f, 0.0f);
}

internal struct SlopV3 Slop_LerpV3(struct SlopV3 a, struct SlopV3 b, float t)
{
	return Slop_Add(a, Slop_Mul(Slop_Sub(b, a), t));
}

// ------------------------------------------------------------------ pieces

s32 SlopCup_AddVertex(struct SlopV3 pos, struct SlopRgb tint)
{
	struct SlopTrack *t = &s_slopTrack;
	if (t->vertCount >= SLOP_MAX_VERTS)
	{
		return SLOP_MAX_VERTS - 1;
	}
	t->pos[t->vertCount] = pos;
	t->tint[t->vertCount] = tint;
	return t->vertCount++;
}

struct SlopBlock *SlopCup_AddBlock(const u16 *index, void *const *tex, u16 quadFlags, u8 terrain, s32 segment, u8 flags)
{
	struct SlopTrack *t = &s_slopTrack;
	struct SlopBlock *b = &t->block[SLOP_MIN(t->blockCount, SLOP_MAX_BLOCKS - 1)];
	t->blockCount = SLOP_MIN(t->blockCount + 1, SLOP_MAX_BLOCKS);
	memset(b, 0, sizeof(*b));
	memcpy(b->v, index, sizeof(b->v));
	for (s32 f = 0; f < 4; f++)
	{
		b->tex[f] = (tex != NULL) ? tex[f] : NULL;
	}
	b->texLow = b->tex[0];
	b->quadFlags = quadFlags;
	b->terrain = terrain;
	b->segment = (u8)segment;
	b->flags = flags;
	return b;
}

void SlopCup_AddLamp(struct SlopV3 pos, struct SlopRgb color, float radius)
{
	struct SlopTrack *t = &s_slopTrack;
	if (t->lampCount < SLOP_MAX_LAMPS)
	{
		struct SlopLamp *lamp = &t->lamp[t->lampCount++];
		lamp->pos = pos;
		lamp->color = color;
		lamp->radius = radius;
	}
}

// -------------------------------------------------------------- cross-section

struct SlopSidePoints
{
	float out[SLOP_SIDE_POINTS];
	float up[SLOP_SIDE_POINTS];
	float rough[SLOP_SIDE_POINTS]; // how far the rock wanders
};

// From the road's edge outward and up. The last points of a roofed side meet
// the other side's over the middle of the road.
internal void Slop_SideShape(enum SlopSide side, float half, struct SlopSidePoints *s)
{
	local_persist const struct SlopSidePoints open[SLOP_SIDE_COUNT] = {
	    [SLOP_SIDE_CANYON] = {{110, 250, 330, 300, 270, 640}, {16, 84, 400, 700, 850, 1230}, {6, 30, 70, 80, 60, 120}},
	    [SLOP_SIDE_BANK] = {{180, 400, 560, 760, 980, 1360}, {20, 70, 330, 560, 700, 1060}, {8, 24, 50, 60, 60, 110}},
	    [SLOP_SIDE_YARD] = {{60, 96, 104, 104, 150, 520}, {30, 74, 390, 700, 770, 860}, {0, 0, 0, 0, 0, 30}},
	    [SLOP_SIDE_HALL] = {{60, 96, 104, 90, 0, 0}, {30, 74, 430, 830, 1080, 1190}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_CAVE] = {{70, 150, 170, 0, 0, 0}, {46, 170, 450, 740, 900, 950}, {8, 40, 80, 90, 80, 60}},
	    [SLOP_SIDE_BRIDGE] = {{6, 34, 40, 20, -60, -160}, {120, 124, -40, -210, -330, -420}, {0, 0, 0, 10, 20, 30}},
	    [SLOP_SIDE_DUCT] = {{30, 50, 54, 40, 0, 0}, {16, 60, 260, 430, 520, 545}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_LEDGE] = {{14, 70, 110, 190, 250, 420}, {130, 146, -90, -520, -1000, -1700}, {0, 6, 30, 90, 130, 190}},
	    [SLOP_SIDE_BEAK] = {{50, 100, 170, 190, 120, 0}, {70, 150, 150, 40, -110, -230}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_STOMACH] = {{120, 250, 330, 210, 0, 0}, {60, 250, 640, 1010, 1240, 1330}, {8, 30, 60, 70, 50, 40}},
	    // Nothing: the end of the road is closed off with everything drawn to its corner.
	    [SLOP_SIDE_OPEN] = {{0, 0, 0, 0, 0, 0}, {0, 0, -100, -300, -600, -900}, {0, 0, 0, 0, 0, 0}},
	};

	*s = open[side];
	if ((side == SLOP_SIDE_HALL) || (side == SLOP_SIDE_DUCT) || (side == SLOP_SIDE_CAVE) || (side == SLOP_SIDE_STOMACH))
	{
		// The roof.
		s->out[3] = (side == SLOP_SIDE_CAVE) ? -0.10f * half : s->out[3];
		s->out[4] = -0.45f * half;
		s->out[5] = -half;
	}
	else if (side == SLOP_SIDE_GULLET)
	{
		for (s32 k = 0; k < SLOP_SIDE_POINTS; k++)
		{
			const float angle = (-29.0f + 119.0f * (float)(k + 1) / 6.0f) * 3.14159265f / 180.0f;
			const float radius = 1.145f * half;
			s->out[k] = radius * cosf(angle) - half;
			s->up[k] = 0.555f * half + radius * sinf(angle);
			s->rough[k] = 0.0f;
		}
	}
}

// Rock wander: one value a corner, the same for everything standing there.
internal struct SlopV3 Slop_Wander(struct SlopV3 p, float amount, s32 seed)
{
	if (amount <= 0.0f)
	{
		return Slop_V3(0.0f, 0.0f, 0.0f);
	}
	const float s = 1.0f / 620.0f;
	const float a = Slop_Noise(p.x * s + 40.0f, p.z * s + p.y * s * 0.7f + 40.0f, 256, 256, seed) - 0.5f;
	const float b = Slop_Noise(p.x * s + 90.0f, p.z * s + p.y * s * 0.7f + 10.0f, 256, 256, seed + 1) - 0.5f;
	const float c = Slop_Noise(p.x * s + 10.0f, p.z * s + p.y * s * 0.7f + 70.0f, 256, 256, seed + 2) - 0.5f;
	return Slop_V3(a * 2.0f * amount, b * 1.6f * amount, c * 2.0f * amount);
}

// Broad patches of lighter and darker, warmer and colder ground: what keeps a
// repeating picture from looking like one.
internal struct SlopRgb Slop_Patchy(struct SlopV3 p, float amount)
{
	const float a = Slop_Noise(p.x / 900.0f + 70.0f, p.z / 900.0f + p.y / 700.0f + 70.0f, 256, 256, 431) - 0.5f;
	const float b = Slop_Noise(p.x / 1700.0f + 30.0f, p.z / 1700.0f + p.y / 1300.0f + 30.0f, 256, 256, 433) - 0.5f;
	const float tone = 1.0f + (a * 1.3f + b * 0.9f) * amount;
	return Slop_Rgb(tone * (1.0f + b * 0.30f * amount), tone, tone * (1.0f - b * 0.34f * amount));
}

internal struct SlopRgb Slop_SideTint(enum SlopSide side)
{
	return (side == SLOP_SIDE_CAVE) ? Slop_Rgb(1.10f, 1.05f, 1.15f) : Slop_Rgb(1.0f, 1.0f, 1.0f);
}

internal float Slop_RoadDish(enum SlopRoad road)
{
	return (road == SLOP_ROAD_CANAL) ? 1.0f : ((road == SLOP_ROAD_TONGUE) ? 0.35f : 0.0f);
}

internal float Slop_RoadBumps(enum SlopRoad road)
{
	return ((road == SLOP_ROAD_DIRT) || (road == SLOP_ROAD_CAVE) || (road == SLOP_ROAD_MEADOW) || (road == SLOP_ROAD_FLESH)) ? 1.0f : 0.0f;
}

// The corners of one row, left wall top to right wall top.
internal void Slop_RowCorners(const struct SlopRow *row, s32 width, struct SlopV3 *out, struct SlopRgb *tint)
{
	const struct SlopPathNode *a = &row->from, *b = &row->to;
	const float change = row->change;
	struct SlopSidePoints shape[2];
	struct SlopRgb sideTint[2];
	for (s32 side = 0; side < 2; side++)
	{
		const enum SlopSide from = (enum SlopSide)((side == 0) ? a->left : a->right);
		const enum SlopSide to = (enum SlopSide)((side == 0) ? b->left : b->right);
		struct SlopSidePoints one, two;
		Slop_SideShape(from, row->half, &one);
		Slop_SideShape(to, row->half, &two);
		for (s32 k = 0; k < SLOP_SIDE_POINTS; k++)
		{
			shape[side].out[k] = Slop_Lerp(one.out[k], two.out[k], change);
			shape[side].up[k] = Slop_Lerp(one.up[k], two.up[k], change);
			shape[side].rough[k] = Slop_Lerp(one.rough[k], two.rough[k], change);
		}
		sideTint[side] = Slop_Mix(Slop_SideTint(from), Slop_SideTint(to), change);
	}
	const float dish = 74.0f * Slop_Lerp(Slop_RoadDish((enum SlopRoad)a->road), Slop_RoadDish((enum SlopRoad)b->road), change);
	const float bumps = 30.0f * row->calm * Slop_Lerp(Slop_RoadBumps((enum SlopRoad)a->road), Slop_RoadBumps((enum SlopRoad)b->road), change);

	s32 n = SLOP_SIDE_POINTS;
	for (s32 p = 0; p <= width * 2; p++)
	{
		const float lateral = -1.0f + (float)p / (float)width;
		struct SlopV3 pos = Slop_Add(row->center, Slop_Mul(row->right, lateral * row->half));
		pos.y += dish * lateral * lateral;
		pos.y += bumps * (Slop_Noise(pos.x / 540.0f + 60.0f, pos.z / 540.0f + 60.0f, 256, 256, 401) - 0.5f);
		pos.y = (row->pit != NULL) ? row->floorY : pos.y;
		out[n] = pos;
		tint[n++] = Slop_Patchy(pos, 0.55f);
	}
	for (s32 side = 0; side < 2; side++)
	{
		const float s = (side == 0) ? -1.0f : 1.0f;
		const struct SlopV3 edge = Slop_Add(row->center, Slop_Mul(row->right, s * row->half));
		for (s32 k = 0; k < SLOP_SIDE_POINTS; k++)
		{
			struct SlopV3 pos = Slop_Add(edge, Slop_Mul(row->right, s * shape[side].out[k]));
			pos.y += dish + shape[side].up[k];
			const s32 at = (side == 0) ? (SLOP_SIDE_POINTS - 1 - k) : (SLOP_SIDE_POINTS + width * 2 + 1 + k);
			const struct SlopRgb patch = Slop_Patchy(pos, 0.75f);
			const struct SlopRgb own = sideTint[side];
			out[at] = Slop_Add(pos, Slop_Wander(pos, shape[side].rough[k], 411));
			tint[at] = Slop_Rgb(patch.r * own.r, patch.g * own.g, patch.b * own.b);
		}
	}
}

internal void Slop_AddRowVertices(const struct SlopRow *row, s32 width)
{
	struct SlopV3 pos[SLOP_ROW_CORNERS];
	struct SlopRgb tint[SLOP_ROW_CORNERS];
	Slop_RowCorners(row, width, pos, tint);
	for (s32 i = 0; i < width * 2 + 1 + SLOP_SIDE_POINTS * 2; i++)
	{
		SlopCup_AddVertex(pos[i], tint[i]);
	}
}

// ------------------------------------------------------------------ curves

internal float Slop_CurveValue(const float *p, float f, float *slope)
{
	const float a = -0.5f * p[0] + 1.5f * p[1] - 1.5f * p[2] + 0.5f * p[3];
	const float b = p[0] - 2.5f * p[1] + 2.0f * p[2] - 0.5f * p[3];
	const float d = -0.5f * p[0] + 0.5f * p[2];
	*slope = (3.0f * a * f + 2.0f * b) * f + d;
	return ((a * f + b) * f + d) * f + p[1];
}

// The lap from above.
internal struct SlopV3 Slop_LapAt(float t, struct SlopV3 *tangent, float *half)
{
	const s32 i = (s32)floorf(t);
	const float f = t - (float)i;
	float x[4], z[4];
	for (s32 k = 0; k < 4; k++)
	{
		const struct SlopPlace *n = &s_slopMain[Slop_Mod(i - 1 + k, len(s_slopMain))];
		x[k] = (float)n->x;
		z[k] = (float)n->z;
	}
	struct SlopV3 pos = {0.0f, 0.0f, 0.0f};
	tangent->y = 0.0f;
	pos.x = Slop_CurveValue(x, f, &tangent->x);
	pos.z = Slop_CurveValue(z, f, &tangent->z);
	*half = Slop_Lerp((float)s_slopMain[Slop_Mod(i, len(s_slopMain))].half, (float)s_slopMain[Slop_Mod(i + 1, len(s_slopMain))].half, Slop_Smooth(f));
	return pos;
}

#define SLOP_CURVE_STEPS 24
#define SLOP_LAP_NODES   ((s32)len(s_slopMain))

// Distance from the start line at every step along the lap's nodes.
global_variable float s_slopReach[len(s_slopMain) * SLOP_CURVE_STEPS + 1];

internal void Slop_MeasureLap(void)
{
	struct SlopV3 tangent;
	float half;
	struct SlopV3 last = Slop_LapAt(SLOP_LAP_START, &tangent, &half);
	s_slopReach[0] = 0.0f;
	for (s32 i = 1; i <= SLOP_LAP_NODES * SLOP_CURVE_STEPS; i++)
	{
		const struct SlopV3 p = Slop_LapAt(SLOP_LAP_START + (float)i / SLOP_CURVE_STEPS, &tangent, &half);
		s_slopReach[i] = s_slopReach[i - 1] + Slop_Length(Slop_Sub(p, last));
		last = p;
	}
}

internal float Slop_ReachOf(float t)
{
	const float at = Slop_Clamp((t - SLOP_LAP_START) * SLOP_CURVE_STEPS, 0.0f, (float)(SLOP_LAP_NODES * SLOP_CURVE_STEPS));
	const s32 i = SLOP_MIN((s32)at, SLOP_LAP_NODES * SLOP_CURVE_STEPS - 1);
	return Slop_Lerp(s_slopReach[i], s_slopReach[i + 1], at - (float)i);
}

internal float Slop_NodeOfReach(float reach)
{
	s32 lo = 0, hi = SLOP_LAP_NODES * SLOP_CURVE_STEPS;
	while (hi - lo > 1)
	{
		const s32 mid = (lo + hi) / 2;
		if (s_slopReach[mid] <= reach)
		{
			lo = mid;
		}
		else
		{
			hi = mid;
		}
	}
	const float f = Slop_Clamp((reach - s_slopReach[lo]) / SLOP_MAX(s_slopReach[hi] - s_slopReach[lo], 1e-3f), 0.0f, 1.0f);
	return SLOP_LAP_START + ((float)lo + f) / SLOP_CURVE_STEPS;
}

#define SLOP_SAME 1e-3f

// Height of the lap; side says which end of a lip is meant (-1 before, 1 behind).
internal float Slop_HeightAt(float t, s32 side, float *grade)
{
	const s32 last = (s32)len(s_slopHeights) - 1;
	s32 k = 0;
	while ((k + 1 < last) && ((side < 0) ? (s_slopHeights[k + 1].t < t - SLOP_SAME) : (s_slopHeights[k + 1].t <= t + SLOP_SAME)))
	{
		k++;
	}
	const struct SlopHeight *a = &s_slopHeights[k], *b = &s_slopHeights[k + 1];
	const float from = Slop_ReachOf(a->t), length = SLOP_MAX(Slop_ReachOf(b->t) - from, 1.0f);
	const float f = Slop_Clamp((Slop_ReachOf(t) - from) / length, 0.0f, 1.0f);
	const float f2 = f * f, f3 = f2 * f;
	*grade = ((float)a->y * (6.0f * f2 - 6.0f * f) + (float)b->y * (6.0f * f - 6.0f * f2)) / length + a->grade * (3.0f * f2 - 4.0f * f + 1.0f) +
	         b->grade * (3.0f * f2 - 2.0f * f);
	return (float)a->y * (2.0f * f3 - 3.0f * f2 + 1.0f) + a->grade * length * (f3 - 2.0f * f2 + f) + (float)b->y * (3.0f * f2 - 2.0f * f3) +
	       b->grade * length * (f3 - f2);
}

// A row of the lap. At an edge, side says which side of it.
internal void Slop_FillLapRow(struct SlopRow *row, float t, s32 side)
{
	struct SlopV3 tangent;
	float grade;
	memset(row, 0, sizeof(*row));
	row->center = Slop_LapAt(t, &tangent, &row->half);
	row->center.y = Slop_HeightAt(t, side, &grade);
	tangent = Slop_Unit(tangent);
	// Left to right across the road (the game has +x on the left when looking
	// along +z). Flat, so walls stand up straight.
	row->right = Slop_V3(-tangent.z, 0.0f, tangent.x);
	tangent.y = grade;
	row->forward = Slop_Unit(tangent);
	row->t = t;
	row->along = Slop_ReachOf(t);
	row->calm = Slop_Clamp(SLOP_MIN(fabsf(t - SLOP_LAP_START), fabsf(t - SLOP_LAP_START - (float)SLOP_LAP_NODES)) * 5.0f - 0.5f, 0.0f, 1.0f);

	s32 k = 0;
	while ((k + 1 < (s32)len(s_slopLooks)) && ((side < 0) ? (s_slopLooks[k + 1].from < t - SLOP_SAME) : (s_slopLooks[k + 1].from <= t + SLOP_SAME)))
	{
		k++;
	}
	const struct SlopLook *to = &s_slopLooks[k], *from = &s_slopLooks[SLOP_MAX(k - 1, 0)];
	row->change = (to->blend > 0.0f) ? Slop_Step(0.0f, 1.0f, (t - to->from) / to->blend) : 1.0f;
	row->from.left = from->left;
	row->from.right = from->right;
	row->from.road = from->road;
	row->to.left = to->left;
	row->to.right = to->right;
	row->to.road = to->road;

	for (s32 i = 0; i < (s32)len(s_slopPits); i++)
	{
		const struct SlopPit *pit = &s_slopPits[i];
		if ((side < 0) ? ((t > pit->from + SLOP_SAME) && (t < pit->to + SLOP_SAME)) : ((t > pit->from - SLOP_SAME) && (t < pit->to - SLOP_SAME)))
		{
			const float f = Slop_Clamp((t - pit->from) / (pit->to - pit->from), 0.0f, 1.0f);
			row->pit = pit;
			row->floorY = Slop_Lerp((float)pit->floorFrom, (float)pit->floorTo, f);
			// The walls go straight across.
			float g;
			row->center.y = Slop_Lerp(Slop_HeightAt(pit->from, -1, &g), Slop_HeightAt(pit->to, 1, &g), f);
		}
	}
}

// Halfway along the change from one node's look to the next, for side roads.
internal float Slop_ChangeAt(float t)
{
	return Slop_Step(0.22f, 0.78f, t - floorf(t));
}

internal const struct SlopPathNode *Slop_NodeAt(const struct SlopPathNode *nodes, s32 count, s32 i)
{
	return &nodes[(s32)Slop_Clamp((float)i, 0.0f, (float)(count - 1))];
}

internal struct SlopV3 Slop_PathAt(const struct SlopPathNode *nodes, s32 count, float t, struct SlopV3 *tangent, float *half)
{
	const s32 i = (s32)floorf(t);
	const float f = t - (float)i;
	float x[4], y[4], z[4];
	for (s32 k = 0; k < 4; k++)
	{
		const struct SlopPathNode *n = Slop_NodeAt(nodes, count, i - 1 + k);
		x[k] = (float)n->x;
		y[k] = (float)n->y;
		z[k] = (float)n->z;
	}
	struct SlopV3 pos;
	pos.x = Slop_CurveValue(x, f, &tangent->x);
	pos.y = Slop_CurveValue(y, f, &tangent->y);
	pos.z = Slop_CurveValue(z, f, &tangent->z);
	*half = Slop_Lerp((float)Slop_NodeAt(nodes, count, i)->half, (float)Slop_NodeAt(nodes, count, i + 1)->half, Slop_Smooth(f));
	return pos;
}

// Rows of a side road, at equal distances.
internal s32 Slop_PathRows(const struct SlopPathNode *nodes, s32 count, struct SlopRow *rows, s32 maxRows)
{
	enum
	{
		STEPS = 24,
		MOST = 16
	};
	float reach[MOST * STEPS + 1];
	struct SlopV3 tangent;
	float half;
	const s32 steps = SLOP_MIN(count - 1, MOST) * STEPS;
	struct SlopV3 last = Slop_PathAt(nodes, count, 0.0f, &tangent, &half);
	reach[0] = 0.0f;
	for (s32 i = 1; i <= steps; i++)
	{
		const struct SlopV3 p = Slop_PathAt(nodes, count, (float)i / STEPS, &tangent, &half);
		reach[i] = reach[i - 1] + Slop_Length(Slop_Sub(p, last));
		last = p;
	}
	const float length = reach[steps];
	const s32 segments = SLOP_MIN((s32)(length / SLOP_SEGMENT_LENGTH + 0.5f), (maxRows - 1) / 2);
	const s32 rowCount = segments * 2 + 1;
	s32 at = 0;
	for (s32 r = 0; r < rowCount; r++)
	{
		struct SlopRow *row = &rows[r];
		const float want = length * (float)r / (float)(rowCount - 1);
		while ((at < steps - 1) && (reach[at + 1] < want))
		{
			at++;
		}
		const float t = ((float)at + Slop_Clamp((want - reach[at]) / SLOP_MAX(reach[at + 1] - reach[at], 1e-3f), 0.0f, 1.0f)) / STEPS;
		memset(row, 0, sizeof(*row));
		row->center = Slop_PathAt(nodes, count, t, &tangent, &row->half);
		row->forward = Slop_Unit(tangent);
		row->right = Slop_Unit(Slop_V3(-tangent.z, 0.0f, tangent.x));
		row->t = t;
		row->along = want;
		row->calm = 1.0f;
		row->from = *Slop_NodeAt(nodes, count, (s32)floorf(t));
		row->to = *Slop_NodeAt(nodes, count, (s32)floorf(t) + 1);
		row->change = Slop_ChangeAt(t);
	}
	return rowCount;
}

// ------------------------------------------------------------------ surfaces

// How many faces a picture stretches over, across and along.
internal void *Slop_Face(enum SlopTexture texture, s32 tu, s32 tv)
{
	s32 nu = 4, nv = 4;
	switch ((s32)texture)
	{
	case SLOP_TEX_SHOULDER:
	case SLOP_TEX_STRATA:
	case SLOP_TEX_BRICK_A:
	case SLOP_TEX_BRICK_B:
	case SLOP_TEX_PLATE:
		nv = 2;
		break;
	case SLOP_TEX_GRASS_LIP:
		nv = 1;
		break;
	case SLOP_TEX_GRASS:
	case SLOP_TEX_KERB:
	case SLOP_TEX_FEATHER:
	case SLOP_TEX_BEAK:
	case SLOP_TEX_ROCK:
	case SLOP_TEX_SHUTTER:
	case SLOP_TEX_TEETH:
		nu = nv = 2;
		break;
	case SLOP_TEX_GULLET:
		nu = 2;
		break;
	case SLOP_TEX_WINDOW:
		nu = nv = 1;
		break;
	default:
		break;
	}
	return SlopCup_Texture(texture, nu, nv, Slop_Mod(tu, nu), Slop_Mod(tv, nv));
}

internal b32 Slop_BeltAt(float t)
{
	return ((t > 5.10f) && (t < 5.62f)) || ((t > 6.95f) && (t < 7.40f));
}

// The slop in the gullet wanders from side to side and leaves the rest dry.
float SlopCup_SlopMiddle(float node)
{
	return 1.5f + 1.15f * sinf(node * 2.6f);
}

b32 SlopCup_SlopStream(float node)
{
	return (node > 17.65f) && (node < 20.95f);
}

// What karts hear and kick up under their wheels.
internal u8 Slop_RoadTerrain(enum SlopRoad road)
{
	switch (road)
	{
	case SLOP_ROAD_FLOOR:
		return TERRAIN_ASPHALT;
	case SLOP_ROAD_CANAL:
	case SLOP_ROAD_TONGUE:
	case SLOP_ROAD_FLESH:
		return TERRAIN_HARDPACK;
	case SLOP_ROAD_CAVE:
		return TERRAIN_STONE;
	case SLOP_ROAD_PLANK:
		return TERRAIN_WOOD;
	case SLOP_ROAD_MEADOW:
		return TERRAIN_SLOWGRASS;
	case SLOP_ROAD_DIRT:
		break;
	}
	return TERRAIN_DIRT;
}

internal const struct SlopPathNode *Slop_RowLook(const struct SlopRow *row)
{
	return (row->change > 0.5f) ? &row->to : &row->from;
}

u8 SlopCup_LaneTerrain(const struct SlopRow *row)
{
	return Slop_RoadTerrain((enum SlopRoad)Slop_RowLook(row)->road);
}

internal void Slop_RoadSurface(enum SlopRoad road, const struct SlopRow *row, s32 strip, s32 width, s32 segment, void **tex, u8 *terrain, b32 mainRoad)
{
	const float t = row->t;
	enum SlopTexture texture = SLOP_TEX_DIRT_A;
	b32 animated = false;
	const b32 inner = (width >= 4) && ((strip == 1) || (strip == 2));
	// One picture covers two pieces across and two along.
	const float pick = Slop_Hash(segment >> 1, strip >> 1, 811);

	*terrain = Slop_RoadTerrain(road);
	switch (road)
	{
	case SLOP_ROAD_DIRT:
		texture = (enum SlopTexture)(SLOP_TEX_DIRT_A + (s32)(pick * 3.999f));
		break;
	case SLOP_ROAD_FLOOR:
		texture = (pick < 0.5f) ? SLOP_TEX_FLOOR_A : SLOP_TEX_FLOOR_B;
		if (mainRoad && inner && Slop_BeltAt(t))
		{
			animated = true;
			*terrain = TERRAIN_METAL;
		}
		break;
	case SLOP_ROAD_CANAL:
		texture = SLOP_TEX_TONGUE;
		if (SlopCup_SlopStream(t) && (fabsf((float)strip - SlopCup_SlopMiddle(t)) < 0.95f))
		{
			// The slop itself lies on top, see Slop_Stream.
			*terrain = TERRAIN_MUD;
		}
		break;
	case SLOP_ROAD_TONGUE:
		texture = SLOP_TEX_TONGUE;
		break;
	case SLOP_ROAD_FLESH:
		texture = SLOP_TEX_STOMACH;
		break;
	case SLOP_ROAD_PLANK:
		texture = SLOP_TEX_PLANK;
		break;
	case SLOP_ROAD_CAVE:
		texture = SLOP_TEX_CAVE_FLOOR;
		break;
	case SLOP_ROAD_MEADOW:
		texture = SLOP_TEX_TALL_GRASS;
		break;
	}

	for (s32 f = 0; f < 4; f++)
	{
		const s32 tu = strip * 2 + (f & 1);
		// The top of the picture points ahead.
		const s32 tv = -(segment * 2 + ((f < 2) ? 1 : 0)) - 1;
		if (animated)
		{
			tex[f] = SlopCup_AnimatedTexture(SLOP_ANIM_BELT, 2, 2, Slop_Mod(tu, 2), Slop_Mod(tv, 2));
		}
		else if (mainRoad && (segment == 0))
		{
			// The start line: two rows of big squares.
			tex[f] = SlopCup_Texture(SLOP_TEX_CHECKER, 2, 4, Slop_Mod(tu, 2), Slop_Mod(tv, 4));
		}
		else
		{
			tex[f] = Slop_Face(texture, tu, tv);
		}
	}
}

// One quadblock of wall: band 0 is the foot, 1 the wall, 2 the top.
internal void Slop_SideSurface(enum SlopSide side, s32 band, s32 segment, b32 rightWall, b32 pit, void **tex, u16 *quadFlags, u8 *terrain)
{
	const b32 lampHere = (segment % 5) == 2;
	const float pick = Slop_Hash(segment >> 1, rightWall ? 1 : 2, 821);
	for (s32 f = 0; f < 4; f++)
	{
		const b32 low = f >= 2;
		const s32 run = segment * 2 + (rightWall ? (1 - (f & 1)) : (f & 1));
		const s32 tu = rightWall ? -run : run;
		s32 tv = low ? 1 : 0;
		enum SlopTexture texture = SLOP_TEX_STRATA;

		switch (side)
		{
		case SLOP_SIDE_CANYON:
		case SLOP_SIDE_BANK:
			if (band == 0)
			{
				texture = SLOP_TEX_SHOULDER;
			}
			else if (band == 1)
			{
				texture = (side == SLOP_SIDE_BANK) ? SLOP_TEX_TALL_GRASS : SLOP_TEX_STRATA;
			}
			else
			{
				texture = (low && (side == SLOP_SIDE_CANYON)) ? SLOP_TEX_GRASS_LIP : SLOP_TEX_GRASS;
			}
			break;
		case SLOP_SIDE_YARD:
		case SLOP_SIDE_HALL:
			texture = ((band == 0) && !pit) ? SLOP_TEX_KERB : ((band == 2) ? SLOP_TEX_PLATE : ((pick > 0.80f) ? SLOP_TEX_BRICK_B : SLOP_TEX_BRICK_A));
			if ((band == 1) && !low && (side == SLOP_SIDE_HALL) && lampHere)
			{
				texture = SLOP_TEX_WINDOW;
			}
			break;
		case SLOP_SIDE_GULLET:
			texture = SLOP_TEX_GULLET;
			tv = 3 - (band * 2 + (low ? 0 : 1));
			break;
		case SLOP_SIDE_STOMACH:
			texture = SLOP_TEX_STOMACH;
			tv = 3 - (band * 2 + (low ? 0 : 1));
			break;
		case SLOP_SIDE_CAVE:
			texture = SLOP_TEX_ROCK;
			break;
		case SLOP_SIDE_BRIDGE:
			texture = SLOP_TEX_PLANK;
			break;
		case SLOP_SIDE_DUCT:
			texture = SLOP_TEX_PLATE;
			break;
		case SLOP_SIDE_LEDGE:
			texture = SLOP_TEX_STRATA;
			break;
		case SLOP_SIDE_BEAK:
			texture = (band == 0) ? SLOP_TEX_TONGUE : SLOP_TEX_BEAK;
			break;
		case SLOP_SIDE_OPEN:
		case SLOP_SIDE_COUNT:
			break;
		}
		tex[f] = Slop_Face(texture, tu, tv);
	}

	*terrain = TERRAIN_NONE;
	*quadFlags = QUADBLOCK_FLAG_COLLISION_SURFACE;
	if ((band == 0) && !pit)
	{
		if ((side == SLOP_SIDE_CANYON) || (side == SLOP_SIDE_BANK) || (side == SLOP_SIDE_GULLET) || (side == SLOP_SIDE_CAVE) || (side == SLOP_SIDE_STOMACH))
		{
			*quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE;
			*terrain = ((side == SLOP_SIDE_CANYON) || (side == SLOP_SIDE_BANK)) ? TERRAIN_GRASS : ((side == SLOP_SIDE_CAVE) ? TERRAIN_STONE : TERRAIN_HARDPACK);
		}
	}
	else if (band == 2)
	{
		*quadFlags = 0;
	}
}

// ------------------------------------------------------------------ ribbons

#define SLOP_CUT_LOW 1 // foot and wall gone
#define SLOP_CUT_TOP 2 // top gone too

struct SlopCuts
{
	u8 side[2][SLOP_MAX_ROWS];
};

global_variable struct SlopCuts s_slopCuts;

internal u16 Slop_RowVertex(const struct SlopRibbon *r, s32 row, s32 column)
{
	return (u16)(r->firstVertex + row * r->perRow + column);
}

internal void Slop_StripIndex(const struct SlopRibbon *r, s32 row, s32 column, s32 turn, u16 *v)
{
	// Corner and middle numbering of a quadblock: 0 1 / 2 3, 4 top, 5 left, 6 middle, 7 right, 8 bottom.
	u16 g[3][3]; // [along][across]
	for (s32 i = 0; i < 3; i++)
	{
		for (s32 j = 0; j < 3; j++)
		{
			g[i][j] = Slop_RowVertex(r, row + i, column + j);
		}
	}
	const u16 road[9] = {g[2][0], g[2][2], g[0][0], g[0][2], g[2][1], g[1][0], g[1][1], g[1][2], g[0][1]};
	const u16 left[9] = {g[0][0], g[2][0], g[0][2], g[2][2], g[1][0], g[0][1], g[1][1], g[2][1], g[1][2]};
	const u16 right[9] = {g[2][2], g[0][2], g[2][0], g[0][0], g[1][2], g[2][1], g[1][1], g[0][1], g[1][0]};
	memcpy(v, (turn == 0) ? road : ((turn < 0) ? left : right), sizeof(road));
}

// Odd rows of the walls sit halfway between their neighbours: big flat faces.
internal void Slop_FlattenSides(const struct SlopRibbon *r)
{
	struct SlopTrack *t = &s_slopTrack;
	for (s32 row = 1; row + 1 < r->rows; row += 2)
	{
		for (s32 c = 0; c < r->perRow; c++)
		{
			if ((c >= SLOP_SIDE_POINTS - 1) && (c <= r->perRow - SLOP_SIDE_POINTS))
			{
				continue;
			}
			t->pos[Slop_RowVertex(r, row, c)] = Slop_LerpV3(t->pos[Slop_RowVertex(r, row - 1, c)], t->pos[Slop_RowVertex(r, row + 1, c)], 0.5f);
		}
	}
}

internal b32 Slop_Flat(const u16 *v)
{
	const struct SlopV3 *p = s_slopTrack.pos;
	return Slop_Length(Slop_Cross(Slop_Sub(p[v[3]], p[v[0]]), Slop_Sub(p[v[2]], p[v[1]]))) < 900.0f;
}

// The upright piece where the road or its walls change at once.
internal void Slop_UprightPiece(const struct SlopRibbon *r, s32 segment, const struct SlopRow *row)
{
	const s32 blocksAcross = r->width + SLOP_SIDE_POINTS;
	for (s32 k = 0; k < blocksAcross; k++)
	{
		u16 v[9];
		void *tex[4];
		const b32 leftWall = k < SLOP_SIDE_POINTS / 2, rightWall = k >= SLOP_SIDE_POINTS / 2 + r->width;
		const s32 band = leftWall ? (SLOP_SIDE_POINTS / 2 - 1 - k) : (rightWall ? (k - SLOP_SIDE_POINTS / 2 - r->width) : 0);
		Slop_StripIndex(r, segment * 2, k * 2, leftWall ? -1 : (rightWall ? 1 : 0), v);
		if (Slop_Flat(v))
		{
			continue;
		}
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = Slop_Face((enum SlopTexture)row->face, k * 2 + (f & 1), f >> 1);
		}
		struct SlopBlock *block = SlopCup_AddBlock(v, tex, (band < 2) ? QUADBLOCK_FLAG_COLLISION_SURFACE : 0, TERRAIN_NONE, segment, 0);
		block->ribbon = (u8)(r - s_slopTrack.ribbon);
	}
}

internal void Slop_RibbonBlocks(const struct SlopRibbon *r, const struct SlopCuts *cuts, b32 mainRoad)
{
	const s32 segments = (r->rows - 1) / 2;
	const s32 blocksAcross = r->width + SLOP_SIDE_POINTS;
	for (s32 segment = 0; segment < segments; segment++)
	{
		const s32 rowAt = segment * 2;
		const struct SlopRow *row = &r->row[rowAt + 1];
		if (row->upright)
		{
			Slop_UprightPiece(r, segment, row);
			continue;
		}
		const struct SlopPathNode *look = Slop_RowLook(row);
		const b32 pit = row->pit != NULL;

		for (s32 k = 0; k < blocksAcross; k++)
		{
			u16 v[9];
			void *tex[4];
			u16 quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE;
			u8 terrain = TERRAIN_ASPHALT, flags = 0;
			const b32 leftWall = k < SLOP_SIDE_POINTS / 2;
			const b32 rightWall = k >= SLOP_SIDE_POINTS / 2 + r->width;

			if (leftWall || rightWall)
			{
				const s32 band = leftWall ? (SLOP_SIDE_POINTS / 2 - 1 - k) : (k - SLOP_SIDE_POINTS / 2 - r->width);
				const u8 cut = (cuts != NULL) ? cuts->side[rightWall ? 1 : 0][segment] : 0;
				const enum SlopSide side = (enum SlopSide)(leftWall ? look->left : look->right);
				if (((band < 2) && ((cut & SLOP_CUT_LOW) != 0)) || ((band == 2) && ((cut & SLOP_CUT_TOP) != 0)) || (side == SLOP_SIDE_OPEN))
				{
					continue;
				}
				Slop_StripIndex(r, rowAt, k * 2, leftWall ? -1 : 1, v);
				Slop_SideSurface(side, band, segment, rightWall, pit, tex, &quadFlags, &terrain);
			}
			else
			{
				const s32 strip = k - SLOP_SIDE_POINTS / 2;
				Slop_StripIndex(r, rowAt, k * 2, 0, v);
				if (pit && !row->pit->slop)
				{
					continue;
				}
				if (pit)
				{
					for (s32 f = 0; f < 4; f++)
					{
						tex[f] = SlopCup_AnimatedTexture(SLOP_ANIM_SLOP, 2, 2, (strip * 2 + (f & 1)) & 1, (segment * 2 + (f >> 1)) & 1);
					}
					quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE;
					terrain = TERRAIN_MUD;
					flags = SLOP_BLOCK_GLOW;
				}
				else
				{
					Slop_RoadSurface((enum SlopRoad)look->road, row, strip, r->width, segment, tex, &terrain, mainRoad);
				}
			}
			struct SlopBlock *block = SlopCup_AddBlock(v, tex, quadFlags, terrain, segment, flags);
			block->ribbon = (u8)(r - s_slopTrack.ribbon);
		}

		// Light where the furnaces glow, and a little of it from the slop.
		for (s32 side = 0; side < 2; side++)
		{
			const enum SlopSide kind = (enum SlopSide)((side == 0) ? look->left : look->right);
			const b32 hall = (kind == SLOP_SIDE_HALL) && ((segment % 5) == 2);
			const b32 inside = ((kind == SLOP_SIDE_GULLET) || (kind == SLOP_SIDE_STOMACH)) && ((segment & 1) == side);
			const b32 cave = (kind == SLOP_SIDE_CAVE) && ((segment & 1) == side);
			if (hall || inside || cave)
			{
				struct SlopV3 p = s_slopTrack.pos[Slop_RowVertex(r, rowAt + 1, (side == 0) ? 2 : r->perRow - 3)];
				p = Slop_Add(p, Slop_Mul(row->right, (side == 0) ? 130.0f : -130.0f));
				SlopCup_AddLamp(p, hall ? Slop_Rgb(2.1f, 1.15f, 0.50f) : (cave ? Slop_Rgb(0.70f, 1.05f, 1.15f) : Slop_Rgb(1.75f, 1.02f, 0.76f)), 1900.0f);
			}
		}
		if (pit && row->pit->slop)
		{
			SlopCup_AddLamp(Slop_V3(row->center.x, row->floorY + 120.0f, row->center.z), Slop_Rgb(0.42f, 1.25f, 0.42f), 900.0f);
		}
	}
}

float SlopCup_NodeToRow(float node)
{
	// The lap starts at control node 1.
	node += (node < SLOP_LAP_START) ? (float)SLOP_LAP_NODES : 0.0f;
	const struct SlopRibbon *r = &s_slopTrack.ribbon[0];
	s32 lo = 0, hi = r->rows - 1;
	while (hi - lo > 1)
	{
		const s32 mid = (lo + hi) / 2;
		if (r->row[mid].t <= node)
		{
			lo = mid;
		}
		else
		{
			hi = mid;
		}
	}
	const float a = r->row[lo].t, b = r->row[hi].t;
	return (float)lo + ((b > a) ? Slop_Clamp((node - a) / (b - a), 0.0f, 1.0f) : 0.0f);
}

struct SlopV3 SlopCup_RoadPoint(const struct SlopRibbon *r, s32 row, float side)
{
	const float across = (side + 1.0f) * 0.5f * (float)(r->width * 2);
	const s32 p = (s32)Slop_Clamp(floorf(across), 0.0f, (float)(r->width * 2 - 1));
	return Slop_LerpV3(s_slopTrack.pos[Slop_RowVertex(r, row, SLOP_SIDE_POINTS + p)], s_slopTrack.pos[Slop_RowVertex(r, row, SLOP_SIDE_POINTS + p + 1)],
	                   across - (float)p);
}

struct SlopSpot SlopCup_SpotAt(float node, float side)
{
	const struct SlopRibbon *r = &s_slopTrack.ribbon[0];
	const float at = SlopCup_NodeToRow(node);
	const s32 i = SLOP_MIN((s32)at, r->rows - 2);
	const float f = at - (float)i;
	const struct SlopRow *a = &r->row[i], *b = &r->row[i + 1];
	struct SlopSpot spot;
	spot.pos = Slop_LerpV3(SlopCup_RoadPoint(r, i, side), SlopCup_RoadPoint(r, i + 1, side), f);
	spot.forward = Slop_Unit(Slop_LerpV3(a->forward, b->forward, f));
	spot.right = Slop_Unit(Slop_LerpV3(a->right, b->right, f));
	spot.half = Slop_Lerp(a->half, b->half, f);
	spot.segment = i / 2;
	return spot;
}

// Where the road breaks off or its walls change at once.
struct SlopBreak
{
	float t;
	b32 upright;
	u8 face;
};

internal s32 Slop_AddBreak(struct SlopBreak *list, s32 count, float t, b32 upright, u8 face)
{
	for (s32 i = 0; i < count; i++)
	{
		if (fabsf(list[i].t - t) < SLOP_SAME)
		{
			return count; // the first one said what it looks like
		}
	}
	s32 at = count;
	while ((at > 0) && (list[at - 1].t > t))
	{
		list[at] = list[at - 1];
		at--;
	}
	list[at] = (struct SlopBreak){t, upright, face};
	return count + 1;
}

internal u8 Slop_BreakFace(float t)
{
	struct SlopRow row;
	Slop_FillLapRow(&row, t, -1);
	switch ((s32)row.to.left)
	{
	case SLOP_SIDE_HALL:
	case SLOP_SIDE_YARD:
		return SLOP_TEX_BRICK_A;
	case SLOP_SIDE_STOMACH:
	case SLOP_SIDE_GULLET:
		return SLOP_TEX_STOMACH;
	case SLOP_SIDE_BRIDGE:
		return SLOP_TEX_PLANK;
	default:
		return SLOP_TEX_STRATA;
	}
}

internal b32 Slop_BuildMainRibbon(void)
{
	struct SlopTrack *t = &s_slopTrack;
	struct SlopRibbon *r = &t->ribbon[t->ribbonCount++];
	struct SlopBreak breaks[64];
	s32 count = 0;

	Slop_MeasureLap();
	t->mainLength = s_slopReach[SLOP_LAP_NODES * SLOP_CURVE_STEPS];
	const float end = SLOP_LAP_START + (float)SLOP_LAP_NODES;
	count = Slop_AddBreak(breaks, count, Slop_NodeOfReach(SLOP_LINE_LENGTH), false, 0);
	for (s32 i = 1; i < (s32)len(s_slopLooks); i++)
	{
		if (s_slopLooks[i].blend <= 0.0f)
		{
			count = Slop_AddBreak(breaks, count, s_slopLooks[i].from, true, s_slopLooks[i].face);
		}
	}
	for (s32 i = 0; i < (s32)len(s_slopPits); i++)
	{
		count = Slop_AddBreak(breaks, count, s_slopPits[i].from, true, Slop_BreakFace(s_slopPits[i].from));
		count = Slop_AddBreak(breaks, count, s_slopPits[i].to, true, Slop_BreakFace(s_slopPits[i].to));
	}
	for (s32 i = 0; i + 1 < (s32)len(s_slopHeights); i++)
	{
		if (s_slopHeights[i + 1].t - s_slopHeights[i].t < SLOP_SAME)
		{
			count = Slop_AddBreak(breaks, count, s_slopHeights[i].t, true, Slop_BreakFace(s_slopHeights[i].t));
		}
	}
	count = Slop_AddBreak(breaks, count, end, false, 0);

	r->row = &t->rowStore[t->rowCount];
	r->width = SLOP_MAIN_WIDTH;
	r->perRow = SLOP_MAIN_WIDTH * 2 + 1 + SLOP_SIDE_POINTS * 2;
	r->closed = true;
	r->rows = 0;
	r->firstVertex = t->vertCount;
	float from = SLOP_LAP_START;
	for (s32 i = 0; i < count; i++)
	{
		const float a = Slop_ReachOf(from), b = Slop_ReachOf(breaks[i].t);
		const s32 steps = SLOP_MAX((s32)((b - a) / SLOP_SEGMENT_LENGTH + 0.5f), 1) * 2;
		if (r->rows + steps + 3 > SLOP_MAX_ROWS)
		{
			return false;
		}
		// The first row is there already when nothing breaks off here.
		for (s32 k = ((i == 0) || breaks[i - 1].upright) ? 0 : 1; k <= steps; k++)
		{
			const float at = (k == 0) ? from : ((k == steps) ? breaks[i].t : Slop_NodeOfReach(Slop_Lerp(a, b, (float)k / (float)steps)));
			Slop_FillLapRow(&r->row[r->rows++], at, (k == 0) ? 1 : ((k == steps) ? -1 : 0));
		}
		if (breaks[i].upright)
		{
			// Its middle row; the corners are set below.
			struct SlopRow *row = &r->row[r->rows];
			*row = r->row[r->rows - 1];
			row->upright = true;
			row->face = breaks[i].face;
			r->rows++;
		}
		from = breaks[i].t;
	}
	t->rowCount += r->rows;
	t->mainSegments = (r->rows - 1) / 2;
	for (s32 i = 0; i < r->rows; i++)
	{
		Slop_AddRowVertices(&r->row[i], r->width);
	}
	for (s32 c = 0; c < r->perRow; c++)
	{
		for (s32 i = 1; i + 1 < r->rows; i += 2)
		{
			if (r->row[i].upright)
			{
				t->pos[Slop_RowVertex(r, i, c)] = Slop_LerpV3(t->pos[Slop_RowVertex(r, i - 1, c)], t->pos[Slop_RowVertex(r, i + 1, c)], 0.5f);
			}
		}
		// The lap closes on itself exactly.
		t->pos[Slop_RowVertex(r, r->rows - 1, c)] = t->pos[Slop_RowVertex(r, 0, c)];
		t->tint[Slop_RowVertex(r, r->rows - 1, c)] = t->tint[Slop_RowVertex(r, 0, c)];
	}
	Slop_FlattenSides(r);
	return true;
}

// The opening in the main road's wall a side road starts from (or ends in), as
// that road's first (or last) row of vertices.
internal void Slop_OpeningRow(const struct SlopBranchPlan *plan, s32 segment, s32 side, b32 leaving, struct SlopV3 *out)
{
	const struct SlopRibbon *m = &s_slopTrack.ribbon[0];
	const struct SlopV3 *pos = s_slopTrack.pos;
	const s32 rowNear = segment * 2;
	const s32 span = plan->width * 2;
	// Which end of the opening is on the side road's left.
	const b32 leftIsAhead = (side > 0) == leaving;
	const s32 edge = (side > 0) ? m->perRow - 1 - SLOP_SIDE_POINTS : SLOP_SIDE_POINTS;
	const s32 step = (side > 0) ? 1 : -1;
	const s32 leftRow = leftIsAhead ? rowNear + span : rowNear;
	const s32 rightRow = leftIsAhead ? rowNear : rowNear + span;
	const s32 inward = leftIsAhead ? -1 : 1;

	for (s32 p = 0; p <= span; p++)
	{
		out[SLOP_SIDE_POINTS + p] = pos[Slop_RowVertex(m, leftRow + inward * p, edge)];
	}
	for (s32 k = 0; k < SLOP_SIDE_POINTS; k++)
	{
		s32 lr = leftRow, rr = rightRow, kk = k + 1;
		if (plan->roofed && (k >= 4))
		{
			// Along the wall's upper edge instead: the main roof stays.
			lr = leftRow + inward * (k - 3);
			rr = rightRow - inward * (k - 3);
			kk = 4;
		}
		out[SLOP_SIDE_POINTS - 1 - k] = pos[Slop_RowVertex(m, lr, edge + step * kk)];
		out[SLOP_SIDE_POINTS + span + 1 + k] = pos[Slop_RowVertex(m, rr, edge + step * kk)];
	}
}

internal struct SlopPathNode Slop_OpeningNode(const struct SlopBranchPlan *plan, s32 segment, s32 side, float out, const struct SlopPathNode *like)
{
	const struct SlopRibbon *m = &s_slopTrack.ribbon[0];
	const s32 row = segment * 2 + plan->width;
	const s32 edge = (side > 0) ? m->perRow - 1 - SLOP_SIDE_POINTS : SLOP_SIDE_POINTS;
	const struct SlopV3 p = Slop_Add(s_slopTrack.pos[Slop_RowVertex(m, row, edge)], Slop_Mul(m->row[row].right, (float)side * out));
	struct SlopPathNode node = *like;
	node.x = (s16)p.x;
	node.y = (s16)p.y;
	node.z = (s16)p.z;
	return node;
}

internal s32 Slop_SegmentOf(float node)
{
	return (s32)(SlopCup_NodeToRow(node) * 0.5f);
}

internal void Slop_BuildBranch(const struct SlopBranchPlan *plan)
{
	struct SlopTrack *t = &s_slopTrack;
	const s32 from = Slop_SegmentOf(plan->from);
	const s32 to = Slop_SegmentOf(plan->to);
	struct SlopPathNode nodes[16];
	s32 count = 0;

	nodes[count++] = Slop_OpeningNode(plan, from, plan->sideFrom, 0.0f, &plan->node[0]);
	nodes[count++] = Slop_OpeningNode(plan, from, plan->sideFrom, 520.0f, &plan->node[0]);
	for (s32 i = 0; i < plan->nodes; i++)
	{
		nodes[count++] = plan->node[i];
	}
	nodes[count++] = Slop_OpeningNode(plan, to, plan->sideTo, 520.0f, &plan->node[plan->nodes - 1]);
	nodes[count++] = Slop_OpeningNode(plan, to, plan->sideTo, 0.0f, &plan->node[plan->nodes - 1]);

	for (s32 i = 0; i < plan->width; i++)
	{
		const u8 cut = plan->roofed ? SLOP_CUT_LOW : (SLOP_CUT_LOW | SLOP_CUT_TOP);
		s_slopCuts.side[(plan->sideFrom > 0) ? 1 : 0][from + i] |= cut;
		s_slopCuts.side[(plan->sideTo > 0) ? 1 : 0][to + i] |= cut;
	}

	struct SlopRibbon *r = &t->ribbon[t->ribbonCount++];
	r->row = &t->rowStore[t->rowCount];
	r->width = plan->width;
	r->perRow = plan->width * 2 + 1 + SLOP_SIDE_POINTS * 2;
	r->closed = false;
	r->ownNodes = plan->gapTo <= plan->gapFrom;
	r->leaves = from;
	r->joins = to;
	r->firstVertex = t->vertCount;
	r->rows = Slop_PathRows(nodes, count, r->row, (s32)len(t->rowStore) - t->rowCount);
	t->rowCount += r->rows;
	for (s32 i = 0; i < r->rows; i++)
	{
		Slop_AddRowVertices(&r->row[i], r->width);
	}
	Slop_FlattenSides(r);

	// Grow out of the main road's wall over the first rows, and back into it.
	struct SlopV3 open[SLOP_SIDE_POINTS * 2 + 2 * 8 + 1];
	for (s32 end = 0; end < 2; end++)
	{
		Slop_OpeningRow(plan, end ? to : from, end ? plan->sideTo : plan->sideFrom, end == 0, open);
		const s32 firstRow = end ? r->rows - 1 : 0;
		const struct SlopV3 origin = r->row[firstRow].center;
		for (s32 i = 0; i < 5; i++)
		{
			local_persist const float weight[5] = {1.0f, 0.62f, 0.32f, 0.12f, 0.02f};
			const s32 row = end ? firstRow - i : i;
			const struct SlopV3 moved = Slop_Sub(r->row[row].center, origin);
			for (s32 c = 0; c < r->perRow; c++)
			{
				struct SlopV3 *p = &t->pos[Slop_RowVertex(r, row, c)];
				*p = Slop_LerpV3(*p, Slop_Add(open[c], moved), weight[i]);
			}
		}
	}

	const s32 firstBlock = t->blockCount;
	Slop_RibbonBlocks(r, NULL, false);

	// A gap: the planks there are gone.
	if (plan->gapTo > plan->gapFrom)
	{
		const s32 segments = (r->rows - 1) / 2;
		const s32 across = r->width + SLOP_SIDE_POINTS;
		s32 kept = firstBlock;
		for (s32 b = firstBlock; b < t->blockCount; b++)
		{
			const float place = ((float)((b - firstBlock) / across) + 0.5f) / (float)segments;
			if ((place < plan->gapFrom) || (place > plan->gapTo))
			{
				t->block[kept++] = t->block[b];
			}
		}
		t->blockCount = kept;
	}
}

// The shutter hangs in the duct's opening on the yard's side.
internal void Slop_BuildShutter(void)
{
	struct SlopTrack *t = &s_slopTrack;
	const struct SlopBranchPlan *plan = &s_slopBranches[0];
	const struct SlopRibbon *m = &t->ribbon[0];
	const s32 row = Slop_SegmentOf(plan->from) * 2;
	const s32 edge = SLOP_SIDE_POINTS;
	struct SlopShutter *s = &t->shutter;
	u16 grid[3][5];

	s->firstBlock = t->blockCount;
	s->vertCount = 0;
	for (s32 j = 0; j < 3; j++)
	{
		for (s32 i = 0; i < 5; i++)
		{
			// In the left wall, seen from the road: the far end is on the right.
			const s32 at = row + i;
			const struct SlopV3 low = t->pos[Slop_RowVertex(m, at, edge)];
			const struct SlopV3 high = t->pos[Slop_RowVertex(m, at, edge - 4)];
			struct SlopV3 p = Slop_LerpV3(high, low, (float)j * 0.5f);
			p.x = low.x;
			p.z = low.z;
			grid[j][i] = (u16)SlopCup_AddVertex(p, Slop_Rgb(1.0f, 1.0f, 1.0f));
			s->verts[s->vertCount] = grid[j][i];
			s->baseY[s->vertCount++] = p.y;
		}
	}
	for (s32 i = 0; i < 2; i++)
	{
		const u16 *a = &grid[0][i * 2], *b = &grid[1][i * 2], *c = &grid[2][i * 2];
		const u16 v[9] = {a[0], a[2], c[0], c[2], a[1], b[0], b[1], b[2], c[1]};
		void *tex[4];
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = SlopCup_Texture(SLOP_TEX_SHUTTER, 2, 2, f & 1, f >> 1);
		}
		SlopCup_AddBlock(v, tex, QUADBLOCK_FLAG_COLLISION_SURFACE, TERRAIN_NONE, Slop_SegmentOf(plan->from), SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED);
	}
	s->blocks = t->blockCount - s->firstBlock;
	s->center = t->pos[grid[1][2]];
}

b32 SlopCup_BuildMesh(void)
{
	struct SlopTrack *t = &s_slopTrack;
	memset(t, 0, sizeof(*t));
	memset(&s_slopCuts, 0, sizeof(s_slopCuts));

	if (!Slop_BuildMainRibbon())
	{
		Platform_LogError("[Slop Cup] The lap has too many pieces\n");
		return false;
	}
	for (s32 i = 0; i < (s32)len(s_slopBranches); i++)
	{
		Slop_BuildBranch(&s_slopBranches[i]);
	}
	Slop_RibbonBlocks(&t->ribbon[0], &s_slopCuts, true);
	Slop_BuildShutter();
	SlopCup_BuildProps();

	if ((t->vertCount >= SLOP_MAX_VERTS) || (t->blockCount >= SLOP_MAX_BLOCKS))
	{
		Platform_LogError("[Slop Cup] The track is too big: %d corners, %d pieces\n", t->vertCount, t->blockCount);
		return false;
	}
	return true;
}

#endif
