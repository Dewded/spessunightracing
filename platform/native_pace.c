#include <common.h>

#include <SDL3/SDL.h>
#include <platform/native_pace.h>
#include <platform/native_log.h>

#if defined(_WIN32)
#include <platform/native_win32.h>
#endif

#include <math.h>
#include <string.h>

// Where in the time between two refreshes the pictures should be ready, on average. The
// middle would be safest if they were early as often as late, but late ones are later.
#define NATIVE_PACE_GOAL   0.38
#define NATIVE_PACE_FOLLOW 0.05  // of the way to a new picture's moment, for the average
#define NATIVE_PACE_PULL   0.01  // of what is missing to the goal, with every VBlank
#define NATIVE_PACE_MOST   0.004 // of a VBlank: more could be heard or seen
#define NATIVE_PACE_SAME   0.01  // how far the screen's speed may be from the PS1's
// Windows doesn't look at the screen all the time when the game fills it: what it tells of
// the last refresh can be a second old. The screen goes on at the same speed meanwhile.
#define NATIVE_PACE_OLD    4.0    // seconds that can be bridged
#define NATIVE_PACE_ODD    0.003  // how far the measured speed may be from the one Windows tells
#define NATIVE_PACE_LONG   1000.0 // refreshes that make a good measurement
#define NATIVE_PACE_SAY    10     // lines in the log, at most

// The last refresh there was, and the time from one to the next.
typedef b32 (*NativePaceAsk)(f64 *refresh, f64 *period);

struct NativePace
{
	NativePaceAsk ask;
	b32 asked; // whether there is anything to ask has been found out
	b32 released;
	b32 inStep;
	f64 refresh;
	f64 period;
	s32 perVblank; // refreshes
	b32 known;     // where the pictures come is
	f64 off;       // how far from the goal that is, -0.5 to 0.5 refreshes
	f64 rest;      // of a tick
	f64 count;     // refreshes since the start, up to the one above
	f64 shown;     // the one before which the last picture was ready
	s32 refreshes;
	s32 pictures; // for each two VBlanks, 0: one
	s32 slips;    // of them, since somebody asked
	f64 age;  // of the last refresh there is news of, in seconds
	b32 said; // that it is in step
	s32 lines;
};

global_variable struct NativePace s_nativePace;

#if defined(_WIN32)
// DWM_TIMING_INFO. Its own header wants much of Windows that the game has no room for.
#pragma pack(push, 1)
struct NativePaceDwm
{
	UINT32 size;
	UINT32 refreshRate[2];
	UINT64 refreshPeriod;
	UINT32 composeRate[2];
	UINT64 vblank;
	UINT64 refreshCount;
	UINT32 dxRefresh;
	UINT64 compose;
	UINT64 frame;
	UINT32 dxPresent;
	UINT64 refreshFrame;
	UINT64 frameSubmitted;
	UINT32 dxPresentSubmitted;
	UINT64 frameConfirmed;
	UINT32 dxPresentConfirmed;
	UINT64 refreshConfirmed;
	UINT32 dxRefreshConfirmed;
	UINT64 framesLate;
	UINT32 framesOutstanding;
	UINT64 more[21];
};
#pragma pack(pop)
typedef HRESULT(WINAPI *NativePaceDwmAsk)(HWND window, struct NativePaceDwm *info);

global_variable NativePaceDwmAsk s_nativePaceDwm;

internal b32 NativePace_AskDwm(f64 *refresh, f64 *period)
{
	struct NativePaceDwm info;
	memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	if ((s_nativePaceDwm(NULL, &info) != 0) || (info.refreshPeriod == 0) || (info.vblank == 0))
	{
		return false;
	}
	*refresh = (f64)info.vblank;
	*period = (f64)info.refreshPeriod;
	return true;
}
#endif

internal void NativePace_FindScreen(void)
{
	s_nativePace.asked = true;
#if defined(_WIN32)
	const HMODULE dwm = LoadLibraryA("dwmapi.dll");
	const FARPROC ask = (dwm != NULL) ? GetProcAddress(dwm, "DwmGetCompositionTimingInfo") : NULL;
	if (ask != NULL)
	{
		memcpy(&s_nativePaceDwm, &ask, sizeof(s_nativePaceDwm));
		s_nativePace.ask = NativePace_AskDwm;
	}
#endif
}

// The game's window may be on another screen than the one Windows tells about.
internal b32 NativePace_SameScreen(f64 period, f64 second)
{
	const SDL_DisplayID display = SDL_GetDisplayForWindow(g_window);
	const SDL_DisplayMode *mode = (display != 0) ? SDL_GetCurrentDisplayMode(display) : NULL;
	if ((mode == NULL) || (mode->refresh_rate <= 0.0f))
	{
		return true;
	}
	return fabs((f64)mode->refresh_rate * period / second - 1.0) < 0.03;
}

