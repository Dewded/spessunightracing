#include <common.h>

// Special Nights: a Spessu Night, the evening run by the game (native builds only).
//
// Who is here, who drives next, which cup is next. All of it lives in the
// database: a night goes on where it was after a restart, and a corrected name
// changes who has driven with whom, and so who is drawn next. Who drives is
// drawn by SpecialNightsDraw.c; the screens are in 230/MM_SpecialNight.c.
//
// ("Evening" in names here, as "night" is also the light the tracks can have.)

#if defined(CTR_NATIVE)

#define SN_EVENING_HOURS     12 // a night nobody ended is over after this long without a cup
#define SN_EVENING_OPPONENTS 4  // easy, medium, hard, none
#define SN_EVENING_NO_AI     3
#define SN_EVENING_CUPS      4
#define SN_EVENING_SEATS     4 // a Spessu Night is always the four of a split screen

struct SpecialNightsEvening
{
	s64 id; // 0 while there is none
	s32 opponents;
	s32 nextCup;
	s32 round;
	s32 drawnAfter; // how many cups had been driven when `driving` was drawn, -1: draw again
	u32 present;    // people are bits, by their place in the roster
	u32 driving;
	// Worked out from the cups driven:
	s32 cups;
	u32 last;
	s32 numPlayed;
	u32 played[SN_DRAW_MAX_LINEUPS];
	u8 waited[SN_DRAW_MAX_PEOPLE];
};

global_variable struct SpecialNightsEvening s_snEvening;
global_variable b32 s_snEveningCup; // the cup being set up or driven belongs to the night
global_variable b32 s_snCupToShow;  // a cup has just been recorded, its highlights are still to be shown
global_variable u32 s_snEveningRandom;
global_variable char s_snPodium[3][SPECIAL_NIGHTS_DISPLAY_BYTES]; // who stands on it, "" for AI racers

b32 SpecialNights_EveningCup(void)
{
	return s_snEveningCup;
}

internal s32 SpecialNights_RosterIndex(const char *name)
{
	SpecialNights_LoadRoster();
	for (s32 i = 0; (name != NULL) && (i < s_specialNightsRosterCount); i++)
	{
		if (strcmp(s_specialNightsRoster[i], name) == 0)
		{
			return i;
		}
	}
	return -1;
}

// ---------------------------------------------------------------------------
// In and out of the database

// Who drove in each finished cup of the night, oldest first.
internal void SpecialNights_EveningLoadCups(sqlite3 *db)
{
	struct SpecialNightsEvening *e = &s_snEvening;
	char cupRun[32] = "";
	s32 round = 0;
	u32 mask = 0;
	sqlite3_stmt *stmt = SpecialNights_DbPrepare(db, "SELECT nc.cup_run, nc.round, r.player FROM night_cups nc JOIN cup_runs c ON c.cup_run = nc.cup_run "
	                                                 "JOIN cup_results r ON r.cup_run = nc.cup_run AND r.human = 1 "
	                                                 "WHERE nc.night = ?1 AND c.completed = 1 ORDER BY nc.cup_run");

	e->cups = 0;
	e->last = 0;
	e->numPlayed = 0;
	memset(e->waited, 0, sizeof(e->waited));
	if (stmt == NULL)
	{
		return;
	}
	sqlite3_bind_int64(stmt, 1, e->id);
	for (;;)
	{
		const b32 row = sqlite3_step(stmt) == SQLITE_ROW;
		const char *run = row ? (const char *)sqlite3_column_text(stmt, 0) : "";

		if ((cupRun[0] != 0) && (strcmp(run, cupRun) != 0))
		{
			e->cups++;
			e->last = mask;
			for (s32 p = 0; p < SN_DRAW_MAX_PEOPLE; p++)
			{
				e->waited[p] = (((mask >> p) & 1) != 0) ? 0 : (u8)((e->waited[p] < 255) ? e->waited[p] + 1 : 255);
			}
			if ((round == e->round) && (e->numPlayed < SN_DRAW_MAX_LINEUPS))
			{
				e->played[e->numPlayed++] = mask;
			}
			mask = 0;
		}
		if (!row)
		{
			break;
		}
		snprintf(cupRun, sizeof(cupRun), "%s", run);
		round = sqlite3_column_int(stmt, 1);
		const s32 player = SpecialNights_RosterIndex((const char *)sqlite3_column_text(stmt, 2));
		mask |= (player >= 0) ? 1u << player : 0;
	}
	sqlite3_finalize(stmt);
}

