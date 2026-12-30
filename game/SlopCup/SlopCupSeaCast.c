#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 4: who works at Olga's Plumbing, and who only looks in. As
// everywhere, each has one simple habit:
//
//   Olga      sits outside the dome and keeps an eye on whoever leads.
//   her arms  come up out of the pool in the dome. Two of them have a wrench, and slam
//             it down across the road beside the pool, one after the other.
//   puffers   hang in the glass tunnel. They swell when somebody comes near, and
//             whoever runs into one lets the air out of it.
//   wheels    off her valves roll from side to side in the pipe.
//   crabs     cross the machine cave with a torch in one claw.
//   eels      in their tanks let off steam: over one half of the road, then the other.
//   and out in the sea an anglerfish hopes for a hole in the glass.

#if defined(CTR_NATIVE)

// ------------------------------------------------------------------ the cast

enum SlopSeaRole
{
	SLOP_ROLE_OLGA,
	SLOP_ROLE_ARM,
	SLOP_ROLE_WHEEL,
	SLOP_ROLE_PUFFER,
	SLOP_ROLE_CRAB,
	SLOP_ROLE_ANGLER,
	SLOP_ROLE_JELLY,
	SLOP_ROLE_SCHOOL,
	SLOP_ROLE_EELS,
	SLOP_ROLE_HERMIT,
	SLOP_ROLE_PUMP,
};

global_variable const struct SlopActor s_slopSeaCast[] = {
    {.role = SLOP_ROLE_OLGA, .node = 13.5f, .landmark = true},
    {.role = SLOP_ROLE_ARM, .node = SLOP_POOL_NODE + SLOP_ARM_A_NODE, .side = -1.0f, .phase = 0.0f},
    {.role = SLOP_ROLE_ARM, .node = SLOP_POOL_NODE + SLOP_ARM_B_NODE, .side = 1.0f, .phase = 0.5f},
    {.role = SLOP_ROLE_WHEEL, .node = 43.10f, .phase = 0.0f},
    {.role = SLOP_ROLE_WHEEL, .node = 46.80f, .phase = 0.55f},
    {.role = SLOP_ROLE_WHEEL, .node = 50.40f, .phase = 0.2f},
    {.role = SLOP_ROLE_PUFFER, .node = 15.40f, .phase = 0.0f},
    {.role = SLOP_ROLE_PUFFER, .node = 16.55f, .phase = 0.5f},
    {.role = SLOP_ROLE_CRAB, .node = 34.10f, .phase = 0.0f},
    {.role = SLOP_ROLE_CRAB, .node = 35.40f, .phase = 0.5f},
    {.role = SLOP_ROLE_EELS, .node = SLOP_EELS_A_NODE, .phase = 0.0f},
    {.role = SLOP_ROLE_EELS, .node = SLOP_EELS_B_NODE, .phase = 0.4f},
    {.role = SLOP_ROLE_ANGLER, .node = 13.70f, .side = 1.0f},
    {.role = SLOP_ROLE_ANGLER, .node = 16.10f, .side = 1.0f},
    {.role = SLOP_ROLE_ANGLER, .node = 53.70f, .side = -1.0f},
    {.role = SLOP_ROLE_JELLY, .node = 9.80f, .side = -1.0f, .phase = 0.1f},
    {.role = SLOP_ROLE_JELLY, .node = 16.90f, .side = -1.0f, .phase = 0.4f},
    {.role = SLOP_ROLE_JELLY, .node = 17.30f, .side = 1.0f, .phase = 0.7f},
    {.role = SLOP_ROLE_JELLY, .node = 40.60f, .side = 1.0f, .phase = 0.2f},
    {.role = SLOP_ROLE_JELLY, .node = 52.20f, .side = 1.0f, .phase = 0.9f},
    {.role = SLOP_ROLE_JELLY, .node = 54.80f, .side = -1.0f, .phase = 0.6f},
    {.role = SLOP_ROLE_SCHOOL, .node = 11.20f, .side = 1.0f, .phase = 0.0f},
    {.role = SLOP_ROLE_SCHOOL, .node = 17.60f, .side = -1.0f, .phase = 0.3f},
    {.role = SLOP_ROLE_SCHOOL, .node = 54.20f, .side = 1.0f, .phase = 0.6f},
    {.role = SLOP_ROLE_HERMIT, .node = 1.90f, .side = -1.0f, .phase = 0.0f},
    {.role = SLOP_ROLE_HERMIT, .node = 59.20f, .side = 1.0f, .phase = 0.5f},
    {.role = SLOP_ROLE_PUMP, .node = 20.82f, .side = 1.0f, .phase = 0.0f},
    {.role = SLOP_ROLE_PUMP, .node = 23.46f, .side = 1.0f, .phase = 0.35f},
    {.role = SLOP_ROLE_PUMP, .node = 27.86f, .side = -1.0f, .phase = 0.7f},
};