internal f64 NativePace_Wrap(f64 turns)
{
	return turns - floor(turns + 0.5);
}

void NativePace_SetFree(b32 on)
{
	s_nativePace.released = on;
}

b32 NativePace_InStep(void)
{
	return s_nativePace.inStep;
}

float NativePace_ScreenHz(void)
{
	return (s_nativePace.period > 0.0) ? (float)((f64)SDL_GetPerformanceFrequency() / s_nativePace.period) : 0.0f;
}

s32 NativePace_Refreshes(void)
{
	return s_nativePace.refreshes;
}

void NativePace_SetPictures(s32 count)
{
	s_nativePace.pictures = count;
}

s32 NativePace_TakeSlips(void)
{
	const s32 slips = s_nativePace.slips;
	s_nativePace.slips = 0;
	return slips;
}

float NativePace_Age(void)
{
	return (float)s_nativePace.age;
}

internal void NativePace_Lose(void)
{
	s_nativePace.known = false;
	s_nativePace.age = 0.0;
	s_nativePace.refreshes = 0;
	s_nativePace.period = 0.0;
	s_nativePace.refresh = 0.0;
}

void NativePace_Presented(u64 done)
{
	struct NativePace *p = &s_nativePace;
	const f64 second = (f64)SDL_GetPerformanceFrequency();
	f64 refresh = 0.0;
	f64 period = 0.0;

	if (!p->asked)
	{
		NativePace_FindScreen();
	}
	const b32 before = p->period > 0.0;
	if ((p->ask != NULL) && p->ask(&refresh, &period) && (period >= second / 1000.0) && (period <= second / 20.0))
	{
		if (!NativePace_SameScreen(period, second))
		{
			NativePace_Lose();
			return;
		}
		if (!before || (fabs(p->period / period - 1.0) > NATIVE_PACE_ODD))
		{
			p->period = period;
		}
		const f64 turns = before ? floor((refresh - p->refresh) / p->period + 0.5) : 0.0;
		if (turns > 0.0)
		{
			// Windows rounds the speed now and then, and that adds up over a second.
			const f64 measured = (refresh - p->refresh) / turns;
			if (fabs(measured / period - 1.0) < NATIVE_PACE_ODD)
			{
				p->period += (measured - p->period) * SDL_min(turns / NATIVE_PACE_LONG, 0.25);
			}
		}
		p->count += turns;
		p->refresh = refresh;
	}

	p->age = ((f64)done - p->refresh) / second;
	if ((p->period <= 0.0) || (p->age > NATIVE_PACE_OLD) || (p->age < -0.25))
	{
		NativePace_Lose();
		return;
	}

	const f64 after = ((f64)done - p->refresh) / p->period;
	const f64 shown = p->count + floor(after);
	p->refreshes = before ? (s32)SDL_clamp(shown - p->shown, 0.0, 1000.0) : 0;
	p->shown = shown;
	// A picture is up for two VBlanks of the game, or its share of them.
	const f64 usual = second / p->period * 2.0 / 59.817 / (f64)SDL_max(p->pictures, 1);
	p->slips += ((f64)p->refreshes > usual + 0.9) ? 1 : 0;

	const f64 off = NativePace_Wrap(after - NATIVE_PACE_GOAL);
	p->off = p->known ? NativePace_Wrap(p->off + NATIVE_PACE_FOLLOW * NativePace_Wrap(off - p->off)) : off;
	p->known = true;
}

u64 NativePace_Step(u64 retail)
{
	struct NativePace *p = &s_nativePace;

	p->inStep = false;
	if (!p->released && p->known)
	{
		p->perVblank = (s32)((f64)retail / p->period + 0.5);
		p->inStep = (p->perVblank > 0) && (fabs((f64)p->perVblank * p->period / (f64)retail - 1.0) < NATIVE_PACE_SAME);
	}
	if ((p->inStep != p->said) && (p->lines < NATIVE_PACE_SAY))
	{
		p->said = p->inStep;
		p->lines++;
		Platform_Log(p->inStep ? "[Pace] In step with the screen: %.2f refreshes a second\n" : "[Pace] On its own (screen: %.2f refreshes a second)\n",
		             (double)NativePace_ScreenHz());
	}
	if (!p->inStep)
	{
		p->rest = 0.0;
		return retail;
	}

	const f64 most = NATIVE_PACE_MOST * (f64)retail;
	const f64 pull = SDL_clamp(-p->off * NATIVE_PACE_PULL * p->period, -most, most);
	const f64 step = (f64)p->perVblank * p->period + pull + p->rest;
	const f64 whole = floor(step);
	p->rest = step - whole;
	return (u64)whole;
}
