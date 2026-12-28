#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 3: who lives around the shiny egg. As everywhere, each has one
// simple habit; here most of them also mind the weather. The eggplants look after
// the egg, and the snakes are after it:
//
//   runners     go round and round on the road past the nursery. When it rains some
//               of them come rolling down the road around the nest as well.
//   bearers     carry eggs across the road, there and back. In the rain they hurry.
//               Whoever runs into one has the egg on their head, and it goes off like a
//               TNT unless they hop it off.
//   the priest  polishes the egg.
//   the bard    plays to it, on a drum by the road.
//   small ones  cross the warm stones of the temple, back and forth. Not in the rain.
//   the big one lives in the bay. Two of its loops are far out, the third goes over
//               the gap in the bridge. Its head comes down on the left half of the
//               boards every few seconds.
//   and in the egg somebody has been asleep all this time.

#if defined(CTR_NATIVE)

// ------------------------------------------------------------------ the cast

enum SlopEggRole
{
	SLOP_ROLE_LOOP,
	SLOP_ROLE_SERPENT,
	SLOP_ROLE_VIPER,
	SLOP_ROLE_PLANT,
	SLOP_ROLE_PRIEST,
	SLOP_ROLE_BARD,
	SLOP_ROLE_BEARER,
	SLOP_ROLE_LEAF,
	SLOP_ROLE_CHICK,
	SLOP_ROLE_WORN_EGG,
};

enum SlopEggJob
{
	SLOP_EGG_JOB_NONE,
	SLOP_EGG_JOB_ROLL, // an eggplant that goes downhill in the rain
};

#define SLOP_JETTY       2 // which ribbon
#define SLOP_JETTY_GAP   0.4167f
#define SLOP_JETTY_BITE  0.72f

#define SLOP_JOG_FROM    4.98f
#define SLOP_JOG_TO      6.36f

#define SLOP_ROLL_FROM   31.30f
#define SLOP_ROLL_TO     36.25f

#define SLOP_BARD_NODE   1.62f
#define SLOP_PRIEST_NODE 32.35f

global_variable const struct SlopActor s_slopEggCast[] = {
    {.role = SLOP_ROLE_CHICK, .node = 33.0f, .landmark = true},
    {.role = SLOP_ROLE_LOOP, .node = 12.60f, .phase = 0.0f, .landmark = true},
    {.role = SLOP_ROLE_LOOP, .node = 13.10f, .phase = 1.0f, .landmark = true},
    {.role = SLOP_ROLE_LOOP, .node = 13.60f, .phase = 2.0f, .landmark = true},
    {.role = SLOP_ROLE_SERPENT, .node = 14.20f, .landmark = true},
    {.role = SLOP_ROLE_VIPER, .node = 11.55f, .phase = 0.0f},
    {.role = SLOP_ROLE_VIPER, .node = 41.75f, .phase = 0.35f},
    {.role = SLOP_ROLE_VIPER, .node = 42.60f, .phase = 0.70f},
    {.role = SLOP_ROLE_VIPER, .node = 44.95f, .phase = 0.15f},
    {.role = SLOP_ROLE_PLANT, .node = 5.60f, .phase = 0.0f},
    {.role = SLOP_ROLE_PLANT, .node = 5.60f, .phase = 0.3333f},
    {.role = SLOP_ROLE_PLANT, .node = 5.60f, .phase = 0.6667f},
    {.role = SLOP_ROLE_PLANT, .job = SLOP_EGG_JOB_ROLL, .node = 33.5f, .phase = 0.0f},
    {.role = SLOP_ROLE_PLANT, .job = SLOP_EGG_JOB_ROLL, .node = 33.5f, .phase = 0.3333f},
    {.role = SLOP_ROLE_PLANT, .job = SLOP_EGG_JOB_ROLL, .node = 33.5f, .phase = 0.6667f},
    {.role = SLOP_ROLE_PRIEST, .node = SLOP_PRIEST_NODE, .landmark = true},
    {.role = SLOP_ROLE_BARD, .node = SLOP_BARD_NODE},
    {.role = SLOP_ROLE_LEAF, .node = SLOP_PRIEST_NODE, .phase = 0.0f, .landmark = true},
    {.role = SLOP_ROLE_LEAF, .node = SLOP_BARD_NODE, .phase = 1.0f},
    {.role = SLOP_ROLE_BEARER, .node = 37.25f, .phase = 0.0f},
    {.role = SLOP_ROLE_BEARER, .node = 37.70f, .phase = 0.4f},
    {.role = SLOP_ROLE_BEARER, .node = 38.10f, .phase = 0.75f},
    {.role = SLOP_ROLE_BEARER, .node = 47.90f, .phase = 0.2f},
    {.role = SLOP_ROLE_BEARER, .node = 48.40f, .phase = 0.6f},
};

