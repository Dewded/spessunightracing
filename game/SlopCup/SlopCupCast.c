#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: who lives on the first track. Each has one simple habit, so that
// everyone can learn them in a few laps:
//
//   Klonk       the factory's six-fingered press. Slams left, middle, right,
//               middle. Each slam also opens the back door in the yard.
//   Binjamin    a bin. Eats karts that hug his wall.
//   Derek       the goose. Shuts his beak on the landing every few seconds.
//   the Dangle  swings across his throat.
//   Gorp        keeps the swill. Shuffles from side to side with his ladle.
//   goslings    waddle round and round over the meadow road.

#if defined(CTR_NATIVE)

// Sounds every race has loaded.
#define SLOP_SOUND_BONK 0x3c // a crate
#define SLOP_SOUND_SNAP 0x3e // a crate landing
#define SLOP_SOUND_SLAM 0x3f // something heavier

// ------------------------------------------------------------------ the cast

enum SlopRole
{
	SLOP_ROLE_GOSLING,
	SLOP_ROLE_IDLER, // a gosling that watches
	SLOP_ROLE_BIN,
	SLOP_ROLE_GORP,
	SLOP_ROLE_KLONK,
	SLOP_ROLE_SHADE,
	SLOP_ROLE_DANGLE,
	SLOP_ROLE_BEAK,
	SLOP_ROLE_PISTON,
	SLOP_ROLE_JAW_LEFT,
	SLOP_ROLE_JAW_RIGHT,
	SLOP_ROLE_EYE_LEFT,
	SLOP_ROLE_EYE_RIGHT,
	SLOP_ROLES,
};