// The night that is on, if there is one. One left open since yesterday is over.
internal void SpecialNights_EveningLoad(sqlite3 *db)
{
	struct SpecialNightsEvening *e = &s_snEvening;
	char close[200];
	sqlite3_stmt *stmt;

	memset(e, 0, sizeof(*e));
	snprintf(close, sizeof(close),
	         "UPDATE nights SET ended_at = updated_at WHERE ended_at IS NULL AND updated_at < strftime('%%Y-%%m-%%dT%%H:%%M:%%S', 'now', 'localtime', "
	         "'-%d hours')",
	         SN_EVENING_HOURS);
	SpecialNights_DbExec(db, close, "close old nights");

	stmt = SpecialNights_DbPrepare(db, "SELECT night, opponents, next_cup, round, drawn_after FROM nights WHERE ended_at IS NULL ORDER BY night DESC LIMIT 1");
	if ((stmt != NULL) && (sqlite3_step(stmt) == SQLITE_ROW))
	{
		e->id = sqlite3_column_int64(stmt, 0);
		e->opponents = sqlite3_column_int(stmt, 1) & (SN_EVENING_OPPONENTS - 1);
		e->nextCup = sqlite3_column_int(stmt, 2) & (SN_EVENING_CUPS - 1);
		e->round = sqlite3_column_int(stmt, 3);
		e->drawnAfter = sqlite3_column_int(stmt, 4);
	}
	sqlite3_finalize(stmt);
	if (e->id == 0)
	{
		return;
	}

	stmt = SpecialNights_DbPrepare(db, "SELECT player, present, driving FROM night_players WHERE night = ?1");
	if (stmt != NULL)
	{
		sqlite3_bind_int64(stmt, 1, e->id);
		while (sqlite3_step(stmt) == SQLITE_ROW)
		{
			const s32 player = SpecialNights_RosterIndex((const char *)sqlite3_column_text(stmt, 0));
			if (player >= 0)
			{
				e->present |= (sqlite3_column_int(stmt, 1) != 0) ? 1u << player : 0;
				e->driving |= (sqlite3_column_int(stmt, 2) != 0) ? 1u << player : 0;
			}
		}
		sqlite3_finalize(stmt);
	}
	e->driving &= e->present;
	SpecialNights_EveningLoadCups(db);
}

// Reads the night again, for a screen that is about to be shown.
internal void SpecialNights_EveningRefresh(void)
{
	sqlite3 *db = SpecialNights_DbOpen();

	if (db != NULL)
	{
		SpecialNights_EveningLoad(db);
		sqlite3_close(db);
	}
}

internal b32 SpecialNights_EveningSavePlayers(sqlite3 *db)
{
	struct SpecialNightsEvening *e = &s_snEvening;
	sqlite3_stmt *name = SpecialNights_DbPrepare(db, "INSERT OR IGNORE INTO players (name) VALUES (?1)");
	sqlite3_stmt *stmt = SpecialNights_DbPrepare(db, "INSERT INTO night_players (night, player, present, driving) VALUES (?1, ?2, ?3, ?4) "
	                                                 "ON CONFLICT (night, player) DO UPDATE SET present = excluded.present, driving = excluded.driving");
	b32 ok = (name != NULL) && (stmt != NULL);

	for (s32 i = 0; ok && (i < s_specialNightsRosterCount); i++)
	{
		SpecialNights_DbBindText(name, 1, s_specialNightsRoster[i]);
		ok = SpecialNights_DbStep(db, name, "insert player");
		sqlite3_bind_int64(stmt, 1, e->id);
		SpecialNights_DbBindText(stmt, 2, s_specialNightsRoster[i]);
		sqlite3_bind_int(stmt, 3, (e->present >> i) & 1);
		sqlite3_bind_int(stmt, 4, (e->driving >> i) & 1);
		ok = ok && SpecialNights_DbStep(db, stmt, "save night player");
	}
	sqlite3_finalize(name);
	sqlite3_finalize(stmt);
	return ok;
}