global_variable const struct SlopSitter s_slopEggSitters[] = {
    {"loop", Slop_ShapeLoop, SLOP_LOOP_FRAMES, false, SLOP_ROLE_LOOP, {0.98f, 1.0f, 0.98f}},
    {"bigsnake", Slop_ShapeSerpent, SLOP_SERPENT_FRAMES, false, SLOP_ROLE_SERPENT, {0.98f, 1.0f, 0.98f}},
    {"snake", Slop_ShapeViper, SLOP_VIPER_FRAMES, true, SLOP_ROLE_VIPER, {1.0f, 1.0f, 1.0f}},
    {"eggplant", Slop_ShapeEggplant, SLOP_PLANT_FRAMES, true, SLOP_ROLE_PLANT, {1.0f, 1.0f, 1.0f}},
    {"priest", Slop_ShapePriest, SLOP_PRIEST_FRAMES, true, SLOP_ROLE_PRIEST, {1.0f, 1.0f, 1.0f}},
    {"bard", Slop_ShapeBard, SLOP_BARD_FRAMES, true, SLOP_ROLE_BARD, {1.0f, 1.0f, 1.0f}},
    {"bearer", Slop_ShapeBearer, SLOP_BEARER_FRAMES + 1, true, SLOP_ROLE_BEARER, {1.0f, 1.0f, 1.0f}},
    {"leaf", Slop_ShapeLeaf, 1, false, SLOP_ROLE_LEAF, {1.0f, 1.0f, 1.0f}},
    {"chick", Slop_ShapeChick, SLOP_CHICK_FRAMES, false, SLOP_ROLE_CHICK, {1.0f, 1.0f, 1.0f}},
    {"worn egg", Slop_ShapeWornEgg, SLOP_WORN_EGG_FRAMES, false, SLOP_ROLE_WORN_EGG, {1.0f, 1.0f, 1.0f}},
};

// ------------------------------------------------------------------ helpers

internal b32 Slop_Wet(void)
{
	return SlopCup_Rain() > 0.5f;
}

// This far to the right of the road's middle, also beyond its edges.
internal struct SlopV3 Slop_Across(float node, float across)
{
	const struct SlopSpot home = SlopCup_SpotAt(node, 0.0f);
	const float on = Slop_Clamp(across, -home.half, home.half);
	return Slop_Add(SlopCup_Drape(node, 0.0f, on, 0.0f, 0.0f), Slop_Mul(home.right, across - on));
}

// The kart in front of all that somebody plays, or any at all.
internal b32 Slop_LeaderAt(struct SlopV3 *pos)
{
	s32 best = -1;
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		const struct Driver *d = GAME_TRACKER->drivers[i];
		if (Slop_DriverAt(i, &p) && ((d->actionsFlagSet & ACTION_BOT) == 0) && ((best < 0) || (d->driverRank < GAME_TRACKER->drivers[best]->driverRank)))
		{
			best = i;
			*pos = p;
		}
	}
	return best >= 0;
}

internal float Slop_TurnTo(float yaw, float want, float most)
{
	float off = fmodf(want - yaw, 6.2831853f);
	off += (off > 3.1415927f) ? -6.2831853f : ((off < -3.1415927f) ? 6.2831853f : 0.0f);
	return yaw + Slop_Clamp(off, -most, most);
}

// Whoever is small enough to be sent flying: away from the kart, spinning, and back
// at work a few seconds later.
internal void Slop_SendOff(struct SlopActor *a, s32 driver)
{
	struct SlopV3 p = a->pos;
	Slop_DriverAt(driver, &p);
	const struct SlopV3 away = Slop_Flatten(Slop_Sub(a->pos, p)), way = Slop_Flatten(SlopCup_SpotAt(a->node, 0.0f).forward);
	a->aloft = true;
	a->clock = 0.0f;
	a->speed = Slop_V3(away.x * 0.8f + way.x * 0.6f, 2.2f, away.z * 0.8f + way.z * 0.6f);
	Slop_Sound(SLOP_SOUND_BONK, a->inst);
}

#define SLOP_FLIGHT_TIME 2300.0f
#define SLOP_FLIGHT_REST 6000.0f

internal void Slop_PlayFlight(struct SlopActor *a, float size, float ms)
{
	a->clock += ms;
	a->away = a->clock > SLOP_FLIGHT_TIME;
	if (!a->away)
	{
		a->pos = Slop_Add(a->pos, Slop_Mul(a->speed, ms));
		a->speed.y -= 0.0032f * ms;
		a->yaw += 0.004f * ms;
		a->size = size * Slop_Clamp((SLOP_FLIGHT_TIME - a->clock) / 300.0f, 0.02f, 1.0f);
		Slop_SetStage(a, a->clock * 0.011f, 0.0f);
	}
	else if (a->clock > SLOP_FLIGHT_REST)
	{
		a->aloft = false;
		a->away = false;
		a->hitNow = 0;
		a->clock = 0.0f;
		a->state = 0;
	}
}

// ------------------------------------------------------------------ small snakes

#define SLOP_VIPER_SIZE  1.35f
#define SLOP_VIPER_SPEED 0.42f   // units in a millisecond
#define SLOP_VIPER_REST  1700.0f // in its hole
#define SLOP_VIPER_FRONT 330.0f  // from its middle to its nose
#define SLOP_VIPER_BACK  420.0f  // and to the tip of its tail

