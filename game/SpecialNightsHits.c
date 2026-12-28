#include <common.h>

// Special Nights: who hit whom with what, and the small things of a race that
// make good stories afterwards (native builds only).
//
// The game's own code for hits says "bomb", "potion" and so on, but not all of
// it: whatever knows better calls SpecialNights_HitWith just before the hit.
// SpecialNightsStats.c writes the counts to the database with each race.

#if defined(CTR_NATIVE)

#define SN_HIT_DRIVERS     8
#define SN_HIT_TRACK       SN_HIT_DRIVERS // the row of hits nobody made
#define SN_HIT_SAME_FRAMES 15             // touching for longer than a frame is one hit
#define SN_COMEBACK_TICKS  (15 * 960)     // places before this are the grid's, not the driver's

struct SpecialNightsRaceDetails
{
	s32 worstPlace; // 1 to 8, 0 while there is none
	s32 leadTicks;
	s32 airTicks;
};

struct SpecialNightsLastHit
{
	s32 attacker;
	s32 weapon;
	u32 frame;
};

global_variable const char *s_snHitNames[SN_HIT_WEAPON_COUNT] = {
    "", "BOMB", "ROCKET", "BEAKER", "TNT", "NITRO", "WARP ORB", "MASK", "SHIELD", "TURBO", "CLOCK", "TRACK",
};

global_variable u16 s_snHits[SN_HIT_DRIVERS + 1][SN_HIT_DRIVERS][SN_HIT_WEAPON_COUNT]; // attacker, victim, weapon
global_variable struct SpecialNightsLastHit s_snLastHit[SN_HIT_DRIVERS];               // by victim
global_variable struct SpecialNightsRaceDetails s_snDetails[SN_HIT_DRIVERS];
global_variable u32 s_snHitFrame;
global_variable s32 s_snHitWeapon;
global_variable struct Driver *s_snHitOwner;

internal void SpecialNights_ReplayHit(s32 to, s32 from, s32 weapon); // SpecialNightsReplay.c

internal void SpecialNights_ResetHits(void)
{
	memset(s_snHits, 0, sizeof(s_snHits));
	memset(s_snLastHit, 0, sizeof(s_snLastHit));
	memset(s_snDetails, 0, sizeof(s_snDetails));
	s_snHitFrame = SN_HIT_SAME_FRAMES + 1;
	s_snHitWeapon = SN_HIT_NONE;
	s_snHitOwner = NULL;
}

internal void SpecialNights_HitsFrame(void)
{
	s_snHitFrame++;
}

// Once per unpaused frame of a race that counts, for every racer still driving.
internal void SpecialNights_SampleDetails(struct GameTracker *gGT, s32 driverIndex, s32 now)
{
	struct Driver *d = gGT->drivers[driverIndex];
	struct SpecialNightsRaceDetails *details = &s_snDetails[driverIndex];
	const s32 place = d->driverRank + 1;

	if (d->driverRank == 0)
	{
		details->leadTicks += gGT->elapsedTimeMS;
	}
	if ((now > SN_COMEBACK_TICKS) && (place > details->worstPlace) && (place <= SN_HIT_DRIVERS))
	{
		details->worstPlace = place;
	}
	if (((d->actionsFlagSet & ACTION_TOUCH_GROUND) == 0) && ((d->kartState == KS_NORMAL) || (d->kartState == KS_DRIFTING)))
	{
		details->airTicks += gGT->elapsedTimeMS;
	}
}

// What the next call of RB_Hazard_HurtDriver is about, and whose it was.
void SpecialNights_HitWith(s32 weapon, struct Driver *owner)
{
	s_snHitWeapon = weapon;
	s_snHitOwner = owner;
}

// The slot of a driver, or that of the track: crates that belong to a level have an owner that is no driver.
internal s32 SpecialNights_HitSlot(struct GameTracker *gGT, const struct Driver *driver)
{
	for (s32 i = 0; (driver != NULL) && (i < SN_HIT_DRIVERS); i++)
	{
		if (gGT->drivers[i] == driver)
		{
			return i;
		}
	}
	return SN_HIT_TRACK;
}

internal s32 SpecialNights_WeaponOfReason(s32 damageType, s32 reason, b32 crash)
{
	switch (reason)
	{
	case 1:
		return SN_HIT_BOMB;
	case 2:
		return (damageType == 2) ? SN_HIT_TNT : SN_HIT_BEAKER;
	case 3:
		return SN_HIT_ROCKET;
	case 4:
		return SN_HIT_BEAKER;
	case 5:
		return SN_HIT_TURBO;
	case 6:
		return SN_HIT_MASK;
	default:
		return crash ? SN_HIT_SHIELD : SN_HIT_TNT;
	}
}