struct SlopActor
{
	u8 role;
	u8 state;
	b32 aloft;        // off somewhere else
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

#define SLOP_GOSLINGS 5
#define SLOP_HOP_TIME 1500.0f

global_variable struct SlopActor s_slopCast[] = {
    {.role = SLOP_ROLE_BEAK, .node = 17.05f},
    {.role = SLOP_ROLE_JAW_LEFT, .node = 16.77f},
    {.role = SLOP_ROLE_JAW_RIGHT, .node = 16.77f},
    {.role = SLOP_ROLE_EYE_LEFT, .node = 17.05f},
    {.role = SLOP_ROLE_EYE_RIGHT, .node = 17.05f},
    {.role = SLOP_ROLE_SHADE, .node = 5.62f},
    {.role = SLOP_ROLE_KLONK, .node = 5.62f},
    {.role = SLOP_ROLE_PISTON, .node = 5.62f},
    {.role = SLOP_ROLE_BIN, .node = 4.30f, .side = 0.93f, .turn = -0.6f},
    {.role = SLOP_ROLE_DANGLE, .node = 17.72f},
    {.role = SLOP_ROLE_GORP, .node = 22.98f},
    {.role = SLOP_ROLE_GOSLING, .node = 27.10f, .phase = 0.0f},
    {.role = SLOP_ROLE_GOSLING, .node = 27.10f, .phase = 1.0f},
    {.role = SLOP_ROLE_GOSLING, .node = 27.10f, .phase = 2.0f},
    {.role = SLOP_ROLE_GOSLING, .node = 27.10f, .phase = 3.0f},
    {.role = SLOP_ROLE_GOSLING, .node = 27.10f, .phase = 4.0f},
    {.role = SLOP_ROLE_IDLER, .node = 26.00f, .side = -1.0f, .turn = 0.9f, .phase = 0.3f},
    {.role = SLOP_ROLE_IDLER, .node = 28.30f, .side = -1.0f, .turn = 0.7f, .phase = 0.7f},
    {.role = SLOP_ROLE_IDLER, .node = 1.18f, .side = 1.0f, .turn = -0.9f, .phase = 0.1f},
    {.role = SLOP_ROLE_IDLER, .node = 1.26f, .side = 1.0f, .turn = -0.7f, .phase = 0.5f},
};

global_variable struct
{
	struct Model *model[SLOP_ROLES];
	float clock;     // milliseconds since the race loaded
	float doorOpen;  // milliseconds the back door stays open
	u32 luck;        // counts who slips through
	float door;      // how far up it is
	float shownDoor; // the same, but for replays
	b32 quiet;       // nobody gets hurt and nothing is heard (see SlopCupShow.c)
} s_slopStage;

struct SlopSitter
{
	const char *name;
	SlopShape shape;
	s32 frames;
	b32 stands; // on the ground, which keeps light from it
	u8 role;
	struct SlopRgb light;
};

global_variable const struct SlopSitter s_slopSitters[] = {
    {"gorp", Slop_ShapeGorp, SLOP_WALK_FRAMES, true, SLOP_ROLE_GORP, {0.98f, 0.94f, 0.82f}},
    {"klonk", Slop_ShapeKlonk, SLOP_HAND_FRAMES, false, SLOP_ROLE_KLONK, {0.95f, 0.86f, 0.80f}},
    {"binjamin", Slop_ShapeBin, SLOP_BIN_FRAMES, true, SLOP_ROLE_BIN, {0.95f, 0.92f, 0.95f}},
    {"beak", Slop_ShapeBeak, 1, false, SLOP_ROLE_BEAK, {1.0f, 1.0f, 1.0f}},
    {"gosling", Slop_ShapeGosling, SLOP_WALK_FRAMES, true, SLOP_ROLE_GOSLING, {1.0f, 1.0f, 1.0f}},
    {"dangle", Slop_ShapeDangle, SLOP_WALK_FRAMES, false, SLOP_ROLE_DANGLE, {0.95f, 0.85f, 0.85f}},
    {"jawleft", Slop_ShapeJawLeft, 1, false, SLOP_ROLE_JAW_LEFT, {0.95f, 0.95f, 0.95f}},
    {"jawright", Slop_ShapeJawRight, 1, false, SLOP_ROLE_JAW_RIGHT, {0.95f, 0.95f, 0.95f}},
    {"eyeleft", Slop_ShapeEyeLeft, SLOP_BLINK_FRAMES, false, SLOP_ROLE_EYE_LEFT, {1.0f, 1.0f, 1.0f}},
    {"eyeright", Slop_ShapeEyeRight, SLOP_BLINK_FRAMES, false, SLOP_ROLE_EYE_RIGHT, {1.0f, 1.0f, 1.0f}},
    {"piston", Slop_ShapePiston, 1, false, SLOP_ROLE_PISTON, {0.95f, 0.86f, 0.80f}},
    {"shade", Slop_ShapeShade, 1, false, SLOP_ROLE_SHADE, {1.0f, 1.0f, 1.0f}},
};

internal void Slop_SitterJob(void *context, s32 index)
{
	const struct SlopSitter *who = &s_slopSitters[index];
	Slop_DraftModel(&((struct SlopDraft *)context)[index], who->shape, who->frames, who->stands);
}

internal void Slop_BuildCast(void)
{
	struct SlopDraft draft[len(s_slopSitters)];
	memset(draft, 0, sizeof(draft));
	Platform_RunJobs(Slop_SitterJob, draft, (s32)len(s_slopSitters));
	for (s32 i = 0; i < (s32)len(s_slopSitters); i++)
	{
		s_slopStage.model[s_slopSitters[i].role] = Slop_WriteModel(s_slopSitters[i].name, &draft[i], s_slopSitters[i].light);
	}
	s_slopStage.model[SLOP_ROLE_IDLER] = s_slopStage.model[SLOP_ROLE_GOSLING];
}

// ------------------------------------------------------------------ helpers

// Puts it at its place, looking along yaw, with a nod and a lean (in radians).
internal void Slop_SetStage(struct SlopActor *a, float pitch, float roll)
{
	struct Instance *inst = a->inst;
	const struct SlopPose p = Slop_Joint(Slop_Ground(), 0.0f, 0.0f, 0.0f, a->yaw * 57.29578f, pitch * 57.29578f, roll * 57.29578f);
	const struct SlopV3 axis[3] = {p.x, p.y, p.z};
	for (s32 i = 0; i < 3; i++)
	{
		inst->matrix.m[0][i] = (s16)(axis[i].x * 4096.0f);
		inst->matrix.m[1][i] = (s16)(axis[i].y * 4096.0f);
		inst->matrix.m[2][i] = (s16)(axis[i].z * 4096.0f);
	}
	inst->matrix.t[0] = (s32)floorf(a->pos.x + 0.5f);
	inst->matrix.t[1] = (s32)floorf(a->pos.y + 0.5f);
	inst->matrix.t[2] = (s32)floorf(a->pos.z + 0.5f);
	inst->scale.x = inst->scale.y = inst->scale.z = Slop_ToS16(a->size * 4096.0f);
}

internal b32 Slop_DriverAt(s32 i, struct SlopV3 *pos)
{
	const struct Driver *d = GAME_TRACKER->drivers[i];
	if ((d == NULL) || (d->instSelf == NULL) || (d->instSelf->thread == NULL))
	{
		return false;
	}
	*pos = Slop_V3((float)d->posCurr.x / 256.0f, (float)d->posCurr.y / 256.0f, (float)d->posCurr.z / 256.0f);
	return true;
}

#define SLOP_KART_WIDE   52.0f // half of it, a little less than what is seen: grazing is fine
#define SLOP_KART_LONG   72.0f
#define SLOP_GRASS_REACH 190.0f // from a kart's middle: grass that near gives way

// Whether a kart touches something round: its outline, whichever way it is turned, not a ring around its middle.
internal b32 Slop_KartTouches(s32 i, struct SlopV3 middle, float radius, float below, float above)
{
	struct SlopV3 p;
	if (!Slop_DriverAt(i, &p) || (p.y - middle.y < -below) || (p.y - middle.y > above))
	{
		return false;
	}
	const MATRIX *m = &GAME_TRACKER->drivers[i]->instSelf->matrix;
	const struct SlopV3 ahead = Slop_Unit(Slop_V3((float)m->m[0][2], 0.0f, (float)m->m[2][2]));
	const struct SlopV3 d = Slop_Sub(middle, p);
	const float along = SLOP_MAX(fabsf(d.x * ahead.x + d.z * ahead.z) - SLOP_KART_LONG, 0.0f);
	const float across = SLOP_MAX(fabsf(d.x * ahead.z - d.z * ahead.x) - SLOP_KART_WIDE, 0.0f);
	return along * along + across * across < radius * radius;
}

// Hurts a driver once for each time they touch it. True when it was the first contact.
internal b32 Slop_Bump(struct SlopActor *a, s32 driver, b32 touching, s32 damage)
{
	if (s_slopStage.quiet)
	{
		return false;
	}
	const u32 bit = 1u << driver;
	const b32 fresh = touching && ((a->hitNow & bit) == 0);
	a->hitNow = touching ? (a->hitNow | bit) : (a->hitNow & ~bit);
	if (fresh)
	{
		struct Driver *d = GAME_TRACKER->drivers[driver];
		// The computer's karts don't look out, so every other time they are lucky.
		const b32 lucky = ((d->actionsFlagSet & ACTION_BOT) != 0) && (damage == 1) && ((++s_slopStage.luck & 1) != 0);
		if (!lucky)
		{
			RB_Hazard_HurtDriver(d, damage, 0, 0);
		}
	}
	return fresh;
}

internal void Slop_Sound(s32 sound, struct Instance *inst)
{
	if (!s_slopStage.quiet)
	{
		PlaySound3D((u32)sound, inst);
	}
}

internal float Slop_Ease(float f)
{
	f = Slop_Clamp(f, 0.0f, 1.0f);
	return f * f * (3.0f - 2.0f * f);
}

internal struct SlopV3 Slop_OnRoad(float node, float side)
{
	return SlopCup_Drape(node, side, 0.0f, 0.0f, 0.0f);
}

// ------------------------------------------------------------------ habits

// Round and round across the road: over on one side, back on the other.
internal void Slop_PlayGosling(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float span = home.half * 0.80f, bend = 130.0f, half = span * 2.0f + bend * 3.1415927f;
	if (!a->aloft)
	{
		float way = fmodf(s_slopStage.clock * 0.30f - a->phase * 225.0f + half * 8.0f, half * 2.0f);
		const b32 back = way >= half;
		way -= back ? half : 0.0f;
		float across, along, turn;
		if (way < span * 2.0f)
		{
			across = way - span;
			along = -bend;
			turn = 0.0f;
		}
		else
		{
			turn = (way - span * 2.0f) / bend;
			across = span + sinf(turn) * bend;
			along = -cosf(turn) * bend;
		}
		if (back)
		{
			across = -across;
			along = -along;
			turn += 3.1415927f;
		}
		a->pos = SlopCup_Drape(a->node, 0.0f, across, along, 0.0f);
		// Setting off to the right, then turning left, the way the road goes.
		a->yaw = atan2f(home.right.x, home.right.z) + turn;
		a->size = 0.92f - 0.04f * a->phase;
		a->inst->animFrame = (u16)((s32)(s_slopStage.clock * 0.0125f + a->phase * 3.0f) % SLOP_WALK_FRAMES);
		Slop_SetStage(a, 0.0f, 0.0f);
		for (s32 i = 0; i < 8; i++)
		{
			struct SlopV3 p;
			if (Slop_DriverAt(i, &p))
			{
				const struct SlopV3 d = Slop_Sub(p, a->pos);
				if (Slop_Bump(a, i, Slop_KartTouches(i, a->pos, 45.0f, 60.0f, 150.0f), 1) && !a->aloft)
				{
					// Off it goes. It will be fine.
					const struct SlopV3 away = Slop_Flatten(Slop_Mul(d, -1.0f));
					a->aloft = true;
					a->clock = 0.0f;
					a->speed = Slop_V3(away.x * 0.9f + home.forward.x * 0.5f, 2.3f, away.z * 0.9f + home.forward.z * 0.5f);
					Slop_Sound(SLOP_SOUND_BONK, a->inst);
				}
			}
		}
		return;
	}
	a->clock += ms;
	if (a->clock < SLOP_HOP_TIME * 1.6f)
	{
		a->pos = Slop_Add(a->pos, Slop_Mul(a->speed, ms));
		a->speed.y -= 0.0032f * ms;
		a->yaw += 0.004f * ms;
		a->inst->animFrame = (u16)((s32)(a->clock * 0.05f) % SLOP_WALK_FRAMES);
		a->size = Slop_Clamp((SLOP_HOP_TIME * 1.6f - a->clock) / 300.0f, 0.02f, 0.92f);
		Slop_SetStage(a, a->clock * 0.011f, 0.0f);
	}
	else if (a->clock > 6000.0f)
	{
		a->aloft = false;
		a->hitNow = 0;
	}
}

internal void Slop_PlayIdler(struct SlopActor *a)
{
	// Hops on the spot now and then.
	const float beat = fmodf(s_slopStage.clock * 0.001f + a->phase * 2.7f, 2.7f);
	const float hop = (beat < 0.45f) ? sinf(beat / 0.45f * 3.1415927f) : 0.0f;
	const struct SlopV3 ground = a->pos;
	a->pos.y += hop * 60.0f;
	a->inst->animFrame = (u16)((hop > 0.0f) ? ((s32)(beat * 40.0f) % SLOP_WALK_FRAMES) : 0);
	Slop_SetStage(a, 0.0f, 0.0f);
	a->pos = ground;
}

enum
{
	SLOP_BIN_WAIT,
	SLOP_BIN_LUNGE,
	SLOP_BIN_CHEW,
};

internal void Slop_PlayBin(struct SlopActor *a, float ms)
{
	const struct SlopV3 home = Slop_OnRoad(a->node, a->side);
	float nearest = 1e9f;
	struct SlopV3 meal = home;
	a->clock += ms;
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p) && (fabsf(p.y - home.y) < 260.0f))
		{
			const struct SlopV3 d = Slop_Sub(p, home);
			const float away = sqrtf(d.x * d.x + d.z * d.z);
			if (away < nearest)
			{
				nearest = away;
				meal = p;
			}
		}
	}
	float open = 0.0f, shake = 0.0f, lunge = 0.0f;
	if (a->state == SLOP_BIN_WAIT)
	{
		// Rattles when someone comes near: that is the warning.
		shake = (nearest < 1300.0f) ? 0.07f * sinf(s_slopStage.clock * 0.045f) : 0.012f * sinf(s_slopStage.clock * 0.003f);
		open = (nearest < 1300.0f) ? 0.30f + 0.12f * sinf(s_slopStage.clock * 0.03f) : 0.0f;
		if ((nearest < 360.0f) && (a->clock > 900.0f))
		{
			a->state = SLOP_BIN_LUNGE;
			a->clock = 0.0f;
			a->yaw = atan2f(meal.x - home.x, meal.z - home.z);
			Slop_Sound(SLOP_SOUND_SNAP, a->inst);
		}
	}
	else if (a->state == SLOP_BIN_LUNGE)
	{
		const float f = a->clock / 260.0f;
		open = (f < 0.55f) ? 1.0f : 1.0f - (f - 0.55f) / 0.45f;
		lunge = 130.0f * sinf(Slop_Clamp(f, 0.0f, 1.0f) * 1.5707963f);
		if (a->clock >= 260.0f)
		{
			a->state = SLOP_BIN_CHEW;
			a->clock = 0.0f;
			a->hitNow = 0;
		}
	}
	else
	{
		open = 0.16f + 0.14f * sinf(a->clock * 0.02f);
		lunge = 130.0f * (1.0f - Slop_Ease(a->clock / 500.0f));
		if (a->clock > 1500.0f)
		{
			a->state = SLOP_BIN_WAIT;
			a->clock = 0.0f;
		}
	}
	a->pos = Slop_Add(home, Slop_V3(sinf(a->yaw) * lunge, 0.0f, cosf(a->yaw) * lunge));
	a->inst->animFrame = (u16)(s32)(Slop_Clamp(open, 0.0f, 1.0f) * (SLOP_BIN_FRAMES - 1) + 0.5f);
	Slop_SetStage(a, (a->state == SLOP_BIN_LUNGE) ? -0.25f : 0.0f, shake);
	if (a->state == SLOP_BIN_LUNGE)
	{
		const struct SlopV3 mouth = Slop_Add(a->pos, Slop_V3(sinf(a->yaw) * 90.0f, 0.0f, cosf(a->yaw) * 90.0f));
		for (s32 i = 0; i < 8; i++)
		{
			struct SlopV3 p;
			if (Slop_DriverAt(i, &p))
			{
				Slop_Bump(a, i, Slop_KartTouches(i, mouth, 90.0f, 160.0f, 160.0f), 5);
			}
		}
	}
}

