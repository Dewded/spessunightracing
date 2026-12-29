#include <common.h>

// Special Nights replays, part 12: a whole race, with the controls in the viewers'
// hands (native builds only). Any controller will do.

#if defined(CTR_NATIVE)

#define SN_WATCH_WIND  10.0f // frames a frame
#define SN_WATCH_HELP  210   // frames the buttons are explained
#define SN_WATCH_SHOT  80.0f // frames of the race a camera beside the road sees
#define SN_WATCH_LINE0 132   // timeline, x
#define SN_WATCH_LINE1 400

enum SpecialNightsWatchView
{
	SN_WATCH_TV,
	SN_WATCH_CHASE,
	SN_WATCH_FRONT,
	SN_WATCH_ORBIT,
	SN_WATCH_VIEWS,
};

global_variable const char *s_snWatchView[SN_WATCH_VIEWS] = {"TV", "CHASE", "FRONT", "AROUND"};
global_variable const float s_snWatchPace[] = {0.125f, 0.25f, 0.5f, 1.0f, 2.0f};
global_variable const char *s_snWatchPaceName[] = {"1/8", "1/4", "1/2", "", "X2"};
#define SN_WATCH_NORMAL 3

global_variable struct
{
	struct SpecialNightsTape *tape;
	s32 view;
	b32 paused;
	s32 pace;
	s32 help;
	float eyeFrom, eyeTo; // of the race: while the camera beside the road stays
} s_snWatch;

internal b32 SpecialNights_StartWatch(struct SpecialNightsTape *t, float at)
{
	if ((t == NULL) || t->broken || (t->frames < 4) || !SpecialNights_FindMoments(t))
	{
		return false;
	}
	struct SpecialNightsMoment all = {0};
	all.kind = SN_MOMENT_KINDS;
	all.whom = SN_HIT_TRACK;
	SpecialNights_ShowBegin(SN_SHOW_WATCH);
	SpecialNights_NewShot(t, &all, 0, 0.0f, (float)(t->frames - 2));
	SpecialNights_ShowShot(0);
	s_snShow.at = at;
	memset(&s_snWatch, 0, sizeof(s_snWatch));
	s_snWatch.tape = t;
	s_snWatch.pace = SN_WATCH_NORMAL;
	s_snWatch.help = SN_WATCH_HELP;
	s_snWatch.eyeTo = -1.0f;
	s_snShow.on = true;
	SpecialNights_ShowQuiet();
	return true;
}

// The camera for this moment. Beside the road it stays where it is until the kart is gone.
internal void SpecialNights_WatchCamera(const struct GameTracker *gGT, struct SpecialNightsShot *s, float at)
{
	static const u8 s_kind[SN_WATCH_VIEWS] = {SN_CAMERA_FIXED, SN_CAMERA_CHASE, SN_CAMERA_FRONT, SN_CAMERA_ORBIT};
	s->camera = s_kind[s_snWatch.view];
	if (s_snWatch.view != SN_WATCH_TV)
	{
		return;
	}
	float kart[3];
	SpecialNights_KartPlace(s->tape, at, s->who, kart);
	kart[1] += 60.0f;
	const b32 found = s->clip >= 0;
	b32 stays = (at >= s_snWatch.eyeFrom) && (at <= s_snWatch.eyeTo);
	if (stays && found)
	{
		stays = (SpecialNights_Between(s->eye, kart) < 1900.0f) && SpecialNights_LineClear(gGT, s->eye, kart);
	}
	if (!stays)
	{
		s_snWatch.eyeFrom = at - 4.0f;
		s_snWatch.eyeTo = at + SN_WATCH_SHOT;
		s_snShow.placed = false;
		if (SpecialNights_FindEye(gGT, s->tape, s->who, at, at + SN_WATCH_SHOT * 0.8f, 1.2f, (s32)(at / 37.0f), s->eye))
		{
			s->clip = 0;
		}
		else
		{
			s->clip = -1; // nowhere to stand: along behind it, for a moment
			s_snWatch.eyeTo = at + SN_WATCH_SHOT * 0.5f;
		}
	}
	if (s->clip < 0)
	{
		s->camera = SN_CAMERA_CHASE;
	}
}

internal void SpecialNights_WatchDriver(struct SpecialNightsShot *s, s32 who)
{
	s->who = (u8)who;
	s_snWatch.eyeTo = -1.0f;
	s_snShow.placed = false;
}

