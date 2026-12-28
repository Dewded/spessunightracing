#include <common.h>

// Special Nights: the screens of a Spessu Night (native builds only).
//
// WHO IS HERE -> the night's own page (who drives next, next cup) -> each
// controller says who holds it -> character select -> the cup -> podium ->
// highlights -> scores -> the night's own page again. The night itself is kept
// by game/SpecialNightsEvening.c.
//
// Every controller works these pages, whoever is on the sofa next to it.

#if defined(CTR_NATIVE)

#define SN_NIGHT_PADS          SPECIAL_NIGHTS_PLAYER_COUNT
#define SN_NIGHT_ROLL_FRAMES   45 // names roll before a line-up is settled
#define SN_NIGHT_ROLL_STEP     12 // between one seat and the next
#define SN_NIGHT_REVEAL_FRAMES 22 // between one highlight and the next
#define SN_NIGHT_CUP_SHOWN     4  // highlights on one page: of a cup, with two lines for each
#define SN_NIGHT_NIGHT_SHOWN   7  // and of a night, with one
#define SN_NIGHT_SCORES        12
#define SN_NIGHT_NEW_LETTERS   14
#define SN_NIGHT_KEYS_ACROSS   10

enum SpecialNightPage
{
	SN_PAGE_WHO,
	SN_PAGE_NEW_NAME,
	SN_PAGE_HUB,
	SN_PAGE_SEATS,
	SN_PAGE_DROVE,
	SN_PAGE_HIGHLIGHTS,
	SN_PAGE_SCORES,
	SN_PAGE_END,
};

enum SpecialNightRow
{
	SN_HUB_GO,
	SN_HUB_CUP,
	SN_HUB_DRAW,
	SN_HUB_WHO,
	SN_HUB_DROVE,
	SN_HUB_SCORES,
	SN_HUB_HIGHLIGHTS,
	SN_HUB_END,
	SN_HUB_ROWS,
};

enum SpecialNightWhoOption
{
	SN_WHO_NEW_NAME,
	SN_WHO_SEATS,
	SN_WHO_OPPONENTS,
	SN_WHO_DONE,
	SN_WHO_OPTIONS,
};

// Where the page after the present one is, for pages that follow a cup or end a night.
enum SpecialNightThen
{
	SN_THEN_HUB,
	SN_THEN_SCORES,
	SN_THEN_TITLE,
	SN_THEN_STATS,
};

struct SpecialNightScore
{
	char name[SPECIAL_NIGHTS_NAME_BYTES];
	char display[SPECIAL_NIGHTS_DISPLAY_BYTES];
	s32 cups, wins, points, elo;
	char average[8];
};

struct SpecialNightSeat
{
	s32 slot;
	s32 player; // in the roster, or -1 for a name that is not in it any more
	s32 was;
	s32 place;
	char old[SPECIAL_NIGHTS_DISPLAY_BYTES];
	char character[16];
};

struct SpecialNightScreen
{
	s64 night; // which one the scores and highlights are about; it may be over by then
	s32 page;
	s32 then;
	s32 row;
	s32 timer;
	b32 rolling;
	u32 cameIn;  // since the last cup
	u32 wentOut; //
	b32 byHand;  // drivers were picked, not drawn
	const char *message;
	s32 messageTimer;
	// new name
	char typed[SN_NIGHT_NEW_LETTERS + 1];
	s32 key;
	// seats
	s32 pick[SN_NIGHT_PADS];
	b32 ready[SN_NIGHT_PADS];
	// who drove
	s32 cupBack; // 0 is the latest
	s32 cupCount;
	b32 allCups; // opened from the stats: any cup, not just tonight's
	char cupRun[32];
	char cupLine[64];
	s32 numSeats;
	struct SpecialNightSeat seat[SN_NIGHT_PADS];
	// highlights
	b32 ofNight;
	s32 first;
	char rivals[64];
	// scores
	s32 numScores;
	struct SpecialNightScore scores[SN_NIGHT_SCORES];
	char line[64];
};

global_variable struct SpecialNightScreen s_snNight;

global_variable struct RectMenu s_snNightMenu = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_SpecialNight_MenuProc,
};