internal void Slop_PlayGorp(struct SlopActor *a)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	a->pos = Slop_OnRoad(a->node, 0.60f * sinf(s_slopStage.clock * 0.00105f));
	a->yaw = atan2f(-home.forward.x, -home.forward.z) + 0.55f * cosf(s_slopStage.clock * 0.00105f);
	a->inst->animFrame = (u16)((s32)(s_slopStage.clock * 0.009f) % SLOP_WALK_FRAMES);
	Slop_SetStage(a, 0.0f, 0.0f);
	// Him alone: his ladle and the rim of his belly don't count.
	const struct SlopV3 belly = Slop_Add(a->pos, Slop_V3(sinf(a->yaw) * 15.0f, 0.0f, cosf(a->yaw) * 15.0f));
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			if (Slop_Bump(a, i, Slop_KartTouches(i, belly, 85.0f, 80.0f, 260.0f), 1))
			{
				Slop_Sound(SLOP_SOUND_BONK, a->inst);
			}
		}
	}
}

#define SLOP_KLONK_PERIOD 4400.0f
#define SLOP_KLONK_SLIDE  1500.0f
#define SLOP_KLONK_WARN   2150.0f
#define SLOP_KLONK_DOWN   2290.0f
#define SLOP_KLONK_HOLD   2800.0f
#define SLOP_KLONK_HIGH   620.0f
#define SLOP_DOOR_TIME    2900.0f

