#include <common.h>

// Special Nights replays, part 4: what was thrown at whom (native builds only).
//
// Whatever a racer fires or drops is on the tape for as long as it is there. While the
// paths of the karts are looked up, these things are followed too: who let go of them,
// for how long they were under way and where they ended. With that a replay can start
// with the one who takes aim, and it knows when somebody stopped a rocket with a crate.

#if defined(CTR_NATIVE)

#include <math.h>
#include <string.h>

#define SN_FLIGHT_JUMP 700    // farther than this in a frame is another one
#define SN_FLIGHT_NEAR 500    // of the one who let go of it
#define SN_FLIGHT_MEET 320    // units between two that blew each other up
#define SN_FLIGHT_BODY 170    // from a kart to the middle of its shield
#define SN_FLIGHT_HEAD 110.0f // to the side, of a crate that sits on a head
#define SN_FLIGHT_WORN 8      // frames over a kart: it doesn't just pass
#define SN_FLIGHT_MOST 2000   // in a race

struct SpecialNightsFlight
{
	s32 from, to; // the frames in which it was there
	s16 start[3], end[3];
	u8 weapon; // SN_HIT_*
	u8 owner;  // SN_HIT_TRACK: nobody
	u8 thing;
	u8 over;    // meanwhile: the kart that a TNT crate is over, and since when
	u8 carrier; // whose head it was over for a while, SN_HIT_TRACK: nobody's
	s32 since;
	s32 caught; // from this frame on
	s32 off;    // until this one, 0: to the end
};

// Of the things on a tape, those that a racer can fire or drop.
internal s32 SpecialNights_FlyingWeapon(const struct SpecialNightsWorldThing *o)
{
	if ((o->kind != SN_MODEL_NUMBER) || (o->def != 0) || (o->owner == SN_OWNER_SHOW) || ((o->flags & HIDE_MODEL) != 0))
	{
		return SN_HIT_NONE;
	}
	switch (o->model)
	{
	case DYNAMIC_ROCKET:
		return SN_HIT_ROCKET;
	case DYNAMIC_BOMB:
		return SN_HIT_BOMB;
	case DYNAMIC_WARPBALL:
		return SN_HIT_ORB;
	case STATIC_BEAKER_RED:
	case STATIC_BEAKER_GREEN:
		return SN_HIT_BEAKER;
	case STATIC_CRATE_TNT:
		return SN_HIT_TNT;
	case PU_EXPLOSIVE_CRATE:
		return SN_HIT_NITRO;
	default:
		return SN_HIT_NONE;
	}
}

// It waits on the road for somebody to run into it.
internal b32 SpecialNights_LiesInWait(s32 weapon)
{
	return (weapon == SN_HIT_BEAKER) || (weapon == SN_HIT_TNT) || (weapon == SN_HIT_NITRO);
}

internal float SpecialNights_Apart(const s16 *a, const s16 *b)
{
	const float x = (float)(b[0] - a[0]), y = (float)(b[1] - a[1]), z = (float)(b[2] - a[2]);
	return sqrtf(x * x + y * y + z * z);
}

// Whose kart is nearest, SN_HIT_TRACK if none is within reach.
internal s32 SpecialNights_NearestKart(const struct SpecialNightsTape *t, s32 frame, const s16 *place, float reach)
{
	s32 nearest = SN_HIT_TRACK;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		const struct SpecialNightsPathPoint *p = SpecialNights_PathAt(t, frame, i);
		const float far_ = SpecialNights_Apart(p->pos, place);
		if (((p->flags & SN_PATH_THERE) != 0) && (far_ < reach))
		{
			reach = far_;
			nearest = i;
		}
	}
	return nearest;
}

// A crate that jumped onto a head stays over it, until it goes off or is shaken off.
internal void SpecialNights_FollowCrate(const struct SpecialNightsTape *t, struct SpecialNightsFlight *fl, s32 frame, const s16 *place)
{
	s32 over = SN_HIT_TRACK;
	float nearest = SN_FLIGHT_HEAD;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		const struct SpecialNightsPathPoint *p = SpecialNights_PathAt(t, frame, i);
		const float far_ = hypotf((float)(place[0] - p->pos[0]), (float)(place[2] - p->pos[2]));
		if (((p->flags & SN_PATH_THERE) != 0) && (far_ < nearest) && (place[1] > p->pos[1] - 60) && (place[1] < p->pos[1] + 420))
		{
			nearest = far_;
			over = i;
		}
	}
	if ((fl->carrier != SN_HIT_TRACK) && (fl->off == 0) && (over != fl->carrier))
	{
		fl->off = frame;
	}
	if (over != fl->over)
	{
		fl->over = (u8)over;
		fl->since = frame;
	}
	else if ((over != SN_HIT_TRACK) && (over != fl->carrier) && (frame - fl->since >= SN_FLIGHT_WORN))
	{
		fl->carrier = (u8)over;
		fl->caught = fl->since;
		fl->off = 0;
	}
}