internal void Slop_PlayViper(struct SlopActor *a, float ms)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float hole = home.half + SLOP_BURROW_OUT;
	const float reach = hole + SLOP_VIPER_BACK, trip = reach * 2.0f / SLOP_VIPER_SPEED;
	if (s_slopStage.clock <= ms)
	{
		a->clock = a->phase * (trip + SLOP_VIPER_REST);
	}
	a->clock += ms;
	if (a->clock >= trip + SLOP_VIPER_REST)
	{
		// It stays where it is dry. Once on its way it goes on.
		a->clock = Slop_Wet() ? trip : 0.0f;
		a->state ^= Slop_Wet() ? 0 : 1;
	}
	a->away = a->clock >= trip;
	if (a->away)
	{
		a->hitNow = 0;
		return;
	}
	// Only as long as what is out of its holes.
	const float way = ((a->state & 1) != 0) ? -1.0f : 1.0f, middle = a->clock * SLOP_VIPER_SPEED - reach;
	const float tail = SLOP_MAX(middle - SLOP_VIPER_BACK, -hole), nose = SLOP_MIN(middle + SLOP_VIPER_FRONT, hole);
	const float part = (nose - tail) / (SLOP_VIPER_FRONT + SLOP_VIPER_BACK);
	if (part < 0.04f)
	{
		a->away = true;
		a->hitNow = 0;
		return;
	}
	a->pos = Slop_Across(a->node, way * (tail + SLOP_VIPER_BACK * part));
	a->yaw = atan2f(way * home.right.x, way * home.right.z);
	a->size = SLOP_VIPER_SIZE;
	const float cycle = 240.0f * SLOP_VIPER_SIZE / SLOP_VIPER_SPEED, turn = fmodf(a->clock / cycle, 1.0f);
	a->inst->animFrame = (u16)((s32)(turn * SLOP_VIPER_FRAMES) % SLOP_VIPER_FRAMES);
	// Flat on the stones, uphill or down.
	Slop_SetStage(a, 0.0f, asinf(Slop_Clamp(home.forward.y, -0.5f, 0.5f)) * way);
	a->inst->scale.z = Slop_ToS16(a->size * part * 4096.0f);
	const struct SlopV3 along = Slop_Mul(home.right, way), aside = Slop_Mul(Slop_Flatten(home.forward), -way);
	for (s32 i = 0; i < 8; i++)
	{
		b32 touching = false;
		for (s32 k = 0; (k < 6) && !touching; k++)
		{
			const float z = -230.0f + 80.0f * (float)k + ((k == 5) ? 30.0f : 0.0f), x = sinf(z * 0.0262f - turn * 6.2831853f) * 50.0f;
			const struct SlopV3 bit = Slop_Add(a->pos, Slop_Mul(Slop_Add(Slop_Mul(along, z * part), Slop_Mul(aside, x)), a->size));
			touching = Slop_KartTouches(i, bit, 27.0f * a->size, 80.0f, 50.0f * a->size);
		}
		if (Slop_Bump(a, i, touching, 1))
		{
			Slop_Sound(SLOP_SOUND_BONK, a->inst);
		}
	}
}

// ------------------------------------------------------------------ eggplants

#define SLOP_PLANT_SIZE 1.12f

// Down one side of the road and up the other.
internal void Slop_PlayJogger(struct SlopActor *a, float ms)
{
	if (a->aloft)
	{
		Slop_PlayFlight(a, SLOP_PLANT_SIZE, ms);
		return;
	}
	const float from = Slop_AlongOf(SLOP_JOG_FROM), to = Slop_AlongOf(SLOP_JOG_TO), bend = SlopCup_SpotAt(a->node, 0.0f).half * 0.44f;
	const float straight = to - from, half = straight + bend * 3.1415927f;
	float way = fmodf(s_slopStage.clock * 0.34f + a->phase * half * 2.0f, half * 2.0f);
	const b32 back = way >= half;
	way -= back ? half : 0.0f;
	float along = way, across = -bend, turn = 0.0f;
	if (way > straight)
	{
		turn = (way - straight) / bend;
		along = straight + sinf(turn) * bend;
		across = -cosf(turn) * bend;
	}
	along = back ? (straight - along) : along;
	across = back ? -across : across;
	const float node = Slop_NodeAlong(from + along);
	const struct SlopV3 ahead = Slop_Flatten(SlopCup_SpotAt(node, 0.0f).forward);
	a->pos = Slop_Across(node, across);
	// Towards the karts on their left, which is on the right for whoever comes.
	a->yaw = atan2f(ahead.x, ahead.z) - turn + (back ? 3.1415927f : 0.0f);
	a->size = SLOP_PLANT_SIZE;
	a->inst->animFrame = (u16)((s32)(s_slopStage.clock / 62.0f + a->phase * 21.0f) % (SLOP_PLANT_FRAMES - 1));
	Slop_SetStage(a, 0.0f, 0.0f);
	for (s32 i = 0; i < 8; i++)
	{
		if (Slop_Bump(a, i, Slop_KartTouches(i, a->pos, 74.0f, 80.0f, 200.0f), 1) && !a->aloft)
		{
			Slop_SendOff(a, i);
		}
	}
}

#define SLOP_ROLL_TIME  9400.0f
#define SLOP_ROLL_EVERY 11200.0f
#define SLOP_ROLL_ROUND 92.0f

