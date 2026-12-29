#include <common.h>

// Special Nights replays, part 5: the good parts of a race (native builds only).
//
// Several kinds of them: a close finish, a chain of mishaps, a row of overtakes, a hit
// that cost somebody dearly, taking the lead, a long flight, a rocket that somebody
// stopped with a crate, a beaker or a shield, a mask that ran over one driver after the
// other, what is in SpecialNightsReplayBlasts.c: crates carried to somebody or shaken off
// onto them, and one thing that got several; and a long row of turbos that somebody ended
// (SpecialNightsReplayFires.c). Each gets a score; a show takes the best, but not the same
// person or the same kind all the time, and everybody who sat on the sofa should be in it at
// least once.
//
// They are all about people. The computer's drivers and bots in empty seats are only ever
// the other one.

#if defined(CTR_NATIVE)

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SN_SECOND          30 // frames
#define SN_MOMENT_LINKS    8
#define SN_MOMENT_MOST     256
#define SN_MOMENT_GRID     (6 * SN_SECOND) // the scramble off the grid is no overtaking
#define SN_CHAIN_PAUSE     (4 * SN_SECOND)
#define SN_PASSES_WINDOW   (5 * SN_SECOND)
#define SN_STREAK_LEAST    3               // drivers run over with one mask
#define SN_STREAK_WINDOW   (5 * SN_SECOND) // in this time
#define SN_STREAK_MANY     4               // or this many, however long it took
#define SN_CLOSE_TICKS     288.0f          // 0.3 s: worth a second look
#define SN_UNITS_PER_METER 50
#define SN_LINK_FALL       SN_HIT_WEAPON_COUNT
#define SN_LINK_CRASH      (SN_HIT_WEAPON_COUNT + 1)

enum SpecialNightsMomentKind
{
	SN_MOMENT_CLOSE,
	SN_MOMENT_CHAIN,
	SN_MOMENT_PASSES,
	SN_MOMENT_STRIKE,
	SN_MOMENT_LEAD,
	SN_MOMENT_FLIGHT,
	SN_MOMENT_BLOCK,
	SN_MOMENT_STREAK,
	SN_MOMENT_DELIVERY, // a crate went off on a head next to somebody
	SN_MOMENT_SHAKEN,   // or after it was shaken off
	SN_MOMENT_TOGETHER, // several with one thing
	SN_MOMENT_FIRE,     // somebody's long row of turbos was ended, SpecialNightsReplayFires.c
	SN_MOMENT_KINDS,
};

struct SpecialNightsMoment
{
	u8 kind;
	u8 who;  // whose moment
	u8 whom; // the other one, SN_HIT_TRACK: nobody
	u8 links;
	s16 places; // lost in a chain or by the victim, gained in overtakes
	s16 onto;   // place at the end, from 0
	s32 depth;  // of the deepest fall
	s32 from, to;
	u8 link[SN_MOMENT_LINKS]; // SN_HIT_*, SN_LINK_*; or karts: of a close finish, a streak, a blast
	u8 linkBy[SN_MOMENT_LINKS];
	s16 flight; // of what hit them first, +1; 0: nobody threw anything
	s16 other;  // of what stopped it, +1; the weapon that got several; turbos in a row
	s32 linkAt[SN_MOMENT_LINKS];
	float gap; // seconds, of a close finish
	float score;
};

internal void SpecialNights_FindCrates(struct SpecialNightsTape *t);
internal void SpecialNights_FindTogether(struct SpecialNightsTape *t);
internal void SpecialNights_FindFires(struct SpecialNightsTape *t);

// Somebody on the sofa.
internal b32 SpecialNights_IsPerson(const struct SpecialNightsTape *t, s32 kart)
{
	return (kart >= 0) && (kart < t->info.humans) && (((t->info.bots >> kart) & 1) == 0);
}

internal void SpecialNights_AddMoment(struct SpecialNightsTape *t, const struct SpecialNightsMoment *m)
{
	if (t->moments < SN_MOMENT_MOST)
	{
		t->moment[t->moments++] = *m;
	}
}

internal s32 SpecialNights_PlaceAt(const struct SpecialNightsTape *t, s32 frame, s32 kart)
{
	return SpecialNights_PathAt(t, frame, kart)->place;
}

