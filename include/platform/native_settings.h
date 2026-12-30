#ifndef NATIVE_SETTINGS_H
#define NATIVE_SETTINGS_H

#include <ctr_types.h>

// NOTE: The settings of this PC, kept in graphics-settings.txt in the base
// folder: one "word value" line each. The game's SETTINGS screen and LIGHTING
// change them, and so does the launcher (tools/play.ps1). Options on the
// command line win for that start, and are not written to the file.

enum NativeSetting
{
	NATIVE_SETTING_RAY_TRACING,
	NATIVE_SETTING_NIGHT,
	NATIVE_SETTING_QUALITY, // enum NativeRtQualityMode
	NATIVE_SETTING_BOUNCES, // how many
	NATIVE_SETTING_SCALE,   // 0: fits the window
	NATIVE_SETTING_WIDESCREEN,
	NATIVE_SETTING_FULLSCREEN,
	NATIVE_SETTING_FRAME_RATE,
	NATIVE_SETTING_SNAPPING,
	NATIVE_SETTING_DITHERING,
	NATIVE_SETTING_RETAIL_KARTS,
	NATIVE_SETTING_RETAIL_TRACKS,
	NATIVE_SETTING_EFFECTS, // volumes in percent, -1: never set, the memory card's are used
	NATIVE_SETTING_MUSIC,
	NATIVE_SETTING_VOICES,
	NATIVE_SETTING_COUNT,
};

// At start: the file before the command line is looked at, and after that what
// the settings are, to tell what was changed since.
void NativeSettings_Load(void);
void NativeSettings_Started(void);

s32 NativeSettings_Get(enum NativeSetting setting);
// Takes effect at once; NativeSettings_Save keeps it.
void NativeSettings_Set(enum NativeSetting setting, s32 value);
b32 NativeSettings_Save(void);

#endif