// Feet in, and down the hill.
internal void Slop_PlayRoller(struct SlopActor *a, float ms)
{
	if (a->aloft)
	{
		Slop_PlayFlight(a, SLOP_PLANT_SIZE, ms);
		return;
	}
	const float at = fmodf(s_slopStage.clock + a->phase * SLOP_ROLL_EVERY, SLOP_ROLL_EVERY);
	// They only set off while it rains, each when its turn comes.
	if (at <= ms)
	{
		a->state = (Slop_Wet() && (s_slopStage.clock > ms)) ? 1 : 0;
	}
	a->away = (a->state == 0) || (at > SLOP_ROLL_TIME);
	if (a->away)
	{
		a->hitNow = 0;
		return;
	}
	const float t = at / SLOP_ROLL_TIME, from = Slop_AlongOf(SLOP_ROLL_FROM), to = Slop_AlongOf(SLOP_ROLL_TO);
	const float node = Slop_NodeAlong(Slop_Lerp(from, to, SLOP_MIN(t / 0.95f, 1.0f)));
	const struct SlopSpot home = SlopCup_SpotAt(node, 0.0f);
	const float in = 1.0f - Slop_Smooth(t / 0.07f), out = Slop_Clamp((t - 0.95f) / 0.05f, 0.0f, 1.0f);
	// Out of the nest, from one side to the other, and off into the bay.
	const float side = Slop_Lerp(0.62f * cosf(t * 13.0f + a->phase * 5.0f), 1.0f, in * in),
	            across = (side * (1.0f - out) + out * 1.0f) * home.half + 520.0f * in * in + 900.0f * out;
	struct SlopV3 low = Slop_Across(node, across);
	low.y += 330.0f * in * in + 60.0f * fabsf(sinf(at * 0.0046f)) + 420.0f * out * (1.0f - out) * 2.0f - 460.0f * out * out;
	const float rolled = Slop_Lerp(from, to, t) / (SLOP_ROLL_ROUND * SLOP_PLANT_SIZE), heavy = SLOP_ROLL_ROUND * SLOP_PLANT_SIZE;
	const struct SlopV3 ahead = Slop_Flatten(home.forward);
	a->yaw = atan2f(ahead.x, ahead.z);
	a->size = SLOP_PLANT_SIZE * Slop_Clamp((1.0f - out) * 6.0f, 0.02f, 1.0f);
	a->inst->animFrame = SLOP_PLANT_FRAMES - 1;
	// Round its own middle, which is one radius up.
	const struct SlopV3 middle = Slop_Add(low, Slop_V3(0.0f, heavy, 0.0f)),
	                    up = Slop_Add(Slop_V3(0.0f, cosf(rolled) * heavy, 0.0f), Slop_Mul(ahead, sinf(rolled) * heavy));
	a->pos = Slop_Sub(middle, up);
	Slop_SetStage(a, -fmodf(rolled, 6.2831853f), 0.0f);
	const struct SlopV3 bottom = a->pos;
	for (s32 i = 0; i < 8; i++)
	{
		if (Slop_Bump(a, i, Slop_KartTouches(i, low, 84.0f, 80.0f, 170.0f), 1) && !a->aloft)
		{
			a->pos = low;
			Slop_SendOff(a, i);
		}
	}
	a->pos = a->aloft ? a->pos : bottom;
}

// ------------------------------------------------------------------ in the bay

#define SLOP_BITE_PERIOD 5600.0f
#define SLOP_BITE_WARN   2700.0f
#define SLOP_BITE_DOWN   3420.0f
#define SLOP_BITE_LAND   3620.0f
#define SLOP_BITE_LEAVE  4350.0f

internal const struct SlopRow *Slop_JettyRow(float part)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[SLOP_JETTY];
	return &r->row[(s32)(part * (float)(r->rows - 1) + 0.5f)];
}

internal void Slop_PlaySerpent(struct SlopActor *a, float ms)
{
	const struct SlopRow *row = Slop_JettyRow(SLOP_JETTY_BITE);
	const struct SlopV3 right = Slop_Flatten(row->right), ahead = Slop_Flatten(row->forward);
	const float at = fmodf(s_slopStage.clock, SLOP_BITE_PERIOD), before = at - ms;
	const float rear = Slop_Ease((at - SLOP_BITE_WARN) / 520.0f) * (1.0f - Slop_Ease((at - SLOP_BITE_DOWN) / 90.0f));
	const float down = Slop_Clamp((at - SLOP_BITE_DOWN) / (SLOP_BITE_LAND - SLOP_BITE_DOWN), 0.0f, 1.0f),
	            bite = down * down * (1.0f - Slop_Ease((at - SLOP_BITE_LEAVE) / 900.0f));
	const float idle = 1.0f - SLOP_MAX(rear, bite), sway = sinf(s_slopStage.clock * 0.0013f) * idle;
	a->pos = Slop_Add(row->center, Slop_Mul(right, -(row->half + 410.0f) - 70.0f * rear + 190.0f * bite));
	a->pos.y = SLOP_WATER_Y + 40.0f + 26.0f * sinf(s_slopStage.clock * 0.0021f) * idle + 110.0f * rear - 330.0f * bite;
	// Looks at who comes, until it has made up its mind.
	const float facing = atan2f(right.x - ahead.x * 0.35f, right.z - ahead.z * 0.35f);
	a->yaw = facing + 0.30f * sway;
	const float gape = Slop_Clamp(rear + ((at > SLOP_BITE_DOWN) ? (1.0f - Slop_Ease((at - SLOP_BITE_LAND) / 60.0f)) * down : 0.0f), 0.0f, 1.0f);
	a->inst->animFrame = (u16)((s32)(gape * (SLOP_SERPENT_FRAMES - 1) + 0.5f));
	Slop_SetStage(a, 0.16f * rear - 0.06f * bite, 0.05f * sway);
	if ((at >= SLOP_BITE_LAND) && (before < SLOP_BITE_LAND))
	{
		Slop_Sound(SLOP_SOUND_SLAM, a->inst);
	}
	const b32 low = (at > SLOP_BITE_DOWN + 90.0f) && (at < SLOP_BITE_LEAVE + 250.0f);
	for (s32 i = 0; i < 8; i++)
	{
		b32 touching = false;
		for (s32 k = 0; k < 3; k++)
		{
			// Neck, cheeks and nose.
			const struct SlopV3 bit = Slop_Add(row->center, Slop_Mul(right, -(row->half + 220.0f) + 150.0f * (float)k + 180.0f * bite));
			touching = touching || (low && Slop_KartTouches(i, bit, 122.0f, 120.0f, 230.0f));
		}
		Slop_Bump(a, i, touching, 1);
	}
}

