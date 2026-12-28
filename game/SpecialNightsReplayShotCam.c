#include <common.h>

// Special Nights replays, part 10: the camera that rides on rockets (native builds only).
//
// Somebody who hits somebody gets the whole story: first the one who takes aim, then the
// rocket's way with the camera right behind it, then the hit. Whoever drops something on
// the road is shown dropping it, and then the camera waits behind it for the victim.

#if defined(CTR_NATIVE)

#include <math.h>
#include <string.h>

#define SN_TRAIL_MOST 400    // frames of a flight that are kept at hand
#define SN_SHOT_SOON  190.0f // frames from the trigger to the hit that still are one story
#define SN_SHOT_AIM   46.0f  // frames of the one who takes aim, before
#define SN_SHOT_AWAY  9.0f   // and after

global_variable struct
{
	const struct SpecialNightsTape *tape;
	s32 flight, from, count;
	s16 place[SN_TRAIL_MOST][3];
	struct SpecialNightsTapeHead head;
} s_snTrail;

internal void SpecialNights_ForgetTrail(void)
{
	s_snTrail.tape = NULL;
}

// The places of a flight: of a rocket the last ones, of what lies on the road the first,
// unless it got onto a head there.
internal b32 SpecialNights_LoadTrail(const struct SpecialNightsTape *t, s32 flight)
{
	const struct SpecialNightsFlight *fl = &t->flight[flight];
	if ((s_snTrail.tape == t) && (s_snTrail.flight == flight))
	{
		return s_snTrail.count > 0;
	}
	s_snTrail.tape = t;
	s_snTrail.flight = flight;
	s_snTrail.count = 0;
	s_snTrail.head.frame = -1;
	const b32 lies = SpecialNights_LiesInWait(fl->weapon) && (fl->carrier == SN_HIT_TRACK);
	s_snTrail.from = (!lies && (fl->to - fl->from >= SN_TRAIL_MOST)) ? (fl->to - SN_TRAIL_MOST + 1) : fl->from;
	for (s32 f = s_snTrail.from; (f <= fl->to) && (s_snTrail.count < SN_TRAIL_MOST); f++)
	{
		if (!SpecialNights_TapeSeek(&s_snTrail.head, t, f))
		{
			break;
		}
		const struct SpecialNightsWorldThing *o = &s_snTrail.head.world.thing[fl->thing];
		for (s32 i = 0; i < 3; i++)
		{
			s_snTrail.place[s_snTrail.count][i] = (s16)o->pos[i];
		}
		s_snTrail.count++;
	}
	return s_snTrail.count > 0;
}

// Where it was. Before it was fired it was where its owner was.
internal void SpecialNights_TrailPlace(const struct SpecialNightsTape *t, float at, s32 flight, float *out)
{
	const struct SpecialNightsFlight *fl = &t->flight[flight];
	if ((at < (float)fl->from) || !SpecialNights_LoadTrail(t, flight))
	{
		SpecialNights_KartPlace(t, at, fl->owner, out);
		return;
	}
	const float along = fminf(fmaxf(at - (float)s_snTrail.from, 0.0f), (float)(s_snTrail.count - 1));
	const s32 a = (s32)floorf(along);
	const s32 b = (a + 1 < s_snTrail.count) ? (a + 1) : a;
	for (s32 i = 0; i < 3; i++)
	{
		out[i] = (float)s_snTrail.place[a][i] + (float)(s_snTrail.place[b][i] - s_snTrail.place[a][i]) * (along - (float)a);
	}
}

// `far_` units back on its way, and on its owner's before that.
internal void SpecialNights_TrailBack(const struct SpecialNightsTape *t, float at, s32 flight, float far_, float *out)
{
	SpecialNights_TrailPlace(t, at, flight, out);
	for (s32 n = 1; (n < 90) && (at - (float)n >= 0.0f); n++)
	{
		float next[3];
		SpecialNights_TrailPlace(t, at - (float)n, flight, next);
		const float step = SpecialNights_Between(out, next);
		if (step > SN_CAMERA_BLIND_JUMP)
		{
			return;
		}
		if (step >= far_)
		{
			SpecialNights_MixPlace(out, out, next, far_ / step);
			return;
		}
		far_ -= step;
		memcpy(out, next, sizeof(next));
	}
}

