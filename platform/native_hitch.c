#include <common.h>

#include <SDL3/SDL.h>
#include <platform/native_beat.h>
#include <platform/native_hitch.h>
#include <platform/native_log.h>
#include <platform/native_pace.h>
#include <platform/native_rt.h>

#include <stdio.h>
#include <string.h>

#define NATIVE_HITCH_LINES   40
#define NATIVE_HITCH_PARTS   4
#define NATIVE_HITCH_LATE_MS 43.0 // a picture takes 33.4
#define NATIVE_HITCH_MORE_MS 0.7  // than usual, to be named
#define NATIVE_HITCH_START   45   // frames after loading, which are never even

struct NativeHitchLine
{
	s32 frame;
	float whole;
	float work;
	s32 part[NATIVE_HITCH_PARTS];
	float took[NATIVE_HITCH_PARTS];
	float usual[NATIVE_HITCH_PARTS];
	const char *note;
	s32 other; // the part without a name of its own that took the most, and how long
	float otherTook;
};

struct NativeHitch
{
	s32 level;
	s32 players;
	s32 frames;
	u64 last;
	s32 counted;
	s32 late;
	s32 slips; // pictures shown for a refresh or more too many
	s32 inStep;
	s32 between; // pictures shown between those of the game, and those it was too slow for
	s32 leftOut;
	u32 beats; // of the music, that the game was too late for, before the race
	s32 steps; // how often ray tracing changed its quality
	s32 step;
	float mostGpu;
	float mostAge; // of what Windows told of the screen, in seconds
	double work;
	float mostWork;
	float longest;
	float usual[NATIVE_PERF_BUCKET_COUNT];
	float most[NATIVE_PERF_BUCKET_COUNT];
	struct NativeHitchLine line[NATIVE_HITCH_LINES];
};

global_variable struct NativeHitch s_nativeHitch;
global_variable const char *s_nativeHitchNote[2]; // of this frame and the one before

void NativeHitch_Note(const char *what)
{
	s_nativeHitchNote[0] = what;
}

void NativeHitch_Between(s32 shown, s32 leftOut)
{
	s_nativeHitch.between += shown;
	s_nativeHitch.leftOut += leftOut;
}

// Those without a name hold others, or only wait.
internal const char *NativeHitch_Name(s32 bucket)
{
	switch (bucket)
	{
	case NATIVE_PERF_BUCKET_GAME_LOGIC:
		return "the race itself";
	case NATIVE_PERF_BUCKET_MAINFRAME_SETUP:
	case NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS:
	case NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL:
		return "effects";
	case NATIVE_PERF_BUCKET_MAINFRAME_HUD:
	case NATIVE_PERF_BUCKET_MAINFRAME_UI:
		return "HUD";
	case NATIVE_PERF_BUCKET_MAINFRAME_QUEUE_INSTANCES:
	case NATIVE_PERF_BUCKET_MAINFRAME_EXECUTE_INSTANCES:
		return "karts and things";
	case NATIVE_PERF_BUCKET_MAINFRAME_LEVEL_GEOMETRY:
		return "the track";
	case NATIVE_PERF_BUCKET_DRAW_OTAG_PARSE:
		return "sorting what is drawn";
	case NATIVE_PERF_BUCKET_DRAW_ALL_SPLITS:
		return "drawing";
	case NATIVE_PERF_BUCKET_RENDERER_BEGIN_SCENE:
		return "starting to draw";
	case NATIVE_PERF_BUCKET_FRAMEBUFFER_READBACK:
		return "reading the picture back";
	case NATIVE_PERF_BUCKET_SWAP_WINDOW:
		return "showing the picture";
	case NATIVE_PERF_BUCKET_AUDIO_VBLANK:
		return "music";
	case NATIVE_PERF_BUCKET_REPLAY_RECORD:
		return "recording the replay";
	case NATIVE_PERF_BUCKET_BETWEEN:
		return "the picture in between";
	case NATIVE_PERF_BUCKET_INPUT:
		return "controllers and window";
	case NATIVE_PERF_BUCKET_AUDIO_LOCK:
		return "waiting for the sound";
	case NATIVE_PERF_BUCKET_DISC_READ:
		return "reading the disc";
	case NATIVE_PERF_BUCKET_LIGHTING:
		return "ray tracing";
	case NATIVE_PERF_BUCKET_LIGHTING_SIZE:
		return "changing the ray tracing's quality";
	case NATIVE_PERF_BUCKET_DRAW_WAIT:
		return "waiting for the picture before";
	case NATIVE_PERF_BUCKET_DRAW_START:
		return "waking up the drawing thread";
	default:
		return NULL;
	}
}