// The press, its shadow on the floor (the actor before it) and what it hangs from
// (the one after it).
internal void Slop_PlayKlonk(struct SlopActor *a)
{
	local_persist const float aim[4] = {-0.52f, 0.0f, 0.52f, 0.0f};
	const s32 beat = (s32)(s_slopStage.clock / SLOP_KLONK_PERIOD);
	const float at = s_slopStage.clock - (float)beat * SLOP_KLONK_PERIOD;
	const float side = Slop_Lerp(aim[(beat + 3) % 4], aim[beat % 4], Slop_Ease(at / SLOP_KLONK_SLIDE));
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	struct SlopActor *shade = a - 1, *piston = a + 1;
	float high = SLOP_KLONK_HIGH, flat = 0.25f, shake = 0.0f;
	if (at >= SLOP_KLONK_HOLD)
	{
		high = SLOP_KLONK_HIGH * Slop_Ease((at - SLOP_KLONK_HOLD) / 1100.0f);
		flat = 1.0f - 0.75f * Slop_Ease((at - SLOP_KLONK_HOLD) / 900.0f);
	}
	else if (at >= SLOP_KLONK_DOWN)
	{
		high = 0.0f;
		flat = 1.0f;
	}
	else if (at >= SLOP_KLONK_WARN)
	{
		const float f = (at - SLOP_KLONK_WARN) / (SLOP_KLONK_DOWN - SLOP_KLONK_WARN);
		high = (SLOP_KLONK_HIGH + 60.0f) * (1.0f - f * f);
		flat = 1.0f;
	}
	else if (at >= SLOP_KLONK_SLIDE)
	{
		// Draws itself up and trembles before it comes down.
		high = SLOP_KLONK_HIGH + 60.0f * Slop_Ease((at - SLOP_KLONK_SLIDE) / 400.0f);
		shake = 0.035f * sinf(s_slopStage.clock * 0.06f);
		flat = 0.0f;
	}
	const struct SlopV3 floor = Slop_OnRoad(a->node, side);
	a->pos = Slop_Add(floor, Slop_V3(0.0f, high - 6.0f, 0.0f));
	a->yaw = atan2f(-home.forward.x, -home.forward.z);
	a->inst->animFrame = (u16)(s32)(flat * (SLOP_HAND_FRAMES - 1) + 0.5f);
	Slop_SetStage(a, 0.0f, shake);
	piston->pos = a->pos;
	piston->yaw = a->yaw;
	if (piston->inst != NULL)
	{
		Slop_SetStage(piston, 0.0f, shake);
	}

	shade->pos = floor;
	shade->yaw = a->yaw;
	shade->size = 1.25f - 0.75f * Slop_Clamp(high / SLOP_KLONK_HIGH, 0.0f, 1.0f);
	if (shade->inst != NULL)
	{
		Slop_SetStage(shade, 0.0f, 0.0f);
	}

	const b32 down = (at >= SLOP_KLONK_DOWN) && (at < SLOP_KLONK_HOLD);
	if (down && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SLAM, a->inst);
		s_slopStage.doorOpen = SLOP_DOOR_TIME;
	}
	a->state = down ? 1 : 0;
	const b32 falling = (at >= SLOP_KLONK_WARN) && (at < SLOP_KLONK_DOWN + 90.0f);
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			const struct SlopV3 d = Slop_Sub(p, floor);
			const float across = Slop_Dot(d, home.right), along = Slop_Dot(d, home.forward);
			const b32 under = (fabsf(across) < 205.0f) && (along > -240.0f) && (along < 130.0f) && (d.y > -60.0f);
			Slop_Bump(a, i, under && (falling ? (d.y < high + 70.0f) && (high < 260.0f) : (down && (d.y < 190.0f))), falling ? 3 : 1);
		}
	}
}

