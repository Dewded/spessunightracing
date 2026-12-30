#include <platform.h>

#include <macros.h>

#include "platform/native_audio.h"
#include "platform/native_display.h"
#include "platform/native_draw.h"
#include "platform/native_glad.h"
#include "platform/native_gpu.h"
#include "platform/native_guest.h"
#include "platform/native_hitch.h"
#include "platform/native_input.h"
#include "platform/native_jobs.h"
#include "platform/native_log.h"
#include "platform/native_pace.h"
#include "platform/native_perf.h"
#include "platform/native_renderer.h"
#include "platform/native_replay_scheduler.h"
#include "platform/native_rt.h"
#include "platform/native_savestate.h"
#include "platform/native_screenshot.h"
#include "platform/native_subpixel.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

SDL_Window *g_window = NULL;
int g_dbg_polygonSelected = 0;

extern int g_cfg_bilinearFiltering;
extern int g_dbg_emulatorPaused;
extern int g_dbg_texturelessMode;
extern int g_dbg_wireframeMode;
extern int g_windowHeight;
extern int g_windowWidth;

#define HOST_ALT_LEFT  (1 << 0)
#define HOST_ALT_RIGHT (1 << 1)
global_variable int s_hostAltKeyState = 0;
global_variable int s_platformInitialized = 0;
global_variable int s_platformBeginScene = 0;

// The last picture handed over to be drawn, and when what was done with it.
global_variable struct
{
	u32 *ot;
	b32 away; // it does its own end of the frame, see Platform_SubmitPicture
	b32 between;
	b32 shown;
	u64 start;
	u64 lighting;
	u64 sent;
} s_picture;
global_variable int s_pinnedVramDisplayFrames = 0;
global_variable int s_pinnedVramDisplayCustomRect = 0;
global_variable int s_pinnedVramDisplayX = 0;
global_variable int s_pinnedVramDisplayY = 0;
global_variable int s_pinnedVramDisplayW = 0;
global_variable int s_pinnedVramDisplayH = 0;
#define NATIVE_FPS_REPORT_FRAME_WINDOW 2000
global_variable int s_fpsFrameCount = 0;
global_variable u64 s_fpsLastCounter = 0;

internal void Platform_CalcFPS(void)
{
#if defined(CTR_INTERNAL)
	const u64 freq = SDL_GetPerformanceFrequency();
	const u64 now = SDL_GetPerformanceCounter();

	if (freq == 0)
	{
		return;
	}

	if (s_fpsLastCounter == 0)
	{
		s_fpsLastCounter = now;
		s_fpsFrameCount = 0;
		return;
	}

	s_fpsFrameCount++;
	if (s_fpsFrameCount < NATIVE_FPS_REPORT_FRAME_WINDOW)
	{
		return;
	}

	if (now > s_fpsLastCounter)
	{
		const f64 elapsedSeconds = (f64)(now - s_fpsLastCounter) / (f64)freq;
		const f64 fps = (f64)s_fpsFrameCount / elapsedSeconds;

		Platform_Log("[CTR Native] FPS: %.2f (last %d frames)\n", fps, s_fpsFrameCount);
	}

	s_fpsFrameCount = 0;
	s_fpsLastCounter = now;
#endif
}

internal void Platform_GetWindowName(const char *appName, char *buffer, size_t bufferSize)
{
#ifdef CTR_INTERNAL
	snprintf(buffer, bufferSize, "%s | Internal", appName);
#else
	snprintf(buffer, bufferSize, "%s", appName);
#endif
}

internal void Platform_HandleWindowResize(int width, int height)
{
	NativeDraw_TakeCard();
	g_windowWidth = width;
	g_windowHeight = height;
	NativeRenderer_ResetDevice();
}

