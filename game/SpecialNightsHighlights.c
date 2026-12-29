#include <common.h>

// Special Nights: what everyone was best at, in a cup or a whole night (native
// builds only).
//
// Each award is a query over the results of the cups in question. It gives
// player, value (more is better) and a line of text, best first. The further
// the best is ahead of the next, the more the award counts. Everyone gets the
// best award they won; who won none still gets something of their own.

#if defined(CTR_NATIVE)

#define SN_AWARD_PLAYERS  SPECIAL_NIGHTS_ROSTER_MAX
#define SN_AWARD_SHOWN    2 // per player
#define SN_AWARD_WON      160
#define SN_AWARD_LAP      "printf('%d:%02d.%02d', best_lap_ms / 60000, best_lap_ms / 1000 % 60, best_lap_ms / 10 % 100)"
#define SN_AWARD_CLOCK(x) "printf('%d:%02d', " x " / 60000, " x " / 1000 % 60)"
#define SN_AWARD_NTH(x)   "(" x " || CASE " x " WHEN 1 THEN 'ST' WHEN 2 THEN 'ND' WHEN 3 THEN 'RD' ELSE 'TH' END)"
#define SN_AWARD_HITS(weapons, noun, least)                                                                                 \
	"SELECT attacker, SUM(hits), SUM(hits) || ' " noun "' || CASE SUM(hits) WHEN 1 THEN '' ELSE 'S' END FROM temp.sn_hits " \
	"WHERE attacker_human = 1 AND own = 0 AND weapon IN (" weapons ") GROUP BY attacker HAVING SUM(hits) >= " least " ORDER BY 2 DESC"
#define SN_AWARD_MOST(value, text, least) \
	"SELECT player, SUM(" value "), " text " FROM temp.sn_rows GROUP BY player HAVING SUM(" value ") >= " least " ORDER BY 2 DESC"
// The best on the track of row s before the cups this is about; nothing where nobody had one.
#define SN_AWARD_OLD_COMBO \
	"(SELECT MAX(o.combo) FROM main.counted_fires o WHERE o.level_id = s.level_id AND o.cup_run NOT IN (SELECT cup_run FROM temp.sn_scope))"

enum SpecialNightsAwardKind
{
	SN_AWARD_BEST, // for the best alone
	SN_AWARD_EACH, // everyone in the answer has one of their own
};

struct SpecialNightsAward
{
	const char *title;
	s32 worth; // out of 100 or so, before the lead over the next is added
	s32 kind;
	const char *sql;
};