#define SLOP_DANGLE_LONG 1000.0f

internal void Slop_PlayDangle(struct SlopActor *a)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float swing = 0.56f * sinf(s_slopStage.clock * 0.0023f);
	a->pos = Slop_Add(Slop_OnRoad(a->node, 0.0f), Slop_V3(0.0f, 1165.0f, 0.0f));
	a->yaw = atan2f(-home.forward.x, -home.forward.z);
	a->inst->animFrame = (u16)((s32)(s_slopStage.clock * 0.008f) % SLOP_WALK_FRAMES);
	Slop_SetStage(a, 0.0f, swing);
	// Its own left is to the right of who drives towards it.
	const struct SlopV3 down = {-(float)a->inst->matrix.m[0][1] / 4096.0f, -(float)a->inst->matrix.m[1][1] / 4096.0f,
	                            -(float)a->inst->matrix.m[2][1] / 4096.0f};
	const struct SlopV3 bulb = Slop_Add(a->pos, Slop_Mul(down, 880.0f));
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			const struct SlopV3 d = Slop_Sub(Slop_Add(p, Slop_V3(0.0f, 40.0f, 0.0f)), bulb);
			if (Slop_Bump(a, i, (d.x * d.x + d.z * d.z < 195.0f * 195.0f) && (d.y > -290.0f) && (d.y < 260.0f), 1))
			{
				Slop_Sound(SLOP_SOUND_BONK, a->inst);
			}
		}
	}
}