internal void Platform_UpdateCursorVisibility(void)
{
	if (g_window == NULL)
	{
		return;
	}

	if ((SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0)
	{
		SDL_HideCursor();
	}
	else
	{
		SDL_ShowCursor();
	}
}

// What the window was last told to be, or became by itself.
global_variable b32 s_fullscreenShown = false;

internal void Platform_HandleFullscreenToggle(void)
{
	NativeDraw_TakeCard();
	int fullscreen = (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0;

	SDL_SetWindowFullscreen(g_window, fullscreen == 0);
	NativeDisplay_SetFullscreen(fullscreen == 0);
	s_fullscreenShown = fullscreen == 0;
	SDL_GetWindowSize(g_window, &g_windowWidth, &g_windowHeight);
	Platform_UpdateCursorVisibility();
	NativeRenderer_ResetDevice();
}

internal void Platform_UpdateHostAltKeyState(const s32 key, const s8 down)
{
	s32 altKeyBit = 0;

	if (key == SDL_SCANCODE_LALT)
	{
		altKeyBit = HOST_ALT_LEFT;
	}
	else if (key == SDL_SCANCODE_RALT)
	{
		altKeyBit = HOST_ALT_RIGHT;
	}

	if (altKeyBit == 0)
	{
		return;
	}

	if (down != 0)
	{
		s_hostAltKeyState |= altKeyBit;
	}
	else
	{
		s_hostAltKeyState &= ~altKeyBit;
	}
}

internal void Platform_HandleKey(int key, char down)
{
	if (down == 0)
	{
		SubmitName_UseKeyboard(0);
	}
	else
	{
		SubmitName_UseKeyboard(key);
	}

	// Special Nights RT lighting: PageUp toggles it, PageDown cycles debug views.
	if (!down && (key == SDL_SCANCODE_PAGEUP))
	{
		NativeRt_Toggle();
	}
	if (!down && (key == SDL_SCANCODE_PAGEDOWN))
	{
		NativeRt_CycleView();
	}
	// Home opens and closes the lighting editor.
	if (!down && (key == SDL_SCANCODE_HOME))
	{
		SpecialNights_RequestLighting();
	}

#ifdef CTR_INTERNAL
	if (!down)
	{
		switch (key)
		{
		case SDL_SCANCODE_F1:
			NativeDraw_Wait();
			g_dbg_wireframeMode ^= 1;
			Platform_LogWarn("[CTR Native] wireframe mode: %d\n", g_dbg_wireframeMode);
			break;

		case SDL_SCANCODE_F2:
			NativeDraw_Wait();
			g_dbg_texturelessMode ^= 1;
			Platform_LogWarn("[CTR Native] textureless mode: %d\n", g_dbg_texturelessMode);
			break;
		case SDL_SCANCODE_UP:
		case SDL_SCANCODE_DOWN:
			if (g_dbg_emulatorPaused)
			{
				g_dbg_polygonSelected += (key == SDL_SCANCODE_UP) ? 3 : -3;
			}
			break;
		case SDL_SCANCODE_F9:
			if (NativeReplayScheduler_RequestStart() != 0)
			{
				break;
			}
			break;
		case SDL_SCANCODE_F10:
			NativeReplayScheduler_RequestStop();
			break;
		case SDL_SCANCODE_F7:
			Platform_LogWarn("[CTR Native] saving VRAM.TGA and logging the next frame's textured polygons\n");
			NativeRenderer_SaveVRAM("VRAM.TGA", 0, 0, VRAM_WIDTH, VRAM_HEIGHT, 1);
			NativeGpu_RequestPolyTrace();
			break;
		case SDL_SCANCODE_F3:
			NativeDraw_Wait();
			g_cfg_bilinearFiltering ^= 1;
			Platform_LogWarn("[CTR Native] filtering mode: %d\n", g_cfg_bilinearFiltering);
			break;
		case SDL_SCANCODE_F5:
			NativeSaveState_RequestSave();
			break;
		case SDL_SCANCODE_F8:
			NativeSaveState_RequestLoad();
			break;
		}
	}
#endif
}

void Platform_Init(const char *title, int width, int height)
{
	char windowName[128];

	Platform_LogInit(title);
	Platform_GetWindowName(title, windowName, sizeof(windowName));

	Platform_Log("[CTR Native] Initialising platform\n");

	if (SDL_Init(SDL_INIT_VIDEO) == 0)
	{
		Platform_LogError("[CTR Native] Failed to initialise SDL\n");
		Platform_LogShutdown();
		return;
	}

	s_platformInitialized = 1;

	if (!NativeRenderer_InitialiseRender(windowName, width, height, NativeDisplay_IsFullscreen()))
	{
		Platform_LogError("[CTR Native] Failed to initialise window\n");
		Platform_Shutdown();
		return;
	}

	if (!NativeRenderer_InitialisePSX())
	{
		Platform_LogError("[CTR Native] Failed to initialise PSX renderer state\n");
		Platform_Shutdown();
		return;
	}

	atexit(Platform_Shutdown);
	s_fullscreenShown = NativeDisplay_IsFullscreen();
	Platform_UpdateCursorVisibility();
	Platform_InputInit();
}

void Platform_Shutdown(void)
{
	if (s_platformInitialized == 0)
	{
		return;
	}

	s_platformInitialized = 0;
	Platform_FinishBeside();
	NativeDraw_Shutdown();
	NativeBeat_Shutdown();
#if defined(CTR_INTERNAL)
	NativeRenderer_FinishGpuMeasurements();
	NativeHitch_Write();
	NativePerf_Shutdown();
	NativeReplayScheduler_Shutdown();
#endif
	NativeScreenshot_Finish();
	Platform_InputShutdown();
	NativeAudio_Shutdown();
	NativeRenderer_Shutdown();

	if (g_window != NULL)
	{
		SDL_DestroyWindow(g_window);
		g_window = NULL;
	}

	SDL_Quit();

	Platform_LogShutdown();
}

void Platform_BeginFrame(void)
{
	// NOTE(aalhendi): Normal rendering begins from DrawOTag after the current
	// draw env is installed. Starting a host scene here clears the previous env
	// and can force the host GL driver to block before the retail render-submit path.
}

// What the drawing needs to know of the frame, as it is now.
void Platform_HandOver(void)
{
	NativeRt_HandOver();
	NativeSubpixel_HandOver();
	NativeGuest_HandOver();
}

int Platform_BeginScene(void)
{
	NativeDraw_TakeCard();
	if (s_platformBeginScene)
	{
		return 0;
	}

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_PLATFORM_BEGIN_SCENE);
	// NOTE(aalhendi): CTR already throttles through the retail VSync/draw-sync
	// path. Do not add a second SDL swap wait; some GL drivers charge that wait
	// to the next frame's first clear instead of SDL_GL_SwapWindow.
	NativeRenderer_UpdateSwapIntervalState(0);

	NativeRenderer_BeginScene();

	if (activeDrawEnv.isbg)
	{
		const RECT16 clipenv = activeDrawEnv.clip;
		u8 r = activeDrawEnv.r0;
		u8 g = activeDrawEnv.g0;
		u8 b = activeDrawEnv.b0;
		float night[3];
		if (NativeRt_DrawnNight(night))
		{
			r = (u8)SDL_min(255.0f, (float)r * night[0]);
			g = (u8)SDL_min(255.0f, (float)g * night[1]);
			b = (u8)SDL_min(255.0f, (float)b * night[2]);
		}

		NativeRenderer_Clear(clipenv.x, clipenv.y, clipenv.w, clipenv.h, r, g, b);
	}

	s_platformBeginScene = 1;
	s_picture.start = SDL_GetPerformanceCounter();

	Platform_LogFlush();

	NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_BEGIN_SCENE);
	return 1;
}