global_variable const char *s_snOpponentNames[SN_EVENING_OPPONENTS] = {"EASY", "MEDIUM", "HARD", "NONE"};
global_variable const char s_snKeys[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.";
#define SN_NIGHT_KEY_COUNT ((s32)sizeof(s_snKeys) - 1)
#define SN_NIGHT_KEY_SPACE SN_NIGHT_KEY_COUNT       // then these two
#define SN_NIGHT_KEY_DONE  (SN_NIGHT_KEY_COUNT + 1) //

struct RectMenu *MM_SpecialNight_Menu(void)
{
	return &s_snNightMenu;
}

// ---------------------------------------------------------------------------
// Drawing

internal void SpecialNight_Text(const char *text, s32 x, s32 y, s32 color)
{
	DecalFont_DrawLine((char *)text, (s16)x, (s16)y, FONT_SMALL, color);
}

internal void SpecialNight_Title(const char *title, const char *line)
{
	DecalFont_DrawLine((char *)title, 256, 14, FONT_BIG, (s16)(JUSTIFY_CENTER | ORANGE));
	if (line != NULL)
	{
		SpecialNight_Text(line, 256, 33, JUSTIFY_CENTER | WHITE);
	}
}

internal void SpecialNight_Highlight(s32 x, s32 y, s32 w)
{
	RECT rect = {(s16)x, (s16)(y - 1), (s16)w, 10};
	CTR_Box_DrawClearBox(&rect, &GAME_MENU_HIGHLIGHT, TRANS_50_DECAL, GAME_TRACKER->backBuffer->otMem.uiOT, &GAME_TRACKER->backBuffer->primMem);
}

internal void SpecialNight_Footer(const char *text)
{
	struct SpecialNightScreen *n = &s_snNight;
	if (n->messageTimer > 0)
	{
		n->messageTimer--;
		SpecialNight_Text(n->message, 256, 196, JUSTIFY_CENTER | RED);
		return;
	}
	SpecialNight_Text(text, 256, 196, JUSTIFY_CENTER | ORANGE);
}

internal void SpecialNight_Refuse(const char *why)
{
	s_snNight.message = why;
	s_snNight.messageTimer = 75;
	OtherFX_Play(5, 1);
}

internal s32 SpecialNight_NameColor(s32 player)
{
	return SpecialNights_ChartColor((player >= 0) ? s_specialNightsRoster[player] : "", 0);
}

internal const char *SpecialNight_CupLabel(s32 cupID)
{
	return sdata->lngStrings[data.ArcadeCups[cupID & (SN_EVENING_CUPS - 1)].lngIndex_CupName];
}

// ---------------------------------------------------------------------------
// From page to page

internal void SpecialNight_Go(s32 page)
{
	s_snNight.page = page;
	s_snNight.row = 0;
	s_snNight.timer = 0;
	s_snNight.messageTimer = 0;
}

internal s32 SpecialNight_Pads(void)
{
	s32 count = 0;
	while ((count < SN_NIGHT_PADS) && (MainFrame_HaveAllPads((u16)(count + 1)) != 0))
	{
		count++;
	}
	return count;
}

internal s32 SpecialNight_Seats(void)
{
	const s32 here = SpecialNights_EveningPeople(s_snEvening.present);
	return (here < s_snEvening.seats) ? here : s_snEvening.seats;
}

// Draws who drives next, and lets the names roll.
internal void SpecialNight_Draw(void)
{
	SpecialNights_EveningDraw();
	SpecialNights_EveningSave();
	s_snNight.cameIn = s_snEvening.driving & ~s_snEvening.last;
	s_snNight.wentOut = s_snEvening.last & s_snEvening.present & ~s_snEvening.driving;
	s_snNight.rolling = SpecialNights_EveningPeople(s_snEvening.present) > s_snEvening.seats;
	s_snNight.timer = 0;
}

internal void SpecialNight_OpenHub(void)
{
	SpecialNight_Go(SN_PAGE_HUB);
	s_snEveningCup = false;
	s_snNight.night = s_snEvening.id;
	s_snNight.rolling = false;
	if (SpecialNights_EveningNeedsDraw())
	{
		SpecialNight_Draw();
	}
	else
	{
		s_snNight.cameIn = s_snEvening.driving & ~s_snEvening.last;
		s_snNight.wentOut = s_snEvening.last & s_snEvening.present & ~s_snEvening.driving;
	}
}

internal void SpecialNight_OpenWho(void)
{
	SpecialNight_Go(SN_PAGE_WHO);
	s_snNight.byHand = false;
}

internal void SpecialNight_Leave(void)
{
	s_snEveningCup = false;
	RECTMENU_ClearInput();
	MM_JumpTo_Title_Returning();
}

// The cups the scores and highlights are about: the one just driven, or all of the night.
internal b32 SpecialNight_Scope(sqlite3 *db, b32 ofNight)
{
	return ofNight
	           ? SpecialNights_DbScope(db,
	                                   "SELECT nc.cup_run FROM night_cups nc JOIN cup_runs c ON c.cup_run = nc.cup_run WHERE nc.night = ?1 AND c.completed = 1",
	                                   NULL, s_snNight.night)
	           : SpecialNights_DbScope(db, "VALUES (?1)", s_specialNightsCupRun, 0);
}

internal b32 SpecialNight_OpenHighlights(b32 ofNight, s32 then)
{
	struct SpecialNightScreen *n = &s_snNight;
	sqlite3 *db = SpecialNights_DbOpen();
	sqlite3_stmt *stmt;

	SpecialNight_Go(SN_PAGE_HIGHLIGHTS);
	n->then = then;
	n->ofNight = ofNight;
	n->first = 0;
	n->rivals[0] = 0;
	n->line[0] = 0;
	s_snShineCount = 0;
	if (db == NULL)
	{
		return false;
	}
	if (SpecialNight_Scope(db, ofNight))
	{
		SpecialNights_LoadHighlights(db, ofNight ? 1 : SN_AWARD_SHOWN);
		stmt = SpecialNights_DbPrepare(
		    db, "SELECT attacker, victim, SUM(hits) FROM temp.sn_hits WHERE attacker_human = 1 AND victim_human = 1 AND own = 0 AND weapon <> 'CLOCK' "
		        "GROUP BY attacker, victim HAVING SUM(hits) >= 2 ORDER BY 3 DESC LIMIT 1");
		if ((stmt != NULL) && (sqlite3_step(stmt) == SQLITE_ROW))
		{
			char from[SPECIAL_NIGHTS_DISPLAY_BYTES], to[SPECIAL_NIGHTS_DISPLAY_BYTES];
			SpecialNights_FoldDisplayName((const char *)sqlite3_column_text(stmt, 0), from, sizeof(from));
			SpecialNights_FoldDisplayName((const char *)sqlite3_column_text(stmt, 1), to, sizeof(to));
			snprintf(n->rivals, sizeof(n->rivals), "%s HIT %s %d TIMES", from, to, sqlite3_column_int(stmt, 2));
		}
		sqlite3_finalize(stmt);
		stmt = SpecialNights_DbPrepare(db, "SELECT COUNT(*), MAX(cup_name) FROM cup_runs WHERE cup_run IN (SELECT cup_run FROM temp.sn_scope)");
		if ((stmt != NULL) && (sqlite3_step(stmt) == SQLITE_ROW))
		{
			const s32 cups = sqlite3_column_int(stmt, 0);
			if (ofNight)
			{
				snprintf(n->line, sizeof(n->line), "THE NIGHT, %d CUP%s", cups, (cups == 1) ? "" : "S");
			}
			else
			{
				SpecialNights_FoldDisplayName((const char *)sqlite3_column_text(stmt, 1), n->line, sizeof(n->line));
			}
		}
		sqlite3_finalize(stmt);
	}
	sqlite3_close(db);
	return s_snShineCount > 0;
}

internal void SpecialNight_OpenScores(s32 then)
{
	struct SpecialNightScreen *n = &s_snNight;
	sqlite3 *db = SpecialNights_DbOpen();
	sqlite3_stmt *stmt;

	SpecialNight_Go(SN_PAGE_SCORES);
	n->then = then;
	n->numScores = 0;
	if (db == NULL)
	{
		return;
	}
	if (SpecialNight_Scope(db, true))
	{
		SpecialNights_LoadElo(db);
		stmt = SpecialNights_DbPrepare(db, "SELECT player, cups, cup_wins, printf('%.1f', avg_final_place), total_points FROM night_scores WHERE night = ?1 "
		                                   "ORDER BY total_points DESC, cup_wins DESC, avg_final_place");
		if (stmt != NULL)
		{
			sqlite3_bind_int64(stmt, 1, n->night);
			while ((n->numScores < SN_NIGHT_SCORES) && (sqlite3_step(stmt) == SQLITE_ROW))
			{
				struct SpecialNightScore *score = &n->scores[n->numScores++];
				snprintf(score->name, sizeof(score->name), "%s", (const char *)sqlite3_column_text(stmt, 0));
				SpecialNights_FoldDisplayName(score->name, score->display, sizeof(score->display));
				score->cups = sqlite3_column_int(stmt, 1);
				score->wins = sqlite3_column_int(stmt, 2);
				snprintf(score->average, sizeof(score->average), "%s", (const char *)sqlite3_column_text(stmt, 3));
				score->points = sqlite3_column_int(stmt, 4);
				const struct SpecialNightsEloPlayer *elo = SpecialNights_FindElo(score->name);
				score->elo = (elo != NULL) ? (s32)lround(elo->change) : 0;
			}
			sqlite3_finalize(stmt);
		}
	}
	sqlite3_close(db);
}

internal void SpecialNight_Then(void)
{
	switch (s_snNight.then)
	{
	case SN_THEN_SCORES:
		SpecialNight_OpenScores((s_snEvening.id != 0) ? SN_THEN_HUB : SN_THEN_TITLE);
		break;
	case SN_THEN_TITLE:
		SpecialNight_Leave();
		break;
	case SN_THEN_STATS:
		MM_SpecialNightsStats_Init();
		MM_DESIRED_MENU = MM_SpecialNightsStats_Menu();
		break;
	default:
		SpecialNight_OpenHub();
		break;
	}
}

// ---------------------------------------------------------------------------
// WHO IS HERE

// The people and settings of the last night are a good first guess.
internal void SpecialNight_NewNight(void)
{
	struct SpecialNightsEvening *e = &s_snEvening;
	const s32 pads = SpecialNight_Pads();
	sqlite3 *db = SpecialNights_DbOpen();

	memset(e, 0, sizeof(*e));
	e->seats = SN_NIGHT_PADS;
	e->opponents = 1;
	e->round = 1;
	e->drawnAfter = -1;
	if (db != NULL)
	{
		sqlite3_stmt *stmt =
		    SpecialNights_DbPrepare(db, "SELECT n.seats, n.opponents, p.player FROM nights n JOIN night_players p ON p.night = n.night AND p.present = 1 "
		                                "WHERE n.night = (SELECT MAX(night) FROM nights)");
		while ((stmt != NULL) && (sqlite3_step(stmt) == SQLITE_ROW))
		{
			const s32 player = SpecialNights_RosterIndex((const char *)sqlite3_column_text(stmt, 2));
			e->seats = sqlite3_column_int(stmt, 0);
			e->opponents = sqlite3_column_int(stmt, 1) & (SN_EVENING_OPPONENTS - 1);
			e->present |= (player >= 0) ? 1u << player : 0;
		}
		sqlite3_finalize(stmt);
		e->nextCup = SpecialNights_EveningFirstCup(db);
		sqlite3_close(db);
	}
	if ((e->seats > pads) || (e->seats < 1))
	{
		e->seats = (pads > 0) ? pads : 1;
	}
}

// People came, went or were picked: does what drives next still hold?
internal b32 SpecialNight_WhoDone(void)
{
	struct SpecialNightsEvening *e = &s_snEvening;

	if (e->present == 0)
	{
		SpecialNight_Refuse("NOBODY IS HERE");
		return false;
	}
	if (e->id == 0)
	{
		e->drawnAfter = -1;
	}
	else if (SpecialNights_EveningPeople(e->driving) != SpecialNight_Seats())
	{
		if (s_snNight.byHand)
		{
			static char pick[24];
			snprintf(pick, sizeof(pick), "[ PICK %d TO DRIVE", (int)SpecialNight_Seats());
			SpecialNight_Refuse(pick);
			return false;
		}
		e->drawnAfter = -1;
	}
	SpecialNights_EveningSave();
	return true;
}

internal void SpecialNight_Who(u32 taps)
{
	struct SpecialNightScreen *n = &s_snNight;
	struct SpecialNightsEvening *e = &s_snEvening;
	const s32 people = s_specialNightsRosterCount;
	const s32 rows = people + SN_WHO_OPTIONS;
	const b32 started = e->id != 0;
	char text[48];

	if ((taps & (BTN_UP | BTN_DOWN)) != 0)
	{
		n->row = (n->row + (((taps & BTN_DOWN) != 0) ? 1 : rows - 1)) % rows;
		OtherFX_Play(0, 1);
	}
	const s32 option = n->row - people;

	if (option < 0)
	{
		const u32 bit = 1u << n->row;
		if ((taps & BTN_RIGHT) != 0)
		{
			n->row = people + SN_WHO_DONE;
			OtherFX_Play(0, 1);
		}
		else if ((taps & BTN_CROSS_one) != 0)
		{
			e->present ^= bit;
			e->driving &= e->present;
			OtherFX_Play(1, 1);
		}
		else if (started && ((taps & BTN_SQUARE_one) != 0))
		{
			e->driving ^= bit;
			e->present |= e->driving;
			n->byHand = true;
			OtherFX_Play(1, 1);
		}
	}
	else if (((option == SN_WHO_SEATS) || (option == SN_WHO_OPPONENTS)) && ((taps & (BTN_LEFT | BTN_RIGHT | BTN_CROSS_one)) != 0))
	{
		const s32 step = ((taps & BTN_LEFT) != 0) ? -1 : 1;
		if (option == SN_WHO_SEATS)
		{
			const s32 pads = SpecialNight_Pads();
			const s32 most = (pads > 0) ? pads : 1;
			e->seats = (e->seats - 1 + step + most) % most + 1;
			n->byHand = false;
		}
		else
		{
			e->opponents = (e->opponents + step + SN_EVENING_OPPONENTS) % SN_EVENING_OPPONENTS;
		}
		OtherFX_Play(0, 1);
	}
	else if ((taps & BTN_LEFT) != 0)
	{
		n->row = 0;
		OtherFX_Play(0, 1);
	}
	else if ((taps & BTN_CROSS_one) != 0)
	{
		if (option == SN_WHO_NEW_NAME)
		{
			if (people >= SPECIAL_NIGHTS_ROSTER_MAX)
			{
				SpecialNight_Refuse("NO ROOM FOR MORE NAMES");
			}
			else
			{
				OtherFX_Play(1, 1);
				n->typed[0] = 0;
				n->key = 0;
				SpecialNight_Go(SN_PAGE_NEW_NAME);
				return;
			}
		}
		else if (SpecialNight_WhoDone())
		{
			OtherFX_Play(1, 1);
			SpecialNight_OpenHub();
			return;
		}
	}
	if ((taps & BTN_TRIANGLE) != 0)
	{
		if (!started)
		{
			OtherFX_Play(2, 1);
			SpecialNight_Leave();
			return;
		}
		if (SpecialNight_WhoDone())
		{
			OtherFX_Play(2, 1);
			SpecialNight_OpenHub();
			return;
		}
	}

	SpecialNight_Title("WHO IS HERE?", NULL);
	for (s32 i = 0; i < people; i++)
	{
		const s32 y = 40 + i * 9;
		const b32 here = ((e->present >> i) & 1) != 0;
		const b32 drives = started && (((e->driving >> i) & 1) != 0);
		SpecialNight_Text(s_specialNightsRosterDisplay[i], 24, y, here ? SpecialNight_NameColor(i) : GRAY);
		SpecialNight_Text(drives ? "DRIVES" : here ? "HERE" : "-", 282, y, JUSTIFY_RIGHT | (drives ? TINY_GREEN : here ? WHITE : GRAY));
	}
	snprintf(text, sizeof(text), "SEATS: %d", (int)e->seats);
	SpecialNight_Text("NEW NAME", 306, 40, WHITE);
	SpecialNight_Text(text, 306, 54, WHITE);
	snprintf(text, sizeof(text), "AI: %s", s_snOpponentNames[e->opponents]);
	SpecialNight_Text(text, 306, 68, WHITE);
	SpecialNight_Text(started ? "DONE" : "START", 306, 82, WHITE);

	const s32 here = SpecialNights_EveningPeople(e->present);
	const s32 drive = SpecialNight_Seats();
	const s32 lineups = SpecialNights_DrawLineups(here, drive);
	snprintf(text, sizeof(text), "%d HERE", (int)here);
	SpecialNight_Text(text, 306, 116, PERIWINKLE);
	snprintf(text, sizeof(text), "%d DRIVE", (int)drive);
	SpecialNight_Text(text, 306, 128, PERIWINKLE);
	snprintf(text, sizeof(text), "%d WAIT%s", (int)(here - drive), (here - drive == 1) ? "S" : "");
	SpecialNight_Text(text, 306, 140, PERIWINKLE);
	if (here > drive)
	{
		snprintf(text, sizeof(text), "%d LINE-UPS", (int)lineups);
		SpecialNight_Text(text, 306, 152, PERIWINKLE);
	}
	if (option < 0)
	{
		SpecialNight_Highlight(18, 40 + n->row * 9, 268);
		SpecialNight_Footer(started ? "* HERE OR NOT  [ DRIVES NEXT  ^ BACK" : "* HERE OR NOT  ^ BACK");
	}
	else
	{
		SpecialNight_Highlight(300, 40 + option * 14, 200);
		SpecialNight_Footer(((option == SN_WHO_SEATS) || (option == SN_WHO_OPPONENTS)) ? "LEFT/RIGHT CHANGE  ^ BACK" : "* CHOOSE  ^ BACK");
	}
}

// ---------------------------------------------------------------------------
// A new name

// "ARTURO SENNA" goes into the list as "Arturo Senna".
internal b32 SpecialNight_KeepName(void)
{
	char name[SN_NIGHT_NEW_LETTERS + 1];
	s32 length = (s32)strlen(s_snNight.typed);
	b32 first = true;
	FILE *file;

	while ((length > 0) && (s_snNight.typed[length - 1] == ' '))
	{
		length--;
	}
	for (s32 i = 0; i < length; i++)
	{
		const char c = s_snNight.typed[i];
		name[i] = (!first && (c >= 'A') && (c <= 'Z')) ? (char)(c - 'A' + 'a') : c;
		first = (c == ' ');
	}
	name[length] = 0;
	if (length == 0)
	{
		SpecialNight_Refuse("NO NAME YET");
		return false;
	}
	for (s32 i = 0; i < s_specialNightsRosterCount; i++)
	{
		char folded[SPECIAL_NIGHTS_DISPLAY_BYTES];
		SpecialNights_FoldDisplayName(name, folded, sizeof(folded));
		if ((strcmp(folded, s_specialNightsRosterDisplay[i]) == 0) || (strcmp(folded, "AI") == 0))
		{
			SpecialNight_Refuse("THERE IS ONE OF THAT NAME");
			return false;
		}
	}

	// The file has everybody: the names built into the game no longer count once it is there.
	SpecialNights_AddRosterName(name);
	file = fopen(SPECIAL_NIGHTS_PLAYERS_FILE, "wb");
	if (file == NULL)
	{
		Platform_LogWarn("[Special Nights] %s could not be written; %s is only here for now\n", SPECIAL_NIGHTS_PLAYERS_FILE, name);
	}
	else
	{
		for (s32 i = 0; i < s_specialNightsRosterCount; i++)
		{
			fprintf(file, "%s\n", s_specialNightsRoster[i]);
		}
		fclose(file);
	}
	s_snEvening.present |= 1u << (s_specialNightsRosterCount - 1);
	return true;
}

internal void SpecialNight_NewName(u32 taps)
{
	struct SpecialNightScreen *n = &s_snNight;
	const s32 keys = SN_NIGHT_KEY_COUNT + 2;
	const s32 length = (s32)strlen(n->typed);
	char text[SN_NIGHT_NEW_LETTERS + 4];
	char one[2] = {0};

	if ((taps & (BTN_LEFT | BTN_RIGHT)) != 0)
	{
		n->key = (n->key + (((taps & BTN_RIGHT) != 0) ? 1 : keys - 1)) % keys;
		OtherFX_Play(0, 1);
	}
	if ((taps & BTN_UP) != 0)
	{
		n->key = (n->key >= SN_NIGHT_KEYS_ACROSS) ? n->key - SN_NIGHT_KEYS_ACROSS : keys - 1;
		OtherFX_Play(0, 1);
	}
	if ((taps & BTN_DOWN) != 0)
	{
		n->key = (n->key + SN_NIGHT_KEYS_ACROSS < keys) ? n->key + SN_NIGHT_KEYS_ACROSS : (n->key == keys - 1) ? 0 : keys - 1;
		OtherFX_Play(0, 1);
	}
	if (((taps & BTN_START) != 0) || (((taps & BTN_CROSS_one) != 0) && (n->key == SN_NIGHT_KEY_DONE)))
	{
		if (SpecialNight_KeepName())
		{
			OtherFX_Play(1, 1);
			SpecialNight_Go(SN_PAGE_WHO);
			return;
		}
	}
	else if ((taps & BTN_CROSS_one) != 0)
	{
		const char c = (n->key == SN_NIGHT_KEY_SPACE) ? ' ' : s_snKeys[n->key];
		if ((length < SN_NIGHT_NEW_LETTERS) && !((c == ' ') && (length == 0)))
		{
			n->typed[length] = c;
			n->typed[length + 1] = 0;
			OtherFX_Play(1, 1);
		}
		else
		{
			OtherFX_Play(5, 1);
		}
	}
	else if (((taps & BTN_SQUARE_one) != 0) && (length > 0))
	{
		n->typed[length - 1] = 0;
		OtherFX_Play(2, 1);
	}
	else if ((taps & BTN_TRIANGLE) != 0)
	{
		OtherFX_Play(2, 1);
		SpecialNight_Go(SN_PAGE_WHO);
		return;
	}

	SpecialNight_Title("NEW NAME", NULL);
	snprintf(text, sizeof(text), "%s%s", n->typed, ((sdata->frameCounter & 16) != 0) ? "-" : "");
	DecalFont_DrawLine(text, (s16)(256 - (SN_NIGHT_NEW_LETTERS * 17) / 2), 46, FONT_BIG, WHITE);
	for (s32 i = 0; i < keys; i++)
	{
		const s32 x = (i == SN_NIGHT_KEY_SPACE) ? 372 : (i == SN_NIGHT_KEY_DONE) ? 436 : 112 + (i % SN_NIGHT_KEYS_ACROSS) * 30;
		const s32 y = 84 + (i / SN_NIGHT_KEYS_ACROSS) * 24;
		const char *label = (i == SN_NIGHT_KEY_SPACE) ? "SPACE" : (i == SN_NIGHT_KEY_DONE) ? "OK" : one;
		one[0] = (i < SN_NIGHT_KEY_COUNT) ? s_snKeys[i] : 0;
		SpecialNight_Text(label, x, y, JUSTIFY_CENTER | ((i == n->key) ? WHITE : ORANGE));
		if (i == n->key)
		{
			const s32 half = (i == SN_NIGHT_KEY_SPACE) ? 36 : 16;
			SpecialNight_Highlight(x - half, y, half * 2);
		}
	}
	SpecialNight_Footer("* LETTER [ DELETE START OK ^ BACK");
}

// ---------------------------------------------------------------------------
// The night's own page

internal s32 SpecialNight_Nth(u32 mask, s32 nth)
{
	for (s32 i = 0; i < SN_DRAW_MAX_PEOPLE; i++)
	{
		if ((((mask >> i) & 1) != 0) && (nth-- == 0))
		{
			return i;
		}
	}
	return -1;
}

internal void SpecialNight_OpenSeats(b32 keepNames)
{
	SpecialNight_Go(SN_PAGE_SEATS);
	for (s32 i = 0; i < SN_NIGHT_PADS; i++)
	{
		s_snNight.ready[i] = false;
		s_snNight.pick[i] = keepNames ? s_snNight.pick[i] : -1;
	}
}

internal void SpecialNight_OpenDrove(b32 allCups, s32 then);

internal void SpecialNight_Hub(u32 taps)
{
	static const char *labels[SN_HUB_ROWS] = {"GO DRIVING", NULL, "DRAW AGAIN", "WHO IS HERE", "WHO DROVE", "SCORES", "HIGHLIGHTS", "END THE NIGHT"};
	struct SpecialNightScreen *n = &s_snNight;
	struct SpecialNightsEvening *e = &s_snEvening;
	const s32 drivers = SpecialNights_EveningPeople(e->driving);
	const s32 people = SpecialNights_EveningPeople(e->present);
	const s32 settled = n->rolling ? (n->timer - SN_NIGHT_ROLL_FRAMES) / SN_NIGHT_ROLL_STEP + ((n->timer >= SN_NIGHT_ROLL_FRAMES) ? 1 : 0) : drivers;
	char text[64];

	if (n->rolling)
	{
		const s32 since = n->timer - SN_NIGHT_ROLL_FRAMES;
		if ((since >= 0) && (since % SN_NIGHT_ROLL_STEP == 0))
		{
			OtherFX_Play(1, 1);
		}
		else if ((since < 0) && (n->timer % 6 == 0))
		{
			OtherFX_Play(0, 1);
		}
		n->timer++;
		if ((settled >= drivers) || ((n->timer > 5) && ((taps & (BTN_CROSS_one | BTN_START)) != 0)))
		{
			n->rolling = false;
		}
	}
	else
	{
		if ((taps & (BTN_UP | BTN_DOWN)) != 0)
		{
			n->row = (n->row + (((taps & BTN_DOWN) != 0) ? 1 : SN_HUB_ROWS - 1)) % SN_HUB_ROWS;
			OtherFX_Play(0, 1);
		}
		if ((n->row == SN_HUB_CUP) && ((taps & (BTN_LEFT | BTN_RIGHT | BTN_CROSS_one)) != 0))
		{
			e->nextCup = (e->nextCup + (((taps & BTN_LEFT) != 0) ? SN_EVENING_CUPS - 1 : 1)) % SN_EVENING_CUPS;
			SpecialNights_EveningSave();
			OtherFX_Play(0, 1);
		}
		else if ((taps & (BTN_CROSS_one | BTN_START)) != 0)
		{
			const s32 row = ((taps & BTN_START) != 0) ? SN_HUB_GO : n->row;
			if ((e->cups == 0) && ((row == SN_HUB_DROVE) || (row == SN_HUB_SCORES) || (row == SN_HUB_HIGHLIGHTS)))
			{
				SpecialNight_Refuse("NO CUP DRIVEN YET");
			}
			else if ((row == SN_HUB_DRAW) && (people <= e->seats))
			{
				SpecialNight_Refuse("EVERYBODY DRIVES");
			}
			else
			{
				OtherFX_Play(1, 1);
				switch (row)
				{
				case SN_HUB_GO:
					SpecialNight_OpenSeats(false);
					return;
				case SN_HUB_DRAW:
				{
					const u32 was = e->driving;
					SpecialNight_Draw();
					if (e->driving == was)
					{
						n->rolling = false;
						SpecialNight_Refuse("ONLY THIS ONE IS FAIR");
					}
					break;
				}
				case SN_HUB_WHO:
					SpecialNight_OpenWho();
					return;
				case SN_HUB_DROVE:
					SpecialNight_OpenDrove(false, SN_THEN_HUB);
					return;
				case SN_HUB_SCORES:
					SpecialNight_OpenScores(SN_THEN_HUB);
					return;
				case SN_HUB_HIGHLIGHTS:
					SpecialNight_OpenHighlights(true, SN_THEN_HUB);
					return;
				case SN_HUB_END:
					SpecialNight_Go(SN_PAGE_END);
					return;
				default:
					break;
				}
			}
		}
		else if ((taps & BTN_TRIANGLE) != 0)
		{
			// The night stays open: SPESSU NIGHT in the main menu comes back here.
			OtherFX_Play(2, 1);
			SpecialNight_Leave();
			return;
		}
	}

	if (people > e->seats)
	{
		snprintf(text, sizeof(text), "LINE-UP %d OF %d, ROUND %d", (int)(e->numPlayed + 1), (int)SpecialNights_DrawLineups(people, SpecialNight_Seats()),
		         (int)e->round);
	}
	else
	{
		snprintf(text, sizeof(text), "CUP %d TONIGHT", (int)(e->cups + 1));
	}
	SpecialNight_Title("SPESSU NIGHT", text);

	SpecialNight_Text("DRIVE NEXT", 24, 52, PERIWINKLE);
	for (s32 i = 0; i < drivers; i++)
	{
		const b32 rolls = n->rolling && (i >= settled);
		const s32 player = rolls ? SpecialNight_Nth(e->present, (n->timer / 3 + i * 3) % ((people > 0) ? people : 1)) : SpecialNight_Nth(e->driving, i);
		if (player < 0)
		{
			continue;
		}
		SpecialNight_Text(s_specialNightsRosterDisplay[player], 24, 64 + i * 11, rolls ? GRAY : SpecialNight_NameColor(player));
		if (!n->rolling && (e->cups > 0) && (((n->cameIn >> player) & 1) != 0))
		{
			SpecialNight_Text("IN", 262, 64 + i * 11, JUSTIFY_RIGHT | TINY_GREEN);
		}
	}
	if (!n->rolling && (people > drivers))
	{
		const s32 waiting = people - drivers;
		const s32 shown = (waiting > 6) ? 5 : waiting;
		SpecialNight_Text((waiting == 1) ? "WAITS" : "WAIT", 24, 116, PERIWINKLE);
		for (s32 i = 0; i < shown; i++)
		{
			const s32 player = SpecialNight_Nth(e->present & ~e->driving, i);
			SpecialNight_Text(s_specialNightsRosterDisplay[player], 24, 128 + i * 11, SpecialNight_NameColor(player));
			if (((n->wentOut >> player) & 1) != 0)
			{
				SpecialNight_Text("OUT", 262, 128 + i * 11, JUSTIFY_RIGHT | RED);
			}
		}
		if (waiting > shown)
		{
			snprintf(text, sizeof(text), "AND %d MORE", (int)(waiting - shown));
			SpecialNight_Text(text, 24, 128 + shown * 11, GRAY);
		}
	}

	for (s32 row = 0; row < SN_HUB_ROWS; row++)
	{
		const s32 y = 52 + row * 14;
		const b32 off = ((e->cups == 0) && ((row == SN_HUB_DROVE) || (row == SN_HUB_SCORES) || (row == SN_HUB_HIGHLIGHTS))) ||
		                ((row == SN_HUB_DRAW) && (people <= e->seats)) || n->rolling;
		if (labels[row] == NULL)
		{
			snprintf(text, sizeof(text), "%s", SpecialNight_CupLabel(e->nextCup));
		}
		SpecialNight_Text((labels[row] != NULL) ? labels[row] : text, 300, y, off ? ORANGE_DARKENED : (row == SN_HUB_GO) ? TINY_GREEN : WHITE);
	}
	snprintf(text, sizeof(text), "AI: %s", s_snOpponentNames[e->opponents]);
	SpecialNight_Text(text, 300, 176, PERIWINKLE);
	if (!n->rolling)
	{
		SpecialNight_Highlight(294, 52 + n->row * 14, 206);
	}
	SpecialNight_Footer(n->rolling ? "WHO DRIVES NEXT?" : (n->row == SN_HUB_CUP) ? "LEFT/RIGHT NEXT CUP  ^ MAIN MENU" : "* CHOOSE  ^ MAIN MENU");
}

// ---------------------------------------------------------------------------
// Which controller is whose

internal b32 SpecialNight_PickTaken(s32 player, s32 exceptPad, s32 seats)
{
	for (s32 i = 0; i < seats; i++)
	{
		if ((i != exceptPad) && s_snNight.ready[i] && (s_snNight.pick[i] == player))
		{
			return true;
		}
	}
	return false;
}

// What each drove last time is what they start from.
internal void SpecialNight_LastKarts(s32 seats)
{
	sqlite3 *db = SpecialNights_DbOpen();
	sqlite3_stmt *stmt;

	if (db == NULL)
	{
		return;
	}
	stmt = SpecialNights_DbPrepare(db,
	                               "SELECT rr.character_id, rr.engine FROM race_results rr JOIN races r ON r.race_id = rr.race_id "
	                               "WHERE rr.human = 1 AND rr.player = ?1 AND rr.character_id IS NOT NULL ORDER BY r.recorded_at DESC, r.race_id DESC LIMIT 1");
	for (s32 i = 0; (stmt != NULL) && (i < seats); i++)
	{
		SpecialNights_DbBindText(stmt, 1, s_specialNightsRoster[s_specialNightsProfile[i]]);
		s_specialNightsEngine[i] = SPECIAL_NIGHTS_ENGINE_DEFAULT;
		if (sqlite3_step(stmt) == SQLITE_ROW)
		{
			const s32 character = sqlite3_column_int(stmt, 0);
			const char *engine = (const char *)sqlite3_column_text(stmt, 1);
			if ((character >= 0) && (character <= NITROS_OXIDE))
			{
				MM_CHARACTER_IDS_BACKUP[i] = (s16)character;
				for (s32 k = 0; (engine != NULL) && (k < NUM_CLASSES); k++)
				{
					if ((strcmp(engine, s_specialNightsEngineLabels[k]) == 0) && (k != GAME_CHARACTER_METADATA[character].engineID))
					{
						s_specialNightsEngine[i] = k;
					}
				}
			}
		}
		sqlite3_reset(stmt);
	}
	sqlite3_finalize(stmt);
	sqlite3_close(db);
}

// Everybody sits: an ordinary Arcade cup (VS without AI racers) from here on.
internal void SpecialNight_ToCharacters(s32 seats)
{
	struct GameTracker *gGT = GAME_TRACKER;
	const b32 ai = (s_snEvening.opponents != SN_EVENING_NO_AI) || (seats < 2);

	gGT->gameMode1 &= ~(BATTLE_MODE | ADVENTURE_MODE | TIME_TRIAL | ADVENTURE_ARENA | ARCADE_MODE | ADVENTURE_CUP);
	gGT->gameMode2 &= ~(CUP_ANY_KIND);
	gGT->gameMode2 |= CUP_ANY_KIND;
	if (ai)
	{
		gGT->gameMode1 |= ARCADE_MODE;
		gGT->arcadeDifficulty = MM_CUP_DIFFICULTY_SPEED[(s_snEvening.opponents != SN_EVENING_NO_AI) ? s_snEvening.opponents : 0];
	}
	gGT->numLaps = ((gGT->gameMode2 & CHEAT_ONELAP) != 0) ? MM_ONE_LAP_CHEAT_COUNT : MM_DEFAULT_LAP_COUNT;
	gGT->numPlyrNextGame = (u8)seats;
	for (s32 i = 0; i < SN_NIGHT_PADS; i++)
	{
		s_specialNightsProfile[i] = (i < seats) ? s_snNight.pick[i] : SPECIAL_NIGHTS_PROFILE_NONE;
	}
	SpecialNight_LastKarts(seats);
	s_snEveningCup = true;
	RECTMENU_ClearInput();
	MM_DESIRED_MENU = &MM_MENU_CHARACTER_SELECT;
	MM_Characters_RestoreIDs();
}

internal void SpecialNight_Seat(void)
{
	struct SpecialNightScreen *n = &s_snNight;
	const struct SpecialNightsEvening *e = &s_snEvening;
	const s32 seats = SpecialNight_Seats();
	const s32 pads = SpecialNight_Pads();
	s32 numReady = 0;
	char text[48];

	for (s32 pad = 0; pad < SN_NIGHT_PADS; pad++)
	{
		const u32 taps = GAMEPADS->gamepad[pad].buttonsTapped;
		if ((pad >= seats) || (n->timer > 0))
		{
			continue; // not one of the drivers, or all have settled
		}
		if (n->ready[pad])
		{
			if ((taps & (BTN_TRIANGLE | BTN_SQUARE_one)) != 0)
			{
				n->ready[pad] = false;
				OtherFX_Play(2, 1);
			}
			numReady += n->ready[pad] ? 1 : 0;
			continue;
		}
		if ((taps & (BTN_TRIANGLE | BTN_SQUARE_one)) != 0)
		{
			OtherFX_Play(2, 1);
			SpecialNight_OpenHub();
			return;
		}
		if ((taps & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)) != 0)
		{
			const s32 step = ((taps & (BTN_RIGHT | BTN_DOWN)) != 0) ? 1 : SN_DRAW_MAX_PEOPLE - 1;
			s32 next = (n->pick[pad] < 0) ? ((step == 1) ? SN_DRAW_MAX_PEOPLE - 1 : 0) : n->pick[pad];
			for (s32 tries = 0; tries < SN_DRAW_MAX_PEOPLE; tries++)
			{
				next = (next + step) % SN_DRAW_MAX_PEOPLE;
				if ((((e->driving >> next) & 1) != 0) && !SpecialNight_PickTaken(next, pad, seats))
				{
					n->pick[pad] = next;
					break;
				}
			}
			OtherFX_Play(0, 1);
		}
		// Somebody else said that name first.
		if ((n->pick[pad] >= 0) && ((((e->driving >> n->pick[pad]) & 1) == 0) || SpecialNight_PickTaken(n->pick[pad], pad, seats)))
		{
			n->pick[pad] = -1;
		}
		if ((taps & (BTN_CROSS_one | BTN_START)) != 0)
		{
			if (n->pick[pad] < 0)
			{
				OtherFX_Play(5, 1);
			}
			else
			{
				n->ready[pad] = true;
				numReady++;
				OtherFX_Play(1, 1);
			}
		}
	}
	if ((numReady == seats) || (n->timer > 0))
	{
		if (++n->timer > 18)
		{
			SpecialNight_ToCharacters(seats);
			return;
		}
	}

	SpecialNight_Title("WHO HOLDS WHICH?", SpecialNight_CupLabel(e->nextCup));
	for (s32 pad = 0; pad < seats; pad++)
	{
		const s32 x = (seats == 1) ? 138 : 18 + (pad & 1) * 240;
		const s32 y = ((seats <= 2) ? 82 : 48) + (pad >> 1) * 72;
		const s32 middle = x + 118;
		RECT card = {(s16)x, (s16)y, 236, 66};

		snprintf(text, sizeof(text), "CONTROLLER %d", (int)(pad + 1));
		SpecialNight_Text(text, middle, y + 6, JUSTIFY_CENTER | (PLAYER_BLUE + pad));
		if (n->pick[pad] < 0)
		{
			SpecialNight_Text("WHO ARE YOU?", middle, y + 26, JUSTIFY_CENTER | (((sdata->frameCounter & 16) != 0) ? WHITE : ORANGE));
			SpecialNight_Text((pad < pads) ? "LEFT / RIGHT" : "NOT PLUGGED IN", middle, y + 46, JUSTIFY_CENTER | ((pad < pads) ? ORANGE : RED));
		}
		else
		{
			char *name = s_specialNightsRosterDisplay[n->pick[pad]];
			const s32 font = (DecalFont_GetLineWidth(name, FONT_BIG) <= 224) ? FONT_BIG : FONT_SMALL;
			DecalFont_DrawLine(name, (s16)middle, (s16)(y + 22), (s16)font, (s16)(JUSTIFY_CENTER | SpecialNight_NameColor(n->pick[pad])));
			SpecialNight_Text(n->ready[pad] ? "READY!" : "* THAT IS ME", middle, y + 48, JUSTIFY_CENTER | (n->ready[pad] ? TINY_GREEN : ORANGE));
		}
		RECTMENU_DrawInnerRect(&card, 0, GAME_TRACKER->backBuffer->otMem.uiOT);
	}
	SpecialNight_Footer("EACH FOR THEMSELVES  ^ BACK");
}

