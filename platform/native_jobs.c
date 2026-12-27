#include "platform/native_jobs.h"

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
