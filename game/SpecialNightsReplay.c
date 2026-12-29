#include <common.h>

// Special Nights replays, part 3: recording races (native builds only).
//
// Every Arcade and VS race is recorded, from the traffic lights to a moment after
// its end, together with what happened to whom. The tapes of a cup stay in memory
// until the next cup, for the highlights after it.

#if defined(CTR_NATIVE)

#include <time.h>

#define SN_REPLAY_RACES      4    // of a cup
#define SN_REPLAY_AFTER      60   // frames recorded after the race is over
#define SN_REPLAY_SAME_HIT   15   // frames; touching for longer is one hit
#define SN_REPLAY_MOST_NOISE 6000 // sounds on a tape

struct SpecialNightsReplayDriver
{
	u8 state;
	u8 onHead; // a TNT crate
	u8 falling;
	s16 clock;
	s32 highest; // since the wheels last touched the ground
	s32 fall;    // its event's number
	s32 hitFrame[SN_HIT_WEAPON_COUNT];
};

global_variable struct
{
	struct SpecialNightsTape *tape; // the race being recorded, or the last one
	b32 recording;
	s32 after; // frames since the race ended
	s32 noises;
	struct SpecialNightsReplayDriver driver[SN_WORLD_KARTS];

	struct SpecialNightsTape *race[SN_REPLAY_RACES]; // this cup's
	b32 watching;                                    // a level was loaded for showing replays on it
} s_snReplay;

internal void SpecialNights_ReplayClosed(struct SpecialNightsTape *t);
internal void SpecialNights_FinishReset(void);
internal void SpecialNights_SessionRace(void);

// Arcade and VS races, alone or in a cup. Not battles, adventures, time trials.
internal b32 SpecialNights_ReplayWanted(struct GameTracker *gGT)
{
	return !s_snReplay.watching && (gGT->level1 != NULL) && (gGT->levelID < NITRO_COURT) && (gGT->boolDemoMode == 0) && (gGT->level1->cnt_restart_points > 0) &&
	       ((gGT->gameMode1 & (ADVENTURE_MODE | ADVENTURE_ARENA | ADVENTURE_CUP | ADVENTURE_BOSS | TIME_TRIAL | RELIC_RACE | CRYSTAL_CHALLENGE | BATTLE_MODE |
	                           MAIN_MENU | GAME_CUTSCENE)) == 0) &&
	       ((gGT->gameMode2 & CREDITS) == 0);
}

internal void SpecialNights_ReplayInfo(struct GameTracker *gGT, struct SpecialNightsTapeInfo *info)
{
	const b32 named = SpecialNights_InStatsCup(gGT) && SpecialNights_ProfilesConfirmed(gGT->numPlyrCurrGame);
	memset(info, 0, sizeof(*info));
	info->level = SlopCup_LevelID(gGT->levelID);
	info->humans = gGT->numPlyrCurrGame;
	info->laps = gGT->numLaps;
	info->cup = ((gGT->gameMode2 & CUP_ANY_KIND) != 0) ? gGT->cup.cupID : -1;
	info->cupRace = (info->cup >= 0) ? gGT->cup.trackIndex : 0;
	info->when = (s64)time(NULL);
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if (gGT->drivers[i] != NULL)
		{
			info->karts++;
		}
		info->character[i] = GAME_CHARACTER_IDS[i];
		info->bots |= SpecialNights_BotSeat(i) ? (1 << i) : 0;
		if (named && (i < info->humans) && (i < SPECIAL_NIGHTS_PLAYER_COUNT))
		{
			snprintf(info->name[i], sizeof(info->name[i]), "%s", s_specialNightsRosterDisplay[s_specialNightsProfile[i]]);
		}
	}
}

