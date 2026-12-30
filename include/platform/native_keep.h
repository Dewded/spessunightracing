#ifndef NATIVE_KEEP_H
#define NATIVE_KEEP_H

#include <macros.h>

// Everything the game remembers: all of its memory, as a PS1 would have it, the memory of
// a guest level, the geometry processor's registers and the state of rand(). Between the
// two calls the game's code may do anything to it, and it will never have happened.
// What the native code keeps for itself is not among it.

// False: there is no room for it, or it is kept already.
b32 NativeKeep_Take(void);
void NativeKeep_PutBack(void);
// How many bytes had to be put back the last time.
u32 NativeKeep_Changed(void);

#endif