// To the start of the good part after (or before) this moment.
internal void SpecialNights_WatchJump(struct SpecialNightsShot *s, s32 way)
{
	const struct SpecialNightsTape *t = s->tape;
	const struct SpecialNightsMoment *best = NULL;
	for (s32 i = 0; i < t->moments; i++)
	{
		const struct SpecialNightsMoment *m = &t->moment[i];
		const float at = (float)m->from - 50.0f;
		if ((way > 0) ? ((at > s_snShow.at + 1.0f) && ((best == NULL) || (m->from < best->from)))
		              : ((at < s_snShow.at - 45.0f) && ((best == NULL) || (m->from > best->from))))
		{
			best = m;
		}
	}
	if (best != NULL)
	{
		s_snShow.at = fmaxf((float)best->from - 50.0f, 0.0f);
		SpecialNights_WatchDriver(s, (best->kind == SN_MOMENT_STRIKE) ? best->whom
		                                                              : ((best->kind == SN_MOMENT_FIRE) ? SpecialNights_FireVictim(best) : best->who));
	}
	else if (way < 0)
	{
		s_snShow.at = 0.0f;
	}
}

internal b32 SpecialNights_WatchFrame(struct GameTracker *gGT)
{
	struct SpecialNightsShot *s = &s_snShow.shot[0];
	const u32 taps = SpecialNights_ShowTaps();
	const float was = s_snShow.at;
	u32 held = 0;
	float step = s_snWatchPace[s_snWatch.pace] * (float)gGT->elapsedTimeMS / 32.0f;
	for (s32 i = 0; i < 4; i++)
	{
		held |= GAMEPADS->gamepad[i].buttonsHeldCurrFrame;
	}
	s_snShow.age++;
	s_snWatch.help -= (s_snWatch.help > 0) && !s_snWatch.paused;
	if (s_snShow.age > 6)
	{
		if ((taps & BTN_TRIANGLE) != 0)
		{
			return false;
		}
		if ((taps & (BTN_CROSS | BTN_START)) != 0)
		{
			s_snWatch.paused = !s_snWatch.paused;
			if (s_snShow.at >= s->to)
			{
				s_snShow.at = 0.0f;
				s_snWatch.paused = false;
			}
			s_snWatch.help = SN_WATCH_HELP;
		}
		if ((taps & BTN_SQUARE) != 0)
		{
			s_snWatch.view = (s_snWatch.view + 1) % SN_WATCH_VIEWS;
			s_snWatch.eyeTo = -1.0f;
			s_snShow.placed = false;
		}
		if ((taps & BTN_CIRCLE) != 0)
		{
			s32 who = s->who;
			do
			{
				who = (who + 1) % SN_WORLD_KARTS;
			} while ((who != s->who) && ((SpecialNights_PathAt(s->tape, (s32)was, who)->flags & SN_PATH_THERE) == 0));
			SpecialNights_WatchDriver(s, who);
		}
		if (((taps & BTN_UP) != 0) && (s_snWatch.pace < (s32)len(s_snWatchPace) - 1))
		{
			s_snWatch.pace++;
		}
		if (((taps & BTN_DOWN) != 0) && (s_snWatch.pace > 0))
		{
			s_snWatch.pace--;
		}
		if ((taps & (BTN_L1 | BTN_R1)) != 0)
		{
			SpecialNights_WatchJump(s, ((taps & BTN_R1) != 0) ? 1 : -1);
		}
		if ((taps & BTN_SELECT) != 0)
		{
			SpecialNights_TapeKeep(s->tape, !s->tape->keep);
			s_snWatch.help = SN_WATCH_HELP;
		}
	}
	const b32 winding = (held & (BTN_LEFT | BTN_RIGHT)) != 0;
	if (winding)
	{
		step = ((held & BTN_RIGHT) != 0) ? SN_WATCH_WIND : -SN_WATCH_WIND;
		s_snWatch.help = SN_WATCH_HELP;
	}
	else if (s_snWatch.paused)
	{
		step = 0.0f;
	}
	if (s_snShow.at == was)
	{
		s_snShow.at = fminf(fmaxf(was + step, 0.0f), s->to);
		if ((s_snShow.at >= s->to) && !winding)
		{
			s_snWatch.paused = true;
		}
	}
	SpecialNights_WatchCamera(gGT, s, s_snShow.at);
	if (!SpecialNights_StageShow(gGT, s, s_snShow.at))
	{
		return false;
	}
	if ((step > 0.0f) && !winding && (s_snShow.at - was < 4.0f))
	{
		SpecialNights_ShowSounds(s->tape, was, s_snShow.at);
	}
	SpecialNights_ShowEngine(s, s_snShow.at, (winding || s_snWatch.paused) ? 0.0f : step);
	return true;
}