// ---------------------------------------------------------------------------
// WHO DROVE: names of a finished cup put right

internal void SpecialNight_LoadDrove(void)
{
	struct SpecialNightScreen *n = &s_snNight;
	sqlite3 *db = SpecialNights_DbOpen();
	sqlite3_stmt *stmt;

	n->numSeats = 0;
	n->cupCount = 0;
	n->cupRun[0] = 0;
	if (db == NULL)
	{
		return;
	}
	// ?1 is the night, or 0 for all cups there are.
	stmt =
	    SpecialNights_DbPrepare(db, "SELECT c.cup_run, c.cup_name, substr(c.started_at, 1, 10), substr(c.started_at, 12, 5), COUNT(*) OVER () FROM cup_runs c "
	                                "WHERE c.completed = 1 AND (?1 = 0 OR c.cup_run IN (SELECT cup_run FROM night_cups WHERE night = ?1)) "
	                                "ORDER BY c.cup_run DESC LIMIT 1 OFFSET ?2");
	if (stmt != NULL)
	{
		sqlite3_bind_int64(stmt, 1, n->allCups ? 0 : s_snEvening.id);
		sqlite3_bind_int(stmt, 2, n->cupBack);
		if (sqlite3_step(stmt) == SQLITE_ROW)
		{
			char cup[24];
			SpecialNights_FoldDisplayName((const char *)sqlite3_column_text(stmt, 1), cup, sizeof(cup));
			snprintf(n->cupRun, sizeof(n->cupRun), "%s", (const char *)sqlite3_column_text(stmt, 0));
			snprintf(n->cupLine, sizeof(n->cupLine), "%s, %s", cup, (const char *)sqlite3_column_text(stmt, n->allCups ? 2 : 3));
			n->cupCount = sqlite3_column_int(stmt, 4);
		}
		sqlite3_finalize(stmt);
	}
	stmt = SpecialNights_DbPrepare(db, "SELECT slot, player, final_place, character FROM cup_results WHERE cup_run = ?1 AND human = 1 ORDER BY slot");
	if (stmt != NULL)
	{
		SpecialNights_DbBindText(stmt, 1, n->cupRun);
		while ((n->numSeats < SN_NIGHT_PADS) && (sqlite3_step(stmt) == SQLITE_ROW))
		{
			struct SpecialNightSeat *seat = &n->seat[n->numSeats++];
			const char *player = (const char *)sqlite3_column_text(stmt, 1);
			const char *character = (const char *)sqlite3_column_text(stmt, 3);
			seat->slot = sqlite3_column_int(stmt, 0);
			seat->player = seat->was = SpecialNights_RosterIndex(player);
			seat->place = sqlite3_column_int(stmt, 2);
			SpecialNights_FoldDisplayName((player != NULL) ? player : "", seat->old, sizeof(seat->old));
			SpecialNights_FoldDisplayName((character != NULL) ? character : "", seat->character, sizeof(seat->character));
		}
		sqlite3_finalize(stmt);
	}
	sqlite3_close(db);
}

