#ifndef NATIVE_JOBS_H
#define NATIVE_JOBS_H

#include <macros.h>

// Runs job(context, 0) to job(context, count - 1) spread over the processor's
// cores and returns when all are done. Jobs must not depend on each other.
void Platform_RunJobs(void (*job)(void *context, s32 index), void *context, s32 count);

// Runs one job beside the game, which goes on meanwhile: for what waits for the disk.
// The next one waits until this one is done.
void Platform_RunBeside(void (*job)(void *context), void *context);
// Returns when nothing runs beside the game any more.
void Platform_FinishBeside(void);

#endif