global_variable const struct SlopSitter s_slopSeaSitters[] = {
    {"olga", Slop_ShapeOlga, SLOP_OLGA_FRAMES, false, SLOP_ROLE_OLGA, {0.92f, 1.0f, 1.0f}},
    {"arm", Slop_ShapeArm, SLOP_GRAB_FRAMES, false, SLOP_ROLE_ARM, {1.0f, 1.0f, 1.0f}},
    {"wheel", Slop_ShapeWheel, 1, false, SLOP_ROLE_WHEEL, {1.0f, 1.0f, 1.0f}},
    {"puffer", Slop_ShapePuffer, SLOP_PUFFER_FRAMES, false, SLOP_ROLE_PUFFER, {1.0f, 1.0f, 1.0f}},
    {"crab", Slop_ShapeCrab, SLOP_CRAB_FRAMES, true, SLOP_ROLE_CRAB, {1.0f, 1.0f, 1.0f}},
    {"angler", Slop_ShapeAngler, SLOP_ANGLER_FRAMES, false, SLOP_ROLE_ANGLER, {0.90f, 1.0f, 1.0f}},
    {"jelly", Slop_ShapeJelly, SLOP_JELLY_FRAMES, false, SLOP_ROLE_JELLY, {1.0f, 1.0f, 1.0f}},
    {"school", Slop_ShapeSchool, 1, false, SLOP_ROLE_SCHOOL, {1.0f, 1.0f, 1.0f}},
    {"eels", Slop_ShapeSpark, SLOP_SPARK_FRAMES, false, SLOP_ROLE_EELS, {1.0f, 1.0f, 1.0f}},
    {"hermit", Slop_ShapeHermit, SLOP_HERMIT_FRAMES, true, SLOP_ROLE_HERMIT, {1.0f, 1.0f, 1.0f}},
    {"pump", Slop_ShapePump, 1, false, SLOP_ROLE_PUMP, {1.0f, 1.0f, 1.0f}},
};

// How far the next kart is from there, and whether there is one.
internal float Slop_NextKart(struct SlopV3 at)
{
	float best = 1e9f;
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			best = SLOP_MIN(best, Slop_Length(Slop_Sub(p, at)));
		}
	}
	return best;
}

// ------------------------------------------------------------------ Olga

#define SLOP_OLGA_SIZE 3.4f

internal void Slop_PlayOlga(struct SlopActor *a, float ms)
{
	struct SlopV3 p;
	a->pos = Slop_V3(SLOP_OLGA_X, SLOP_OLGA_Y - 10.0f, SLOP_OLGA_Z);
	a->size = SLOP_OLGA_SIZE;
	// Whoever is far off can wait.
	if (!Slop_LeaderAt(&p) || (hypotf(p.x - a->pos.x, p.z - a->pos.z) > 7600.0f))
	{
		p = SlopCup_SpotAt(SLOP_POOL_NODE, 0.0f).pos;
	}
	a->yaw = Slop_TurnTo(a->yaw, atan2f(p.x - a->pos.x, p.z - a->pos.z), 0.0011f * ms);
	const float blink = fmodf(s_slopStage.clock, 3900.0f);
	const b32 shut = (blink < 150.0f) || ((blink > 320.0f) && (blink < 440.0f) && (fmodf(s_slopStage.clock, 11700.0f) < 3900.0f));
	a->inst->animFrame = (u16)(shut ? (SLOP_OLGA_FRAMES - 1) : ((s32)(s_slopStage.clock / 230.0f) % (SLOP_OLGA_FRAMES - 1)));
	Slop_SetStage(a, 0.0f, 0.0f);
}

// ------------------------------------------------------------------ her arms

#define SLOP_ARM_EVERY 5200.0f
#define SLOP_ARM_WARNS 620.0f // it rears back that long
#define SLOP_ARM_FALLS 130.0f
#define SLOP_ARM_LIES  900.0f
#define SLOP_ARM_RISES 260.0f