internal void Slop_PlayLoop(struct SlopActor *a)
{
	const struct SlopRow *row = Slop_JettyRow(SLOP_JETTY_GAP);
	const struct SlopV3 right = Slop_Flatten(row->right), ahead = Slop_Flatten(row->forward);
	const float k = a->phase, slow = s_slopStage.clock * 0.0011f - k * 1.1f;
	// One over the gap, and two on the way out into the bay.
	a->pos = Slop_Add(row->center, Slop_Add(Slop_Mul(right, -1720.0f * k), Slop_Mul(ahead, -240.0f * k * k)));
	a->pos.y = SLOP_WATER_Y - 14.0f + 16.0f * sinf(slow) - 150.0f * k;
	a->yaw = atan2f(-ahead.x, -ahead.z) + 0.14f * k;
	a->size = 1.28f - 0.14f * k;
	a->inst->animFrame = (u16)((s32)(s_slopStage.clock / 85.0f + k * 3.0f) % SLOP_LOOP_FRAMES);
	Slop_SetStage(a, 0.0f, 0.03f * sinf(slow * 0.7f));
}

// ------------------------------------------------------------------ bearers

#define SLOP_BEARER_SIZE 1.05f
#define SLOP_BEARER_TURN 1100.0f // puts it down for nobody, but stops to turn

// From one side of the road to the other, and back, at a walk.
internal void Slop_PlayBearer(struct SlopActor *a, float ms)
{
	if (a->aloft)
	{
		Slop_PlayFlight(a, SLOP_BEARER_SIZE, ms);
		return;
	}
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float edge = home.half + 120.0f, length = edge * 2.0f, wet = Slop_Clamp(SlopCup_Rain(), 0.0f, 1.0f), speed = 0.27f + 0.15f * wet;
	if (s_slopStage.clock <= ms)
	{
		// phase: how far over it is at the start, and it goes back from there.
		a->speed = Slop_V3(a->phase * length, 0.0f, 0.0f);
		a->clock = 0.0f;
		a->state = ((s32)(a->phase * 10.0f) & 1) ? 1 : 0;
	}
	const float way = (a->state != 0) ? -1.0f : 1.0f;
	const struct SlopV3 right = Slop_Flatten(home.right);
	if (a->clock > 0.0f)
	{
		// Turning round, with care.
		a->clock = SLOP_MAX(a->clock - ms, 0.0f);
	}
	else
	{
		a->speed.x += way * speed * ms;
		if ((a->speed.x > length) || (a->speed.x < 0.0f))
		{
			a->speed.x = Slop_Clamp(a->speed.x, 0.0f, length);
			a->state ^= 1;
			a->clock = SLOP_BEARER_TURN;
		}
	}
	const float across = a->speed.x - edge, t = Slop_Smooth(a->clock / SLOP_BEARER_TURN), out = fabsf(across) - home.half;
	a->pos = Slop_Across(a->node, across);
	a->pos.y = (out > 0.0f) ? Slop_Lerp(a->pos.y, Slop_BankAt(a->node, across), Slop_Clamp(out / 60.0f, 0.0f, 1.0f)) : a->pos.y;
	a->yaw = atan2f(way * right.x, way * right.z) + 3.1415927f * t;
	a->size = SLOP_BEARER_SIZE;
	// Its feet stay where it puts them: 104 units a round of eight.
	const float walked = (a->clock > 0.0f) ? (a->clock * 0.12f) : (a->speed.x * ((way > 0.0f) ? 1.0f : -1.0f) + 4000.0f);
	a->inst->animFrame = (u16)((s32)(walked / (104.0f * SLOP_BEARER_SIZE) * SLOP_BEARER_FRAMES) % SLOP_BEARER_FRAMES);
	Slop_SetStage(a, 0.0f, 0.0f);
	for (s32 i = 0; i < 8; i++)
	{
		// One egg is all that fits on a head: the second one bowls them over.
		struct Driver *d = GAME_TRACKER->drivers[i];
		const b32 wears = (d != NULL) && (d->instTntRecv != NULL);
		if (Slop_Bump(a, i, Slop_KartTouches(i, a->pos, 74.0f, 80.0f, 200.0f), wears ? 1 : SLOP_UNHURT) && !a->aloft)
		{
			const struct SlopV3 egg = Slop_Add(a->pos, Slop_V3(0.0f, SLOP_BEARER_EGG * a->size, 0.0f));
			// The computer's karts don't look out, so every other time they are lucky.
			const b32 lucky = ((d->actionsFlagSet & ACTION_BOT) != 0) && ((++s_slopStage.luck & 1) != 0);
			Slop_SendOff(a, i);
			if (!wears && !lucky && Slop_PutOnHead(d, SLOP_ROLE_WORN_EGG, &egg))
			{
				a->inst->animFrame = SLOP_BEARER_BARE;
			}
		}
	}
}

// What they have on their heads: it comes in from the side, and then it hatches.
internal void Slop_PlayWornEggs(float ms)
{
	for (s32 i = 0; i < 8; i++)
	{
		const struct Driver *d = GAME_TRACKER->drivers[i];
		struct Instance *inst = (d != NULL) ? d->instTntRecv : NULL;
		if ((inst == NULL) || (inst->model != s_slopStage.model[SLOP_ROLE_WORN_EGG]) || (inst->thread == NULL))
		{
			continue;
		}
		struct MineWeapon *mw = inst->thread->object;
		const float stays = (inst->thread->funcThTick == RB_TNT_ThTick_ThrowOnHead) ? powf(0.80f, ms / 32.0f) : 0.0f;
		mw->deltaPos.x = Slop_ToS16((float)mw->deltaPos.x * stays);
		mw->deltaPos.z = Slop_ToS16((float)mw->deltaPos.z * stays);
		inst->animFrame = (u16)SLOP_MIN(mw->numFramesOnHead * SLOP_WORN_EGG_FRAMES / 0x5a, SLOP_WORN_EGG_FRAMES - 1);
	}
}