// When the graphics card will be done with this picture, as far as can be told: it draws
// while the game still sends, but has the lighting to do after that.
internal u64 Platform_PictureDone(void)
{
	const u64 now = s_picture.sent;
	struct NativeRtTimings t;
	if (!NativeRt_IsEnabled())
	{
		return now;
	}
	NativeRt_GetTimings(&t);
	if (!t.haveGpu)
	{
		return now;
	}
	const f64 second = (f64)SDL_GetPerformanceFrequency();
	const u64 all = s_picture.start + (u64)((f64)t.gpu / 1000.0 * second);
	const u64 lit = s_picture.lighting + (u64)((f64)SDL_max(t.gpu - t.picture, 0.0f) / 1000.0 * second);
	return SDL_max(now, SDL_max(all, lit));
}

void Platform_EndScene(void)
{
	if (!s_platformBeginScene)
	{
		return;
	}

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_PLATFORM_END_SCENE);
	s_platformBeginScene = 0;

	NativeRenderer_EndScene();

	if (s_pinnedVramDisplayFrames > 0)
	{
		if (s_pinnedVramDisplayCustomRect)
		{
			NativeRenderer_PresentVRAMRect(s_pinnedVramDisplayX, s_pinnedVramDisplayY, s_pinnedVramDisplayW, s_pinnedVramDisplayH);
		}
		else
		{
			NativeRenderer_PresentVRAMDisplay();
		}
		NativeRenderer_EndGpuFrame();
		NativeRenderer_SwapWindow();
		s_pinnedVramDisplayFrames--;
		if (s_pinnedVramDisplayFrames <= 0)
		{
			s_pinnedVramDisplayCustomRect = 0;
		}
		NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_END_SCENE);
		return;
	}

	// RT lighting first, so the VRAM copy (the pause screen's backdrop) is lit too.
	s_picture.lighting = SDL_GetPerformanceCounter();
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_LIGHTING);
	NativeRenderer_ResolveMainTarget();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_LIGHTING);
	NativeRenderer_ApplyScreenBlur();

	// NOTE(aalhendi): Keep the displayed VRAM region current for screen-copy
	// effects without forcing a CPU readback.
	NativeRenderer_StoreFrameBuffer(activeDispEnv.disp.x, activeDispEnv.disp.y, activeDispEnv.disp.w, activeDispEnv.disp.h);
	NativeRenderer_PresentMainTarget();
	NativeRenderer_EndGpuFrame();
	NativeRenderer_SwapWindow();
	s_picture.sent = SDL_GetPerformanceCounter();
	s_picture.shown = true;
	NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_END_SCENE);
}