// The most places lost in the time after something happened.
internal s32 SpecialNights_PlacesLost(const struct SpecialNightsTape *t, s32 kart, s32 before, s32 from, s32 to)
{
	const s32 start = SpecialNights_PlaceAt(t, before, kart);
	s32 worst = start;
	for (s32 f = from; f <= to; f += 3)
	{
		const s32 place = SpecialNights_PlaceAt(t, f, kart);
		worst = (place > worst) ? place : worst;
	}
	return worst - start;
}

// The frame in which the last of these places was lost.
internal s32 SpecialNights_LastLoss(const struct SpecialNightsTape *t, s32 kart, s32 before, s32 from, s32 to)
{
	s32 worst = SpecialNights_PlaceAt(t, before, kart);
	s32 last = from;
	for (s32 f = from; f <= to; f++)
	{
		const s32 place = SpecialNights_PlaceAt(t, f, kart);
		if (place > worst)
		{
			worst = place;
			last = f;
		}
	}
	return last;
}

internal b32 SpecialNights_IsMishap(const struct SpecialNightsTapeEvent *e, s32 who)
{
	return (e->who == who) && ((e->kind == SN_EVENT_HIT) || (e->kind == SN_EVENT_FALL) || (e->kind == SN_EVENT_CRASH));
}

internal void SpecialNights_FindChains(struct SpecialNightsTape *t, s32 who)
{
	struct SpecialNightsMoment m = {0};
	for (s32 i = 0; i <= t->events; i++)
	{
		const struct SpecialNightsTapeEvent *e = (i < t->events) ? &t->event[i] : NULL;
		if ((e != NULL) && !SpecialNights_IsMishap(e, who))
		{
			continue;
		}
		if ((m.links > 0) && ((e == NULL) || (e->frame - m.to > SN_CHAIN_PAUSE)))
		{
			const s32 deep = m.depth / SN_UNITS_PER_METER;
			m.places = (s16)SpecialNights_PlacesLost(t, who, m.from - 5, m.from, m.to + (5 * SN_SECOND) / 2);
			m.onto = (s16)SpecialNights_PlaceAt(t, m.to + 2 * SN_SECOND, who);
			m.score = 7.0f * (powf((float)m.links, 1.4f) - 1.0f) + 5.0f * (float)m.places + ((deep > 5) ? fminf(0.35f * (float)deep, 16.0f) : 0.0f);
			m.score += (SpecialNights_PlaceAt(t, m.from - 5, who) == 0) ? 5.0f : 0.0f;
			if (m.score >= 9.0f)
			{
				SpecialNights_AddMoment(t, &m);
			}
			m.links = 0;
		}
		if (e == NULL)
		{
			break;
		}
		if (m.links == 0)
		{
			memset(&m, 0, sizeof(m));
			m.kind = SN_MOMENT_CHAIN;
			m.who = (u8)who;
			m.whom = SN_HIT_TRACK;
			m.from = e->frame;
		}
		const s32 link = (e->kind == SN_EVENT_HIT) ? e->with : ((e->kind == SN_EVENT_FALL) ? SN_LINK_FALL : SN_LINK_CRASH);
		// Hitting the wall after being hit is the same mishap still.
		const b32 aftermath = (link == SN_LINK_CRASH) && (m.links > 0) && (e->frame - m.to < SN_SECOND / 2);
		m.to = e->frame;
		if (e->kind == SN_EVENT_FALL)
		{
			m.depth = (e->value > m.depth) ? e->value : m.depth;
		}
		if ((e->kind == SN_EVENT_HIT) && (e->by < SN_WORLD_KARTS) && (e->by != who))
		{
			m.whom = e->by;
		}
		if (m.links == 0)
		{
			m.flight = (s16)SpecialNights_FlightOfHit(t, e);
		}
		if (!aftermath && (m.links < SN_MOMENT_LINKS))
		{
			m.link[m.links] = (u8)link;
			m.linkBy[m.links] = (e->kind == SN_EVENT_HIT) ? e->by : SN_HIT_TRACK;
			m.linkAt[m.links++] = e->frame;
		}
	}
}

