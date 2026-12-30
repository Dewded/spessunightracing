#ifndef NATIVE_RENDERER_H
#define NATIVE_RENDERER_H

#include <platform/native_renderer_types.h>

int NativeRenderer_InitialiseRender(char *windowName, int width, int height, int fullscreen);
int NativeRenderer_InitialisePSX(void);
void NativeRenderer_Shutdown(void);
void NativeRenderer_ResetDevice(void);
void NativeRenderer_BeginScene(void);
void NativeRenderer_EndScene(void);
void NativeRenderer_EndGpuFrame(void);
void NativeRenderer_FinishGpuMeasurements(void);
void NativeRenderer_UpdateSwapIntervalState(int swapInterval);
void NativeRenderer_SwapWindow(void);
void NativeRenderer_StoreFrameBuffer(int x, int y, int w, int h);
// The frame is complete: apply RT lighting (when on) before it is stored and presented.
void NativeRenderer_ResolveMainTarget(void);
// The clock and cutscene screen blur: mix in the last picture, zoomed in a
// little, over one player's view (PS1 display pixels). Keep asks for this
// frame's picture to be there next frame, when a blur starts.
void NativeRenderer_QueueScreenBlur(int view, int x, int y, int w, int h, int insetX, int insetY);
void NativeRenderer_KeepScreenForBlur(void);
// What was asked for goes to the frame that is drawn now. again: it is wanted for the next one, too.
void NativeRenderer_HandOver(b32 again);
// How many pictures there are for each the game makes itself: a blur has to last as long.
void NativeRenderer_SetPictures(s32 count);
void NativeRenderer_ApplyScreenBlur(void);
void NativeRenderer_PresentMainTarget(void);
void NativeRenderer_PresentVRAMDisplay(void);
void NativeRenderer_PresentVRAMRect(int x, int y, int w, int h);
void NativeRenderer_SaveVRAM(const char *outputFileName, int x, int y, int width, int height, int readFromFramebuffer);
void NativeRenderer_Clear(int x, int y, int w, int h, u8 r, u8 g, u8 b);
void NativeRenderer_ClearVRAM(int x, int y, int w, int h, u8 r, u8 g, u8 b);
void NativeRenderer_CopyVRAM(u16 *src, int x, int y, int w, int h, int dstX, int dstY);
void NativeRenderer_ReadVRAM(u16 *dst, int x, int y, int dstW, int dstH);
void NativeRenderer_UpdateVRAM(void);
b32 NativeRenderer_IsVRAMChanged(void); // since it was uploaded last
// Native texture bank: NATIVE_TEXTURE_BANK_PARTS areas of VRAM_WIDTH x VRAM_HEIGHT
// 16-bit cells below each other, laid out like PS1 VRAM (texture pages, CLUTs),
// for art the game's own VRAM has no room for. Uploaded with the next VRAM
// update; primitives use it with NATIVE_TPAGE_BANK.
u16 *NativeRenderer_LockTextureBank(void);
// One more part, for a guest level (native_guest.h). It has its own CLUTs.
u16 *NativeRenderer_LockGuestTextures(void);
int NativeRenderer_GetVRAMStateSize(void);
int NativeRenderer_CaptureVRAMState(void *dst, int dstSize);
int NativeRenderer_RestoreVRAMState(const void *src, int srcSize);
TextureID NativeRenderer_GetVRAMTexture(void);
void NativeRenderer_SetBlendMode(BlendMode blendMode);
void NativeRenderer_SetStencilMode(int drawPrim);
void NativeRenderer_SetOffscreenState(const RECT16 *offscreenRect, int enable);
void NativeRenderer_SetProjection(const RECT16 *drawRect, const DISPENV *displayEnv, int offscreen);
void NativeRenderer_SetupClipMode(const RECT16 *clipRect, const DISPENV *displayEnv, int enable);
void NativeRenderer_SetTexture(TextureID texture, TexFormat texFormat);
void NativeRenderer_SetOverrideTextureSize(int width, int height);
void NativeRenderer_SetPSXTextureSemiTransPass(int pass);
void NativeRenderer_SetPSXTextureOutputSTP(int enabled);
void NativeRenderer_SetPSXDrawMaskSet(int maskSet);
void NativeRenderer_UpdateVertexBuffer(const GrVertex *vertices, int count);
// RT lighting: per-vertex (x/z, y/z, 1/z, triangle id) for the buffer just uploaded.
void NativeRenderer_UpdateRtVertexBuffer(const float *rtVertices, int count);
// RT lighting: whether the next draws write the G-buffer and the overlay.
void NativeRenderer_RtSetWrites(int gbuffer, int overlay);
void NativeRenderer_DrawTriangles(int startVertex, int triangles);
void NativeRenderer_PushDebugLabel(const char *label);
void NativeRenderer_PopDebugLabel(void);

#endif