#define SLOP_BEAK_PERIOD 6600.0f

internal void Slop_PlayBeak(struct SlopActor *a)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float at = fmodf(s_slopStage.clock, SLOP_BEAK_PERIOD);
	const float rest = 0.33f + 0.035f * sinf(s_slopStage.clock * 0.0016f), wide = 0.60f, shut = -0.10f;
	float open = rest;
	b32 biting = false;
	if (at > 6000.0f)
	{
		open = Slop_Lerp(shut, rest, Slop_Ease((at - 6000.0f) / 600.0f));
	}
	else if (at > 5560.0f)
	{
		open = shut;
	}
	else if (at > 5420.0f)
	{
		// Snap.
		const float f = (at - 5420.0f) / 140.0f;
		open = Slop_Lerp(wide, shut, f * f);
		biting = f > 0.5f;
	}
	else if (at > 4500.0f)
	{
		// He takes a deep breath first.
		open = Slop_Lerp(rest, wide, Slop_Ease((at - 4500.0f) / 700.0f));
	}
	const b32 closed = (at > 5560.0f) && (at < 6000.0f);
	if (closed && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SNAP, a->inst);
	}
	a->state = closed ? 1 : 0;
	a->pos = Slop_Add(home.pos, Slop_V3(0.0f, 420.0f, 0.0f));
	a->yaw = atan2f(-home.forward.x, -home.forward.z);
	a->pos = Slop_Add(a->pos, Slop_V3(sinf(a->yaw) * cosf(open) * SLOP_BEAK_MID, sinf(open) * SLOP_BEAK_MID, cosf(a->yaw) * cosf(open) * SLOP_BEAK_MID));
	Slop_SetStage(a, open, 0.0f);
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			// Only right under the front teeth, on the landing.
			const struct SlopV3 d = Slop_Sub(p, home.pos);
			const float across = Slop_Dot(d, home.right), out = -Slop_Dot(d, Slop_Flatten(home.forward));
			Slop_Bump(a, i, (biting || closed) && (fabsf(across) < 760.0f) && (out > 820.0f) && (out < 1120.0f) && (d.y < 420.0f) && (d.y > -160.0f), 3);
		}
	}
}

// Derek blinks, looks forward to his snack, and enjoys it.
internal void Slop_PlayEye(struct SlopActor *a)
{
	const float at = fmodf(s_slopStage.clock, SLOP_BEAK_PERIOD), blink = fmodf(s_slopStage.clock, 3700.0f);
	s32 frame = 1;
	if ((at > 4650.0f) && (at < 5480.0f))
	{
		frame = 0;
	}
	else if ((at > 5480.0f) && (at < 6150.0f))
	{
		frame = 2;
	}
	else if (blink < 240.0f)
	{
		frame = ((blink > 60.0f) && (blink < 170.0f)) ? 3 : 2;
	}
	a->inst->animFrame = (u16)frame;
}

// ------------------------------------------------------------------ the show

// Only drawn where its piece of road is in sight.
internal void Slop_ShowActor(const struct SlopActor *a)
{
	struct GameTracker *gGT = GAME_TRACKER;
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const u32 *bits = (const u32 *)gGT->cameraDC[i].visLeafSrc;
		b32 seen = true;
		if ((a->role != SLOP_ROLE_BEAK) && (a->role != SLOP_ROLE_EYE_LEFT) && (a->role != SLOP_ROLE_EYE_RIGHT) && (a->leaf >= 0) && (bits != NULL))
		{
			const s32 node = s_slopLevel.leafNode[a->leaf];
			seen = ((bits[node >> 5] << (node & 31)) & 0x80000000u) != 0;
		}
		INST_GETIDPP(a->inst)[i].pushBuffer = seen ? &gGT->pushBuffer[i] : NULL;
	}
}

