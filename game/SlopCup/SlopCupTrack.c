#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: the shape of a track. Roads are ribbons swept along a curve, with the
// walls as part of the same cross-section. Heights, looks and holes in the road
// are lists of their own, all measured in control nodes along the lap (it starts
// at node 1). What is in the lists is up to each track, see SlopCupDerek.c.

#if defined(CTR_NATIVE)

#define SLOP_SEGMENT_LENGTH 420.0f
#define SLOP_MAIN_WIDTH     4
#define SLOP_LAP_START      1.0f
#define SLOP_LINE_LENGTH    200.0f // the checkered band

#define SLOP_SLIP_ANGLE     0.61f   // where they leave and join, in radians
#define SLOP_SLIP_LENGTH    1150.0f // until they are as wide as they should be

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

internal struct SlopV3 Slop_Min3(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(SLOP_MIN(a.x, b.x), SLOP_MIN(a.y, b.y), SLOP_MIN(a.z, b.z));
}

internal struct SlopV3 Slop_Max3(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(SLOP_MAX(a.x, b.x), SLOP_MAX(a.y, b.y), SLOP_MAX(a.z, b.z));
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

void SlopCup_AddRipple(s32 vertex, float turns, b32 sways)
{
	struct SlopTrack *t = &s_slopTrack;
	if (t->rippleCount >= SLOP_MAX_RIPPLES)
	{
		return;
	}
	// The game adds the sway to x and y in one go: near 0 it would carry over into y.
	const b32 room = fabsf(t->pos[vertex].x) > 40.0f;
	struct SlopRipple *r = &t->ripple[t->rippleCount++];
	r->vertex = (u16)vertex;
	r->flags = (u16)(0x4000 | ((sways && room) ? 0x8000 : 0) | ((s32)floorf(turns * 4096.0f) & 0xfff));
}

struct SlopBlock *SlopCup_AddBlock(const u16 *index, void *const *tex, u16 quadFlags, u8 terrain, s32 segment, u16 flags)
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
	b->flags = flags | t->also;
	return b;
}

// Under the bottom of a hole. (Liquids have their own, see SlopCup_Pour.)
void SlopCup_AddCatcher(const u16 *surface, s32 segment)
{
	u16 v[9];
	for (s32 i = 0; i < 9; i++)
	{
		v[i] = (u16)SlopCup_AddVertex(Slop_Sub(s_slopTrack.pos[surface[i]], Slop_V3(0.0f, 26.0f, 0.0f)), Slop_Rgb(1.0f, 1.0f, 1.0f));
	}
	SlopCup_AddBlock(v, NULL, QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE, TERRAIN_NONE, segment,
	                 SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW);
}

// A piece of liquid, cut into parts by parts of its own size: the finer, the better it rolls.
// Its picture is there once on each part or, for a sheet that shall not repeat so soon, once
// on all of it.
internal void Slop_PourSheet(const u16 *v, s32 parts, enum SlopTexture texture, enum SlopLiquid kind, u32 how, s32 segment, u16 flags, s32 sort)
{
	enum
	{
		MOST = 4
	};
	// The surface's corners from the far left, row by row.
	local_persist const u8 grid[9] = {0, 4, 1, 5, 6, 7, 2, 8, 3};
	local_persist const u8 corner[9][2] = {{0, 0}, {2, 0}, {0, 2}, {2, 2}, {1, 0}, {0, 1}, {1, 1}, {2, 1}, {1, 2}};
	struct SlopTrack *t = &s_slopTrack;
	u16 index[MOST * 2 + 1][MOST * 2 + 1];
	const s32 n = parts * 2;
	for (s32 y = 0; y <= n; y++)
	{
		for (s32 x = 0; x <= n; x++)
		{
			const s32 left = SLOP_MIN(x / parts, 1), top = SLOP_MIN(y / parts, 1);
			const float fx = (float)(x - left * parts) / (float)parts, fy = (float)(y - top * parts) / (float)parts;
			const u16 a = v[grid[top * 3 + left]], b = v[grid[top * 3 + left + 1]], c = v[grid[top * 3 + left + 3]], d = v[grid[top * 3 + left + 4]];
			index[y][x] = (u16)SlopCup_AddVertex(Slop_LerpV3(Slop_LerpV3(t->pos[a], t->pos[b], fx), Slop_LerpV3(t->pos[c], t->pos[d], fx), fy),
			                                     Slop_Mix(Slop_Mix(t->tint[a], t->tint[b], fx), Slop_Mix(t->tint[c], t->tint[d], fx), fy));
		}
	}
	for (s32 k = 0; k < parts * parts; k++)
	{
		const s32 px = k % parts, py = k / parts;
		u16 own[9];
		void *tex[4];
		for (s32 i = 0; i < 9; i++)
		{
			own[i] = index[py * 2 + corner[i][1]][px * 2 + corner[i][0]];
		}
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = ((how & SLOP_POUR_WIDE) != 0) ? SlopCup_FlowingTexture(texture, n, n, px * 2 + (f & 1), py * 2 + (f >> 1))
			                                       : SlopCup_FlowingTexture(texture, 2, 2, f & 1, f >> 1);
		}
		struct SlopBlock *b = SlopCup_AddBlock(own, tex, 0, TERRAIN_NONE, segment, flags);
		b->sort = (s8)sort;
		SlopCup_Pour(b, kind, how);
	}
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

// A pipe is a circle. The road takes the lowest part of it, this far up both sides.
#define SLOP_PIPE_EDGE 50.0f  // degrees
#define SLOP_PIPE_DISH 0.466f // and how high that is, in halves of the road
#define SLOP_PIPE_WIDE 1.305f // its radius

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
	    [SLOP_SIDE_GANTRY] = {{8, 40, 46, 30, -40, -190}, {112, 116, -20, -120, -230, -300}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_PLANT] = {{50, 84, 96, 96, 140, 420}, {26, 64, 380, 700, 770, 800}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_WORKS] = {{50, 84, 96, 84, 0, 0}, {26, 64, 400, 760, 960, 1040}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_VERGE] = {{80, 170, 300, 480, 700, 960}, {8, 24, 2, -110, -260, -420}, {0, 0, 10, 30, 50, 70}},
	    [SLOP_SIDE_JUNGLE] = {{40, 72, 80, 88, 160, 420}, {12, 34, 330, 430, 450, -60}, {0, 0, 14, 22, 24, 40}},
	    [SLOP_SIDE_VILLAGE] = {{50, 82, 86, 86, 30, 560}, {26, 64, 330, 560, 520, 860}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_BASALT] = {{90, 230, 430, 640, 900, 1250}, {16, 84, 240, 270, 170, -200}, {6, 24, 46, 60, 60, 60}},
	    [SLOP_SIDE_NEST] = {{60, 150, 250, 360, 520, 760}, {20, 100, 250, 350, 390, 330}, {4, 16, 34, 44, 44, 40}},
	    [SLOP_SIDE_NECK] = {{12, 34, 38, 14, -150, -400}, {30, 30, -70, -190, -330, -400}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_BODY] = {{14, 46, 50, 42, 24, -160}, {26, 26, -210, -450, -540, -560}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_PIER] = {{10, 30, 34, 26, 10, -40}, {40, 40, -30, -90, -130, -150}, {0, 0, 0, 0, 0, 0}},
	    [SLOP_SIDE_GROTTO] = {{80, 180, 270, 0, 0, 0}, {30, 130, 600, 1080, 1430, 1540}, {8, 34, 90, 110, 90, 60}},
	    // Out over the edge, down, and back in under the road.
	    [SLOP_SIDE_ISLE] = {{26, 66, 96, 0, 0, 0}, {-12, -74, -210, -350, -440, -470}, {0, 10, 26, 34, 30, 20}},
	    [SLOP_SIDE_RIDGE] = {{40, 110, 170, 320, 430, 520}, {24, 240, 560, 600, 60, -760}, {4, 24, 50, 60, 50, 40}},
	};

	*s = open[side];
	if (side == SLOP_SIDE_GROTTO)
	{
		s->out[3] = 0.04f * half;
		s->out[4] = -0.45f * half;
		s->out[5] = -half;
	}
	else if (side == SLOP_SIDE_ISLE)
	{
		// The last points of both sides meet under the middle of the road.
		s->out[3] = -0.26f * half;
		s->out[4] = -0.66f * half;
		s->out[5] = -half;
	}
	else if (side == SLOP_SIDE_DOME)
	{
		// A low wall, and a vault on it: where the road is wide it is a dome.
		s->out[0] = 40.0f;
		s->up[0] = 40.0f;
		for (s32 k = 1; k < SLOP_SIDE_POINTS; k++)
		{
			const float angle = 22.5f * (float)(k - 1) * 3.14159265f / 180.0f;
			s->out[k] = (half + 74.0f) * cosf(angle) - half;
			s->up[k] = 180.0f + 1.32f * half * sinf(angle);
		}
	}
	else if (side == SLOP_SIDE_TUBE)
	{
		// Round, with a rail along the floor.
		const float radius = 1.12f * half, middle = 0.505f * half;
		s->out[0] = 6.0f;
		s->up[0] = 96.0f;
		s->out[1] = 40.0f;
		s->up[1] = 104.0f;
		for (s32 k = 2; k < SLOP_SIDE_POINTS; k++)
		{
			const float angle = 30.0f * (float)(k - 2) * 3.14159265f / 180.0f;
			s->out[k] = radius * cosf(angle) - half;
			s->up[k] = middle + radius * sinf(angle);
		}
	}
	else if (side == SLOP_SIDE_PIPE)
	{
		for (s32 k = 0; k < SLOP_SIDE_POINTS; k++)
		{
			const float angle = (SLOP_PIPE_EDGE + (180.0f - SLOP_PIPE_EDGE) * (float)(k + 1) / (float)SLOP_SIDE_POINTS) * 3.14159265f / 180.0f;
			const float radius = SLOP_PIPE_WIDE * half, up = -radius * cosf(angle);
			s->out[k] = radius * sinf(angle) - half;
			// Pressed a little flat, so that one fits over another.
			s->up[k] = radius - SLOP_PIPE_DISH * half + ((up > 0.0f) ? 0.78f * up : up);
		}
	}
	else if ((side == SLOP_SIDE_HALL) || (side == SLOP_SIDE_DUCT) || (side == SLOP_SIDE_CAVE) || (side == SLOP_SIDE_STOMACH) || (side == SLOP_SIDE_WORKS))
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
	if ((side == SLOP_SIDE_ISLE) || (side == SLOP_SIDE_RIDGE))
	{
		return Slop_Rgb(1.05f, 0.82f, 0.74f);
	}
	return (side == SLOP_SIDE_CAVE) ? Slop_Rgb(1.10f, 1.05f, 1.15f) : Slop_Rgb(1.0f, 1.0f, 1.0f);
}

// Where all the light has come through the sea: enough of its own colour to be seen.
internal struct SlopRgb Slop_RoadTint(enum SlopRoad road)
{
	if (road == SLOP_ROAD_CLAY)
	{
		return Slop_Rgb(1.24f, 0.70f, 0.47f); // rust gets into everything
	}
	return (road == SLOP_ROAD_TILES) ? Slop_Rgb(1.42f, 0.74f, 0.54f) : Slop_Rgb(1.0f, 1.0f, 1.0f);
}

