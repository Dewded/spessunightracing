#include <common.h>

// Special Nights: what every kart's turbos are doing (native builds only).
//
// Once a frame, after the game's logic, this looks at every kart: how sharp the last press in
// a slide was, how long its fire still burns, and how many turbos in a row have kept it lit.
// The turbo meter draws it, and the best of a race goes into the statistics.
//
// Nothing here changes how a kart drives: it only looks at what the game has done.

#if defined(CTR_NATIVE)

#include <math.h>

#define SN_TM_KARTS   8
#define SN_TM_TRIES   3 // turbos in a slide
#define SN_TM_NEVER   9999

// How sharp a press was, in ticks (960 in a second) that were left in the meter.
#define SN_TM_PERFECT 100 // the last 3 frames
#define SN_TM_GREAT   230 // the last 7
#define SN_TM_GOOD    320 // before this a turbo burns shorter than the wait for it took
#define SN_TM_WORKS   480

#define SN_TM_SHOUT_REST 3 // perfect presses with holy fire that get no shout after one that did
#define SN_TM_SHOUT_ODDS 4 // and after that, one of so many gets one

enum SpecialNightsPress
{
	SN_PRESS_NONE,
	SN_PRESS_EARLY, // fizzled
	SN_PRESS_WEAK,  // the wait took longer than it burns
	SN_PRESS_GOOD,
	SN_PRESS_GREAT,
	SN_PRESS_PERFECT,
	SN_PRESS_MISSED, // the meter ran out
};

enum SpecialNightsFire
{
	SN_FIRE_NONE,
	SN_FIRE_TURBO,
	SN_FIRE_HOLY, // a turbo pad's
	SN_FIRE_BLUE, // a super turbo pad's
};

struct SpecialNightsTurboMeter
{
	const struct Driver *driver;
	u32 seen; // the frame of the level

	// What it looked like a frame ago.
	s32 left, reserves, attempted, success;
	s32 state;
	enum SpecialNightsFire fire;
	b32 onPad, maskStart;

	// The press.
	enum SpecialNightsPress press;
	s32 pressAge, pressLeft;
	s32 used, perfects; // of the slide's tries
	float open;

	// The fire.
	s32 turbos, heldTicks;
	float heat, shown; // seconds shown, catching up with the real ones
	s32 gain, gainAge;

	// What it says.
	const char *word;
	char text[24];
	s32 wordAge, wordLife, wordLook, wordRank;
	s32 shoutRest, shout; // perfect presses to go without one, and which was the last, +1
};

// The best of a race.
struct SpecialNightsFires
{
	s32 combo, comboTicks; // most turbos in a row without the fire going out, and how long it burnt
	s32 longestTicks;      // the longest fire, with however many turbos
	s32 slideTurbos, perfectTurbos;
};

internal struct SpecialNightsTurboMeter s_snTurboMeter[SN_TM_KARTS];
internal struct SpecialNightsFires s_snFires[SN_TM_KARTS];

internal enum SpecialNightsFire SpecialNights_FireOf(const struct Driver *d)
{
	if (d->reserves <= 0)
	{
		return SN_FIRE_NONE;
	}
	return (d->fireSpeedCap > d->const_SacredFireSpeed) ? SN_FIRE_BLUE : ((d->fireSpeedCap == d->const_SacredFireSpeed) ? SN_FIRE_HOLY : SN_FIRE_TURBO);
}

// 0..1: how fast the fire is, from the smallest turbo to a super turbo pad.
internal float SpecialNights_FireHeat(const struct Driver *d, enum SpecialNightsFire fire)
{
	const float span = (float)(d->const_SacredFireSpeed - d->const_SingleTurboSpeed);
	if (fire == SN_FIRE_NONE)
	{
		return 0.0f;
	}
	if (fire != SN_FIRE_TURBO)
	{
		return (fire == SN_FIRE_BLUE) ? 1.0f : 0.75f;
	}
	return 0.25f + ((span > 0.0f) ? (0.5f * fminf((float)(d->fireSpeedCap - d->const_SingleTurboSpeed) / span, 1.0f)) : 0.0f);
}

