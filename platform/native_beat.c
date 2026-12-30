#include <platform/native_beat.h>

#include <common.h>
#include <platform/native_audio.h>
#include <platform/native_log.h>
#include <platform/native_replay_scheduler.h>

#include <SDL3/SDL.h>

#include <string.h>

// The game is given this long to play a beat itself.
#define NATIVE_BEAT_LATE_US  1500
#define NATIVE_BEAT_SLEEP_US 20000 // at most, and as long as there is nothing to play
#define NATIVE_BEAT_SHORT_US 500   // at least
#define NATIVE_BEAT_MOST     8     // so many at once: the game leaves out more than that, too

global_variable struct
{
	b32 off;
	b32 failed;
	SDL_Thread *thread;
	SDL_ThreadID gameId; // the one that played first
	SDL_Mutex *sound;    // the game has it, except between Open and Close
	s32 open;            // how deep
	b32 given;           // the game has let go of it
	b32 held;            // not even then
	b32 told;            // that something was left open

	// Only for the one who has the mutex.
	void (*play)(void);
	u64 due; // the game's next VBlank
	u64 step;
	s32 ahead; // so many beats are played from that VBlank on
	u32 saved;
	b32 quit;
} s_nativeBeat;

void NativeBeat_ConfigureFromArgs(int argc, char **argv)
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--no-beat-thread") == 0)
		{
			s_nativeBeat.off = true;
		}
	}
}

void NativeBeat_SetOff(b32 off)
{
	s_nativeBeat.off = off;
}

// Plays what the game is that late with. Returns how long there is nothing to do, in ticks.
internal u64 NativeBeat_PlayLate(u64 second, u64 late)
{
	// The game is in the middle of something: the PS1 kept its interrupt waiting then, too.
	if ((s_nativeBeat.play == NULL) || (s_nativeBeat.step == 0) || (sdata->criticalSectionCount != 0))
	{
		return second * NATIVE_BEAT_SLEEP_US / 1000000u;
	}
	for (;;)
	{
		const u64 due = s_nativeBeat.due + (u64)s_nativeBeat.ahead * s_nativeBeat.step + late;
		const u64 now = SDL_GetPerformanceCounter();
		if (now < due)
		{
			return due - now;
		}
		const u64 missed = (now - due) / s_nativeBeat.step;
		if (missed >= NATIVE_BEAT_MOST)
		{
			// Nobody could play for that long. They are gone, as they are for the game.
			s_nativeBeat.ahead += (s32)SDL_min(missed, 1000000u);
		}
		s_nativeBeat.play();
		s_nativeBeat.ahead++;
		s_nativeBeat.saved += (late > 0) ? 1 : 0;
	}
}

internal int SDLCALL NativeBeat_Thread(void *data)
{
	const u64 second = SDL_GetPerformanceFrequency();
	const u64 late = second * NATIVE_BEAT_LATE_US / 1000000u;
	(void)data;
	SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
	for (;;)
	{
		SDL_LockMutex(s_nativeBeat.sound);
		const b32 quit = s_nativeBeat.quit;
		const u64 wait = quit ? 0 : NativeBeat_PlayLate(second, late);
		SDL_UnlockMutex(s_nativeBeat.sound);
		if (quit)
		{
			return 0;
		}
		const u64 us = wait * 1000000u / second;
		SDL_DelayNS(SDL_clamp(us, NATIVE_BEAT_SHORT_US, NATIVE_BEAT_SLEEP_US) * 1000u);
	}
}

internal b32 NativeBeat_Start(void)
{
	s_nativeBeat.sound = SDL_CreateMutex();
	if (s_nativeBeat.sound != NULL)
	{
		SDL_LockMutex(s_nativeBeat.sound);
		s_nativeBeat.thread = SDL_CreateThread(NativeBeat_Thread, "beat", NULL);
	}
	if (s_nativeBeat.thread == NULL)
	{
		Platform_LogWarn("[Beat] No thread for the music's clock: %s\n", SDL_GetError());
		s_nativeBeat.failed = true;
		return false;
	}
	return true;
}

// A replay of what was pressed plays the sound picture by picture.
internal b32 NativeBeat_Allowed(void)
{
	if (s_nativeBeat.off || s_nativeBeat.failed || s_nativeBeat.held || NativeAudio_IsDeterministicRenderMode())
	{
		return false;
	}
#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_IsPlaying())
	{
		return false;
	}
#endif
	return (s_nativeBeat.thread != NULL) || NativeBeat_Start();
}

internal b32 NativeBeat_IsGame(void)
{
	return (s_nativeBeat.gameId != 0) && (SDL_GetCurrentThreadID() == s_nativeBeat.gameId);
}

void NativeBeat_Open(void)
{
	if (!NativeBeat_IsGame())
	{
		return;
	}
	if ((s_nativeBeat.open++ == 0) && NativeBeat_Allowed())
	{
		s_nativeBeat.given = true;
		SDL_UnlockMutex(s_nativeBeat.sound);
	}
}

void NativeBeat_Close(void)
{
	if (!NativeBeat_IsGame() || (s_nativeBeat.open == 0))
	{
		return;
	}
	if ((--s_nativeBeat.open == 0) && s_nativeBeat.given)
	{
		SDL_LockMutex(s_nativeBeat.sound);
		s_nativeBeat.given = false;
	}
}

void NativeBeat_Hold(b32 on)
{
	s_nativeBeat.held = on;
}

void NativeBeat_CloseAll(void)
{
	if (!NativeBeat_IsGame() || (s_nativeBeat.open == 0))
	{
		return;
	}
	if (!s_nativeBeat.told)
	{
		s_nativeBeat.told = true;
		Platform_LogWarn("[Beat] The sound was left open (%d deep)\n", (int)s_nativeBeat.open);
	}
	s_nativeBeat.open = 1;
	NativeBeat_Close();
}

void NativeBeat_PlayDue(void)
{
	if (NativeBeat_IsGame() && (s_nativeBeat.open == 0) && NativeBeat_Allowed())
	{
		NativeBeat_PlayLate(SDL_GetPerformanceFrequency(), 0);
	}
}

void NativeBeat_Play(void (*play)(void))
{
	if (s_nativeBeat.gameId == 0)
	{
		s_nativeBeat.gameId = SDL_GetCurrentThreadID();
	}
	s_nativeBeat.play = play;
	if (s_nativeBeat.ahead > 0)
	{
		return;
	}
	play();
	s_nativeBeat.ahead = 1;
}

void NativeBeat_Next(u64 due, u64 step)
{
	s_nativeBeat.due = due;
	s_nativeBeat.step = step;
	s_nativeBeat.ahead = SDL_max(s_nativeBeat.ahead - 1, 0);
}

void NativeBeat_Forget(void)
{
	s_nativeBeat.ahead = 0;
}

void NativeBeat_Stop(void)
{
	s_nativeBeat.play = NULL;
}

u32 NativeBeat_Saved(void)
{
	return s_nativeBeat.saved;
}

void NativeBeat_Shutdown(void)
{
	if ((s_nativeBeat.thread != NULL) && NativeBeat_IsGame())
	{
		if (s_nativeBeat.given)
		{
			SDL_LockMutex(s_nativeBeat.sound);
		}
		s_nativeBeat.quit = true;
		SDL_UnlockMutex(s_nativeBeat.sound);
		SDL_WaitThread(s_nativeBeat.thread, NULL);
		SDL_DestroyMutex(s_nativeBeat.sound);
	}
	memset(&s_nativeBeat, 0, sizeof(s_nativeBeat));
	s_nativeBeat.off = true;
}