internal float Slop_RoadDish(enum SlopRoad road, float half)
{
	if (road == SLOP_ROAD_PIPE)
	{
		return SLOP_PIPE_DISH * half;
	}
	if (road == SLOP_ROAD_TROUGH)
	{
		return 0.40f * half;
	}
	if ((road == SLOP_ROAD_CLAY) || (road == SLOP_ROAD_GRAVEL))
	{
		return -26.0f; // washed round
	}
	return (road == SLOP_ROAD_CANAL) ? 74.0f : ((road == SLOP_ROAD_TONGUE) ? 26.0f : 0.0f);
}

internal float Slop_RoadBumps(enum SlopRoad road)
{
	return ((road == SLOP_ROAD_DIRT) || (road == SLOP_ROAD_CAVE) || (road == SLOP_ROAD_MEADOW) || (road == SLOP_ROAD_FLESH) || (road == SLOP_ROAD_PATH) ||
	        (road == SLOP_ROAD_TEMPLE) || (road == SLOP_ROAD_SAND) || (road == SLOP_ROAD_CLAY) || (road == SLOP_ROAD_GRAVEL))
	           ? 30.0f
	           : 0.0f;
}

#define SLOP_RAIL_GROWS 760.0f

// Nothing at all between two islands.
internal b32 Slop_BetweenIsles(const struct SlopRow *row)
{
	return (row->pit != NULL) && (row->pit->filled == SLOP_PIT_OPEN) && (row->to.left == SLOP_SIDE_ISLE);
}

// The underside of an island, so far out from the edge of its road (in under it: below 0):
// on the straight line between two of its corners.
internal struct SlopV3 Slop_UnderIsle(const struct SlopSidePoints *shape, struct SlopV3 edge, struct SlopV3 out, float x)
{
	struct SlopV3 corner[2];
	s32 k = 2;
	while ((k + 2 < SLOP_SIDE_POINTS) && (x < shape->out[k + 1]))
	{
		k++;
	}
	for (s32 i = 0; i < 2; i++)
	{
		corner[i] = Slop_Add(edge, Slop_Mul(out, shape->out[k + i]));
		corner[i].y += shape->up[k + i];
		corner[i] = Slop_Add(corner[i], Slop_Wander(corner[i], shape->rough[k + i], 411));
	}
	return Slop_LerpV3(corner[0], corner[1], Slop_Clamp((shape->out[k] - x) / SLOP_MAX(shape->out[k] - shape->out[k + 1], 1.0f), 0.0f, 1.0f));
}

// Where an island ends its outline folds down onto its underside: what closes the road
// there (see Slop_UprightPiece) is the end of a rock.
internal void Slop_IsleEnd(const struct SlopRow *row, s32 width, const struct SlopSidePoints *shape, struct SlopV3 *out)
{
	for (s32 side = 0; side < 2; side++)
	{
		const struct SlopV3 way = Slop_Mul(row->right, (side == 0) ? -1.0f : 1.0f);
		struct SlopV3 edge = Slop_Add(row->center, Slop_Mul(way, row->half));
		edge.y += row->dish;
		for (s32 k = 0; k < 2; k++)
		{
			out[(side == 0) ? (SLOP_SIDE_POINTS - 1 - k) : (SLOP_SIDE_POINTS + width * 2 + 1 + k)] =
			    Slop_UnderIsle(&shape[side], edge, way, shape[side].out[k]);
		}
		for (s32 p = 0; p <= width; p++)
		{
			out[(side == 0) ? (SLOP_SIDE_POINTS + p) : (SLOP_SIDE_POINTS + width * 2 - p)] =
			    Slop_UnderIsle(&shape[side], edge, way, -row->half * (float)p / (float)width);
		}
	}
}