// Writes the night; a new one gets its number here.
internal b32 SpecialNights_EveningSave(void)
{
	struct SpecialNightsEvening *e = &s_snEvening;
	char now[32];
	sqlite3 *db = SpecialNights_DbOpen();
	sqlite3_stmt *stmt;
	b32 ok;

	if (db == NULL)
	{
		return false;
	}
	SpecialNights_LocalTime(now, sizeof(now), "%Y-%m-%dT%H:%M:%S");
	ok = SpecialNights_DbExec(db, "BEGIN IMMEDIATE", "begin");
	stmt =
	    SpecialNights_DbPrepare(db, (e->id == 0) ? "INSERT INTO nights (seats, opponents, next_cup, round, drawn_after, updated_at, started_at) "
	                                               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?6)"
	                                             : "UPDATE nights SET seats = ?1, opponents = ?2, next_cup = ?3, round = ?4, drawn_after = ?5, updated_at = ?6 "
	                                               "WHERE night = ?7");
	ok = ok && (stmt != NULL);
	if (ok)
	{
		sqlite3_bind_int(stmt, 1, SN_EVENING_SEATS);
		sqlite3_bind_int(stmt, 2, e->opponents);
		sqlite3_bind_int(stmt, 3, e->nextCup);
		sqlite3_bind_int(stmt, 4, e->round);
		sqlite3_bind_int(stmt, 5, e->drawnAfter);
		SpecialNights_DbBindText(stmt, 6, now);
		if (e->id != 0)
		{
			sqlite3_bind_int64(stmt, 7, e->id);
		}
		ok = SpecialNights_DbStep(db, stmt, "save night");
	}
	sqlite3_finalize(stmt);
	const s64 id = (e->id != 0) ? e->id : sqlite3_last_insert_rowid(db);
	if (ok)
	{
		e->id = id;
		ok = SpecialNights_EveningSavePlayers(db);
	}
	ok = SpecialNights_DbExec(db, ok ? "COMMIT" : "ROLLBACK", "save night") && ok;
	sqlite3_close(db);
	return ok;
}

internal void SpecialNights_EveningEnd(void)
{
	char now[32];
	sqlite3 *db = SpecialNights_DbOpen();
	sqlite3_stmt *stmt;

	if (db == NULL)
	{
		return;
	}
	SpecialNights_LocalTime(now, sizeof(now), "%Y-%m-%dT%H:%M:%S");
	// A night without a cup never was.
	stmt = SpecialNights_DbPrepare(db, (s_snEvening.cups > 0) ? "UPDATE nights SET ended_at = ?2 WHERE night = ?1" : "DELETE FROM nights WHERE night = ?1");
	if (stmt != NULL)
	{
		sqlite3_bind_int64(stmt, 1, s_snEvening.id);
		if (s_snEvening.cups > 0)
		{
			SpecialNights_DbBindText(stmt, 2, now);
		}
		SpecialNights_DbStep(db, stmt, "end night");
		sqlite3_finalize(stmt);
	}
	sqlite3_close(db);
	s_snEvening.id = 0;
}

// The next cup after the last one of any night, so that the cups take turns.
internal s32 SpecialNights_EveningFirstCup(sqlite3 *db)
{
	s32 cup = 0;
	sqlite3_stmt *stmt = SpecialNights_DbPrepare(db, "SELECT c.cup_id FROM night_cups nc JOIN cup_runs c ON c.cup_run = nc.cup_run "
	                                                 "WHERE c.completed = 1 ORDER BY nc.cup_run DESC LIMIT 1");
	if ((stmt != NULL) && (sqlite3_step(stmt) == SQLITE_ROW))
	{
		cup = (sqlite3_column_int(stmt, 0) + 1) & (SN_EVENING_CUPS - 1);
	}
	sqlite3_finalize(stmt);
	return cup;
}

// Called for every cup that is written (SpecialNights_DbInsertCupRun).
internal b32 SpecialNights_DbInsertNightCup(sqlite3 *db)
{
	b32 ok;
	sqlite3_stmt *stmt;

	if (!s_snEveningCup || (s_snEvening.id == 0))
	{
		return true;
	}
	stmt = SpecialNights_DbPrepare(db, "INSERT OR IGNORE INTO night_cups (cup_run, night, round) VALUES (?1, ?2, ?3)");
	if (stmt == NULL)
	{
		return false;
	}
	SpecialNights_DbBindText(stmt, 1, s_specialNightsCupRun);
	sqlite3_bind_int64(stmt, 2, s_snEvening.id);
	sqlite3_bind_int(stmt, 3, s_snEvening.round);
	ok = SpecialNights_DbStep(db, stmt, "insert night cup");
	sqlite3_finalize(stmt);
	return ok;
}

// ---------------------------------------------------------------------------
// Who drives next

internal s32 SpecialNights_EveningPeople(u32 mask)
{
	return SpecialNights_DrawBits(mask);
}

internal b32 SpecialNights_EveningNeedsDraw(void)
{
	const struct SpecialNightsEvening *e = &s_snEvening;
	const s32 here = SpecialNights_EveningPeople(e->present);
	return (e->drawnAfter != e->cups) || (SpecialNights_EveningPeople(e->driving) != ((here < SN_EVENING_SEATS) ? here : SN_EVENING_SEATS));
}

