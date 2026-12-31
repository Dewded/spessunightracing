#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <stdlib.h>
#include <platform/native_synth.h>

// Slop Cup: acid, lava, slop and water. Its surface rolls, light runs over it, and
// on top of it lies the shine the game's own water has: a picture that is added to
// what is below, and swims as the corners' places in it move. Karts fall through:
// they splash, go under, are cut off at the surface, and the mask fishes them out.

#if defined(CTR_NATIVE)

#define SLOP_MAX_WAVES   16000
#define SLOP_MAX_BASINS  900
#define SLOP_SINE_STEPS  1024
#define SLOP_POUR_DEEP   14.0f
#define SLOP_WAVE_SECOND 0.6f // how high the second set of waves is, against the first

struct SlopLiquidLook
{
	float swell;  // half as high as it rolls
	float length; // from one crest to the next
	float pace;   // crests that pass a place each second
	float light;  // how much brighter a crest is than the rest, as a part of it
	struct SlopRgb shine;
	float gleam[2];             // how strong that is, at least and at most
	float swim;                 // rounds the shine's picture makes in a second
	float glide;                // how far that reaches, there and back
	struct SlopRgb lamp;        // what it lights up around it, black for nothing
	float wide, high;           // how far that gets, to the side and up
	float foot;                 // how strong it is right where something stands in it
	float bubbles;              // how many come up around each camera
	struct SlopRgb drop, froth; // what a splash is made of, and the ring it leaves
	float thick;                // 0 water, 1 lava: how soon it stops a kart
	float floats;               // how far below the surface a kart comes to rest
};

global_variable const struct SlopLiquidLook s_slopLiquidLook[SLOP_LIQUID_COUNT] = {
    [SLOP_LIQUID_WATER] = {.swell = 17.0f,
                           .length = 2400.0f,
                           .pace = 0.24f,
                           .light = 0.10f,
                           .shine = {0.92f, 1.00f, 1.05f},
                           .gleam = {0.10f, 0.60f},
                           .swim = 0.13f,
                           .glide = 5200.0f,
                           .drop = {0.95f, 1.35f, 1.55f},
                           .froth = {1.35f, 1.60f, 1.70f},
                           .thick = 0.0f,
                           .floats = 46.0f},
    [SLOP_LIQUID_POOL] = {.swell = 13.0f,
                          .length = 1500.0f,
                          .pace = 0.28f,
                          .light = 0.12f,
                          .shine = {0.62f, 0.95f, 1.05f},
                          .gleam = {0.10f, 0.60f},
                          .swim = 0.14f,
                          .glide = 3600.0f,
                          .drop = {0.55f, 1.10f, 1.40f},
                          .froth = {0.90f, 1.35f, 1.55f},
                          .thick = 0.0f,
                          .floats = 46.0f},
    [SLOP_LIQUID_SLOP] = {.swell = 15.0f,
                          .length = 2100.0f,
                          .pace = 0.13f,
                          .light = 0.20f,
                          .shine = {0.80f, 1.00f, 0.52f},
                          .gleam = {0.10f, 0.70f},
                          .swim = 0.10f,
                          .glide = 4200.0f,
                          .lamp = {0.40f, 1.45f, 0.26f},
                          .wide = 620.0f,
                          .high = 1300.0f,
                          .foot = 0.75f,
                          .bubbles = 9.0f,
                          .drop = {0.62f, 1.25f, 0.30f},
                          .froth = {0.95f, 1.45f, 0.50f},
                          .thick = 0.55f,
                          .floats = 62.0f},
    [SLOP_LIQUID_ACID] = {.swell = 16.0f,
                          .length = 1250.0f,
                          .pace = 0.20f,
                          .light = 0.30f,
                          .shine = {0.90f, 1.10f, 0.42f},
                          .gleam = {0.16f, 0.90f},
                          .swim = 0.14f,
                          .glide = 3600.0f,
                          .lamp = {0.62f, 1.75f, 0.28f},
                          .wide = 420.0f,
                          .high = 1500.0f,
                          .foot = 0.55f,
                          .bubbles = 14.0f,
                          .drop = {0.70f, 1.75f, 0.22f},
                          .froth = {1.15f, 1.90f, 0.50f},
                          .thick = 0.30f,
                          .floats = 66.0f},
    [SLOP_LIQUID_LAVA] = {.swell = 12.0f,
                          .length = 2500.0f,
                          .pace = 0.14f,
                          .light = 0.16f,
                          .shine = {1.00f, 0.80f, 0.34f},
                          .gleam = {0.05f, 0.60f},
                          .swim = 0.10f,
                          .glide = 4800.0f,
                          .lamp = {1.90f, 1.34f, 0.24f},
                          .wide = 950.0f,
                          .high = 1700.0f,
                          .foot = 1.15f,
                          .bubbles = 10.0f,
                          .drop = {1.95f, 1.10f, 0.16f},
                          .froth = {1.99f, 1.55f, 0.40f},
                          .thick = 1.0f,
                          .floats = 54.0f},
};

// A corner that moves.
struct SlopWave
{
	u16 vertex;
	u16 at[4]; // two sets of waves, and where in the shine's picture it is; 65536 to a round
	s16 rest;
	u8 kind;
	u8 shine;
	u8 held; // stays where it is: something solid meets it there
};

// A piece of a surface.
struct SlopBasin
{
	u16 block, shine;
	u8 kind;
	b32 far; // it doesn't roll
	float x0, x1, z0, z1, level;
};