// The corners of one row, left wall top to right wall top.
internal void Slop_RowCorners(const struct SlopRow *row, s32 width, struct SlopV3 *out, struct SlopRgb *tint)
{
	// A rail that follows on a wall grows out of the wall's foot, so that karts slide
	// along it instead of into its end.
	const b32 grows = row->since < SLOP_RAIL_GROWS;
	const float spread = Slop_Step(0.0f, 1.0f, row->since / SLOP_RAIL_GROWS), rise = Slop_Clamp(row->since * 3.0f / SLOP_RAIL_GROWS, 0.0f, 1.0f);
	const struct SlopRowLook *a = &row->from, *b = &row->to;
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
			if (grows && (k < 2) && (to == SLOP_SIDE_GANTRY) && (from != SLOP_SIDE_GANTRY))
			{
				shape[side].out[k] = Slop_Lerp(one.out[k], two.out[k], spread);
				shape[side].up[k] = Slop_Lerp(one.up[k], two.up[k], rise);
			}
			if (row->verge[side] > 0.0f)
			{
				shape[side].out[k] = ((k == 0) ? 40.0f : 84.0f) * row->verge[side];
				shape[side].up[k] = ((k == 0) ? 24.0f : 18.0f) * row->verge[side];
				shape[side].rough[k] = 0.0f;
			}
			else if (row->room[side] > 0.0f)
			{
				// Another road runs next to this one.
				shape[side].out[k] = SLOP_MIN(shape[side].out[k], row->room[side] * (0.55f + 0.09f * (float)k));
				shape[side].rough[k] = SLOP_MIN(shape[side].rough[k], row->room[side] * 0.15f);
				if (row->lowWalls)
				{
					shape[side].up[k] = SLOP_MIN(shape[side].up[k], (34.0f + row->room[side] * 0.9f) * (0.55f + 0.09f * (float)k));
				}
			}
		}
		sideTint[side] = Slop_Mix(Slop_SideTint(from), Slop_SideTint(to), change);
	}
	const float dish = row->dish, bumps = row->bumps;
	const struct SlopRgb road = Slop_Mix(Slop_RoadTint((enum SlopRoad)a->road), Slop_RoadTint((enum SlopRoad)b->road), change);

	s32 n = SLOP_SIDE_POINTS;
	for (s32 p = 0; p <= width * 2; p++)
	{
		const float lateral = -1.0f + (float)p / (float)width;
		struct SlopV3 pos = Slop_Add(row->center, Slop_Mul(row->right, lateral * row->half));
		pos.y += dish * lateral * lateral;
		pos.y += bumps * (Slop_Noise(pos.x / 540.0f + 60.0f, pos.z / 540.0f + 60.0f, 256, 256, 401) - 0.5f);
		pos.y = (row->pit != NULL) ? row->floorY : pos.y;
		out[n] = pos;
		const struct SlopRgb patch = Slop_Patchy(pos, 0.55f);
		tint[n++] = Slop_Rgb(patch.r * road.r, patch.g * road.g, patch.b * road.b);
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
	if (Slop_BetweenIsles(row))
	{
		Slop_IsleEnd(row, width, shape, out);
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
internal struct SlopV3 Slop_CourseAt(const struct SlopCourse *course, float t, struct SlopV3 *tangent, float *half)
{
	const s32 i = (s32)floorf(t);
	const float f = t - (float)i;
	float x[4], z[4];
	for (s32 k = 0; k < 4; k++)
	{
		const struct SlopPlace *n = &course->place[Slop_Mod(i - 1 + k, course->places)];
		x[k] = (float)n->x;
		z[k] = (float)n->z;
	}
	struct SlopV3 pos = {0.0f, 0.0f, 0.0f};
	tangent->y = 0.0f;
	pos.x = Slop_CurveValue(x, f, &tangent->x);
	pos.z = Slop_CurveValue(z, f, &tangent->z);
	*half = Slop_Lerp((float)course->place[Slop_Mod(i, course->places)].half, (float)course->place[Slop_Mod(i + 1, course->places)].half, Slop_Smooth(f));
	return pos;
}

internal struct SlopV3 Slop_LapAt(float t, struct SlopV3 *tangent, float *half)
{
	return Slop_CourseAt(SlopCup_Course(), t, tangent, half);
}

#define SLOP_CURVE_STEPS 24

internal s32 Slop_LapNodes(void)
{
	return SlopCup_Course()->places;
}

// Distance from the start line at every step along the lap's nodes.
global_variable float s_slopReach[SLOP_MAX_PLACES * SLOP_CURVE_STEPS + 1];

internal void Slop_MeasureLap(void)
{
	struct SlopV3 tangent;
	float half;
	struct SlopV3 last = Slop_LapAt(SLOP_LAP_START, &tangent, &half);
	s_slopReach[0] = 0.0f;
	for (s32 i = 1; i <= Slop_LapNodes() * SLOP_CURVE_STEPS; i++)
	{
		const struct SlopV3 p = Slop_LapAt(SLOP_LAP_START + (float)i / SLOP_CURVE_STEPS, &tangent, &half);
		s_slopReach[i] = s_slopReach[i - 1] + Slop_Length(Slop_Sub(p, last));
		last = p;
	}
}

internal float Slop_ReachOf(float t)
{
	const float at = Slop_Clamp((t - SLOP_LAP_START) * SLOP_CURVE_STEPS, 0.0f, (float)(Slop_LapNodes() * SLOP_CURVE_STEPS));
	const s32 i = SLOP_MIN((s32)at, Slop_LapNodes() * SLOP_CURVE_STEPS - 1);
	return Slop_Lerp(s_slopReach[i], s_slopReach[i + 1], at - (float)i);
}

internal float Slop_NodeOfReach(float reach)
{
	s32 lo = 0, hi = Slop_LapNodes() * SLOP_CURVE_STEPS;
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

// Between two places with a slope each.
internal float Slop_HillAt(float y0, float grade0, float y1, float grade1, float length, float f, float *grade)
{
	const float f2 = f * f, f3 = f2 * f;
	*grade = (y0 * (6.0f * f2 - 6.0f * f) + y1 * (6.0f * f - 6.0f * f2)) / length + grade0 * (3.0f * f2 - 4.0f * f + 1.0f) + grade1 * (3.0f * f2 - 2.0f * f);
	return y0 * (2.0f * f3 - 3.0f * f2 + 1.0f) + grade0 * length * (f3 - 2.0f * f2 + f) + y1 * (3.0f * f2 - 2.0f * f3) + grade1 * length * (f3 - f2);
}

// Height of the lap; side says which end of a lip is meant (-1 before, 1 behind).
internal float Slop_HeightAt(float t, s32 side, float *grade)
{
	const struct SlopHeight *height = SlopCup_Course()->height;
	const s32 last = SlopCup_Course()->heights - 1;
	s32 k = 0;
	while ((k + 1 < last) && ((side < 0) ? (height[k + 1].t < t - SLOP_SAME) : (height[k + 1].t <= t + SLOP_SAME)))
	{
		k++;
	}
	const struct SlopHeight *a = &height[k], *b = &height[k + 1];
	const float from = Slop_ReachOf(a->t), length = SLOP_MAX(Slop_ReachOf(b->t) - from, 1.0f);
	const float f = Slop_Clamp((Slop_ReachOf(t) - from) / length, 0.0f, 1.0f);
	return Slop_HillAt((float)a->y, a->grade, (float)b->y, b->grade, length, f, grade);
}

// The road itself never changes at once, not even where the walls do: a kart
// would run into the step.
internal void Slop_RoadShape(struct SlopRow *row, s32 look)
{
	const enum SlopRoad from = (enum SlopRoad)row->from.road, to = (enum SlopRoad)row->to.road;
	const struct SlopLook *looks = SlopCup_Course()->look;
	const float reach = 0.25f;
	row->dish = Slop_Lerp(Slop_RoadDish(from, row->half), Slop_RoadDish(to, row->half), row->change);
	row->bumps = Slop_Lerp(Slop_RoadBumps(from), Slop_RoadBumps(to), row->change);
	for (s32 i = SLOP_MAX(look, 1); (i <= look + 1) && (i < SlopCup_Course()->looks); i++)
	{
		const float past = row->t - looks[i].from;
		if ((looks[i].blend <= 0.0f) && (fabsf(past) < reach))
		{
			const enum SlopRoad before = (enum SlopRoad)looks[i - 1].road, after = (enum SlopRoad)looks[i].road;
			const float change = Slop_Step(-reach, reach, past);
			row->dish = Slop_Lerp(Slop_RoadDish(before, row->half), Slop_RoadDish(after, row->half), change);
			row->bumps = Slop_Lerp(Slop_RoadBumps(before), Slop_RoadBumps(after), change);
		}
	}
	// The start line is level.
	row->bumps *= Slop_Clamp(SLOP_MIN(fabsf(row->t - SLOP_LAP_START), fabsf(row->t - SLOP_LAP_START - (float)Slop_LapNodes())) * 5.0f - 0.5f, 0.0f, 1.0f);
}

// A row of the lap. At an edge, side says which side of it.
internal void Slop_FillLapRow(struct SlopRow *row, float t, s32 side)
{
	const struct SlopCourse *course = SlopCup_Course();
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

	s32 k = 0;
	while ((k + 1 < course->looks) && ((side < 0) ? (course->look[k + 1].from < t - SLOP_SAME) : (course->look[k + 1].from <= t + SLOP_SAME)))
	{
		k++;
	}
	const struct SlopLook *to = &course->look[k], *from = &course->look[SLOP_MAX(k - 1, 0)];
	row->change = (to->blend > 0.0f) ? Slop_Step(0.0f, 1.0f, (t - to->from) / to->blend) : 1.0f;
	row->since = (to->blend > 0.0f) ? 1e6f : (row->along - Slop_ReachOf(to->from));
	row->from.left = from->left;
	row->from.right = from->right;
	row->from.road = from->road;
	row->to.left = to->left;
	row->to.right = to->right;
	row->to.road = to->road;
	Slop_RoadShape(row, k);

	for (s32 i = 0; i < course->pits; i++)
	{
		const struct SlopPit *pit = &course->pit[i];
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

// Where a side road meets the main road.
struct SlopRamp
{
	struct SlopV3 pos, forward; // middle of the opening, and the way the side road goes there
	struct SlopV3 edge;         // along the main road's edge
	float half;                 // of the opening
	float grade;
};

internal struct SlopV3 Slop_EdgeOf(const struct SlopRow *row, float side)
{
	return Slop_Add(row->center, Slop_Add(Slop_Mul(row->right, side * row->half), Slop_V3(0.0f, row->dish, 0.0f)));
}

internal struct SlopRamp Slop_RampAt(const struct SlopBranchPlan *plan, s32 segment, b32 leaving)
{
	const struct SlopRow *near = &s_slopTrack.ribbon[0].row[segment * 2], *row = near + plan->width;
	const struct SlopV3 f = Slop_Unit(Slop_V3(row->forward.x, 0.0f, row->forward.z));
	const struct SlopV3 along = Slop_Sub(Slop_EdgeOf(near + plan->width * 2, plan->side), Slop_EdgeOf(near, plan->side));
	const float out = (leaving ? 1.0f : -1.0f) * (float)plan->side;
	struct SlopRamp m;
	m.pos = Slop_EdgeOf(row, plan->side);
	m.forward = Slop_Add(Slop_Mul(f, cosf(SLOP_SLIP_ANGLE)), Slop_Mul(row->right, out * sinf(SLOP_SLIP_ANGLE)));
	m.half = sqrtf(along.x * along.x + along.z * along.z) * 0.5f;
	m.edge = Slop_Unit(Slop_V3(along.x, 0.0f, along.z));
	m.grade = along.y / SLOP_MAX(m.half * 2.0f, 1.0f) * cosf(SLOP_SLIP_ANGLE);
	return m;
}

internal struct SlopV3 Slop_SlipAt(const struct SlopRamp *a, const struct SlopRamp *b, float swing, float f, struct SlopV3 *forward)
{
	const struct SlopV3 way = Slop_Sub(b->pos, a->pos);
	const float length = sqrtf(way.x * way.x + way.z * way.z);
	const struct SlopV3 leave = Slop_Mul(a->forward, swing), join = Slop_Mul(b->forward, swing);
	struct SlopV3 pos = {0.0f, 0.0f, 0.0f};
	forward->y = 0.0f;
	pos.x = Slop_HillAt(a->pos.x, leave.x, b->pos.x, join.x, length, f, &forward->x);
	pos.z = Slop_HillAt(a->pos.z, leave.z, b->pos.z, join.z, length, f, &forward->z);
	*forward = Slop_Unit(*forward);
	return pos;
}

// Rows of a side road, at equal distances. At its ends they lie along the main
// road's edge and turn square on the way in.
internal s32 Slop_SlipRows(const struct SlopBranchPlan *plan, s32 leaves, s32 joins, struct SlopRow *rows, s32 maxRows)
{
	enum
	{
		STEPS = 160
	};
	const struct SlopRamp mouth[2] = {Slop_RampAt(plan, leaves, true), Slop_RampAt(plan, joins, false)};
	float reach[STEPS + 1];
	struct SlopV3 forward;
	struct SlopV3 last = Slop_SlipAt(&mouth[0], &mouth[1], plan->swing, 0.0f, &forward);
	reach[0] = 0.0f;
	for (s32 i = 1; i <= STEPS; i++)
	{
		const struct SlopV3 p = Slop_SlipAt(&mouth[0], &mouth[1], plan->swing, (float)i / STEPS, &forward);
		reach[i] = reach[i - 1] + Slop_Length(Slop_Sub(p, last));
		last = p;
	}
	const float length = reach[STEPS];
	const s32 rowCount = SLOP_MIN(plan->segments, (maxRows - 1) / 2) * 2 + 1;
	s32 at = 0;
	for (s32 r = 0; r < rowCount; r++)
	{
		struct SlopRow *row = &rows[r];
		const float done = (float)r / (float)(rowCount - 1), want = length * done;
		while ((at < STEPS - 1) && (reach[at + 1] < want))
		{
			at++;
		}
		memset(row, 0, sizeof(*row));
		row->center = Slop_SlipAt(&mouth[0], &mouth[1], plan->swing,
		                          ((float)at + Slop_Clamp((want - reach[at]) / SLOP_MAX(reach[at + 1] - reach[at], 1e-3f), 0.0f, 1.0f)) / STEPS, &row->forward);
		row->right = Slop_V3(-row->forward.z, 0.0f, row->forward.x);
		row->half = (float)plan->half;
		row->t = done;
		row->along = want;
		row->from.left = row->from.right = plan->wall;
		row->from.road = plan->road;
		row->to = row->from;
		row->change = 1.0f;
		row->dish = Slop_RoadDish((enum SlopRoad)plan->road, row->half);
		row->bumps = Slop_RoadBumps((enum SlopRoad)plan->road);

		// Height, from one place in the list to the next.
		struct SlopHeight a = {0.0f, (s16)mouth[0].pos.y, mouth[0].grade}, b = {1.0f, (s16)mouth[1].pos.y, mouth[1].grade};
		for (s32 k = 0; k < plan->heights; k++)
		{
			if (plan->height[k].t <= done)
			{
				a = plan->height[k];
			}
			else
			{
				b = plan->height[k];
				break;
			}
		}
		float grade;
		row->center.y = Slop_HillAt((float)a.y, a.grade, (float)b.y, b.grade, SLOP_MAX((b.t - a.t) * length, 1.0f),
		                            Slop_Clamp((done - a.t) / SLOP_MAX(b.t - a.t, 1e-3f), 0.0f, 1.0f), &grade);

		// The way it opens up at both ends.
		const struct SlopRamp *m = (done < 0.5f) ? &mouth[0] : &mouth[1];
		const float square = Slop_Step(0.0f, SLOP_SLIP_LENGTH, (done < 0.5f) ? want : (length - want));
		const struct SlopV3 across = row->right;
		const struct SlopV3 edge = (Slop_Dot(m->edge, across) < 0.0f) ? Slop_Mul(m->edge, -1.0f) : m->edge;
		row->half = Slop_Lerp(m->half * SLOP_MAX(Slop_Dot(edge, across), 0.3f), row->half, square);
		row->right = Slop_Unit(Slop_LerpV3(edge, across, square));
		row->half /= SLOP_MAX(Slop_Dot(row->right, across), 0.3f);
		row->forward.y = grade;
		row->forward = Slop_Unit(row->forward);
	}
	return rowCount;
}

internal float Slop_GapTo(struct SlopV3 p, const struct SlopRow *rows, s32 from, s32 to)
{
	float best = 1e9f;
	for (s32 i = from; i <= to; i++)
	{
		const struct SlopV3 a = Slop_EdgeOf(&rows[i], -1.0f), b = Slop_EdgeOf(&rows[i], 1.0f);
		const float dx = b.x - a.x, dz = b.z - a.z;
		const float f = Slop_Clamp(((p.x - a.x) * dx + (p.z - a.z) * dz) / SLOP_MAX(dx * dx + dz * dz, 1.0f), 0.0f, 1.0f);
		best = SLOP_MIN(best, hypotf(a.x + dx * f - p.x, a.z + dz * f - p.z));
	}
	return best;
}

#define SLOP_NOSE_ROWS 13

// Where two roads part, the walls between them share what room there is.
internal void Slop_ShareRoom(const struct SlopBranchPlan *plan, const struct SlopRibbon *r)
{
	const struct SlopRibbon *m = &s_slopTrack.ribbon[0];
	const s32 facing = (plan->side > 0) ? 0 : 1;
	const s32 first = (r->leaves + plan->width) * 2, last = r->joins * 2;
	const float least = 12.0f;
	if (plan->open)
	{
		// The ground between them is made in one piece, see Slop_SlopeBetween.
		for (s32 i = 0; i < r->rows; i++)
		{
			const float along = r->row[i].along;
			r->row[i].verge[facing] = Slop_Clamp(SLOP_MIN(along, r->row[r->rows - 1].along - along) / 500.0f, 0.02f, 1.0f);
		}
		for (s32 i = first; i <= last; i++)
		{
			m->row[i].verge[facing ^ 1] = 0.02f;
		}
		// The banks past either end of it run out low, like the nose of a hill.
		for (s32 i = 0; i < SLOP_NOSE_ROWS; i++)
		{
			const float room = 70.0f + 75.0f * (float)i;
			struct SlopRow *const nose[4] = {&m->row[SLOP_MAX(r->leaves * 2 - i, 0)], &m->row[SLOP_MIN(last + plan->width * 2 + i, m->rows - 1)],
			                                 &r->row[SLOP_MIN(i, r->rows / 2)], &r->row[SLOP_MAX(r->rows - 1 - i, r->rows / 2)]};
			for (s32 n = 0; n < 4; n++)
			{
				nose[n]->room[facing ^ 1] = (nose[n]->room[facing ^ 1] > 0.0f) ? SLOP_MIN(nose[n]->room[facing ^ 1], room) : room;
				nose[n]->lowWalls = true;
			}
		}
		return;
	}
	for (s32 i = 0; i < r->rows; i++)
	{
		const float gap = Slop_GapTo(Slop_EdgeOf(&r->row[i], facing ? 1.0f : -1.0f), m->row, SLOP_MAX(r->leaves * 2 - 8, 0),
		                             SLOP_MIN(last + plan->width * 2 + 8, m->rows - 1));
		r->row[i].room[facing] = SLOP_MAX(gap * 0.5f, least);
		r->row[i].lowWalls = !plan->roofed;
	}
	for (s32 i = first; i <= last; i++)
	{
		struct SlopRow *row = &m->row[i];
		row->room[facing ^ 1] = SLOP_MAX(Slop_GapTo(Slop_EdgeOf(row, plan->side), r->row, 0, r->rows - 1) * 0.5f, least);
		row->lowWalls = !plan->roofed;
	}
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
	case SLOP_TEX_PANEL_A:
	case SLOP_TEX_PANEL_B:
	case SLOP_TEX_PANEL_C:
	case SLOP_TEX_PIPES:
	case SLOP_TEX_BAMBOO:
	case SLOP_TEX_TWIGS:
	case SLOP_TEX_COPPER:
	case SLOP_TEX_PLUMBING:
		nv = 2;
		break;
	case SLOP_TEX_GRASS_LIP:
		nv = 1;
		break;
	case SLOP_TEX_RAIL:
	case SLOP_TEX_GIRDER:
		nu = 2;
		nv = 1;
		break;
	case SLOP_TEX_GRASS:
	case SLOP_TEX_KERB:
	case SLOP_TEX_FEATHER:
	case SLOP_TEX_BEAK:
	case SLOP_TEX_ROCK:
	case SLOP_TEX_SHUTTER:
	case SLOP_TEX_TEETH:
	case SLOP_TEX_HAZARD:
	case SLOP_TEX_CURTAIN:
	case SLOP_TEX_SECRET:
	case SLOP_TEX_THATCH:
	case SLOP_TEX_VINES:
	case SLOP_TEX_HUT_WINDOW:
	case SLOP_TEX_BRASS:
	case SLOP_TEX_GLASS:
	case SLOP_TEX_STRIPES:
	case SLOP_TEX_SEA_ROCK:
	case SLOP_TEX_EMBER_ROCK:
	case SLOP_TEX_EMBER_ROOF:
		nu = nv = 2;
		break;
	case SLOP_TEX_MAHOGANY:
		nu = 4;
		nv = 2;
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

// The slop in the gullet wanders from side to side and leaves the rest dry.
float SlopCup_SlopMiddle(float node)
{
	return 1.05f + 0.22f * sinf(node * 4.1f);
}

b32 SlopCup_SlopStream(float node)
{
	return (node > SlopCup_Course()->poolFrom) && (node < SlopCup_Course()->poolTo);
}

#define SLOP_STREAM_ROWS  64
#define SLOP_STREAM_DEPTH 62.0f // over the wheels, up to the driver's chest
#define SLOP_POOL_LIP     2.0f  // it stands this much higher than its shore
#define SLOP_STREAM_LEAST 0.55f // lanes: the bed's columns come no closer than this
#define SLOP_UNDER_STREAM 13    // sorted this much farther than it is: more than a sunken kart

// The stream row by row: where its middle is and how wide it is, in lanes, and how high it stands.
global_variable struct
{
	s32 first, last;
	float middle[SLOP_STREAM_ROWS], half[SLOP_STREAM_ROWS], deep[SLOP_STREAM_ROWS], height[SLOP_STREAM_ROWS];
} s_slopStream;

// Both rows of a piece of road, and it is deep enough to matter there.
internal b32 Slop_StreamPiece(s32 segment, float deep)
{
	const s32 a = segment * 2 - s_slopStream.first;
	return (segment * 2 >= s_slopStream.first) && (segment * 2 + 2 <= s_slopStream.last) && (s_slopStream.deep[a] >= deep) &&
	       (s_slopStream.deep[a + 2] >= deep);
}

// What karts hear and kick up under their wheels. TERRAIN_DIRT is off-road to
// the game (just over half speed), so the dirt road is hardpack.
internal u8 Slop_RoadTerrain(enum SlopRoad road)
{
	switch (road)
	{
	case SLOP_ROAD_FLOOR:
	case SLOP_ROAD_DECK:
	case SLOP_ROAD_TROUGH:
	case SLOP_ROAD_PIPE:
		return TERRAIN_ASPHALT;
	case SLOP_ROAD_CAVE:
	case SLOP_ROAD_TEMPLE:
	case SLOP_ROAD_TILES:
		return TERRAIN_STONE;
	case SLOP_ROAD_PLANK:
	case SLOP_ROAD_FRETS:
	case SLOP_ROAD_SOUNDBOARD:
		return TERRAIN_WOOD;
	case SLOP_ROAD_MEADOW:
		return TERRAIN_SLOWGRASS;
	case SLOP_ROAD_GRAVEL:
		return TERRAIN_DIRT;
	case SLOP_ROAD_CANAL:
	case SLOP_ROAD_TONGUE:
	case SLOP_ROAD_FLESH:
	case SLOP_ROAD_DIRT:
	case SLOP_ROAD_PATH:
	case SLOP_ROAD_SAND:
	case SLOP_ROAD_CLAY:
		break;
	}
	return TERRAIN_HARDPACK;
}

internal const struct SlopRowLook *Slop_LookOf(const struct SlopRow *row)
{
	return (row->change > 0.5f) ? &row->to : &row->from;
}

u8 SlopCup_LaneTerrain(const struct SlopRow *row)
{
	return Slop_RoadTerrain((enum SlopRoad)Slop_LookOf(row)->road);
}

internal void Slop_RoadSurface(enum SlopRoad road, const struct SlopRow *row, s32 strip, s32 width, s32 segment, void **tex, u8 *terrain, b32 mainRoad)
{
	const float t = row->t;
	enum SlopTexture texture = SLOP_TEX_DIRT_A;
	s32 belt = 0;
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
	case SLOP_ROAD_DECK:
		texture = (road == SLOP_ROAD_DECK) ? ((pick < 0.5f) ? SLOP_TEX_DECK_A : SLOP_TEX_DECK_B) : ((pick < 0.5f) ? SLOP_TEX_FLOOR_A : SLOP_TEX_FLOOR_B);
		belt = (mainRoad && (inner || (SlopCup_Course()->belt == SLOP_ANIM_LINE))) ? SlopCup_Course()->beltAt(t) : 0;
		*terrain = (belt != 0) ? TERRAIN_METAL : *terrain;
		break;
	case SLOP_ROAD_CANAL:
		texture = SLOP_TEX_TONGUE;
		if (mainRoad && inner && Slop_StreamPiece(segment, 0.3f))
		{
			// The bed of the stream; the slop itself lies on top, see Slop_Stream.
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
	case SLOP_ROAD_PATH:
		texture = (Slop_Hash(segment >> 1, 0, 811) < 0.5f) ? SLOP_TEX_PATH_A : SLOP_TEX_PATH_B;
		break;
	case SLOP_ROAD_TEMPLE:
		texture = SLOP_TEX_SLABS;
		break;
	case SLOP_ROAD_FRETS:
		texture = SLOP_TEX_ROSEWOOD;
		break;
	case SLOP_ROAD_SOUNDBOARD:
		texture = SLOP_TEX_SOUNDBOARD;
		break;
	case SLOP_ROAD_GRAVEL:
		texture = SLOP_TEX_SEA_GRAVEL;
		break;
	case SLOP_ROAD_SAND:
	case SLOP_ROAD_CLAY:
		texture = (pick < 0.5f) ? SLOP_TEX_SEA_SAND_A : SLOP_TEX_SEA_SAND_B;
		break;
	case SLOP_ROAD_TILES:
		texture = (pick < 0.5f) ? SLOP_TEX_TILES_A : SLOP_TEX_TILES_B;
		break;
	case SLOP_ROAD_TROUGH:
		texture = (pick < 0.5f) ? SLOP_TEX_GRATE_A : SLOP_TEX_GRATE_B;
		break;
	case SLOP_ROAD_PIPE:
		texture = SLOP_TEX_PIPE_BED;
		break;
	}
	if (mainRoad && (SlopCup_Course()->paving != NULL))
	{
		texture = SlopCup_Course()->paving(row, strip, texture);
	}
	// Half a road wide, and the other half in the mirror.
	const b32 halves = (road == SLOP_ROAD_PATH) || (road == SLOP_ROAD_SOUNDBOARD);

	for (s32 f = 0; f < 4; f++)
	{
		const s32 tu = strip * 2 + (f & 1);
		// The top of the picture points ahead.
		const s32 tv = -(segment * 2 + ((f < 2) ? 1 : 0)) - 1;
		if (belt != 0)
		{
			// Turned round where it comes towards the karts.
			const enum SlopAnimation kind = SlopCup_Course()->belt;
			const s32 row = Slop_Mod((belt > 0) ? tv : -tv - 1, 2);
			if (kind != SLOP_ANIM_LINE)
			{
				tex[f] = SlopCup_AnimatedTexture(kind, 2, 2 * belt, Slop_Mod(tu, 2), row);
			}
			else if (tu < width)
			{
				tex[f] = SlopCup_AnimatedTexture(kind, 4, 2 * belt, tu, row);
			}
			else
			{
				tex[f] = SlopCup_AnimatedTexture(kind, -4, 2 * belt, width * 2 - 1 - tu, row);
			}
		}
		else if (mainRoad && (segment == 0))
		{
			// The start line: two rows of big squares.
			tex[f] = SlopCup_Texture(SLOP_TEX_CHECKER, 2, 4, Slop_Mod(tu, 2), Slop_Mod(tv, 4));
		}
		else if (halves && (tu >= width))
		{
			tex[f] = SlopCup_Texture(texture, -4, 4, Slop_Mod(width * 2 - 1 - tu, 4), Slop_Mod(tv, 4));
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
		case SLOP_SIDE_GANTRY:
			texture = (band == 0) ? (low ? SLOP_TEX_RAIL : SLOP_TEX_HAZARD) : ((band == 1) ? SLOP_TEX_RAIL : SLOP_TEX_PLATE);
			tv = (texture == SLOP_TEX_RAIL) ? 0 : tv;
			break;
		case SLOP_SIDE_PLANT:
		case SLOP_SIDE_WORKS:
			if (band == 1)
			{
				texture = (pick < 0.38f) ? SLOP_TEX_PIPES : ((pick < 0.66f) ? SLOP_TEX_PANEL_A : ((pick < 0.93f) ? SLOP_TEX_PANEL_B : SLOP_TEX_PANEL_C));
				texture = (!low && (side == SLOP_SIDE_WORKS) && lampHere) ? SLOP_TEX_WINDOW : texture;
			}
			else
			{
				texture = ((band == 0) && !pit) ? SLOP_TEX_HAZARD : SLOP_TEX_PLATE;
			}
			break;
		case SLOP_SIDE_VERGE:
			texture = (pick < 0.6f) ? SLOP_TEX_LAWN_A : SLOP_TEX_LAWN_B;
			tv += band * 2;
			break;
		case SLOP_SIDE_JUNGLE:
			texture = ((band == 0) && !low) ? SLOP_TEX_PLANK : SLOP_TEX_JUNGLE;
			break;
		case SLOP_SIDE_VILLAGE:
			texture = (band == 0) ? SLOP_TEX_BASALT : ((band == 2) ? SLOP_TEX_THATCH : (((segment % 3) == 1) ? SLOP_TEX_HUT_WINDOW : SLOP_TEX_BAMBOO));
			break;
		case SLOP_SIDE_BASALT:
			texture = SLOP_TEX_BASALT;
			tv += band * 2;
			break;
		case SLOP_SIDE_NEST:
			texture = ((band == 0) && low) ? SLOP_TEX_LAWN_A : SLOP_TEX_TWIGS;
			break;
		case SLOP_SIDE_NECK:
			texture = (band == 0) ? SLOP_TEX_ROSEWOOD : SLOP_TEX_MAHOGANY;
			break;
		case SLOP_SIDE_BODY:
			texture = SLOP_TEX_MAHOGANY;
			break;
		case SLOP_SIDE_PIER:
			texture = SLOP_TEX_PLANK;
			break;
		case SLOP_SIDE_GROTTO:
			texture = SLOP_TEX_SEA_ROCK;
			break;
		case SLOP_SIDE_ISLE:
		case SLOP_SIDE_RIDGE:
			texture = SLOP_TEX_EMBER_ROCK;
			break;
		case SLOP_SIDE_DOME:
			texture = (band == 0) ? SLOP_TEX_COPPER : SLOP_TEX_GLASS;
			break;
		case SLOP_SIDE_TUBE:
			texture = (band == 0) ? SLOP_TEX_BRASS : SLOP_TEX_GLASS;
			break;
		case SLOP_SIDE_PIPE:
			texture = (band == 0) ? SLOP_TEX_PIPE_BED : SLOP_TEX_GLASS;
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
		const b32 grass = (side == SLOP_SIDE_CANYON) || (side == SLOP_SIDE_BANK) || (side == SLOP_SIDE_VERGE) || (side == SLOP_SIDE_NEST);
		const b32 stone = (side == SLOP_SIDE_CAVE) || (side == SLOP_SIDE_BASALT) || (side == SLOP_SIDE_GROTTO);
		if (grass || stone || (side == SLOP_SIDE_GULLET) || (side == SLOP_SIDE_PIPE) || (side == SLOP_SIDE_STOMACH))
		{
			*quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE;
			*terrain = grass ? TERRAIN_GRASS : (stone ? TERRAIN_STONE : TERRAIN_HARDPACK);
		}
	}
	else if (band == 2)
	{
		*quadFlags = 0;
	}
	if (side == SLOP_SIDE_ISLE)
	{
		*quadFlags = 0; // nothing to lean on at the edge of the road, see Slop_HardenScenery
	}
}

// ------------------------------------------------------------------ what stops a kart

#define SLOP_LANE_BESIDE 30.0f  // from its edge inward: a wall may reach this far
#define SLOP_LANE_LOW    8.0f   // over it, in a gap and where the road begins again: who jumps too short hits what is there
#define SLOP_LANE_UNDER  -46.0f // and elsewhere: what ends right under the road would catch their wheels
#define SLOP_LANE_HIGH   420.0f // as high as karts jump on it
#define SLOP_THIN        60.0f  // posts and cables: karts go past

internal b32 Slop_NoRoadAt(const struct SlopRibbon *r, s32 row)
{
	return (row >= 0) && ((r->row[row].pit != NULL) || ((row > r->goneFrom) && (row < r->goneTo)));
}

// Where karts drive: nothing that was not in the way when it was put there gets in it here.
internal b32 Slop_InLane(const struct SlopBlock *b)
{
	const struct SlopTrack *t = &s_slopTrack;
	const struct SlopV3 middle = t->pos[b->v[6]];
	float reach = 0.0f;
	for (s32 c = 0; c < 4; c++)
	{
		reach = SLOP_MAX(reach, Slop_Length(Slop_Sub(t->pos[b->v[c]], middle)));
	}
	for (s32 i = 0; i < t->ribbonCount; i++)
	{
		const struct SlopRibbon *r = &t->ribbon[i];
		for (s32 k = 0; k < r->rows; k++)
		{
			const struct SlopRow *row = &r->row[k];
			const float near = row->half + reach + 260.0f;
			if ((fabsf(row->center.x - middle.x) > near) || (fabsf(row->center.z - middle.z) > near) || (fabsf(row->center.y - middle.y) > reach + 700.0f))
			{
				continue;
			}
			const struct SlopV3 on = Slop_Unit(Slop_V3(row->forward.x, 0.0f, row->forward.z)), over = Slop_Unit(Slop_V3(row->right.x, 0.0f, row->right.z));
			const float low = (Slop_NoRoadAt(r, k) || Slop_NoRoadAt(r, k - 1) || Slop_NoRoadAt(r, k - 2)) ? SLOP_LANE_LOW : SLOP_LANE_UNDER;
			for (s32 c = 0; c < 9; c++)
			{
				const struct SlopV3 d = Slop_Sub(t->pos[b->v[c]], row->center);
				const float across = Slop_Dot(d, over), up = d.y - (row->right.y * across);
				if ((fabsf(Slop_Dot(d, on)) < 125.0f) && (fabsf(across) < row->half - SLOP_LANE_BESIDE) && (up > low) && (up < SLOP_LANE_HIGH))
				{
					return true;
				}
			}
		}
	}
	return false;
}

// Whoever falls off the road and hits something that looks solid bounces off it, and whoever
// comes down on top of it is out, as in the water.
internal void Slop_HardenScenery(void)
{
	struct SlopTrack *t = &s_slopTrack;
	for (s32 i = 0; i < t->blockCount; i++)
	{
		struct SlopBlock *b = &t->block[i];
		if (b->quadFlags == QUADBLOCK_FLAG_COLLISION_SURFACE)
		{
			// The flat top of an edge: whoever lands up there can drive off it again.
			const struct SlopV3 up = Slop_Unit(Slop_Cross(Slop_Sub(t->pos[b->v[2]], t->pos[b->v[1]]), Slop_Sub(t->pos[b->v[3]], t->pos[b->v[0]])));
			b->quadFlags |= (fabsf(up.y) > 0.80f) ? QUADBLOCK_FLAG_GROUND : 0;
		}
		if (((b->flags & SLOP_BLOCK_HARD) == 0) || (b->quadFlags != 0) || (b->sort < 0) ||
		    ((b->flags & (SLOP_BLOCK_HIDDEN | SLOP_BLOCK_GLOW | SLOP_BLOCK_FLAT)) != 0))
		{
			continue;
		}
		const struct SlopV3 *p = t->pos;
		const u16 *v = b->v;
		const struct SlopV3 one = Slop_Sub(p[v[3]], p[v[0]]), other = Slop_Sub(p[v[2]], p[v[1]]), out = Slop_Unit(Slop_Cross(other, one));
		const float wide = SLOP_MIN(Slop_Length(Slop_Sub(p[v[7]], p[v[5]])), Slop_Length(Slop_Sub(p[v[8]], p[v[4]])));
		// Nobody gets at what looks down.
		if ((wide < SLOP_THIN) || (out.y < -0.6f) || Slop_InLane(b))
		{
			continue;
		}
		b->quadFlags =
		    (out.y > 0.6f) ? (QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE) : QUADBLOCK_FLAG_COLLISION_SURFACE;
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

// The round hole in the road: its row in the middle, or -1.
#define SLOP_HOLE_ROWS (SlopCup_Course()->hole->rows)
global_variable s32 s_slopHole;

internal b32 Slop_HoleSegment(s32 segment)
{
	return (s_slopHole >= 0) && (segment * 2 >= s_slopHole - SLOP_HOLE_ROWS) && (segment * 2 + 2 <= s_slopHole + SLOP_HOLE_ROWS);
}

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

// From an island to a tunnel: there is a wall round that one's opening, see Slop_Portal.
internal b32 Slop_FacesWorks(const struct SlopRow *a, const struct SlopRow *b)
{
	return (a->to.left == SLOP_SIDE_ISLE) != (b->to.left == SLOP_SIDE_ISLE);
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
		if (Slop_FacesWorks(&r->row[segment * 2], &r->row[segment * 2 + 2]))
		{
			continue;
		}
		if ((leftWall || rightWall) && (band == 2))
		{
			// From a roof to what hangs under a gantry it would cut across the road.
			const struct SlopRowLook *a = Slop_LookOf(&r->row[segment * 2]), *b = Slop_LookOf(&r->row[segment * 2 + 2]);
			const u8 before = leftWall ? a->left : a->right, after = leftWall ? b->left : b->right;
			if (((before == SLOP_SIDE_WORKS) && (after == SLOP_SIDE_GANTRY)) || ((before == SLOP_SIDE_GANTRY) && (after == SLOP_SIDE_WORKS)))
			{
				continue;
			}
		}
		if (Slop_Flat(v))
		{
			continue;
		}
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = Slop_Face((enum SlopTexture)row->face, k * 2 + (f & 1), f >> 1);
		}
		struct SlopBlock *block = SlopCup_AddBlock(v, tex, (band < 2) ? QUADBLOCK_FLAG_COLLISION_SURFACE : 0, TERRAIN_NONE, segment, SLOP_BLOCK_HARD);
		block->ribbon = (u8)(r - s_slopTrack.ribbon);
	}
}

// Under the sea: what can be looked through, and what is seen from outside as well.
internal u8 Slop_SeaSide(const struct SlopRibbon *r, s32 piece, enum SlopSide side)
{
	const b32 leftWall = piece < SLOP_SIDE_POINTS / 2;
	const s32 band = leftWall ? (SLOP_SIDE_POINTS / 2 - 1 - piece) : (piece - SLOP_SIDE_POINTS / 2 - r->width);
	switch (side)
	{
	case SLOP_SIDE_DOME:
	case SLOP_SIDE_TUBE:
	case SLOP_SIDE_PIPE:
		return (band > 0) ? (SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW) : SLOP_BLOCK_DOUBLE_SIDED;
	case SLOP_SIDE_GROTTO:
		return SLOP_BLOCK_DOUBLE_SIDED;
	default:
		return 0;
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
		const struct SlopRowLook *look = Slop_LookOf(row);
		const b32 pit = row->pit != NULL;
		if (Slop_BetweenIsles(row))
		{
			continue;
		}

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
				if (((band < 2) && ((cut & SLOP_CUT_LOW) != 0)) || ((band == 2) && ((cut & SLOP_CUT_TOP) != 0)) || (side == SLOP_SIDE_OPEN) ||
				    ((band == 2) && (side == SLOP_SIDE_VERGE)) || ((band > 0) && (row->verge[rightWall ? 1 : 0] > 0.0f)))
				{
					continue;
				}
				Slop_StripIndex(r, rowAt, k * 2, leftWall ? -1 : 1, v);
				Slop_SideSurface(side, band, segment, rightWall, pit, tex, &quadFlags, &terrain);
				const struct SlopV3 *p = s_slopTrack.pos;
				if ((band == 0) && !pit && (quadFlags == 0) && (Slop_Unit(Slop_Cross(Slop_Sub(p[v[2]], p[v[1]]), Slop_Sub(p[v[3]], p[v[0]]))).y > 0.6f))
				{
					// The round shoulder of a road without rails still is road.
					quadFlags = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE;
					terrain = TERRAIN_ASPHALT;
				}
				if ((band == 0) && (look->road == SLOP_ROAD_MEADOW))
				{
					// Grass from wall to wall.
					for (s32 f = 0; f < 4; f++)
					{
						tex[f] = Slop_Face(SLOP_TEX_TALL_GRASS, segment * 2 + (f & 1), f >> 1);
					}
				}
			}
			else
			{
				const s32 strip = k - SLOP_SIDE_POINTS / 2;
				Slop_StripIndex(r, rowAt, k * 2, 0, v);
				if ((pit && (row->pit->filled == SLOP_PIT_OPEN)) || (mainRoad && ((strip == 1) || (strip == 2)) && Slop_HoleSegment(segment)))
				{
					continue;
				}
				if (pit)
				{
					for (s32 f = 0; f < 4; f++)
					{
						tex[f] = SlopCup_FlowingTexture((row->pit->filled == SLOP_PIT_WATER) ? SLOP_TEX_POOL : SLOP_TEX_GOOP, 2, 2, f & 1, f >> 1);
					}
					// Karts go through it, see SlopCup_Pour.
					quadFlags = 0;
					terrain = TERRAIN_NONE;
					flags = (row->pit->filled == SLOP_PIT_WATER) ? SLOP_BLOCK_NO_SHADOW : SLOP_BLOCK_GLOW;
				}
				else
				{
					Slop_RoadSurface((enum SlopRoad)look->road, row, strip, r->width, segment, tex, &terrain, mainRoad);
				}
			}
			if (leftWall || rightWall)
			{
				flags = Slop_SeaSide(r, k, (enum SlopSide)(leftWall ? look->left : look->right)) | SLOP_BLOCK_HARD;
			}
			else if (look->road == SLOP_ROAD_PIPE)
			{
				flags = SLOP_BLOCK_DOUBLE_SIDED; // others go past underneath
			}
			struct SlopBlock *block = SlopCup_AddBlock(v, tex, quadFlags, terrain, segment, flags);
			block->ribbon = (u8)(r - s_slopTrack.ribbon);
			if (pit && !leftWall && !rightWall)
			{
				block->sort = -3;
				for (s32 c = 0; (c < 9) && (row->pit->filled != SLOP_PIT_WATER); c++)
				{
					s_slopTrack.tint[v[c]] = Slop_Rgb(1.45f, 1.45f, 1.45f); // its own light
				}
				SlopCup_Pour(block, (row->pit->filled == SLOP_PIT_WATER) ? SLOP_LIQUID_POOL : SLOP_LIQUID_SLOP, SLOP_POUR_CATCHES);
			}
			if (mainRoad && !leftWall && !rightWall && !pit && Slop_StreamPiece(segment, 0.0f))
			{
				const s32 strip = k - SLOP_SIDE_POINTS / 2;
				block->sort = ((strip == 1) || (strip == 2)) ? SLOP_UNDER_STREAM : 0;
			}
		}

		if (mainRoad && (look->left == SLOP_SIDE_STOMACH) && ((segment & 1) != 0))
		{
			// What lies about in there glows.
			const struct SlopV3 p = s_slopTrack.pos[Slop_RowVertex(r, rowAt + 1, r->perRow / 2)];
			SlopCup_AddLamp(Slop_Add(p, Slop_V3(0.0f, 190.0f, 0.0f)), Slop_Rgb(0.30f, 1.12f, 0.17f), 1500.0f);
		}
		// Light where the furnaces glow, and a little of it from the slop.
		for (s32 side = 0; side < 2; side++)
		{
			const enum SlopSide kind = (enum SlopSide)((side == 0) ? look->left : look->right);
			const b32 hall = ((kind == SLOP_SIDE_HALL) || (kind == SLOP_SIDE_WORKS)) && ((segment % 5) == 2);
			const b32 inside = ((kind == SLOP_SIDE_GULLET) || (kind == SLOP_SIDE_STOMACH)) && ((segment & 1) == side);
			const b32 cave = (kind == SLOP_SIDE_CAVE) && ((segment & 1) == side);
			if (hall || inside || cave)
			{
				struct SlopV3 p = s_slopTrack.pos[Slop_RowVertex(r, rowAt + 1, (side == 0) ? 2 : r->perRow - 3)];
				p = Slop_Add(p, Slop_Mul(row->right, (side == 0) ? 130.0f : -130.0f));
				SlopCup_AddLamp(p, hall ? Slop_Rgb(2.1f, 1.15f, 0.50f) : (cave ? Slop_Rgb(0.70f, 1.05f, 1.15f) : Slop_Rgb(1.75f, 1.02f, 0.76f)), 1900.0f);
			}
		}
		if (pit && (row->pit->filled != SLOP_PIT_OPEN))
		{
			SlopCup_AddLamp(Slop_V3(row->center.x, row->floorY + 120.0f, row->center.z),
			                (row->pit->filled == SLOP_PIT_WATER) ? Slop_Rgb(0.20f, 0.80f, 1.05f) : Slop_Rgb(0.42f, 1.25f, 0.42f), 900.0f);
		}
	}
}

float SlopCup_NodeToRow(float node)
{
	// The lap starts at control node 1.
	node += (node < SLOP_LAP_START) ? (float)Slop_LapNodes() : 0.0f;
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
	float across = (side + 1.0f) * 0.5f * (float)(r->width * 2);
	s32 p = (s32)Slop_Clamp(floorf(across), 0.0f, (float)(r->width * 2 - 1));
	const b32 stream = (s_slopStream.first >= 0) && (row > s_slopStream.first - 4) && (row < s_slopStream.last + 4);
	const b32 hole = (s_slopHole >= 0) && (abs(row - s_slopHole) < SLOP_HOLE_ROWS + 3);
	if ((r == &s_slopTrack.ribbon[0]) && (stream || hole))
	{
		// Around the stream and the hole the columns are not evenly spread.
		const struct SlopRow *at = &r->row[row];
		float from = -1.0f, to = -1.0f;
		for (p = 0; p < r->width * 2; p++)
		{
			from = to;
			to = Slop_Dot(Slop_Sub(s_slopTrack.pos[Slop_RowVertex(r, row, SLOP_SIDE_POINTS + p + 1)], at->center), at->right) / at->half;
			if ((side <= to) || (p == r->width * 2 - 1))
			{
				break;
			}
		}
		across = (float)p + Slop_Clamp((side - from) / SLOP_MAX(to - from, 1e-4f), 0.0f, 1.0f);
	}
	return Slop_LerpV3(s_slopTrack.pos[Slop_RowVertex(r, row, SLOP_SIDE_POINTS + p)], s_slopTrack.pos[Slop_RowVertex(r, row, SLOP_SIDE_POINTS + p + 1)],
	                   across - (float)p);
}

const struct SlopRibbon *SlopCup_RoadOf(float node, float *row)
{
	const s32 side = (s32)(node / SLOP_ON_SIDE_ROAD(1, 0.0f));
	const struct SlopRibbon *r = &s_slopTrack.ribbon[side];
	*row = (side > 0) ? (Slop_Clamp(node - SLOP_ON_SIDE_ROAD(side, 0.0f), 0.0f, 1.0f) * (float)(r->rows - 1)) : SlopCup_NodeToRow(node);
	return r;
}

struct SlopSpot SlopCup_SpotAt(float node, float side)
{
	float at;
	const struct SlopRibbon *r = SlopCup_RoadOf(node, &at);
	const s32 i = SLOP_MIN((s32)at, r->rows - 2);
	const float f = at - (float)i;
	const struct SlopRow *a = &r->row[i], *b = &r->row[i + 1];
	struct SlopSpot spot;
	spot.pos = Slop_LerpV3(SlopCup_RoadPoint(r, i, side), SlopCup_RoadPoint(r, i + 1, side), f);
	spot.forward = Slop_Unit(Slop_LerpV3(a->forward, b->forward, f));
	spot.right = Slop_Unit(Slop_LerpV3(a->right, b->right, f));
	spot.half = Slop_Lerp(a->half, b->half, f);
	spot.segment = i / 2;
	spot.ribbon = (u8)(r - s_slopTrack.ribbon);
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
	case SLOP_SIDE_GANTRY:
	case SLOP_SIDE_PLANT:
	case SLOP_SIDE_WORKS:
		return SLOP_TEX_PLATE;
	case SLOP_SIDE_VERGE:
	case SLOP_SIDE_JUNGLE:
	case SLOP_SIDE_NEST:
		return SLOP_TEX_PLANK;
	case SLOP_SIDE_BASALT:
		return SLOP_TEX_BASALT;
	case SLOP_SIDE_NECK:
	case SLOP_SIDE_BODY:
		return SLOP_TEX_MAHOGANY;
	case SLOP_SIDE_GROTTO:
		return SLOP_TEX_SEA_ROCK;
	case SLOP_SIDE_ISLE:
	case SLOP_SIDE_RIDGE:
		return SLOP_TEX_EMBER_ROCK;
	case SLOP_SIDE_DOME:
	case SLOP_SIDE_TUBE:
	case SLOP_SIDE_PIPE:
		return SLOP_TEX_COPPER;
	default:
		return SLOP_TEX_STRATA;
	}
}

internal b32 Slop_PlanMainRibbon(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	struct SlopTrack *t = &s_slopTrack;
	struct SlopRibbon *r = &t->ribbon[t->ribbonCount++];
	struct SlopBreak breaks[64];
	s32 count = 0;

	Slop_MeasureLap();
	t->mainLength = s_slopReach[Slop_LapNodes() * SLOP_CURVE_STEPS];
	const float end = SLOP_LAP_START + (float)Slop_LapNodes();
	count = Slop_AddBreak(breaks, count, Slop_NodeOfReach(SLOP_LINE_LENGTH), false, 0);
	for (s32 i = 1; i < course->looks; i++)
	{
		if (course->look[i].blend <= 0.0f)
		{
			count = Slop_AddBreak(breaks, count, course->look[i].from, true, course->look[i].face);
		}
	}
	for (s32 i = 0; i < course->pits; i++)
	{
		count = Slop_AddBreak(breaks, count, course->pit[i].from, true, Slop_BreakFace(course->pit[i].from));
		count = Slop_AddBreak(breaks, count, course->pit[i].to, true, Slop_BreakFace(course->pit[i].to));
	}
	for (s32 i = 0; i + 1 < course->heights; i++)
	{
		if (course->height[i + 1].t - course->height[i].t < SLOP_SAME)
		{
			count = Slop_AddBreak(breaks, count, course->height[i].t, true, Slop_BreakFace(course->height[i].t));
		}
	}
	count = Slop_AddBreak(breaks, count, end, false, 0);

	r->row = &t->rowStore[t->rowCount];
	r->width = SLOP_MAIN_WIDTH;
	r->perRow = SLOP_MAIN_WIDTH * 2 + 1 + SLOP_SIDE_POINTS * 2;
	r->closed = true;
	r->rows = 0;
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
	return true;
}

// Digs the stream's bed. The road's own columns follow its shores, so that what
// is wet, what is deep and what is drawn all end at the same line.
internal void Slop_DigStream(const struct SlopRibbon *r)
{
	struct SlopV3 *pos = s_slopTrack.pos;
	s_slopStream.first = -1;
	for (s32 i = 0; i + 2 < r->rows; i += 2)
	{
		if (SlopCup_SlopStream(r->row[i].t) && SlopCup_SlopStream(r->row[i + 2].t))
		{
			s_slopStream.first = (s_slopStream.first < 0) ? i : s_slopStream.first;
			s_slopStream.last = i + 2;
		}
	}
	if ((s_slopStream.first < 0) || (s_slopStream.last - s_slopStream.first >= SLOP_STREAM_ROWS) || (r->width != 4))
	{
		s_slopStream.first = s_slopStream.last = -1;
		return;
	}
	const s32 first = s_slopStream.first, last = s_slopStream.last, ease = 3;
	for (s32 i = first - ease; i <= last + ease; i++)
	{
		struct SlopV3 was[9];
		const s32 inside = SLOP_MIN(SLOP_MAX(i, first), last), a = inside - first;
		// Narrow where it starts and ends, and never quite the same width.
		const float tip = sqrtf(Slop_Clamp((float)SLOP_MIN(inside - first, last - inside) / 5.0f, 0.004f, 1.0f));
		const float half = tip * (1.16f + 0.16f * sinf((float)a * 0.9f) + 0.10f * sinf((float)a * 2.3f));
		const float bed = SLOP_MAX(half, SLOP_STREAM_LEAST);
		const float middle = Slop_Clamp(SlopCup_SlopMiddle(r->row[inside].t) + 0.5f, bed + 0.35f, 4.0f - 0.35f - bed);
		const float deep = Slop_Step(SLOP_STREAM_LEAST, 0.95f, half);
		// Before and after it the columns go back to where they belong.
		const float share = 1.0f - (float)abs(i - inside) / (float)(ease + 1);
		const float at[9] = {0.0f,         (middle - bed) * 0.5f,        middle - bed, middle - bed * 0.5f, middle, middle + bed * 0.5f,
		                     middle + bed, (middle + bed + 4.0f) * 0.5f, 4.0f};
		for (s32 k = 0; k < 9; k++)
		{
			was[k] = pos[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + k)];
		}
		struct SlopV3 now[9];
		for (s32 k = 0; k < 9; k++)
		{
			const float across = Slop_Lerp((float)k * 0.5f, at[k], share) * 2.0f;
			const s32 p = SLOP_MIN((s32)across, 7);
			now[k] = Slop_LerpV3(was[p], was[p + 1], across - (float)p);
		}
		if (i == inside)
		{
			// The game cuts karts at height 0 when there is mud under them, so that is where the slop lies.
			const float level = -SLOP_POOL_LIP;
			s_slopStream.middle[a] = middle;
			s_slopStream.half[a] = half;
			s_slopStream.deep[a] = deep;
			s_slopStream.height[a] = 0.0f;
			local_persist const float down[5] = {0.0f, 0.72f, 1.0f, 0.72f, 0.0f};
			for (s32 k = 0; k < 5; k++)
			{
				now[2 + k].y = Slop_Lerp(now[2 + k].y, level - down[k] * SLOP_STREAM_DEPTH, deep);
			}
			now[1].y = Slop_Lerp(now[1].y, (now[0].y + now[2].y) * 0.5f - 3.0f, deep);
			now[7].y = Slop_Lerp(now[7].y, (now[8].y + now[6].y) * 0.5f - 3.0f, deep);
		}
		for (s32 k = 0; k < 9; k++)
		{
			pos[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + k)] = now[k];
		}
	}
}

// Moves the road's columns onto a circle, for the hole to be round. What lies inside is left out.
internal void Slop_CutHole(const struct SlopRibbon *r)
{
	struct SlopV3 *pos = s_slopTrack.pos;
	const struct SlopHole *hole = SlopCup_Course()->hole;
	s_slopHole = -1;
	if ((hole == NULL) || (r->width != 4))
	{
		return;
	}
	s32 middle = (s32)SlopCup_NodeToRow(hole->node);
	middle += ((middle & 1) == 0) ? 1 : 0; // of a piece
	const struct SlopRow *home = &r->row[middle];
	const float radius = 0.5f * (r->row[middle + SLOP_HOLE_ROWS].along - r->row[middle - SLOP_HOLE_ROWS].along);
	const float wide = (hole->wide > 0.0f) ? (hole->wide * home->half / radius) : 1.0f;
	for (s32 i = middle - SLOP_HOLE_ROWS - 2; i <= middle + SLOP_HOLE_ROWS + 2; i++)
	{
		const struct SlopRow *row = &r->row[i];
		const s32 beyond = SLOP_MAX(abs(i - middle) - SLOP_HOLE_ROWS, 0);
		const float off = Slop_Clamp(row->along - home->along, -radius, radius), share = 1.0f - (float)beyond / 3.0f;
		// Never quite a point: a corner needs some room.
		const float least = SLOP_MAX((float)((i < middle) ? hole->brink : hole->quay), 70.0f);
		const float open = SLOP_MAX(sqrtf(SLOP_MAX(radius * radius - off * off, 0.0f)) * wide, least) / row->half;
		const float at[9] = {-1.0f, -0.5f * (1.0f + open), -open, -0.5f * open, 0.0f, 0.5f * open, open, 0.5f * (1.0f + open), 1.0f};
		struct SlopV3 was[9];
		for (s32 k = 0; k < 9; k++)
		{
			was[k] = pos[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + k)];
		}
		for (s32 k = 0; k < 9; k++)
		{
			const float across = Slop_Lerp((float)k * 0.25f - 1.0f, at[k], share) * 4.0f + 4.0f;
			const s32 p = SLOP_MIN((s32)across, 7);
			pos[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + k)] = Slop_LerpV3(was[p], was[p + 1], across - (float)p);
		}
	}
	s_slopHole = middle;
}