internal void SpecialNights_EveningDraw(void)
{
	struct SpecialNightsEvening *e = &s_snEvening;
	const u32 before = e->driving;
	const b32 again = e->drawnAfter == e->cups;
	struct SpecialNightsDraw draw = {0};
	u32 next = 0;

	s_snEveningRandom ^= (u32)time(NULL) * 2654435761u ^ (u32)sdata->frameCounter * 40503u;
	draw.present = e->present;
	draw.seats = SN_EVENING_SEATS;
	draw.last = e->last;
	draw.played = e->played;
	draw.random = s_snEveningRandom | 1;
	memcpy(draw.waited, e->waited, sizeof(draw.waited));

	// Asked for another line-up, the same one would be no answer. If the round has only one left, it stays.
	for (s32 tries = 0; tries < (again ? 12 : 1); tries++)
	{
		b32 newRound = false;
		draw.numPlayed = e->numPlayed;
		next = SpecialNights_DrawNext(&draw, &newRound);
		if (newRound)
		{
			e->round++;
			e->numPlayed = 0;
		}
		if (next != before)
		{
			break;
		}
	}
	s_snEveningRandom = draw.random;
	e->driving = next;
	e->drawnAfter = e->cups;
}

// The cup has been scored, its points are not reset yet.
internal void SpecialNights_CupIsOver(struct GameTracker *gGT, b32 recorded)
{
	memset(s_snPodium, 0, sizeof(s_snPodium));
	s_snCupToShow = recorded;
	SpecialNights_ReelCupOver();
	if (!recorded)
	{
		return;
	}
	for (s32 rank = 0; rank < (s32)len(s_snPodium); rank++)
	{
		const s32 driverID = data.cupPositionPerPlayer[rank];
		if ((driverID >= 0) && (driverID < gGT->numPlyrCurrGame) && (driverID < SPECIAL_NIGHTS_PLAYER_COUNT))
		{
			snprintf(s_snPodium[rank], sizeof(s_snPodium[rank]), "%s", s_specialNightsRosterDisplay[s_specialNightsProfile[driverID]]);
		}
	}
	if (s_snEveningCup)
	{
		s_snEvening.nextCup = (gGT->cup.cupID + 1) & (SN_EVENING_CUPS - 1);
		// updated_at moves on too: the night is alive.
		SpecialNights_EveningSave();
	}
}

// ---------------------------------------------------------------------------
// Names in the race and on the podium

// During the countdown every view shows whose it is, so that a mix-up is noticed before the race.
void SpecialNights_DrawDriverNames(struct GameTracker *gGT)
{
	if ((gGT->trafficLightsTimer <= 0) || ((gGT->gameMode1 & (PAUSE_ALL | MAIN_MENU | GAME_CUTSCENE)) != 0) || !SpecialNights_InStatsCup(gGT) ||
	    !SpecialNights_ProfilesConfirmed(gGT->numPlyrCurrGame))
	{
		return;
	}
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const RECT *view = &gGT->pushBuffer[i].rect;
		char name[SPECIAL_NIGHTS_DISPLAY_BYTES + 4];
		snprintf(name, sizeof(name), "%s%s", SpecialNights_BotSeat(i) ? "BOT " : "", s_specialNightsRosterDisplay[s_specialNightsProfile[i]]);
		DecalFont_DrawLine(name, (s16)(view->x + view->w / 2), (s16)(view->y + view->h * ((gGT->numPlyrCurrGame == 1) ? 5 : 4) / 6),
		                   (gGT->numPlyrCurrGame > 2) ? FONT_SMALL : FONT_BIG, (s16)(JUSTIFY_CENTER | (PLAYER_BLUE + i)));
	}
}

#define SN_STANDINGS_ROOM   86.0f // for a name, of the 90 or 96 from one icon to the next
#define SN_STANDINGS_WIDE   0.8f  // times the font's width, at most
#define SN_STANDINGS_MIDDLE 40    // of the icon and the points, from the icon's left
#define SN_STANDINGS_FOOT   36    // from the icon's top

// SpecialNightsReplayJuice.c
internal void SpecialNights_JuiceLayer(struct GameTracker *gGT, const char *text, s32 x, s32 foot, s32 font, float wide, float tall, const Color *colors);

internal void SpecialNights_StandingsName(s32 seat, char *out, u32 bytes)
{
	const s32 profile = s_specialNightsProfile[seat];
	if ((profile != SPECIAL_NIGHTS_PROFILE_NONE) && (profile < s_specialNightsRosterCount))
	{
		snprintf(out, bytes, "%s", s_specialNightsRosterDisplay[profile]);
	}
	else
	{
		snprintf(out, bytes, "P%d", (int)seat + 1);
	}
}

