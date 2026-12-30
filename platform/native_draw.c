#include <platform/native_draw.h>

#include <platform.h>
#include <platform/native_beat.h>
#include <platform/native_log.h>
#include <platform/native_perf.h>

#include <SDL3/SDL.h>

#include <string.h>

extern SDL_Window *g_window;

global_variable struct
{
	enum NativeDrawMode mode;
	SDL_Thread *thread;
	SDL_ThreadID threadId;
	SDL_ThreadID gameId;
	SDL_Semaphore *go;
	SDL_Semaphore *done;
	b32 failed; // the draw thread can't have the card: the game thread draws

	// Only the game thread changes these, and the draw thread reads them after "go".
	SDL_GLContext card;
	b32 cardAway; // the draw thread has it, also while it does nothing
	b32 busy;
	b32 giveBack; // the card, no picture
	b32 quit;
	u64 sent; // when the picture was handed over
	void (*picture)(void);
	void (*after)(void);

	b32 refused; // from the draw thread, by "done"
} s_nativeDraw;

void NativeDraw_ConfigureFromArgs(int argc, char **argv)
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--no-draw-thread") == 0)
		{
			s_nativeDraw.mode = NATIVE_DRAW_AT_ONCE;
		}
		if (strcmp(argv[i], "--draw-late") == 0)
		{
			s_nativeDraw.mode = NATIVE_DRAW_AT_LAST;
		}
	}
}

void NativeDraw_SetMode(enum NativeDrawMode mode)
{
	NativeDraw_Wait();
	s_nativeDraw.mode = mode;
}

enum NativeDrawMode NativeDraw_GetMode(void)
{
	return s_nativeDraw.mode;
}

b32 NativeDraw_OnThread(void)
{
	return (s_nativeDraw.thread != NULL) && (SDL_GetCurrentThreadID() == s_nativeDraw.threadId);
}

b32 NativeDraw_HaveCard(void)
{
	return !s_nativeDraw.cardAway || NativeDraw_OnThread();
}

internal int SDLCALL NativeDraw_Thread(void *data)
{
	(void)data;
	s_nativeDraw.threadId = SDL_GetCurrentThreadID();
	SDL_SignalSemaphore(s_nativeDraw.done);
	for (;;)
	{
		SDL_WaitSemaphore(s_nativeDraw.go);
		if (s_nativeDraw.quit)
		{
			return 0;
		}
		s_nativeDraw.refused = false;
		if (s_nativeDraw.giveBack)
		{
			SDL_GL_MakeCurrent(g_window, NULL);
		}
		else if (!SDL_GL_MakeCurrent(g_window, s_nativeDraw.card)) // nothing to do when it has it already
		{
			s_nativeDraw.refused = true;
		}
		else
		{
			NativePerf_AddDrawTime(NATIVE_PERF_BUCKET_DRAW_START, SDL_GetPerformanceCounter() - s_nativeDraw.sent);
			s_nativeDraw.picture();
		}
		SDL_SignalSemaphore(s_nativeDraw.done);
	}
}

// Whether there is a draw thread, and it may have the card.
internal b32 NativeDraw_Ready(void)
{
	if (s_nativeDraw.failed || (SDL_GetNumLogicalCPUCores() < 2))
	{
		return false;
	}
	if (s_nativeDraw.thread == NULL)
	{
		s_nativeDraw.go = SDL_CreateSemaphore(0);
		s_nativeDraw.done = SDL_CreateSemaphore(0);
		if ((s_nativeDraw.go != NULL) && (s_nativeDraw.done != NULL))
		{
			s_nativeDraw.thread = SDL_CreateThread(NativeDraw_Thread, "draw", NULL);
		}
		if (s_nativeDraw.thread == NULL)
		{
			Platform_LogWarn("[Draw] No thread to draw on: %s\n", SDL_GetError());
			s_nativeDraw.failed = true;
			return false;
		}
		SDL_WaitSemaphore(s_nativeDraw.done);
		NativePerf_SetDrawThread(s_nativeDraw.threadId);
	}
	if (!s_nativeDraw.cardAway)
	{
		s_nativeDraw.card = SDL_GL_GetCurrentContext();
		if ((s_nativeDraw.card == NULL) || !SDL_GL_MakeCurrent(g_window, NULL))
		{
			Platform_LogWarn("[Draw] The graphics card stays with the game: %s\n", SDL_GetError());
			s_nativeDraw.failed = true;
			return false;
		}
		s_nativeDraw.cardAway = true;
	}
	return true;
}