// A race (re)starts. What was on tape of one that was given up is of no interest.
void SpecialNights_ReplayNewRace(struct GameTracker *gGT)
{
	SpecialNights_FinishReset();
	SpecialNights_SessionRace();
	SpecialNights_ForgetModels();
	memset(s_snReplay.driver, 0, sizeof(s_snReplay.driver));
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		s_snReplay.driver[i].highest = -0x7fffffff;
		for (s32 w = 0; w < SN_HIT_WEAPON_COUNT; w++)
		{
			s_snReplay.driver[i].hitFrame[w] = -1000;
		}
	}
	s_snReplay.recording = false;
	s_snReplay.after = 0;
	s_snReplay.noises = 0;
	if (!SpecialNights_ReplayWanted(gGT))
	{
		return;
	}
	// A tape that belongs to a cup stays as it is, until the next cup.
	const s32 cupRace = ((gGT->gameMode2 & CUP_ANY_KIND) != 0) ? gGT->cup.trackIndex : -1;
	for (s32 i = 0; i < SN_REPLAY_RACES; i++)
	{
		if ((s_snReplay.race[i] != NULL) && (s_snReplay.race[i] == s_snReplay.tape))
		{
			s_snReplay.tape = NULL;
		}
		if ((cupRace >= 0) && (i >= cupRace))
		{
			SpecialNights_TapeFree(s_snReplay.race[i]);
			s_snReplay.race[i] = NULL;
		}
	}
	if (s_snReplay.tape == NULL)
	{
		s_snReplay.tape = SpecialNights_TapeNew();
	}
	if (s_snReplay.tape != NULL)
	{
		SpecialNights_TapeEmpty(s_snReplay.tape);
		SpecialNights_TapeReserve(s_snReplay.tape);
		SpecialNights_ReplayInfo(gGT, &s_snReplay.tape->info);
		s_snReplay.recording = true;
	}
}

internal void SpecialNights_ReplayEvent(s32 kind, s32 frame, s32 who, s32 by, s32 with, s32 value)
{
	struct SpecialNightsTapeEvent e = {0};
	e.kind = (u8)kind;
	e.frame = (frame < 0) ? 0 : frame;
	e.who = (u8)who;
	e.by = (u8)by;
	e.with = (u8)with;
	e.value = value;
	SpecialNights_TapeEvent(s_snReplay.tape, e);
}

// From SpecialNightsHits.c: kart `to` was hit by `from` (SN_HIT_TRACK: by nobody).
internal void SpecialNights_ReplayHit(s32 to, s32 from, s32 weapon)
{
	if (!s_snReplay.recording || (s_snReplay.tape->frames == 0) || (to >= SN_WORLD_KARTS) || (weapon >= SN_HIT_WEAPON_COUNT))
	{
		return;
	}
	const s32 now = s_snReplay.tape->frames;
	s32 *last = &s_snReplay.driver[to].hitFrame[weapon];
	if (now - *last > SN_REPLAY_SAME_HIT)
	{
		SpecialNights_ReplayEvent(SN_EVENT_HIT, now, to, from, weapon, 0);
	}
	*last = now;
}

// From SpecialNightsTurboWatch.c: a player's fire got one more turbo, or went out (0). was,
// left, held: how many it had, and for how many ticks it would have burnt and has burnt.
internal void SpecialNights_ReplayFire(s32 who, s32 fire, s32 turbos, s32 was, s32 left, s32 held)
{
	if (!s_snReplay.recording || (s_snReplay.tape->frames == 0) || (who >= s_snReplay.tape->info.humans))
	{
		return;
	}
	const s32 tenths = held / 96;
	struct SpecialNightsTapeEvent e = {0};
	e.kind = SN_EVENT_FIRE;
	e.frame = s_snReplay.tape->frames;
	e.who = (u8)who;
	e.by = SN_HIT_TRACK;
	e.with = (u8)fire;
	e.value = turbos;
	e.place[SN_FIRE_WAS] = (s16)was;
	e.place[SN_FIRE_LEFT] = (s16)left;
	e.place[SN_FIRE_HELD] = (s16)((tenths < 0x7fff) ? tenths : 0x7fff);
	SpecialNights_TapeEvent(s_snReplay.tape, e);
}

