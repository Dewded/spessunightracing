#include <common.h>

// Special Nights: the SETTINGS screen of the main menu (native builds only).
//
// Pages for what belongs to this PC (GRAPHICS, SOUND) and to each track (TRACKS:
// how it is lit, the same settings as LIGHTING in the pause menu), on a panel
// over a live picture: a kart lapping a track (see SlopCup/SlopCupShow.c), one of
// ours or, on the TRACKS page, any of the disc's. A change shows there at once. Leaving saves, to
// graphics-settings.txt (see platform/native_settings.h) and track-lighting.txt
// (see SpecialNightsLighting.c).
//
// Another page takes a name, a list of rows in s_snSetPages, and what its rows
// do in the three functions under "Rows".

#if defined(CTR_NATIVE)
#include <platform/native_display.h>
#include <platform/native_rt.h>
#include <platform/native_settings.h>

// Unused slot in every language file; it becomes the main menu row's label.
#define SN_SET_LNG_ROW     LNG_UNUSED_014

#define SN_SET_PANEL_W     262
#define SN_SET_PANEL_Y     5
#define SN_SET_ROW_Y0      27
#define SN_SET_ROW_STEP    10
#define SN_SET_FULL_STEP   9 // on a page with this many rows or more:
#define SN_SET_FULL_ROWS   16
#define SN_SET_SECTION_GAP 14
#define SN_SET_HELP_Y      200
#define SN_SET_HOLD_FIRST  12 // frames a direction is held before it repeats
#define SN_SET_HOLD_NEXT   2
#define SN_SET_REST        8 // frames on a track before it is loaded: others may be passed on the way

enum SpecialNightsSetPageId
{
	SN_SET_PAGE_GRAPHICS,
	SN_SET_PAGE_SOUND,
	SN_SET_PAGE_TRACKS,
	SN_SET_PAGE_COUNT,
};

enum SpecialNightsSetRow
{
	SN_SET_ROW_RT,
	SN_SET_ROW_NIGHT,
	SN_SET_ROW_BOUNCES,
	SN_SET_ROW_SCALE,
	SN_SET_ROW_SHAPE,
	SN_SET_ROW_FULLSCREEN,
	SN_SET_ROW_FRAME_RATE,
	SN_SET_ROW_SNAPPING,
	SN_SET_ROW_DITHERING,
	SN_SET_ROW_TIMINGS,
	SN_SET_ROW_KARTS,
	SN_SET_ROW_TRACKS,
	SN_SET_ROW_EFFECTS,
	SN_SET_ROW_MUSIC,
	SN_SET_ROW_VOICES,
	SN_SET_ROW_TRACK,
	SN_SET_ROW_COUNT,
	SN_SET_ROW_LIGHT = 0x80, // from here on: a row of the LIGHTING editor
};

struct SpecialNightsSetRowInfo
{
	const char *section; // written above it
	const char *label;
	const char *help;
};

global_variable const struct SpecialNightsSetRowInfo s_snSetRows[SN_SET_ROW_COUNT] = {
    [SN_SET_ROW_RT] = {"LIGHT", "RAY TRACING", "AUTO KEEPS THE FRAME RATE UP"},
    [SN_SET_ROW_NIGHT] = {NULL, "NIGHT", "MOONLIGHT AND HEADLIGHTS"},
    [SN_SET_ROW_BOUNCES] = {NULL, "LIGHT BOUNCES", "MORE FILLS THE SHADE, AND COSTS TIME"},
    [SN_SET_ROW_SCALE] = {"PICTURE", "SHARPNESS", "TIMES THE ORIGINAL. AUTO FITS THE WINDOW"},
    [SN_SET_ROW_SHAPE] = {NULL, "SHAPE", "4:3 IS THE ORIGINAL PICTURE"},
    [SN_SET_ROW_FULLSCREEN] = {NULL, "FULLSCREEN", "F11 DOES THE SAME"},
    [SN_SET_ROW_FRAME_RATE] = {NULL, "FRAME RATE", "30 IS THE ORIGINAL. IT PLAYS THE SAME"},
    [SN_SET_ROW_SNAPPING] = {NULL, "VERTEX SNAPPING", "CORNERS JUMP BY WHOLE PIXELS, AS ON THE PS1"},
    [SN_SET_ROW_DITHERING] = {NULL, "DITHERING", "THE DOT PATTERN OF THE PS1"},
    [SN_SET_ROW_TIMINGS] = {NULL, "FRAME TIMES", "MILLISECONDS ON SCREEN, IN RACES TOO"},
    [SN_SET_ROW_KARTS] = {"SPLIT SCREEN", "KART MODELS", "FOR 2 TO 4 PLAYERS, FROM THE NEXT RACE"},
    [SN_SET_ROW_TRACKS] = {NULL, "TRACK DETAIL", "FOR 2 TO 4 PLAYERS, FROM THE NEXT RACE"},
    [SN_SET_ROW_EFFECTS] = {"VOLUME", "EFFECTS", ""},
    [SN_SET_ROW_MUSIC] = {NULL, "MUSIC", ""},
    [SN_SET_ROW_VOICES] = {NULL, "VOICES", ""},
    [SN_SET_ROW_TRACK] = {NULL, "", "LEFT AND RIGHT: ANOTHER TRACK"},
};

