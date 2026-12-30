#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 4: who works at Olga's Plumbing, and who only looks in. As
// everywhere, each has one simple habit:
//
//   Olga      sits outside the dome and keeps an eye on whoever leads.
//   her arms  come up out of the pool in the dome, as high as its roof, and thrash about.
//             Two of them slam down across the road beside the pool, one after the other.
//   saws      hang in the pipes, in red rings, and go round and round.
//   crabs     cross the machine cave with a torch in one claw.
//   pumps     go up and down.

#if defined(CTR_NATIVE)

// ------------------------------------------------------------------ the cast

enum SlopSeaRole
{
	SLOP_ROLE_OLGA,
	SLOP_ROLE_ARM,
	SLOP_ROLE_SAW,
	SLOP_ROLE_CRAB,
	SLOP_ROLE_PUMP,
};

#define ARM(which, ahead, across, does) {.role = SLOP_ROLE_ARM, .job = does, .node = SLOP_POOL_NODE, .side = across, .phase = which},
#define SAW(at, way, later)             {.role = SLOP_ROLE_SAW, .node = at, .side = way, .phase = later},

global_variable const struct SlopActor s_slopSeaCast[] = {
    {.role = SLOP_ROLE_OLGA, .node = 13.5f, .landmark = true},
    SLOP_ARMS(ARM) SLOP_SAWS(SAW){.role = SLOP_ROLE_CRAB, .node = 33.70f, .phase = 0.0f},
    {.role = SLOP_ROLE_CRAB, .node = 36.55f, .phase = 0.5f},
    {.role = SLOP_ROLE_PUMP, .node = 20.60f, .side = 1.0f, .phase = 0.0f},
    {.role = SLOP_ROLE_PUMP, .node = 23.60f, .side = -1.0f, .phase = 0.35f},
    {.role = SLOP_ROLE_PUMP, .node = 35.55f, .side = 1.0f, .phase = 0.7f},
};

#undef SAW
#undef ARM

global_variable const struct SlopSitter s_slopSeaSitters[] = {
    {"olga", Slop_ShapeOlga, SLOP_OLGA_FRAMES, false, SLOP_ROLE_OLGA, {0.92f, 1.0f, 1.0f}},
    {"arm", Slop_ShapeArm, SLOP_THRASH_FRAMES, false, SLOP_ROLE_ARM, {1.0f, 1.0f, 1.0f}},
    {"saw", Slop_ShapeSaw, 1, false, SLOP_ROLE_SAW, {1.0f, 1.0f, 1.0f}},
    {"crab", Slop_ShapeCrab, SLOP_CRAB_FRAMES, true, SLOP_ROLE_CRAB, {1.0f, 1.0f, 1.0f}},
    {"pump", Slop_ShapePump, 1, false, SLOP_ROLE_PUMP, {1.0f, 1.0f, 1.0f}},
};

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

#define SLOP_ARM_ROUND     2700.0f // once through thrashing about
#define SLOP_ARM_FOR_REAR  800.0f
#define SLOP_ARM_FOR_FALL  170.0f
#define SLOP_ARM_FOR_LYING 900.0f
#define SLOP_ARM_FOR_RISE  570.0f
#define SLOP_ARM_EVERY     (SLOP_ARM_ROUND + SLOP_ARM_FOR_REAR + SLOP_ARM_FOR_FALL + SLOP_ARM_FOR_LYING + SLOP_ARM_FOR_RISE)

internal s32 Slop_FrameOf(float at, float whole, s32 frames)
{
	return SLOP_MIN((s32)(at / whole * (float)frames), frames - 1);
}