// From SpecialNights_TapePaths, for one frame after the other, when the karts' places are known.
internal void SpecialNights_FollowFlights(struct SpecialNightsTape *t, s32 frame, const struct SpecialNightsWorld *w)
{
	for (s32 i = 0; i < SN_WORLD_THINGS; i++)
	{
		const struct SpecialNightsWorldThing *o = &w->thing[i];
		const s32 weapon = SpecialNights_FlyingWeapon(o);
		const s16 place[3] = {(s16)o->pos[0], (s16)o->pos[1], (s16)o->pos[2]};
		if ((o->kind == SN_MODEL_NUMBER) && ((o->model == DYNAMIC_SHIELD) || (o->model == DYNAMIC_SHIELD_GREEN) || (o->model == DYNAMIC_SHIELD_DARK)))
		{
			const s32 kart = SpecialNights_NearestKart(t, frame, place, (float)SN_FLIGHT_BODY);
			if (kart != SN_HIT_TRACK)
			{
				t->path[frame * SN_WORLD_KARTS + kart].flags |= SN_PATH_SHIELD;
			}
		}
		if (weapon == SN_HIT_NONE)
		{
			t->flying[i] = 0;
			continue;
		}
		struct SpecialNightsFlight *fl = (t->flying[i] > 0) ? &t->flight[t->flying[i] - 1] : NULL;
		if ((fl == NULL) || (fl->weapon != weapon) || (SpecialNights_Apart(fl->end, place) > (float)SN_FLIGHT_JUMP))
		{
			t->flying[i] = 0;
			if (t->flights >= SN_FLIGHT_MOST)
			{
				continue;
			}
			fl = (struct SpecialNightsFlight *)SpecialNights_Grow(t->flight, &t->flightRoom, t->flights + 1, sizeof(*fl));
			if (fl == NULL)
			{
				continue;
			}
			t->flight = fl;
			t->flying[i] = (s16)++t->flights;
			fl = &t->flight[t->flights - 1];
			memset(fl, 0, sizeof(*fl));
			fl->from = frame;
			fl->weapon = (u8)weapon;
			fl->thing = (u8)i;
			fl->over = fl->carrier = SN_HIT_TRACK;
			memcpy(fl->start, place, sizeof(place));
			// Older tapes don't say whose it is, but it always starts right where its owner is.
			fl->owner =
			    (u8)(((o->owner > 0) && (o->owner <= SN_WORLD_KARTS)) ? (o->owner - 1) : SpecialNights_NearestKart(t, frame, place, (float)SN_FLIGHT_NEAR));
		}
		fl->to = frame;
		memcpy(fl->end, place, sizeof(place));
		if (weapon == SN_HIT_TNT)
		{
			SpecialNights_FollowCrate(t, fl, frame, place);
		}
	}
}

// What hit somebody, +1. 0: it was not one of these things, or it can't be told.
internal s32 SpecialNights_FlightOfHit(const struct SpecialNightsTape *t, const struct SpecialNightsTapeEvent *e)
{
	s32 found = 0;
	float nearest = 900.0f;
	if ((e->kind != SN_EVENT_HIT) || (e->by >= SN_WORLD_KARTS))
	{
		return 0;
	}
	const struct SpecialNightsPathPoint *victim = SpecialNights_PathAt(t, e->frame, e->who);
	for (s32 i = 0; i < t->flights; i++)
	{
		const struct SpecialNightsFlight *fl = &t->flight[i];
		// An orb goes on to the next one.
		if ((fl->owner != e->by) || (fl->weapon != e->with) || (fl->from >= e->frame) || (fl->to < e->frame - 3) ||
		    ((fl->weapon != SN_HIT_ORB) && (fl->to > e->frame + 3)))
		{
			continue;
		}
		const float far_ = (fl->weapon == SN_HIT_ORB) ? 0.0f : SpecialNights_Apart(fl->end, victim->pos);
		if (far_ < nearest)
		{
			nearest = far_;
			found = i + 1;
		}
	}
	return found;
}

// A hit on somebody around a frame; by: SN_HIT_TRACK for whoever it was.
internal b32 SpecialNights_HitAround(const struct SpecialNightsTape *t, s32 who, s32 by, s32 from, s32 to)
{
	for (s32 i = 0; i < t->events; i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind == SN_EVENT_HIT) && (e->frame >= from) && (e->frame <= to) && ((who == SN_HIT_TRACK) || (e->who == who)) &&
		    ((by == SN_HIT_TRACK) || (e->by == by)))
		{
			return true;
		}
	}
	return false;
}

// When a TNT crate jumped onto the head on which it went off.
internal s32 SpecialNights_CaughtAt(const struct SpecialNightsTape *t, const struct SpecialNightsFlight *fl, s32 who, s32 hit)
{
	for (s32 i = 0; (fl->weapon == SN_HIT_TNT) && (i < t->events); i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind == SN_EVENT_HIT) && (e->who == who) && (e->with == SN_HIT_TNT) && (e->frame > fl->from) && (e->frame < hit - 5) && (e->frame > hit - 150))
		{
			return e->frame;
		}
	}
	return hit;
}

#endif