// Tall grass sways, and gives way to karts.
internal void Slop_PlayGrass(float ms)
{
	struct SlopTrack *t = SlopCup_Track();
	const float quick = Slop_Clamp(ms * 0.016f, 0.0f, 1.0f), slow = Slop_Clamp(ms * 0.0035f, 0.0f, 1.0f);
	struct SlopV3 kart[8], ahead[8];
	s32 karts = 0;
	for (s32 i = 0; i < 8; i++)
	{
		if (Slop_DriverAt(i, &kart[karts]))
		{
			const MATRIX *m = &GAME_TRACKER->drivers[i]->instSelf->matrix;
			ahead[karts++] = Slop_Unit(Slop_V3((float)m->m[0][2], 0.0f, (float)m->m[2][2]));
		}
	}
	for (s32 i = 0; i < t->tuftCount; i++)
	{
		struct SlopTuft *tuft = &t->tuft[i];
		const float wind = s_slopStage.clock * 0.0017f + tuft->foot.x * 0.0031f + tuft->foot.z * 0.0023f;
		float want[2] = {9.0f * sinf(wind), 6.0f * cosf(wind * 0.83f)};
		b32 pushed = false;
		for (s32 k = 0; k < karts; k++)
		{
			const float dx = tuft->foot.x - kart[k].x, dz = tuft->foot.z - kart[k].z, d = hypotf(dx, dz);
			if ((d < SLOP_GRASS_REACH) && (fabsf(tuft->foot.y - kart[k].y) < 150.0f))
			{
				const float push = tuft->height * 0.95f * Slop_Clamp(1.6f * (1.0f - d / SLOP_GRASS_REACH), 0.0f, 1.0f);
				want[0] += push * (dx / SLOP_MAX(d, 1.0f) * 0.6f + ahead[k].x * 0.7f);
				want[1] += push * (dz / SLOP_MAX(d, 1.0f) * 0.6f + ahead[k].z * 0.7f);
				pushed = true;
			}
		}
		for (s32 c = 0; c < 2; c++)
		{
			tuft->bend[c] += (want[c] - tuft->bend[c]) * (pushed ? quick : slow);
		}
		SlopCup_BendTuft(tuft);
	}
}

internal void Slop_StageTick(struct Thread *t)
{
	const float ms = Slop_Clamp((float)GAME_TRACKER->elapsedTimeMS, 0.0f, 100.0f);
	(void)t;
	s_slopStage.clock += ms;
	for (s32 i = 0; i < (s32)len(s_slopCast); i++)
	{
		struct SlopActor *a = &s_slopCast[i];
		if (a->inst == NULL)
		{
			continue;
		}
		switch (a->role)
		{
		case SLOP_ROLE_GOSLING:
			Slop_PlayGosling(a, ms);
			break;
		case SLOP_ROLE_IDLER:
			Slop_PlayIdler(a);
			break;
		case SLOP_ROLE_BIN:
			Slop_PlayBin(a, ms);
			break;
		case SLOP_ROLE_GORP:
			Slop_PlayGorp(a);
			break;
		case SLOP_ROLE_KLONK:
			Slop_PlayKlonk(a);
			break;
		case SLOP_ROLE_DANGLE:
			Slop_PlayDangle(a);
			break;
		case SLOP_ROLE_BEAK:
			Slop_PlayBeak(a);
			break;
		case SLOP_ROLE_EYE_LEFT:
		case SLOP_ROLE_EYE_RIGHT:
			Slop_PlayEye(a);
			break;
		default:
			break;
		}
		Slop_ShowActor(a);
	}

	Slop_PlayGrass(ms);

	// The back door goes up when Klonk hits the floor, and slowly comes down.
	s_slopStage.doorOpen = SLOP_MAX(s_slopStage.doorOpen - ms, 0.0f);
	const float want = (s_slopStage.doorOpen > 0.0f) ? 1.0f : 0.0f;
	const float door = (want > s_slopStage.door) ? SLOP_MIN(s_slopStage.door + ms / 350.0f, 1.0f) : SLOP_MAX(s_slopStage.door - ms / 900.0f, 0.0f);
	if (door != s_slopStage.door)
	{
		s_slopStage.door = door;
		s_slopStage.shownDoor = door;
		SlopCup_MoveShutter(door);
	}
}

// For replays: the cast's models by number, how far the back door is open, and the
// door and the grass as a replay has them (open < 0: as in the race again).
s32 SlopCup_CastModelNumber(const struct Model *model)
{
	for (s32 i = 0; i < SLOP_ROLES; i++)
	{
		if ((model != NULL) && (s_slopStage.model[i] == model))
		{
			return i;
		}
	}
	return -1;
}

struct Model *SlopCup_CastModel(s32 number)
{
	return ((number >= 0) && (number < SLOP_ROLES)) ? s_slopStage.model[number] : NULL;
}