// After a picture, the drawing's side of the end of a frame.
internal void Platform_EndPicture(void)
{
	Platform_EndScene();
	NativeRt_EndPicture();
	NativeGpu_PolyTraceEndFrame();
}

// What a picture has to tell, for the game's side.
internal void Platform_PictureDrawn(void)
{
	NativePerf_TakeDrawTimes();
	NativeRt_PictureDrawn();
	if (s_picture.shown)
	{
		s_picture.shown = false;
		NativePace_Presented(Platform_PictureDone());
	}
}

internal void Platform_DrawPicture(void)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_DRAW_OTAG);
	Platform_BeginScene();
	ClearSplits();
	NativeRt_BeginPicture();
	ParsePrimitivesLinkedList(s_picture.ot, 0);
	DrawAllSplits();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_OTAG);
	Platform_EndPicture();
}

void Platform_SubmitPicture(u32 *ot)
{
	NativeDraw_Wait();
	if ((NativeDraw_GetMode() == NATIVE_DRAW_AT_ONCE) || g_GPUDisabledState || g_dbg_emulatorPaused || s_platformBeginScene ||
	    (s_pinnedVramDisplayFrames > 0) || NativeScreenshot_Wanted())
	{
		DrawOTag(ot);
		return;
	}
	s_picture.ot = ot;
	s_picture.away = true;
	Platform_HandOver();
	NativeRenderer_HandOver(s_picture.between);
	NativeDraw_Run(Platform_DrawPicture, Platform_PictureDrawn);
}