struct SlopDrop
{
	struct SlopV3 pos, speed; // units a second
	float size, age, life;    // seconds; not there yet below 0
	float level;              // gone when it is back below this
	u8 kind, what;
};

enum
{
	SLOP_DROP_NONE,
	SLOP_DROP_DROP,
	SLOP_DROP_BUBBLE, // sits on the surface, grows and bursts
	SLOP_DROP_RING,   // lies on the surface and spreads
	SLOP_DROP_PUFF,
};

#define SLOP_MAX_DROPS 320

struct SlopSink
{
	b32 on;
	u8 kind;
	float level, y, vy, x, z, vx, vz, ms;
};

global_variable struct
{
	struct SlopWave wave[SLOP_MAX_WAVES];
	s32 waves;
	struct SlopBasin basin[SLOP_MAX_BASINS];
	s32 basins;
	float sine[SLOP_SINE_STEPS];
	float seconds;
	const struct TextureLayout *picture; // of the shine

	struct SlopDrop drop[SLOP_MAX_DROPS];
	s32 nextDrop;
	u32 seed;
	float seenY[8];
	struct SlopSink sink[8];
	float sinceRing[8];
} s_slopLiquid;

internal float Slop_LiquidChance(void)
{
	// Its own dice: the race's must fall the same whether anybody looks at a bubble or not.
	u32 s = s_slopLiquid.seed;
	s ^= s << 13;
	s ^= s >> 17;
	s ^= s << 5;
	s_slopLiquid.seed = s;
	return (float)(s >> 8) / 16777216.0f;
}

// ------------------------------------------------------------------ while building

void SlopCup_DrainLiquids(void)
{
	memset(&s_slopLiquid, 0, sizeof(s_slopLiquid));
	s_slopLiquid.seed = 0x51a9u;
	for (s32 i = 0; i < SLOP_SINE_STEPS; i++)
	{
		s_slopLiquid.sine[i] = sinf((float)i * 6.2831853f / (float)SLOP_SINE_STEPS);
	}
}

// Makes a liquid of a piece of surface: adds its shine, and what notices karts that fall in.
void SlopCup_Pour(struct SlopBlock *surface, enum SlopLiquid kind, u32 how)
{
	const struct SlopTrack *t = SlopCup_Track();
	struct SlopBasin *basin = &s_slopLiquid.basin[s_slopLiquid.basins];
	u16 v[9], over[9];
	if (s_slopLiquid.basins >= SLOP_MAX_BASINS)
	{
		return;
	}
	*basin = (struct SlopBasin){
	    .kind = (u8)kind, .far = (how & SLOP_POUR_FAR) != 0, .x0 = 1e9f, .x1 = -1e9f, .z0 = 1e9f, .z1 = -1e9f, .level = t->pos[surface->v[6]].y};
	surface->flags |= SLOP_BLOCK_LIQUID;
	for (s32 i = 0; i < 9; i++)
	{
		const struct SlopV3 p = t->pos[surface->v[i]];
		basin->x0 = SLOP_MIN(basin->x0, p.x);
		basin->x1 = SLOP_MAX(basin->x1, p.x);
		basin->z0 = SLOP_MIN(basin->z0, p.z);
		basin->z1 = SLOP_MAX(basin->z1, p.z);
	}
	const s32 block = (s32)(surface - t->block);
	const s32 segment = surface->segment;
	const u8 ribbon = surface->ribbon;
	basin->block = basin->shine = (u16)block;
	if (!basin->far)
	{
		for (s32 i = 0; i < 9; i++)
		{
			over[i] = (u16)SlopCup_AddVertex(Slop_Add(t->pos[surface->v[i]], Slop_V3(0.0f, 1.0f, 0.0f)), Slop_Rgb(1.0f, 1.0f, 1.0f));
		}
		struct SlopBlock *shine =
		    SlopCup_AddBlock(over, surface->tex, 0, TERRAIN_NONE, segment, SLOP_BLOCK_SHINE | SLOP_BLOCK_NO_SHADOW | (surface->flags & SLOP_BLOCK_LANDMARK));
		shine->ribbon = ribbon;
		shine->sort = (s8)SLOP_MAX((s32)surface->sort - 1, -128);
		basin->shine = (u16)(shine - t->block);
	}
	s_slopLiquid.basins++;
	if ((how & SLOP_POUR_CATCHES) == 0)
	{
		return;
	}
	for (s32 i = 0; i < 9; i++)
	{
		// Whoever drives into it from a beach is in it first.
		v[i] = (u16)SlopCup_AddVertex(Slop_Sub(t->pos[t->block[block].v[i]], Slop_V3(0.0f, SLOP_POUR_DEEP, 0.0f)), Slop_Rgb(1.0f, 1.0f, 1.0f));
	}
	SlopCup_AddBlock(v, NULL, QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_NO_COLLISION_RESPONSE | QUADBLOCK_FLAG_NO_CAMERA_RESPAWN_PROBE,
	                 TERRAIN_NONE, segment, SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW)
	    ->ribbon = ribbon;
}

#define SLOP_HELD_CELL 8.0f
#define SLOP_HELD_BITS 18

internal u32 Slop_HeldKey(s32 x, s32 y, s32 z)
{
	const u32 key = (u32)x * 73856093u ^ (u32)y * 19349663u ^ (u32)z * 83492791u;
	return key | 1u;
}