// Units between it and somebody, for the countdown.
internal float SpecialNights_TrailToGo(const struct SpecialNightsTape *t, float at, s32 flight, s32 who)
{
	float a[3], b[3];
	SpecialNights_TrailPlace(t, at, flight, a);
	SpecialNights_KartPlace(t, at, who, b);
	return SpecialNights_Between(a, b);
}

// ------------------------------------------------------------------- the cameras

// Before the one who takes aim, a little to the side.
internal void SpecialNights_AimEye(const struct SpecialNightsTape *t, float at, s32 who, float ahead, float side, float *eye)
{
	float kart[3];
	SpecialNights_KartPlace(t, at, who, kart);
	SpecialNights_AlongPath(t, at, who, ahead, 90, eye);
	const float x = eye[0] - kart[0], z = eye[2] - kart[2];
	const float size = fmaxf(hypotf(x, z), 1.0f);
	eye[0] += z / size * side;
	eye[1] += 100.0f;
	eye[2] -= x / size * side;
}

// Which side has room for that camera all the time. False: none has.
internal b32 SpecialNights_AimSide(const struct GameTracker *gGT, struct SpecialNightsShot *s)
{
	static const float s_side[] = {165.0f, -165.0f, 90.0f, -90.0f, 0.0f};
	for (s32 i = 0; i < (s32)len(s_side); i++)
	{
		b32 clear = true;
		for (s32 k = 0; clear && (k <= 4); k++)
		{
			const float at = s->from + (s->to - s->from) * (float)k / 4.0f;
			float eye[3], kart[3], wide[3];
			SpecialNights_KartPlace(s->tape, at, s->who, kart);
			clear = SpecialNights_AlongPath(s->tape, at, s->who, 330.0f, 90, eye) > 300.0f;
			SpecialNights_AimEye(s->tape, at, s->who, 330.0f, s_side[i] * 1.35f, wide);
			kart[1] += 60.0f;
			clear = clear && SpecialNights_LineClear(gGT, kart, wide);
		}
		if (clear)
		{
			s->side = s_side[i];
			return true;
		}
	}
	return false;
}