void Platform_SubmitBetween(u32 *ot)
{
	s_picture.between = true;
	Platform_SubmitPicture(ot);
	Platform_EndFrame();
	s_picture.between = false;
}

// NOTE(aalhendi): Frame timing is handled by VSync() in the platform layer,
// matching PS1 hardware behavior. Platform_EndFrame only does buffer swap + FPS.
void Platform_EndFrame(void)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_PLATFORM_END_FRAME);
	if (!s_picture.away)
	{
		NativeDraw_TakeCard();
		Platform_HandOver();
		if (s_platformBeginScene)
		{
			NativeRenderer_HandOver(s_picture.between);
		}
		Platform_EndPicture();
		Platform_PictureDrawn();
	}
	s_picture.away = false;
	NativeRt_EndFrame();
	Platform_CalcFPS();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_END_FRAME);
}

void Platform_PresentVRAMDisplay(void)
{
	NativeDraw_TakeCard();
	Platform_PinVRAMDisplayFrames(1);
	Platform_HandOver();
	Platform_BeginScene();
	Platform_EndFrame();
}

void Platform_PinVRAMDisplayFrames(int frameCount)
{
	if (frameCount > s_pinnedVramDisplayFrames)
	{
		s_pinnedVramDisplayFrames = frameCount;
		s_pinnedVramDisplayCustomRect = 0;
	}
}

void Platform_PinVRAMDisplayRect(int x, int y, int w, int h, int frameCount)
{
	if ((frameCount <= 0) || (w <= 0) || (h <= 0))
	{
		return;
	}

	s_pinnedVramDisplayX = x;
	s_pinnedVramDisplayY = y;
	s_pinnedVramDisplayW = w;
	s_pinnedVramDisplayH = h;
	s_pinnedVramDisplayFrames = frameCount;
	s_pinnedVramDisplayCustomRect = 1;
}

// Windows keeps the game in there for as long as somebody moves its window.
internal b32 Platform_NextEvent(SDL_Event *event)
{
	NativeBeat_Open();
	const b32 any = SDL_PollEvent(event);
	NativeBeat_Close();
	return any;
}