internal void SpecialNights_FindStrikes(struct SpecialNightsTape *t)
{
	static const u8 s_worth[SN_HIT_WEAPON_COUNT] = {
	    [SN_HIT_BOMB] = 4, [SN_HIT_ROCKET] = 3, [SN_HIT_BEAKER] = 2, [SN_HIT_TNT] = 3,   [SN_HIT_NITRO] = 3,
	    [SN_HIT_ORB] = 4,  [SN_HIT_MASK] = 2,   [SN_HIT_SHIELD] = 3, [SN_HIT_TURBO] = 1, [SN_HIT_CLOCK] = 1,
	};
	for (s32 i = 0; i < t->events; i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind != SN_EVENT_HIT) || !SpecialNights_IsPerson(t, e->by) || (e->by == e->who) || (e->with >= SN_HIT_WEAPON_COUNT))
		{
			continue;
		}
		struct SpecialNightsMoment m = {0};
		const s32 stood = SpecialNights_PlaceAt(t, e->frame - 5, e->who);
		m.kind = SN_MOMENT_STRIKE;
		m.who = e->by;
		m.whom = e->who;
		m.links = 1;
		m.link[0] = e->with;
		m.linkBy[0] = e->by;
		m.linkAt[0] = m.from = m.to = e->frame;
		m.flight = (s16)SpecialNights_FlightOfHit(t, e);
		m.places = (s16)SpecialNights_PlacesLost(t, e->who, e->frame - 5, e->frame, e->frame + 3 * SN_SECOND);
		m.onto = (s16)SpecialNights_PlaceAt(t, e->frame + 2 * SN_SECOND, e->by);
		// What it cost one of the computer's drivers is nobody's business.
		m.score = 5.0f + (float)s_worth[e->with] + ((stood == 0) ? 5.0f : 0.0f);
		m.score += SpecialNights_IsPerson(t, e->who) ? (6.0f + 4.0f * (float)m.places) : 0.0f;
		// The one who threw it is past them soon after: that is what it was for.
		m.score +=
		    ((SpecialNights_PlaceAt(t, e->frame - 5, e->by) > stood) && (m.onto < SpecialNights_PlaceAt(t, e->frame + 2 * SN_SECOND, e->who))) ? 5.0f : 0.0f;
		SpecialNights_AddMoment(t, &m);
	}
}

// Somebody the mask of `by` ran over.
internal b32 SpecialNights_IsMaskHit(const struct SpecialNightsTapeEvent *e, s32 by)
{
	return (e->kind == SN_EVENT_HIT) && (e->with == SN_HIT_MASK) && (e->by == by) && (e->who != by);
}

// What somebody did with one mask, from the frame `on` until it left in the frame `off`.
internal void SpecialNights_MaskStreak(struct SpecialNightsTape *t, s32 who, s32 on, s32 off)
{
	struct SpecialNightsMoment m = {0};
	u32 victims = 0;
	s32 people = 0;
	b32 rapid = false;
	m.kind = SN_MOMENT_STREAK;
	m.who = (u8)who;
	m.whom = SN_HIT_TRACK;
	for (s32 i = 0; i < t->events; i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		// Everybody counts once.
		if (!SpecialNights_IsMaskHit(e, who) || (e->frame < on) || (e->frame > off) || ((victims & (1u << e->who)) != 0) || (m.links >= SN_MOMENT_LINKS))
		{
			continue;
		}
		victims |= 1u << e->who;
		m.link[m.links] = e->who;
		m.linkBy[m.links] = (u8)who;
		m.linkAt[m.links++] = e->frame;
		rapid |= (m.links >= SN_STREAK_LEAST) && (e->frame - m.linkAt[m.links - SN_STREAK_LEAST] <= SN_STREAK_WINDOW);
		if (SpecialNights_IsPerson(t, e->who))
		{
			people++;
			m.whom = (m.whom == SN_HIT_TRACK) ? e->who : m.whom;
		}
	}
	const b32 many = m.links >= SN_STREAK_MANY;
	if (!rapid && !many)
	{
		return;
	}
	// That many: worth seeing from the moment the mask came until it went.
	m.from = many ? on : m.linkAt[0];
	m.to = many ? off : m.linkAt[m.links - 1];
	m.onto = (s16)SpecialNights_PlaceAt(t, m.to, who);
	m.score = 26.0f + 10.0f * (float)(m.links - SN_STREAK_LEAST) + 5.0f * (float)people - (rapid ? 0.0f : 4.0f);
	// It stands for the single hits that it is made of.
	s32 kept = 0;
	for (s32 i = 0; i < t->moments; i++)
	{
		const struct SpecialNightsMoment *o = &t->moment[i];
		const b32 strike = (o->kind == SN_MOMENT_STRIKE) && (o->who == who);
		const b32 mishap = (o->kind == SN_MOMENT_CHAIN) && (o->links == 1) && (o->linkBy[0] == who);
		const b32 several = (o->kind == SN_MOMENT_TOGETHER) && (o->who == who) && (o->other == SN_HIT_MASK);
		if ((several || ((strike || mishap) && (o->link[0] == SN_HIT_MASK))) && (o->from >= on) && (o->from <= off))
		{
			m.score = fmaxf(m.score, o->score + 1.0f);
			continue;
		}
		t->moment[kept++] = *o;
	}
	t->moments = kept;
	SpecialNights_AddMoment(t, &m);
}