internal b32 Slop_HeldHas(const u32 *held, u32 key)
{
	const u32 mask = (1u << SLOP_HELD_BITS) - 1u;
	for (u32 i = (key * 2654435761u) >> (32 - SLOP_HELD_BITS); held[i] != 0; i = (i + 1) & mask)
	{
		if (held[i] == key)
		{
			return true;
		}
	}
	return false;
}

internal void Slop_HeldAdd(u32 *held, struct SlopV3 p)
{
	const u32 mask = (1u << SLOP_HELD_BITS) - 1u;
	const u32 key = Slop_HeldKey((s32)floorf(p.x / SLOP_HELD_CELL), (s32)floorf(p.y / SLOP_HELD_CELL), (s32)floorf(p.z / SLOP_HELD_CELL));
	u32 i = (key * 2654435761u) >> (32 - SLOP_HELD_BITS);
	while ((held[i] != 0) && (held[i] != key))
	{
		i = (i + 1) & mask;
	}
	held[i] = key;
}

// Something solid ends right there: no wave may open a crack.
internal b32 Slop_MeetsSolid(const u32 *held, struct SlopV3 p)
{
	for (s32 k = 0; k < 8; k++)
	{
		const s32 x = (s32)floorf((p.x + ((k & 1) ? 1.5f : -1.5f)) / SLOP_HELD_CELL), y = (s32)floorf((p.y + ((k & 2) ? 1.5f : -1.5f)) / SLOP_HELD_CELL),
		          z = (s32)floorf((p.z + ((k & 4) ? 1.5f : -1.5f)) / SLOP_HELD_CELL);
		if (Slop_HeldHas(held, Slop_HeldKey(x, y, z)))
		{
			return true;
		}
	}
	return false;
}

internal u16 Slop_WaveAt(struct SlopV3 p, float x, float z, float length)
{
	const float turns = (p.x * x + p.z * z) / length;
	return (u16)(s32)((turns - floorf(turns)) * 65535.0f);
}

struct SlopRgb SlopCup_LiquidGlow(struct SlopV3 pos, struct SlopV3 n)
{
	const struct SlopBasin *under = NULL;
	float nearest = 1.0f; // as a part of how far it gets
	for (s32 i = 0; i < s_slopLiquid.basins; i++)
	{
		const struct SlopBasin *b = &s_slopLiquid.basin[i];
		const struct SlopLiquidLook *look = &s_slopLiquidLook[b->kind];
		if ((look->wide <= 0.0f) || (pos.y < b->level - 400.0f) || (pos.y > b->level + look->high))
		{
			continue;
		}
		const float dx = SLOP_MAX(SLOP_MAX(b->x0 - pos.x, pos.x - b->x1), 0.0f), dz = SLOP_MAX(SLOP_MAX(b->z0 - pos.z, pos.z - b->z1), 0.0f);
		const float away = SLOP_MAX(dx, dz) / look->wide;
		if (away < nearest)
		{
			nearest = away;
			under = b;
		}
	}
	if (under == NULL)
	{
		return Slop_Rgb(0.0f, 0.0f, 0.0f);
	}
	// It comes from below: least for what looks up.
	const struct SlopLiquidLook *look = &s_slopLiquidLook[under->kind];
	const float up = SLOP_MAX(pos.y - under->level, 0.0f) / look->high, close = Slop_Step(0.22f, 0.0f, up);
	const float facing = Slop_Clamp(0.60f - 0.60f * n.y, 0.0f, 1.0f);
	float amount = facing * (1.0f - up) * (1.0f - up) * (1.0f - nearest);
	amount = SLOP_MAX(amount, look->foot * close * (1.0f - nearest) * Slop_Clamp(1.2f - n.y, 0.0f, 1.0f));
	if ((amount > 0.02f) && (up > 0.03f))
	{
		const struct SlopV3 from = Slop_Add(pos, Slop_Mul(n, 16.0f));
		amount *= SlopCup_RayBlocked(from, Slop_V3(from.x + n.x * 240.0f, under->level + 24.0f, from.z + n.z * 240.0f)) ? 0.25f : 1.0f;
	}
	return Slop_Scale(look->lamp, amount);
}

