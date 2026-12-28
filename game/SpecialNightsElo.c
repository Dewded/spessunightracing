#include <common.h>

// Special Nights: Elo ratings (native builds only).
//
// Nothing is stored: the ratings are replayed from every finished cup's races
// each time they are asked for. So old cups count, and so does a name that was
// corrected later. tools/special_nights/stats.py does the same sums.
//
// Every race is a match of each against each. All start at SN_ELO_START; a race
// moves a rating by at most SN_ELO_K, shared out over the opponents. The AI
// racers are one competitor, with the place of the best of them.

#if defined(CTR_NATIVE)
#include <math.h>

#define SN_ELO_START   1000.0
#define SN_ELO_K       24.0
#define SN_ELO_PLAYERS (SPECIAL_NIGHTS_ROSTER_MAX + 1)
#define SN_ELO_CUPS    96 // of the history, the latest

struct SpecialNightsEloPlayer
{
	char name[SPECIAL_NIGHTS_NAME_BYTES];
	double rating;
	double best;
	double change; // in the cups of temp.sn_scope
	s32 races;
	s16 history[SN_ELO_CUPS + 1]; // after each cup; [0] is before the first shown
};

struct SpecialNightsElo
{
	s32 count;
	s32 cups;
	struct SpecialNightsEloPlayer players[SN_ELO_PLAYERS];
};

global_variable struct SpecialNightsElo s_snElo;

internal struct SpecialNightsEloPlayer *SpecialNights_EloPlayer(struct SpecialNightsElo *elo, const char *name)
{
	for (s32 i = 0; i < elo->count; i++)
	{
		if (strcmp(elo->players[i].name, name) == 0)
		{
			return &elo->players[i];
		}
	}
	if (elo->count >= SN_ELO_PLAYERS)
	{
		return NULL;
	}

	struct SpecialNightsEloPlayer *player = &elo->players[elo->count++];
	memset(player, 0, sizeof(*player));
	snprintf(player->name, sizeof(player->name), "%s", name);
	player->rating = player->best = SN_ELO_START;
	for (s32 i = 0; i <= SN_ELO_CUPS; i++)
	{
		player->history[i] = (s16)SN_ELO_START;
	}
	return player;
}

// One race: racers in the order they came in.
internal void SpecialNights_EloRace(struct SpecialNightsEloPlayer **racers, s32 count, b32 inScope)
{
	double change[SN_ELO_PLAYERS] = {0};

	if (count < 2)
	{
		return;
	}
	for (s32 i = 0; i < count; i++)
	{
		for (s32 k = i + 1; k < count; k++)
		{
			// How sure it was that i would come in ahead of k, as it did.
			const double expected = 1.0 / (1.0 + pow(10.0, (racers[k]->rating - racers[i]->rating) / 400.0));
			const double step = SN_ELO_K * (1.0 - expected) / (count - 1);
			change[i] += step;
			change[k] -= step;
		}
	}
	for (s32 i = 0; i < count; i++)
	{
		racers[i]->rating += change[i];
		racers[i]->change += inScope ? change[i] : 0;
		racers[i]->races++;
		if (racers[i]->rating > racers[i]->best)
		{
			racers[i]->best = racers[i]->rating;
		}
	}
}

internal void SpecialNights_EloEndCup(struct SpecialNightsElo *elo)
{
	if (elo->cups == SN_ELO_CUPS)
	{
		for (s32 i = 0; i < elo->count; i++)
		{
			memmove(&elo->players[i].history[0], &elo->players[i].history[1], SN_ELO_CUPS * sizeof(elo->players[i].history[0]));
		}
		elo->cups--;
	}
	elo->cups++;
	for (s32 i = 0; i < elo->count; i++)
	{
		elo->players[i].history[elo->cups] = (s16)lround(elo->players[i].rating);
	}
}

// Fills s_snElo. temp.sn_scope (SpecialNights_DbScope) must exist; it may be empty.
internal b32 SpecialNights_LoadElo(sqlite3 *db)
{
	struct SpecialNightsElo *elo = &s_snElo;
	struct SpecialNightsEloPlayer *racers[SN_ELO_PLAYERS];
	char cupRun[32] = "";
	s64 raceID = -1;
	s32 count = 0;
	b32 inScope = false;
	sqlite3_stmt *stmt = SpecialNights_DbPrepare(db, "SELECT race_id, cup_run, player, cup_run IN (SELECT cup_run FROM temp.sn_scope) "
	                                                 "FROM counted_race_places ORDER BY cup_run, track_index, place");

	elo->count = 0;
	elo->cups = 0;
	if (stmt == NULL)
	{
		return false;
	}
	for (;;)
	{
		const b32 row = sqlite3_step(stmt) == SQLITE_ROW;
		const char *run = row ? (const char *)sqlite3_column_text(stmt, 1) : "";

		if (!row || (sqlite3_column_int64(stmt, 0) != raceID))
		{
			SpecialNights_EloRace(racers, count, inScope);
			count = 0;
		}
		if ((cupRun[0] != 0) && (!row || (strcmp(run, cupRun) != 0)))
		{
			SpecialNights_EloEndCup(elo);
		}
		if (!row)
		{
			break;
		}
		raceID = sqlite3_column_int64(stmt, 0);
		snprintf(cupRun, sizeof(cupRun), "%s", run);
		inScope = sqlite3_column_int(stmt, 3) != 0;
		if (count < SN_ELO_PLAYERS)
		{
			racers[count] = SpecialNights_EloPlayer(elo, (const char *)sqlite3_column_text(stmt, 2));
			count += (racers[count] != NULL) ? 1 : 0;
		}
	}
	sqlite3_finalize(stmt);

	// Highest first.
	for (s32 i = 1; i < elo->count; i++)
	{
		for (s32 k = i; (k > 0) && (elo->players[k].rating > elo->players[k - 1].rating); k--)
		{
			const struct SpecialNightsEloPlayer swap = elo->players[k];
			elo->players[k] = elo->players[k - 1];
			elo->players[k - 1] = swap;
		}
	}
	return true;
}

internal const struct SpecialNightsEloPlayer *SpecialNights_FindElo(const char *name)
{
	for (s32 i = 0; i < s_snElo.count; i++)
	{
		if (strcmp(s_snElo.players[i].name, name) == 0)
		{
			return &s_snElo.players[i];
		}
	}
	return NULL;
}

#endif
