#include <common.h>
#include <platform/native_jobs.h>

// Special Nights: the "SPESSU STATS" main menu screen (native builds only).
//
// Reads special_nights.db (see game/SpecialNightsStats.c) when the screen
// opens and shows it as pages: cup leaderboard (placement points), a points race
// chart per year, Elo ratings and how they went, recent cups (Cross puts names
// right), head to head, who hits whom, best laps, top speeds, Spessu Nights, and
// one page per player. L1/R1 or left/right flip pages, up/down scroll,
// Triangle/Square returns to the main menu.

#if defined(CTR_NATIVE)

#define SN_SCREEN_MAX_CHARTS  9 // eight years of points, and Elo
#define SN_SCREEN_MAX_PAGES   (11 + SN_SCREEN_MAX_CHARTS + SPECIAL_NIGHTS_ROSTER_MAX)
#define SN_SCREEN_MAX_ROWS    32
#define SN_SCREEN_MAX_COLS    6
#define SN_SCREEN_CELL_BYTES  20
#define SN_SCREEN_VISIBLE     14
#define SN_SCREEN_ROW_Y0      53
#define SN_SCREEN_ROW_STEP    10

// Year chart: each player's running placement points after each cup of the year.
#define SN_CHART_MAX_CUPS    96
#define SN_CHART_MAX_PLAYERS 12
#define SN_CHART_X0          44
#define SN_CHART_Y0          50
#define SN_CHART_Y1          176
#define SN_CHART_LEGEND_X     304 // further to the left for long names
#define SN_CHART_LEGEND_MIN   240
#define SN_CHART_TOTAL_X     504
#define SN_SMALL_CHAR_W      13

struct SpecialNightsChart
{
	char year[8];
	s32 numCups;
	s32 numPlayers;
	s32 minValue;
	s32 maxValue;
	char names[SN_CHART_MAX_PLAYERS][SN_SCREEN_CELL_BYTES];
	char totals[SN_CHART_MAX_PLAYERS][8];
	s16 color[SN_CHART_MAX_PLAYERS];
	s16 order[SN_CHART_MAX_PLAYERS];
	s32 points[SN_CHART_MAX_PLAYERS][SN_CHART_MAX_CUPS + 1]; // [0] is the year's start (0)
};

struct SpecialNightsScreenPage
{
	char title[32];
	s32 chart; // index into s_snCharts, or -1 for a table page
	b32 cups;  // of cups, whose names can be put right from here
	s32 numCols;
	s16 colX[SN_SCREEN_MAX_COLS];
	u16 colJustify[SN_SCREEN_MAX_COLS];
	char header[SN_SCREEN_MAX_COLS][12];
	s32 numRows;
	char cells[SN_SCREEN_MAX_ROWS][SN_SCREEN_MAX_COLS][SN_SCREEN_CELL_BYTES];
};

global_variable struct SpecialNightsScreenPage s_snPages[SN_SCREEN_MAX_PAGES];
global_variable s32 s_snNumPages;
global_variable s32 s_snPage;
global_variable s32 s_snScroll;
global_variable char s_snMessage[48];
global_variable struct SpecialNightsChart s_snCharts[SN_SCREEN_MAX_CHARTS];
global_variable s32 s_snNumCharts;

// Line and legend colours (font colour styles), one per roster slot.
global_variable const s16 s_snChartColors[SN_CHART_MAX_PLAYERS] = {
    POLAR_CYAN, PAPU_YELLOW,  TINY_GREEN,       COCO_MAGENTA, ROO_ORANGE,        CRASH_BLUE,
    PURA_VIOLET, CORTEX_RED, OXIDE_LIGHT_GREEN, PENTA_WHITE,  TROPY_LIGHT_BLUE, DINGODILE_OLIVE,
};

global_variable struct RectMenu s_snStatsMenu = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_SpecialNightsStats_MenuProc,
};

// ---------------------------------------------------------------------------
// Main menu row

// Unused "na" slot in every language file; it becomes the row label.
#define SN_SCREEN_LNG_ROW  LNG_NA_241
#define SN_NIGHT_LNG       LNG_UNUSED_015
#define SN_MAIN_ROW_HIGH   5
#define SN_MAIN_EXTRA_ROWS 3

global_variable struct MenuRow s_snMainRowsBasic[7 + SN_MAIN_EXTRA_ROWS];
global_variable struct MenuRow s_snMainRowsScrapbook[8 + SN_MAIN_EXTRA_ROWS];

void SpecialNights_PatchLanguageStrings(void)
{
	if ((GAME_LANGUAGE_STRINGS != NULL) && (GAME_LANGUAGE_STRING_COUNT > SN_SCREEN_LNG_ROW))
	{
		GAME_LANGUAGE_STRINGS[SN_SCREEN_LNG_ROW] = "SPESSU STATS";
		GAME_LANGUAGE_STRINGS[SN_NIGHT_LNG] = "SPESSU NIGHT";
	}
	SpecialNights_RefreshNightLabel();
	SpecialNights_NameSettingsRow();
}