internal void Slop_PlayArm(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 out = Slop_Mul(home.right, a->side);
	const float at = fmodf(s_slopStage.clock + a->phase * SLOP_ARM_EVERY, SLOP_ARM_EVERY) -
	                 (SLOP_ARM_EVERY - SLOP_ARM_WARNS - SLOP_ARM_FALLS - SLOP_ARM_LIES - SLOP_ARM_RISES);
	const float falls = at - SLOP_ARM_WARNS, lies = falls - SLOP_ARM_FALLS, rises = lies - SLOP_ARM_LIES;
	s32 frame = (s32)(s_slopStage.clock / 130.0f + a->phase * 5.0f) % SLOP_ARM_SWAYS;
	if (rises >= 0.0f)
	{
		frame = 13;
	}
	else if (lies >= 0.0f)
	{
		frame = 12;
	}
	else if (falls >= 0.0f)
	{
		frame = (falls < 0.5f * SLOP_ARM_FALLS) ? 10 : 11;
	}
	else if (at >= 0.0f)
	{
		frame = (at < 160.0f) ? 8 : 9;
	}
	a->pos = Slop_ArmFoot(a->node, a->side);
	a->size = 1.0f;
	a->yaw = atan2f(out.x, out.z);
	a->inst->animFrame = (u16)frame;
	Slop_SetStage(a, 0.0f, 0.0f);
	const b32 down = (lies >= 0.0f) && (rises < 0.0f);
	if (down && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SLAM, a->inst);
	}
	a->state = down ? 1 : 0;
	for (s32 i = 0; i < 8; i++)
	{
		b32 touching = false;
		for (s32 k = 0; down && (k < 9) && !touching; k++)
		{
			const float along = 180.0f + 100.0f * (float)k;
			struct SlopV3 bit = Slop_Add(a->pos, Slop_Mul(out, along));
			bit.y += 40.0f;
			touching = Slop_KartTouches(i, bit, (k == 8) ? 62.0f : (60.0f - 3.0f * (float)k), 80.0f, 56.0f);
		}
		if (Slop_Bump(a, i, touching, 1))
		{
			Slop_Sound(SLOP_SOUND_BONK, a->inst);
		}
	}
	(void)ms;
}

// ------------------------------------------------------------------ loose wheels

#define SLOP_WHEEL_SIZE  0.92f
#define SLOP_WHEEL_SWING 5200.0f // there and back

internal void Slop_PlayWheel(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float round = SLOP_WHEEL_ROUND * SLOP_WHEEL_SIZE, turn = 6.2831853f * (s_slopStage.clock / SLOP_WHEEL_SWING + a->phase);
	const float x = 0.80f * home.half * sinf(turn), step = 24.0f;
	const struct SlopV3 low = Slop_Across(a->node, x), left = Slop_Across(a->node, x - step), right = Slop_Across(a->node, x + step);
	const struct SlopV3 along = Slop_Unit(Slop_Sub(right, left)), up = Slop_Unit(Slop_Cross(along, Slop_Mul(home.forward, -1.0f)));
	a->pos = Slop_Add(low, Slop_Mul((up.y < 0.0f) ? Slop_Mul(up, -1.0f) : up, round + 4.0f));
	const struct SlopV3 back = Slop_Mul(Slop_Flatten(home.forward), -1.0f);
	a->yaw = atan2f(back.x, back.z);
	a->size = SLOP_WHEEL_SIZE;
	Slop_SetStage(a, 0.0f, fmodf(x / round, 6.2831853f));
	for (s32 i = 0; i < 8; i++)
	{
		if (Slop_Bump(a, i, Slop_KartTouches(i, a->pos, round * 0.80f, round + 70.0f, round * 0.9f), 1))
		{
			Slop_Sound(SLOP_SOUND_BONK, a->inst);
		}
	}
	(void)ms;
}

// ------------------------------------------------------------------ pufferfish

#define SLOP_PUFFER_NEAR 1500.0f