// ------------------------------------------------------------------ those who watch

internal void Slop_EggDress(struct SlopActor *a)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const b32 first = a->phase == 0.0f;
	s32 segment;
	if ((a->role == SLOP_ROLE_PRIEST) || ((a->role == SLOP_ROLE_LEAF) && first))
	{
		// On the edge of the nest, one arm away from the egg.
		const struct SlopV3 out = Slop_Flatten(home.pos), way = {out.z, 0.0f, -out.x};
		const float far = Slop_EggGirth((1220.0f - SLOP_EGG_FOOT) / SLOP_EGG_HIGH) + 300.0f, face = (Slop_Dot(way, home.forward) > 0.0f) ? -1.0f : 1.0f;
		a->pos = Slop_Add(Slop_Mul(out, far), Slop_V3(0.0f, 796.0f, 0.0f));
		a->yaw = atan2f(way.x * face, way.z * face);
		a->size = 2.2f;
	}
	else if ((a->role == SLOP_ROLE_BARD) || (a->role == SLOP_ROLE_LEAF))
	{
		a->pos = Slop_EggGround(SLOP_BARD_NODE, -1.0f, 330.0f, &segment);
		a->yaw = atan2f(-home.forward.x + home.right.x * 0.9f, -home.forward.z + home.right.z * 0.9f);
		a->size = 1.25f;
	}
	if ((a->role == SLOP_ROLE_LOOP) || (a->role == SLOP_ROLE_SERPENT))
	{
		a->inst->depthBiasNormal = 0xfb;
	}
}

// Up when it rains, down when it does not. Everybody else gets wet.
internal void Slop_PlayLeaf(struct SlopActor *a)
{
	const b32 his = a->phase == 0.0f;
	const float up = Slop_Step(0.05f, 0.55f, SlopCup_Rain()), size = his ? 2.5f : 1.75f;
	a->away = up <= 0.02f;
	if (a->away)
	{
		return;
	}
	struct SlopV3 foot = SlopCup_SpotAt(a->node, 0.0f).pos;
	for (s32 i = 0; i < s_slopStage.actors; i++)
	{
		foot = (s_slopActor[i].role == (his ? SLOP_ROLE_PRIEST : SLOP_ROLE_BARD)) ? s_slopActor[i].pos : foot;
	}
	const struct SlopV3 ahead = {sinf(a->yaw), 0.0f, cosf(a->yaw)}, left = {ahead.z, 0.0f, -ahead.x};
	const float sway = sinf(s_slopStage.clock * 0.0019f + a->phase * 2.0f);
	// Stuck in the ground next to them; his on the side where he does not polish.
	a->pos = Slop_Add(foot, his ? Slop_Add(Slop_Mul(left, -150.0f), Slop_Add(Slop_Mul(ahead, -40.0f), Slop_V3(0.0f, 210.0f, 0.0f)))
	                            : Slop_Add(Slop_Mul(left, 118.0f), Slop_V3(0.0f, 130.0f, 0.0f)));
	a->size = size * SLOP_MAX(up, 0.05f);
	Slop_SetStage(a, 0.05f * sway, 0.10f + 0.05f * sway);
}

// Up it comes, with the top of its egg for a hat.
internal void Slop_PlayChick(struct SlopActor *a, float ms)
{
	const struct SlopMirror *egg = SlopCup_Course()->mirror;
	const float open = Slop_MirrorOpen();
	a->away = open <= 0.02f;
	if (a->away)
	{
		a->yaw = 1.5708f;
		return;
	}
	struct SlopV3 kart;
	float want = a->yaw;
	if (Slop_LeaderAt(&kart))
	{
		want = atan2f(kart.x - egg->foot.x, kart.z - egg->foot.z);
	}
	a->yaw = Slop_TurnTo(a->yaw, want, 0.0011f * ms);
	a->size = 1.0f;
	a->pos = Slop_Add(egg->foot,
	                  Slop_V3(0.0f, egg->high * egg->crack + Slop_Lerp(-900.0f, 40.0f, Slop_Smooth(open)) + 26.0f * sinf(s_slopStage.clock * 0.002f), 0.0f));
	const float blink = fmodf(s_slopStage.clock, 3400.0f);
	a->inst->animFrame = (u16)((open < 0.7f) ? 2 : ((blink < 90.0f) ? 2 : ((blink < 190.0f) ? 3 : ((blink < 280.0f) ? 1 : 0))));
	Slop_SetStage(a, 0.04f * sinf(s_slopStage.clock * 0.0013f), 0.05f * sinf(s_slopStage.clock * 0.0017f));
}

internal void Slop_EggPlay(struct SlopActor *a, float ms)
{
	switch (a->role)
	{
	case SLOP_ROLE_VIPER:
		Slop_PlayViper(a, ms);
		break;
	case SLOP_ROLE_PLANT:
		if (a->job == SLOP_EGG_JOB_ROLL)
		{
			Slop_PlayRoller(a, ms);
		}
		else
		{
			Slop_PlayJogger(a, ms);
		}
		break;
	case SLOP_ROLE_SERPENT:
		Slop_PlaySerpent(a, ms);
		break;
	case SLOP_ROLE_LOOP:
		Slop_PlayLoop(a);
		break;
	case SLOP_ROLE_BEARER:
		Slop_PlayBearer(a, ms);
		break;
	case SLOP_ROLE_PRIEST:
		a->inst->animFrame = (u16)((s32)(s_slopStage.clock / 95.0f) % SLOP_PRIEST_FRAMES);
		Slop_SetStage(a, 0.0f, 0.0f);
		break;
	case SLOP_ROLE_BARD:
		a->inst->animFrame = (u16)((s32)(s_slopStage.clock / 88.0f) % SLOP_BARD_FRAMES);
		Slop_SetStage(a, 0.0f, 0.0f);
		break;
	case SLOP_ROLE_LEAF:
		Slop_PlayLeaf(a);
		break;
	case SLOP_ROLE_CHICK:
		Slop_PlayChick(a, ms);
		break;
	default:
		break;
	}
}