b32 SpecialNights_IsNightModeRow(s32 stringIndex)
{
	return stringIndex == SN_NIGHT_LNG;
}

// Retail rows with "SPESSU NIGHT", "SPESSU STATS" and "SETTINGS" inserted after HIGH SCORE.
internal void SpecialNights_BuildMainRows(struct MenuRow *out, const struct MenuRow *retail, s32 retailRows)
{
	s32 outIndex = 0;

	for (s32 i = 0; i < retailRows; i++)
	{
		out[outIndex] = retail[i];
		if (i > SN_MAIN_ROW_HIGH)
		{
			// Rows below the new ones move down.
			out[outIndex].rowOnPressUp = (char)(retail[i].rowOnPressUp + SN_MAIN_EXTRA_ROWS);
			out[outIndex].rowOnPressDown = (char)(retail[i].rowOnPressDown + SN_MAIN_EXTRA_ROWS);
			out[outIndex].rowOnPressLeft = (char)(retail[i].rowOnPressLeft + SN_MAIN_EXTRA_ROWS);
			out[outIndex].rowOnPressRight = (char)(retail[i].rowOnPressRight + SN_MAIN_EXTRA_ROWS);
		}
		outIndex++;

		if (i == SN_MAIN_ROW_HIGH)
		{
			const s16 strings[SN_MAIN_EXTRA_ROWS] = {SN_NIGHT_LNG, SN_SCREEN_LNG_ROW, (s16)SpecialNights_SettingsRowString()};

			for (s32 extra = 0; extra < SN_MAIN_EXTRA_ROWS; extra++, outIndex++)
			{
				const b32 bottom = (extra == SN_MAIN_EXTRA_ROWS - 1) && (i + 1 >= retailRows);
				out[outIndex - 1].rowOnPressDown = (char)outIndex;
				out[outIndex].stringIndex = strings[extra];
				out[outIndex].rowOnPressUp = (char)(outIndex - 1);
				out[outIndex].rowOnPressDown = (char)(bottom ? outIndex : outIndex + 1);
				out[outIndex].rowOnPressLeft = (char)outIndex;
				out[outIndex].rowOnPressRight = (char)outIndex;
			}
		}
	}

	out[outIndex].stringIndex = RECTMENU_STRING_NONE;
}

struct MenuRow *SpecialNights_MainMenuRows(b32 withScrapbook)
{
	if (withScrapbook)
	{
		SpecialNights_BuildMainRows(s_snMainRowsScrapbook, D230.rowsMainMenuWithScrapbook, (s32)len(D230.rowsMainMenuWithScrapbook) - 1);
		return s_snMainRowsScrapbook;
	}

	SpecialNights_BuildMainRows(s_snMainRowsBasic, D230.rowsMainMenuBasic, (s32)len(D230.rowsMainMenuBasic) - 1);
	return s_snMainRowsBasic;
}

b32 SpecialNights_IsStatsRow(s32 stringIndex)
{
	return stringIndex == SN_SCREEN_LNG_ROW;
}

// ---------------------------------------------------------------------------
// Pages

internal struct SpecialNightsScreenPage *SpecialNights_NewPage(const char *title)
{
	struct SpecialNightsScreenPage *page;

	if (s_snNumPages >= SN_SCREEN_MAX_PAGES)
	{
		return NULL;
	}

	page = &s_snPages[s_snNumPages++];
	memset(page, 0, sizeof(*page));
	page->chart = -1;
	SpecialNights_FoldDisplayName(title, page->title, sizeof(page->title));
	return page;
}

internal void SpecialNights_AddColumn(struct SpecialNightsScreenPage *page, s16 x, u16 justify, const char *header)
{
	if (page->numCols < SN_SCREEN_MAX_COLS)
	{
		page->colX[page->numCols] = x;
		page->colJustify[page->numCols] = justify;
		snprintf(page->header[page->numCols], sizeof(page->header[page->numCols]), "%s", header);
		page->numCols++;
	}
}

internal void SpecialNights_FormatMs(char *out, u32 outBytes, sqlite3_stmt *stmt, s32 column)
{
	s64 ms;

	if (sqlite3_column_type(stmt, column) == SQLITE_NULL)
	{
		snprintf(out, outBytes, "-");
		return;
	}

	ms = sqlite3_column_int64(stmt, column);
	snprintf(out, outBytes, "%d:%02d.%02d", (int)(ms / 60000), (int)((ms / 1000) % 60), (int)((ms / 10) % 100));
}

