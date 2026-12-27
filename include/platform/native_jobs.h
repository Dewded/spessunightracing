#ifndef NATIVE_JOBS_H
#define NATIVE_JOBS_H

#include <macros.h>

// Runs job(context, 0) to job(context, count - 1) spread over the processor's
// cores and returns when all are done. Jobs must not depend on each other.
void Platform_RunJobs(void (*job)(void *context, s32 index), void *context, s32 count);

#endif
