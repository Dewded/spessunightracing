#include <platform.h>
#include "ctr_scratchpad.h"
#include "platform/native_memory.h"
#if defined(CTR_INTERNAL)
#include "platform/native_checkpoint.h"
#endif

#include <common.h>
#include <macros.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Native uses the NTSC-U 926 mempack window inside the retail 2 MiB address
// space so memory regressions fail here as they would on PSX.
#define CTR_NATIVE_MEMPACK_BUFFER_SIZE  0x200000u
#define CTR_NATIVE_MEMPACK_START_OFFSET 0xba9f0u
#define CTR_NATIVE_MEMPACK_SIZE         0x144e10u

CTR_STATIC_ASSERT(CTR_NATIVE_MEMPACK_START_OFFSET + CTR_NATIVE_MEMPACK_SIZE + MEMPACK_PS1_END_GUARD_SIZE == CTR_NATIVE_MEMPACK_BUFFER_SIZE);

union NativeScratchpadStorage
{
	u8 bytes[CTR_SCRATCHPAD_SIZE];
	u32 words[CTR_SCRATCHPAD_SIZE / sizeof(u32)];
};

CTR_STATIC_ASSERT(sizeof(union NativeScratchpadStorage) == CTR_SCRATCHPAD_SIZE);

global_variable char s_mempackMemory[CTR_NATIVE_MEMPACK_BUFFER_SIZE];
global_variable struct PlatformMempackArena s_mempackArena;
global_variable union NativeScratchpadStorage s_scratchpadMemory;
u8 *gCTRNativeScratchpadBase;

void Platform_InitScratchpad(void)
{
#if defined(CTR_NATIVE)
	gCTRNativeScratchpadBase = &s_scratchpadMemory.bytes[0];
	memset(&s_scratchpadMemory, 0, sizeof(s_scratchpadMemory));
#endif
}

void Platform_ConfigureMempackArena(void)
{
	s_mempackArena.base = &s_mempackMemory[0];
	s_mempackArena.start = &s_mempackMemory[CTR_NATIVE_MEMPACK_START_OFFSET];
	s_mempackArena.endOfMemory = &s_mempackMemory[CTR_NATIVE_MEMPACK_BUFFER_SIZE];
	s_mempackArena.size = CTR_NATIVE_MEMPACK_SIZE;
	s_mempackArena.backingSize = CTR_NATIVE_MEMPACK_BUFFER_SIZE;
}

const struct PlatformMempackArena *Platform_InitMempackArena(void)
{
	memset(s_mempackMemory, 0, sizeof(s_mempackMemory));
	Platform_ConfigureMempackArena();
#if defined(CTR_INTERNAL)
	NativeCheckpoint_OnMempackArenaReset();
#endif

	return &s_mempackArena;
}

const struct PlatformMempackArena *Platform_GetMempackArena(void)
{
	return &s_mempackArena;
}

void *Platform_GetMempackBacking(void)
{
	return &s_mempackMemory[0];
}

int Platform_GetMempackBackingSize(void)
{
	return (int)sizeof(s_mempackMemory);
}

// A guest level's memory (see native_guest.h). A level of the disc had to fit the
// PS1's own along with everything else.
#define NATIVE_GUEST_BUFFER_SIZE 0x180000u

global_variable u32 s_guestMemory[NATIVE_GUEST_BUFFER_SIZE / sizeof(u32)];

void *NativeGuest_Memory(u32 *size)
{
	*size = sizeof(s_guestMemory);
	return s_guestMemory;
}

b32 NativeGuest_Owns(const void *start, u32 size)
{
	const u32 offset = (u32)start - (u32)&s_guestMemory[0];
	return (size <= sizeof(s_guestMemory)) && (offset <= sizeof(s_guestMemory) - size);
}

// Which words of the game's memory, and then of the guest's, the loader turned into
// pointers. On the PS1 a pointer (0x80xxxxxx) can be told from data by its sign, here
// it can't.
#define NATIVE_POINTER_SLOT_WORDS ((CTR_NATIVE_MEMPACK_BUFFER_SIZE + NATIVE_GUEST_BUFFER_SIZE) / sizeof(u32))

global_variable u32 s_pointerSlotBits[NATIVE_POINTER_SLOT_WORDS / 32];

internal b32 Platform_PointerSlotIndex(const void *slot, u32 *index)
{
	u32 offset = (u32)slot - (u32)&s_mempackMemory[0];

	if (offset >= sizeof(s_mempackMemory))
	{
		offset = (u32)slot - (u32)&s_guestMemory[0];
		if (offset >= sizeof(s_guestMemory))
		{
			return false;
		}
		offset += sizeof(s_mempackMemory);
	}
	*index = offset / sizeof(u32);
	return true;
}

// A file was loaded over whatever was here before.
void Platform_ClearPointerSlots(const void *start, u32 size)
{
	u32 index;

	if (!Platform_PointerSlotIndex(start, &index))
	{
		return;
	}
	for (u32 left = (size + 3) / sizeof(u32); (left > 0) && (index < NATIVE_POINTER_SLOT_WORDS); left--, index++)
	{
		s_pointerSlotBits[index >> 5] &= ~(1u << (index & 31));
	}
}

void Platform_MarkPointerSlot(const void *slot)
{
	u32 index;

	if (Platform_PointerSlotIndex(slot, &index))
	{
		s_pointerSlotBits[index >> 5] |= 1u << (index & 31);
	}
}

// A word of a loaded file that is known to be data, even if it looks like an address.
b32 Platform_IsPlainWord(const void *slot)
{
	u32 index;

	return Platform_PointerSlotIndex(slot, &index) && ((s_pointerSlotBits[index >> 5] & (1u << (index & 31))) == 0);
}

void Platform_RepairResidentPointers(s32 activeMempackIndex)
{
	if ((activeMempackIndex < 0) || (activeMempackIndex >= 4))
	{
		activeMempackIndex = 0;
	}

	// NOTE(aalhendi): Native keeps retail-shaped global data, but pointer aliases
	// must target this process's static storage. This also moves GCC's
	// initializer-only memcard helper global out of the live state graph so
	// checkpoints capture the actual memcard buffer.
	sdata = &sdata_static;
	sdata_static.gGT = &sdata_static.gameTracker;
	sdata_static.gGamepads = &sdata_static.gamepadSystem;
	sdata_static.PtrMempack = &sdata_static.mempack[activeMempackIndex];
	sdata_static.ptrToMemcardBuffer1 = &sdata_static.memcardBytes[0];
	sdata_static.ptrToMemcardBuffer2 = &sdata_static.memcardBytes[0];
}
