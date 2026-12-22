#include <common.h>

// Special Nights: the "NIGHT ON" / "NIGHT OFF" toggle (native builds only).
//
// One menu row, in the main menu under SPESSU STATS and near the bottom of every
// race and battle pause menu, above LIGHTING (see SpecialNightsLighting.c). Selecting it flips Spessu Night: the ray-traced
// renderer at night, with a moon, kart headlights and glowing pickups. The RT
// renderer turns on with it (and off again with it, if it was off before).
// The row's label shows the current state; the menu stays open.

#if defined(CTR_NATIVE)
#include <platform/native_rt.h>

// Unused "na" slot in every language file; it becomes the row label. Keep the
// label short: the main menu box grows with its widest row and covers the logo.
#define SN_NIGHT_LNG_ROW   LNG_NA_242
#define SN_NIGHT_MAX_PAUSE 11

global_variable struct MenuRow s_snNightPauseRows[SN_NIGHT_MAX_PAUSE];

void SpecialNights_RefreshNightLabel(void)
{
	if ((GAME_LANGUAGE_STRINGS != NULL) && (GAME_LANGUAGE_STRING_COUNT > SN_NIGHT_LNG_ROW))
	{
		GAME_LANGUAGE_STRINGS[SN_NIGHT_LNG_ROW] = NativeRt_GetNightMode() ? "NIGHT ON" : "NIGHT OFF";
	}
}

s32 SpecialNights_NightRowString(void)
{
	return SN_NIGHT_LNG_ROW;
}

b32 SpecialNights_IsNightRow(s32 stringIndex)
{
	return stringIndex == SN_NIGHT_LNG_ROW;
}

void SpecialNights_ToggleNight(void)
{
	NativeRt_SetNightMode(!NativeRt_GetNightMode());
	SpecialNights_RefreshNightLabel();
}

// Retail pause rows with the night and lighting rows added at the bottom; up and down wrap.
internal void SpecialNights_AppendPauseRows(struct MenuRow *out, const struct MenuRow *retail, s32 maxRows)
{
	const s32 extra[] = {SN_NIGHT_LNG_ROW, SpecialNights_LightingRowString()};
	const s32 numExtra = (s32)(sizeof(extra) / sizeof(extra[0]));
	s32 count = 0;

	while ((count < maxRows - numExtra - 1) && (retail[count].stringIndex != RECTMENU_STRING_NONE))
	{
		out[count] = retail[count];
		count++;
	}

	if (count == 0)
	{
		out[0] = retail[0];
		return;
	}

	for (s32 i = 0; i < numExtra; i++)
	{
		out[count - 1].rowOnPressDown = (char)count;
		out[count].stringIndex = (s16)extra[i];
		out[count].rowOnPressUp = (char)(count - 1);
		out[count].rowOnPressDown = 0;
		out[count].rowOnPressLeft = (char)count;
		out[count].rowOnPressRight = (char)count;
		count++;
	}
	out[0].rowOnPressUp = (char)(count - 1);
	out[count].stringIndex = RECTMENU_STRING_NONE;
}

struct RectMenu *SpecialNights_PauseMenu(struct RectMenu *menu)
{
	const struct MenuRow *retail = NULL;

	if (menu == &data.menuArcadeRace)
	{
		retail = data.rowsArcadeRace;
	}
	else if (menu == &data.menuArcadeCup)
	{
		retail = data.rowsArcadeCup;
	}
	else if (menu == &data.menuBattle)
	{
		retail = data.rowsBattle;
	}
	else if (menu == &data.menuAdvRace)
	{
		retail = data.rowsAdvRace;
	}
	else if (menu == &data.menuAdvCup)
	{
		retail = data.rowsAdvCup;
	}

	// The adventure hub's pause screen has its own page layout; it keeps the retail rows.
	if (retail != NULL)
	{
		SpecialNights_RefreshNightLabel();
		SpecialNights_AppendPauseRows(s_snNightPauseRows, retail, SN_NIGHT_MAX_PAUSE);
		menu->rows = s_snNightPauseRows;
	}

	return menu;
}

#endif