// Once everything stands: which corners move, and how.
void SlopCup_SettleLiquids(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	u32 *held = calloc((size_t)1 << SLOP_HELD_BITS, sizeof(*held));
	u8 *done = calloc(SLOP_MAX_VERTS, 1);
	if ((held == NULL) || (done == NULL) || (s_slopLiquid.basins == 0))
	{
		free(held);
		free(done);
		return;
	}
	for (s32 i = 0; i < t->blockCount; i++)
	{
		const struct SlopBlock *b = &t->block[i];
		if ((b->flags & (SLOP_BLOCK_HIDDEN | SLOP_BLOCK_LIQUID | SLOP_BLOCK_SHINE)) == 0)
		{
			for (s32 k = 0; k < 9; k++)
			{
				Slop_HeldAdd(held, t->pos[b->v[k]]);
			}
		}
	}
	for (s32 i = 0; i < s_slopLiquid.basins; i++)
	{
		// Finer pieces end at these; between their corners too.
		const u16 *v = t->block[s_slopLiquid.basin[i].block].v;
		for (s32 k = 0; (k < 25) && s_slopLiquid.basin[i].far; k++)
		{
			const float a = (float)(k % 5) * 0.25f, b = (float)(k / 5) * 0.25f;
			Slop_HeldAdd(held, Slop_LerpV3(Slop_LerpV3(t->pos[v[0]], t->pos[v[1]], a), Slop_LerpV3(t->pos[v[2]], t->pos[v[3]], a), b));
		}
	}
	for (s32 i = 0; i < s_slopLiquid.basins; i++)
	{
		const struct SlopBasin *basin = &s_slopLiquid.basin[i];
		const struct SlopLiquidLook *look = &s_slopLiquidLook[basin->kind];
		const float length = look->length;
		for (s32 layer = 0; (layer < 2) && !basin->far; layer++)
		{
			const u16 *v = t->block[(layer == 0) ? basin->block : basin->shine].v;
			for (s32 k = 0; (k < 9) && (s_slopLiquid.waves < SLOP_MAX_WAVES); k++)
			{
				if (done[v[k]])
				{
					continue;
				}
				const struct SlopV3 p = t->pos[v[k]];
				struct SlopWave *w = &s_slopLiquid.wave[s_slopLiquid.waves++];
				done[v[k]] = 1;
				w->vertex = v[k];
				w->at[0] = Slop_WaveAt(p, 0.86f, 0.51f, length);
				w->at[1] = Slop_WaveAt(p, -0.36f, 0.93f, length * 0.71f);
				w->at[2] = Slop_WaveAt(p, 0.97f, 0.24f, look->glide);
				w->at[3] = Slop_WaveAt(p, -0.31f, 0.95f, look->glide * 0.88f);
				w->rest = Slop_ToS16(p.y);
				w->kind = basin->kind;
				w->shine = (u8)layer;
				w->held = (u8)Slop_MeetsSolid(held, Slop_Sub(p, Slop_V3(0.0f, (float)layer, 0.0f)));
			}
		}
	}
	free(held);
	free(done);
	if ((s_slopLiquid.waves >= SLOP_MAX_WAVES) || (s_slopLiquid.basins >= SLOP_MAX_BASINS))
	{
		Platform_LogError("[Slop Cup] Too much of it is liquid: %d corners, %d pieces\n", s_slopLiquid.waves, s_slopLiquid.basins);
	}
}

// ------------------------------------------------------------------ frame by frame

internal float Slop_Sine(u32 turn)
{
	return s_slopLiquid.sine[(turn >> 6) & (SLOP_SINE_STEPS - 1)];
}

internal u32 Slop_TurnsBy(float seconds, float pace)
{
	const float turns = seconds * pace;
	return (u32)((turns - floorf(turns)) * 65536.0f);
}

// All of it as low as it gets, for who wants the track as it stands still: whatever is
// measured against that then is never below it.
void SlopCup_CalmLiquids(void)
{
	for (s32 i = 0; i < s_slopLiquid.waves; i++)
	{
		const struct SlopWave *w = &s_slopLiquid.wave[i];
		const float low = w->held ? 0.0f : s_slopLiquidLook[w->kind].swell * (1.0f + SLOP_WAVE_SECOND);
		s_slopLevel.verts[w->vertex].pos.y = (s16)(w->rest - (s16)low);
	}
}

internal u8 Slop_ToColor(float c)
{
	return (u8)Slop_Clamp(c * 128.0f, 4.0f, 255.0f);
}

internal void Slop_RollLiquids(void)
{
	u32 turn[SLOP_LIQUID_COUNT][4];
	const float now = s_slopLiquid.seconds;
	for (s32 k = 0; k < SLOP_LIQUID_COUNT; k++)
	{
		const struct SlopLiquidLook *look = &s_slopLiquidLook[k];
		turn[k][0] = Slop_TurnsBy(now, look->pace);
		turn[k][1] = Slop_TurnsBy(now, look->pace * 1.27f);
		turn[k][2] = Slop_TurnsBy(now, look->swim);
		turn[k][3] = Slop_TurnsBy(now, look->swim * 0.79f);
	}
	if (s_slopLiquid.picture == NULL)
	{
		s_slopLiquid.picture = SlopCup_ShinePicture();
	}
	const struct TextureLayout *picture = s_slopLiquid.picture;
	const float halfU = (float)(picture->u1 - picture->u0) * 0.5f, halfV = (float)(picture->v2 - picture->v0) * 0.5f;
	for (s32 i = 0; i < s_slopLiquid.waves; i++)
	{
		const struct SlopWave *w = &s_slopLiquid.wave[i];
		const struct SlopLiquidLook *look = &s_slopLiquidLook[w->kind];
		const u32 *t = turn[w->kind];
		struct LevVertex *v = &s_slopLevel.verts[w->vertex];
		const float a = Slop_Sine(w->at[0] - t[0]), b = Slop_Sine(w->at[1] - t[1]);
		if (!w->held)
		{
			v->pos.y = (s16)(w->rest + (s16)(look->swell * (a + SLOP_WAVE_SECOND * b)));
		}
		// The side of a wave that leans towards the light is the bright one.
		const float lean = 0.62f * Slop_Sine(w->at[0] - t[0] + 0x2400u) + 0.38f * Slop_Sine(w->at[1] - t[1] + 0x2400u);
		if (w->shine == 0)
		{
			const struct SlopRgb c = Slop_CornerColor(w->vertex);
			const float light = 1.0f + look->light * lean;
			v->color_hi[0] = Slop_ToColor(c.r * light);
			v->color_hi[1] = Slop_ToColor(c.g * light);
			v->color_hi[2] = Slop_ToColor(c.b * light);
			memcpy(v->color_lo, v->color_hi, sizeof(v->color_lo));
			continue;
		}
		const float bright = Slop_Lerp(look->gleam[0], look->gleam[1], 0.5f + 0.5f * lean);
		v->color_hi[0] = Slop_ToColor(look->shine.r * bright);
		v->color_hi[1] = Slop_ToColor(look->shine.g * bright);
		v->color_hi[2] = Slop_ToColor(look->shine.b * bright);
		v->color_lo[0] = (u8)(picture->u0 + (s32)(halfU + (halfU - 0.5f) * Slop_Sine(w->at[2] + t[2]) + 0.5f));
		v->color_lo[1] = (u8)(picture->v0 + (s32)(halfV + (halfV - 0.5f) * Slop_Sine(w->at[3] - t[3]) + 0.5f));
	}
}