// Each column of the result becomes a cell; columns named in msColumns (bit
// mask) are formatted as lap times. Text is folded to the font's characters.
internal void SpecialNights_FillPage(sqlite3 *db, struct SpecialNightsScreenPage *page, const char *sql, const char *bindText, u32 msColumns)
{
	sqlite3_stmt *stmt = NULL;

	if (page == NULL)
	{
		return;
	}

	if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
	{
		SpecialNights_DbLogError(db, "stats screen query");
		return;
	}
	if (bindText != NULL)
	{
		sqlite3_bind_text(stmt, 1, bindText, -1, SQLITE_TRANSIENT);
	}

	while ((page->numRows < SN_SCREEN_MAX_ROWS) && (sqlite3_step(stmt) == SQLITE_ROW))
	{
		for (s32 col = 0; col < page->numCols; col++)
		{
			char *cell = page->cells[page->numRows][col];

			if (((msColumns >> col) & 1) != 0)
			{
				SpecialNights_FormatMs(cell, SN_SCREEN_CELL_BYTES, stmt, col);
			}
			else if (sqlite3_column_type(stmt, col) == SQLITE_NULL)
			{
				snprintf(cell, SN_SCREEN_CELL_BYTES, "-");
			}
			else
			{
				SpecialNights_FoldDisplayName((const char *)sqlite3_column_text(stmt, col), cell, SN_SCREEN_CELL_BYTES);
			}
		}
		page->numRows++;
	}

	sqlite3_finalize(stmt);
}

internal s32 SpecialNights_ChartColor(const char *player, s32 fallback)
{
	// The AI racers, counted as one competitor by the stats views.
	if (strcmp(player, "AI") == 0)
	{
		return RED;
	}
	for (s32 i = 0; i < s_specialNightsRosterCount; i++)
	{
		if (strcmp(s_specialNightsRoster[i], player) == 0)
		{
			return s_snChartColors[i % SN_CHART_MAX_PLAYERS];
		}
	}
	return s_snChartColors[fallback % SN_CHART_MAX_PLAYERS];
}

// One chart page per year, newest first: running placement points of every player.
internal void SpecialNights_LoadYearCharts(sqlite3 *db)
{
	struct SpecialNightsChart *chart = NULL;
	char rawNames[SN_CHART_MAX_PLAYERS][SPECIAL_NIGHTS_NAME_BYTES];
	char year[8] = "";
	char cupRun[32] = "";
	sqlite3_stmt *stmt = NULL;
	s32 chartFirst = s_snNumCharts;

	if (sqlite3_prepare_v2(db,
	                       "SELECT substr(started_at, 1, 4), cup_run, player, place_points FROM counted_player_cup_places "
	                       "ORDER BY started_at, cup_run",
	                       -1, &stmt, NULL) != SQLITE_OK)
	{
		SpecialNights_DbLogError(db, "year chart query");
		return;
	}

	while (sqlite3_step(stmt) == SQLITE_ROW)
	{
		const char *rowYear = (const char *)sqlite3_column_text(stmt, 0);
		const char *rowRun = (const char *)sqlite3_column_text(stmt, 1);
		const char *player = (const char *)sqlite3_column_text(stmt, 2);
		s32 playerIndex;

		if ((rowYear == NULL) || (rowRun == NULL) || (player == NULL))
		{
			continue;
		}

		// New year: new chart (older years drop out once the chart slots run out).
		if ((chart == NULL) || (strcmp(rowYear, year) != 0))
		{
			if (s_snNumCharts - chartFirst >= SN_SCREEN_MAX_CHARTS - 1)
			{
				memmove(&s_snCharts[chartFirst], &s_snCharts[chartFirst + 1], (s_snNumCharts - chartFirst - 1) * sizeof(s_snCharts[0]));
				s_snNumCharts--;
			}
			chart = &s_snCharts[s_snNumCharts++];
			memset(chart, 0, sizeof(*chart));
			snprintf(year, sizeof(year), "%s", rowYear);
			snprintf(chart->year, sizeof(chart->year), "%s", year);
			cupRun[0] = 0;
		}

		// New cup: every line carries its total forward.
		if (strcmp(rowRun, cupRun) != 0)
		{
			if (chart->numCups >= SN_CHART_MAX_CUPS)
			{
				continue;
			}
			chart->numCups++;
			for (s32 i = 0; i < chart->numPlayers; i++)
			{
				chart->points[i][chart->numCups] = chart->points[i][chart->numCups - 1];
			}
			snprintf(cupRun, sizeof(cupRun), "%s", rowRun);
		}

		for (playerIndex = 0; playerIndex < chart->numPlayers; playerIndex++)
		{
			if (strcmp(rawNames[playerIndex], player) == 0)
			{
				break;
			}
		}
		if (playerIndex == chart->numPlayers)
		{
			if (chart->numPlayers >= SN_CHART_MAX_PLAYERS)
			{
				continue;
			}
			chart->numPlayers++;
			snprintf(rawNames[playerIndex], sizeof(rawNames[playerIndex]), "%s", player);
			SpecialNights_FoldDisplayName(player, chart->names[playerIndex], sizeof(chart->names[playerIndex]));
			chart->color[playerIndex] = (s16)SpecialNights_ChartColor(player, playerIndex);
		}
		chart->points[playerIndex][chart->numCups] += sqlite3_column_int(stmt, 3);
	}
	sqlite3_finalize(stmt);

	// Pages newest year first; legend sorted by the year's total.
	for (s32 c = s_snNumCharts - 1; c >= chartFirst; c--)
	{
		struct SpecialNightsScreenPage *page;
		char title[32];

		chart = &s_snCharts[c];
		snprintf(title, sizeof(title), "%s Points Race", chart->year);
		page = SpecialNights_NewPage(title);
		if (page == NULL)
		{
			break;
		}
		page->chart = c;

		chart->maxValue = 1;
		for (s32 i = 0; i < chart->numPlayers; i++)
		{
			const s32 total = chart->points[i][chart->numCups];

			snprintf(chart->totals[i], sizeof(chart->totals[i]), "%d", total);
			if (total > chart->maxValue)
			{
				chart->maxValue = total;
			}
			chart->order[i] = (s16)i;
		}
		for (s32 i = 1; i < chart->numPlayers; i++)
		{
			for (s32 j = i; (j > 0) && (chart->points[chart->order[j]][chart->numCups] > chart->points[chart->order[j - 1]][chart->numCups]); j--)
			{
				const s16 swap = chart->order[j];
				chart->order[j] = chart->order[j - 1];
				chart->order[j - 1] = swap;
			}
		}
	}
}

