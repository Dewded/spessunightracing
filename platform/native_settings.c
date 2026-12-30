#include "platform/native_settings.h"

#include "platform/native_display.h"
#include "platform/native_hitch.h"
#include "platform/native_rt.h"

#include <macros.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NATIVE_SETTINGS_FILE "graphics-settings.txt"

global_variable const char *const s_settingsOnOff[] = {"off", "on", NULL};
global_variable const char *const s_settingsQuality[] = {"AUTO", "LOW", "MEDIUM", "HIGH", "MAX", NULL};
CTR_STATIC_ASSERT(len(s_settingsQuality) == NATIVE_RT_QUALITY_COUNT + 1);

struct NativeSettingInfo
{
	const char *word;
	const char *const *names; // NULL: a number
	s32 low, high;
};

global_variable const struct NativeSettingInfo s_settingsInfo[NATIVE_SETTING_COUNT] = {
    [NATIVE_SETTING_RAY_TRACING] = {"ray-tracing", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_NIGHT] = {"night", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_QUALITY] = {"quality", s_settingsQuality, 0, NATIVE_RT_QUALITY_COUNT - 1},
    [NATIVE_SETTING_BOUNCES] = {"bounces", NULL, 1, 64},
    [NATIVE_SETTING_SCALE] = {"scale", NULL, 0, NATIVE_DISPLAY_MAX_RENDER_SCALE},
    [NATIVE_SETTING_WIDESCREEN] = {"widescreen", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_FULLSCREEN] = {"fullscreen", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_FRAME_RATE] = {"frame-rate", NULL, 30, 120},
    [NATIVE_SETTING_SNAPPING] = {"vertex-snapping", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_DITHERING] = {"dithering", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_RETAIL_KARTS] = {"retail-karts", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_RETAIL_TRACKS] = {"retail-tracks", s_settingsOnOff, 0, 1},
    [NATIVE_SETTING_EFFECTS] = {"volume-effects", NULL, -1, 100},
    [NATIVE_SETTING_MUSIC] = {"volume-music", NULL, -1, 100},
    [NATIVE_SETTING_VOICES] = {"volume-voices", NULL, -1, 100},
};

global_variable struct
{
	s32 volume[3];
	s32 kept[NATIVE_SETTING_COUNT]; // in the file
	b32 has[NATIVE_SETTING_COUNT];
	s32 atStart[NATIVE_SETTING_COUNT];
	b32 changed[NATIVE_SETTING_COUNT];
} s_settings = {.volume = {-1, -1, -1}};

s32 NativeSettings_Get(enum NativeSetting setting)
{
	switch ((s32)setting)
	{
	case NATIVE_SETTING_RAY_TRACING:
		// The night turns it on for itself: that is not this setting's doing.
		return NativeRt_IsEnabled() && !NativeRt_IsEnabledByNight();
	case NATIVE_SETTING_NIGHT:
		// There is no night without ray tracing; saved as on, it would turn both on again.
		return NativeRt_GetNightMode() && (NativeRt_IsEnabled() || !NativeRt_IsAvailable());
	case NATIVE_SETTING_QUALITY:
		return NativeRt_GetQuality();
	case NATIVE_SETTING_BOUNCES:
		return NativeRt_BounceCount(NativeRt_GetBounceLevel());
	case NATIVE_SETTING_SCALE:
		return NativeDisplay_GetRenderScaleOverride();
	case NATIVE_SETTING_WIDESCREEN:
		return NativeDisplay_IsWidescreen();
	case NATIVE_SETTING_FULLSCREEN:
		return NativeDisplay_IsFullscreen();
	case NATIVE_SETTING_FRAME_RATE:
		return NativeDisplay_GetFrameRate();
	case NATIVE_SETTING_SNAPPING:
		return NativeDisplay_VertexSnapping();
	case NATIVE_SETTING_DITHERING:
		return NativeDisplay_Dithering();
	case NATIVE_SETTING_RETAIL_KARTS:
		return NativeDisplay_RetailKarts();
	case NATIVE_SETTING_RETAIL_TRACKS:
		return NativeDisplay_RetailTracks();
	case NATIVE_SETTING_EFFECTS:
	case NATIVE_SETTING_MUSIC:
	case NATIVE_SETTING_VOICES:
		return s_settings.volume[setting - NATIVE_SETTING_EFFECTS];
	default:
		return 0;
	}
}