// rank: a more important word is not covered by a lesser one.
internal void SpecialNights_MeterSays(struct SpecialNightsTurboMeter *m, const char *word, s32 look, s32 life, s32 rank)
{
	if ((m->word != NULL) && (rank < m->wordRank) && (m->wordAge < m->wordLife / 2))
	{
		return;
	}
	m->word = word;
	m->wordLook = look;
	m->wordLife = life;
	m->wordRank = rank;
	m->wordAge = 0;
}

internal void SpecialNights_MeterForget(struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	memset(m, 0, sizeof(*m));
	m->driver = d;
	m->pressAge = m->gainAge = SN_TM_NEVER;
	m->reserves = d->reserves;
	m->fire = SpecialNights_FireOf(d);
	m->turbos = (d->reserves > 0) ? 1 : 0;
	m->shown = (float)d->reserves / 960.0f;
	m->state = d->kartState;
	m->left = d->turbo_MeterRoomLeft;
	if (d->kartState == KS_DRIFTING)
	{
		m->attempted = d->KartStates.Drifting.numBoostsAttempted;
		m->success = d->KartStates.Drifting.numBoostsSuccess;
	}
}

// The words of the house, for a perfect press while holy fire burns. Not often, or nobody
// looks up any more, and never the same one twice in a row. NULL: not this time.
internal const char *SpecialNights_MeterShout(struct SpecialNightsTurboMeter *m)
{
	static const char *s_shouts[] = {"NOICCU!", "TENDEE!"};
	if (m->fire < SN_FIRE_HOLY)
	{
		return NULL;
	}
	// The frame of a press is as good as dice, and the game's own dice stay as they are.
	const u32 dice = ((u32)GAME_TRACKER->timer + (u32)(m - s_snTurboMeter) * 7919u) * 2654435761u;
	if ((m->shoutRest-- > 0) || ((dice >> 16) % SN_TM_SHOUT_ODDS != 0))
	{
		return NULL;
	}
	m->shoutRest = SN_TM_SHOUT_REST;
	const s32 count = (s32)len(s_shouts), roll = (s32)((dice >> 8) & 0xff);
	const s32 next = (m->shout == 0) ? (roll % count) : ((m->shout + roll % (count - 1)) % count);
	m->shout = next + 1;
	return s_shouts[next];
}

internal void SpecialNights_MeterPressed(struct SpecialNightsTurboMeter *m, enum SpecialNightsPress press, s32 left)
{
	m->press = press;
	m->pressAge = 0;
	m->pressLeft = left;
	if (press == SN_PRESS_MISSED)
	{
		m->used = SN_TM_TRIES;
		return;
	}
	m->used++;
	if (press == SN_PRESS_PERFECT)
	{
		const b32 triple = ++m->perfects == SN_TM_TRIES;
		const char *shout = triple ? NULL : SpecialNights_MeterShout(m);
		if (shout != NULL)
		{
			SpecialNights_MeterSays(m, shout, LIME_GREEN, 36, 3);
		}
		else
		{
			SpecialNights_MeterSays(m, triple ? "TRIPLE!" : "PERFECT!", PAPU_YELLOW, triple ? 40 : 18, 3);
		}
	}
	else if (press == SN_PRESS_GREAT)
	{
		SpecialNights_MeterSays(m, "GREAT!", ORANGE, 16, 2);
	}
	else if (press == SN_PRESS_EARLY)
	{
		SpecialNights_MeterSays(m, "TOO EARLY", SILVER, 16, 1);
	}
}

// The slide: every press is one try of three, and what came out of it is in the counters.
internal void SpecialNights_MeterWatchSlide(struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	const s32 attempted = d->KartStates.Drifting.numBoostsAttempted;
	const s32 success = d->KartStates.Drifting.numBoostsSuccess;
	if (m->state != KS_DRIFTING)
	{
		m->used = m->perfects = 0;
		m->attempted = m->success = 0;
	}
	if (attempted != m->attempted)
	{
		enum SpecialNightsPress press = SN_PRESS_EARLY;
		if (success > m->success)
		{
			press = (m->left <= SN_TM_PERFECT) ? SN_PRESS_PERFECT
			                                   : ((m->left <= SN_TM_GREAT) ? SN_PRESS_GREAT : ((m->left <= SN_TM_GOOD) ? SN_PRESS_GOOD : SN_PRESS_WEAK));
		}
		else if (attempted - m->attempted >= SN_TM_TRIES)
		{
			press = SN_PRESS_MISSED;
		}
		SpecialNights_MeterPressed(m, press, m->left);
	}
	m->attempted = attempted;
	m->success = success;
}