// Would one of the big ones stand in the picture, between a camera at `eye` and `seen`?
b32 SlopCup_CastBlocks(const float *eye, const float *seen)
{
	const struct SlopV3 a = Slop_V3(eye[0], eye[1], eye[2]);
	const struct SlopV3 way = Slop_Sub(Slop_V3(seen[0], seen[1], seen[2]), a);
	const float size = Slop_Dot(way, way);
	for (s32 i = 0; i < (s32)len(s_slopCast); i++)
	{
		const struct SlopActor *who = &s_slopCast[i];
		const float wide = (who->role == SLOP_ROLE_GORP) ? 430.0f : ((who->role == SLOP_ROLE_KLONK) ? 300.0f : ((who->role == SLOP_ROLE_BIN) ? 190.0f : 0.0f));
		if ((who->inst == NULL) || (wide == 0.0f) || (size < 1.0f))
		{
			continue;
		}
		// Whoever is right behind what is looked at may be seen with it.
		const struct SlopV3 to = Slop_Sub(Slop_Add(who->pos, Slop_V3(0.0f, wide * 0.4f, 0.0f)), a);
		const struct SlopV3 off = Slop_Sub(to, Slop_Mul(way, Slop_Clamp(Slop_Dot(to, way) / size, 0.0f, 0.7f)));
		if (Slop_Dot(off, off) < wide * wide)
		{
			return true;
		}
	}
	return false;
}

float SlopCup_ShutterAt(void)
{
	return s_slopStage.door;
}

void SlopCup_StageScenery(float open, float ms)
{
	const float want = (open < 0.0f) ? s_slopStage.door : open;
	if (want != s_slopStage.shownDoor)
	{
		s_slopStage.shownDoor = want;
		SlopCup_MoveShutter(want);
	}
	if (ms > 0.0f)
	{
		Slop_PlayGrass(Slop_Clamp(ms, 0.0f, 100.0f));
	}
}

// Everyone to their marks. tick: what their thread does each frame.
internal struct Thread *Slop_SetTheStage(void (*tick)(struct Thread *t))
{
	struct Thread *t = PROC_BirthWithObject(SIZE_RELATIVE_POOL_BUCKET(4, NONE, SMALL, STATIC), tick, "slopcup", 0);
	s_slopStage.clock = 0.0f;
	s_slopStage.doorOpen = 0.0f;
	s_slopStage.door = 0.0f;
	s_slopStage.shownDoor = 0.0f;
	s_slopStage.luck = 0;
	SlopCup_MoveShutter(0.0f);
	for (s32 i = 0; i < (s32)len(s_slopCast); i++)
	{
		struct SlopActor *a = &s_slopCast[i];
		const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
		a->state = 0;
		a->aloft = false;
		a->clock = 0.0f;
		a->hitNow = 0;
		a->size = 1.0f;
		a->inst = ((t != NULL) && (s_slopStage.model[a->role] != NULL)) ? INSTANCE_Birth3D(s_slopStage.model[a->role], "slopcup", t) : NULL;
		a->leaf = Slop_LeafUnder(0, (s32)SlopCup_NodeToRow(a->node), home.pos);
		a->yaw = atan2f(-home.forward.x, -home.forward.z) + a->turn;
		a->pos = Slop_OnRoad(a->node, Slop_Clamp(a->side, -1.0f, 1.0f));
		if (a->role == SLOP_ROLE_IDLER)
		{
			// Off the road, up on the verge.
			const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
			a->pos = SlopCup_Track()->pos[Slop_RowVertex(r, (s32)SlopCup_NodeToRow(a->node),
			                                             (a->side < 0.0f) ? (SLOP_SIDE_POINTS - 2) : (r->perRow - 1 - (SLOP_SIDE_POINTS - 2)))];
			a->size = 0.8f;
		}
		else if ((a->role == SLOP_ROLE_JAW_LEFT) || (a->role == SLOP_ROLE_JAW_RIGHT))
		{
			// On both sides of his lower lip.
			a->pos = Slop_Add(
			    home.pos, Slop_Add(Slop_Mul(home.right, ((a->role == SLOP_ROLE_JAW_LEFT) ? -1.0f : 1.0f) * (home.half + 74.0f)), Slop_V3(0.0f, 158.0f, 0.0f)));
		}
		else if ((a->role == SLOP_ROLE_EYE_LEFT) || (a->role == SLOP_ROLE_EYE_RIGHT))
		{
			// He faces the karts: his left is on their right.
			struct SlopV3 way;
			a->pos = SlopCup_DerekEye((a->role == SLOP_ROLE_EYE_LEFT) ? 1.0f : -1.0f, &way);
			a->yaw = atan2f(way.x, way.z);
		}
		if (a->inst != NULL)
		{
			// Sorted a little nearer than it is, so that the ground before its feet stays under them.
			const b32 eye = (a->role == SLOP_ROLE_EYE_LEFT) || (a->role == SLOP_ROLE_EYE_RIGHT);
			a->inst->depthBiasNormal = eye ? 0xf9 : ((a->role == SLOP_ROLE_KLONK) ? 0xfa : 0xfd);
			Slop_SetStage(a, 0.0f, 0.0f);
			Slop_ShowActor(a);
		}
	}
	// Threads own one thing at most; this one looks after many.
	if (t != NULL)
	{
		t->inst = NULL;
	}
	return t;
}

// Once the race's karts are about to be placed.
void SlopCup_RaceStart(void)
{
	if (SlopCup_Active())
	{
		s_slopStage.quiet = false;
		Slop_SetTheStage(Slop_StageTick);
	}
}

#endif