global_variable const struct SpecialNightsAward s_snAwards[] = {
    {"TRACK RECORD", 130, SN_AWARD_EACH,
     "SELECT player, 1.0 * (old - best_lap_ms) / old, " SN_AWARD_LAP " || ', ' || track_name FROM ("
     "SELECT s.*, (SELECT MIN(o.best_lap_ms) FROM main.counted_race_results o WHERE o.level_id = s.level_id AND o.human = 1 "
     "AND o.cup_run NOT IN (SELECT cup_run FROM temp.sn_scope)) AS old, "
     "ROW_NUMBER() OVER (PARTITION BY s.level_id ORDER BY s.best_lap_ms) AS n FROM temp.sn_rows s WHERE s.best_lap_ms IS NOT NULL) "
     "WHERE n = 1 AND best_lap_ms < old ORDER BY 2 DESC"},
    {"ON FIRE", 150, SN_AWARD_BEST,
     "SELECT player, combo, CASE WHEN combo > " SN_AWARD_OLD_COMBO " THEN 'X' || combo || ', ' || track_name || ' RECORD' "
     "ELSE combo || ' IN A ROW, ' || track_name END "
     "FROM (SELECT *, ROW_NUMBER() OVER (PARTITION BY player ORDER BY combo DESC, longest_ms DESC) AS n FROM temp.sn_rows) s "
     "WHERE n = 1 AND combo >= 5 ORDER BY 2 DESC"},
    {"COMBO RECORD", 125, SN_AWARD_EACH, // the others that were one
     "SELECT player, 1, 'X' || combo || ', ' || track_name FROM (SELECT *, ROW_NUMBER() OVER (PARTITION BY level_id ORDER BY combo DESC) AS n "
     "FROM temp.sn_rows) s WHERE n = 1 AND combo >= 5 AND combo > " SN_AWARD_OLD_COMBO
     " AND combo < (SELECT MAX(combo) FROM temp.sn_rows) ORDER BY combo DESC"},
    {"FASTEST LAPS", 110, SN_AWARD_BEST,
     "SELECT player, COUNT(*), CASE COUNT(*) WHEN 1 THEN " SN_AWARD_LAP " || ', ' || track_name ELSE 'BEST ON ' || COUNT(*) || ' TRACKS' END FROM ("
     "SELECT *, ROW_NUMBER() OVER (PARTITION BY level_id ORDER BY best_lap_ms) AS n FROM temp.sn_rows WHERE best_lap_ms IS NOT NULL) "
     "WHERE n = 1 GROUP BY player ORDER BY 2 DESC"},
    {"SHARPSHOOTER", 110, SN_AWARD_BEST, SN_AWARD_HITS("'BOMB', 'ROCKET', 'BEAKER', 'TNT', 'NITRO', 'WARP ORB', 'MASK', 'SHIELD', 'TURBO'", "HIT", "3")},
    {"COMEBACK", 100, SN_AWARD_BEST,
     "SELECT player, worst_place - place, " SN_AWARD_NTH("worst_place") " || ' TO ' || " SN_AWARD_NTH(
         "place") " || ', ' || track_name "
                  "FROM (SELECT *, ROW_NUMBER() OVER (PARTITION BY player ORDER BY worst_place - place DESC) AS n FROM temp.sn_rows WHERE worst_place - place "
                  ">= 2) "
                  "WHERE n = 1 ORDER BY 2 DESC"},
    {"ON THE RISE", 100, SN_AWARD_BEST, NULL}, // Elo
    {"BY A HAIR", 100, SN_AWARD_BEST,
     "SELECT player, -gap, printf('BEAT %s BY .%02d', other, gap / 10) FROM ("
     "SELECT a.player, b.player AS other, b.race_time_ms - a.race_time_ms AS gap FROM temp.sn_rows a "
     "JOIN temp.sn_rows b ON b.race_id = a.race_id AND b.place = a.place + 1 WHERE a.finished = 1 AND b.finished = 1) "
     "WHERE gap BETWEEN 0 AND 400 ORDER BY gap"},
    {"LED THE WAY", 95, SN_AWARD_BEST, SN_AWARD_MOST("lead_ms", "'IN FRONT FOR ' || " SN_AWARD_CLOCK("SUM(lead_ms)"), "20000")},
    {"LATE BLOOMER", 95, SN_AWARD_BEST,
     "SELECT a.player, a.place - b.place, " SN_AWARD_NTH("a.place") " || ' AT FIRST, THEN ' || " SN_AWARD_NTH(
         "b.place") " FROM temp.sn_rows a "
                    "JOIN temp.sn_rows b ON b.cup_run = a.cup_run AND b.slot = a.slot AND b.track_index = 3 "
                    "WHERE a.track_index = 0 AND a.place - b.place >= 2 ORDER BY 2 DESC"},
    {"ROCK SOLID", 90, SN_AWARD_BEST,
     "SELECT player, -MAX(place), 'NEVER BELOW ' || " SN_AWARD_NTH("MAX(place)") " FROM temp.sn_rows GROUP BY player "
                                                                                 "HAVING MAX(place) <= 5 AND COUNT(*) >= 3 ORDER BY 2 DESC"},
    {"SLIPPERY", 90, SN_AWARD_BEST,
     "SELECT player, -1.0 * taken / races, CASE taken WHEN 0 THEN 'NOT HIT ONCE' WHEN 1 THEN 'HIT ONLY ONCE' ELSE 'HIT ONLY ' || taken || ' TIMES' END FROM ("
     "SELECT player, COUNT(*) AS races, COALESCE((SELECT SUM(hits) FROM temp.sn_hits h WHERE h.victim = r.player AND h.own = 0 AND h.weapon <> 'CLOCK'), 0) AS "
     "taken "
     "FROM temp.sn_rows r WHERE worst_place IS NOT NULL GROUP BY player) ORDER BY 2 DESC"},
    {"ROCKET SCIENTIST", 88, SN_AWARD_BEST, SN_AWARD_HITS("'ROCKET'", "ROCKET HIT", "2")},
    {"BOWLER", 88, SN_AWARD_BEST, SN_AWARD_HITS("'BOMB'", "BOMB HIT", "2")},
    {"DEMOLITION EXPERT", 88, SN_AWARD_BEST, SN_AWARD_HITS("'TNT', 'NITRO'", "CRATE HIT", "2")},
    {"MAD CHEMIST", 88, SN_AWARD_BEST, SN_AWARD_HITS("'BEAKER'", "BEAKER HIT", "2")},
    {"MASKED MENACE", 88, SN_AWARD_BEST, SN_AWARD_HITS("'MASK'", "MASK HIT", "1")},
    {"STEAMROLLER", 88, SN_AWARD_BEST, SN_AWARD_HITS("'TURBO'", "FLAT DRIVER", "1")},
    {"WRECKING BALL", 88, SN_AWARD_BEST, SN_AWARD_HITS("'SHIELD'", "SHIELD HIT", "1")},
    {"ORB KEEPER", 88, SN_AWARD_BEST, SN_AWARD_HITS("'WARP ORB'", "WARP ORB HIT", "1")},
    {"CLOCKMAKER", 75, SN_AWARD_BEST, SN_AWARD_HITS("'CLOCK'", "SLOWED DRIVER", "1")},
    {"BAD BLOOD", 85, SN_AWARD_BEST,
     "SELECT attacker, SUM(hits), 'HIT ' || victim || ' ' || SUM(hits) || ' TIMES' FROM temp.sn_hits "
     "WHERE attacker_human = 1 AND victim_human = 1 AND own = 0 AND weapon <> 'CLOCK' GROUP BY attacker, victim HAVING SUM(hits) >= 3 ORDER BY 2 DESC"},
    {"ETERNAL FLAME", 90, SN_AWARD_BEST, // unless it is the fire of the best combo
     "SELECT player, MAX(longest_ms), " SN_AWARD_CLOCK(
         "longest_ms") " || ' ON ' || track_name FROM temp.sn_rows "
                       "WHERE (SELECT combo FROM temp.sn_rows ORDER BY longest_ms DESC LIMIT 1) < (SELECT MAX(combo) FROM temp.sn_rows) "
                       "GROUP BY player HAVING MAX(longest_ms) >= 8000 ORDER BY 2 DESC"},
    {"PERFECTIONIST", 88, SN_AWARD_BEST, SN_AWARD_MOST("perfect_turbos", "SUM(perfect_turbos) || ' PERFECT TURBOS'", "5")},
    {"TOP SPEED", 85, SN_AWARD_BEST, "SELECT player, MAX(top_speed), 'ON ' || track_name FROM temp.sn_rows GROUP BY player ORDER BY 2 DESC"},
    {"HIGH FLYER", 80, SN_AWARD_BEST, SN_AWARD_MOST("air_ms", SN_AWARD_CLOCK("SUM(air_ms)") " || ' IN THE AIR'", "5000")},
    {"SIDEWAYS", 80, SN_AWARD_BEST, SN_AWARD_MOST("drift_ms", SN_AWARD_CLOCK("SUM(drift_ms)") " || ' OF DRIFTING'", "5000")},
    {"TURBO ADDICT", 80, SN_AWARD_BEST, SN_AWARD_MOST("turbo_ms", SN_AWARD_CLOCK("SUM(turbo_ms)") " || ' ON TURBO'", "5000")},
    {"LONG SHOT", 80, SN_AWARD_BEST,
     "SELECT player, MAX(longest_shot_ms), printf('A SHOT OF %d.%d SECONDS', longest_shot_ms / 1000, longest_shot_ms / 100 % 10) FROM temp.sn_rows "
     "GROUP BY player HAVING MAX(longest_shot_ms) >= 2000 ORDER BY 2 DESC"},
    {"OWN RECORD", 78, SN_AWARD_EACH,
     "SELECT player, MAX(better), " SN_AWARD_LAP " || ', ' || track_name FROM (SELECT s.*, 1.0 * ((SELECT MIN(o.best_lap_ms) "
     "FROM main.counted_race_results o WHERE o.level_id = s.level_id AND o.player = s.player AND o.cup_run NOT IN (SELECT cup_run FROM temp.sn_scope)) "
     "- s.best_lap_ms) / s.best_lap_ms AS better FROM temp.sn_rows s) WHERE better > 0 GROUP BY player ORDER BY 2 DESC"},
    {"TURBO MACHINE", 70, SN_AWARD_BEST, SN_AWARD_MOST("turbos", "SUM(turbos) || ' TURBOS'", "10")},
    {"CRATE HUNTER", 65, SN_AWARD_BEST, SN_AWARD_MOST("crates", "SUM(crates) || ' WEAPON CRATES'", "5")},
    {"FRUIT LOVER", 65, SN_AWARD_BEST, SN_AWARD_MOST("wumpa", "SUM(wumpa) || ' WUMPA FRUIT'", "10")},
    {"SAFE HANDS", 60, SN_AWARD_BEST,
     "SELECT player, -1.0 * SUM(falls) / COUNT(*), CASE SUM(falls) WHEN 0 THEN 'NEVER FELL OFF' WHEN 1 THEN 'FELL OFF JUST ONCE' "
     "ELSE 'FELL OFF ' || SUM(falls) || ' TIMES' END FROM temp.sn_rows WHERE falls IS NOT NULL GROUP BY player ORDER BY 2 DESC"},
    {"TOUGH AS NAILS", 55, SN_AWARD_BEST,
     "SELECT victim, SUM(hits), 'TOOK ' || SUM(hits) || ' HITS' FROM temp.sn_hits WHERE victim_human = 1 AND own = 0 AND weapon <> 'CLOCK' "
     "GROUP BY victim HAVING SUM(hits) >= 5 ORDER BY 2 DESC"},
    {"OWN GOAL", 45, SN_AWARD_BEST,
     "SELECT attacker, SUM(hits), 'HIT THEMSELVES ' || SUM(hits) || ' TIMES' FROM temp.sn_hits WHERE attacker_human = 1 AND own = 1 "
     "GROUP BY attacker HAVING SUM(hits) >= 2 ORDER BY 2 DESC"},
    {"BEST RACE", 10, SN_AWARD_EACH,
     "SELECT player, -MIN(place), " SN_AWARD_NTH("MIN(place)") " || ', ' || track_name FROM temp.sn_rows GROUP BY player ORDER BY 2 DESC"},
};