void NativeDraw_Run(void (*picture)(void), void (*after)(void))
{
	NativeDraw_Wait();
	s_nativeDraw.picture = picture;
	s_nativeDraw.after = after;
	s_nativeDraw.gameId = SDL_GetCurrentThreadID();
	if ((s_nativeDraw.mode == NATIVE_DRAW_BESIDE) && NativeDraw_Ready())
	{
		s_nativeDraw.busy = true;
		s_nativeDraw.sent = SDL_GetPerformanceCounter();
		SDL_SignalSemaphore(s_nativeDraw.go);
		return;
	}
	NativeDraw_TakeCard();
	s_nativeDraw.busy = true;
	if (s_nativeDraw.mode != NATIVE_DRAW_AT_LAST)
	{
		NativeDraw_Wait();
	}
}

// Gets the card back from the draw thread, which has nothing to do.
internal void NativeDraw_Fetch(void)
{
	s_nativeDraw.giveBack = true;
	SDL_SignalSemaphore(s_nativeDraw.go);
	SDL_WaitSemaphore(s_nativeDraw.done);
	s_nativeDraw.giveBack = false;
	s_nativeDraw.cardAway = false;
	if (!SDL_GL_MakeCurrent(g_window, s_nativeDraw.card))
	{
		Platform_LogError("[Draw] Lost the graphics card: %s\n", SDL_GetError());
	}
}

void NativeDraw_Wait(void)
{
	if (!s_nativeDraw.busy || (SDL_GetCurrentThreadID() != s_nativeDraw.gameId))
	{
		return;
	}
	if (s_nativeDraw.cardAway)
	{
		NativePerf_BeginScope(NATIVE_PERF_BUCKET_DRAW_WAIT);
		NativeBeat_Open();
		SDL_WaitSemaphore(s_nativeDraw.done);
		NativeBeat_Close();
		NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_WAIT);
		s_nativeDraw.busy = false;
		if (s_nativeDraw.refused)
		{
			Platform_LogWarn("[Draw] The draw thread can't use the graphics card, the game draws itself\n");
			s_nativeDraw.failed = true;
			NativeDraw_Fetch();
			s_nativeDraw.picture();
		}
	}
	else
	{
		// What the picture itself waits for is done.
		s_nativeDraw.busy = false;
		NativeBeat_Open();
		s_nativeDraw.picture();
		NativeBeat_Close();
	}
	s_nativeDraw.after();
}

void NativeDraw_TakeCard(void)
{
	NativeDraw_Wait();
	if (!NativeDraw_HaveCard())
	{
		NativeDraw_Fetch();
	}
}

void NativeDraw_Shutdown(void)
{
	if (s_nativeDraw.thread == NULL)
	{
		return;
	}
	NativeDraw_TakeCard();
	s_nativeDraw.quit = true;
	SDL_SignalSemaphore(s_nativeDraw.go);
	SDL_WaitThread(s_nativeDraw.thread, NULL);
	SDL_DestroySemaphore(s_nativeDraw.go);
	SDL_DestroySemaphore(s_nativeDraw.done);
	memset(&s_nativeDraw, 0, sizeof(s_nativeDraw));
	s_nativeDraw.mode = NATIVE_DRAW_AT_ONCE;
}
