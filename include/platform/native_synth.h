#ifndef PLATFORM_NATIVE_SYNTH_H
#define PLATFORM_NATIVE_SYNTH_H

#include <macros.h>

// A few sounds that are made on the spot, for tracks that are not on the disc and
// so have none of their own. loud: 0 to 1. pan: -1 left, 1 right.

// A steel string, plucked.
void NativeSynth_Pluck(float hz, float loud, float pan);
// Thunder, this many seconds from now.
void NativeSynth_Thunder(float loud, float delay);
// Rain falls while this is called every frame, and stops shortly after it is not.
// Something falls into something wet; thick: 0 water, 1 lava.
void NativeSynth_Splash(float loud, float pan, float thick);
void NativeSynth_Rain(float loud);
void NativeSynth_Silence(void);

// For the mixer, with the output locked: adds one frame.
void NativeSynth_MixNoLock(int *left, int *right);

#endif