struct SpecialNightsAwardWon
{
	s32 player;
	s32 award;
	s32 score;
	char detail[40];
};

struct SpecialNightsShine
{
	char player[SPECIAL_NIGHTS_NAME_BYTES];
	char name[SPECIAL_NIGHTS_DISPLAY_BYTES];
	s32 count;
	char title[SN_AWARD_SHOWN][24];
	char detail[SN_AWARD_SHOWN][40];
};

global_variable struct SpecialNightsShine s_snShine[SN_AWARD_PLAYERS];
global_variable s32 s_snShineCount;

// Which cups the next questions are about: sql gives cup_run, and may use ?1.
internal b32 SpecialNights_DbScope(sqlite3 *db, const char *sql, const char *text, s64 number)
{
	char insert[256];
	sqlite3_stmt *stmt;
	b32 ok = SpecialNights_DbExec(
	    db,
	    "DROP VIEW IF EXISTS temp.sn_rows; DROP VIEW IF EXISTS temp.sn_hits; DROP TABLE IF EXISTS temp.sn_scope; "
	    "CREATE TEMP TABLE sn_scope (cup_run TEXT PRIMARY KEY);"
	    "CREATE TEMP VIEW sn_rows AS SELECT rr.race_id, rr.slot, rr.player, rr.place, rr.finished, rr.race_time_ms, rr.best_lap_ms, "
	    "rr.turbo_ms, rr.top_speed, rr.turbos, rr.cup_run, rr.track_index, rr.level_id, rr.track_name, d.worst_place, d.lead_ms, d.air_ms, "
	    "d.drift_ms, d.longest_shot_ms, d.crates, d.wumpa, d.falls, f.combo, f.longest_ms, f.perfect_turbos FROM main.counted_race_results rr "
	    "LEFT JOIN main.race_details d ON d.race_id = rr.race_id AND d.slot = rr.slot "
	    "LEFT JOIN main.race_fires f ON f.race_id = rr.race_id AND f.slot = rr.slot "
	    "WHERE rr.human = 1 AND rr.cup_run IN (SELECT cup_run FROM sn_scope);"
	    "CREATE TEMP VIEW sn_hits AS SELECT * FROM main.counted_hits WHERE cup_run IN (SELECT cup_run FROM sn_scope);",
	    "scope");
	if (!ok || (sql == NULL))
	{
		return ok;
	}
	snprintf(insert, sizeof(insert), "INSERT INTO temp.sn_scope %s", sql);
	stmt = SpecialNights_DbPrepare(db, insert);
	if (stmt == NULL)
	{
		return false;
	}
	if (text != NULL)
	{
		SpecialNights_DbBindText(stmt, 1, text);
	}
	else if (sqlite3_bind_parameter_count(stmt) > 0)
	{
		sqlite3_bind_int64(stmt, 1, number);
	}
	ok = SpecialNights_DbStep(db, stmt, "fill scope");
	sqlite3_finalize(stmt);
	return ok;
}