internal float Slop_EggStature(const struct SlopActor *a)
{
	return (a->role == SLOP_ROLE_SERPENT) ? 420.0f : ((a->role == SLOP_ROLE_PRIEST) ? 330.0f : 0.0f);
}

// ------------------------------------------------------------------ strings and puddles

global_variable struct
{
	float swing[SLOP_STRINGS]; // how far each goes up and down, in units
	float at[SLOP_STRINGS];    // where it was struck, 0 the nut, 1 the saddle
	u32 on[SLOP_STRINGS];      // the karts that are on it
	b32 still[SLOP_STRINGS];
	b32 live;      // lightning went in
	float liveFor; // milliseconds
	b32 shownLive;
} s_slopGuitar;

// Which string a kart is on, and how far along; -1 for none.
internal s32 Slop_StringUnder(struct SlopV3 p, float *part)
{
	const struct SlopV3 nut = Slop_StringPoint(0, 0.0f), saddle = Slop_StringPoint(0, 1.0f);
	const struct SlopV3 way = Slop_Flatten(Slop_Sub(saddle, nut)), right = {-way.z, 0.0f, way.x}, off = Slop_Sub(p, nut);
	*part = Slop_Dot(off, way) / hypotf(saddle.x - nut.x, saddle.z - nut.z);
	if ((*part < 0.0f) || (*part > 1.0f))
	{
		return -1;
	}
	const float across = Slop_Dot(off, right) + Slop_StringOut(0);
	for (s32 k = 0; k < SLOP_STRINGS; k++)
	{
		if ((fabsf(across - Slop_StringOut(k)) < 58.0f) && (fabsf(p.y - Slop_StringPoint(k, *part).y) < 90.0f))
		{
			return k;
		}
	}
	return -1;
}

// How bright a live string is there, from 0 to 1.
internal float Slop_StringLight(s32 k, float part)
{
	const float run = fmodf(part * 2.0f - s_slopGuitar.liveFor * 0.0011f + (float)k * 0.37f + 400.0f, 1.0f);
	return (0.35f + 0.65f * powf(run, 5.0f)) * Slop_Clamp(s_slopGuitar.liveFor / 300.0f, 0.0f, 1.0f);
}

// Moves the strings, and lets light run along them once they have power.
internal void Slop_ShowStrings(float ms)
{
	struct SlopTrack *t = SlopCup_Track();
	s_slopGuitar.liveFor = s_slopGuitar.live ? (s_slopGuitar.liveFor + ms) : 0.0f;
	for (s32 k = 0; k < SLOP_STRINGS; k++)
	{
		const float hum = s_slopGuitar.live ? 7.0f : 0.0f;
		s_slopGuitar.swing[k] *= expf(-ms * 0.0021f);
		const float swing = SLOP_MAX(s_slopGuitar.swing[k], hum);
		const b32 still = swing < 0.6f;
		const s32 first = s_slopStringVertex[k];
		const float shake = still ? 0.0f : swing * sinf(s_slopStage.clock * (0.061f + 0.007f * (float)k));
		if (!still || !s_slopGuitar.still[k])
		{
			for (s32 i = 0; i < SLOP_STRING_PIECES; i++)
			{
				for (s32 y = 0; y < 3; y++)
				{
					const float part = ((float)i + (float)(2 - y) * 0.5f) / (float)SLOP_STRING_PIECES;
					// The whole string, and a little of its first overtone.
					const float up = shake * (sinf(part * 3.1415927f) + 0.4f * sinf(part * 6.2831853f + s_slopGuitar.at[k])) + s_slopStringRest[k][i * 3 + y].y;
					for (s32 x = 0; x < 3; x++)
					{
						const s32 v = first + i * 9 + y * 3 + x;
						t->pos[v].y = up;
						Slop_WriteVertexPos(v);
					}
				}
			}
		}
		s_slopGuitar.still[k] = still;
		if (s_slopGuitar.live || s_slopGuitar.shownLive)
		{
			for (s32 i = 0; i < SLOP_STRING_PIECES; i++)
			{
				for (s32 y = 0; y < 3; y++)
				{
					const float part = ((float)i + (float)(2 - y) * 0.5f) / (float)SLOP_STRING_PIECES;
					const float run = fmodf(part * 2.0f - s_slopGuitar.liveFor * 0.0011f + (float)k * 0.37f + 400.0f, 1.0f),
					            glow = 0.35f + 0.65f * powf(run, 5.0f);
					for (s32 x = 0; x < 3; x++)
					{
						struct LevVertex *v = &s_slopLevel.verts[first + i * 9 + y * 3 + x];
						const float fade = s_slopGuitar.live ? Slop_Clamp(s_slopGuitar.liveFor / 300.0f, 0.0f, 1.0f) : 0.0f;
						const struct SlopRgb c = Slop_Mix(Slop_MixKinds(s_slopWeather.light, first + i * 9 + y * 3 + x, SlopCup_WeatherAt()),
						                                  Slop_Rgb(1.25f + 0.7f * glow, 1.0f + 0.95f * glow, 0.45f + 1.5f * glow), fade);
						v->color_hi[0] = (u8)Slop_Clamp(c.r * 128.0f, 6.0f, 255.0f);
						v->color_hi[1] = (u8)Slop_Clamp(c.g * 128.0f, 6.0f, 255.0f);
						v->color_hi[2] = (u8)Slop_Clamp(c.b * 128.0f, 8.0f, 255.0f);
						memcpy(v->color_lo, v->color_hi, sizeof(v->color_lo));
					}
				}
			}
		}
	}
	s_slopGuitar.shownLive = s_slopGuitar.live;
}