global_variable const u8 s_snSetGraphics[] = {SN_SET_ROW_RT,        SN_SET_ROW_NIGHT,      SN_SET_ROW_BOUNCES,    SN_SET_ROW_SCALE,
                                              SN_SET_ROW_SHAPE,     SN_SET_ROW_FULLSCREEN, SN_SET_ROW_FRAME_RATE, SN_SET_ROW_SNAPPING,
                                              SN_SET_ROW_DITHERING, SN_SET_ROW_TIMINGS,    SN_SET_ROW_KARTS,      SN_SET_ROW_TRACKS};
global_variable const u8 s_snSetSound[] = {SN_SET_ROW_EFFECTS, SN_SET_ROW_MUSIC, SN_SET_ROW_VOICES};
global_variable const u8 s_snSetTracks[] = {
    SN_SET_ROW_TRACK,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_TIME,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_ANGLE,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_HEIGHT,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_SHADOWS,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_DEPTH,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_SOFT,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_SUN,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_SKY,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_WARMTH,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_MINIMUM,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_BOUNCE,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_GLOW,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_LAMPS,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_FINDER,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_HEADLIGHTS,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_UNDO,
    SN_SET_ROW_LIGHT + SN_LIGHT_ROW_RESET,
};

struct SpecialNightsSetPage
{
	const char *name;
	const u8 *rows;
	s32 count;
};

global_variable const struct SpecialNightsSetPage s_snSetPages[SN_SET_PAGE_COUNT] = {
    [SN_SET_PAGE_GRAPHICS] = {"GRAPHICS", s_snSetGraphics, (s32)len(s_snSetGraphics)},
    [SN_SET_PAGE_SOUND] = {"SOUND", s_snSetSound, (s32)len(s_snSetSound)},
    [SN_SET_PAGE_TRACKS] = {"TRACKS", s_snSetTracks, (s32)len(s_snSetTracks)},
};

enum SpecialNightsSetState
{
	SN_SET_CLOSED,
	SN_SET_OPENING, // the panel shows while the track is being built
	SN_SET_OPEN,
	SN_SET_CLOSING,
	SN_SET_LEAVE,
};

global_variable struct
{
	s32 state;
	s32 frames; // in this state
	s32 page;
	s32 at[SN_SET_PAGE_COUNT]; // the chosen row of each page
	s32 track;                 // on the TRACKS page
	s32 wanted;                // the track that is to be in the picture
	s32 shown;                 // and the one that is
	s32 tried;                 // the last one that was to be opened: once is enough if it fails
	s32 rest;                  // frames since the last step to another track
	s32 held;                  // frames a direction has been held
	b32 paused;
	b32 saveFailed;
	b32 soundSet;
} s_snSet = {.track = SLOP_LEVEL_ID, .wanted = SLOP_LEVEL_ID, .shown = SLOP_LEVEL_ID};

global_variable struct RectMenu s_snSetMenu = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = SpecialNights_SettingsMenuProc,
};

// ---------------------------------------------------------------------------
// Main menu row

void SpecialNights_NameSettingsRow(void)
{
	if ((GAME_LANGUAGE_STRINGS != NULL) && (GAME_LANGUAGE_STRING_COUNT > SN_SET_LNG_ROW))
	{
		GAME_LANGUAGE_STRINGS[SN_SET_LNG_ROW] = "SETTINGS";
	}
}

s32 SpecialNights_SettingsRowString(void)
{
	return SN_SET_LNG_ROW;
}

b32 SpecialNights_IsSettingsRow(s32 stringIndex)
{
	return stringIndex == SN_SET_LNG_ROW;
}