internal void SpecialNights_WatchTime(char *out, u32 bytes, s32 frames)
{
	const s32 seconds = frames / 30;
	snprintf(out, bytes, "%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
}

internal void SpecialNights_DrawWatch(struct GameTracker *gGT, u32 *ot)
{
	static const Color s_tick[SN_MOMENT_KINDS] = {{.r = 250, .g = 220, .b = 40},  {.r = 250, .g = 110, .b = 30},  {.r = 90, .g = 220, .b = 90},
	                                              {.r = 250, .g = 40, .b = 60},   {.r = 230, .g = 230, .b = 230}, {.r = 80, .g = 170, .b = 250},
	                                              {.r = 190, .g = 110, .b = 250}, {.r = 250, .g = 120, .b = 200}, {.r = 250, .g = 60, .b = 20},
	                                              {.r = 250, .g = 170, .b = 90},  {.r = 160, .g = 250, .b = 250}, {.r = 255, .g = 250, .b = 150}};
	const struct SpecialNightsShot *s = &s_snShow.shot[0];
	const struct SpecialNightsTape *t = s->tape;
	struct PrimMem *mem = &gGT->backBuffer->primMem;
	const Color done = {.r = 230, .g = 120, .b = 20};
	const Color rest = {.r = 70, .g = 70, .b = 80};
	const s32 y = 216 - SN_SHOW_BAR + 7;
	const s32 wide = SN_WATCH_LINE1 - SN_WATCH_LINE0;
	const s32 x = SN_WATCH_LINE0 + (s32)((float)wide * s_snShow.at / (float)(t->frames - 1));
	char text[80];

	SpecialNights_ShowText("REPLAY", 24, 7, FONT_SMALL, RED);
	SpecialNights_ShowText(s_snWatchView[s_snWatch.view], 124, 7, FONT_SMALL, ORANGE);
	SpecialNights_ShowText(SpecialNights_TrackName(t->info.level), 488, 7, FONT_SMALL, JUSTIFY_RIGHT | WHITE);

	SpecialNights_WatchTime(text, sizeof(text), (s32)s_snShow.at);
	SpecialNights_ShowText(text, SN_WATCH_LINE0 - 8, y, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
	SpecialNights_WatchTime(text, sizeof(text), t->frames);
	SpecialNights_ShowText(text, SN_WATCH_LINE1 + 8, y, FONT_SMALL, WHITE);
	SpecialNights_ShowText(s_snWatch.paused ? "II" : s_snWatchPaceName[s_snWatch.pace], 24, y, FONT_SMALL, ORANGE);
	if (t->keep)
	{
		SpecialNights_ShowText("KEPT", 216, 7, FONT_SMALL, LIME_GREEN);
	}
	// The good parts, each over the place where it begins. What is drawn first is on top.
	for (s32 i = 0; i < t->moments; i++)
	{
		RECT tick = {(s16)(SN_WATCH_LINE0 + wide * t->moment[i].from / t->frames), (s16)(y - 1), 2, 9};
		CTR_Box_DrawSolidBox(&tick, &s_tick[t->moment[i].kind], ot, mem);
	}
	RECT left = {SN_WATCH_LINE0, (s16)(y + 2), (s16)(x - SN_WATCH_LINE0), 3};
	RECT right = {(s16)x, (s16)(y + 2), (s16)(SN_WATCH_LINE1 - x), 3};
	if (left.w > 0)
	{
		CTR_Box_DrawSolidBox(&left, &done, ot, mem);
	}
	if (right.w > 0)
	{
		CTR_Box_DrawSolidBox(&right, &rest, ot, mem);
	}

	snprintf(text, sizeof(text), "%s  %s", SpecialNights_TapeName(t, s->who), SpecialNights_Nth(SpecialNights_PlaceAt(t, (s32)s_snShow.at, s->who)));
	SpecialNights_ShowText(text, 256, 216 - SN_SHOW_BAR - 13, FONT_SMALL, JUSTIFY_CENTER | SpecialNights_TapeColor(t, s->who));
	if (s_snWatch.help > 0)
	{
		const Color shade = {.r = 8, .g = 8, .b = 24};
		RECT box = {24, 28, 464, 42};
		s_snShow.text = box;
		SpecialNights_ShowText("* PAUSE   [ CAMERA   @ DRIVER   ^ BACK", 256, 32, FONT_SMALL, JUSTIFY_CENTER | WHITE);
		SpecialNights_ShowText("LEFT/RIGHT WIND   UP/DOWN SPEED", 256, 44, FONT_SMALL, JUSTIFY_CENTER | WHITE);
		SpecialNights_ShowText(t->keep ? "L1/R1 BEST BITS   SELECT DON'T KEEP" : "L1/R1 BEST BITS   SELECT KEEP IT", 256, 56, FONT_SMALL,
		                       JUSTIFY_CENTER | WHITE);
		CTR_Box_DrawClearBox(&box, &shade, TRANS_50, ot, mem);
	}
}

#endif
