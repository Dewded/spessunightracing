#ifndef PLATFORM_NATIVE_GUEST_H
#define PLATFORM_NATIVE_GUEST_H

#include <macros.h>

// A guest: a second level next to the one the game has loaded, for the picture
// behind the settings screen (see SpecialNightsDiscTrack.c).
//
// It has memory of its own, and its textures and palettes lie in a part of the
// native texture bank that is laid out like PS1 VRAM. So the level keeps every
// number it has on the disc, and nothing the game has loaded is written over.
// While the guest is drawn, its polygons are noted by where they lie in memory;
// the renderer looks up the textures of those in the guest's part.

// Room for one level file. What was there before is gone.
void *NativeGuest_Memory(u32 *size);
b32 NativeGuest_Owns(const void *start, u32 size);

// 1024x512 cells for its textures, uploaded with the next VRAM update.
u16 *NativeGuest_LockTextures(void);
// The texture page bits (NATIVE_TPAGE_BANK) for a texture in the guest's memory; else 0.
u32 NativeGuest_TextureBits(const void *layout);

// A frame begins whose polygons will lie in [primStart, primEnd).
void NativeGuest_NewFrame(const void *primStart, const void *primEnd);
// Polygons made between these two are the guest's.
void NativeGuest_BeginDrawing(const void *primCursor);
void NativeGuest_EndDrawing(const void *primCursor);
b32 NativeGuest_Drew(const void *prim);

// Drew answers for the frames up to here, whatever the game does after that.
void NativeGuest_HandOver(void);

#endif