struct RectMenu *SpecialNights_SettingsMenu(void)
{
	return &s_snSetMenu;
}

// ---------------------------------------------------------------------------
// Sound. The memory card has the volumes too; these win once they are set.

void SpecialNights_ApplyVolumes(void)
{
	for (s32 i = 0; i < 3; i++)
	{
		const s32 percent = NativeSettings_Get((enum NativeSetting)(NATIVE_SETTING_EFFECTS + i));
		if (percent >= 0)
		{
			howl_VolumeSet(i, (u8)((percent * 255 + 50) / 100));
		}
	}
}

internal s32 SpecialNights_VolumePercent(s32 type)
{
	return ((howl_VolumeGet(type) & 0xff) * 100 + 127) / 255;
}

// The pause menu's sliders were moved, or not.
void SpecialNights_KeepVolumes(void)
{
	b32 moved = false;
	for (s32 i = 0; i < 3; i++)
	{
		const enum NativeSetting setting = (enum NativeSetting)(NATIVE_SETTING_EFFECTS + i);
		const s32 percent = SpecialNights_VolumePercent(i);
		if (NativeSettings_Get(setting) != percent)
		{
			NativeSettings_Set(setting, percent);
			moved = true;
		}
	}
	if (moved)
	{
		NativeSettings_Save();
	}
}

// ---------------------------------------------------------------------------
// Ray tracing: off, then how finely (the LIGHTING editor has the same row)

void SpecialNights_StepRayTracing(s32 direction)
{
	const s32 count = NATIVE_RT_QUALITY_COUNT + 1;
	const s32 now = NativeRt_IsEnabled() ? NativeRt_GetQuality() + 1 : 0;
	const s32 next = (now + direction + count) % count;

	if (!NativeRt_IsAvailable())
	{
		return;
	}
	if ((now == 0) || (next == 0))
	{
		NativeSettings_Set(NATIVE_SETTING_RAY_TRACING, next != 0);
	}
	// Off by way of MAX: AUTO again, for when night or PageUp turns it on.
	NativeSettings_Set(NATIVE_SETTING_QUALITY, (next != 0) ? next - 1 : NATIVE_RT_QUALITY_AUTO);
}

const char *SpecialNights_RayTracingName(void)
{
	static const char *const s_names[NATIVE_RT_QUALITY_COUNT] = {"AUTO", "LOW", "MEDIUM", "HIGH", "MAX"};
	return NativeRt_IsEnabled() ? s_names[NativeRt_GetQuality()] : "OFF";
}

// ---------------------------------------------------------------------------
// Rows

internal s32 SpecialNights_SetRow(void)
{
	return s_snSetPages[s_snSet.page].rows[s_snSet.at[s_snSet.page]];
}

// The tracks in the order of the TRACKS page: the Slop Cup's, the race and
// battle tracks, the hubs, the title screen.
internal s32 SpecialNights_NextTrack(s32 track, s32 direction)
{
	const s32 last = CITADEL_CITY + SLOP_COURSES + 1, count = last + 1;
	s32 at = SlopCup_IsLevel(track) ? (track - SLOP_LEVEL_ID) : ((track == MAIN_MENU_LEVEL) ? last : track + SLOP_COURSES);
	at = (at + direction + count) % count;
	return (at < SLOP_COURSES) ? (SLOP_LEVEL_ID + at) : ((at == last) ? MAIN_MENU_LEVEL : at - SLOP_COURSES);
}

// Whether a row does anything as things are.
internal b32 SpecialNights_SetRowWorks(s32 row)
{
	if (row >= SN_SET_ROW_LIGHT)
	{
		return NativeRt_IsEnabled() || ((row == SN_SET_ROW_LIGHT + SN_LIGHT_ROW_TIME) && NativeRt_IsAvailable());
	}
	switch (row)
	{
	case SN_SET_ROW_RT:
	case SN_SET_ROW_NIGHT:
		return NativeRt_IsAvailable();
	case SN_SET_ROW_BOUNCES:
		return NativeRt_IsEnabled();
	default:
		return true;
	}
}