// The liquid a place is over or in, the nearest one up or down.
internal const struct SlopBasin *Slop_BasinAt(struct SlopV3 p, float reach)
{
	const struct SlopBasin *best = NULL;
	for (s32 i = 0; i < s_slopLiquid.basins; i++)
	{
		const struct SlopBasin *b = &s_slopLiquid.basin[i];
		if ((p.x < b->x0) || (p.x > b->x1) || (p.z < b->z0) || (p.z > b->z1) || (fabsf(p.y - b->level) > reach))
		{
			continue;
		}
		const u16 *v = SlopCup_Track()->block[b->block].v;
		const struct SlopV3 *pos = SlopCup_Track()->pos;
		// Round its corners, always on the same side.
		const u16 round[5] = {v[0], v[1], v[3], v[2], v[0]};
		s32 left = 0, right = 0;
		for (s32 k = 0; k < 4; k++)
		{
			const struct SlopV3 from = pos[round[k]], to = pos[round[k + 1]];
			const float side = (to.x - from.x) * (p.z - from.z) - (to.z - from.z) * (p.x - from.x);
			left += (side > 0.0f) ? 1 : 0;
			right += (side < 0.0f) ? 1 : 0;
		}
		if (((left == 0) || (right == 0)) && ((best == NULL) || (fabsf(p.y - b->level) < fabsf(p.y - best->level))))
		{
			best = b;
		}
	}
	return best;
}

// ------------------------------------------------------------------ splashes and bubbles

internal struct SlopDrop *Slop_NewDrop(s32 what, u8 kind, struct SlopV3 pos, float size, float life, float level)
{
	struct SlopDrop *d = &s_slopLiquid.drop[s_slopLiquid.nextDrop];
	s_slopLiquid.nextDrop = (s_slopLiquid.nextDrop + 1) % SLOP_MAX_DROPS;
	*d = (struct SlopDrop){.pos = pos, .size = size, .life = life, .level = level, .kind = kind, .what = (u8)what};
	return d;
}

internal void Slop_Drops(s32 count, u8 kind, struct SlopV3 at, float level, float hard, struct SlopV3 along)
{
	for (s32 i = 0; i < count; i++)
	{
		const float a = 6.2831853f * ((float)i + Slop_LiquidChance()) / (float)count, out = (90.0f + 260.0f * Slop_LiquidChance()) * hard;
		const struct SlopV3 way = {cosf(a), 0.0f, sinf(a)};
		struct SlopV3 from = Slop_Add(at, Slop_Mul(way, 34.0f * hard));
		from.y = level + 4.0f;
		struct SlopDrop *d =
		    Slop_NewDrop(SLOP_DROP_DROP, kind, from, (5.0f + 13.0f * Slop_LiquidChance() * Slop_LiquidChance()) * (0.45f + 0.55f * hard), 2.0f, level);
		d->speed = Slop_Add(Slop_Mul(way, out), Slop_Mul(along, 0.25f));
		d->speed.y = (330.0f + 520.0f * Slop_LiquidChance()) * hard;
	}
}

internal void Slop_Splash(u8 kind, struct SlopV3 at, float level, float hard, struct SlopV3 along)
{
	const struct SlopLiquidLook *look = &s_slopLiquidLook[kind];
	const float thin = 1.0f - 0.35f * look->thick;
	Slop_Drops((s32)(34.0f * hard * thin) + 6, kind, at, level, hard * thin, along);
	at.y = level + 3.0f;
	for (s32 i = 0; i < 3; i++)
	{
		struct SlopDrop *ring = Slop_NewDrop(SLOP_DROP_RING, kind, at, (120.0f + 70.0f * (float)i) * (0.4f + 0.6f * hard), 0.75f + 0.25f * (float)i, level);
		ring->age = -0.14f * (float)i;
	}
	for (s32 i = 0; i < 7; i++)
	{
		const float a = 6.2831853f * (float)i / 7.0f;
		struct SlopDrop *puff = Slop_NewDrop(SLOP_DROP_PUFF, kind, Slop_Add(at, Slop_V3(cosf(a) * 36.0f, 8.0f, sinf(a) * 36.0f)), 46.0f * hard, 0.42f, level);
		puff->speed = Slop_V3(cosf(a) * 130.0f * hard, (210.0f + 90.0f * Slop_LiquidChance()) * hard * thin, sinf(a) * 130.0f * hard);
	}
	float pan;
	const float far = Slop_Ears(at, &pan);
	NativeSynth_Splash(hard * Slop_Volume() * Slop_Clamp(1.15f - far / 5200.0f, 0.0f, 1.0f), pan, look->thick);
}