internal void SpecialNights_MeterFireOut(struct SpecialNightsTurboMeter *m)
{
	// How long it was kept is what counts.
	const s32 held = m->heldTicks / 960;
	if ((held >= 5) || (m->turbos >= 5))
	{
		// Not "s": in the small letters it looks like a 5.
		sprintf(m->text, "x%d %d.%d SEC", (int)m->turbos, (int)held, (int)((m->heldTicks % 960) / 96));
		SpecialNights_MeterSays(m, m->text, (held >= 10) ? PAPU_YELLOW : SILVER, 60, 5);
	}
	m->turbos = 0;
	m->heldTicks = 0;
}

internal void SpecialNights_MeterWatchFire(struct SpecialNightsTurboMeter *m, const struct Driver *d, s32 elapsed)
{
	const enum SpecialNightsFire fire = SpecialNights_FireOf(d);
	const s32 burnt = (m->reserves > elapsed) ? (m->reserves - elapsed) : 0;
	const s32 more = d->reserves - burnt;

	// On a turbo pad the time stands still, which is not a turbo.
	if (more > elapsed + 8)
	{
		m->gain = more;
		m->gainAge = 0;
		m->turbos++;
		if ((m->state == KS_ENGINE_REVVING) && !m->maskStart &&
		    (d->fireSpeedCap >= d->const_SingleTurboSpeed + (d->const_SacredFireSpeed - d->const_SingleTurboSpeed) / 2))
		{
			SpecialNights_MeterSays(m, "GREAT START!", PAPU_YELLOW, 40, 3);
		}
	}
	if (d->reserves > 0)
	{
		m->heldTicks += elapsed;
	}
	else if (m->reserves > 0)
	{
		SpecialNights_MeterFireOut(m);
	}
	if (fire != m->fire)
	{
		if (fire == SN_FIRE_BLUE)
		{
			SpecialNights_MeterSays(m, "BLUE FIRE!", BLUE, 32, 4);
		}
		else if ((fire == SN_FIRE_HOLY) && (m->fire != SN_FIRE_BLUE))
		{
			SpecialNights_MeterSays(m, "HOLY FIRE!", PAPU_YELLOW, 32, 4);
		}
	}
	m->fire = fire;
	m->reserves = d->reserves;

	const float real = (float)d->reserves / 960.0f;
	m->shown += (real - m->shown) * ((real > m->shown) ? 0.35f : 1.0f);
	m->heat += (SpecialNights_FireHeat(d, fire) - m->heat) * 0.4f;
}

internal void SpecialNights_MeterWatch(struct SpecialNightsTurboMeter *m, const struct Driver *d, const struct GameTracker *gGT)
{
	const s32 elapsed = gGT->elapsedTimeMS;
	m->pressAge += (m->pressAge < SN_TM_NEVER);
	m->gainAge += (m->gainAge < SN_TM_NEVER);
	if ((m->word != NULL) && (++m->wordAge >= m->wordLife))
	{
		m->word = NULL;
	}
	if (d->kartState == KS_DRIFTING)
	{
		SpecialNights_MeterWatchSlide(m, d);
	}
	SpecialNights_MeterWatchFire(m, d, elapsed);
	// After the third turbo of a slide there is nothing to time.
	const b32 busy = ((d->kartState == KS_DRIFTING) && (m->used < SN_TM_TRIES)) || (d->kartState == KS_ENGINE_REVVING) || (m->pressAge < 14);
	m->open += ((busy ? 1.0f : 0.0f) - m->open) * (busy ? 0.6f : 0.3f);
	m->maskStart = (d->kartState == KS_ENGINE_REVVING) && d->KartStates.RevEngine.boolMaskGrab;
	m->onPad = (d->stepFlagSet & COLL_STEP_TRIGGER_TURBO_PAD_MASK) != 0;
	m->state = d->kartState;
	m->left = d->turbo_MeterRoomLeft;
}