internal void NativeSettings_Apply(enum NativeSetting setting, s32 value)
{
	const struct NativeSettingInfo *info = &s_settingsInfo[setting];
	value = (value < info->low) ? info->low : ((value > info->high) ? info->high : value);
	switch ((s32)setting)
	{
	case NATIVE_SETTING_RAY_TRACING:
		NativeRt_SetEnabled(value);
		break;
	case NATIVE_SETTING_NIGHT:
		NativeRt_SetNightMode(value);
		break;
	case NATIVE_SETTING_QUALITY:
		NativeRt_SetQuality(value);
		break;
	case NATIVE_SETTING_BOUNCES:
	{
		s32 level = 0;
		while ((level + 1 < NATIVE_RT_BOUNCE_LEVELS) && (NativeRt_BounceCount(level + 1) <= value))
		{
			level++;
		}
		NativeRt_SetBounceLevel(level);
		break;
	}
	case NATIVE_SETTING_SCALE:
		NativeDisplay_SetRenderScale(value);
		break;
	case NATIVE_SETTING_WIDESCREEN:
		NativeDisplay_SetWidescreen(value);
		break;
	case NATIVE_SETTING_FULLSCREEN:
		NativeDisplay_SetFullscreen(value);
		break;
	case NATIVE_SETTING_FRAME_RATE:
		NativeDisplay_SetFrameRate(value);
		break;
	case NATIVE_SETTING_SNAPPING:
		NativeDisplay_SetVertexSnapping(value);
		break;
	case NATIVE_SETTING_DITHERING:
		NativeDisplay_SetDithering(value);
		break;
	case NATIVE_SETTING_RETAIL_KARTS:
		NativeDisplay_SetRetailKarts(value);
		break;
	case NATIVE_SETTING_RETAIL_TRACKS:
		NativeDisplay_SetRetailTracks(value);
		break;
	case NATIVE_SETTING_EFFECTS:
	case NATIVE_SETTING_MUSIC:
	case NATIVE_SETTING_VOICES:
		s_settings.volume[setting - NATIVE_SETTING_EFFECTS] = value;
		break;
	default:
		break;
	}
}

void NativeSettings_Set(enum NativeSetting setting, s32 value)
{
	NativeSettings_Apply(setting, value);
	s_settings.changed[setting] = true;
}

internal void NativeSettings_ReadLine(const char *line)
{
	char word[32];
	char text[32];
	if (sscanf(line, "%31s %31s", word, text) != 2)
	{
		return;
	}
	for (s32 i = 0; i < NATIVE_SETTING_COUNT; i++)
	{
		const struct NativeSettingInfo *info = &s_settingsInfo[i];
		if (strcmp(word, info->word) != 0)
		{
			continue;
		}
		char *end = NULL;
		s32 value = (s32)strtol(text, &end, 10);
		b32 known = (info->names == NULL) && (end != text) && (*end == 0);
		for (s32 n = 0; (info->names != NULL) && (info->names[n] != NULL) && !known; n++)
		{
			known = strcmp(text, info->names[n]) == 0;
			value = n;
		}
		if (known && (value >= info->low) && (value <= info->high))
		{
			s_settings.kept[i] = value;
			s_settings.has[i] = true;
		}
	}
}

void NativeSettings_Load(void)
{
	char line[256];
	FILE *file = fopen(NATIVE_SETTINGS_FILE, "rb");
	if (file == NULL)
	{
		return;
	}
	while (fgets(line, sizeof(line), file) != NULL)
	{
		NativeSettings_ReadLine(line);
	}
	fclose(file);
	for (s32 i = 0; i < NATIVE_SETTING_COUNT; i++)
	{
		if (s_settings.has[i])
		{
			NativeSettings_Apply((enum NativeSetting)i, s_settings.kept[i]);
		}
	}
}

void NativeSettings_Started(void)
{
	for (s32 i = 0; i < NATIVE_SETTING_COUNT; i++)
	{
		s_settings.atStart[i] = NativeSettings_Get((enum NativeSetting)i);
	}
}

b32 NativeSettings_Save(void)
{
	FILE *file = fopen(NATIVE_SETTINGS_FILE, "wb");
	NativeHitch_Note("the settings were saved");
	if (file == NULL)
	{
		return false;
	}
	fprintf(file, "# This PC's settings. Written by the game: main menu, SETTINGS.\n");
	for (s32 i = 0; i < NATIVE_SETTING_COUNT; i++)
	{
		const struct NativeSettingInfo *info = &s_settingsInfo[i];
		const s32 value = NativeSettings_Get((enum NativeSetting)i);
		// Keys flip some of them too. What only the command line asked for stays out of the file.
		if (s_settings.changed[i] || (value != s_settings.atStart[i]))
		{
			s_settings.changed[i] = true;
			s_settings.kept[i] = value;
			s_settings.has[i] = true;
		}
		if (!s_settings.has[i])
		{
			continue;
		}
		if (info->names != NULL)
		{
			fprintf(file, "%s %s\n", info->word, info->names[s_settings.kept[i]]);
		}
		else
		{
			fprintf(file, "%s %d\n", info->word, s_settings.kept[i]);
		}
	}
	const b32 ok = ferror(file) == 0;
	return (fclose(file) == 0) && ok;
}