// How the ratings went, cup by cup.
internal void SpecialNights_LoadEloChart(void)
{
	const struct SpecialNightsElo *elo = &s_snElo;
	struct SpecialNightsScreenPage *page;
	struct SpecialNightsChart *chart;

	if ((elo->count == 0) || (elo->cups == 0) || (s_snNumCharts >= SN_SCREEN_MAX_CHARTS))
	{
		return;
	}
	page = SpecialNights_NewPage("Elo History");
	if (page == NULL)
	{
		return;
	}
	page->chart = s_snNumCharts;
	chart = &s_snCharts[s_snNumCharts++];
	memset(chart, 0, sizeof(*chart));
	chart->numCups = elo->cups;
	chart->numPlayers = (elo->count < SN_CHART_MAX_PLAYERS) ? elo->count : SN_CHART_MAX_PLAYERS;
	chart->minValue = chart->maxValue = (s32)SN_ELO_START;
	for (s32 i = 0; i < chart->numPlayers; i++)
	{
		const struct SpecialNightsEloPlayer *player = &elo->players[i];
		SpecialNights_FoldDisplayName(player->name, chart->names[i], sizeof(chart->names[i]));
		snprintf(chart->totals[i], sizeof(chart->totals[i]), "%d", (int)lround(player->rating));
		chart->color[i] = (s16)SpecialNights_ChartColor(player->name, i);
		chart->order[i] = (s16)i;
		for (s32 cup = 0; cup <= elo->cups; cup++)
		{
			const s32 value = player->history[cup];
			chart->points[i][cup] = value;
			chart->minValue = (value < chart->minValue) ? value : chart->minValue;
			chart->maxValue = (value > chart->maxValue) ? value : chart->maxValue;
		}
	}
	// Round numbers on the scale.
	chart->minValue = (chart->minValue - 1) / 50 * 50;
	chart->maxValue = (chart->maxValue / 50 + 1) * 50;
}

internal void SpecialNights_LoadEloPage(sqlite3 *db)
{
	struct SpecialNightsScreenPage *page;

	if (!SpecialNights_DbScope(db, NULL, NULL, 0) || !SpecialNights_LoadElo(db))
	{
		return;
	}
	page = SpecialNights_NewPage("Elo Ratings");
	if (page == NULL)
	{
		return;
	}
	SpecialNights_AddColumn(page, 16, 0, "PLAYER");
	SpecialNights_AddColumn(page, 310, JUSTIFY_RIGHT, "ELO");
	SpecialNights_AddColumn(page, 400, JUSTIFY_RIGHT, "BEST");
	SpecialNights_AddColumn(page, 496, JUSTIFY_RIGHT, "RACES");
	for (s32 i = 0; (i < s_snElo.count) && (i < SN_SCREEN_MAX_ROWS); i++)
	{
		const struct SpecialNightsEloPlayer *player = &s_snElo.players[i];
		SpecialNights_FoldDisplayName(player->name, page->cells[i][0], SN_SCREEN_CELL_BYTES);
		snprintf(page->cells[i][1], SN_SCREEN_CELL_BYTES, "%d", (int)lround(player->rating));
		snprintf(page->cells[i][2], SN_SCREEN_CELL_BYTES, "%d", (int)lround(player->best));
		snprintf(page->cells[i][3], SN_SCREEN_CELL_BYTES, "%d", (int)player->races);
		page->numRows++;
	}
	SpecialNights_LoadEloChart();
}