void Platform_PollHostEvents(void)
{
	SDL_Event event;

	// The settings screen asks for a change by changing the setting.
	if ((g_window != NULL) && (s_fullscreenShown != NativeDisplay_IsFullscreen()))
	{
		const b32 wanted = NativeDisplay_IsFullscreen();
		if (((SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0) != wanted)
		{
			Platform_HandleFullscreenToggle();
		}
		s_fullscreenShown = wanted;
	}

	while (Platform_NextEvent(&event))
	{
		switch (event.type)
		{
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			NativeHitch_Note("another window came to the front");
			break;
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			NativeHitch_Note("the game's window came to the front");
			break;
		case SDL_EVENT_GAMEPAD_ADDED:
			NativeHitch_Note("a controller was plugged in");
			Platform_InputControllerAdded(event.gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			NativeHitch_Note("a controller went away");
			Platform_InputControllerRemoved(event.gdevice.which);
			break;
		case SDL_EVENT_QUIT:
			exit(0);
			break;
		case SDL_EVENT_WINDOW_RESIZED:
			NativeHitch_Note("the window changed its size");
			Platform_HandleWindowResize(event.window.data1, event.window.data2);
			break;
		case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
		case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
			s_fullscreenShown = event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
			NativeDisplay_SetFullscreen(s_fullscreenShown);
			Platform_UpdateCursorVisibility();
			break;
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			exit(0);
			break;
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
		{
			int key = event.key.scancode;
			char down = (event.type == SDL_EVENT_KEY_UP) ? 0 : 1;

			Platform_UpdateHostAltKeyState(key, down);

			if ((down != 0) && (event.key.repeat == 0))
			{
				NativeHitch_Note("a key was pressed");
			}

			if (key == SDL_SCANCODE_F11)
			{
				if ((down != 0) && (event.key.repeat == 0))
				{
					Platform_HandleFullscreenToggle();
				}
				break;
			}

			if (key == SDL_SCANCODE_F12)
			{
				if ((down != 0) && (event.key.repeat == 0))
				{
					NativeScreenshot_Request();
				}
				break;
			}

			if (key == SDL_SCANCODE_RETURN)
			{
				if ((s_hostAltKeyState != 0) && (down != 0) && (event.key.repeat == 0))
				{
					Platform_HandleFullscreenToggle();
				}
				break;
			}

			if (key == SDL_SCANCODE_RSHIFT)
			{
				key = SDL_SCANCODE_LSHIFT;
			}
			else if (key == SDL_SCANCODE_RCTRL)
			{
				key = SDL_SCANCODE_LCTRL;
			}
			else if (key == SDL_SCANCODE_RALT)
			{
				key = SDL_SCANCODE_LALT;
			}

			if ((key == SDL_SCANCODE_F4) && (down == 0))
			{
#ifdef CTR_INTERNAL
				Platform_LogWarn("[CTR Native] Keyboard assigned to player %d\n", Platform_InputCycleKeyboardController());
#endif
				break;
			}

			if ((key == SDL_SCANCODE_F6) && (down == 0))
			{
#ifdef CTR_INTERNAL
				int player = Platform_InputCycleGamepadController();
				if (player == 0)
				{
					Platform_LogWarn("[CTR Native] No gamepad connected\n");
				}
				else
				{
					Platform_LogWarn("[CTR Native] Gamepad assigned to player %d\n", player);
				}
#endif
				break;
			}

			Platform_HandleKey(key, down);
			break;
		}
		}
	}
}

int Platform_PollInput(void)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_INPUT);
	Platform_PollHostEvents();
	Platform_InputUpdate();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_INPUT);
	return 1;
}

int NikoGetEnterKey(void)
{
	const bool *kb = SDL_GetKeyboardState(NULL);
	return (kb && kb[SDL_SCANCODE_RETURN]) ? 1 : 0;
}

// NOTE(aalhendi): VSyncCallback uses the PSX facade, but native owns the VBlank
// clock that emits the registered callback.
// NOTE(aalhendi): Native paces VBlank from PS1 NTSC video timing instead of
// rounded 60Hz. PSX-SPX lists NTSC as 263 scanlines/frame and about 3413 video
// cycles/scanline. With the NTSC GPU clock used here, this is ~59.817Hz, making
// VSync(2) roughly 29.909 FPS. This affects host wall pacing; game state still
// advances from emitted VBlank counts and retail RCNT1 ticks.
#define NATIVE_VBLANK_GPU_CYCLES 897619ull // 3413 * 263
#define NATIVE_GPU_CLOCK_HZ      53693175ull
#define NATIVE_VSYNC_CATCHUP_MAX 8
// NOTE(aalhendi): SDL_DelayPrecise handles most of the wait; the final window
// spins against SDL's performance counter so pacing follows the VBlank target.
#define NATIVE_VSYNC_SPIN_US     200

global_variable u64 s_nextVBlankCounter = 0;
global_variable u64 s_vblankStep = 0; // the time up to the next one
global_variable u64 s_vblankRemainder = 0;
global_variable int s_nativeVBlankCount = 0;

internal u64 Native_CounterFromMicroseconds(u64 freq, u64 microseconds)
{
	return (freq * microseconds) / 1000000;
}