// The stream's surface on a row: 0 for one shore, 1 for the other.
b32 SlopCup_StreamPoint(const struct SlopRibbon *r, s32 row, float part, struct SlopV3 *out)
{
	if ((s_slopStream.first < 0) || (row < s_slopStream.first) || (row > s_slopStream.last))
	{
		return false;
	}
	const s32 a = row - s_slopStream.first;
	const float lanes = s_slopStream.middle[a] + s_slopStream.half[a] * (part * 2.0f - 1.0f);
	*out = SlopCup_RoadPoint(r, row, lanes * 0.5f - 1.0f);
	// Where it is shallow it is only a film on the road.
	const float film = out->y + 3.0f + 2.0f * (1.0f - fabsf(part * 2.0f - 1.0f));
	out->y = Slop_Lerp(film, s_slopStream.height[a], s_slopStream.deep[a]);
	return true;
}

internal void Slop_BuildMainRibbon(void)
{
	struct SlopTrack *t = &s_slopTrack;
	struct SlopRibbon *r = &t->ribbon[0];
	r->firstVertex = t->vertCount;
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
	Slop_DigStream(r);
	Slop_CutHole(r);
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
			// Over a road three pieces wide the last ones meet in the middle.
			const s32 in = ((k == 5) && (plan->width == 3)) ? 3 : k - 3;
			lr = leftRow + inward * in;
			rr = rightRow - inward * in;
			kk = 4;
		}
		out[SLOP_SIDE_POINTS - 1 - k] = pos[Slop_RowVertex(m, lr, edge + step * kk)];
		out[SLOP_SIDE_POINTS + span + 1 + k] = pos[Slop_RowVertex(m, rr, edge + step * kk)];
	}
}