internal void SpecialNights_FindStreaks(struct SpecialNightsTape *t, s32 who)
{
	s32 on = -1;
	for (s32 f = 0; f <= t->frames; f++)
	{
		const b32 masked = (f < t->frames) && ((SpecialNights_PathAt(t, f, who)->flags & SN_PATH_MASK) != 0);
		if (masked && (on < 0))
		{
			on = f;
		}
		else if (!masked && (on >= 0))
		{
			SpecialNights_MaskStreak(t, who, on, f);
			on = -1;
		}
	}
}

// Rockets, bombs and orbs that ended on something their victim had put in the way.
internal void SpecialNights_FindBlocks(struct SpecialNightsTape *t)
{
	for (s32 i = 0; i < t->flights; i++)
	{
		const struct SpecialNightsFlight *shot = &t->flight[i];
		s32 who = SN_HIT_TRACK, with = SN_HIT_NONE, other = 0, age = 0;
		if (SpecialNights_LiesInWait(shot->weapon) || (shot->owner >= SN_WORLD_KARTS) || (shot->to >= t->frames - 3) ||
		    SpecialNights_HitAround(t, SN_HIT_TRACK, shot->owner, shot->to - 2, shot->to + 4))
		{
			continue;
		}
		for (s32 k = 0; k < t->flights; k++)
		{
			const struct SpecialNightsFlight *o = &t->flight[k];
			if ((k != i) && (o->owner != shot->owner) && (o->owner < SN_WORLD_KARTS) && (o->to >= shot->to - 2) && (o->to <= shot->to + 2) &&
			    (SpecialNights_LiesInWait(o->weapon) || ((o->weapon == SN_HIT_BOMB) && (shot->weapon == SN_HIT_ROCKET))) &&
			    (SpecialNights_Apart(o->end, shot->end) < (float)SN_FLIGHT_MEET))
			{
				who = o->owner;
				with = o->weapon;
				other = k + 1;
				age = shot->to - o->from;
			}
		}
		for (s32 k = 0; (who == SN_HIT_TRACK) && (k < SN_WORLD_KARTS); k++)
		{
			const struct SpecialNightsPathPoint *p = SpecialNights_PathAt(t, shot->to - 1, k);
			if ((k != shot->owner) && ((p->flags & (SN_PATH_THERE | SN_PATH_SHIELD)) == (SN_PATH_THERE | SN_PATH_SHIELD)) &&
			    (SpecialNights_Apart(p->pos, shot->end) < (float)SN_FLIGHT_MEET))
			{
				who = k;
				with = SN_HIT_SHIELD;
			}
		}
		// Whoever is blown up by their own crate has stopped nothing.
		if (!SpecialNights_IsPerson(t, who) || SpecialNights_HitAround(t, who, SN_HIT_TRACK, shot->to - 4, shot->to + 12))
		{
			continue;
		}
		const b32 hunted = (SpecialNights_PathAt(t, shot->to - 4, who)->flags & SN_PATH_HUNTED) != 0;
		if (!hunted && (age > 6 * SN_SECOND))
		{
			continue; // it just happened to lie there
		}
		struct SpecialNightsMoment m = {0};
		m.kind = SN_MOMENT_BLOCK;
		m.who = (u8)who;
		m.whom = shot->owner;
		m.links = 1;
		m.link[0] = shot->weapon;
		m.link[1] = (u8)with;
		m.linkBy[0] = shot->owner;
		m.linkAt[0] = m.from = m.to = shot->to + 1;
		m.onto = (s16)SpecialNights_PlaceAt(t, shot->to, who);
		m.flight = (s16)(i + 1);
		m.other = (s16)other;
		// The later it was dropped, the better.
		m.score = 11.0f + (hunted ? 3.0f : 0.0f) + (SpecialNights_IsPerson(t, m.whom) ? 6.0f : 0.0f) + ((m.onto == 0) ? 4.0f : 0.0f);
		m.score += (other == 0) ? 1.0f : ((age < 2 * SN_SECOND) ? 6.0f : ((age < 6 * SN_SECOND) ? 2.0f : -5.0f));
		SpecialNights_AddMoment(t, &m);
	}
}

