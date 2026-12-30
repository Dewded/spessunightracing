#include "platform/native_jobs.h"
#include "platform/native_beat.h"

#include <SDL3/SDL.h>

#define NATIVE_JOBS_MAX_THREADS 16

struct NativeJobs
{
	void (*job)(void *context, s32 index);
	void *context;
	s32 count;
	SDL_AtomicInt next;
};

internal int SDLCALL NativeJobs_Work(void *data)
{
	struct NativeJobs *jobs = (struct NativeJobs *)data;
	for (;;)
	{
		const s32 index = SDL_AddAtomicInt(&jobs->next, 1);
		if (index >= jobs->count)
		{
			return 0;
		}
		jobs->job(jobs->context, index);
	}
}

void Platform_RunJobs(void (*job)(void *context, s32 index), void *context, s32 count)
{
	struct NativeJobs jobs = {job, context, count, {0}};
	SDL_Thread *thread[NATIVE_JOBS_MAX_THREADS];
	const s32 helpers = SDL_clamp(SDL_min(SDL_GetNumLogicalCPUCores(), count) - 1, 0, NATIVE_JOBS_MAX_THREADS);
	for (s32 i = 0; i < helpers; i++)
	{
		// A thread that cannot start is no loss: the others take its share.
		thread[i] = SDL_CreateThread(NativeJobs_Work, "jobs", &jobs);
	}
	NativeJobs_Work(&jobs);
	for (s32 i = 0; i < helpers; i++)
	{
		SDL_WaitThread(thread[i], NULL);
	}
}

struct NativeBeside
{
	SDL_Thread *thread;
	void (*job)(void *context);
	void *context;
};

global_variable struct NativeBeside s_nativeBeside;

internal int SDLCALL NativeBeside_Work(void *data)
{
	const struct NativeBeside *beside = (const struct NativeBeside *)data;
	beside->job(beside->context);
	return 0;
}

void Platform_FinishBeside(void)
{
	if (s_nativeBeside.thread != NULL)
	{
		NativeBeat_Open();
		SDL_WaitThread(s_nativeBeside.thread, NULL);
		NativeBeat_Close();
		s_nativeBeside.thread = NULL;
	}
}

void Platform_RunBeside(void (*job)(void *context), void *context)
{
	Platform_FinishBeside();
	s_nativeBeside.job = job;
	s_nativeBeside.context = context;
	s_nativeBeside.thread = SDL_CreateThread(NativeBeside_Work, "beside", &s_nativeBeside);
	if (s_nativeBeside.thread == NULL)
	{
		// Then the game has to wait after all.
		NativeBeat_Open();
		job(context);
		NativeBeat_Close();
	}
}
