#ifndef NATIVE_DRAW_H
#define NATIVE_DRAW_H

#include <macros.h>

// Drawing beside the game, as on the PS1: its graphics chip drew one picture while the
// processor built the next one. The game always had two buffers for that.
//
// The game thread hands a finished picture over with NativeDraw_Run and goes on. From
// then until NativeDraw_Wait, what the picture is made of belongs to the draw thread:
// the graphics card, the PS1 video memory and the drawing side of each native_*.c file.
// Whatever else needs those waits first. Everybody calls NativeDraw_Wait and
// NativeDraw_TakeCard freely: when there is nothing to wait for they cost next to nothing.

enum NativeDrawMode
{
	NATIVE_DRAW_BESIDE,  // on a thread of its own
	NATIVE_DRAW_AT_ONCE, // by the game thread, before it goes on
	NATIVE_DRAW_AT_LAST, // by the game thread, as late as can be: for tests, whether the picture
	                     // still gets what it was handed over with
	NATIVE_DRAW_MODE_COUNT,
};

void NativeDraw_ConfigureFromArgs(int argc, char **argv);
void NativeDraw_SetMode(enum NativeDrawMode mode);
enum NativeDrawMode NativeDraw_GetMode(void);

// Draws a picture. "after" comes later, on the game thread, before it touches anything of
// the picture's again.
void NativeDraw_Run(void (*picture)(void), void (*after)(void));

// Until the last picture is drawn. Only the game thread waits, for the others it does nothing.
void NativeDraw_Wait(void);

// The same, and the caller may use the graphics card.
void NativeDraw_TakeCard(void);

// Whether the caller could use the card right now.
b32 NativeDraw_HaveCard(void);

b32 NativeDraw_OnThread(void);

void NativeDraw_Shutdown(void);

#endif
