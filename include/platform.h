#ifndef PLATFORM_H
#define PLATFORM_H

struct PlatformMempackArena
{
	void *base;
	void *start;
	void *endOfMemory;
	int size;
	int backingSize;
};

void Platform_Init(const char *title, int width, int height);
void Platform_Shutdown(void);
void Platform_InitScratchpad(void);
const struct PlatformMempackArena *Platform_InitMempackArena(void);
const struct PlatformMempackArena *Platform_GetMempackArena(void);
void Platform_BeginFrame(void);
int Platform_BeginScene(void);
void Platform_EndScene(void);
void Platform_EndFrame(void);
// What the drawing needs to know of the frame the game has built.
void Platform_HandOver(void);
// DrawOTag for the last ordering table of a frame, one that nothing of the game but the
// drawing looks at any more. It may be drawn while the game goes on with the next frame
// (platform/native_draw.h); DrawSync waits for it.
void Platform_SubmitPicture(u32 *ot);
void Platform_PresentVRAMDisplay(void);
void Platform_PinVRAMDisplayFrames(int frameCount);
void Platform_PinVRAMDisplayRect(int x, int y, int w, int h, int frameCount);
int Platform_GetVBlankCount(void);
void Platform_WaitUntilVBlank(int targetVBlank);
// Emits the VBlanks that already passed, without waiting for the next one.
void Platform_EmitDueVBlanks(void);
void Platform_PollHostEvents(void);
int Platform_PollInput(void);

#if defined(CTR_NATIVE)
#include "platform/native_display.h"
#include "platform/native_memory.h"
#include "platform/native_quickstart.h"

int NikoGetEnterKey(void);
#endif

#endif