// A sound that comes from somewhere in the level.
void SpecialNights_ReplaySound(u32 soundID, const struct Instance *inst)
{
	if (!s_snReplay.recording || SpecialNights_OnStage() || (s_snReplay.tape->frames == 0) || (s_snReplay.noises >= SN_REPLAY_MOST_NOISE))
	{
		return;
	}
	struct SpecialNightsTapeEvent e = {0};
	e.kind = SN_EVENT_SOUND;
	e.frame = s_snReplay.tape->frames;
	e.value = (s32)(soundID & 0xffff);
	e.place[0] = (s16)inst->matrix.t[0];
	e.place[1] = (s16)inst->matrix.t[1];
	e.place[2] = (s16)inst->matrix.t[2];
	SpecialNights_TapeEvent(s_snReplay.tape, e);
	s_snReplay.noises++;
}

// What nobody reports: falls, crashes, a crate landing on a head.
internal void SpecialNights_ReplayWatchDriver(s32 i, const struct Driver *d)
{
	struct SpecialNightsReplayDriver *w = &s_snReplay.driver[i];
	const s32 now = s_snReplay.tape->frames;
	const s32 y = d->posCurr.y >> 8;
	const u8 onHead = d->instTntRecv != NULL;

	if (d->kartState == KS_MASK_GRABBED)
	{
		if (!w->falling)
		{
			w->falling = true;
			w->fall = s_snReplay.tape->events;
			SpecialNights_ReplayEvent(SN_EVENT_FALL, now, i, SN_HIT_TRACK, 0, 0);
		}
		if ((w->fall < s_snReplay.tape->events) && (w->highest - y > s_snReplay.tape->event[w->fall].value))
		{
			s_snReplay.tape->event[w->fall].value = w->highest - y;
		}
	}
	else
	{
		if (w->falling || ((d->actionsFlagSet & ACTION_TOUCH_GROUND) != 0) || (y > w->highest))
		{
			w->highest = y;
		}
		w->falling = false;
		if ((d->kartState == KS_CRASHING) && (w->state != KS_CRASHING))
		{
			SpecialNights_ReplayEvent(SN_EVENT_CRASH, now, i, SN_HIT_TRACK, 0, 0);
		}
	}
	if (onHead && !w->onHead)
	{
		// The owner is known when it goes off; until then it is just bad luck.
		SpecialNights_ReplayHit(i, SN_HIT_TRACK, SN_HIT_TNT);
	}
	if ((d->clockReceive > 0) && (w->clock <= 0))
	{
		SpecialNights_ReplayHit(i, SN_HIT_TRACK, SN_HIT_CLOCK);
	}
	w->clock = d->clockReceive;
	w->onHead = onHead;
	w->state = (u8)d->kartState;
}

// Once a frame, after the game's logic and before anything is drawn.
void SpecialNights_ReplayRecord(struct GameTracker *gGT)
{
	local_persist struct SpecialNightsWorld s_world;
	const b32 over = (gGT->gameMode1 & END_OF_RACE) != 0;

	if (!s_snReplay.recording || ((gGT->gameMode1 & (PAUSE_ALL | LOADING | START_OF_RACE)) != 0) || (sdata->Loading.stage != LOAD_IDLE) ||
	    (gGT->level1 == NULL))
	{
		// Leaving a race that is over loses the last frames, no more.
		if (s_snReplay.recording && over && (sdata->Loading.stage != LOAD_IDLE))
		{
			s_snReplay.recording = false;
			SpecialNights_ReplayClosed(s_snReplay.tape);
		}
		return;
	}
	if (!over)
	{
		for (s32 i = 0; i < SN_WORLD_KARTS; i++)
		{
			if (gGT->drivers[i] != NULL)
			{
				SpecialNights_ReplayWatchDriver(i, gGT->drivers[i]);
			}
		}
	}
	SpecialNights_TakeWorld(gGT, &s_world);
	SpecialNights_TapeWrite(s_snReplay.tape, &s_world);
	if (over && (++s_snReplay.after >= SN_REPLAY_AFTER))
	{
		s_snReplay.recording = false;
		SpecialNights_ReplayClosed(s_snReplay.tape);
	}
}

#endif