internal void SpecialNights_LoadStatsPages(void)
{
	struct SpecialNightsScreenPage *page;
	sqlite3_stmt *stmt = NULL;
	sqlite3 *db = NULL;
	char players[SPECIAL_NIGHTS_ROSTER_MAX][SPECIAL_NIGHTS_NAME_BYTES];
	s32 numPlayers = 0;

	s_snNumPages = 0;
	s_snNumCharts = 0;
	s_snMessage[0] = 0;

	// Opened through the writer so the schema (and its views) are current, but
	// never created just by looking.
	{
		Platform_FinishBeside();
		FILE *existing = fopen(SPECIAL_NIGHTS_DB_FILE, "rb");

		if (existing != NULL)
		{
			fclose(existing);
			db = SpecialNights_DbOpen();
		}
	}
	if (db == NULL)
	{
		snprintf(s_snMessage, sizeof(s_snMessage), "NO CUPS RECORDED YET");
		return;
	}

	page = SpecialNights_NewPage("Cup Leaderboard");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "PLAYER");
		SpecialNights_AddColumn(page, 250, JUSTIFY_RIGHT, "CUPS");
		SpecialNights_AddColumn(page, 310, JUSTIFY_RIGHT, "WIN");
		SpecialNights_AddColumn(page, 370, JUSTIFY_RIGHT, "POD");
		SpecialNights_AddColumn(page, 432, JUSTIFY_RIGHT, "AVG");
		SpecialNights_AddColumn(page, 496, JUSTIFY_RIGHT, "PTS");
		SpecialNights_FillPage(db, page,
		                       "SELECT player, cups, cup_wins, cup_podiums, printf('%.2f', avg_final_place), total_points FROM player_cup_summary "
		                       "ORDER BY total_points DESC, cup_wins DESC, avg_final_place",
		                       NULL, 0);
	}

	SpecialNights_LoadYearCharts(db);
	SpecialNights_LoadEloPage(db);

	page = SpecialNights_NewPage("Recent Cups");
	if (page != NULL)
	{
		page->cups = true;
		SpecialNights_AddColumn(page, 16, 0, "DATE");
		SpecialNights_AddColumn(page, 160, 0, "CUP");
		SpecialNights_AddColumn(page, 312, 0, "WINNER");
		SpecialNights_FillPage(db, page,
		                       "SELECT substr(c.started_at, 1, 10), c.cup_name, "
		                       "(SELECT COALESCE(w.player, w.character) FROM cup_results w WHERE w.cup_run = c.cup_run ORDER BY w.final_place LIMIT 1) "
		                       "FROM cup_runs c WHERE c.completed = 1 ORDER BY c.cup_run DESC",
		                       NULL, 0);
	}

	page = SpecialNights_NewPage("Head to Head");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 180, JUSTIFY_RIGHT, "");
		SpecialNights_AddColumn(page, 218, JUSTIFY_CENTER, "RACES");
		SpecialNights_AddColumn(page, 256, 0, "");
		SpecialNights_AddColumn(page, 470, JUSTIFY_CENTER, "CUPS");
		SpecialNights_FillPage(db, page,
		                       "SELECT r.player, r.ahead || '-' || r.behind, r.opponent, COALESCE(c.ahead || '-' || c.behind, '-') "
		                       "FROM head_to_head_races r LEFT JOIN head_to_head_cups c ON c.player = r.player AND c.opponent = r.opponent "
		                       "WHERE r.player < r.opponent ORDER BY r.races DESC, r.player",
		                       NULL, 0);
	}

	page = SpecialNights_NewPage("Who Hits");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "PLAYER");
		SpecialNights_AddColumn(page, 250, JUSTIFY_RIGHT, "HITS");
		SpecialNights_AddColumn(page, 326, JUSTIFY_RIGHT, "TAKEN");
		SpecialNights_AddColumn(page, 380, JUSTIFY_RIGHT, "OWN");
		SpecialNights_AddColumn(page, 392, 0, "WITH");
		SpecialNights_FillPage(db, page, "SELECT player, hits, taken, own_goals, favourite FROM hit_summary ORDER BY hits DESC, taken, player", NULL, 0);
	}

	page = SpecialNights_NewPage("Who Hits Whom");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "FROM");
		SpecialNights_AddColumn(page, 190, 0, "TO");
		SpecialNights_AddColumn(page, 382, JUSTIFY_RIGHT, "");
		SpecialNights_AddColumn(page, 392, 0, "MOSTLY");
		SpecialNights_FillPage(db, page,
		                       "SELECT attacker, victim, hits, favourite FROM hit_pairs WHERE attacker NOT IN ('AI', 'THE TRACK') "
		                       "ORDER BY victim = 'AI', hits DESC, attacker, victim",
		                       NULL, 0);
	}

	page = SpecialNights_NewPage("Turbo Combos");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "PLAYER");
		SpecialNights_AddColumn(page, 236, JUSTIFY_RIGHT, "BEST");
		SpecialNights_AddColumn(page, 250, 0, "ON");
		SpecialNights_AddColumn(page, 496, JUSTIFY_RIGHT, "LONGEST");
		SpecialNights_FillPage(db, page,
		                       "SELECT player, 'X' || NULLIF(best_combo, 0), best_combo_track, printf('%d:%02d', longest_ms / 60000, longest_ms / 1000 % 60) "
		                       "FROM fire_summary ORDER BY best_combo DESC, longest_ms DESC, player",
		                       NULL, 0);
	}

	page = SpecialNights_NewPage("Combo Records");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "TRACK");
		SpecialNights_AddColumn(page, 250, JUSTIFY_RIGHT, "BEST");
		SpecialNights_AddColumn(page, 318, JUSTIFY_RIGHT, "TIME");
		SpecialNights_AddColumn(page, 332, 0, "BY");
		SpecialNights_FillPage(db, page,
		                       "SELECT track_name, 'X' || combo, printf('%d:%02d', combo_ms / 60000, combo_ms / 1000 % 60), player FROM fire_records "
		                       "ORDER BY level_id",
		                       NULL, 0);
	}

	page = SpecialNights_NewPage("Best Laps");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "TRACK");
		SpecialNights_AddColumn(page, 300, JUSTIFY_RIGHT, "LAP");
		SpecialNights_AddColumn(page, 316, 0, "BY");
		SpecialNights_FillPage(db, page, "SELECT track_name, best_lap_ms, best_lap_player FROM track_records ORDER BY level_id", NULL, 1u << 1);
	}

	page = SpecialNights_NewPage("Top Speeds");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "TRACK");
		SpecialNights_AddColumn(page, 300, JUSTIFY_RIGHT, "SPEED");
		SpecialNights_AddColumn(page, 316, 0, "BY");
		SpecialNights_FillPage(db, page, "SELECT track_name, top_speed, top_speed_player FROM track_records ORDER BY level_id", NULL, 0);
	}

	page = SpecialNights_NewPage("Spessu Nights");
	if (page != NULL)
	{
		SpecialNights_AddColumn(page, 16, 0, "DATE");
		SpecialNights_AddColumn(page, 220, JUSTIFY_RIGHT, "CUPS");
		SpecialNights_AddColumn(page, 250, 0, "MOST POINTS");
		SpecialNights_AddColumn(page, 496, JUSTIFY_RIGHT, "PTS");
		SpecialNights_FillPage(db, page,
		                       "SELECT substr(n.started_at, 1, 10), (SELECT COUNT(*) FROM night_cups c JOIN cup_runs r ON r.cup_run = c.cup_run "
		                       "WHERE c.night = n.night AND r.completed = 1), s.player, MAX(s.total_points) "
		                       "FROM nights n JOIN night_scores s ON s.night = n.night WHERE s.player <> 'AI' GROUP BY n.night ORDER BY n.night DESC",
		                       NULL, 0);
	}

	// One page per player who has played a counted cup.
	if (sqlite3_prepare_v2(db, "SELECT player FROM player_cup_summary ORDER BY player", -1, &stmt, NULL) == SQLITE_OK)
	{
		while ((numPlayers < SPECIAL_NIGHTS_ROSTER_MAX) && (sqlite3_step(stmt) == SQLITE_ROW))
		{
			snprintf(players[numPlayers++], SPECIAL_NIGHTS_NAME_BYTES, "%s", (const char *)sqlite3_column_text(stmt, 0));
		}
		sqlite3_finalize(stmt);
	}

	for (s32 i = 0; i < numPlayers; i++)
	{
		page = SpecialNights_NewPage(players[i]);
		if (page == NULL)
		{
			break;
		}
		SpecialNights_AddColumn(page, 16, 0, "TRACK");
		SpecialNights_AddColumn(page, 236, JUSTIFY_RIGHT, "RCS");
		SpecialNights_AddColumn(page, 282, JUSTIFY_RIGHT, "WIN");
		SpecialNights_AddColumn(page, 336, JUSTIFY_RIGHT, "AVG");
		SpecialNights_AddColumn(page, 408, JUSTIFY_RIGHT, "COMBO");
		SpecialNights_AddColumn(page, 500, JUSTIFY_RIGHT, "LAP");
		SpecialNights_FillPage(
		    db, page,
		    "SELECT t.track_name, t.races, t.wins, printf('%.2f', t.avg_place), 'X' || NULLIF(f.best_combo, 0), t.best_lap_ms FROM player_track_summary t "
		    "LEFT JOIN player_track_fires f ON f.player = t.player AND f.level_id = t.level_id WHERE t.player = ?1 ORDER BY t.level_id",
		    players[i], 1u << 5);
	}

	sqlite3_close(db);

	if ((s_snNumPages == 0) || (s_snPages[0].numRows == 0))
	{
		snprintf(s_snMessage, sizeof(s_snMessage), "NO CUPS RECORDED YET");
	}
}