internal void Slop_PlayPuffer(struct SlopActor *a, float ms)
{
	if (a->aloft)
	{
		// All over the place, and smaller all the time.
		a->clock += ms;
		a->away = a->clock > SLOP_FLIGHT_TIME;
		if (!a->away)
		{
			const float t = a->clock * 0.001f, spin = 9.0f * t;
			const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
			const struct SlopV3 way = Slop_Flatten(home.forward);
			a->pos = Slop_Add(a->pos, Slop_Mul(Slop_Add(Slop_Mul(home.right, sinf(spin) * 1.5f),
			                                            Slop_Add(Slop_Mul(way, 1.1f), Slop_V3(0.0f, 0.30f + 0.8f * cosf(1.7f * spin), 0.0f))),
			                                   ms));
			a->yaw += 0.013f * ms;
			a->inst->animFrame = (u16)((t < 0.35f) ? 5 : ((t < 0.8f) ? 4 : ((s32)(a->clock / 60.0f) % SLOP_PUFFER_SWIMS)));
			a->size = Slop_Clamp((SLOP_FLIGHT_TIME - a->clock) / 400.0f, 0.02f, 1.0f);
			Slop_SetStage(a, sinf(spin) * 0.8f, spin);
		}
		else if (a->clock > SLOP_FLIGHT_REST)
		{
			a->aloft = a->away = false;
			a->hitNow = 0;
			a->clock = 0.0f;
		}
		return;
	}
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float swim = s_slopStage.clock * 0.00062f + a->phase * 6.2831853f;
	const struct SlopV3 road = Slop_Across(a->node, 0.52f * home.half * sinf(swim));
	// clock: how long it has been upset.
	const b32 upset = Slop_NextKart(road) < SLOP_PUFFER_NEAR;
	a->clock = Slop_Clamp(a->clock + (upset ? ms : (-0.4f * ms)), 0.0f, 480.0f);
	const s32 step = (s32)(a->clock / 480.0f * 4.99f);
	a->inst->animFrame = (u16)((step == 0) ? ((s32)(s_slopStage.clock / 110.0f) % SLOP_PUFFER_SWIMS) : (SLOP_PUFFER_SWIMS + step - 1 + ((step == 4) ? 1 : 0)));
	const float round = Slop_Lerp(SLOP_PUFFER_SMALL, SLOP_PUFFER_BIG, Slop_PufferSize(a->inst->animFrame));
	a->pos = Slop_Add(road, Slop_V3(0.0f, SLOP_MAX(round * 1.02f, 105.0f) + 12.0f * sinf(swim * 5.0f), 0.0f));
	const struct SlopV3 back = Slop_Mul(Slop_Flatten(home.forward), -1.0f);
	a->yaw = atan2f(back.x, back.z) + 0.5f * cosf(swim);
	a->size = 1.0f;
	Slop_SetStage(a, 0.0f, 0.06f * sinf(swim * 3.0f));
	for (s32 i = 0; (i < 8) && !a->aloft; i++)
	{
		if (Slop_Bump(a, i, Slop_KartTouches(i, a->pos, round * 0.82f, round + 90.0f, round * 0.8f), 1))
		{
			a->aloft = true;
			a->clock = 0.0f;
			Slop_Sound(SLOP_SOUND_SNAP, a->inst);
		}
	}
}

// ------------------------------------------------------------------ crabs

#define SLOP_CRAB_SIZE  1.10f
#define SLOP_CRAB_SPEED 0.34f

internal void Slop_PlayCrab(struct SlopActor *a, float ms)
{
	if (a->aloft)
	{
		Slop_PlayFlight(a, SLOP_CRAB_SIZE, ms);
		return;
	}
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float reach = home.half - 120.0f, trip = 2.0f * reach / SLOP_CRAB_SPEED, rest = 700.0f, whole = 2.0f * (trip + rest);
	const float at = fmodf(s_slopStage.clock + a->phase * whole, whole);
	const b32 back = at >= trip + rest;
	const float way = SLOP_MIN(back ? (at - trip - rest) : at, trip) * SLOP_CRAB_SPEED - reach;
	const b32 walks = (back ? (at - trip - rest) : at) < trip;
	a->pos = Slop_Across(a->node, back ? -way : way);
	const struct SlopV3 face = Slop_Mul(Slop_Flatten(home.forward), -1.0f);
	a->yaw = atan2f(face.x, face.z);
	a->size = SLOP_CRAB_SIZE;
	const s32 frame = (s32)(s_slopStage.clock / 62.0f) % SLOP_CRAB_FRAMES;
	a->inst->animFrame = (u16)(walks ? (back ? (SLOP_CRAB_FRAMES - 1 - frame) : frame) : 0);
	Slop_SetStage(a, -asinf(Slop_Clamp(-home.forward.y, -0.5f, 0.5f)), 0.0f);
	for (s32 i = 0; i < 8; i++)
	{
		if (Slop_Bump(a, i, Slop_KartTouches(i, a->pos, 88.0f * SLOP_CRAB_SIZE, 80.0f, 110.0f), 1) && !a->aloft)
		{
			Slop_SendOff(a, i);
		}
	}
}

// ------------------------------------------------------------------ eels