// After every hit on a kart. landed: it did something (a shield or a mask didn't take it).
// crash: it came from touching the other kart.
void SpecialNights_CountHit(b32 landed, struct Driver *victim, struct Driver *attacker, s32 damageType, s32 reason, b32 crash)
{
	struct GameTracker *gGT = GAME_TRACKER;
	struct Driver *owner = (s_snHitOwner != NULL) ? s_snHitOwner : attacker;
	s32 weapon = s_snHitWeapon;

	s_snHitWeapon = SN_HIT_NONE;
	s_snHitOwner = NULL;
	if (!landed || (damageType == 0) || (gGT->trafficLightsTimer > 0) || ((gGT->gameMode1 & END_OF_RACE) != 0) ||
	    ((victim->actionsFlagSet & ACTION_RACE_FINISHED) != 0))
	{
		return;
	}

	const s32 to = SpecialNights_HitSlot(gGT, victim);
	const s32 from = SpecialNights_HitSlot(gGT, owner);
	if (to == SN_HIT_TRACK)
	{
		return;
	}
	if (weapon == SN_HIT_NONE)
	{
		weapon = (from == SN_HIT_TRACK) ? SN_HIT_BY_TRACK : SpecialNights_WeaponOfReason(damageType, reason, crash);
	}

	SpecialNights_ReplayHit(to, from, weapon);
	struct SpecialNightsLastHit *last = &s_snLastHit[to];
	const b32 same = (last->attacker == from) && (last->weapon == weapon) && (s_snHitFrame - last->frame <= SN_HIT_SAME_FRAMES);
	last->attacker = from;
	last->weapon = weapon;
	last->frame = s_snHitFrame;
	if (!same)
	{
		s_snHits[from][to][weapon]++;
	}
}

// The race's details and hits, in the transaction that writes its results.
internal b32 SpecialNights_DbInsertHits(sqlite3 *db, struct GameTracker *gGT, s64 raceID, s32 numDrivers)
{
	sqlite3_stmt *details = SpecialNights_DbPrepare(db, "INSERT INTO race_details (race_id, slot, worst_place, lead_ms, air_ms, drift_ms, longest_shot_ms, "
	                                                    "crates, wumpa, falls) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)");
	sqlite3_stmt *hits = SpecialNights_DbPrepare(db, "INSERT INTO race_hits (race_id, attacker_slot, victim_slot, weapon, hits) VALUES (?1, ?2, ?3, ?4, ?5)");
	b32 ok = (details != NULL) && (hits != NULL);

	for (s32 slot = 0; ok && (slot < numDrivers); slot++)
	{
		const struct Driver *d = gGT->drivers[slot];
		const b32 human = slot < gGT->numPlyrCurrGame;

		if (d == NULL)
		{
			continue;
		}
		sqlite3_bind_int64(details, 1, raceID);
		sqlite3_bind_int(details, 2, slot);
		if (s_snDetails[slot].worstPlace > 0)
		{
			sqlite3_bind_int(details, 3, s_snDetails[slot].worstPlace);
		}
		SpecialNights_DbBindTicksMs(details, 4, s_snDetails[slot].leadTicks);
		SpecialNights_DbBindTicksMs(details, 5, human ? s_snDetails[slot].airTicks : 0);
		SpecialNights_DbBindTicksMs(details, 6, human ? d->timeSpentDrifting : 0);
		SpecialNights_DbBindTicksMs(details, 7, d->longestShot);
		sqlite3_bind_int(details, 8, d->numTimesHitWeaponBox);
		sqlite3_bind_int(details, 9, d->numTimesWumpa);
		sqlite3_bind_int(details, 10, d->numTimesMaskGrab);
		ok = SpecialNights_DbStep(db, details, "insert race details");
	}

	for (s32 from = 0; ok && (from <= SN_HIT_TRACK); from++)
	{
		for (s32 to = 0; ok && (to < numDrivers); to++)
		{
			for (s32 weapon = 1; ok && (weapon < SN_HIT_WEAPON_COUNT); weapon++)
			{
				if ((s_snHits[from][to][weapon] == 0) || (gGT->drivers[to] == NULL))
				{
					continue;
				}
				sqlite3_bind_int64(hits, 1, raceID);
				if (from != SN_HIT_TRACK)
				{
					sqlite3_bind_int(hits, 2, from);
				}
				sqlite3_bind_int(hits, 3, to);
				SpecialNights_DbBindText(hits, 4, s_snHitNames[weapon]);
				sqlite3_bind_int(hits, 5, s_snHits[from][to][weapon]);
				ok = SpecialNights_DbStep(db, hits, "insert hits");
			}
		}
	}

	sqlite3_finalize(details);
	sqlite3_finalize(hits);
	return ok;
}

#endif
