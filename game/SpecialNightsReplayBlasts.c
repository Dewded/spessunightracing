#include <common.h>

// Special Nights replays, part 14: one thing that gets several, and crates that are carried
// to somebody (native builds only).
//
// A TNT crate sits on a head for three seconds before it goes off, and takes along whoever
// is near. If it was shaken off, it goes off where it lands. The computer's drivers have no
// highlights of their own, but one that brings its crate to a player is worth it.

#if defined(CTR_NATIVE)

#include <math.h>
#include <string.h>

#define SN_BLAST_REACH 650.0f // units: more than any blast's, for karts that move on
#define SN_BLAST_WIDE  5      // frames within which one blast gets everybody
#define SN_MASK_WIDE   15     // frames within which somebody with a mask runs over two at once
#define SN_CRATE_CATCH 10     // frames around the one in which a crate jumped onto a head

// The crate jumped onto the head of whoever it was over for a while.
internal b32 SpecialNights_CrateWorn(const struct SpecialNightsTape *t, const struct SpecialNightsFlight *fl)
{
	for (s32 i = 0; (fl->weapon == SN_HIT_TNT) && (fl->carrier < SN_WORLD_KARTS) && (i < t->events); i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind == SN_EVENT_HIT) && (e->with == SN_HIT_TNT) && (e->who == fl->carrier) && (abs(e->frame - fl->caught) <= SN_CRATE_CATCH))
		{
			return true;
		}
	}
	return false;
}

// A crate jumping onto a head counts as a hit too, but hurts nobody yet.
internal b32 SpecialNights_IsCatch(const struct SpecialNightsTape *t, const struct SpecialNightsTapeEvent *e)
{
	for (s32 i = 0; (e->with == SN_HIT_TNT) && (e->by >= SN_WORLD_KARTS) && (i < t->flights); i++)
	{
		const struct SpecialNightsFlight *fl = &t->flight[i];
		if ((fl->weapon == SN_HIT_TNT) && (fl->carrier == e->who) && (abs(e->frame - fl->caught) <= SN_CRATE_CATCH))
		{
			return true;
		}
	}
	return false;
}

internal s32 SpecialNights_CountPeople(const struct SpecialNightsTape *t, u32 karts)
{
	s32 people = 0;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		people += ((karts >> i) & 1) && SpecialNights_IsPerson(t, i);
	}
	return people;
}

// The one of them whom it cost most; people first. SN_HIT_TRACK: there is nobody.
internal s32 SpecialNights_WorstOff(const struct SpecialNightsTape *t, u32 karts, s32 frame)
{
	s32 worst = SN_HIT_TRACK;
	s32 most = -1;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if (((karts >> i) & 1) != 0)
		{
			const s32 cost = SpecialNights_PlacesLost(t, i, frame - 5, frame, frame + 3 * SN_SECOND) + (SpecialNights_IsPerson(t, i) ? 100 : 0);
			if (cost > most)
			{
				most = cost;
				worst = i;
			}
		}
	}
	return worst;
}

// A moment stands for the smaller ones that it is made of: they go. Returns the best score
// that one of them had. karts: whose hits with this weapon it is about.
internal float SpecialNights_Absorb(struct SpecialNightsTape *t, u32 karts, s32 weapon, s32 from, s32 to)
{
	float best = 0.0f;
	s32 kept = 0;
	for (s32 i = 0; i < t->moments; i++)
	{
		const struct SpecialNightsMoment *o = &t->moment[i];
		const s32 victim = (o->kind == SN_MOMENT_STRIKE) ? o->whom : o->who;
		if (((o->kind == SN_MOMENT_STRIKE) || (o->kind == SN_MOMENT_CHAIN)) && (victim < SN_WORLD_KARTS) && (((karts >> victim) & 1) != 0) &&
		    (o->link[0] == weapon) && (o->from >= from) && (o->to <= to))
		{
			best = fmaxf(best, o->score);
			continue;
		}
		t->moment[kept++] = *o;
	}
	t->moments = kept;
	return best;
}

// Everybody whom the blast of a crate got, but for the one who wore it.
internal u32 SpecialNights_CrateVictims(const struct SpecialNightsTape *t, const struct SpecialNightsFlight *fl)
{
	u32 victims = 0;
	for (s32 i = 0; i < t->events; i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind == SN_EVENT_HIT) && (e->with == SN_HIT_TNT) && (e->who != fl->carrier) && (e->frame >= fl->to - 2) &&
		    (e->frame <= fl->to + SN_BLAST_WIDE) && (SpecialNights_Apart(SpecialNights_PathAt(t, e->frame, e->who)->pos, fl->end) < SN_BLAST_REACH) &&
		    !SpecialNights_IsCatch(t, e))
		{
			victims |= 1u << e->who;
		}
	}
	return victims;
}

