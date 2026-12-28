#include <common.h>

// Special Nights replays, part 13: on other tracks than the one that is loaded
// (native builds only).
//
// After a cup its best moments are shown before the main menu comes back, and the
// menu can show any race that was saved. For that, tracks are loaded as for a race
// for one with computer drivers, which stands still behind the replay. Whatever the
// game had set up is put back before it goes on where it was.

#if defined(CTR_NATIVE)

#define SN_REEL_CLIPS 7
#define SN_REEL_CARD  80 // frames

global_variable struct
{
	b32 due;     // a cup is over, and nobody has seen its best moments yet
	b32 on;      // tracks are loaded for replays
	b32 loaded;  // the track is there, the show can begin
	b32 leaving; // the next track to load is the game's own business again
	b32 toPage;  // it began at the page of saved replays
	s32 kind;    // SN_SHOW_REEL, SN_SHOW_WATCH
	struct SpecialNightsPick pick[SN_REEL_CLIPS];
	s32 picks, next;
	struct SpecialNightsTape *own; // read from a file for this

	// How the game was.
	b32 saved;
	u32 gameMode1, gameMode2;
	s16 character[SN_WORLD_KARTS];
	s32 slopCup;
	s32 laps, players, difficulty, currLevel, bots, podium;
	u8 cup[sizeof(((struct GameTracker *)0)->cup)];
} s_snSession;

internal s16 SpecialNights_SessionTrack(void)
{
	const s32 level = s_snSession.pick[s_snSession.next].tape->info.level;
	return (s16)(SlopCup_IsLevel(level) ? SLOP_DONOR_LEVEL : level);
}

internal b32 SpecialNights_SessionBegin(s32 kind)
{
	if (s_snSession.picks <= 0)
	{
		return false;
	}
	s_snSession.on = true;
	s_snSession.kind = kind;
	s_snSession.next = 0;
	s_snSession.loaded = false;
	s_snSession.leaving = false;
	s_snReplay.watching = true;
	return true;
}

// The cup has been scored: its best moments come after the podium.
void SpecialNights_ReelCupOver(void)
{
	s_snSession.due = true;
}

// Where the game wants to go next. On the way from the podium to the main menu there is something to see.
s16 SpecialNights_SessionLevel(s16 levelID)
{
	if (levelID != MAIN_MENU_LEVEL)
	{
		return levelID;
	}
	if (s_snSession.on && !s_snSession.leaving)
	{
		if (!s_snSession.saved)
		{
			// The podium asks again in every frame, until the flag is down.
			return SpecialNights_SessionTrack();
		}
		// Somebody else has had enough of it.
		s_snSession.leaving = true;
	}
	if (!s_snSession.due)
	{
		return levelID;
	}
	s_snSession.due = false;
	s_snSession.toPage = false;
	s_snSession.picks = SpecialNights_PickMoments(s_snReplay.race, SN_REPLAY_RACES, s_snSession.pick, SN_REEL_CLIPS);
	return SpecialNights_SessionBegin(SN_SHOW_REEL) ? SpecialNights_SessionTrack() : levelID;
}

internal void SpecialNights_SessionSave(struct GameTracker *gGT)
{
	s_snSession.saved = true;
	s_snSession.gameMode1 = gGT->gameMode1;
	s_snSession.gameMode2 = gGT->gameMode2;
	s_snSession.laps = gGT->numLaps;
	s_snSession.players = gGT->numPlyrNextGame;
	s_snSession.bots = gGT->numBotsNextGame;
	s_snSession.difficulty = gGT->arcadeDifficulty;
	s_snSession.currLevel = gGT->currLEV;
	s_snSession.podium = gGT->podiumRewardID;
	s_snSession.slopCup = SlopCup_Requested();
	memcpy(s_snSession.cup, &gGT->cup, sizeof(s_snSession.cup));
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		s_snSession.character[i] = GAME_CHARACTER_IDS[i];
	}
}

internal void SpecialNights_SessionRestore(struct GameTracker *gGT)
{
	s_snSession.saved = false;
	gGT->gameMode1 = s_snSession.gameMode1;
	gGT->gameMode2 = s_snSession.gameMode2;
	gGT->numLaps = (s8)s_snSession.laps;
	gGT->numPlyrNextGame = (u8)s_snSession.players;
	gGT->numBotsNextGame = (u8)s_snSession.bots;
	gGT->arcadeDifficulty = s_snSession.difficulty;
	gGT->currLEV = s_snSession.currLevel;
	gGT->podiumRewardID = s_snSession.podium;
	SlopCup_Request(s_snSession.slopCup);
	memcpy(&gGT->cup, s_snSession.cup, sizeof(s_snSession.cup));
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		GAME_CHARACTER_IDS[i] = s_snSession.character[i];
	}
}