// Karts that go through a surface, in a race or in a replay of one.
internal void Slop_WatchKarts(float seconds)
{
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (!Slop_DriverAt(i, &p))
		{
			s_slopLiquid.seenY[i] = -1e9f;
			continue;
		}
		const float before = s_slopLiquid.seenY[i];
		s_slopLiquid.seenY[i] = p.y;
		if (fabsf(p.y - before) > 300.0f)
		{
			continue; // just put there
		}
		const struct SlopBasin *b = Slop_BasinAt(p, 320.0f);
		if (b == NULL)
		{
			continue;
		}
		const float down = before - p.y, line = b->level + 12.0f;
		if ((before > line) && (p.y <= line) && (down > 1.0f))
		{
			Slop_Splash(b->kind, p, b->level, Slop_Clamp(0.55f + down / 90.0f, 0.55f, 1.15f), Slop_V3(0.0f, 0.0f, 0.0f));
		}
		else if ((before < b->level - 20.0f) && (p.y >= b->level - 20.0f))
		{
			Slop_Splash(b->kind, p, b->level, 0.5f, Slop_V3(0.0f, 0.0f, 0.0f));
		}
		else if ((p.y < b->level - 24.0f) && (p.y > b->level - 260.0f))
		{
			// Its driver's last breath, or what the acid does to the paint.
			s_slopLiquid.sinceRing[i] += seconds;
			if (s_slopLiquid.sinceRing[i] > 0.085f)
			{
				s_slopLiquid.sinceRing[i] = 0.0f;
				const float a = 6.2831853f * Slop_LiquidChance(), out = 62.0f * Slop_LiquidChance();
				Slop_NewDrop(SLOP_DROP_BUBBLE, b->kind, Slop_V3(p.x + cosf(a) * out, b->level, p.z + sinf(a) * out), 12.0f + 18.0f * Slop_LiquidChance(), 0.42f,
				             b->level);
			}
		}
	}
}

#define SLOP_BUBBLE_REACH 2700.0f

