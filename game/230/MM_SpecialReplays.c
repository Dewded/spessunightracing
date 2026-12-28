#include <common.h>

// Special Nights: the saved replays, from the stats screen (native builds only).
// Watching one loads its track; afterwards this page is back where it was.

#if defined(CTR_NATIVE)

#define SN_REPLAYS_SHOWN 11
#define SN_REPLAYS_Y     50
#define SN_REPLAYS_STEP  10
#define SN_REPLAYS_NAME  10 // letters

global_variable struct
{
	struct SpecialNightsFileEntry entry[SN_FILE_MOST];
	s32 count;
	s32 row, first;
	b32 going; // a track is being loaded
	const char *message;
	s32 messageTimer;
} s_snReplays;

internal void SpecialReplays_MenuProc(struct RectMenu *menu);

global_variable struct RectMenu s_snReplaysMenu = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = SpecialReplays_MenuProc,
};

struct RectMenu *MM_SpecialReplays_Menu(void)
{
	return &s_snReplaysMenu;
}

internal void SpecialReplays_Refresh(void)
{
	s_snReplays.count = SpecialNights_FileList(s_snReplays.entry, SN_FILE_MOST);
	s_snReplays.row = (s_snReplays.row < s_snReplays.count) ? s_snReplays.row : ((s_snReplays.count > 0) ? (s_snReplays.count - 1) : 0);
}

void MM_SpecialReplays_Init(void)
{
	s_snReplays.row = 0;
	s_snReplays.first = 0;
	s_snReplays.going = false;
	s_snReplays.messageTimer = 0;
	SpecialReplays_Refresh();
}

// The one that was watched is still the chosen one.
void MM_SpecialReplays_Return(void)
{
	s_snReplays.going = false;
	s_snReplays.messageTimer = 0;
	SpecialReplays_Refresh();
}

internal const char *SpecialReplays_Name(const struct SpecialNightsTapeInfo *info, s32 kart)
{
	static const char *s_seats[4] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};
	if (info->name[kart][0] != 0)
	{
		return info->name[kart];
	}
	return ((kart < info->humans) && (info->humans > 1)) ? s_seats[kart] : sdata->lngStrings[data.MetaDataCharacters[info->character[kart]].name_LNG_short];
}

// As much of a name as fits into the list, whole words if there are several.
internal void SpecialReplays_Short(char *out, const char *name)
{
	s32 size = (s32)strlen(name);
	if (size > SN_REPLAYS_NAME)
	{
		size = SN_REPLAYS_NAME;
		for (s32 i = 3; i <= SN_REPLAYS_NAME; i++)
		{
			size = (name[i] == ' ') ? i : size;
		}
	}
	memcpy(out, name, (size_t)size);
	out[size] = 0;
}

internal s32 SpecialReplays_AtPlace(const struct SpecialNightsTapeInfo *info, s32 place)
{
	for (s32 i = 0; i < info->karts; i++)
	{
		if (info->finalPlace[i] == place)
		{
			return i;
		}
	}
	return -1;
}

internal void SpecialReplays_Refuse(const char *why)
{
	s_snReplays.message = why;
	s_snReplays.messageTimer = 90;
	OtherFX_Play(5, 1);
}

internal void SpecialReplays_Play(const struct SpecialNightsFileEntry *e, b32 bestOnly)
{
	if (!e->readable)
	{
		SpecialReplays_Refuse("MADE BY ANOTHER VERSION OF THE GAME");
		return;
	}
	struct SpecialNightsTape *t = SpecialNights_FileRead(e->name);
	if (t == NULL)
	{
		SpecialReplays_Refuse("THIS FILE IS DAMAGED");
		return;
	}
	if (!SpecialNights_SessionWatch(t, bestOnly))
	{
		SpecialReplays_Refuse(bestOnly ? "NOTHING MUCH HAPPENED IN THIS ONE" : "THIS ONE CAN'T BE SHOWN");
		return;
	}
	OtherFX_Play(1, 1);
	RECTMENU_ClearInput();
	s_snReplays.going = true;
}

internal void SpecialReplays_Input(u32 taps)
{
	struct SpecialNightsFileEntry *e = (s_snReplays.count > 0) ? &s_snReplays.entry[s_snReplays.row] : NULL;
	if (taps != 0)
	{
		s_snReplays.messageTimer = 0;
	}
	if ((taps & BTN_TRIANGLE) != 0)
	{
		OtherFX_Play(2, 1);
		RECTMENU_ClearInput();
		MM_SpecialNightsStats_Init();
		MM_DESIRED_MENU = MM_SpecialNightsStats_Menu();
		return;
	}
	if (e == NULL)
	{
		return;
	}
	if ((taps & (BTN_UP | BTN_DOWN)) != 0)
	{
		OtherFX_Play(0, 1);
		s_snReplays.row = (s_snReplays.row + (((taps & BTN_DOWN) != 0) ? 1 : (s_snReplays.count - 1))) % s_snReplays.count;
	}
	else if ((taps & (BTN_L1 | BTN_R1)) != 0)
	{
		const s32 row = s_snReplays.row + (((taps & BTN_R1) != 0) ? SN_REPLAYS_SHOWN : -SN_REPLAYS_SHOWN);
		OtherFX_Play(0, 1);
		s_snReplays.row = (row < 0) ? 0 : ((row >= s_snReplays.count) ? (s_snReplays.count - 1) : row);
	}
	else if ((taps & BTN_SQUARE) != 0)
	{
		OtherFX_Play(1, 1);
		e->keep = !e->keep;
		SpecialNights_FileKeep(e->name, e->keep);
	}
	else if ((taps & (BTN_CROSS_one | BTN_START)) != 0)
	{
		SpecialReplays_Play(e, false);
	}
	else if ((taps & BTN_CIRCLE) != 0)
	{
		SpecialReplays_Play(e, true);
	}
}