// The screen is covered, a level is about to be loaded: the last moment to say how.
void SpecialNights_SessionLoad(struct GameTracker *gGT)
{
	if (!s_snSession.on)
	{
		return;
	}
	if (s_snSession.leaving)
	{
		if (s_snSession.saved)
		{
			SpecialNights_SessionRestore(gGT);
		}
		s_snSession.on = false;
		s_snReplay.watching = false;
		SpecialNights_TapeFree(s_snSession.own);
		s_snSession.own = NULL;
		s_snSession.picks = 0;
		return;
	}
	if (!s_snSession.saved)
	{
		SpecialNights_SessionSave(gGT);
	}
	const struct SpecialNightsTape *t = s_snSession.pick[s_snSession.next].tape;
	// It is loading already, and has to stay so: what is behind the flag would go on, and ask for its level again.
	gGT->gameMode1 &= GAME_MODE_VIBRATION_MASK | LOADING;
	gGT->gameMode1 |= ARCADE_MODE;
	gGT->gameMode2 &= ~(CUP_ANY_KIND | TOKEN_RACE | CREDITS | VEH_FREEZE_PODIUM);
	gGT->numPlyrNextGame = 1;
	gGT->numLaps = (s8)t->info.laps;
	gGT->podiumRewardID = NOFUNC;
	GAME_CHARACTER_IDS[0] = t->info.character[0];
	SlopCup_Request(t->info.level);
}

// From the start of every race: is it one of ours?
internal void SpecialNights_SessionRace(void)
{
	s_snSession.loaded = s_snSession.on && !s_snSession.leaving;
}

internal b32 SpecialNights_SessionShow(struct GameTracker *gGT)
{
	const struct SpecialNightsPick *first = &s_snSession.pick[s_snSession.next];
	s_snSession.loaded = false;
	SpecialNights_StageCast(NULL);
	// Its own music, from the start: the jingle before a race would play otherwise.
	CDSYS_XAPauseRequest();
	Music_Stop();
	CseqMusic_StopAll();
	Music_Adjust(CSEQ_SONG_LEVEL, 0, NULL, 0);
	if (s_snSession.kind == SN_SHOW_WATCH)
	{
		s_snSession.next = s_snSession.picks;
		return SpecialNights_StartWatch(first->tape, 0.0f);
	}
	SpecialNights_ShowBegin(SN_SHOW_REEL);
	s_snShow.ofCup = !s_snSession.toPage;
	s_snShow.card = (s_snSession.next == 0) ? SN_REEL_CARD : 0;
	for (; (s_snSession.next < s_snSession.picks) && (s_snSession.pick[s_snSession.next].tape->info.level == first->tape->info.level); s_snSession.next++)
	{
		const struct SpecialNightsPick *p = &s_snSession.pick[s_snSession.next];
		if (SpecialNights_TapePaths(p->tape))
		{
			SpecialNights_ShotsOf(gGT, p->tape, &p->moment, s_snSession.next);
		}
	}
	SpecialNights_ShowShot(0);
	SpecialNights_ShowQuiet();
	s_snShow.on = s_snShow.shots > 0;
	return s_snShow.on;
}

// A show on a track of ours is over, or was left. True: another track is on its way,
// and the last picture stays until the flag covers it.
internal b32 SpecialNights_SessionGoOn(b32 enough)
{
	if (!s_snSession.on || s_snSession.leaving)
	{
		return false;
	}
	if (!enough && (s_snSession.next < s_snSession.picks))
	{
		MainRaceTrack_RequestLoad(SpecialNights_SessionTrack());
	}
	else
	{
		s_snSession.leaving = true;
		MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
	}
	return true;
}

// From the page of saved replays. The tape is ours from now on.
internal b32 SpecialNights_SessionWatch(struct SpecialNightsTape *t, b32 bestOnly)
{
	if ((t == NULL) || s_snSession.on || !SpecialNights_FindMoments(t))
	{
		SpecialNights_TapeFree(t);
		return false;
	}
	s_snSession.picks = 1;
	s_snSession.pick[0].tape = t;
	s_snSession.pick[0].race = 0;
	memset(&s_snSession.pick[0].moment, 0, sizeof(s_snSession.pick[0].moment));
	if (bestOnly)
	{
		s_snSession.picks = SpecialNights_PickMoments(&t, 1, s_snSession.pick, SN_REEL_CLIPS);
	}
	if (!SpecialNights_SessionBegin(bestOnly ? SN_SHOW_REEL : SN_SHOW_WATCH))
	{
		SpecialNights_TapeFree(t);
		return false;
	}
	s_snSession.own = t;
	s_snSession.toPage = true;
	MainRaceTrack_RequestLoad(SpecialNights_SessionTrack());
	return true;
}

// The main menu is back. Did it send us?
internal b32 SpecialNights_SessionFromPage(void)
{
	const b32 page = s_snSession.toPage;
	s_snSession.toPage = false;
	return page;
}

// ------------------------------------------------------------------- in the main loop