// Everything else follows from these two tables: points, Elo, hits, who has driven with whom.
internal void SpecialNight_SaveDrove(void)
{
	struct SpecialNightScreen *n = &s_snNight;
	b32 changed = false;
	b32 ok;
	sqlite3 *db;

	for (s32 i = 0; i < n->numSeats; i++)
	{
		changed |= (n->seat[i].player != n->seat[i].was);
	}
	if (!changed)
	{
		return;
	}
	db = SpecialNights_DbOpen();
	if (db == NULL)
	{
		return;
	}
	sqlite3_stmt *name = SpecialNights_DbPrepare(db, "INSERT OR IGNORE INTO players (name) VALUES (?1)");
	sqlite3_stmt *races = SpecialNights_DbPrepare(db, "UPDATE race_results SET player = ?1 WHERE slot = ?2 AND human = 1 "
	                                                  "AND race_id IN (SELECT race_id FROM races WHERE cup_run = ?3)");
	sqlite3_stmt *cup = SpecialNights_DbPrepare(db, "UPDATE cup_results SET player = ?1 WHERE slot = ?2 AND human = 1 AND cup_run = ?3");
	ok = (name != NULL) && (races != NULL) && (cup != NULL) && SpecialNights_DbExec(db, "BEGIN IMMEDIATE", "begin");
	for (s32 i = 0; ok && (i < n->numSeats); i++)
	{
		const struct SpecialNightSeat *seat = &n->seat[i];
		if (seat->player == seat->was)
		{
			continue;
		}
		SpecialNights_DbBindText(name, 1, s_specialNightsRoster[seat->player]);
		ok = SpecialNights_DbStep(db, name, "insert player");
		for (s32 k = 0; ok && (k < 2); k++)
		{
			sqlite3_stmt *stmt = (k == 0) ? races : cup;
			SpecialNights_DbBindText(stmt, 1, s_specialNightsRoster[seat->player]);
			sqlite3_bind_int(stmt, 2, seat->slot);
			SpecialNights_DbBindText(stmt, 3, n->cupRun);
			ok = SpecialNights_DbStep(db, stmt, "correct a name");
		}
	}
	sqlite3_finalize(name);
	sqlite3_finalize(races);
	sqlite3_finalize(cup);
	ok = SpecialNights_DbExec(db, ok ? "COMMIT" : "ROLLBACK", "correct names") && ok;
	if (ok)
	{
		for (s32 i = 0; i < n->numSeats; i++)
		{
			n->seat[i].was = n->seat[i].player;
		}
		if (s_snEvening.id != 0)
		{
			// The line-up drawn since may have had its cup already: ask again if the drivers are others now.
			const u32 last = s_snEvening.last;
			const s32 numPlayed = s_snEvening.numPlayed;
			u32 before = 0, after = 0;
			for (s32 i = 0; i < numPlayed; i++)
			{
				before = before * 31 + s_snEvening.played[i];
			}
			SpecialNights_EveningLoadCups(db);
			for (s32 i = 0; i < s_snEvening.numPlayed; i++)
			{
				after = after * 31 + s_snEvening.played[i];
			}
			if ((last != s_snEvening.last) || (before != after))
			{
				s_snEvening.drawnAfter = -1;
			}
		}
	}
	sqlite3_close(db);
	if (ok && (s_snEvening.id != 0))
	{
		SpecialNights_EveningSave();
	}
}