internal s32 Slop_SegmentOf(float node)
{
	return (s32)(SlopCup_NodeToRow(node) * 0.5f);
}

internal void Slop_PlanBranch(const struct SlopBranchPlan *plan)
{
	struct SlopTrack *t = &s_slopTrack;
	struct SlopRibbon *r = &t->ribbon[t->ribbonCount++];
	r->row = &t->rowStore[t->rowCount];
	r->width = plan->width;
	r->perRow = plan->width * 2 + 1 + SLOP_SIDE_POINTS * 2;
	r->closed = false;
	r->ownNodes = plan->gapTo <= plan->gapFrom;
	r->leaves = Slop_SegmentOf(plan->from);
	r->joins = Slop_SegmentOf(plan->to);
	r->rows = Slop_SlipRows(plan, r->leaves, r->joins, r->row, (s32)len(t->rowStore) - t->rowCount);
	t->rowCount += r->rows;
	Slop_ShareRoom(plan, r);

	for (s32 i = 0; i < plan->width; i++)
	{
		const u8 cut = plan->roofed ? SLOP_CUT_LOW : (SLOP_CUT_LOW | SLOP_CUT_TOP);
		s_slopCuts.side[(plan->side > 0) ? 1 : 0][r->leaves + i] |= cut;
		s_slopCuts.side[(plan->side > 0) ? 1 : 0][r->joins + i] |= cut;
	}
	for (s32 i = r->leaves + r->width; plan->open && (i < r->joins); i++)
	{
		s_slopCuts.side[(plan->side > 0) ? 1 : 0][i] |= SLOP_CUT_LOW | SLOP_CUT_TOP;
	}
}