internal b32 SpecialNights_CanWatchNow(struct GameTracker *gGT)
{
	return ((gGT->gameMode1 & END_OF_RACE) != 0) && !s_snReplay.recording && !s_snReplay.watching && !s_snShow.on && (s_snReplay.tape != NULL) &&
	       (s_snReplay.tape->frames > 3) && !s_snReplay.tape->broken && (sdata->Loading.stage == LOAD_IDLE) && (gGT->level1 != NULL) &&
	       ((gGT->hudFlags & HUD_FLAG_CUP_STANDINGS) == 0) && ((gGT->gameMode1 & (PAUSE_ALL | MAIN_MENU | GAME_CUTSCENE | ADVENTURE_ARENA)) == 0);
}

internal void SpecialNights_ShowEnd(struct GameTracker *gGT)
{
	const s32 kind = s_snShow.kind;
	s_snShow.on = false;
	SpecialNights_ShowLoud(gGT);
	if (kind == SN_SHOW_FINISH)
	{
		// The tape runs on.
		SpecialNights_TapeForgetFinds(s_snReplay.tape);
		SpecialNights_FinishReveal(gGT);
	}
	RECTMENU_ClearInput();
}

// Before a frame is begun. True: it shows a replay, and the race stands still.
b32 SpecialNights_ReplayFrame(struct GameTracker *gGT)
{
	SpecialNights_FileWrite(SN_FILE_PER_FRAME);
	if (s_snSession.loaded && (sdata->Loading.stage == LOAD_IDLE) && (gGT->level1 != NULL) && !SpecialNights_SessionShow(gGT))
	{
		SpecialNights_SessionGoOn(false);
	}
	if (!s_snShow.on)
	{
		if (((SpecialNights_ShowTaps() & BTN_SELECT) == 0) || !SpecialNights_CanWatchNow(gGT) || !SpecialNights_StartWatch(s_snReplay.tape, 0.0f))
		{
			return false;
		}
	}
	if ((gGT->level1 == NULL) || ((sdata->Loading.stage != LOAD_IDLE) && !s_snShow.closing) || ((gGT->gameMode1 & LOADING) != 0))
	{
		s_snShow.on = false;
		return false;
	}
	if (s_snShow.closing)
	{
		// The flag comes down over it.
		if (sdata->Loading.stage != LOAD_REQUESTED)
		{
			s_snShow.on = false;
			return false;
		}
		return SpecialNights_StageShow(gGT, &s_snShow.shot[s_snShow.now], s_snShow.at);
	}
	if ((s_snShow.kind == SN_SHOW_WATCH) ? SpecialNights_WatchFrame(gGT) : SpecialNights_ShowFrame(gGT))
	{
		return true;
	}
	if (SpecialNights_SessionGoOn(s_snShow.enough))
	{
		s_snShow.closing = true;
		s_snShow.now = (s_snShow.now >= s_snShow.shots) ? (s_snShow.shots - 1) : s_snShow.now;
		s_snShow.at = fminf(s_snShow.at, s_snShow.shot[s_snShow.now].to);
		SpecialNights_ShowQuiet();
		return SpecialNights_StageShow(gGT, &s_snShow.shot[s_snShow.now], s_snShow.at);
	}
	SpecialNights_ShowEnd(gGT);
	return false;
}

// After it has been drawn.
void SpecialNights_ReplayFrameEnd(struct GameTracker *gGT)
{
	SpecialNights_StageClear(gGT);
}

// From RenderAllHUD: over the replay, or that there is one.
void SpecialNights_DrawShow(struct GameTracker *gGT)
{
	if (s_snShow.on && SpecialNights_OnStage() && (s_snShow.now < s_snShow.shots))
	{
		SpecialNights_DrawShowOver(gGT);
	}
	else if (SpecialNights_CanWatchNow(gGT) && ((gGT->timer & 32) != 0))
	{
		SpecialNights_ShowText("SELECT: REPLAY", 256, 206, FONT_SMALL, JUSTIFY_CENTER | WHITE);
	}
}

// The race is over and on tape.
internal void SpecialNights_ReplayClosed(struct SpecialNightsTape *t)
{
	const struct GameTracker *gGT = GAME_TRACKER;
	SpecialNights_TapeForgetFinds(t);
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		const struct Driver *d = gGT->drivers[i];
		t->info.finalPlace[i] = (u8)(((d != NULL) && (d->driverRank >= 0) && (d->driverRank < SN_WORLD_KARTS)) ? d->driverRank : (SN_WORLD_KARTS - 1));
		t->info.finishTime[i] = ((d != NULL) && ((d->actionsFlagSet & ACTION_RACE_FINISHED) != 0)) ? d->timeElapsedInRace : 0;
	}
	if ((t->info.cup >= 0) && (t->info.cupRace >= 0) && (t->info.cupRace < SN_REPLAY_RACES))
	{
		s_snReplay.race[t->info.cupRace] = t;
	}
	SpecialNights_FileStart(t);
}

#endif