// And the shine around them.
internal void Slop_EggGlow(struct PushBuffer *pb, struct PrimMem *primMem)
{
	const struct SlopV3 from = s_slopStringRest[0][2], to = s_slopStringRest[SLOP_STRINGS - 1][SLOP_STRING_PIECES * 3 - 3];
	const struct SlopV3 middle = Slop_LerpV3(from, to, 0.5f), eye = {(float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z};
	const float reach = 0.5f * Slop_Length(Slop_Sub(to, from));
	if (!s_slopGuitar.live || !Slop_SphereSeen(pb, middle, reach) || (Slop_Length(Slop_Sub(middle, eye)) > reach + 6000.0f))
	{
		return;
	}
	for (s32 k = 0; k < SLOP_STRINGS; k++)
	{
		struct SlopV3 line[SLOP_STRING_PIECES];
		struct SlopRgb c[SLOP_STRING_PIECES];
		for (s32 i = 0; i < SLOP_STRING_PIECES; i++)
		{
			const float part = ((float)i + 0.5f) / (float)SLOP_STRING_PIECES;
			line[i] = Slop_Add(s_slopStringRest[k][i * 3 + 1], Slop_V3(0.0f, 6.0f, 0.0f));
			// None right at the camera, where pieces leave the picture.
			const float close = Slop_Clamp((Slop_Length(Slop_Sub(line[i], eye)) - 420.0f) / 900.0f, 0.0f, 1.0f);
			c[i] = Slop_Scale(Slop_Rgb(0.62f, 0.46f, 0.16f), Slop_StringLight(k, part) * close);
		}
		Slop_DrawRibbon(pb, primMem, line, c, SLOP_STRING_PIECES, 74.0f, 0.0f, true);
	}
}

internal void Slop_ShowPuddles(void)
{
	struct SlopTrack *t = SlopCup_Track();
	const float wet = Slop_Step(0.25f, 1.0f, SlopCup_Rain());
	if (wet == s_slopPuddlesShown)
	{
		return;
	}
	s_slopPuddlesShown = wet;
	for (s32 i = 0; i < s_slopPuddles; i++)
	{
		const struct SlopPuddle *p = &s_slopPuddle[i];
		const float size = Slop_Smooth(Slop_Clamp(wet * 1.4f - 0.4f * p->late, 0.0f, 1.0f));
		// While it is dry all its corners are in one place, and nothing gets drawn.
		for (s32 k = 0; k < 9; k++)
		{
			t->pos[p->vertex + k] = Slop_LerpV3(p->rest[4], p->rest[k], size);
			Slop_WriteVertexPos(p->vertex + k);
		}
	}
}

// What changes by itself. Replays need it too, where nobody drives.
internal void Slop_EggStir(float ms)
{
	if (SlopCup_WeatherAt() < 1.5f)
	{
		s_slopGuitar.live = false;
	}
	else if (!s_slopGuitar.live && ((s_slopWeather.strikes > 0) || (SlopCup_WeatherAt() > 1.99f)))
	{
		s_slopGuitar.live = true;
		for (s32 k = 0; k < SLOP_STRINGS; k++)
		{
			s_slopGuitar.swing[k] = 46.0f;
			s_slopGuitar.at[k] = 0.4f * (float)k;
		}
	}
	Slop_ShowStrings(ms);
	Slop_ShowPuddles();
}

internal void Slop_EggTick(float ms)
{
	if (s_slopStage.clock <= ms)
	{
		memset(s_slopGuitar.on, 0, sizeof(s_slopGuitar.on));
		memset(s_slopGuitar.swing, 0, sizeof(s_slopGuitar.swing));
	}
	u32 on[SLOP_STRINGS] = {0};
	if (!s_slopStage.quiet)
	{
		Slop_PlayWornEggs(ms);
	}
	for (s32 i = 0; (i < 8) && !s_slopStage.quiet; i++)
	{
		struct SlopV3 p;
		struct Driver *d = GAME_TRACKER->drivers[i];
		float part;
		if (!Slop_DriverAt(i, &p) || ((d->actionsFlagSet & ACTION_TOUCH_GROUND) == 0))
		{
			continue;
		}
		const s32 k = Slop_StringUnder(p, &part);
		if (k < 0)
		{
			continue;
		}
		const u32 bit = 1u << i;
		on[k] |= bit;
		if ((s_slopGuitar.on[k] & bit) == 0)
		{
			// Struck. The shorter what is left of it, the higher it sounds.
			s_slopGuitar.swing[k] = SLOP_MAX(s_slopGuitar.swing[k], 30.0f);
			s_slopGuitar.at[k] = part * 6.0f;
			Slop_Pluck(k, part, p, (d->actionsFlagSet & ACTION_BOT) == 0);
		}
		if (s_slopGuitar.live)
		{
			// Power for whoever stays on it.
			VehFire_Increment(d, 0x78, TURBO_PAD | FREEZE_RESERVES_ON_TURBO_PAD, 0x100);
		}
	}
	memcpy(s_slopGuitar.on, on, sizeof(on));
}

#endif