internal s32 SpecialNights_FinishFrame(const struct SpecialNightsTape *t, s32 who)
{
	for (s32 i = 0; i < t->events; i++)
	{
		if ((t->event[i].kind == SN_EVENT_FINISH) && (t->event[i].who == who))
		{
			return t->event[i].frame;
		}
	}
	return -1;
}

internal void SpecialNights_FindPasses(struct SpecialNightsTape *t, s32 who)
{
	const s32 finish = SpecialNights_FinishFrame(t, who);
	const s32 end = (finish >= 0) ? finish : (t->frames - 1);
	s32 lights = 0; // the frame in which the race got going
	for (; (lights < end) && (SpecialNights_PathAt(t, lights, who)->state == KS_ENGINE_REVVING); lights++)
	{
	}
	for (s32 f = lights + SN_MOMENT_GRID; f < end;)
	{
		s32 to = f + SN_PASSES_WINDOW;
		to = (to < end) ? to : end;
		const s32 gain = SpecialNights_PlaceAt(t, f, who) - SpecialNights_PlaceAt(t, to, who);
		const b32 sprint = (finish >= 0) && (to == end);
		const s32 onto = SpecialNights_PlaceAt(t, to, who);
		if ((gain < 2) && !(sprint && (gain == 1) && (onto == 0)))
		{
			f += 2;
			continue;
		}
		// Only as long as it took.
		s32 from = f;
		while ((from < to) && (SpecialNights_PlaceAt(t, from + 1, who) == SpecialNights_PlaceAt(t, f, who)))
		{
			from++;
		}
		s32 last = to;
		while ((last > from) && (SpecialNights_PlaceAt(t, last - 1, who) == onto))
		{
			last--;
		}
		struct SpecialNightsMoment m = {0};
		m.kind = SN_MOMENT_PASSES;
		m.who = (u8)who;
		m.whom = SN_HIT_TRACK;
		m.from = from + 1;
		m.to = last;
		m.places = (s16)gain;
		m.onto = (s16)onto;
		s32 best = SpecialNights_PlaceAt(t, from, who);
		for (s32 k = from; k <= last; k++)
		{
			const s32 place = SpecialNights_PlaceAt(t, k, who);
			if (place < best)
			{
				best = place;
				if (m.links < SN_MOMENT_LINKS)
				{
					m.linkAt[m.links++] = k;
				}
				// Who was passed: whoever has the place now.
				for (s32 i = 0; i < SN_WORLD_KARTS; i++)
				{
					if ((i != who) && ((SpecialNights_PathAt(t, k, i)->flags & SN_PATH_THERE) != 0) && (SpecialNights_PlaceAt(t, k, i) == place + 1) &&
					    (SpecialNights_IsPerson(t, i) || (m.whom == SN_HIT_TRACK)))
					{
						m.whom = (u8)i;
					}
				}
			}
		}
		m.score = 6.0f * (float)gain + (float)(SN_PASSES_WINDOW - (last - from)) / 20.0f + ((onto == 0) ? 6.0f : 0.0f) +
		          (SpecialNights_IsPerson(t, m.whom) ? 3.0f : 0.0f);
		m.score += sprint ? 9.0f : 0.0f;
		SpecialNights_AddMoment(t, &m);
		f = to + 1;
	}
}

// Ticks since the lights at which somebody crossed the line, in fractions of a frame.
internal float SpecialNights_CrossedAt(const struct SpecialNightsTapeEvent *e)
{
	return ((float)e->frame - 1.0f + (float)e->value / 1000.0f) * 32.0f;
}

// Which place somebody came in, from 0.
internal s32 SpecialNights_FinishPlace(const struct SpecialNightsTape *t, s32 who)
{
	s32 place = 0;
	for (s32 i = 0; (i < t->events) && ((t->event[i].kind != SN_EVENT_FINISH) || (t->event[i].who != who)); i++)
	{
		place += t->event[i].kind == SN_EVENT_FINISH;
	}
	return place;
}