#define SLOP_EELS_EVERY 4400.0f // left half, nothing, right half, nothing
#define SLOP_EELS_WARN  520.0f
#define SLOP_EELS_BURN  880.0f
#define SLOP_EELS_HIGH  88.0f

internal void Slop_PlayEels(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float half = 0.5f * SLOP_EELS_EVERY, at = fmodf(s_slopStage.clock + a->phase * SLOP_EELS_EVERY, SLOP_EELS_EVERY);
	const float side = (at < half) ? -1.0f : 1.0f, t = fmodf(at, half);
	const b32 warns = t < SLOP_EELS_WARN, burns = !warns && (t < SLOP_EELS_WARN + SLOP_EELS_BURN);
	const float wide = home.half + SLOP_TANK_OUT - 60.0f;
	// From the tank to the stud in the middle of the road.
	a->pos = Slop_Add(Slop_Across(a->node, side * 0.5f * wide), Slop_V3(0.0f, SLOP_EELS_HIGH, 0.0f));
	a->yaw = atan2f(-home.forward.x, -home.forward.z);
	a->size = wide / 1000.0f;
	a->inst->animFrame = (u16)((s32)(s_slopStage.clock / 45.0f) % SLOP_SPARK_FRAMES);
	a->away = !burns && !(warns && (fmodf(t, 130.0f) < 45.0f));
	Slop_SetStage(a, 0.0f, 0.0f);
	const b32 thin = warns;
	a->inst->scale.y = a->inst->scale.z = Slop_ToS16((thin ? 0.35f : 1.0f) * 4096.0f);
	if (burns && (a->state == 0) && (Slop_NextKart(a->pos) < 3200.0f))
	{
		Slop_Sound(SLOP_SOUND_SNAP, a->inst);
	}
	a->state = burns ? 1 : 0;
	for (s32 i = 0; i < 8; i++)
	{
		b32 touching = false;
		for (s32 k = 0; burns && (k < 9) && !touching; k++)
		{
			const struct SlopV3 bit = Slop_Across(a->node, side * home.half * (0.06f + 0.115f * (float)k));
			touching = Slop_KartTouches(i, bit, 46.0f, 60.0f, SLOP_EELS_HIGH + 30.0f);
		}
		if (Slop_Bump(a, i, touching, 1))
		{
			Slop_Sound(SLOP_SOUND_SNAP, a->inst);
		}
	}
	(void)ms;
}

// ------------------------------------------------------------------ outside

// Back in the dark with only its lamp to be seen, until somebody passes by.
internal void Slop_PlayAngler(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 out = Slop_Mul(home.right, a->side), glass = Slop_Add(home.pos, Slop_Add(Slop_Mul(out, home.half), Slop_V3(0.0f, 330.0f, 0.0f)));
	const b32 comes = Slop_NextKart(glass) < 1900.0f;
	a->clock = Slop_Clamp(a->clock + (comes ? ms : (-0.35f * ms)), 0.0f, 900.0f);
	const float t = a->clock / 900.0f, close = Slop_Ease(t), sway = sinf(s_slopStage.clock * 0.0011f + a->node);
	a->size = 2.3f;
	a->pos = Slop_Add(glass, Slop_Mul(out, Slop_Lerp(1500.0f, 480.0f, close)));
	a->pos.y += 60.0f * sway + 160.0f * (1.0f - close);
	a->yaw = atan2f(-out.x, -out.z) + 0.25f * sway * (1.0f - close);
	// It tries its best.
	const float bite = (t >= 1.0f) ? (0.55f + 0.45f * sinf(s_slopStage.clock * 0.012f)) : Slop_Step(0.35f, 0.95f, t);
	a->inst->animFrame = (u16)Slop_Clamp(bite * (float)(SLOP_ANGLER_FRAMES - 1) + 0.5f, 0.0f, (float)(SLOP_ANGLER_FRAMES - 1));
	Slop_SetStage(a, 0.10f * sway, 0.0f);
}