// From SpecialNights_ShotEye, for the cameras that belong to a flight.
internal void SpecialNights_FlightEye(const struct SpecialNightsShot *s, float at, float *eye, float *look, float *lens)
{
	const struct SpecialNightsTape *t = s->tape;
	const s32 flight = s->flight - 1;
	const struct SpecialNightsFlight *fl = &t->flight[flight];
	const float gone = fminf(fmaxf((at - s->from) / fmaxf(s->to - s->from, 1.0f), 0.0f), 1.0f);
	float thing[3], kart[3];
	SpecialNights_TrailPlace(t, at, flight, thing);
	SpecialNights_KartPlace(t, at, s->who, kart);
	kart[1] += 60.0f;
	thing[1] += 40.0f;
	switch (s->camera)
	{
	case SN_CAMERA_AIM:
		SpecialNights_AimEye(t, at, s->who, 330.0f - 60.0f * gone, s->side, eye);
		memcpy(look, kart, sizeof(kart));
		*lens = 430.0f;
		break;
	case SN_CAMERA_RIDE:
	{
		// Lower and closer the nearer it gets.
		const float togo = fminf(SpecialNights_Between(thing, kart) / 1500.0f, 1.0f);
		const float after = fminf(fmaxf((at - (float)fl->to) / 10.0f, 0.0f), 1.0f);
		SpecialNights_TrailBack(t, fminf(at, (float)fl->to), flight, 130.0f + 70.0f * togo, eye);
		eye[1] += 105.0f + 45.0f * togo;
		SpecialNights_MixPlace(look, thing, kart, 0.35f + 0.65f * after);
		// The road between them, not a victim far away beyond the next bend.
		if (after <= 0.0f)
		{
			float ahead[3];
			SpecialNights_TrailPlace(t, fminf(at + 5.0f, (float)fl->to), flight, ahead);
			ahead[1] += 50.0f;
			SpecialNights_MixPlace(look, ahead, look, 1.0f - togo);
		}
		*lens = 360.0f;
		break;
	}
	case SN_CAMERA_DROP:
	{
		// Follows until it falls, and stays there with it.
		const float stop = (float)fl->from + 2.0f;
		SpecialNights_AlongPath(t, fminf(at, stop), s->who, -330.0f, 90, eye);
		eye[1] += 165.0f;
		// It is the one that counts now, with a little of the road ahead of it.
		SpecialNights_MixPlace(thing, thing, kart, fminf(100.0f / fmaxf(SpecialNights_Between(thing, kart), 1.0f), 1.0f));
		SpecialNights_MixPlace(look, kart, thing, fminf(fmaxf((at - stop) / 12.0f, 0.0f), 1.0f));
		*lens = 340.0f;
		break;
	}
	default: // SN_CAMERA_TRAP: behind it, looking at who comes
		memcpy(eye, s->eye, sizeof(s->eye));
		SpecialNights_MixPlace(look, thing, kart, 0.4f);
		*lens = 400.0f;
		break;
	}
}

// ------------------------------------------------------------------- the shots

internal struct SpecialNightsShot *SpecialNights_FlightShot(struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip, s32 flight, s32 who,
                                                            s32 camera, float from, float to)
{
	struct SpecialNightsShot *s = SpecialNights_NewShot(t, m, clip, from, to);
	if (s != NULL)
	{
		s->flight = (s16)flight;
		s->who = (u8)who;
		s->camera = (u8)camera;
	}
	return s;
}

// The one who fires it, and its way to `whom`, where it arrives at `end`.
internal b32 SpecialNights_RideShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip, s32 whom,
                                     float end)
{
	const struct SpecialNightsFlight *fl = &t->flight[m->flight - 1];
	const float fired = (float)fl->from;
	float from = fired + SN_SHOT_AWAY;
	struct SpecialNightsShot *s;
	if (!SpecialNights_IsPerson(t, fl->owner))
	{
		// Who of the computer's drivers fired it is not worth a picture; the ride is.
		from = fmaxf(fminf(from, end - 14.0f), end - 100.0f);
	}
	else if (end - fired <= SN_SHOT_SOON)
	{
		s = SpecialNights_FlightShot(t, m, clip, m->flight, fl->owner, SN_CAMERA_AIM, fired - SN_SHOT_AIM, fired + SN_SHOT_AWAY);
		if (s != NULL)
		{
			if (!SpecialNights_AimSide(gGT, s))
			{
				s->camera = SN_CAMERA_ORBIT;
			}
			s->slowest = 0.5f;
			s->slowWide = 12.0f;
			SpecialNights_Slow(s, fired);
		}
		// It is there before one could look.
		from = fminf(from, end - 14.0f);
	}
	else
	{
		from = end - 100.0f; // the last part of a long chase
	}
	s = SpecialNights_FlightShot(t, m, clip, m->flight, whom, SN_CAMERA_RIDE, from, end + 15.0f);
	if (s != NULL)
	{
		s->slowWide = 9.0f;
		SpecialNights_Slow(s, end);
	}
	return true;
}

// How long the camera at a trap stays once it caught somebody. With a crate on their head they
// drive on, and are past it at once.
internal float SpecialNights_TrapTail(const struct SpecialNightsFlight *fl)
{
	return (fl->weapon == SN_HIT_TNT) ? 3.0f : 14.0f;
}