internal void SpecialNight_OpenDrove(b32 allCups, s32 then)
{
	SpecialNight_Go(SN_PAGE_DROVE);
	s_snNight.then = then;
	s_snNight.allCups = allCups;
	s_snNight.cupBack = 0;
	SpecialNight_LoadDrove();
}

internal void SpecialNight_Drove(u32 taps)
{
	struct SpecialNightScreen *n = &s_snNight;
	char text[80];

	if ((taps & (BTN_TRIANGLE | BTN_START)) != 0)
	{
		SpecialNight_SaveDrove();
		OtherFX_Play(2, 1);
		SpecialNight_Then();
		return;
	}
	if ((n->cupCount > 1) && ((taps & (BTN_L1 | BTN_R1)) != 0))
	{
		SpecialNight_SaveDrove();
		// The newest is first; L1 goes back in time.
		n->cupBack = (n->cupBack + (((taps & BTN_L1) != 0) ? 1 : n->cupCount - 1)) % n->cupCount;
		SpecialNight_LoadDrove();
		n->row = 0;
		OtherFX_Play(0, 1);
	}
	if (n->numSeats > 0)
	{
		if ((taps & (BTN_UP | BTN_DOWN)) != 0)
		{
			n->row = (n->row + (((taps & BTN_DOWN) != 0) ? 1 : n->numSeats - 1)) % n->numSeats;
			OtherFX_Play(0, 1);
		}
		if ((taps & (BTN_LEFT | BTN_RIGHT)) != 0)
		{
			struct SpecialNightSeat *seat = &n->seat[n->row];
			const s32 count = s_specialNightsRosterCount;
			const s32 next = (seat->player < 0) ? 0 : (seat->player + (((taps & BTN_RIGHT) != 0) ? 1 : count - 1)) % count;
			for (s32 i = 0; i < n->numSeats; i++)
			{
				// Two can't have been the same: they change places.
				if ((i != n->row) && (n->seat[i].player == next) && (seat->player >= 0))
				{
					n->seat[i].player = seat->player;
				}
			}
			seat->player = next;
			OtherFX_Play(0, 1);
		}
	}

	SpecialNight_Title("WHO DROVE?", (n->numSeats > 0) ? n->cupLine : NULL);
	if (n->numSeats == 0)
	{
		SpecialNight_Text("NO CUP DRIVEN YET", 256, 100, JUSTIFY_CENTER | WHITE);
	}
	for (s32 i = 0; i < n->numSeats; i++)
	{
		const struct SpecialNightSeat *seat = &n->seat[i];
		const s32 y = 60 + i * 28;
		static const char *nth[4] = {"TH", "ST", "ND", "RD"};
		snprintf(text, sizeof(text), "CONTROLLER %d: %s, %d%s", (int)(seat->slot + 1), seat->character, (int)seat->place,
		         nth[(seat->place <= 3) ? seat->place : 0]);
		SpecialNight_Text(text, 40, y, PLAYER_BLUE + (seat->slot & 3));
		snprintf(text, sizeof(text), "%s", (seat->player >= 0) ? s_specialNightsRosterDisplay[seat->player] : seat->old);
		SpecialNight_Text(text, 40, y + 11, (seat->player >= 0) ? SpecialNight_NameColor(seat->player) : WHITE);
		if (seat->player != seat->was)
		{
			snprintf(text, sizeof(text), "WAS %s", seat->old);
			SpecialNight_Text(text, 472, y + 11, JUSTIFY_RIGHT | GRAY);
		}
	}
	if (n->numSeats > 0)
	{
		SpecialNight_Highlight(34, 71 + n->row * 28, 444);
	}
	if (n->cupCount > 1)
	{
		snprintf(text, sizeof(text), "L1/R1 CUP %d/%d", (int)(n->cupCount - n->cupBack), (int)n->cupCount);
		SpecialNight_Text(text, 256, 180, JUSTIFY_CENTER | PERIWINKLE);
	}
	SpecialNight_Footer("LEFT/RIGHT CHANGE NAME  ^ DONE");
}

