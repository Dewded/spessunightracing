#include <common.h>

// Special Nights replays, part 7: the finish (native builds only).
//
// Who crossed the line first when two did it in the same frame is worked out from
// where they were before and after it, not from who holds which controller.
//
// When it gets really close, nobody is told who won: places, the ranking, times and
// the winner's confetti stay away from the moment it becomes a close call until
// everybody is over the line. Then the photo finish is shown, and only then the
// race ends.

#if defined(CTR_NATIVE)

#define SN_FINISH_SOON  2400.0f // ticks to the line, 2.5 s
#define SN_FINISH_TIGHT 576.0f  // between two of them to begin with, 0.6 s
#define SN_FINISH_LOOSE 960.0f  // and to stop
#define SN_FINISH_NEVER 1e9f
#define SN_FINISH_WAIT  120 // frames, for somebody who won't make it to the line
#define SN_FINISH_ROLL  24  // frames everybody rolls on before the replay
#define SN_FINISH_APART 20  // frames without a close call before places show again

global_variable struct
{
	b32 hidden;
	b32 close;      // so close that the replay has to tell
	b32 told;       // it has
	b32 crownWaits; // the winner's confetti
	u32 group;      // of karts whose places are a secret
	u32 forGood;    // of them, until the replay
	float part[8];  // of the frame in which they crossed the line
	float when[8];  // ticks: crossed, or will at this rate
	float speed[8]; // towards the line, a frame
	s32 left[8];    // to the line
	b32 leftKnown[8];
	s32 waited, rolled;
	s32 apart; // frames since it was last close
} s_snFinish;

internal b32 SpecialNights_StartFinishShow(struct GameTracker *gGT);

internal void SpecialNights_FinishReset(void)
{
	memset(&s_snFinish, 0, sizeof(s_snFinish));
}

internal s32 SpecialNights_TrackLength(const struct GameTracker *gGT)
{
	return (s32)gGT->level1->ptr_restart_points[0].distToFinish << 3;
}

// Moves everybody's progress on, as PlayLevel_UpdateLapStats did itself, and says in
// which order it should look at them: those who cross the line in this frame in the
// order in which they really did.
void SpecialNights_FinishOrder(struct GameTracker *gGT, s32 *before, s32 *order)
{
	const s32 length = SpecialNights_TrackLength(gGT);
	for (s32 i = 0; i < 8; i++)
	{
		struct Driver *d = gGT->drivers[i];
		order[i] = i;
		before[i] = 0;
		s_snFinish.part[i] = 2.0f;
		if (d == NULL)
		{
			continue;
		}
		before[i] = (s32)d->distanceToFinish_curr;
		VehLap_UpdateProgress(d);
		const s32 past = length - (s32)d->distanceToFinish_curr;
		if ((before[i] < length / 4) && ((s32)d->distanceToFinish_curr > (length / 4) * 3) && (before[i] + past > 0))
		{
			s_snFinish.part[i] = (float)before[i] / (float)(before[i] + past);
		}
	}
	for (s32 i = 1; i < 8; i++)
	{
		const s32 one = order[i];
		s32 k = i;
		for (; (k > 0) && (s_snFinish.part[order[k - 1]] > s_snFinish.part[one]); k--)
		{
			order[k] = order[k - 1];
		}
		order[k] = one;
	}
}

// Somebody has just finished the race.
void SpecialNights_DriverFinished(struct GameTracker *gGT, s32 i)
{
	const float part = (s_snFinish.part[i] <= 1.0f) ? s_snFinish.part[i] : 1.0f;
	s_snFinish.when[i] = (float)gGT->elapsedEventTime - (float)gGT->elapsedTimeMS * (1.0f - part);
	if (s_snReplay.recording)
	{
		SpecialNights_ReplayEvent(SN_EVENT_FINISH, s_snReplay.tape->frames - 1, i, SN_HIT_TRACK, 0, (s32)(part * 1000.0f));
	}
}

// Nobody is told who comes where.
b32 SpecialNights_OrderHidden(void)
{
	return s_snFinish.hidden;
}

b32 SpecialNights_PlaceHidden(const struct Driver *d)
{
	return s_snFinish.hidden && ((s_snFinish.group & (1u << d->driverID)) != 0);
}

// The confetti for whoever came first: now, or once it is no secret any more.
b32 SpecialNights_CrownNow(const struct Driver *d)
{
	if (!SpecialNights_PlaceHidden(d))
	{
		return true;
	}
	s_snFinish.crownWaits = true;
	return false;
}