// Whoever left it there, if it wasn't long ago, and how `whom` finds it.
internal b32 SpecialNights_TrapShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip, s32 whom,
                                     float end)
{
	static const float s_place[][3] = {{250.0f, 70.0f, 120.0f}, {250.0f, -70.0f, 120.0f}, {210.0f, 0.0f, 240.0f}, {140.0f, 0.0f, 330.0f}};
	const struct SpecialNightsFlight *fl = &t->flight[m->flight - 1];
	const float dropped = (float)fl->from;
	const float found = (float)SpecialNights_CaughtAt(t, fl, whom, (s32)end);
	b32 shown = false;
	if ((found - dropped <= SN_SHOT_SOON) && (found - dropped > 12.0f) && SpecialNights_IsPerson(t, fl->owner))
	{
		SpecialNights_FlightShot(t, m, clip, m->flight, fl->owner, SN_CAMERA_DROP, dropped - 40.0f, fminf(dropped + 34.0f, found - 4.0f));
		shown = true;
	}

	struct SpecialNightsShot *s = SpecialNights_FlightShot(t, m, clip, m->flight, whom, SN_CAMERA_TRAP, found - 46.0f, found + SpecialNights_TrapTail(fl));
	if (s == NULL)
	{
		return shown;
	}
	float mine[3], kart[3];
	SpecialNights_TrailPlace(t, found - 1.0f, m->flight - 1, mine);
	SpecialNights_KartPlace(t, found - 16.0f, whom, kart);
	const float x = mine[0] - kart[0], z = mine[2] - kart[2];
	const float size = fmaxf(hypotf(x, z), 1.0f);
	mine[1] += 50.0f;
	kart[1] += 60.0f;
	s->slowWide = 10.0f;
	SpecialNights_Slow(s, found);
	for (s32 i = 0; i < (s32)len(s_place); i++)
	{
		s->eye[0] = mine[0] + (x * s_place[i][0] + z * s_place[i][1]) / size;
		s->eye[1] = mine[1] + s_place[i][2];
		s->eye[2] = mine[2] + (z * s_place[i][0] - x * s_place[i][1]) / size;
		if (SpecialNights_LineClear(gGT, s->eye, mine) && SpecialNights_LineClear(gGT, s->eye, kart))
		{
			return true;
		}
	}
	s->camera = (u8)SpecialNights_FrontOr(s, SN_CAMERA_CHASE);
	return true;
}

// How it came to a hit, up to it. False: nothing was thrown, or nobody knows any more.
internal b32 SpecialNights_StoryShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip, s32 whom,
                                      float end)
{
	if ((m->flight <= 0) || (m->flight > t->flights) || (t->flight[m->flight - 1].owner >= SN_WORLD_KARTS))
	{
		return false;
	}
	return SpecialNights_LiesInWait(t->flight[m->flight - 1].weapon) ? SpecialNights_TrapShots(gGT, t, m, clip, whom, end)
	                                                                 : SpecialNights_RideShots(gGT, t, m, clip, whom, end);
}