internal void SpecialNights_StepSetRow(s32 row, s32 direction)
{
	if (row >= SN_SET_ROW_LIGHT)
	{
		if (SpecialNights_IsLightAction(row - SN_SET_ROW_LIGHT))
		{
			SpecialNights_LightAction(GAME_TRACKER, row - SN_SET_ROW_LIGHT);
		}
		else
		{
			SpecialNights_StepLightRow(row - SN_SET_ROW_LIGHT, direction);
		}
		return;
	}
	switch (row)
	{
	case SN_SET_ROW_TRACK:
		s_snSet.track = SpecialNights_NextTrack(s_snSet.track, direction);
		SpecialNights_LightAsTrack(s_snSet.track);
		s_snSet.rest = 0;
		// All but the title screen.
		s_snSet.wanted = (SlopCup_IsLevel(s_snSet.track) || SpecialNights_IsDiscTrack(s_snSet.track)) ? s_snSet.track : s_snSet.shown;
		break;
	case SN_SET_ROW_RT:
		SpecialNights_StepRayTracing(direction);
		break;
	case SN_SET_ROW_NIGHT:
	{
		// With ray tracing turned off it is never night; asking for it turns it on again.
		const b32 night = NativeRt_NightActive();
		NativeSettings_Set(NATIVE_SETTING_NIGHT, false);
		NativeSettings_Set(NATIVE_SETTING_NIGHT, !night);
		SpecialNights_RefreshNightLabel();
		break;
	}
	case SN_SET_ROW_BOUNCES:
	{
		const s32 level = NativeRt_GetBounceLevel() + direction;
		if ((level >= 0) && (level < NATIVE_RT_BOUNCE_LEVELS))
		{
			NativeSettings_Set(NATIVE_SETTING_BOUNCES, NativeRt_BounceCount(level));
		}
		break;
	}
	case SN_SET_ROW_SCALE:
	{
		const s32 count = NATIVE_DISPLAY_MAX_RENDER_SCALE + 1;
		NativeSettings_Set(NATIVE_SETTING_SCALE, (NativeSettings_Get(NATIVE_SETTING_SCALE) + direction + count) % count);
		break;
	}
	case SN_SET_ROW_SHAPE:
		NativeSettings_Set(NATIVE_SETTING_WIDESCREEN, !NativeSettings_Get(NATIVE_SETTING_WIDESCREEN));
		break;
	case SN_SET_ROW_FULLSCREEN:
		NativeSettings_Set(NATIVE_SETTING_FULLSCREEN, !NativeSettings_Get(NATIVE_SETTING_FULLSCREEN));
		break;
	case SN_SET_ROW_FRAME_RATE:
	{
		// 30, 60, 120, and round again.
		const s32 rate = NativeSettings_Get(NATIVE_SETTING_FRAME_RATE);
		NativeSettings_Set(NATIVE_SETTING_FRAME_RATE, (direction > 0) ? ((rate >= 120) ? 30 : rate * 2) : ((rate <= 30) ? 120 : rate / 2));
		break;
	}
	case SN_SET_ROW_SNAPPING:
		NativeSettings_Set(NATIVE_SETTING_SNAPPING, !NativeSettings_Get(NATIVE_SETTING_SNAPPING));
		break;
	case SN_SET_ROW_DITHERING:
		NativeSettings_Set(NATIVE_SETTING_DITHERING, !NativeSettings_Get(NATIVE_SETTING_DITHERING));
		break;
	case SN_SET_ROW_KARTS:
		NativeSettings_Set(NATIVE_SETTING_RETAIL_KARTS, !NativeSettings_Get(NATIVE_SETTING_RETAIL_KARTS));
		break;
	case SN_SET_ROW_TRACKS:
		NativeSettings_Set(NATIVE_SETTING_RETAIL_TRACKS, !NativeSettings_Get(NATIVE_SETTING_RETAIL_TRACKS));
		break;
	case SN_SET_ROW_TIMINGS:
		SpecialNights_ShowTimings(!SpecialNights_TimingsShown());
		break;
	case SN_SET_ROW_EFFECTS:
	case SN_SET_ROW_MUSIC:
	case SN_SET_ROW_VOICES:
	{
		// In fives.
		const s32 type = row - SN_SET_ROW_EFFECTS;
		s32 percent = ((SpecialNights_VolumePercent(type) + 2) / 5 + direction) * 5;
		percent = (percent < 0) ? 0 : ((percent > 100) ? 100 : percent);
		NativeSettings_Set((enum NativeSetting)(NATIVE_SETTING_EFFECTS + type), percent);
		howl_VolumeSet(type, (u8)((percent * 255 + 50) / 100));
		break;
	}
	default:
		break;
	}
}

