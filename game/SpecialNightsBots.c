#include <common.h>

// Special Nights: a Spessu Night with bots in the empty seats (native builds only).
//
// For trying the evening out alone. Everything is as on a real night, four names on
// one split screen, but a seat without a person is driven by the game's own AI. Such
// a night has a database of its own, so that nobody's statistics or Elo change.
//
// The game's demo mode does the same with the players' karts, and every kart that has
// crossed the finish line is driven on that way.

#if defined(CTR_NATIVE)

global_variable u32 s_snBotSeats; // a bit for every controller nobody holds, for the cup being driven

// The night's cup is set up or driven, and nobody sits in this seat.
b32 SpecialNights_BotSeat(s32 seat)
{
	return s_snBotNight && s_snEveningCup && (seat >= 0) && (seat < SPECIAL_NIGHTS_PLAYER_COUNT) && (((s_snBotSeats >> seat) & 1) != 0) &&
	       !SpecialNights_OnStage();
}

// Where everybody has to press something. Of four bots the first waits for somebody to do it.
b32 SpecialNights_BotSeatReady(s32 seat)
{
	return SpecialNights_BotSeat(seat) && !((seat == 0) && (s_snBotSeats == (1u << SPECIAL_NIGHTS_PLAYER_COUNT) - 1));
}

// The karts stand on the grid.
void SpecialNights_BotSeatsStart(struct GameTracker *gGT)
{
	if (((gGT->gameMode1 & (MAIN_MENU | GAME_CUTSCENE | ADVENTURE_ARENA | BATTLE_MODE)) != 0) || !SpecialNights_InStatsCup(gGT))
	{
		return;
	}
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *d = gGT->drivers[i];
		if ((d == NULL) || !SpecialNights_BotSeat(i))
		{
			continue;
		}
		BOTS_Driver_Convert(d);
		if ((d->actionsFlagSet & ACTION_BOT) != 0)
		{
			// As the other AI racers: it also says when each of them gets going. A player's
			// kart is made a player's again by it.
			BOTS_GotoStartingLine(d);
			d->instSelf->thread->funcThTick = BOTS_ThTick_Drive;
		}
	}
}

// A person's kart carries its own clock, which stands still in a bot's hands.
void SpecialNights_BotSeatsClock(struct GameTracker *gGT)
{
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *d = gGT->drivers[i];
		if ((d != NULL) && SpecialNights_BotSeat(i) && ((d->actionsFlagSet & ACTION_RACE_FINISHED) == 0))
		{
			d->timeElapsedInRace = gGT->elapsedEventTime;
		}
	}
}

#endif