// In the standings of a cup the people have their name under their character, in the color
// of their view. x, y: of the character's icon.
void SpecialNights_DrawStandingsName(struct GameTracker *gGT, const struct Driver *d, s32 x, s32 y)
{
	const s32 people = (gGT->numPlyrCurrGame < SPECIAL_NIGHTS_PLAYER_COUNT) ? gGT->numPlyrCurrGame : SPECIAL_NIGHTS_PLAYER_COUNT;
	char name[SPECIAL_NIGHTS_DISPLAY_BYTES];
	float wide = SN_STANDINGS_WIDE;
	if (!SpecialNights_InStatsCup(gGT) || (d->driverID >= people))
	{
		return;
	}
	SpecialNights_LoadRoster();
	// All of them as narrow as the longest one has to be, to fit between its neighbours.
	for (s32 i = 0; i < people; i++)
	{
		SpecialNights_StandingsName(i, name, sizeof(name));
		const float full = (float)DecalFont_GetLineWidth(name, FONT_SMALL);
		if (full * wide > SN_STANDINGS_ROOM)
		{
			wide = SN_STANDINGS_ROOM / full;
		}
	}
	SpecialNights_StandingsName(d->driverID, name, sizeof(name));
	SpecialNights_JuiceLayer(gGT, name, x + SN_STANDINGS_MIDDLE, y + SN_STANDINGS_FOOT, FONT_SMALL, wide, 1.0f,
	                         (const Color *)data.ptrColor[PLAYER_BLUE + d->driverID]);
}

// Whose karts stand on the podium, on the steps under them.
void SpecialNights_DrawPodiumNames(struct GameTracker *gGT)
{
	static const char *places[] = {"first", "second", "third"}; // their threads' names, see CS_Podium.c
	const struct PushBuffer *pb = &gGT->pushBuffer[0];
	const MATRIX *view = &pb->matrix_ViewProj;
	s32 x[len(places)], y[len(places)], half[len(places)] = {0}; // half as wide as the name, 0 for none

	if (!s_snCupToShow || (gGT->levelID != GEM_STONE_VALLEY) || ((gGT->gameMode2 & VEH_FREEZE_PODIUM) == 0) || (sdata->Loading.stage != LOAD_IDLE))
	{
		return;
	}
	for (const struct Item *item = gGT->JitPools.instance.taken.first; item != NULL; item = item->next)
	{
		const struct Instance *inst = (const struct Instance *)item;
		for (s32 place = 0; place < (s32)len(places); place++)
		{
			if ((s_snPodium[place][0] == 0) || (strncmp(inst->name, places[place], sizeof(inst->name)) != 0))
			{
				continue;
			}
			f32 at[3];
			for (s32 i = 0; i < 3; i++)
			{
				at[i] = (f32)view->t[i];
				for (s32 k = 0; k < 3; k++)
				{
					at[i] += (f32)view->m[i][k] * (f32)inst->matrix.t[k] / 4096.0f;
				}
			}
			if (at[2] < 64.0f)
			{
				continue; // behind the camera
			}
			const f32 scale = (f32)pb->distanceToScreen_CURR / at[2];
			x[place] = pb->rect.x + pb->rect.w / 2 + (s32)(at[0] * scale);
			y[place] = pb->rect.y + pb->rect.h / 2 + (s32)(at[1] * scale) + 6;
			if ((x[place] > pb->rect.x) && (x[place] < pb->rect.x + pb->rect.w) && (y[place] > pb->rect.y) && (y[place] < pb->rect.y + pb->rect.h - 8))
			{
				half[place] = DecalFont_GetLineWidth(s_snPodium[place], FONT_SMALL) / 2 + 4;
			}
		}
	}
	for (s32 place = 0; place < (s32)len(places); place++)
	{
		if (half[place] == 0)
		{
			continue;
		}
		// From far away the steps are closer together than the names are long: then one goes below the other.
		for (s32 other = 0; other < place; other++)
		{
			if ((half[other] > 0) && (abs(x[place] - x[other]) < half[place] + half[other]) && (abs(y[place] - y[other]) < 10))
			{
				y[place] = y[other] + 10;
				other = -1; // and it may now be on top of another
			}
		}
		DecalFont_DrawLine(s_snPodium[place], (s16)x[place], (s16)y[place], FONT_SMALL, JUSTIFY_CENTER | ((place == 0) ? PAPU_YELLOW : WHITE));
	}
}

#endif