internal void Slop_PlayArm(struct SlopActor *a, float ms)
{
	const s32 which = (s32)a->phase;
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 out = Slop_Mul(Slop_Flatten(home.right), (a->side < 0.0f) ? -1.0f : 1.0f);
	const float clock = s_slopStage.clock, straight = atan2f(out.x, out.z);
	const b32 slams = a->job == SLOP_ARM_SLAMS;
	b32 down = false;
	s32 frame;
	if (slams)
	{
		// One after the other.
		float at = fmodf(clock + ((a->side < 0.0f) ? 0.0f : 0.5f * SLOP_ARM_EVERY), SLOP_ARM_EVERY);
		a->yaw = straight;
		if (at < SLOP_ARM_ROUND)
		{
			frame = Slop_FrameOf(at, SLOP_ARM_ROUND, SLOP_ARM_FLAILS);
			a->yaw += 0.55f * sinf(at / SLOP_ARM_ROUND * 3.1415927f) * sinf(at / SLOP_ARM_ROUND * 6.2831853f);
		}
		else if ((at -= SLOP_ARM_ROUND) < SLOP_ARM_FOR_REAR)
		{
			frame = SLOP_ARM_FLAILS + Slop_FrameOf(at, SLOP_ARM_FOR_REAR, SLOP_ARM_REARS);
		}
		else if ((at -= SLOP_ARM_FOR_REAR) < SLOP_ARM_FOR_FALL)
		{
			frame = SLOP_ARM_FLAILS + SLOP_ARM_REARS + Slop_FrameOf(at, SLOP_ARM_FOR_FALL, SLOP_ARM_FALLS);
		}
		else if ((at -= SLOP_ARM_FOR_FALL) < SLOP_ARM_FOR_LYING)
		{
			down = true;
			frame = SLOP_ARM_FLAILS + SLOP_ARM_REARS + SLOP_ARM_FALLS + Slop_FrameOf(at, SLOP_ARM_FOR_LYING, SLOP_ARM_LIES);
		}
		else
		{
			at -= SLOP_ARM_FOR_LYING;
			frame = SLOP_ARM_FLAILS + SLOP_ARM_REARS + SLOP_ARM_FALLS + SLOP_ARM_LIES + Slop_FrameOf(at, SLOP_ARM_FOR_RISE, SLOP_ARM_RISES);
		}
	}
	else
	{
		// Each at its own pace, and it turns as it goes.
		const float round = SLOP_ARM_ROUND * (1.0f + 0.13f * (float)which);
		frame = Slop_FrameOf(fmodf(clock + 700.0f * (float)which, round), round, SLOP_ARM_FLAILS);
		a->yaw = straight + 0.80f * sinf(clock * (0.00085f + 0.00013f * (float)which) + 1.9f * (float)which);
	}
	a->pos = Slop_ArmFoot(which);
	a->size = 1.0f;
	a->inst->animFrame = (u16)frame;
	Slop_SetStage(a, 0.0f, 0.0f);
	if (down && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SLAM, a->inst);
	}
	a->state = down ? 1 : 0;

	struct SlopV3 line[SLOP_ARM_ROWS];
	float fat[SLOP_ARM_ROWS];
	const struct SlopPose stands = Slop_Joint(Slop_Ground(), 0.0f, 0.0f, 0.0f, a->yaw * 57.29578f, 0.0f, 0.0f);
	b32 made = false;
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		b32 touching = false;
		if (Slop_DriverAt(i, &p) && (hypotf(p.x - a->pos.x, p.z - a->pos.z) < 1700.0f))
		{
			if (!made)
			{
				made = true;
				Slop_ArmLine(frame, line, fat);
				for (s32 k = 0; k < SLOP_ARM_ROWS; k++)
				{
					line[k] = Slop_Add(a->pos, Slop_Placed(&stands, line[k]));
				}
			}
			for (s32 k = 0; (k < SLOP_ARM_ROWS) && !touching; k++)
			{
				// As wide as it is at the kart's height.
				const float reach = 0.90f * fat[k], off = SLOP_MAX(fabsf(p.y + 30.0f - line[k].y) - 26.0f, 0.0f);
				touching = (off < reach) && Slop_KartTouches(i, Slop_V3(line[k].x, p.y, line[k].z), sqrtf(reach * reach - off * off), 1.0f, 1.0f);
			}
		}
		if (Slop_Bump(a, i, touching, 1))
		{
			Slop_Sound(SLOP_SOUND_BONK, a->inst);
		}
	}
	(void)ms;
}

// ------------------------------------------------------------------ the saws

#define SLOP_SAW_TURN 3900.0f // once round: a spoke comes past every third of it

internal void Slop_PlaySaw(struct SlopActor *a, float ms)
{
	const struct SlopSaw saw = Slop_SawAt(a->node);
	const struct SlopV3 f = saw.at.forward;
	const float round = a->side * 6.2831853f * fmodf(s_slopStage.clock / SLOP_SAW_TURN + a->phase, 1.0f), climbs = asinf(Slop_Clamp(f.y, -0.9f, 0.9f));
	a->pos = saw.hub;
	a->size = saw.reach / SLOP_SAW_REACH;
	a->yaw = atan2f(-f.x, -f.z);
	Slop_SetStage(a, climbs, round);
	// Where a kart is on the disc, and how far that is from the next spoke.
	const struct SlopPose disc = Slop_Joint(Slop_Ground(), 0.0f, 0.0f, 0.0f, a->yaw * 57.29578f, climbs * 57.29578f, round * 57.29578f);
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		b32 touching = false;
		if (Slop_DriverAt(i, &p))
		{
			const struct SlopV3 d = Slop_Add(Slop_Sub(p, a->pos), Slop_Mul(saw.up, 36.0f));
			const float x = Slop_Dot(d, disc.x), y = Slop_Dot(d, disc.y);
			for (s32 k = 0; (k < 3) && (fabsf(Slop_Dot(d, disc.z)) < SLOP_KART_LONG + 12.0f); k++)
			{
				const float turn = (float)k / 3.0f * 6.2831853f, along = x * sinf(turn) + y * cosf(turn), across = x * cosf(turn) - y * sinf(turn);
				touching = touching || ((along > 0.0f) && (along < saw.reach + 30.0f) && (fabsf(across) < 0.80f * SLOP_SAW_TEETH * a->size + 36.0f));
			}
		}
		if (Slop_Bump(a, i, touching, 1))
		{
			Slop_Sound(SLOP_SOUND_SLAM, a->inst);
		}
	}
	(void)ms;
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

// ------------------------------------------------------------------ pumps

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
	case SLOP_ROLE_SAW:
		Slop_PlaySaw(a, ms);
		break;
	case SLOP_ROLE_CRAB:
		Slop_PlayCrab(a, ms);
		break;
	default:
		Slop_PlayPump(a, ms);
		break;
	}
}

internal void Slop_SeaDress(struct SlopActor *a)
{
	if (a->role == SLOP_ROLE_ARM)
	{
		// There is no road where the pool is; whoever sees the way past it sees the arm.
		a->leaf = Slop_LeafUnder(0, (s32)SlopCup_NodeToRow(a->node), Slop_OnRoad(a->node, (a->side < 0.0f) ? -0.83f : 0.83f));
	}
}

internal void Slop_SeaTick(float ms)
{
	(void)ms;
}

internal float Slop_SeaStature(const struct SlopActor *a)
{
	return (a->role == SLOP_ROLE_OLGA) ? 900.0f : 0.0f;
}

#endif