internal void Native_AdvanceVBlankTarget(void)
{
	const u64 freq = SDL_GetPerformanceFrequency();
	// counter ticks per vblank = freq * (897619 / 53693175) sec, kept exact with a
	// running remainder. freq*897619 fits u64 for any realistic QPC frequency.
	const u64 numer = freq * NATIVE_VBLANK_GPU_CYCLES;

	const u64 step = NativePace_Step(numer / NATIVE_GPU_CLOCK_HZ);
	s_nextVBlankCounter += step;
	s_vblankStep = step;
	s_vblankRemainder += numer % NATIVE_GPU_CLOCK_HZ;
	if (s_vblankRemainder >= NATIVE_GPU_CLOCK_HZ)
	{
		s_nextVBlankCounter++;
		s_vblankRemainder -= NATIVE_GPU_CLOCK_HZ;
	}
	NativeBeat_Next(s_nextVBlankCounter, step);
}

internal void Native_EnsureVBlankTarget(void)
{
	const u64 now = SDL_GetPerformanceCounter();

	if (s_nextVBlankCounter == 0)
	{
		s_nextVBlankCounter = now;
		s_vblankRemainder = 0;
		Native_AdvanceVBlankTarget();
	}
}

internal void Native_WaitUntil(u64 target)
{
	const u64 freq = SDL_GetPerformanceFrequency();
	const u64 spinWindow = Native_CounterFromMicroseconds(freq, NATIVE_VSYNC_SPIN_US);

	const u64 start = SDL_GetPerformanceCounter();

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_VSYNC_WAIT);
	while (1)
	{
		const u64 now = SDL_GetPerformanceCounter();

		if (now >= target)
		{
			NativeRt_ReportWait(now - start);
			NativePerf_EndScope(NATIVE_PERF_BUCKET_VSYNC_WAIT);
			return;
		}

		u64 remaining = target - now;
		if (remaining <= spinWindow)
		{
			// NOTE(penta3): OS sleeps can wake late. Sleep while safely far from
			// the VBlank target (high-res waitable timer), then spin only this
			// final small window so the native VBlank emitter is paced by our
			// clock, not the OS scheduler.
			while (SDL_GetPerformanceCounter() < target)
			{
			}

			NativeRt_ReportWait(SDL_GetPerformanceCounter() - start);
			NativePerf_EndScope(NATIVE_PERF_BUCKET_VSYNC_WAIT);
			return;
		}

		u64 sleepUs = ((remaining - spinWindow) * 1000000) / freq;
		if (sleepUs > 0)
		{
			// Cross-platform precise sleep: SDL_DelayPrecise uses the best per-OS
			// primitive (Win32 high-res waitable timer, Linux clock_nanosleep) and
			// yields the CPU instead of busy-waiting. Waking slightly late is safe:
			// the vblank schedule is absolute, so no drift accumulates and the loop
			// re-checks against the target.
			SDL_DelayPrecise(sleepUs * 1000ull);
		}
	}
}

internal void Native_EmitVBlank(void)
{
	NativeRCnt_EmitVBlank();

	if (vsync_callback != NULL)
	{
		vsync_callback();
	}

	NativeAudio_StepVBlank();
	s_nativeVBlankCount++;
}