internal void NativeHitch_Add(char *text, size_t size, const char *format, ...)
{
	const size_t used = strlen(text);
	va_list args;
	va_start(args, format);
	vsnprintf(text + used, size - used, format, args);
	va_end(args);
}

void NativeHitch_Write(void)
{
	struct NativeHitch *h = &s_nativeHitch;
	char text[900] = "";

	if (h->counted < 30)
	{
		return;
	}
	Platform_Log("[Frames] level %d, %d players: %d pictures, %d came late, the longest took %.0f ms. Work %.1f ms, at most %.1f\n", (int)h->level,
	             (int)h->players, (int)h->counted, (int)h->late, (double)h->longest, h->work / h->counted, (double)h->mostWork);
	if (NativePace_ScreenHz() > 0.0f)
	{
		Platform_Log("[Frames] screen %.2f Hz, in step with it for %d %% of them, %d stayed on it too long. Windows told of it at least every %.2f s\n",
		             (double)NativePace_ScreenHz(), (int)(h->inStep * 100 / h->counted), (int)h->slips, (double)h->mostAge);
	}
	if (h->between + h->leftOut > 0)
	{
		Platform_Log("[Frames] in between: %d more pictures shown, %d left out because there was no time for them\n", (int)h->between, (int)h->leftOut);
	}
	if (NativeBeat_Saved() != h->beats)
	{
		Platform_Log("[Frames] music: its own clock played %u beats that the game was late with\n", NativeBeat_Saved() - h->beats);
	}
	if (NativeRt_IsEnabled())
	{
		struct NativeRtTimings t;
		NativeRt_GetTimings(&t);
		Platform_Log("[Frames] ray tracing: %.1f ms on the graphics card (most %.1f), quality step %d of %d, changed %d times\n", (double)t.gpu,
		             (double)h->mostGpu, (int)t.step, (int)t.steps, (int)h->steps);
	}
	for (s32 i = 0; i < NATIVE_PERF_BUCKET_COUNT; i++)
	{
		const char *name = NativeHitch_Name(i);
		if ((name != NULL) && (h->most[i] >= 0.5f))
		{
			NativeHitch_Add(text, sizeof(text), "%s%s %.1f (most %.1f)", (text[0] != '\0') ? ", " : "", name, (double)h->usual[i], (double)h->most[i]);
		}
	}
	Platform_Log("[Frames] usual ms: %s\n", text);
	for (s32 i = 0; i < SDL_min(h->late, NATIVE_HITCH_LINES); i++)
	{
		const struct NativeHitchLine *l = &h->line[i];
		text[0] = '\0';
		for (s32 k = 0; (k < NATIVE_HITCH_PARTS) && (l->part[k] >= 0); k++)
		{
			NativeHitch_Add(text, sizeof(text), "%s%s %.1f (usually %.1f)", (k > 0) ? ", " : "", NativeHitch_Name(l->part[k]), (double)l->took[k],
			                (double)l->usual[k]);
		}
		if (text[0] == '\0')
		{
			NativeHitch_Add(text, sizeof(text), "nothing the game knows of");
			if (l->other >= 0)
			{
				NativeHitch_Add(text, sizeof(text), ", within %s %.1f", NativePerf_BucketName((enum NativePerfBucket)l->other), (double)l->otherTook);
			}
		}
		else if ((l->part[0] == NATIVE_PERF_BUCKET_DRAW_WAIT) && (l->part[1] < 0))
		{
			// The drawing was late, by a part of it that has no name.
			if (l->other >= 0)
			{
				NativeHitch_Add(text, sizeof(text), ", that was within %s %.1f", NativePerf_BucketName((enum NativePerfBucket)l->other), (double)l->otherTook);
			}
			else
			{
				NativeHitch_Add(text, sizeof(text), ", which knows of nothing");
			}
		}
		if (l->note != NULL)
		{
			NativeHitch_Add(text, sizeof(text), " (just then %s)", l->note);
		}
		Platform_Log("[Frames] %d:%02d late: %.0f ms, work %.1f: %s\n", (int)(l->frame / 1800), (int)(l->frame / 30 % 60), (double)l->whole, (double)l->work,
		             text);
	}
	if (h->late > NATIVE_HITCH_LINES)
	{
		Platform_Log("[Frames] and %d more\n", (int)(h->late - NATIVE_HITCH_LINES));
	}
}