// ---------------------------------------------------------------------------
// Highlights and scores

internal void SpecialNight_Highlights(u32 taps)
{
	struct SpecialNightScreen *n = &s_snNight;
	const s32 perPage = n->ofNight ? SN_NIGHT_NIGHT_SHOWN : SN_NIGHT_CUP_SHOWN;
	const s32 shown = (s_snShineCount - n->first < perPage) ? s_snShineCount - n->first : perPage;
	const s32 height = n->ofNight ? 20 : 34;
	s32 lines = 0;
	b32 done;

	for (s32 i = 0; i < shown; i++)
	{
		lines += s_snShine[n->first + i].count;
	}
	done = n->timer >= lines * SN_NIGHT_REVEAL_FRAMES;

	if ((taps & (BTN_CROSS_one | BTN_START | BTN_TRIANGLE)) != 0)
	{
		if (!done)
		{
			n->timer = lines * SN_NIGHT_REVEAL_FRAMES; // all at once
		}
		else if (n->first + shown < s_snShineCount)
		{
			OtherFX_Play(1, 1);
			n->first += shown;
			n->timer = 0;
			return;
		}
		else
		{
			OtherFX_Play(1, 1);
			SpecialNight_Then();
			return;
		}
	}
	else if (!done)
	{
		if (n->timer % SN_NIGHT_REVEAL_FRAMES == 0)
		{
			OtherFX_Play(1, 1);
		}
		n->timer++;
	}

	SpecialNight_Title("HIGHLIGHTS", n->line);
	for (s32 i = 0, line = 0; i < shown; i++)
	{
		const struct SpecialNightsShine *shine = &s_snShine[n->first + i];
		const s32 y = 48 + i * height;
		if ((line * SN_NIGHT_REVEAL_FRAMES < n->timer) || done)
		{
			SpecialNight_Text(shine->name, 20, y, SpecialNight_NameColor(SpecialNights_RosterIndex(shine->player)));
		}
		for (s32 k = 0; k < shine->count; k++, line++)
		{
			if ((line * SN_NIGHT_REVEAL_FRAMES < n->timer) || done)
			{
				const s32 left = 34 + DecalFont_GetLineWidth((char *)shine->title[k], FONT_SMALL) + 13;
				const s32 width = DecalFont_GetLineWidth((char *)shine->detail[k], FONT_SMALL);
				SpecialNight_Text(shine->title[k], 34, y + 10 + k * 10, ORANGE);
				SpecialNight_Text(shine->detail[k], (left + width > 494) ? left : 494 - width, y + 10 + k * 10, WHITE);
			}
		}
	}
	if (s_snShineCount == 0)
	{
		SpecialNight_Text("NOTHING TO TELL", 256, 100, JUSTIFY_CENTER | WHITE);
	}
	if (done && (n->rivals[0] != 0))
	{
		SpecialNight_Text(n->rivals, 256, 185, JUSTIFY_CENTER | RED);
	}
	SpecialNight_Footer((done && (n->first + shown < s_snShineCount)) ? "* MORE" : "* GO ON");
}