internal void SpecialNights_ShowBigNumbers(struct GameTracker *gGT, b32 show)
{
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *d = gGT->drivers[i];
		if ((d == NULL) || (d->instBigNum == NULL))
		{
			continue;
		}
		if (show || !SpecialNights_PlaceHidden(d))
		{
			d->instBigNum->flags &= ~HIDE_MODEL;
		}
		else
		{
			d->instBigNum->flags |= HIDE_MODEL;
		}
	}
}

internal void SpecialNights_FinishReveal(struct GameTracker *gGT)
{
	s_snFinish.hidden = false;
	s_snFinish.group = 0;
	SpecialNights_ShowBigNumbers(gGT, true);
	if (s_snFinish.crownWaits)
	{
		s_snFinish.crownWaits = false;
		for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
		{
			if ((gGT->drivers[i] != NULL) && (gGT->drivers[i]->driverRank == 0) && ((gGT->drivers[i]->actionsFlagSet & ACTION_RACE_FINISHED) != 0))
			{
				PlayLevel_CrownWinner(gGT, gGT->drivers[i]);
			}
		}
	}
}

// When will this one be at the line, or when was it?
internal float SpecialNights_FinishWhen(struct GameTracker *gGT, s32 i)
{
	const struct Driver *d = gGT->drivers[i];
	if (d == NULL)
	{
		return SN_FINISH_NEVER;
	}
	if ((d->actionsFlagSet & ACTION_RACE_FINISHED) != 0)
	{
		return s_snFinish.when[i];
	}
	const s32 left = (s32)d->distanceToFinish_curr;
	const float step = (float)(s_snFinish.left[i] - left);
	if (s_snFinish.leftKnown[i] && (step < 2000.0f) && (step > -2000.0f))
	{
		s_snFinish.speed[i] += (step - s_snFinish.speed[i]) * 0.2f;
	}
	s_snFinish.left[i] = left;
	s_snFinish.leftKnown[i] = true;
	if ((d->lapIndex != gGT->numLaps - 1) || ((d->actionsFlagSet & ACTION_BEHIND_START_LINE) != 0) || (s_snFinish.speed[i] < 40.0f))
	{
		return SN_FINISH_NEVER;
	}
	return (float)gGT->elapsedEventTime + (float)left / s_snFinish.speed[i] * 32.0f;
}

// It is about the people: one of the two has to be somebody on the sofa. The other one may be
// a bot in a player's seat, for those who race the evening alone.
internal b32 SpecialNights_FinishMatters(s32 a, s32 b)
{
	return !SpecialNights_BotSeat(a) || !SpecialNights_BotSeat(b);
}

// Why there was a photo finish, or none.
internal void SpecialNights_FinishLog(struct GameTracker *gGT)
{
	for (s32 a = 0; a < gGT->numPlyrCurrGame; a++)
	{
		// Who came next?
		s32 b = -1;
		for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
		{
			if ((i != a) && (gGT->drivers[a] != NULL) && (gGT->drivers[i] != NULL) &&
			    ((gGT->drivers[a]->actionsFlagSet & gGT->drivers[i]->actionsFlagSet & ACTION_RACE_FINISHED) != 0) &&
			    ((s_snFinish.when[i] > s_snFinish.when[a]) || ((s_snFinish.when[i] == s_snFinish.when[a]) && (i > a))) &&
			    ((b < 0) || (s_snFinish.when[i] < s_snFinish.when[b])))
			{
				b = i;
			}
		}
		if ((b >= 0) && (s_snFinish.when[b] - s_snFinish.when[a] <= 2.0f * SN_CLOSE_TICKS))
		{
			Platform_Log("[Special Nights] close finish: player %d%s, %.3f s later player %d%s, photo finish %s\n", a + 1,
			             SpecialNights_BotSeat(a) ? " (bot)" : "", (s_snFinish.when[b] - s_snFinish.when[a]) / 960.0f, b + 1,
			             SpecialNights_BotSeat(b) ? " (bot)" : "", s_snFinish.close ? "yes" : "no");
		}
	}
}