// Bubbles come up where somebody looks.
internal void Slop_RaiseBubbles(float seconds)
{
	const struct GameTracker *gGT = GAME_TRACKER;
	if (s_slopLiquid.basins == 0)
	{
		return;
	}
	for (s32 view = 0; view < gGT->numPlyrCurrGame; view++)
	{
		const struct PushBuffer *pb = &gGT->pushBuffer[view];
		for (s32 tries = 0; tries < 6; tries++)
		{
			const struct SlopBasin *b = &s_slopLiquid.basin[(s32)(Slop_LiquidChance() * (float)s_slopLiquid.basins) % s_slopLiquid.basins];
			const struct SlopV3 p = {Slop_Lerp(b->x0, b->x1, Slop_LiquidChance()), b->level, Slop_Lerp(b->z0, b->z1, Slop_LiquidChance())};
			const float size = SLOP_MAX((b->x1 - b->x0) * (b->z1 - b->z0), 1.0f);
			const float much = s_slopLiquidLook[b->kind].bubbles * seconds * size / (900.0f * 900.0f) / (float)gGT->numPlyrCurrGame;
			const float roll = Slop_LiquidChance();
			const struct SlopV3 off = Slop_Sub(p, Slop_V3((float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z));
			if ((roll > much * 2.0f) || (Slop_Dot(off, off) > SLOP_BUBBLE_REACH * SLOP_BUBBLE_REACH) || (Slop_BasinAt(p, 1.0f) != b))
			{
				continue;
			}
			Slop_NewDrop(SLOP_DROP_BUBBLE, b->kind, p, 20.0f + 34.0f * Slop_LiquidChance(), 0.9f + 0.5f * Slop_LiquidChance(), b->level);
		}
	}
}

internal void Slop_MoveDrops(float seconds)
{
	for (s32 i = 0; i < SLOP_MAX_DROPS; i++)
	{
		struct SlopDrop *d = &s_slopLiquid.drop[i];
		if (d->what == SLOP_DROP_NONE)
		{
			continue;
		}
		const float before = d->age;
		d->age += seconds;
		if ((d->what == SLOP_DROP_DROP) || (d->what == SLOP_DROP_PUFF))
		{
			d->speed.y -= ((d->what == SLOP_DROP_DROP) ? 1750.0f : 520.0f) * seconds;
			d->pos = Slop_Add(d->pos, Slop_Mul(d->speed, seconds));
		}
		if ((d->age > d->life) || ((d->what == SLOP_DROP_DROP) && (d->speed.y < 0.0f) && (d->pos.y < d->level)))
		{
			const struct SlopDrop was = *d;
			d->what = SLOP_DROP_NONE;
			if ((was.what == SLOP_DROP_BUBBLE) && (was.size > 24.0f) && (before <= was.life))
			{
				Slop_Drops(4, was.kind, was.pos, was.level, 0.34f, Slop_V3(0.0f, 0.0f, 0.0f));
				Slop_NewDrop(SLOP_DROP_RING, was.kind, Slop_Add(was.pos, Slop_V3(0.0f, 2.0f, 0.0f)), was.size * 1.7f, 0.5f, was.level);
			}
			else if ((was.what == SLOP_DROP_DROP) && (was.size > 12.0f))
			{
				Slop_NewDrop(SLOP_DROP_RING, was.kind, Slop_V3(was.pos.x, was.level + 2.0f, was.pos.z), was.size * 1.6f, 0.4f, was.level);
			}
		}
	}
}

void SlopCup_StirLiquids(float ms)
{
	const float seconds = ms * 0.001f;
	s_slopLiquid.seconds = fmodf(s_slopLiquid.seconds + seconds, 36000.0f);
	SlopCup_MoveTextures(s_slopLiquid.seconds);
	Slop_RollLiquids();
	if (seconds > 0.0f)
	{
		Slop_MoveDrops(seconds);
		Slop_WatchKarts(seconds);
		Slop_RaiseBubbles(seconds);
	}
}

// Nobody has fallen in yet.
void SlopCup_StillLiquids(void)
{
	memset(s_slopLiquid.drop, 0, sizeof(s_slopLiquid.drop));
	memset(s_slopLiquid.sink, 0, sizeof(s_slopLiquid.sink));
	for (s32 i = 0; i < 8; i++)
	{
		s_slopLiquid.seenY[i] = -1e9f;
	}
	SlopCup_StirLiquids(0.0f);
}

// ------------------------------------------------------------------ in the picture

internal void Slop_DrawDrop(struct PushBuffer *pb, struct PrimMem *primMem, const struct SlopV3 *corner, s32 tile, struct SlopRgb color, s32 nearer)
{
	const struct SlopV3 eye = {(float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z};
	struct SlopSeen seen[4];
	for (s32 k = 0; k < 4; k++)
	{
		seen[k] = SlopCup_Project(Slop_Sub(corner[k], eye));
		if (!seen[k].ok)
		{
			return;
		}
	}
	if (Slop_AllOutside(seen, 4, pb))
	{
		return;
	}
	const struct TextureLayout *layout = SlopCup_DropPicture(tile);
	POLY_FT4 *poly = (POLY_FT4 *)primMem->cursor;
	CtrGpu_WriteColorCode(&poly->r0, 0x2c000000u | (u32)Slop_ToColor(color.r) | ((u32)Slop_ToColor(color.g) << 8) | ((u32)Slop_ToColor(color.b) << 16));
	CtrGpu_WritePackedXY(&poly->x0, seen[0].xy);
	CtrGpu_WritePackedXY(&poly->x1, seen[1].xy);
	CtrGpu_WritePackedXY(&poly->x2, seen[2].xy);
	CtrGpu_WritePackedXY(&poly->x3, seen[3].xy);
	poly->u0 = layout->u0;
	poly->v0 = layout->v0;
	poly->u1 = layout->u1;
	poly->v1 = layout->v1;
	poly->u2 = layout->u2;
	poly->v2 = layout->v2;
	poly->u3 = layout->u3;
	poly->v3 = layout->v3;
	poly->clut = layout->clut;
	poly->tpage = layout->tpage;
	const s32 deep = (SLOP_MAX(SLOP_MAX(seen[0].z, seen[1].z), SLOP_MAX(seen[2].z, seen[3].z)) >> 6) - nearer;
	CtrGpu_LinkPacket24(&pb->ptrOT[SLOP_MIN(SLOP_MAX(deep, 1), 1020)], &poly->tag, poly, 0x09000000);
	primMem->cursor = poly + 1;
}

void SlopCup_DrawLiquids(struct PushBuffer *pb, struct PrimMem *primMem)
{
	const s16 *m = &pb->matrix_ViewProj.m[0][0];
	const struct SlopV3 right = Slop_Unit(Slop_V3((float)m[0], (float)m[1], (float)m[2])), down = Slop_Unit(Slop_V3((float)m[3], (float)m[4], (float)m[5])),
	                    ahead = Slop_Unit(Slop_V3((float)m[6], (float)m[7], (float)m[8]));
	const struct SlopV3 eye = {(float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z};
	SlopCup_LoadCamera(pb);
	for (s32 i = 0; i < SLOP_MAX_DROPS; i++)
	{
		const struct SlopDrop *d = &s_slopLiquid.drop[i];
		if ((d->what == SLOP_DROP_NONE) || (d->age < 0.0f) || ((u8 *)primMem->cursor + 4096 > (u8 *)primMem->end))
		{
			continue;
		}
		const float far = Slop_Dot(Slop_Sub(d->pos, eye), ahead);
		if ((far < 60.0f) || (far > 5200.0f))
		{
			continue;
		}
		const struct SlopLiquidLook *look = &s_slopLiquidLook[d->kind];
		const float t = Slop_Clamp(d->age / d->life, 0.0f, 1.0f);
		struct SlopV3 corner[4], x = right, y = Slop_Mul(down, -1.0f), middle = d->pos;
		float wide = d->size, high = d->size;
		struct SlopRgb color = look->drop;
		s32 tile = SLOP_DROP_TILE_DROP, nearer = 3;
		if (d->what == SLOP_DROP_DROP)
		{
			high *= 1.0f + SLOP_MIN(fabsf(d->speed.y) / 700.0f, 0.9f);
		}
		else if (d->what == SLOP_DROP_BUBBLE)
		{
			// Swells up out of the surface, trembles, and is gone.
			const float grown = Slop_Smooth(t * 1.7f), burst = Slop_Step(0.90f, 1.0f, t);
			wide *= grown * (1.0f + 0.35f * burst + 0.05f * sinf(d->age * 38.0f));
			high *= 0.72f * grown * (1.0f + 0.25f * burst - 0.05f * sinf(d->age * 38.0f));
			middle.y += high * 0.62f;
			y = Slop_V3(0.0f, 1.0f, 0.0f);
			tile = SLOP_DROP_TILE_BUBBLE;
		}
		else if (d->what == SLOP_DROP_RING)
		{
			wide *= 0.30f + 0.95f * sqrtf(t);
			high = wide;
			x = Slop_V3(1.0f, 0.0f, 0.0f);
			y = Slop_V3(0.0f, 0.0f, 1.0f);
			color = look->froth;
			tile = (t < 0.45f) ? SLOP_DROP_TILE_RING : SLOP_DROP_TILE_RING_THIN;
			nearer = 5;
		}
		else
		{
			wide *= (0.55f + 0.75f * t) * Slop_Step(1.0f, 0.62f, t);
			high = wide * 1.15f;
			color = look->froth;
			tile = SLOP_DROP_TILE_PUFF;
		}
		if (wide < 1.0f)
		{
			continue;
		}
		x = Slop_Mul(x, wide);
		y = Slop_Mul(y, high);
		corner[0] = Slop_Add(Slop_Sub(middle, x), y);
		corner[1] = Slop_Add(Slop_Add(middle, x), y);
		corner[2] = Slop_Sub(Slop_Sub(middle, x), y);
		corner[3] = Slop_Sub(Slop_Add(middle, x), y);
		Slop_DrawDrop(pb, primMem, corner, tile, color, nearer);
	}
}

// ------------------------------------------------------------------ whoever falls in

// How high the surface next to a kart is, for where it is cut off.
s32 SlopCup_SplitAt(const struct Driver *d)
{
	const struct SlopV3 p = {(float)d->posCurr.x / 256.0f, (float)d->posCurr.y / 256.0f, (float)d->posCurr.z / 256.0f};
	const struct SlopBasin *b = SlopCup_Active() ? Slop_BasinAt(p, 400.0f) : NULL;
	return (b != NULL) ? (s32)b->level : 0;
}

// The mask is on its way. Is it wet down there?
void SlopCup_FellIn(struct Driver *d)
{
	struct SlopSink *s = &s_slopLiquid.sink[d->driverID & 7];
	s->on = false;
	if (!SlopCup_Active())
	{
		return;
	}
	const struct SlopV3 p = {(float)d->posCurr.x / 256.0f, (float)d->posCurr.y / 256.0f, (float)d->posCurr.z / 256.0f};
	const struct SlopBasin *b = Slop_BasinAt(p, 110.0f);
	if (b == NULL)
	{
		return;
	}
	const float still = 1.0f - 0.5f * s_slopLiquidLook[b->kind].thick;
	*s = (struct SlopSink){.on = true, .kind = b->kind, .level = b->level, .x = p.x, .y = p.y, .z = p.z};
	s->vx = (float)d->xSpeed / 256.0f * 0.7f * still;
	s->vz = (float)d->zSpeed / 256.0f * 0.7f * still;
	s->vy = Slop_Clamp((float)d->ySpeed / 256.0f, -72.0f, -26.0f) * (1.0f - 0.45f * s_slopLiquidLook[b->kind].thick);
	// It doesn't hang in the air first, and nothing squashes it.
	d->KartStates.MaskGrab.boolStillFalling = false;
	d->KartStates.MaskGrab.AngleAxis_NormalVec.x = d->AxisAngle2_normalVec.x;
	d->KartStates.MaskGrab.AngleAxis_NormalVec.y = d->AxisAngle2_normalVec.y;
	d->KartStates.MaskGrab.AngleAxis_NormalVec.z = d->AxisAngle2_normalVec.z;
}

// Down, slower and slower, until the mask has it.
void SlopCup_Sink(struct Driver *d)
{
	struct SlopSink *s = &s_slopLiquid.sink[d->driverID & 7];
	if (!s->on || !SlopCup_Active())
	{
		return;
	}
	const struct SlopLiquidLook *look = &s_slopLiquidLook[s->kind];
	const float frames = Slop_Clamp((float)GAME_TRACKER->elapsedTimeMS / 32.0f, 0.0f, 3.0f);
	const float keeps = powf(Slop_Lerp(0.80f, 0.62f, look->thick), frames);
	if (!d->KartStates.MaskGrab.boolLiftingPlayer)
	{
		s->vx *= keeps;
		s->vz *= keeps;
		s->vy = s->vy * keeps + ((s->level - look->floats) - s->y) * Slop_Lerp(0.030f, 0.012f, look->thick) * frames;
		s->x += s->vx * frames;
		s->z += s->vz * frames;
		s->y += s->vy * frames;
		d->posCurr.x = d->posPrev.x = (s32)(s->x * 256.0f);
		d->posCurr.y = d->posPrev.y = (s32)(s->y * 256.0f);
		d->posCurr.z = d->posPrev.z = (s32)(s->z * 256.0f);
	}
	d->xSpeed = d->velocity.x = 0;
	d->ySpeed = d->velocity.y = 0;
	d->zSpeed = d->velocity.z = 0;
	d->speed = 0;
	d->speedApprox = 0;
	d->instSelf->flags |= SPLIT_LINE;
	d->instSelf->vertSplit = (s16)s->level;
}

#endif