internal void SpecialNights_FiresBest(struct SpecialNightsFires *best, const struct SpecialNightsTurboMeter *m)
{
	if ((m->turbos > best->combo) || ((m->turbos == best->combo) && (m->heldTicks > best->comboTicks)))
	{
		best->combo = m->turbos;
		best->comboTicks = m->heldTicks;
	}
	if (m->heldTicks > best->longestTicks)
	{
		best->longestTicks = m->heldTicks;
	}
	if ((m->pressAge == 0) && (m->press >= SN_PRESS_WEAK) && (m->press <= SN_PRESS_PERFECT))
	{
		best->slideTurbos++;
		best->perfectTurbos += (m->press == SN_PRESS_PERFECT);
	}
}

// Once a frame after the game's logic. A pause stops it, and nothing is lost by one.
void SpecialNights_TurbosFrame(struct GameTracker *gGT)
{
	if (((gGT->gameMode1 & (PAUSE_ALL | LOADING)) != 0) || (gGT->level1 == NULL))
	{
		return;
	}
	for (s32 i = 0; i < SN_TM_KARTS; i++)
	{
		const struct Driver *d = gGT->drivers[i];
		struct SpecialNightsTurboMeter *m = &s_snTurboMeter[i];
		if (d == NULL)
		{
			m->driver = NULL;
			continue;
		}
		if ((m->driver != d) || ((u32)gGT->framesInThisLEV < m->seen))
		{
			SpecialNights_MeterForget(m, d);
		}
		else
		{
			const struct SpecialNightsTurboMeter was = *m;
			SpecialNights_MeterWatch(m, d, gGT);
			if (m->turbos != was.turbos)
			{
				SpecialNights_ReplayFire(i, (m->turbos > 0) ? m->fire : was.fire, m->turbos, was.turbos, was.reserves, was.heldTicks);
			}
		}
		m->seen = (u32)gGT->framesInThisLEV;
		if (gGT->trafficLightsTimer > 0)
		{
			// A new race.
			memset(&s_snFires[i], 0, sizeof(s_snFires[i]));
			m->turbos = 0;
			m->heldTicks = 0;
		}
		else if (((d->actionsFlagSet & ACTION_RACE_FINISHED) == 0) && ((gGT->gameMode1 & END_OF_RACE) == 0))
		{
			SpecialNights_FiresBest(&s_snFires[i], m);
		}
	}
}

// In the transaction that writes the results of the race.
internal b32 SpecialNights_DbInsertFires(sqlite3 *db, struct GameTracker *gGT, s64 raceID, s32 numDrivers)
{
	sqlite3_stmt *stmt = SpecialNights_DbPrepare(db, "INSERT INTO race_fires (race_id, slot, combo, combo_ms, longest_ms, slide_turbos, perfect_turbos) "
	                                                 "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
	b32 ok = stmt != NULL;
	for (s32 slot = 0; ok && (slot < numDrivers) && (slot < SN_TM_KARTS); slot++)
	{
		const struct SpecialNightsFires *best = &s_snFires[slot];
		if (gGT->drivers[slot] == NULL)
		{
			continue;
		}
		sqlite3_bind_int64(stmt, 1, raceID);
		sqlite3_bind_int(stmt, 2, slot);
		sqlite3_bind_int(stmt, 3, best->combo);
		SpecialNights_DbBindTicksMs(stmt, 4, best->comboTicks);
		SpecialNights_DbBindTicksMs(stmt, 5, best->longestTicks);
		sqlite3_bind_int(stmt, 6, best->slideTurbos);
		sqlite3_bind_int(stmt, 7, best->perfectTurbos);
		ok = SpecialNights_DbStep(db, stmt, "insert fires");
	}
	sqlite3_finalize(stmt);
	return ok;
}

#endif