internal void Slop_PlayDrifter(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 out = Slop_Mul(home.right, a->side), way = Slop_Flatten(home.forward);
	const float turn = s_slopStage.clock * 0.00042f + a->phase * 6.2831853f;
	if (a->role == SLOP_ROLE_JELLY)
	{
		a->size = 1.9f + 0.7f * a->phase;
		a->pos = Slop_Add(home.pos, Slop_Add(Slop_Mul(out, home.half + 620.0f + 120.0f * sinf(turn)), Slop_Mul(way, 160.0f * cosf(turn * 0.7f))));
		a->pos.y += 520.0f + 260.0f * sinf(turn * 1.3f);
		a->yaw = turn;
		a->inst->animFrame = (u16)((s32)(s_slopStage.clock / 170.0f + a->phase * 8.0f) % SLOP_JELLY_FRAMES);
		Slop_SetStage(a, 0.08f * sinf(turn * 2.0f), 0.08f * cosf(turn * 1.6f));
		return;
	}
	// Round and round, keeping together.
	const float round = turn * 1.6f;
	a->size = 1.25f;
	a->pos = Slop_Add(home.pos, Slop_Add(Slop_Mul(out, home.half + 980.0f + 460.0f * cosf(round)), Slop_Mul(way, 620.0f * sinf(round))));
	a->pos.y += 620.0f + 120.0f * sinf(round * 2.0f);
	const struct SlopV3 swims = Slop_Add(Slop_Mul(out, -460.0f * sinf(round)), Slop_Mul(way, 620.0f * cosf(round)));
	a->yaw = atan2f(swims.x, swims.z) + 0.10f * sinf(s_slopStage.clock * 0.011f);
	Slop_SetStage(a, 0.0f, 0.0f);
	(void)ms;
}

// ------------------------------------------------------------------ indoors

internal void Slop_PlayHermit(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	a->pos = Slop_Beside(a->node, a->side, 70.0f, 26.0f);
	const struct SlopV3 look = Slop_Add(Slop_Mul(Slop_Flatten(home.forward), -0.8f), Slop_Mul(home.right, -a->side));
	a->yaw = atan2f(look.x, look.z);
	a->size = 1.15f;
	// Comes out, has a look, goes back in.
	const float t = fmodf(s_slopStage.clock + a->phase * 6000.0f, 6000.0f);
	a->inst->animFrame = (u16)((t < 2600.0f) ? ((s32)(t / 260.0f) & 1) + 1 : ((t < 2800.0f) ? 3 : 0));
	Slop_SetStage(a, 0.0f, 0.0f);
	(void)ms;
}

internal void Slop_PlayPump(struct SlopActor *a, float ms)
{
	const struct SlopV3 foot = Slop_PumpFoot(a->node, a->side);
	const float turn = s_slopStage.clock * 0.0031f + a->phase * 6.2831853f, out = 0.5f + 0.5f * sinf(turn);
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	a->pos = Slop_Add(foot, Slop_V3(0.0f, SLOP_PUMP_HIGH + 50.0f + 330.0f * out, 0.0f));
	a->yaw = atan2f(home.forward.x, home.forward.z);
	a->size = 1.0f;
	Slop_SetStage(a, 0.0f, 0.0f);
	(void)ms;
}

// ------------------------------------------------------------------ all of them

internal void Slop_SeaPlay(struct SlopActor *a, float ms)
{
	switch (a->role)
	{
	case SLOP_ROLE_OLGA:
		Slop_PlayOlga(a, ms);
		break;
	case SLOP_ROLE_ARM:
		Slop_PlayArm(a, ms);
		break;
	case SLOP_ROLE_WHEEL:
		Slop_PlayWheel(a, ms);
		break;
	case SLOP_ROLE_PUFFER:
		Slop_PlayPuffer(a, ms);
		break;
	case SLOP_ROLE_CRAB:
		Slop_PlayCrab(a, ms);
		break;
	case SLOP_ROLE_EELS:
		Slop_PlayEels(a, ms);
		break;
	case SLOP_ROLE_ANGLER:
		Slop_PlayAngler(a, ms);
		break;
	case SLOP_ROLE_HERMIT:
		Slop_PlayHermit(a, ms);
		break;
	case SLOP_ROLE_PUMP:
		Slop_PlayPump(a, ms);
		break;
	default:
		Slop_PlayDrifter(a, ms);
		break;
	}
}

internal void Slop_SeaDress(struct SlopActor *a)
{
	if (a->role == SLOP_ROLE_ARM)
	{
		// There is no road where the pool is; whoever sees the way past it sees the arm.
		a->leaf = Slop_LeafUnder(0, (s32)SlopCup_NodeToRow(a->node), Slop_OnRoad(a->node, 0.78f * a->side));
	}
}

internal void Slop_SeaTick(float ms)
{
	(void)ms;
}

internal float Slop_SeaStature(const struct SlopActor *a)
{
	return (a->role == SLOP_ROLE_OLGA) ? 900.0f : ((a->role == SLOP_ROLE_ANGLER) ? 260.0f : 0.0f);
}

#endif
