// Special Nights: who drives the next cup of a Spessu Night (native builds only).
//
// People are bits of a mask. Whoever waited plays next, as many as there are
// seats for; who makes room is drawn at random. Within a round no line-up comes
// twice, so a round is over when every possible line-up has had its cup.
//
// Drawing at random alone runs into dead ends: with five people and three seats
// the last line-ups of a round can be ones where somebody has to wait twice. So
// a line-up is only drawn if the rest of the round can still be played out from
// it. With as many people waiting as driving that is never possible for long
// (the two groups would swap forever); then as few as possible wait twice. With
// more people waiting than driving, whoever waited longest comes first.
//
// Nothing here knows about the game: tests/special_nights_draw_test.c builds
// this file on its own.

#if defined(CTR_NATIVE)

#define SN_DRAW_MAX_PEOPLE   16
#define SN_DRAW_MAX_SEATS    4
#define SN_DRAW_MAX_LINEUPS  1820 // 4 out of 16
#define SN_DRAW_PLAN_LINEUPS 64   // a round with this many left or fewer is planned to its end
#define SN_DRAW_PLAN_STEPS   20000

struct SpecialNightsDraw
{
	u32 present;                   // who is here
	s32 seats;                     // how many drive at once
	u32 last;                      // who drove the last cup, 0 before the first
	const u32 *played;             // the line-ups this round has had
	s32 numPlayed;                 //
	u8 waited[SN_DRAW_MAX_PEOPLE]; // cups each has sat out in a row
	u32 random;                    // any number but 0; moves on with every draw
};

struct SpecialNightsPlan
{
	u64 next[SN_DRAW_PLAN_LINEUPS]; // which line-ups may follow each
	s32 steps;
};

internal s32 SpecialNights_DrawBits(u64 mask)
{
	s32 count = 0;
	for (; mask != 0; mask &= mask - 1)
	{
		count++;
	}
	return count;
}

internal u32 SpecialNights_DrawRandom(u32 *state, u32 below)
{
	u32 x = (*state != 0) ? *state : 0x5eed1e55u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*state = x;
	return (below != 0) ? (x >> 4) % below : 0;
}

// How many line-ups there are with this many people and seats.
s32 SpecialNights_DrawLineups(s32 people, s32 seats)
{
	s32 count = 1;
	if ((seats < 0) || (seats > people))
	{
		return 0;
	}
	for (s32 i = 1; i <= seats; i++)
	{
		count = count * (people - seats + i) / i;
	}
	return count;
}

// Of those who sat out `from`, how many drive in `to`.
internal s32 SpecialNights_DrawComeIn(u32 present, u32 from, u32 to)
{
	return SpecialNights_DrawBits(to & present & ~from);
}

// Can every line-up in `left` be played, each once, starting after `at`?
internal b32 SpecialNights_DrawPlan(struct SpecialNightsPlan *plan, s32 at, u64 left)
{
	u64 options = plan->next[at] & left;
	if (left == 0)
	{
		return true;
	}
	if (++plan->steps > SN_DRAW_PLAN_STEPS)
	{
		return false;
	}
	// The one with the fewest ways on goes first: it is the one that gets stuck later.
	while (options != 0)
	{
		s32 best = -1, bestWays = 0;
		for (s32 i = 0; i < SN_DRAW_PLAN_LINEUPS; i++)
		{
			if (((options >> i) & 1) != 0)
			{
				const s32 ways = SpecialNights_DrawBits(plan->next[i] & left & ~((u64)1 << i));
				if ((best < 0) || (ways < bestWays))
				{
					best = i;
					bestWays = ways;
				}
			}
		}
		options &= ~((u64)1 << best);
		if (SpecialNights_DrawPlan(plan, best, left & ~((u64)1 << best)))
		{
			return true;
		}
	}
	return false;
}

