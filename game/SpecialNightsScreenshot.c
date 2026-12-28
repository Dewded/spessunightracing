#include <common.h>
#include <platform/native_hitch.h>
#include <platform/native_screenshot.h>

// Special Nights: what a screenshot (F12) says about where it was taken (native builds only).

#if defined(CTR_NATIVE)

#define SN_SCREENSHOT_THINGS 60 // of one view, in the log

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

// What is drawn in one view, and where in it: 0 0 is its top left corner, 100 100 its bottom
// right one. That tells what a stray thing at the edge of the picture is.
internal void SpecialNights_ScreenshotThings(FILE *out, struct GameTracker *gGT, s32 view, const struct PushBuffer *pb)
{
	struct Instance *inst = (struct Instance *)LIST_GetFirstItem(&gGT->JitPools.instance.taken);
	s32 listed = 0;

	for (; (inst != NULL) && (listed < SN_SCREENSHOT_THINGS); inst = (struct Instance *)LIST_GetNextItem((struct Item *)inst))
	{
		const struct InstDrawPerPlayer *idpp = &INST_GETIDPP(inst)[view];
		const s32 *at = &idpp->mvp.t[0];

		if ((inst->model == NULL) || (idpp->pushBuffer != pb) || ((idpp->instFlags & DRAW_SUCCESSFUL) == 0) || (at[2] <= 0) || (pb->rect.w <= 0) ||
		    (pb->rect.h <= 0))
		{
			continue;
		}
		const float scale = (float)pb->distanceToScreen_PREV / (float)at[2];
		const s32 x = (s32)(50.0f + 100.0f * (float)at[0] * scale / (float)pb->rect.w);
		const s32 y = (s32)(50.0f + 100.0f * (float)at[1] * scale / (float)pb->rect.h);

		if ((x < -40) || (x > 140) || (y < -60) || (y > 160))
		{
			continue;
		}
		fprintf(out, "    %3d %3d, %5d away: %.15s (model %d, flags %x)\n", x, y, at[2], inst->model->name, inst->model->id, inst->flags);
		listed++;
	}
}

// Whose picture something is drawn into.
internal const char *SpecialNights_ScreenshotViewName(const struct GameTracker *gGT, const struct PushBuffer *pb)
{
	local_persist const char *const s_views[4] = {"view 1", "view 2", "view 3", "view 4"};

	for (s32 i = 0; i < 4; i++)
	{
		if (pb == &gGT->pushBuffer[i])
		{
			return s_views[i];
		}
	}
	return (pb == NULL) ? "none" : ((pb == &gGT->pushBuffer_UI) ? "HUD" : ((pb == &sdata->pushBuffer_DecalMP) ? "fruit picture" : "another one"));
}

// Everything that isn't drawn into the views of the players, wherever it ends up.
internal void SpecialNights_ScreenshotOthers(FILE *out, struct GameTracker *gGT)
{
	struct Instance *inst = (struct Instance *)LIST_GetFirstItem(&gGT->JitPools.instance.taken);

	for (; inst != NULL; inst = (struct Instance *)LIST_GetNextItem((struct Item *)inst))
	{
		const struct InstDrawPerPlayer *idpp = INST_GETIDPP(inst);
		const s32 *t = &inst->matrix.t[0];

		b32 drawn = false;
		for (s32 i = 0; (i < gGT->numPlyrCurrGame) && (i < 4); i++)
		{
			drawn |= idpp[i].pushBuffer != NULL;
		}
		if ((inst->model == NULL) || !drawn || (idpp[0].pushBuffer == &gGT->pushBuffer[0]))
		{
			continue;
		}
		fprintf(out, "    %.15s (model %d), flags %x, at %d %d %d, size %d %d %d\n", inst->model->name, inst->model->id, inst->flags, t[0], t[1], t[2],
		        inst->scale.x, inst->scale.y, inst->scale.z);
		for (s32 i = 0; (i < gGT->numPlyrCurrGame) && (i < 4); i++)
		{
			const struct PushBuffer *pb = idpp[i].pushBuffer;

			fprintf(out, "      %d: into %s, flags %x, drawn at %d %d %d", i + 1, SpecialNights_ScreenshotViewName(gGT, pb), idpp[i].instFlags,
			        idpp[i].mvp.t[0], idpp[i].mvp.t[1], idpp[i].mvp.t[2]);
			if (pb != NULL)
			{
				fprintf(out, ", %d %d %d %d, lens %d", pb->rect.x, pb->rect.y, pb->rect.w, pb->rect.h, pb->distanceToScreen_PREV);
			}
			fprintf(out, "\n");
		}
	}
}

// A text file for the picture: where every camera stands, for finding the same spot again, and
// what is where.
void SpecialNights_ScreenshotNotes(const char *path, const char *picture, const char *corner)
{
	struct GameTracker *gGT = GAME_TRACKER;
	FILE *out = fopen(path, "w");

	NativeHitch_Write();
	if (out == NULL)
	{
		Platform_LogError("[CTR Native] Can't write %s\n", path);
		return;
	}
	fprintf(out, "%s\nlevel %d, ray tracing %s, %d players, modes %x %x\n", picture, SlopCup_LevelID(gGT->levelID), NativeRt_IsEnabled() ? "on" : "off",
	        gGT->numPlyrCurrGame, gGT->gameMode1, gGT->gameMode2);
	fprintf(out, "\nsmall polygons at the top edge of view 1, and what shows the fruit picture\n%s", (corner[0] != 0) ? corner : "  none\n");
	fprintf(out, "\nnot in the players' views\n");
	SpecialNights_ScreenshotOthers(out, gGT);
	fprintf(out, "\nHUD, in %% of the picture\n");
	SpecialNights_ScreenshotThings(out, gGT, 0, &gGT->pushBuffer_UI);
	SpecialNights_ScreenshotThings(out, gGT, 0, (const struct PushBuffer *)(u32)sdata->ptrPushBufferUI);
	for (s32 i = 0; (i < gGT->numPlyrCurrGame) && (i < 4); i++)
	{
		const struct PushBuffer *pb = &gGT->pushBuffer[i];

		fprintf(out, "\ncamera %d at %d %d %d, turned %d %d %d, lens %d, view %d %d %d %d\n", i + 1, pb->pos.x, pb->pos.y, pb->pos.z, pb->rot.x, pb->rot.y,
		        pb->rot.z, pb->distanceToScreen_PREV, pb->rect.x, pb->rect.y, pb->rect.w, pb->rect.h);
		SpecialNights_ScreenshotThings(out, gGT, i, pb);
	}
	fclose(out);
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