internal s32 SpecialNights_ShinePlayer(const char *player)
{
	for (s32 i = 0; (player != NULL) && (i < s_snShineCount); i++)
	{
		if (strcmp(s_snShine[i].player, player) == 0)
		{
			return i;
		}
	}
	return -1;
}

internal void SpecialNights_GiveAward(const struct SpecialNightsAwardWon *won)
{
	struct SpecialNightsShine *shine = &s_snShine[won->player];
	snprintf(shine->title[shine->count], sizeof(shine->title[0]), "%s", s_snAwards[won->award].title);
	SpecialNights_FoldDisplayName(won->detail, shine->detail[shine->count], sizeof(shine->detail[0]));
	shine->count++;
}

// Fills s_snShine for the cups of temp.sn_scope, whoever came last first.
internal void SpecialNights_LoadHighlights(sqlite3 *db, s32 most)
{
	static struct SpecialNightsAwardWon won[SN_AWARD_WON];
	b32 given[len(s_snAwards)] = {0};
	s32 numWon = 0;
	sqlite3_stmt *stmt =
	    SpecialNights_DbPrepare(db, "SELECT player FROM counted_player_cup_places WHERE human = 1 AND cup_run IN (SELECT cup_run FROM temp.sn_scope) "
	                                "GROUP BY player ORDER BY SUM(place_points), SUM(cup_points), player");

	s_snShineCount = 0;
	memset(s_snShine, 0, sizeof(s_snShine));
	while ((stmt != NULL) && (s_snShineCount < SN_AWARD_PLAYERS) && (sqlite3_step(stmt) == SQLITE_ROW))
	{
		struct SpecialNightsShine *shine = &s_snShine[s_snShineCount++];
		snprintf(shine->player, sizeof(shine->player), "%s", (const char *)sqlite3_column_text(stmt, 0));
		SpecialNights_FoldDisplayName(shine->player, shine->name, sizeof(shine->name));
	}
	sqlite3_finalize(stmt);

	for (s32 a = 0; a < (s32)len(s_snAwards); a++)
	{
		const struct SpecialNightsAward *award = &s_snAwards[a];
		const s32 first = numWon;
		double best = 0;
		double lead = 1; // of the best over the next, 0 to 1

		if (award->sql == NULL)
		{
			continue;
		}
		stmt = SpecialNights_DbPrepare(db, award->sql);
		for (s32 row = 0; (stmt != NULL) && (sqlite3_step(stmt) == SQLITE_ROW); row++)
		{
			const s32 player = SpecialNights_ShinePlayer((const char *)sqlite3_column_text(stmt, 0));
			const double value = sqlite3_column_double(stmt, 1);
			b32 had = false;

			if (row == 0)
			{
				best = value;
			}
			else if ((award->kind == SN_AWARD_BEST) && (value < best))
			{
				const double size = fmax(fabs(best), fabs(value));
				lead = fmin((size > 0) ? (best - value) / size : 0, lead);
				break;
			}
			else if (award->kind == SN_AWARD_BEST)
			{
				lead = 0; // shared: any of them may have it
			}
			for (s32 i = first; i < numWon; i++)
			{
				had |= (won[i].player == player);
			}
			if ((player >= 0) && !had && (numWon < SN_AWARD_WON))
			{
				won[numWon].player = player;
				won[numWon].award = a;
				snprintf(won[numWon].detail, sizeof(won[numWon].detail), "%s", (const char *)sqlite3_column_text(stmt, 2));
				numWon++;
			}
		}
		sqlite3_finalize(stmt);
		for (s32 i = first; i < numWon; i++)
		{
			won[i].score = award->worth + ((award->kind == SN_AWARD_BEST) ? (s32)(lead * 60) - ((lead == 0) ? 30 : 0) : 0);
		}
	}

	// Who climbed most in the ratings. This one is no query: a row of the table without any.
	if (SpecialNights_LoadElo(db))
	{
		const struct SpecialNightsEloPlayer *climber = NULL;
		for (s32 i = 0; i < s_snElo.count; i++)
		{
			const struct SpecialNightsEloPlayer *player = &s_snElo.players[i];
			if ((SpecialNights_ShinePlayer(player->name) >= 0) && (player->change >= 1.0) && ((climber == NULL) || (player->change > climber->change)))
			{
				climber = player;
			}
		}
		for (s32 a = 0; (climber != NULL) && (numWon < SN_AWARD_WON) && (a < (s32)len(s_snAwards)); a++)
		{
			if (s_snAwards[a].sql == NULL)
			{
				won[numWon].player = SpecialNights_ShinePlayer(climber->name);
				won[numWon].award = a;
				won[numWon].score = s_snAwards[a].worth;
				snprintf(won[numWon].detail, sizeof(won[numWon].detail), "+%d ELO", (int)lround(climber->change));
				numWon++;
			}
		}
	}

	// First everybody's best, then a second one for all if there is room.
	for (s32 round = 0; round < most; round++)
	{
		for (s32 p = 0; p < s_snShineCount; p++)
		{
			s32 best = -1;
			if (s_snShine[p].count > round)
			{
				continue;
			}
			for (s32 i = 0; i < numWon; i++)
			{
				const b32 taken = given[won[i].award] && (s_snAwards[won[i].award].kind == SN_AWARD_BEST);
				if ((won[i].player == p) && (won[i].score > 0) && !taken && ((best < 0) || (won[i].score > won[best].score)))
				{
					best = i;
				}
			}
			// A second award has to say something; the first may be anything.
			if ((best >= 0) && ((round == 0) || (won[best].score > 50)))
			{
				given[won[best].award] = true;
				SpecialNights_GiveAward(&won[best]);
				won[best].score = 0;
			}
		}
	}
}

#endif
