#include <common.h>
#include <platform/native_screenshot.h>

// Special Nights: what a screenshot (F12) says about where it was taken (native builds only).

#if defined(CTR_NATIVE)

// "crash-cove-4p": the track and the number of players, for the file's name.
void SpecialNights_ScreenshotName(char *out, s32 outBytes)
{
	const struct GameTracker *gGT = GAME_TRACKER;
	const s32 level = SlopCup_LevelID(gGT->levelID);
	char name[32];
	s32 n = 0;

	SpecialNights_LightLevelName(level, name, sizeof(name));
	for (s32 i = 0; (name[i] != 0) && (n < outBytes - 4); i++)
	{
		const char c = name[i];

		if (((c >= '0') && (c <= '9')) || ((c >= 'a') && (c <= 'z')))
		{
			out[n++] = c;
		}
		else if ((c >= 'A') && (c <= 'Z'))
		{
			out[n++] = (char)(c - 'A' + 'a');
		}
		else if ((n > 0) && (out[n - 1] != '-') && (c != '\'') && (c != '.'))
		{
			out[n++] = '-';
		}
	}
	while ((n > 0) && (out[n - 1] == '-'))
	{
		n--;
	}
	snprintf(&out[n], (size_t)(outBytes - n), "%s%dp", (n > 0) ? "-" : "", (gGT->numPlyrCurrGame > 0) ? gGT->numPlyrCurrGame : 1);
}

// Where every camera stands, for finding the same spot again.
void SpecialNights_ScreenshotLog(void)
{
	const struct GameTracker *gGT = GAME_TRACKER;

	Platform_LogWarn("[CTR Native]   level %d, ray tracing %s\n", SlopCup_LevelID(gGT->levelID), NativeRt_IsEnabled() ? "on" : "off");
	for (s32 i = 0; (i < gGT->numPlyrCurrGame) && (i < 4); i++)
	{
		const struct PushBuffer *pb = &gGT->pushBuffer[i];

		Platform_LogWarn("[CTR Native]   camera %d at %d %d %d, turned %d %d %d, lens %d, view %d %d %d %d\n", i + 1, pb->pos.x, pb->pos.y, pb->pos.z,
		                 pb->rot.x, pb->rot.y, pb->rot.z, pb->distanceToScreen_PREV, pb->rect.x, pb->rect.y, pb->rect.w, pb->rect.h);
	}
}

// Says so on the screen for a moment.
void SpecialNights_DrawScreenshotNote(void)
{
	if (NativeScreenshot_JustTaken())
	{
		DecalFont_DrawLine("SCREENSHOT SAVED", 256, 200, FONT_SMALL, JUSTIFY_CENTER | WHITE);
	}
}

#endif
