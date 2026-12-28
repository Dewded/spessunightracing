// Plays whole evenings with game/SpecialNightsDraw.c: every round has every
// line-up exactly once, and who waited plays next.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
typedef int b32;
#define internal static
#define true     1
#define false    0
#ifndef CTR_NATIVE
#define CTR_NATIVE
#endif
#include "../game/SpecialNightsDraw.c"

static int s_failed;

static void Check(int ok, const char *what, int people, int seats, unsigned seed, int cup)
{
	if (!ok)
	{
		printf("FAILED: %s (%d people, %d seats, seed %u, cup %d)\n", what, people, seats, seed, cup);
		s_failed++;
	}
}

// Returns how many times somebody had to wait although a seat could have been theirs.
static int Evening(int people, int seats, unsigned seed, int rounds, int *mostWaited)
{
	static u32 played[SN_DRAW_MAX_LINEUPS + 1];
	struct SpecialNightsDraw draw;
	const int lineups = SpecialNights_DrawLineups(people, seats);
	int leftOut = 0;

	memset(&draw, 0, sizeof(draw));
	draw.present = (1u << people) - 1;
	draw.seats = seats;
	draw.played = played;
	draw.random = seed * 7919u + 1;
	for (int cup = 0; cup < lineups * rounds; cup++)
	{
		b32 newRound;
		const u32 next = SpecialNights_DrawNext(&draw, &newRound);
		const int waiting = people - SpecialNights_DrawBits(draw.last);

		Check(SpecialNights_DrawBits(next) == seats && (next & ~draw.present) == 0, "a full line-up of people who are here", people, seats, seed, cup);
		Check(newRound == (cup > 0 && cup % lineups == 0), "a round is as long as there are line-ups", people, seats, seed, cup);
		if (newRound)
		{
			draw.numPlayed = 0;
		}
		for (int i = 0; i < draw.numPlayed; i++)
		{
			Check(played[i] != next, "no line-up twice in a round", people, seats, seed, cup);
		}
		if (cup > 0)
		{
			leftOut += (waiting < seats ? waiting : seats) - SpecialNights_DrawComeIn(draw.present, draw.last, next);
		}
		for (int p = 0; p < people; p++)
		{
			draw.waited[p] = ((next >> p) & 1) ? 0 : (u8)(draw.waited[p] + 1);
			if (draw.waited[p] > *mostWaited)
			{
				*mostWaited = draw.waited[p];
			}
		}
		played[draw.numPlayed++] = next;
		draw.last = next;
	}
	return leftOut;
}

int main(void)
{
	int firsts[16] = {0};

	for (int seats = 1; seats <= 4; seats++)
	{
		for (int people = seats + 1; people <= 8; people++)
		{
			int leftOut = 0, mostWaited = 0;
			const int seeds = 12;
			for (unsigned seed = 1; seed <= (unsigned)seeds; seed++)
			{
				leftOut += Evening(people, seats, seed, 2, &mostWaited);
			}
			printf("%d people, %d seats: %3d line-ups, waited twice %.2f times a round, at most %d cups in a row\n", people, seats,
			       SpecialNights_DrawLineups(people, seats), leftOut / (2.0 * seeds), mostWaited);
			if (people < 2 * seats)
			{
				Check(leftOut == 0, "who waited plays next", people, seats, 0, 0);
				Check(mostWaited == 1, "nobody waits twice in a row", people, seats, 0, mostWaited);
			}
			else if (people == 2 * seats)
			{
				// The two halves can't swap for ever: every second cup one person at most waits twice.
				Check(leftOut <= seeds * 2 * SpecialNights_DrawLineups(people, seats) / 2 + seeds, "few wait twice", people, seats, 0, 0);
			}
			// Even at the end of a round nobody waits much longer than it takes for all to have a turn.
			Check(mostWaited <= (people - 1) / seats + 3 && leftOut <= seeds * 2 * SpecialNights_DrawLineups(people, seats), "nobody waits for long", people,
			      seats, 0, mostWaited);
		}
	}

	// The first cup is anybody's: over many evenings each of the 15 line-ups of 6 people comes up.
	for (unsigned seed = 1; seed <= 600; seed++)
	{
		struct SpecialNightsDraw draw = {.present = 0x3f, .seats = 4, .random = seed * 2654435761u};
		b32 newRound;
		const u32 out = 0x3f & ~SpecialNights_DrawNext(&draw, &newRound);
		int index = 0;
		for (u32 mask = 1; mask < out; mask++)
		{
			index += SpecialNights_DrawBits(mask) == 2;
		}
		firsts[index]++;
	}
	for (int i = 0; i < 15; i++)
	{
		Check(firsts[i] >= 15 && firsts[i] <= 75, "the first draw favours nobody", 6, 4, (unsigned)i, firsts[i]);
	}

	// Somebody goes home, somebody arrives: still a full line-up, and whoever waited is in.
	{
		u32 played[2] = {0x0f, 0x33};
		struct SpecialNightsDraw draw = {.present = 0x5d, .seats = 4, .last = 0x33, .played = played, .numPlayed = 2, .random = 99};
		b32 newRound;
		const u32 next = SpecialNights_DrawNext(&draw, &newRound);
		Check(SpecialNights_DrawBits(next) == 4 && (next & ~0x5du) == 0 && (next & 0x4c) == 0x4c, "people come and go", 5, 4, 99, 2);
		draw.present = 0x05;
		Check(SpecialNights_DrawNext(&draw, &newRound) == 0x05, "two left: both drive", 2, 4, 99, 2);
	}

	printf(s_failed ? "%d checks failed\n" : "all good\n", s_failed);
	return s_failed != 0;
}