// Between the players: how close the computer's karts were is nobody's business. And one of
// two bots in players' seats, right behind each other, isn't either.
internal void SpecialNights_FindCloseFinishes(struct SpecialNightsTape *t)
{
	const struct SpecialNightsTapeEvent *last = NULL;
	struct SpecialNightsMoment m = {0};
	for (s32 i = 0; i <= t->events; i++)
	{
		const struct SpecialNightsTapeEvent *e = (i < t->events) ? &t->event[i] : NULL;
		if ((e != NULL) && ((e->kind != SN_EVENT_FINISH) || (e->who >= t->info.humans)))
		{
			continue;
		}
		const b32 matters = (e != NULL) && (last != NULL) && (SpecialNights_IsPerson(t, e->who) || SpecialNights_IsPerson(t, last->who));
		const float gap = matters ? (SpecialNights_CrossedAt(e) - SpecialNights_CrossedAt(last)) : 1e9f;
		if ((gap > SN_CLOSE_TICKS) && (m.links > 1))
		{
			m.score = 24.0f + 3.0f * (float)(m.links - 2) - 40.0f * m.gap + ((m.onto == 0) ? 6.0f : 0.0f);
			SpecialNights_AddMoment(t, &m);
		}
		if (e == NULL)
		{
			break;
		}
		if (gap > SN_CLOSE_TICKS)
		{
			memset(&m, 0, sizeof(m));
			m.kind = SN_MOMENT_CLOSE;
			m.who = e->who;
			m.whom = SN_HIT_TRACK;
			m.from = e->frame;
			m.onto = (s16)SpecialNights_FinishPlace(t, e->who);
			m.gap = 1.0f;
		}
		else
		{
			m.gap = fminf(m.gap, gap / 960.0f);
			m.whom = (m.whom == SN_HIT_TRACK) ? e->who : m.whom;
		}
		m.to = e->frame;
		if (m.links < SN_MOMENT_LINKS)
		{
			m.link[m.links] = e->who;
			m.linkAt[m.links++] = e->frame;
		}
		last = e;
	}
}

internal void SpecialNights_FindLeads(struct SpecialNightsTape *t, s32 who)
{
	const s32 finish = SpecialNights_FinishFrame(t, who);
	const s32 end = (finish >= 0) ? finish : (t->frames - 1);
	s32 taken = -1;
	for (s32 f = SN_MOMENT_GRID + 3 * SN_SECOND; f < end; f++)
	{
		if ((SpecialNights_PlaceAt(t, f, who) == 0) && (SpecialNights_PlaceAt(t, f - 1, who) == 1))
		{
			taken = f;
		}
		else if (SpecialNights_PlaceAt(t, f, who) != 0)
		{
			taken = -1;
		}
	}
	if (taken < 0)
	{
		return;
	}
	struct SpecialNightsMoment m = {0};
	m.kind = SN_MOMENT_LEAD;
	m.who = (u8)who;
	m.whom = SN_HIT_TRACK;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if ((SpecialNights_PathAt(t, taken, i)->flags & SN_PATH_THERE) && (SpecialNights_PlaceAt(t, taken, i) == 1))
		{
			m.whom = (u8)i;
		}
	}
	m.from = m.to = m.linkAt[0] = taken;
	m.links = 1;
	m.places = 1;
	// The lead that won the race, taken late: that counts.
	m.score = 6.0f + ((finish >= 0) ? 4.0f : 0.0f) + 8.0f * (float)taken / (float)end;
	SpecialNights_AddMoment(t, &m);
}

internal void SpecialNights_FindFlights(struct SpecialNightsTape *t, s32 who)
{
	struct SpecialNightsMoment best = {0};
	s32 start = -1;
	s32 top = 0;
	for (s32 f = 1; f < t->frames; f++)
	{
		const struct SpecialNightsPathPoint *p = SpecialNights_PathAt(t, f, who);
		const b32 flying = ((p->flags & (SN_PATH_ON_ROAD | SN_PATH_FINISHED)) == 0) && ((p->state == KS_NORMAL) || (p->state == KS_DRIFTING));
		if (flying && (start < 0))
		{
			start = f;
			top = p->pos[1];
		}
		top = (flying && (p->pos[1] > top)) ? p->pos[1] : top;
		if (!flying && (start >= 0))
		{
			const s32 frames = f - start;
			if (((p->flags & SN_PATH_ON_ROAD) != 0) && (frames > best.to - best.from))
			{
				best.from = start;
				best.to = f;
				best.depth = top - p->pos[1];
			}
			start = -1;
		}
	}
	if (best.to - best.from < SN_SECOND)
	{
		return;
	}
	best.kind = SN_MOMENT_FLIGHT;
	best.who = (u8)who;
	best.whom = SN_HIT_TRACK;
	best.links = 1;
	best.linkAt[0] = (best.from + best.to) / 2;
	best.onto = (s16)SpecialNights_PlaceAt(t, best.to, who);
	best.score = 1.0f + fminf(6.0f, (float)(best.to - best.from) / 12.0f);
	SpecialNights_AddMoment(t, &best);
}