internal void SpecialNights_SetRowValue(s32 row, char *out, s32 outBytes)
{
	const char *text = "";
	if (row >= SN_SET_ROW_LIGHT)
	{
		struct NativeRtLook look;
		NativeRt_GetLook(s_snLight.level, NativeRt_GetNightMode(), &look);
		SpecialNights_LightRowValue(row - SN_SET_ROW_LIGHT, &look, out, outBytes);
		return;
	}
	switch (row)
	{
	case SN_SET_ROW_RT:
		text = SpecialNights_RayTracingName();
		break;
	case SN_SET_ROW_NIGHT:
		text = NativeRt_NightActive() ? "ON" : "OFF";
		break;
	case SN_SET_ROW_BOUNCES:
		snprintf(out, (size_t)outBytes, "%d", NativeRt_BounceCount(NativeRt_GetBounceLevel()));
		return;
	case SN_SET_ROW_SCALE:
	{
		const s32 scale = NativeSettings_Get(NATIVE_SETTING_SCALE);
		snprintf(out, (size_t)outBytes, (scale == 0) ? "AUTO %dX" : "%dX", (scale == 0) ? NativeDisplay_GetRenderScale() : scale);
		return;
	}
	case SN_SET_ROW_SHAPE:
		text = NativeDisplay_IsWidescreen() ? "16:9" : "4:3";
		break;
	case SN_SET_ROW_FULLSCREEN:
		text = NativeDisplay_IsFullscreen() ? "ON" : "OFF";
		break;
	case SN_SET_ROW_FRAME_RATE:
		snprintf(out, (size_t)outBytes, "%d", (int)NativeDisplay_GetFrameRate());
		return;
	case SN_SET_ROW_SNAPPING:
		text = NativeDisplay_VertexSnapping() ? "ON" : "OFF";
		break;
	case SN_SET_ROW_DITHERING:
		text = NativeDisplay_Dithering() ? "ON" : "OFF";
		break;
	case SN_SET_ROW_KARTS:
		text = NativeDisplay_RetailKarts() ? "RETAIL" : "FULL";
		break;
	case SN_SET_ROW_TRACKS:
		text = NativeDisplay_RetailTracks() ? "RETAIL" : "FULL";
		break;
	case SN_SET_ROW_TIMINGS:
		text = SpecialNights_TimingsShown() ? "ON" : "OFF";
		break;
	case SN_SET_ROW_EFFECTS:
	case SN_SET_ROW_MUSIC:
	case SN_SET_ROW_VOICES:
		snprintf(out, (size_t)outBytes, "%d%%", SpecialNights_VolumePercent(row - SN_SET_ROW_EFFECTS));
		return;
	default:
		break;
	}
	snprintf(out, (size_t)outBytes, "%s", text);
}

// ---------------------------------------------------------------------------
// The screen

internal s32 SpecialNights_SetPanelLeft(void)
{
	return 8 - NativeDisplay_GetSideExtension(512);
}

// What there is to say about the chosen row.
internal const char *SpecialNights_SetHelp(s32 row)
{
	if (!SpecialNights_SetRowWorks(row))
	{
		return NativeRt_IsAvailable() ? "NEEDS RAY TRACING" : "NOT WITH THIS GRAPHICS CARD";
	}
	if (row < SN_SET_ROW_LIGHT)
	{
		return s_snSetRows[row].help;
	}
	if (row == SN_SET_ROW_LIGHT + SN_LIGHT_ROW_TIME)
	{
		return "DAY AND NIGHT HAVE SETTINGS OF THEIR OWN";
	}
	if (s_snSet.track == s_snSet.shown)
	{
		return "";
	}
	return (s_snSet.track == s_snSet.wanted) ? "ANOTHER TRACK IN THIS ONE'S LIGHT" : "THE TITLE SCREEN'S LIGHT, SEEN ON A TRACK";
}

// Text on a dark strip: what is behind it moves. at: its middle, or its right end.
internal void SpecialNights_DrawSetNote(const char *text, s32 at, s32 y, b32 middle, s32 color)
{
	struct GameTracker *gGT = GAME_TRACKER;
	const s32 width = DecalFont_GetLineWidth((char *)text, FONT_SMALL);
	Color shade = {0};
	RECT rect = {(s16)(at - (middle ? width / 2 : width) - 5), (s16)(y - 2), (s16)(width + 9), 11};
	if (text[0] == 0)
	{
		return;
	}
	DecalFont_DrawLine((char *)text, (s16)at, (s16)y, FONT_SMALL, (s16)((middle ? JUSTIFY_CENTER : JUSTIFY_RIGHT) | color));
	// 0 is half of what is there and half of the color; the menus' bar adds up (1).
	CTR_Box_DrawClearBox(&rect, &shade, 0, gGT->backBuffer->otMem.uiOT, &gGT->backBuffer->primMem);
}