// Crates that somebody took to somebody else on their head, or shook off onto them.
internal void SpecialNights_FindCrates(struct SpecialNightsTape *t)
{
	for (s32 i = 0; i < t->flights; i++)
	{
		const struct SpecialNightsFlight *fl = &t->flight[i];
		if (!SpecialNights_CrateWorn(t, fl))
		{
			continue;
		}
		const b32 shaken = (fl->off > 0) && (fl->off < fl->to - 2);
		const b32 person = SpecialNights_IsPerson(t, fl->carrier);
		const u32 victims = SpecialNights_CrateVictims(t, fl);
		const s32 people = SpecialNights_CountPeople(t, victims);
		const s32 blast = fl->to + 1;
		// A computer's driver is only shown when it carries the thing right to a player.
		if ((victims == 0) || (!person && (shaken || (people == 0))))
		{
			continue;
		}
		const s32 worst = SpecialNights_WorstOff(t, victims, blast);
		// Dropped by somebody, not one of the track's own crates.
		const s32 owner = (fl->caught - fl->from > SN_CRATE_CATCH) ? fl->owner : SN_HIT_TRACK;
		struct SpecialNightsMoment m = {0};
		m.kind = shaken ? SN_MOMENT_SHAKEN : SN_MOMENT_DELIVERY;
		m.who = person ? fl->carrier : (u8)worst;
		m.whom = person ? (u8)worst : fl->carrier;
		m.from = fl->caught;
		m.to = blast;
		m.flight = (s16)(i + 1);
		m.places = (s16)SpecialNights_PlacesLost(t, worst, blast - 5, blast, blast + 3 * SN_SECOND);
		m.onto = (s16)SpecialNights_PlaceAt(t, blast + 2 * SN_SECOND, m.who);
		for (s32 k = 0; k < SN_WORLD_KARTS; k++)
		{
			if ((((victims >> k) & 1) != 0) && (m.links < SN_MOMENT_LINKS))
			{
				m.link[m.links] = (u8)k;
				m.linkBy[m.links] = (u8)owner;
				m.linkAt[m.links++] = blast;
			}
		}
		m.score = shaken ? 20.0f : (person ? 18.0f : 34.0f);
		m.score += 9.0f * (float)(person ? people : (people - 1)) + 2.0f * (float)(m.links - people) + 4.0f * (float)((m.places > 5) ? 5 : m.places);
		// It comes back to the one who left it on the road: the best of all.
		m.score += (((victims >> owner) & 1) != 0) ? 10.0f : (SpecialNights_IsPerson(t, owner) ? 4.0f : 0.0f);
		m.score = fmaxf(m.score, SpecialNights_Absorb(t, victims | (1u << fl->carrier), SN_HIT_TNT, fl->caught - SN_CRATE_CATCH, blast + SN_SECOND) + 1.0f);
		SpecialNights_AddMoment(t, &m);
	}
}

// There is a clip about this very blast already.
internal b32 SpecialNights_CrateTold(const struct SpecialNightsTape *t, const struct SpecialNightsTapeEvent *e)
{
	for (s32 i = 0; (e->with == SN_HIT_TNT) && (i < t->moments); i++)
	{
		const struct SpecialNightsMoment *m = &t->moment[i];
		if (((m->kind == SN_MOMENT_DELIVERY) || (m->kind == SN_MOMENT_SHAKEN)) && (abs(e->frame - m->linkAt[0]) <= SN_BLAST_WIDE) &&
		    (SpecialNights_Apart(SpecialNights_PathAt(t, e->frame, e->who)->pos, t->flight[m->flight - 1].end) < SN_BLAST_REACH))
		{
			return true;
		}
	}
	return false;
}

// Two or more at once: with a bomb, a crate or a mask.
internal void SpecialNights_FindTogether(struct SpecialNightsTape *t)
{
	for (s32 i = 0; i < t->events; i++)
	{
		const struct SpecialNightsTapeEvent *first = &t->event[i];
		if ((first->kind != SN_EVENT_HIT) || (first->who == first->by) ||
		    ((first->with != SN_HIT_BOMB) && (first->with != SN_HIT_TNT) && (first->with != SN_HIT_NITRO) && (first->with != SN_HIT_MASK)) ||
		    SpecialNights_IsCatch(t, first) || SpecialNights_CrateTold(t, first))
		{
			continue;
		}
		const b32 mask = first->with == SN_HIT_MASK;
		const s16 *place = SpecialNights_PathAt(t, first->frame, first->who)->pos;
		struct SpecialNightsMoment m = {0};
		u32 victims = 0;
		s32 last = i;
		for (s32 k = i; (k < t->events) && (t->event[k].frame <= first->frame + (mask ? SN_MASK_WIDE : SN_BLAST_WIDE)); k++)
		{
			const struct SpecialNightsTapeEvent *e = &t->event[k];
			if ((e->kind != SN_EVENT_HIT) || (e->with != first->with) || (e->by != first->by) || (e->who == e->by) || (((victims >> e->who) & 1) != 0) ||
			    (m.links >= SN_MOMENT_LINKS) || SpecialNights_IsCatch(t, e) ||
			    (!mask && (SpecialNights_Apart(SpecialNights_PathAt(t, e->frame, e->who)->pos, place) > 2.0f * SN_BLAST_REACH)))
			{
				continue;
			}
			victims |= 1u << e->who;
			m.link[m.links] = e->who;
			m.linkBy[m.links] = e->by;
			m.linkAt[m.links++] = e->frame;
			last = k;
		}
		const s32 people = SpecialNights_CountPeople(t, victims);
		const b32 person = SpecialNights_IsPerson(t, first->by);
		if ((m.links < 2) || (!person && (people < 2)))
		{
			continue;
		}
		m.kind = SN_MOMENT_TOGETHER;
		m.other = first->with;
		m.who = person ? first->by : (u8)SpecialNights_WorstOff(t, victims, first->frame);
		m.whom = (u8)SpecialNights_WorstOff(t, victims & ~(1u << m.who), first->frame);
		m.from = first->frame;
		m.to = t->event[last].frame;
		m.flight = (s16)SpecialNights_FlightOfHit(t, first);
		m.onto = (s16)SpecialNights_PlaceAt(t, m.to + 2 * SN_SECOND, m.who);
		m.score = 12.0f + 9.0f * (float)people + 4.0f * (float)(m.links - people) + (person ? 4.0f : 0.0f);
		m.score = fmaxf(m.score, SpecialNights_Absorb(t, victims, first->with, m.from, m.to + SN_SECOND) + 4.0f);
		SpecialNights_AddMoment(t, &m);
		i = last;
	}
}

#endif