internal b32 SpecialNights_FindMoments(struct SpecialNightsTape *t)
{
	if (t->moment != NULL)
	{
		return true;
	}
	if (!SpecialNights_TapePaths(t))
	{
		return false;
	}
	t->moment = (struct SpecialNightsMoment *)calloc(SN_MOMENT_MOST, sizeof(*t->moment));
	t->moments = 0;
	if (t->moment == NULL)
	{
		return false;
	}
	SpecialNights_FindCloseFinishes(t);
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if (SpecialNights_IsPerson(t, i) && ((SpecialNights_PathAt(t, 0, i)->flags & SN_PATH_THERE) != 0))
		{
			SpecialNights_FindChains(t, i);
			SpecialNights_FindPasses(t, i);
			SpecialNights_FindLeads(t, i);
			SpecialNights_FindFlights(t, i);
		}
	}
	SpecialNights_FindStrikes(t);
	SpecialNights_FindBlocks(t);
	SpecialNights_FindCrates(t);
	SpecialNights_FindTogether(t);
	SpecialNights_FindFires(t);
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if (SpecialNights_IsPerson(t, i))
		{
			SpecialNights_FindStreaks(t, i);
		}
	}
	return true;
}

// ------------------------------------------------------------------- choosing

struct SpecialNightsPick
{
	struct SpecialNightsTape *tape;
	s32 race;
	struct SpecialNightsMoment moment;
};

internal b32 SpecialNights_MomentHas(const struct SpecialNightsMoment *m, s32 who)
{
	return (m->who == who) || (m->whom == who);
}

// The best of several races, at most `most` of them, in the order they happened.
internal s32 SpecialNights_PickMoments(struct SpecialNightsTape *const *tape, s32 tapes, struct SpecialNightsPick *out, s32 most)
{
	s32 picked = 0;
	while (picked < most)
	{
		struct SpecialNightsPick best = {0};
		float bestWorth = 0.0f;
		for (s32 r = 0; r < tapes; r++)
		{
			if ((tape[r] == NULL) || !SpecialNights_FindMoments(tape[r]))
			{
				continue;
			}
			for (s32 i = 0; i < tape[r]->moments; i++)
			{
				const struct SpecialNightsMoment *m = &tape[r]->moment[i];
				float worth = m->score;
				b32 starSeen = false;
				for (s32 p = 0; p < picked; p++)
				{
					const struct SpecialNightsMoment *o = &out[p].moment;
					const b32 together = (out[p].race == r) && (m->from < o->to + 2 * SN_SECOND) && (o->from < m->to + 2 * SN_SECOND);
					if (together && (SpecialNights_MomentHas(o, m->who) || SpecialNights_MomentHas(o, m->whom)))
					{
						worth = 0.0f; // it has been shown
					}
					starSeen |= o->who == m->who;
					worth *= (o->who == m->who) ? 0.6f : 1.0f;
					worth *= (o->kind == m->kind) ? 0.8f : 1.0f;
				}
				// The best come first; after that, those who were not in it yet.
				worth *= (!starSeen && (picked >= 2)) ? 2.5f : 1.0f;
				if (worth > bestWorth)
				{
					bestWorth = worth;
					best.tape = tape[r];
					best.race = r;
					best.moment = *m;
				}
			}
		}
		if (bestWorth < 5.0f)
		{
			break;
		}
		out[picked++] = best;
	}
	for (s32 i = 1; i < picked; i++)
	{
		const struct SpecialNightsPick p = out[i];
		s32 k = i;
		for (; (k > 0) && ((out[k - 1].race > p.race) || ((out[k - 1].race == p.race) && (out[k - 1].moment.from > p.moment.from))); k--)
		{
			out[k] = out[k - 1];
		}
		out[k] = p;
	}
	return picked;
}

#endif