internal void SpecialNight_Scores(u32 taps)
{
	const struct SpecialNightScreen *n = &s_snNight;
	char text[32];

	if ((taps & (BTN_CROSS_one | BTN_START | BTN_TRIANGLE)) != 0)
	{
		OtherFX_Play(1, 1);
		SpecialNight_Then();
		return;
	}

	SpecialNight_Title((n->then == SN_THEN_TITLE) ? "GOOD NIGHT!" : "TONIGHT SO FAR", (n->then == SN_THEN_TITLE) ? "THE NIGHT'S SCORES" : NULL);
	SpecialNight_Text("PLAYER", 44, 46, PERIWINKLE);
	SpecialNight_Text("CUPS", 270, 46, JUSTIFY_RIGHT | PERIWINKLE);
	SpecialNight_Text("WINS", 332, 46, JUSTIFY_RIGHT | PERIWINKLE);
	SpecialNight_Text("AVG", 384, 46, JUSTIFY_RIGHT | PERIWINKLE);
	SpecialNight_Text("ELO", 442, 46, JUSTIFY_RIGHT | PERIWINKLE);
	SpecialNight_Text("PTS", 496, 46, JUSTIFY_RIGHT | PERIWINKLE);
	for (s32 i = 0; i < n->numScores; i++)
	{
		const struct SpecialNightScore *score = &n->scores[i];
		const s32 y = 58 + i * 11;
		const s32 player = SpecialNights_RosterIndex(score->name);
		snprintf(text, sizeof(text), "%d", (int)(i + 1));
		SpecialNight_Text(text, 36, y, JUSTIFY_RIGHT | ORANGE);
		SpecialNight_Text(score->display, 44, y, SpecialNights_ChartColor(score->name, (player >= 0) ? player : i));
		snprintf(text, sizeof(text), "%d", (int)score->cups);
		SpecialNight_Text(text, 270, y, JUSTIFY_RIGHT | WHITE);
		snprintf(text, sizeof(text), "%d", (int)score->wins);
		SpecialNight_Text(text, 332, y, JUSTIFY_RIGHT | WHITE);
		SpecialNight_Text(score->average, 384, y, JUSTIFY_RIGHT | WHITE);
		snprintf(text, sizeof(text), "%+d", (int)score->elo);
		SpecialNight_Text(text, 442, y, JUSTIFY_RIGHT | ((score->elo > 0) ? TINY_GREEN : (score->elo < 0) ? RED : WHITE));
		snprintf(text, sizeof(text), "%d", (int)score->points);
		SpecialNight_Text(text, 496, y, JUSTIFY_RIGHT | WHITE);
	}
	if (n->numScores == 0)
	{
		SpecialNight_Text("NO CUP DRIVEN YET", 256, 100, JUSTIFY_CENTER | WHITE);
	}
	SpecialNight_Footer("* GO ON");
}