// ---------------------------------------------------------------------------
// Screen

internal void SpecialNights_ChartLine(s32 x0, s32 y0, s32 x1, s32 y1, u32 rgb, u32 *ot)
{
	struct PrimMem *primMem = &GAME_TRACKER->backBuffer->primMem;

	// Two passes a pixel apart so lines stay visible at high render scales.
	CTR_Box_DrawWirePrims((s16)x0, (s16)y0, (s16)x1, (s16)y1, rgb & 0xff, (rgb >> 8) & 0xff, (rgb >> 16) & 0xff, ot, primMem);
	CTR_Box_DrawWirePrims((s16)x0, (s16)(y0 + 1), (s16)x1, (s16)(y1 + 1), rgb & 0xff, (rgb >> 8) & 0xff, (rgb >> 16) & 0xff, ot, primMem);
}

internal void SpecialNights_DrawChart(const struct SpecialNightsChart *chart, u32 *ot)
{
	char label[16];
	// The scale's numbers stand to the left of the chart: four digits push it a little aside.
	const s32 digits = snprintf(label, sizeof(label), "%d", chart->maxValue);
	const s32 x0 = (SN_CHART_X0 > 16 + digits * SN_SMALL_CHAR_W) ? SN_CHART_X0 : 16 + digits * SN_SMALL_CHAR_W;
	const s32 height = SN_CHART_Y1 - SN_CHART_Y0;
	const s32 cups = (chart->numCups > 0) ? chart->numCups : 1;
	const s32 range = (chart->maxValue > chart->minValue) ? chart->maxValue - chart->minValue : 1;

	// The names and totals beside the chart take what they need of its width.
	s32 totalChars = 1;
	s32 nameChars = 1;
	for (s32 i = 0; i < chart->numPlayers; i++)
	{
		const s32 total = (s32)strlen(chart->totals[i]);
		const s32 name = (s32)strlen(chart->names[i]);
		totalChars = (total > totalChars) ? total : totalChars;
		nameChars = (name > nameChars) ? name : nameChars;
	}
	const s32 needed = SN_CHART_TOTAL_X - 8 - (nameChars + totalChars) * SN_SMALL_CHAR_W;
	const s32 legendX = (needed >= SN_CHART_LEGEND_X) ? SN_CHART_LEGEND_X : (needed <= SN_CHART_LEGEND_MIN) ? SN_CHART_LEGEND_MIN : needed;
	const s32 x1 = legendX - 8;
	const s32 width = x1 - x0;
	nameChars = (SN_CHART_TOTAL_X - 8 - legendX) / SN_SMALL_CHAR_W - totalChars;

	// Text first: within one OT slot, later primitives are drawn underneath.
	for (s32 i = 0; i < chart->numPlayers; i++)
	{
		const s32 p = chart->order[i];
		const s32 y = SN_CHART_Y0 + i * SN_SCREEN_ROW_STEP;
		char name[SN_SCREEN_CELL_BYTES];

		snprintf(name, sizeof(name), "%.*s", (nameChars > 0) ? nameChars : 1, chart->names[p]);
		DecalFont_DrawLine(name, (s16)legendX, (s16)y, FONT_SMALL, chart->color[p]);
		DecalFont_DrawLine((char *)chart->totals[p], SN_CHART_TOTAL_X, (s16)y, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
	}

	snprintf(label, sizeof(label), "%d", chart->maxValue);
	DecalFont_DrawLine(label, (s16)(x0 - 4), SN_CHART_Y0 - 4, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
	snprintf(label, sizeof(label), "%d", chart->minValue);
	DecalFont_DrawLine(label, (s16)(x0 - 4), SN_CHART_Y1 - 4, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
	snprintf(label, sizeof(label), "%d CUPS", chart->numCups);
	DecalFont_DrawLine(label, (s16)((x0 + x1) / 2), SN_CHART_Y1 + 4, FONT_SMALL, JUSTIFY_CENTER | PERIWINKLE);

	// Player lines (each starts at 0 before the year's first cup).
	for (s32 p = 0; p < chart->numPlayers; p++)
	{
		const u32 rgb = data.ptrColor[chart->color[p]][0];

		for (s32 cup = 1; cup <= chart->numCups; cup++)
		{
			const s32 xa = x0 + ((cup - 1) * width) / cups;
			const s32 xb = x0 + (cup * width) / cups;
			const s32 ya = SN_CHART_Y1 - ((chart->points[p][cup - 1] - chart->minValue) * height) / range;
			const s32 yb = SN_CHART_Y1 - ((chart->points[p][cup] - chart->minValue) * height) / range;

			SpecialNights_ChartLine(xa, ya, xb, yb, rgb, ot);
		}
	}

	// Axes and quarter gridlines behind the lines.
	for (s32 q = 1; q < 4; q++)
	{
		const s32 y = SN_CHART_Y1 - (q * height) / 4;
		CTR_Box_DrawWirePrims((s16)x0, (s16)y, (s16)x1, (s16)y, 70, 70, 90, ot, &GAME_TRACKER->backBuffer->primMem);
	}
	CTR_Box_DrawWirePrims((s16)x0, SN_CHART_Y1, (s16)x1, SN_CHART_Y1, 200, 200, 200, ot, &GAME_TRACKER->backBuffer->primMem);
	CTR_Box_DrawWirePrims((s16)x0, SN_CHART_Y0, (s16)x0, SN_CHART_Y1, 200, 200, 200, ot, &GAME_TRACKER->backBuffer->primMem);
}

void MM_SpecialNightsStats_Init(void)
{
	s_snPage = 0;
	s_snScroll = 0;
	SpecialNights_LoadRoster();
	SpecialNights_LoadStatsPages();
}

struct RectMenu *MM_SpecialNightsStats_Menu(void)
{
	return &s_snStatsMenu;
}

void MM_SpecialNightsStats_MenuProc(struct RectMenu *menu)
{
	u32 *ot = GAME_TRACKER->backBuffer->otMem.uiOT;
	u32 taps = sdata->AnyPlayerTap;
	struct SpecialNightsScreenPage *page = (s_snNumPages > 0) ? &s_snPages[s_snPage] : NULL;
	char footer[64];
	RECT panel;

	(void)menu;

	if ((taps & (BTN_TRIANGLE | BTN_SQUARE_one)) != 0)
	{
		OtherFX_Play(2, 1);
		RECTMENU_ClearInput();
		MM_JumpTo_Title_Returning();
		return;
	}

	if ((taps & BTN_CIRCLE) != 0)
	{
		OtherFX_Play(1, 1);
		RECTMENU_ClearInput();
		MM_SpecialReplays_Init();
		MM_DESIRED_MENU = MM_SpecialReplays_Menu();
		return;
	}

	if ((page != NULL) && page->cups && (page->numRows > 0) && ((taps & BTN_CROSS_one) != 0))
	{
		OtherFX_Play(1, 1);
		RECTMENU_ClearInput();
		MM_SpecialNight_InitWhoDrove();
		MM_DESIRED_MENU = MM_SpecialNight_Menu();
		return;
	}

	if ((s_snNumPages > 1) && ((taps & (BTN_RIGHT | BTN_R1 | BTN_LEFT | BTN_L1)) != 0))
	{
		s_snPage += ((taps & (BTN_RIGHT | BTN_R1)) != 0) ? 1 : -1;
		s_snPage = (s_snPage + s_snNumPages) % s_snNumPages;
		s_snScroll = 0;
		page = &s_snPages[s_snPage];
		OtherFX_Play(0, 1);
	}

	if ((page != NULL) && (page->numRows > SN_SCREEN_VISIBLE))
	{
		if (((taps & BTN_DOWN) != 0) && (s_snScroll + SN_SCREEN_VISIBLE < page->numRows))
		{
			s_snScroll++;
		}
		if (((taps & BTN_UP) != 0) && (s_snScroll > 0))
		{
			s_snScroll--;
		}
	}

	DecalFont_DrawLine("SPESSU STATS", 256, 11, FONT_BIG, JUSTIFY_CENTER | ORANGE);
	DecalFont_DrawLine("@ REPLAYS", 496, 14, FONT_SMALL, JUSTIFY_RIGHT | PERIWINKLE);

	if ((page == NULL) || (s_snMessage[0] != 0))
	{
		DecalFont_DrawLine((s_snMessage[0] != 0) ? s_snMessage : "NO CUPS RECORDED YET", 256, 100, FONT_SMALL, JUSTIFY_CENTER | WHITE);
		DecalFont_DrawLine("^ BACK", 256, 194, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
	}
	else if (page->chart >= 0)
	{
		DecalFont_DrawLine(page->title, 256, 30, FONT_SMALL, JUSTIFY_CENTER | WHITE);
		SpecialNights_DrawChart(&s_snCharts[page->chart], ot);
		snprintf(footer, sizeof(footer), "L1/R1 PAGE %d/%d  ^ BACK", s_snPage + 1, s_snNumPages);
		DecalFont_DrawLine(footer, 256, 194, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
	}
	else
	{
		DecalFont_DrawLine(page->title, 256, 30, FONT_SMALL, JUSTIFY_CENTER | WHITE);

		for (s32 col = 0; col < page->numCols; col++)
		{
			DecalFont_DrawLine(page->header[col], page->colX[col], SN_SCREEN_ROW_Y0 - 11, FONT_SMALL, page->colJustify[col] | PERIWINKLE);
		}

		if (page->numRows == 0)
		{
			DecalFont_DrawLine("NOTHING YET", 256, SN_SCREEN_ROW_Y0 + 20, FONT_SMALL, JUSTIFY_CENTER | WHITE);
		}

		for (s32 line = 0; (line < SN_SCREEN_VISIBLE) && (s_snScroll + line < page->numRows); line++)
		{
			s32 row = s_snScroll + line;

			for (s32 col = 0; col < page->numCols; col++)
			{
				DecalFont_DrawLine(page->cells[row][col], page->colX[col], SN_SCREEN_ROW_Y0 + line * SN_SCREEN_ROW_STEP, FONT_SMALL,
				                   page->colJustify[col] | ((col == 0) ? ORANGE : WHITE));
			}
		}

		snprintf(footer, sizeof(footer), "L1/R1 PAGE %d/%d  %s%s", s_snPage + 1, s_snNumPages, (page->numRows > SN_SCREEN_VISIBLE) ? "UP/DOWN  " : "",
		         page->cups ? "* FIX NAMES  ^ BACK" : "^ BACK");
		DecalFont_DrawLine(footer, 256, 194, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
	}

	panel.x = 6;
	panel.y = 6;
	panel.w = 500;
	panel.h = 204;
	RECTMENU_DrawInnerRect(&panel, 4, ot);
}

#endif