internal int Native_CatchUpDueVBlanks(void)
{
	int emittedVBlanks = 0;

	Native_EnsureVBlankTarget();

	// NOTE(aalhendi): Native host stalls can be much longer than retail frame
	// stalls, for example during window dragging or a debugger break. Replay a few
	// late VBlanks normally, but rebase pathological stalls instead of bursting
	// many callbacks into one host frame.
	{
		const u64 now = SDL_GetPerformanceCounter();

		if (now >= s_nextVBlankCounter)
		{
			const u64 freq = SDL_GetPerformanceFrequency();
			const u64 step = (freq * NATIVE_VBLANK_GPU_CYCLES) / NATIVE_GPU_CLOCK_HZ;
			const u64 dueApprox = ((now - s_nextVBlankCounter) / step) + 1;

			if (dueApprox > NATIVE_VSYNC_CATCHUP_MAX)
			{
				s_nextVBlankCounter = now;
				s_vblankRemainder = 0;
				NativeBeat_Forget();
				Native_AdvanceVBlankTarget();
				return 0;
			}
		}
	}

	while (SDL_GetPerformanceCounter() >= s_nextVBlankCounter)
	{
		const u64 now = SDL_GetPerformanceCounter();

		Native_EmitVBlank();
		emittedVBlanks++;

		if (emittedVBlanks >= NATIVE_VSYNC_CATCHUP_MAX)
		{
			// NOTE(aalhendi): Keep normal late frames faithful, but rebase if the
			// due count grew past the cap while we were replaying.
			s_nextVBlankCounter = now;
			s_vblankRemainder = 0;
			NativeBeat_Forget();
			Native_AdvanceVBlankTarget();
			break;
		}

		Native_AdvanceVBlankTarget();
	}

	return emittedVBlanks;
}

internal void Native_WaitAndEmitVBlank(void)
{
	Native_EnsureVBlankTarget();
	Native_WaitUntil(s_nextVBlankCounter);
	Native_EmitVBlank();
	Native_AdvanceVBlankTarget();
}

int VSync(int mode)
{
	int emittedVBlanks;

	if (mode < 0)
	{
		return s_nativeVBlankCount;
	}

	int requestedVBlanks = (mode == 0) ? 1 : mode;
	emittedVBlanks = 0;

#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_ConsumeVSyncPacket(requestedVBlanks, &emittedVBlanks))
	{
		for (s32 i = 0; i < emittedVBlanks; i++)
		{
			Native_WaitAndEmitVBlank();
		}

		return s_nativeVBlankCount;
	}
#endif

	emittedVBlanks += Native_CatchUpDueVBlanks();

	for (s32 i = 0; i < requestedVBlanks; i++)
	{
		Native_WaitAndEmitVBlank();
		emittedVBlanks++;
	}

#if defined(CTR_INTERNAL)
	NativeReplayScheduler_RecordVSyncPacket(emittedVBlanks);
#endif

	return s_nativeVBlankCount;
}

void Platform_EmitDueVBlanks(void)
{
#if defined(CTR_INTERNAL)
	// A replay hands its VBlanks out through VSync() alone.
	if (NativeReplayScheduler_IsPlaying())
	{
		return;
	}
#endif

	const int emittedVBlanks = Native_CatchUpDueVBlanks();
#if defined(CTR_INTERNAL)
	NativeReplayScheduler_RecordVSyncPacket(emittedVBlanks);
#endif
	(void)emittedVBlanks;
}

u64 Platform_NextVBlank(u64 *step)
{
	Native_EnsureVBlankTarget();
	*step = s_vblankStep;
	return s_nextVBlankCounter;
}

void Platform_WaitUntil(u64 time)
{
	NativeBeat_Open();
	Native_WaitUntil(time);
	NativeBeat_Close();
}

int Platform_GetVBlankCount(void)
{
	return s_nativeVBlankCount;
}

void Platform_WaitUntilVBlank(int targetVBlank)
{
	int emittedVBlanks = 0;
	int requestedVBlanks = targetVBlank - s_nativeVBlankCount;

	if (requestedVBlanks <= 0)
	{
		return;
	}

#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_ConsumeVSyncPacket(requestedVBlanks, &emittedVBlanks))
	{
		for (s32 i = 0; i < emittedVBlanks; i++)
		{
			Native_WaitAndEmitVBlank();
		}

		return;
	}
#endif

	emittedVBlanks += Native_CatchUpDueVBlanks();

	while (s_nativeVBlankCount < targetVBlank)
	{
		Native_WaitAndEmitVBlank();
		emittedVBlanks++;
	}

#if defined(CTR_INTERNAL)
	NativeReplayScheduler_RecordVSyncPacket(emittedVBlanks);
#endif
}
