#ifndef NATIVE_HITCH_H
#define NATIVE_HITCH_H

#include <platform/native_perf.h>

// Writes down which pictures of a race came late and what took the time. Nothing is
// written while a race runs: it all goes to the log once the race is over.

// After each frame of the game: how long its parts took.
void NativeHitch_Frame(const struct NativePerfFrameInfo *info, const f64 *bucketMs, u64 now);
// Something happened that may take a while: named with this picture, or the next, if it
// comes late. The text has to last.
void NativeHitch_Note(const char *what);
// What there is so far.
void NativeHitch_Write(void);

#endif