internal void Slop_BuildBranch(const struct SlopBranchPlan *plan, struct SlopRibbon *r)
{
	struct SlopTrack *t = &s_slopTrack;
	r->firstVertex = t->vertCount;
	for (s32 i = 0; i < r->rows; i++)
	{
		Slop_AddRowVertices(&r->row[i], r->width);
	}
	Slop_FlattenSides(r);

	// Grow out of the main road's wall over the first rows, and back into it.
	struct SlopV3 open[SLOP_SIDE_POINTS * 2 + 2 * 8 + 1];
	for (s32 end = 0; end < 2; end++)
	{
		Slop_OpeningRow(plan, end ? r->joins : r->leaves, plan->side, end == 0, open);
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
		if (plan->open)
		{
			// It comes in at a slant, so one side is there before the other: that
			// one waits behind the opening, or its bank folds over on itself.
			const struct SlopV3 across = Slop_Sub(open[SLOP_SIDE_POINTS + r->width * 2], open[SLOP_SIDE_POINTS]);
			const struct SlopV3 way = Slop_Mul(r->row[firstRow].forward, end ? 1.0f : -1.0f);
			struct SlopV3 out = Slop_Unit(Slop_V3(-across.z, 0.0f, across.x));
			out = Slop_Mul(out, (Slop_Dot(out, way) < 0.0f) ? -1.0f : 1.0f);
			for (s32 i = 1; i < SLOP_MIN(8, r->rows / 2); i++)
			{
				const s32 row = end ? firstRow - i : i;
				for (s32 c = 0; c < r->perRow; c++)
				{
					struct SlopV3 *p = &t->pos[Slop_RowVertex(r, row, c)];
					const float over = Slop_Dot(Slop_Sub(*p, open[c]), out) + (float)i * 60.0f;
					*p = Slop_Sub(*p, Slop_Mul(out, SLOP_MAX(over, 0.0f)));
				}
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
		r->goneFrom = (s32)(plan->gapFrom * (float)segments + 0.5f) * 2;
		r->goneTo = (s32)(plan->gapTo * (float)segments + 0.5f) * 2;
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

#define SLOP_SLOPE_ACROSS 2 // quadblocks from the main road up to the side road

// The ground between a side road without walls and the main road next to it: a
// grassy slope from the one's rim to the other's edge, corner to corner.
internal void Slop_SlopeBetween(const struct SlopBranchPlan *plan, const struct SlopRibbon *r)
{
	enum
	{
		STEPS = SLOP_SLOPE_ACROSS * 2
	};
	struct SlopTrack *t = &s_slopTrack;
	const struct SlopRibbon *m = &t->ribbon[0];
	const b32 onRight = plan->side > 0;
	const s32 rim = onRight ? SLOP_SIDE_POINTS - 2 : SLOP_SIDE_POINTS + r->width * 2 + 2;
	const s32 edge = onRight ? SLOP_SIDE_POINTS + m->width * 2 : SLOP_SIDE_POINTS;
	const s32 lastA = r->rows - 1, lastB = r->joins * 2;
	s32 a = 0, b = (r->leaves + r->width) * 2;
	u16 seam[STEPS + 1];
	for (s32 piece = 0; (a < lastA) || (b < lastB); piece++)
	{
		// Go on along both, or along the one that is behind.
		s32 nextA = SLOP_MIN(a + 2, lastA), nextB = SLOP_MIN(b + 2, lastB);
		if ((a < lastA) && (b < lastB))
		{
			const struct SlopV3 farA = t->pos[Slop_RowVertex(r, nextA, rim)], farB = t->pos[Slop_RowVertex(m, nextB, edge)];
			const float both = Slop_Length(Slop_Sub(farA, farB));
			const float onlyA = Slop_Length(Slop_Sub(farA, t->pos[Slop_RowVertex(m, b, edge)]));
			const float onlyB = Slop_Length(Slop_Sub(farB, t->pos[Slop_RowVertex(r, a, rim)]));
			nextB = ((onlyA < both) && (onlyA <= onlyB)) ? b : nextB;
			nextA = ((onlyB < both) && (onlyB < onlyA)) ? a : nextA;
		}

		u16 g[3][STEPS + 1]; // [along][up]
		for (s32 i = 0; i < 3; i++)
		{
			const u16 low = Slop_RowVertex(m, b + (nextB - b) * i / 2, edge), high = Slop_RowVertex(r, a + (nextA - a) * i / 2, rim);
			const struct SlopV3 from = t->pos[low], to = t->pos[high];
			const float rough = 16.0f * Slop_Clamp(hypotf(to.x - from.x, to.z - from.z) / 260.0f, 0.0f, 1.0f);
			for (s32 k = 0; k <= STEPS; k++)
			{
				const float f = (float)k / (float)STEPS;
				if ((k == 0) || (k == STEPS))
				{
					g[i][k] = (k == 0) ? low : high;
				}
				else if ((i == 0) && (piece > 0))
				{
					g[i][k] = seam[k];
				}
				else
				{
					struct SlopV3 pos = Slop_LerpV3(from, to, f);
					pos.y = Slop_Lerp(from.y, to.y, 0.5f * (f + Slop_Step(0.0f, 1.0f, f)));
					const struct SlopRgb patch = Slop_Patchy(pos, 0.75f), own = Slop_SideTint(SLOP_SIDE_BANK);
					g[i][k] = (u16)SlopCup_AddVertex(Slop_Add(pos, Slop_Wander(pos, rough, 433)), Slop_Rgb(patch.r * own.r, patch.g * own.g, patch.b * own.b));
				}
			}
		}
		memcpy(seam, g[2], sizeof(seam));

		for (s32 k = 0; k < SLOP_SLOPE_ACROSS; k++)
		{
			// The far end is on the left of a slope on the right, seen from the main road.
			const u16 *left = &g[onRight ? 2 : 0][k * 2], *middle = &g[1][k * 2], *right = &g[onRight ? 0 : 2][k * 2];
			const u16 v[9] = {left[2], right[2], left[0], right[0], middle[2], left[1], middle[1], right[1], middle[0]};
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				const s32 tu = onRight ? -(piece * 2 + 1 - (f & 1)) : (piece * 2 + (f & 1));
				tex[f] = Slop_Face((k == 0) ? SLOP_TEX_SHOULDER : SLOP_TEX_TALL_GRASS, tu, f >> 1);
			}
			struct SlopBlock *block =
			    SlopCup_AddBlock(v, tex, QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE, TERRAIN_GRASS,
			                     SLOP_MIN(a / 2, lastA / 2 - 1), 0);
			block->ribbon = (u8)(r - t->ribbon);
		}
		a = nextA;
		b = nextB;
	}
}

// Where a side road without walls leaves or joins, the bank it has on its far
// side and the main road's run out to a point: this is the hill between them.
internal void Slop_NoseHill(const struct SlopBranchPlan *plan, const struct SlopRibbon *r, b32 joins)
{
	struct SlopTrack *t = &s_slopTrack;
	const struct SlopRibbon *m = &t->ribbon[0];
	const s32 crestA = (plan->side > 0) ? r->perRow - 1 : 0, crestB = (plan->side > 0) ? m->perRow - 1 : 0;
	const s32 startB = joins ? (r->joins + r->width) * 2 : r->leaves * 2;
	u16 g[SLOP_NOSE_ROWS][5];
	for (s32 i = 0; i < SLOP_NOSE_ROWS; i++)
	{
		g[i][0] = Slop_RowVertex(m, joins ? startB + i : startB - i, crestB);
		g[i][4] = Slop_RowVertex(r, joins ? r->rows - 1 - i : i, crestA);
		const struct SlopV3 from = t->pos[g[i][0]], to = t->pos[g[i][4]];
		const float wide = Slop_Clamp(hypotf(to.x - from.x, to.z - from.z) / 1200.0f, 0.0f, 1.0f);
		for (s32 k = 1; k < 4; k++)
		{
			struct SlopV3 pos = Slop_LerpV3(from, to, (float)k * 0.25f);
			pos.y += 90.0f * wide * sinf((float)k * 0.7853982f);
			const struct SlopRgb patch = Slop_Patchy(pos, 0.75f), own = Slop_SideTint(SLOP_SIDE_BANK);
			g[i][k] = (u16)SlopCup_AddVertex(Slop_Add(pos, Slop_Wander(pos, 60.0f * wide, 437)), Slop_Rgb(patch.r * own.r, patch.g * own.g, patch.b * own.b));
		}
	}
	for (s32 i = 0; i + 2 < SLOP_NOSE_ROWS; i += 2)
	{
		for (s32 k = 0; k < 4; k += 2)
		{
			// Seen from above, whichever way round the two roads are.
			const b32 turned = (plan->side > 0) != joins;
			const s32 left = turned ? k + 2 : k, right = turned ? k : k + 2;
			const u16 v[9] = {g[i + 2][left], g[i + 2][right], g[i][left],      g[i][right], g[i + 2][k + 1],
			                  g[i + 1][left], g[i + 1][k + 1], g[i + 1][right], g[i][k + 1]};
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = Slop_Face(SLOP_TEX_TALL_GRASS, k + (f & 1), i + (f >> 1));
			}
			struct SlopBlock *block = SlopCup_AddBlock(v, tex, 0, TERRAIN_GRASS, joins ? r->rows / 2 - 1 : 0, 0);
			block->ribbon = (u8)(r - t->ribbon);
		}
	}
}

// The shutter hangs in the duct's opening on the yard's side.
internal void Slop_BuildShutter(void)
{
	struct SlopTrack *t = &s_slopTrack;
	const struct SlopBranchPlan *plan = &SlopCup_Course()->branch[0];
	const struct SlopRibbon *m = &t->ribbon[0];
	const s32 row = Slop_SegmentOf(plan->from) * 2;
	const s32 edge = SLOP_SIDE_POINTS;
	struct SlopShutter *s = &t->shutter;
	u16 grid[3][2 * 4 + 1];
	const s32 across = plan->width;

	s->firstBlock = t->blockCount;
	s->vertCount = 0;
	for (s32 j = 0; j < 3; j++)
	{
		for (s32 i = 0; i <= across * 2; i++)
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
	for (s32 i = 0; i < across; i++)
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
	s->center = t->pos[grid[1][across]];
}

b32 SlopCup_BuildMesh(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	struct SlopTrack *t = &s_slopTrack;
	memset(t, 0, sizeof(*t));
	memset(&s_slopCuts, 0, sizeof(s_slopCuts));
	s_slopHole = -1;
	SlopCup_DrainLiquids();

	if (!Slop_PlanMainRibbon())
	{
		Platform_LogError("[Slop Cup] The lap has too many pieces\n");
		return false;
	}
	for (s32 i = 0; i < course->branches; i++)
	{
		Slop_PlanBranch(&course->branch[i]);
	}
	Slop_BuildMainRibbon();
	for (s32 i = 0; i < course->branches; i++)
	{
		Slop_BuildBranch(&course->branch[i], &t->ribbon[1 + i]);
		if (course->branch[i].open)
		{
			Slop_SlopeBetween(&course->branch[i], &t->ribbon[1 + i]);
			Slop_NoseHill(&course->branch[i], &t->ribbon[1 + i], false);
			Slop_NoseHill(&course->branch[i], &t->ribbon[1 + i], true);
		}
	}
	Slop_RibbonBlocks(&t->ribbon[0], &s_slopCuts, true);
	if (course->shutter)
	{
		Slop_BuildShutter();
	}
	course->scenery();
	Slop_HardenScenery();
	SlopCup_SettleLiquids();

	if ((t->vertCount >= SLOP_MAX_VERTS) || (t->blockCount >= SLOP_MAX_BLOCKS))
	{
		Platform_LogError("[Slop Cup] The track is too big: %d corners, %d pieces\n", t->vertCount, t->blockCount);
		return false;
	}
	return true;
}

#endif