// Every frame of a race, once the places are known: is it getting close?
void SpecialNights_FinishWatch(struct GameTracker *gGT)
{
	s32 order[8];
	float when[8];
	if (!s_snReplay.recording || s_snFinish.told || ((gGT->gameMode1 & END_OF_RACE) != 0) || (gGT->trafficLightsTimer > 0))
	{
		return;
	}
	for (s32 i = 0; i < 8; i++)
	{
		when[i] = SpecialNights_FinishWhen(gGT, i);
		if (i >= gGT->numPlyrCurrGame)
		{
			when[i] = SN_FINISH_NEVER;
		}
		s32 k = i;
		for (; (k > 0) && (when[order[k - 1]] > when[i]); k--)
		{
			order[k] = order[k - 1];
		}
		order[k] = i;
	}

	u32 group = s_snFinish.forGood;
	for (s32 k = 1; k < 8; k++)
	{
		const s32 a = order[k - 1];
		const s32 b = order[k];
		if (when[b] >= SN_FINISH_NEVER)
		{
			break;
		}
		if (!SpecialNights_FinishMatters(a, b))
		{
			continue;
		}
		const u32 both = (1u << a) | (1u << b);
		const b32 across = ((gGT->drivers[a]->actionsFlagSet & gGT->drivers[b]->actionsFlagSet) & ACTION_RACE_FINISHED) != 0;
		const float gap = when[b] - when[a];
		if (across)
		{
			if (gap <= SN_CLOSE_TICKS)
			{
				s_snFinish.close = true;
				s_snFinish.forGood |= both;
				group |= both;
			}
		}
		else if (((gGT->drivers[a]->actionsFlagSet & ACTION_RACE_FINISHED) != 0) && ((float)gGT->elapsedEventTime - when[a] > SN_CLOSE_TICKS))
		{
			// Too late for the other one to make it close.
		}
		else if ((when[b] - (float)gGT->elapsedEventTime < SN_FINISH_SOON) && (gap < (((s_snFinish.group & both) == both) ? SN_FINISH_LOOSE : SN_FINISH_TIGHT)))
		{
			group |= both;
		}
	}
	// Not on and off with every bump on the way.
	s_snFinish.apart = (group != 0) ? 0 : (s_snFinish.apart + 1);
	if ((group == 0) && s_snFinish.hidden && (s_snFinish.apart < SN_FINISH_APART))
	{
		group = s_snFinish.group;
	}
	const b32 hidden = group != 0;
	if (s_snFinish.hidden && !hidden)
	{
		SpecialNights_FinishReveal(gGT);
	}
	s_snFinish.hidden = hidden;
	s_snFinish.group = group;
	if (hidden)
	{
		SpecialNights_ShowBigNumbers(gGT, false);
	}
}

// The race could end now. Should it wait? For those who are in it to cross the line,
// for a moment of rolling on, for the replay.
b32 SpecialNights_HoldRaceEnd(struct GameTracker *gGT)
{
	if (!s_snFinish.hidden || s_snFinish.told)
	{
		if (!s_snFinish.told)
		{
			SpecialNights_FinishLog(gGT);
		}
		return false;
	}
	s_snFinish.waited++;
	for (s32 i = 0; i < 8; i++)
	{
		if (((s_snFinish.group & (1u << i)) != 0) && (gGT->drivers[i] != NULL) && ((gGT->drivers[i]->actionsFlagSet & ACTION_RACE_FINISHED) == 0) &&
		    (s_snFinish.waited < SN_FINISH_WAIT))
		{
			return true;
		}
	}
	if (++s_snFinish.rolled < SN_FINISH_ROLL)
	{
		return true;
	}
	s_snFinish.told = true;
	SpecialNights_FinishLog(gGT);
	if (s_snFinish.close && SpecialNights_StartFinishShow(gGT))
	{
		return true; // the show reveals it when it is over
	}
	SpecialNights_FinishReveal(gGT);
	return false;
}

// In place of "FINISHED" and the time, over the views of those who are across.
void SpecialNights_DrawFinishSecret(struct GameTracker *gGT)
{
	if (!s_snFinish.hidden || SpecialNights_OnStage() || ((gGT->gameMode1 & PAUSE_ALL) != 0))
	{
		return;
	}
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const struct Driver *d = gGT->drivers[i];
		const RECT *view = &gGT->pushBuffer[i].rect;
		if ((d == NULL) || !SpecialNights_PlaceHidden(d) || ((d->actionsFlagSet & ACTION_RACE_FINISHED) == 0))
		{
			continue;
		}
		const s16 x = (s16)(view->x + view->w / 2);
		const s16 y = (s16)(view->y + view->h / 2 - 20);
		DecalFont_DrawLine("PHOTO FINISH", x, y, (gGT->numPlyrCurrGame > 2) ? FONT_SMALL : FONT_BIG,
		                   (s16)(JUSTIFY_CENTER | (((gGT->timer & 8) != 0) ? WHITE : ORANGE)));
		DecalFont_DrawLine("WHO GOT IT?", x, (s16)(y + 20), FONT_SMALL, (s16)(JUSTIFY_CENTER | WHITE));
	}
}

#endif