// The first four, for the chosen one.
internal void SpecialReplays_Details(const struct SpecialNightsTapeInfo *info, s32 y)
{
	static const char *s_nth[4] = {"1ST", "2ND", "3RD", "4TH"};
	char text[96];
	s32 at = 0;
	for (s32 place = 0; place < 4; place++)
	{
		const s32 kart = SpecialReplays_AtPlace(info, place);
		if (kart < 0)
		{
			continue;
		}
		snprintf(text, sizeof(text), "%s %.13s", s_nth[place], SpecialReplays_Name(info, kart));
		DecalFont_DrawLine(text, (s16)(((at & 1) == 0) ? 20 : 262), (s16)(y + (at >> 1) * SN_REPLAYS_STEP), FONT_SMALL,
		                   (kart < info->humans) ? (PLAYER_BLUE + kart) : SILVER);
		at++;
	}
}

internal void SpecialReplays_MenuProc(struct RectMenu *menu)
{
	u32 *ot = GAME_TRACKER->backBuffer->otMem.uiOT;
	struct PrimMem *mem = &GAME_TRACKER->backBuffer->primMem;
	RECT panel = {6, 6, 500, 204};
	char text[64];

	(void)menu;
	if (!s_snReplays.going)
	{
		SpecialReplays_Input(sdata->AnyPlayerTap);
	}
	if (s_snReplays.row < s_snReplays.first)
	{
		s_snReplays.first = s_snReplays.row;
	}
	else if (s_snReplays.row >= s_snReplays.first + SN_REPLAYS_SHOWN)
	{
		s_snReplays.first = s_snReplays.row - SN_REPLAYS_SHOWN + 1;
	}

	DecalFont_DrawLine("REPLAYS", 256, 11, FONT_BIG, JUSTIFY_CENTER | ORANGE);
	if (s_snReplays.count == 0)
	{
		DecalFont_DrawLine("NO RACES ON TAPE YET", 256, 96, FONT_SMALL, JUSTIFY_CENTER | WHITE);
		DecalFont_DrawLine("^ BACK", 256, 194, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
		RECTMENU_DrawInnerRect(&panel, 4, ot);
		return;
	}

	DecalFont_DrawLine("THE NEWEST 16 STAY, KEPT ONES TOO", 256, 30, FONT_SMALL, JUSTIFY_CENTER | PERIWINKLE);
	for (s32 line = 0; (line < SN_REPLAYS_SHOWN) && (s_snReplays.first + line < s_snReplays.count); line++)
	{
		const s32 row = s_snReplays.first + line;
		const s16 y = (s16)(SN_REPLAYS_Y + line * SN_REPLAYS_STEP);
		const struct SpecialNightsFileEntry *e = &s_snReplays.entry[row];
		// Its name is its date: 2026-12-28_21-14-05
		snprintf(text, sizeof(text), "%.2s.%.2s %.2s:%.2s", &e->name[8], &e->name[5], &e->name[11], &e->name[14]);
		DecalFont_DrawLine(text, 20, y, FONT_SMALL, e->keep ? LIME_GREEN : ORANGE);
		if (e->readable)
		{
			const s32 winner = SpecialReplays_AtPlace(&e->info, 0);
			snprintf(text, sizeof(text), "%.14s", SpecialNights_TrackName(e->info.level));
			DecalFont_DrawLine(text, 174, y, FONT_SMALL, WHITE);
			if (winner >= 0)
			{
				SpecialReplays_Short(text, SpecialReplays_Name(&e->info, winner));
				DecalFont_DrawLine(text, 492, y, FONT_SMALL, JUSTIFY_RIGHT | ((winner < e->info.humans) ? (PLAYER_BLUE + winner) : SILVER));
			}
		}
		else
		{
			DecalFont_DrawLine("ANOTHER VERSION", 174, y, FONT_SMALL, GRAY);
		}
		if (row == s_snReplays.row)
		{
			RECT rect = {14, (s16)(y - 1), 484, 10};
			CTR_Box_DrawClearBox(&rect, &GAME_MENU_HIGHLIGHT, TRANS_50_DECAL, ot, mem);
		}
	}
	if (s_snReplays.entry[s_snReplays.row].readable)
	{
		SpecialReplays_Details(&s_snReplays.entry[s_snReplays.row].info, SN_REPLAYS_Y + SN_REPLAYS_SHOWN * SN_REPLAYS_STEP + 8);
	}
	if (s_snReplays.messageTimer > 0)
	{
		s_snReplays.messageTimer--;
		DecalFont_DrawLine((char *)s_snReplays.message, 256, 194, FONT_SMALL, JUSTIFY_CENTER | RED);
	}
	else
	{
		DecalFont_DrawLine(s_snReplays.entry[s_snReplays.row].keep ? "* WATCH  @ BEST BITS  [ DROP  ^ BACK" : "* WATCH  @ BEST BITS  [ KEEP  ^ BACK", 256, 194,
		                   FONT_SMALL, JUSTIFY_CENTER | ORANGE);
	}
	RECTMENU_DrawInnerRect(&panel, 4, ot);
}

#endif