// All of a crate that went off on a head next to somebody, or after it was shaken off:
// how it got onto the head, the way there, the blast, and what it cost.
internal void SpecialNights_CrateShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const struct SpecialNightsFlight *fl = &t->flight[m->flight - 1];
	const float blast = (float)m->linkAt[0];
	const b32 shaken = m->kind == SN_MOMENT_SHAKEN;
	const s32 victim = (m->who == fl->carrier) ? m->whom : m->who;
	const float leaves = shaken ? (float)fl->off : (blast - 36.0f);
	struct SpecialNightsShot *s;

	SpecialNights_TrapShots(gGT, t, m, clip, fl->carrier, blast);
	const float on = (float)SpecialNights_CaughtAt(t, fl, fl->carrier, (s32)blast) + SpecialNights_TrapTail(fl);
	if (leaves + 8.0f - on > 12.0f)
	{
		// Behind the one who carries it, so that one sees where it is going. Whoever wants
		// to get rid of it is seen from the front, with those behind them.
		s = SpecialNights_FlightShot(t, m, clip, m->flight, fl->carrier, SN_CAMERA_CHASE, on, leaves + (shaken ? 8.0f : 0.0f));
		if (s != NULL)
		{
			s->camera = (u8)(shaken ? SpecialNights_FrontOr(s, SN_CAMERA_CHASE) : SN_CAMERA_CHASE);
			s->slowest = 0.5f;
			SpecialNights_Slow(s, shaken ? leaves : -1.0f);
		}
	}
	// Both of them, or the crate and who is under it.
	s = SpecialNights_FlightShot(t, m, clip, m->flight, victim, SN_CAMERA_ORBIT, leaves + (shaken ? 2.0f : 0.0f), blast + 16.0f);
	if (s != NULL)
	{
		s->group = shaken ? 0 : ((1u << victim) | (1u << fl->carrier));
		SpecialNights_AimShot(gGT, s, blast - 24.0f, blast + 12.0f, 0.8f, SN_CAMERA_ORBIT);
		s->slowWide = 16.0f;
		SpecialNights_Slow(s, blast);
	}
	const s32 loss = SpecialNights_LastLoss(t, victim, m->linkAt[0] - 5, m->linkAt[0], m->linkAt[0] + 3 * SN_SECOND);
	s = SpecialNights_NewShot(t, m, clip, blast - 6.0f, fmaxf(blast + 52.0f, fminf((float)loss + 26.0f, blast + 85.0f)));
	if (s != NULL)
	{
		s->who = (u8)victim;
		s->camera = SN_CAMERA_ORBIT;
		s->counts = true;
		s->speed = 0.85f;
		s->slowest = 0.5f;
		SpecialNights_Slow(s, blast);
	}
}

// How it came to that, and then all of them in one picture.
internal void SpecialNights_TogetherShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const float hit = (float)m->linkAt[0];
	const float last = (float)m->linkAt[m->links - 1];
	struct SpecialNightsShot *s;
	if (!SpecialNights_StoryShots(gGT, t, m, clip, m->link[0], hit))
	{
		s = SpecialNights_NewShot(t, m, clip, hit - 60.0f, last + 14.0f);
		if (s != NULL)
		{
			// With a mask: along behind whoever has it.
			s->who = (m->linkBy[0] < SN_WORLD_KARTS) && (m->other == SN_HIT_MASK) ? m->linkBy[0] : m->link[0];
			s->camera = SN_CAMERA_CHASE;
			s->slowWide = 9.0f;
			SpecialNights_Slow(s, hit);
			SpecialNights_Slow(s, last);
		}
	}
	s = SpecialNights_NewShot(t, m, clip, hit - 20.0f, last + 60.0f);
	if (s == NULL)
	{
		return;
	}
	s->who = m->link[0];
	for (s32 i = 0; i < m->links; i++)
	{
		s->group |= 1u << m->link[i];
	}
	SpecialNights_AimShot(gGT, s, hit - 20.0f, last + 40.0f, 0.4f, SN_CAMERA_ORBIT);
	s->speed = 0.8f;
	s->slowWide = 20.0f;
	SpecialNights_Slow(s, hit);
}

// Somebody stopped it: the same way, and then how they get away with it.
internal void SpecialNights_BlockShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const float end = (float)m->linkAt[0];
	SpecialNights_StoryShots(gGT, t, m, clip, m->who, end);
	struct SpecialNightsShot *s = SpecialNights_NewShot(t, m, clip, end - 26.0f, end + 42.0f);
	if (s != NULL)
	{
		s->camera = (u8)SpecialNights_FrontOr(s, SN_CAMERA_ORBIT);
		s->slowWide = 14.0f;
		SpecialNights_Slow(s, end);
	}
}

#endif
