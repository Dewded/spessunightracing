#ifndef NATIVE_BEAT_H
#define NATIVE_BEAT_H

#include <ctr_types.h>

// The music's clock. The PS1's screen interrupted the game 60 times a second, whatever it was
// busy with, to play the next bit of the music and of the sounds. Here the game does that
// itself when it comes to wait for the screen. When something takes long that is too late:
// the music hangs, and then hurries.
//
// So there is a second one who can play it. It only does while the game says that it has no
// business with the sound (between Open and Close), and only a beat the game is late with.
// The game then leaves that beat out. As long as the game is in time, nothing is different.

// --no-beat-thread: only the game plays.
void NativeBeat_ConfigureFromArgs(int argc, char **argv);
void NativeBeat_SetOff(b32 off);

// From Open until Close the game's thread doesn't touch any sound, and has no VBlank. They can
// be nested, and do nothing on other threads.
void NativeBeat_Open(void);
void NativeBeat_Close(void);
// Meanwhile Open does nothing. For the game's thread, while nothing is open.
void NativeBeat_Hold(b32 on);
// Once in a while, where nothing may be open. What was left open is closed, and the log tells.
void NativeBeat_CloseAll(void);

// Plays what is due right now, for a game that has something else to do before its VBlank.
void NativeBeat_PlayDue(void);

// The game's VBlank: plays its beat, unless that is done.
void NativeBeat_Play(void (*play)(void));

// The next VBlank of the game is due then, and one every step from there on.
void NativeBeat_Next(u64 due, u64 step);

// The game leaves out all VBlanks it is late with.
void NativeBeat_Forget(void);

// Nothing to play until the game plays the next time.
void NativeBeat_Stop(void);

// How many beats the game was too late for, since the start.
u32 NativeBeat_Saved(void);

void NativeBeat_Shutdown(void);

#endif