// The parts that took the most more than they usually do, the first one first.
internal void NativeHitch_Blame(struct NativeHitchLine *l, const f64 *bucketMs)
{
	const struct NativeHitch *h = &s_nativeHitch;
	const f64 *beside = NativePerf_BesideMs();
	// What is drawn beside the game holds it up only when the game has to wait for it.
	const b32 waited = bucketMs[NATIVE_PERF_BUCKET_DRAW_WAIT] - (double)h->usual[NATIVE_PERF_BUCKET_DRAW_WAIT] > NATIVE_HITCH_MORE_MS;
	b32 used[NATIVE_PERF_BUCKET_COUNT] = {0};
	for (s32 k = 0; k < NATIVE_HITCH_PARTS; k++)
	{
		s32 best = -1;
		double most = NATIVE_HITCH_MORE_MS;
		for (s32 i = 0; i < NATIVE_PERF_BUCKET_COUNT; i++)
		{
			const double more = bucketMs[i] - (waited ? 0.0 : beside[i]) - (double)h->usual[i];
			if (!used[i] && (more > most) && (NativeHitch_Name(i) != NULL))
			{
				best = i;
				most = more;
			}
		}
		l->part[k] = best;
		if (best >= 0)
		{
			used[best] = true;
			l->took[k] = (float)bucketMs[best];
			l->usual[k] = h->usual[best];
		}
	}
	l->other = -1;
	for (s32 i = 0; i < NATIVE_PERF_BUCKET_COUNT; i++)
	{
		// When the game waited, only the drawing is of interest. Else the whole frame is no news.
		// Parts within others come after them and say more.
		const f64 took = waited ? beside[i] : bucketMs[i];
		const b32 own = (NativeHitch_Name(i) == NULL) && (i != NATIVE_PERF_BUCKET_VSYNC_WAIT) && (waited || (took < (double)l->work * 0.98));
		if (own && (took - (double)h->usual[i] > NATIVE_HITCH_MORE_MS) && ((l->other < 0) || (took > (double)l->otherTook * 0.8)))
		{
			l->other = i;
			l->otherTook = (float)took;
		}
	}
}

void NativeHitch_Frame(const struct NativePerfFrameInfo *info, const f64 *bucketMs, u64 now)
{
	struct NativeHitch *h = &s_nativeHitch;
	// Windows tells some things only once they are over.
	const char *note = (s_nativeHitchNote[0] != NULL) ? s_nativeHitchNote[0] : s_nativeHitchNote[1];
	s_nativeHitchNote[1] = s_nativeHitchNote[0];
	s_nativeHitchNote[0] = NULL;
	const b32 racing = (info->loadingStage == LOAD_IDLE) && (info->numPlyrCurrGame > 0) && ((info->gameMode1 & (MAIN_MENU | LOADING)) == 0);

	if (!racing || (info->levelID != h->level) || (info->numPlyrCurrGame != h->players))
	{
		if (h->frames > 0)
		{
			NativeHitch_Write();
		}
		memset(h, 0, sizeof(*h));
		h->level = info->levelID;
		h->players = info->numPlyrCurrGame;
		h->beats = NativeBeat_Saved();
		if (!racing)
		{
			return;
		}
	}

	const double whole = (h->last != 0) ? ((double)(now - h->last) * 1000.0 / (double)SDL_GetPerformanceFrequency()) : 0.0;
	const double work = whole - bucketMs[NATIVE_PERF_BUCKET_VSYNC_WAIT];
	h->last = now;
	h->frames++;
	if ((h->frames <= NATIVE_HITCH_START) || (whole > 1000.0))
	{
		return;
	}

	const s32 slips = NativePace_TakeSlips();
	const b32 late = whole > NATIVE_HITCH_LATE_MS;
	if (late)
	{
		if (h->late < NATIVE_HITCH_LINES)
		{
			struct NativeHitchLine *l = &h->line[h->late];
			l->frame = h->frames;
			l->whole = (float)whole;
			l->work = (float)work;
			l->note = note;
			NativeHitch_Blame(l, bucketMs);
		}
		h->late++;
	}
	h->counted++;
	h->work += work;
	h->mostWork = SDL_max(h->mostWork, (float)work);
	h->longest = SDL_max(h->longest, (float)whole);
	h->inStep += NativePace_InStep() ? 1 : 0;
	h->mostAge = SDL_max(h->mostAge, NativePace_Age());
	h->slips += slips;
	for (s32 i = 0; i < NATIVE_PERF_BUCKET_COUNT; i++)
	{
		const float ms = (float)bucketMs[i];
		// The first one is what is usual until more is known, a late one counts little.
		const float follow = (h->counted < 50) ? (1.0f / (float)h->counted) : (late ? 0.002f : 0.02f);
		h->usual[i] += (ms - h->usual[i]) * follow;
		h->most[i] = SDL_max(h->most[i], ms);
	}
	if (NativeRt_IsEnabled())
	{
		struct NativeRtTimings t;
		NativeRt_GetTimings(&t);
		h->steps += ((h->step != 0) && (h->step != t.step)) ? 1 : 0;
		h->step = t.step;
		h->mostGpu = SDL_max(h->mostGpu, t.gpuLast);
	}
}