internal void SpecialNight_End(u32 taps)
{
	if ((taps & (BTN_TRIANGLE | BTN_SQUARE_one)) != 0)
	{
		OtherFX_Play(2, 1);
		SpecialNight_OpenHub();
		return;
	}
	if ((taps & BTN_CROSS_one) != 0)
	{
		OtherFX_Play(1, 1);
		if (s_snEvening.cups == 0)
		{
			SpecialNights_EveningEnd();
			SpecialNight_Leave();
			return;
		}
		SpecialNights_EveningEnd();
		SpecialNight_OpenHighlights(true, SN_THEN_SCORES);
		return;
	}
	SpecialNight_Title("END THE NIGHT?", NULL);
	SpecialNight_Text("FIRST THE HIGHLIGHTS OF THE NIGHT,", 256, 84, JUSTIFY_CENTER | WHITE);
	SpecialNight_Text("THEN THE FINAL SCORES.", 256, 96, JUSTIFY_CENTER | WHITE);
	SpecialNight_Footer("* YES  ^ NO");
}

// ---------------------------------------------------------------------------
// In and out

void MM_SpecialNight_MenuProc(struct RectMenu *menu)
{
	u32 taps = 0;
	RECT panel = {6, 6, 500, 204};

	(void)menu;
	for (s32 i = 0; i < SN_NIGHT_PADS; i++)
	{
		taps |= GAMEPADS->gamepad[i].buttonsTapped;
	}
	switch (s_snNight.page)
	{
	case SN_PAGE_WHO:
		SpecialNight_Who(taps);
		break;
	case SN_PAGE_NEW_NAME:
		SpecialNight_NewName(taps);
		break;
	case SN_PAGE_SEATS:
		SpecialNight_Seat();
		break;
	case SN_PAGE_DROVE:
		SpecialNight_Drove(taps);
		break;
	case SN_PAGE_HIGHLIGHTS:
		SpecialNight_Highlights(taps);
		break;
	case SN_PAGE_SCORES:
		SpecialNight_Scores(taps);
		break;
	case SN_PAGE_END:
		SpecialNight_End(taps);
		break;
	default:
		SpecialNight_Hub(taps);
		break;
	}
	RECTMENU_DrawInnerRect(&panel, 4, GAME_TRACKER->backBuffer->otMem.uiOT);
}

// SPESSU NIGHT in the main menu: the night that is on, or a new one.
void MM_SpecialNight_Init(void)
{
	SpecialNights_LoadRoster();
	SpecialNights_EveningRefresh();
	memset(&s_snNight, 0, sizeof(s_snNight));
	s_snCupToShow = false;
	if (s_snEvening.id != 0)
	{
		SpecialNight_OpenHub();
	}
	else
	{
		SpecialNight_NewNight();
		SpecialNight_OpenWho();
	}
}

// Names of any finished cup, from the stats screen.
void MM_SpecialNight_InitWhoDrove(void)
{
	SpecialNights_LoadRoster();
	SpecialNights_EveningRefresh();
	memset(&s_snNight, 0, sizeof(s_snNight));
	SpecialNight_OpenDrove(true, SN_THEN_STATS);
}

// The main menu's level has been loaded to show the title. After a cup there is something to
// show first, and a night goes on. False: nothing of the kind, the title it is.
b32 MM_SpecialNight_Returning(void)
{
	const b32 replays = SpecialNights_SessionFromPage();
	const b32 cup = s_snCupToShow && !replays;
	const b32 night = s_snEveningCup && !replays;

	s_snCupToShow = false;
	s_snEveningCup = false;
	if (!cup && !night && !replays)
	{
		return false;
	}

	// As MM_JumpTo_Title_FirstTime, but for the title itself.
	MM_ResetAllMenus();
	MainStats_ClearBattleVS();
	GAME_TRACKER->originalEventTime = TITLE_INITIAL_EVENT_TIME;
	GAME_TRACKER->gameMode1 &= ~(TIME_TRIAL);
	GAME_TRACKER->pushBuffer[0].distanceToScreen_PREV = TITLE_DEFAULT_DISTANCE_TO_SCREEN;
	GAME_TRACKER->pushBuffer[0].distanceToScreen_CURR = TITLE_DEFAULT_DISTANCE_TO_SCREEN;
	MM_TITLE_INTRO_FRAME = TITLE_INTRO_SKIP_FRAME;

	if (replays)
	{
		MM_SpecialReplays_Return();
		MM_ACTIVE_MENU = MM_SpecialReplays_Menu();
		return true;
	}

	SpecialNights_EveningRefresh();
	memset(&s_snNight, 0, sizeof(s_snNight));
	s_snNight.night = s_snEvening.id;
	MM_ACTIVE_MENU = &s_snNightMenu;
	if (cup)
	{
		SpecialNight_OpenHighlights(false, (night && (s_snEvening.id != 0)) ? SN_THEN_SCORES : SN_THEN_TITLE);
	}
	else if (s_snEvening.id != 0)
	{
		SpecialNight_OpenHub();
	}
	else
	{
		return false;
	}
	return true;
}

// Character select is done with. The night knows the cup already. False: this is no night's cup.
b32 MM_SpecialNight_StartCup(void)
{
	struct GameTracker *gGT = GAME_TRACKER;

	if (!s_snEveningCup)
	{
		return false;
	}
	gGT->cup.cupID = s_snEvening.nextCup;
	gGT->cup.trackIndex = 0;
	for (s32 i = 0; i < MM_CUP_SELECT_DRIVER_SLOT_COUNT; i++)
	{
		gGT->cup.points[i] = 0;
	}
	gGT->currLEV = MM_ARCADE_CUPS[gGT->cup.cupID].CupTrack[0].trackID;
	MM_DESIRED_MENU = &MM_MENU_QUEUE_LOAD_TRACK;
	return true;
}

// Character select was left again: back to who holds which controller.
b32 MM_SpecialNight_BackFromCharacters(void)
{
	if (!s_snEveningCup)
	{
		return false;
	}
	s_snEveningCup = false;
	SpecialNight_OpenSeats(true);
	MM_DESIRED_MENU = &s_snNightMenu;
	return true;
}

#endif
