#ifndef NATIVE_PACE_H
#define NATIVE_PACE_H

#include <ctr_types.h>

// Keeps the game in step with the screen. The PS1's picture came 59.8 times a second and
// a monitor's comes 60 times, so on its own every few seconds a picture of the game would
// stay on the screen for one refresh too many.

// Not in step: the PS1's own speed, whatever the screen does.
void NativePace_SetFree(b32 on);

// How long until the next VBlank of the game, in ticks of SDL_GetPerformanceCounter().
// retail: how long it would be on a PS1. Asked for once for each.
u64 NativePace_Step(u64 retail);

// The picture is on its way to the screen: now, or when the graphics card is done with it.
void NativePace_Presented(u64 done);

// For how many refreshes of the screen the picture before the last one was shown; 0: unknown.
s32 NativePace_Refreshes(void);
// How many pictures there are for two VBlanks: 1, 2 or 4. And how many of them were shown for
// a refresh or more too many, since this was asked last.
void NativePace_SetPictures(s32 count);
s32 NativePace_TakeSlips(void);

// In step right now, and how many refreshes a second the screen has (0: unknown).
b32 NativePace_InStep(void);
float NativePace_ScreenHz(void);
// How long ago the last refresh was that Windows told of, in seconds.
float NativePace_Age(void);

#endif
