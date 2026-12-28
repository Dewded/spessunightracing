#ifndef PLATFORM_NATIVE_MEMORY_H
#define PLATFORM_NATIVE_MEMORY_H

#include <macros.h>

void Platform_ConfigureMempackArena(void);
void Platform_RepairResidentPointers(s32 activeMempackIndex);
void *Platform_GetMempackBacking(void);
int Platform_GetMempackBackingSize(void);
void Platform_ClearPointerSlots(const void *start, u32 size);
void Platform_MarkPointerSlot(const void *slot);
b32 Platform_IsPlainWord(const void *slot);

#endif