internal void SpecialNights_DrawSettings(void)
{
	struct GameTracker *gGT = GAME_TRACKER;
	u32 *ot = gGT->backBuffer->otMem.uiOT;
	const struct SpecialNightsSetPage *page = &s_snSetPages[s_snSet.page];
	const s32 step = (page->count >= SN_SET_FULL_ROWS) ? SN_SET_FULL_STEP : SN_SET_ROW_STEP;
	const s16 left = (s16)SpecialNights_SetPanelLeft();
	const s16 right = (s16)(left + SN_SET_PANEL_W), middle = (s16)(left + SN_SET_PANEL_W / 2);
	const s16 screenRight = (s16)(512 + NativeDisplay_GetSideExtension(512));
	const s32 chosen = SpecialNights_SetRow();
	char text[40];
	RECT rect;
	s32 y = SN_SET_ROW_Y0;
	s32 chosenY = y;

	// Text first: within one OT slot, later primitives are drawn underneath.
	DecalFont_DrawLine((char *)page->name, middle, SN_SET_PANEL_Y + 4, FONT_BIG, JUSTIFY_CENTER | ORANGE);
	DecalFont_DrawLine("L1", (s16)(left + 9), SN_SET_PANEL_Y + 8, FONT_SMALL, WHITE);
	DecalFont_DrawLine("R1", (s16)(right - 9), SN_SET_PANEL_Y + 8, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
	for (s32 i = 0; i < page->count; i++)
	{
		const s32 row = page->rows[i];
		const b32 works = SpecialNights_SetRowWorks(row);
		const char *section = (row < SN_SET_ROW_LIGHT) ? s_snSetRows[row].section : NULL;
		const char *label;
		s16 color = ORANGE;

		if (section != NULL)
		{
			y += (i > 0) ? SN_SET_SECTION_GAP - step : 0;
			DecalFont_DrawLine((char *)section, (s16)(left + 9), (s16)y, FONT_SMALL, PERIWINKLE);
			y += step;
		}
		chosenY = (row == chosen) ? y : chosenY;
		if (row == SN_SET_ROW_TRACK)
		{
			SpecialNights_LightLevelName(s_snSet.track, text, sizeof(text));
			text[18] = 0;
			DecalFont_DrawLine(text, middle, (s16)y, FONT_SMALL, JUSTIFY_CENTER | WHITE);
			y += step + 3;
			continue;
		}
		if (row >= SN_SET_ROW_LIGHT)
		{
			const struct SpecialNightsLightRowInfo *light = &s_snLightRows[row - SN_SET_ROW_LIGHT];
			label = NativeRt_GetNightMode() ? light->night : light->day;
			color = SpecialNights_IsLightAction(row - SN_SET_ROW_LIGHT) ? PERIWINKLE : ORANGE;
		}
		else
		{
			label = s_snSetRows[row].label;
		}
		SpecialNights_SetRowValue(row, text, sizeof(text));
		DecalFont_DrawLine((char *)label, (s16)(left + ((page->count >= SN_SET_FULL_ROWS) ? 9 : 20)), (s16)y, FONT_SMALL, works ? color : ORANGE_DARKENED);
		DecalFont_DrawLine(text, (s16)(right - 9), (s16)y, FONT_SMALL, (s16)(JUSTIFY_RIGHT | (works ? WHITE : ORANGE_DARKENED)));
		y += step;
	}

	if (s_snSet.saveFailed)
	{
		SpecialNights_DrawSetNote("COULD NOT SAVE THE SETTINGS", 256, SN_SET_HELP_Y, true, RED);
	}
	else
	{
		SpecialNights_DrawSetNote(SpecialNights_SetHelp(chosen), 256, SN_SET_HELP_Y, true, WHITE);
	}
	SpecialNights_DrawSetNote("^ BACK", screenRight - 12, 10, false, WHITE);
	if (s_snSet.state == SN_SET_OPENING)
	{
		DecalFont_DrawLine("LOADING THE TRACK", (s16)((right + screenRight) / 2), 100, FONT_SMALL, JUSTIFY_CENTER | WHITE);
	}
	else if (SlopCup_ShowIsOpen())
	{
		SpecialNights_DrawSetNote(s_snSet.paused ? "[ DRIVE ON" : "[ STOP", screenRight - 12, 21, false, WHITE);
		SpecialNights_DrawSetNote("L2/R2 PLACE", screenRight - 12, 32, false, WHITE);
	}

	rect.x = (s16)(left + 5);
	rect.y = (s16)(chosenY - 1);
	rect.w = SN_SET_PANEL_W - 10;
	rect.h = (s16)step;
	CTR_Box_DrawClearBox(&rect, &GAME_MENU_HIGHLIGHT, TRANS_50_DECAL, ot, &gGT->backBuffer->primMem);

	rect.x = left;
	rect.y = SN_SET_PANEL_Y;
	rect.w = SN_SET_PANEL_W;
	rect.h = (s16)(y + 5 - SN_SET_PANEL_Y);
	RECTMENU_DrawInnerRect(&rect, 4, ot);
}

void SpecialNights_SettingsInit(void)
{
	s_snSet.state = SN_SET_OPENING;
	s_snSet.frames = 0;
	s_snSet.held = 0;
	s_snSet.saveFailed = false;
}

// Rows that go on while a direction is held: those with many steps.
internal b32 SpecialNights_SetRowRuns(s32 row)
{
	if (row >= SN_SET_ROW_LIGHT)
	{
		const struct SpecialNightsLightRowInfo *info = &s_snLightRows[row - SN_SET_ROW_LIGHT];
		return info->high - info->low > 8;
	}
	return (row == SN_SET_ROW_TRACK) || (row == SN_SET_ROW_EFFECTS) || (row == SN_SET_ROW_MUSIC) || (row == SN_SET_ROW_VOICES);
}

internal void SpecialNights_SettingsInput(void)
{
	const u32 taps = sdata->AnyPlayerTap;
	const u32 sideways = sdata->AnyPlayerHold & (BTN_LEFT | BTN_RIGHT);
	const s32 row = SpecialNights_SetRow();

	if ((taps & (BTN_L1 | BTN_R1)) != 0)
	{
		s_snSet.page = (s_snSet.page + (((taps & BTN_R1) != 0) ? 1 : SN_SET_PAGE_COUNT - 1)) % SN_SET_PAGE_COUNT;
		s_snSet.held = 0;
		OtherFX_Play(1, 1);
		return;
	}
	if ((taps & (BTN_UP | BTN_DOWN)) != 0)
	{
		const s32 count = s_snSetPages[s_snSet.page].count;
		s_snSet.at[s_snSet.page] = (s_snSet.at[s_snSet.page] + (((taps & BTN_DOWN) != 0) ? 1 : count - 1)) % count;
		s_snSet.held = 0;
		OtherFX_Play(0, 1);
		return;
	}
	if ((taps & BTN_SQUARE_one) != 0)
	{
		s_snSet.paused = !s_snSet.paused;
		OtherFX_Play(1, 1);
	}
	if ((taps & (BTN_L2 | BTN_R2)) != 0)
	{
		SlopCup_ShowJump(((taps & BTN_R2) != 0) ? 1 : -1);
		OtherFX_Play(0, 1);
	}

	s_snSet.held = (SpecialNights_SetRowRuns(row) && (sideways != 0)) ? s_snSet.held + 1 : 0;
	const s32 pace = (row == SN_SET_ROW_TRACK) ? SN_SET_HOLD_NEXT * 3 : SN_SET_HOLD_NEXT;
	const b32 again = (s_snSet.held >= SN_SET_HOLD_FIRST) && ((s_snSet.held % pace) == 0);
	const u32 pressed = (taps & (BTN_LEFT | BTN_RIGHT | BTN_CROSS_one | BTN_CIRCLE)) | (again ? sideways : 0);
	if (pressed == 0)
	{
		return;
	}
	if (!SpecialNights_SetRowWorks(row))
	{
		OtherFX_Play(5, 1);
		return;
	}
	if ((row >= SN_SET_ROW_LIGHT) && SpecialNights_IsLightAction(row - SN_SET_ROW_LIGHT) && ((pressed & (BTN_CROSS_one | BTN_CIRCLE)) == 0))
	{
		return; // these take a press of the button
	}
	SpecialNights_StepSetRow(row, ((pressed & BTN_LEFT) != 0) ? -1 : 1);
	OtherFX_Play(SpecialNights_SetRowRuns(row) ? 0 : 1, 1);
}

void SpecialNights_SettingsMenuProc(struct RectMenu *menu)
{
	(void)menu;
	if (s_snSet.state == SN_SET_LEAVE)
	{
		s_snSet.state = SN_SET_CLOSED;
		RECTMENU_ClearInput();
		MM_JumpTo_Title_Returning();
		return;
	}
	if ((s_snSet.state != SN_SET_OPEN) && (s_snSet.state != SN_SET_OPENING))
	{
		return;
	}
	// The scene stands in for the track on the TRACKS page.
	SpecialNights_LightAsTrack((s_snSet.page == SN_SET_PAGE_TRACKS) ? s_snSet.track : s_snLight.level);
	if ((sdata->AnyPlayerTap & (BTN_TRIANGLE | BTN_START)) != 0)
	{
		// Night without ray tracing is no night, and would come back with the next start.
		if (NativeRt_GetNightMode() && !NativeRt_IsEnabled())
		{
			NativeSettings_Set(NATIVE_SETTING_NIGHT, false);
			SpecialNights_RefreshNightLabel();
		}
		s_snLight.graphicsDirty = true;
		if (SpecialNights_SaveLighting() || s_snSet.saveFailed)
		{
			OtherFX_Play(2, 1);
			RECTMENU_ClearInput();
			s_snSet.state = SN_SET_CLOSING;
			return;
		}
		// Say so once and stay; a second try leaves without the file.
		s_snSet.saveFailed = true;
		OtherFX_Play(5, 1);
	}
	SpecialNights_SettingsInput();
	SpecialNights_DrawSettings();
}

// The kart of the first player's last choice.
internal void SpecialNights_OpenShow(struct GameTracker *gGT)
{
	const s32 character = GAME_CHARACTER_IDS[0];
	struct Model *model = NULL;
	if ((character >= 0) && (character <= NITROS_OXIDE))
	{
		model = MM_Characters_GetModelByName(GAME_CHARACTER_METADATA[character].name_Debug);
		if (character == NITROS_OXIDE)
		{
			struct Model *oxide = SpecialNights_GetOxidePreviewModel();
			model = (oxide != NULL) ? oxide : model;
		}
	}
	if (SlopCup_ShowOpen(gGT, s_snSet.wanted, model, character != NITROS_OXIDE))
	{
		s_snSet.shown = s_snSet.wanted;
	}
	else if (!SlopCup_IsLevel(s_snSet.wanted))
	{
		// The log says why. One of ours stands in for it.
		s_snSet.shown = SLOP_LEVEL_ID;
		SlopCup_ShowOpen(gGT, SLOP_LEVEL_ID, model, character != NITROS_OXIDE);
	}
	s_snSet.tried = s_snSet.wanted;
}

// Around everything a frame draws: the track goes in and out again.
void SpecialNights_SettingsBeginFrame(struct GameTracker *gGT)
{
	if (!s_snSet.soundSet)
	{
		s_snSet.soundSet = true;
		SpecialNights_ApplyVolumes();
	}
	if (s_snSet.state == SN_SET_CLOSED)
	{
		return;
	}
	s_snSet.frames++;
	const b32 gone = ((gGT->gameMode1 & MAIN_MENU) == 0) || (sdata->Loading.stage != LOAD_IDLE) || (gGT->level1 == NULL);
	if (gone || (s_snSet.state == SN_SET_CLOSING))
	{
		SlopCup_ShowClose(gGT);
		s_snSet.state = gone ? SN_SET_CLOSED : SN_SET_LEAVE;
		return;
	}
	s_snSet.rest++;
	if ((s_snSet.state == SN_SET_OPEN) && (s_snSet.wanted != s_snSet.shown) && (s_snSet.wanted != s_snSet.tried) && (s_snSet.rest > SN_SET_REST))
	{
		SlopCup_ShowClose(gGT);
		s_snSet.state = SN_SET_OPENING;
		s_snSet.frames = 0;
	}
	if ((s_snSet.state == SN_SET_OPENING) && (s_snSet.frames > 3))
	{
		// The panel has been on the screen; building the track the first time takes a moment.
		SpecialNights_OpenShow(gGT);
		s_snSet.state = SN_SET_OPEN;
		s_snSet.paused = false;
	}
	const s32 panelRight = SpecialNights_SetPanelLeft() + SN_SET_PANEL_W;
	SlopCup_ShowBegin(gGT, (panelRight + 512 + NativeDisplay_GetSideExtension(512)) / 2, s_snSet.paused ? 0.0f : (float)gGT->elapsedTimeMS);
}

void SpecialNights_SettingsEndFrame(struct GameTracker *gGT)
{
	SlopCup_ShowEnd(gGT);
}

#endif