// The next line-up. newRound says that the last one was the end of a round (and
// the caller then starts a new list of what was played).
u32 SpecialNights_DrawNext(struct SpecialNightsDraw *draw, b32 *newRound)
{
	static u32 left[SN_DRAW_MAX_LINEUPS];
	static u32 good[SN_DRAW_MAX_LINEUPS];
	static struct SpecialNightsPlan plan;
	const u32 present = draw->present & 0xffffu;
	const u32 last = draw->last & present;
	const s32 people = SpecialNights_DrawBits(present);
	const s32 seats = (draw->seats < SN_DRAW_MAX_SEATS) ? draw->seats : SN_DRAW_MAX_SEATS;
	const s32 waiting = people - SpecialNights_DrawBits(last);
	s32 numLeft = 0, numGood = 0, best = -1;
	s32 toCome[SN_DRAW_MAX_PEOPLE] = {0};

	*newRound = false;
	if ((people == 0) || (seats <= 0))
	{
		return 0;
	}
	if (people <= seats)
	{
		return present; // everybody drives, there is nothing to draw
	}

	for (s32 pass = 0; (pass < 2) && (numLeft == 0); pass++)
	{
		*newRound = (pass == 1);
		for (u32 mask = 1; mask <= present; mask++)
		{
			b32 had = ((mask & ~present) != 0) || (SpecialNights_DrawBits(mask) != seats);
			for (s32 i = 0; !had && (pass == 0) && (i < draw->numPlayed); i++)
			{
				had = (draw->played[i] == mask);
			}
			if (!had && (numLeft < SN_DRAW_MAX_LINEUPS))
			{
				left[numLeft++] = mask;
			}
		}
	}

	// How many line-ups of this round each still has to come: at its end nobody should be left with most of them.
	for (s32 i = 0; i < numLeft; i++)
	{
		for (s32 p = 0; p < SN_DRAW_MAX_PEOPLE; p++)
		{
			toCome[p] += (left[i] >> p) & 1;
		}
	}

	// Those that let the most people in who waited. With more waiting than there are seats, of those the ones
	// that end the longest waits, and then the ones with the people who have the most cups to come.
	for (s32 i = 0; i < numLeft; i++)
	{
		s32 worth = SpecialNights_DrawComeIn(present, last, left[i]) * 0x100000;
		if ((last != 0) && (waiting > seats))
		{
			for (s32 p = 0; p < SN_DRAW_MAX_PEOPLE; p++)
			{
				worth += (((left[i] >> p) & 1) != 0) ? 4 * draw->waited[p] * draw->waited[p] + toCome[p] : 0;
			}
		}
		if (worth > best)
		{
			best = worth;
			numGood = 0;
		}
		if (worth == best)
		{
			good[numGood++] = left[i];
		}
	}

	for (s32 i = numGood - 1; i > 0; i--)
	{
		const s32 other = (s32)SpecialNights_DrawRandom(&draw->random, (u32)i + 1);
		const u32 swap = good[i];
		good[i] = good[other];
		good[other] = swap;
	}

	// The first from which the round can be played out without anybody waiting twice.
	if ((waiting <= seats) && (best == waiting * 0x100000) && (numLeft <= SN_DRAW_PLAN_LINEUPS))
	{
		const u64 all = (numLeft == 64) ? ~(u64)0 : (((u64)1 << numLeft) - 1);
		const s32 mustCome = people - seats;
		for (s32 i = 0; i < numLeft; i++)
		{
			plan.next[i] = 0;
			for (s32 k = 0; k < numLeft; k++)
			{
				if ((k != i) && (SpecialNights_DrawComeIn(present, left[i], left[k]) == mustCome))
				{
					plan.next[i] |= (u64)1 << k;
				}
			}
		}
		for (s32 g = 0; g < numGood; g++)
		{
			for (s32 i = 0; i < numLeft; i++)
			{
				if (left[i] == good[g])
				{
					plan.steps = 0;
					if (SpecialNights_DrawPlan(&plan, i, all & ~((u64)1 << i)))
					{
						return good[g];
					}
				}
			}
		}
	}
	return good[0];
}

#endif
