/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/src/gpu/PsyX_GPU.h
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#ifndef NATIVE_GPU_H
#define NATIVE_GPU_H

#include <macros.h>
#include <psx/libgte.h>
#include <psx/libgpu.h>

extern DISPENV activeDispEnv;
extern DRAWENV activeDrawEnv;
extern int g_GPUDisabledState;

int NativeGpu_HasPendingSplits(void);
void ClearSplits(void);
void DrawAllSplits(void);
void ParsePrimitivesLinkedList(u32 *p, int singlePrimitive);
int NativeGpu_GetStateSize(void);
int NativeGpu_CaptureState(void *dst, int dstSize);
int NativeGpu_RestoreState(const void *src, int srcSize);
// The palette of a picture that is only ever added to what is behind it and has no solid
// texels, 0 for none: its polygons are drawn together and in one go.
void NativeGpu_SetLightPicture(int clut);
// Pictures in the texture bank that are stretched wide and must not show their texels: what
// lies between two of them is mixed. By their palettes. Not while a picture is being drawn.
void NativeGpu_AddSmoothPicture(int clut);
void NativeGpu_ForgetSmoothPictures(void);
// Logs every textured polygon of the next frame (tpage, CLUT, UVs, screen XY).
void NativeGpu_RequestPolyTrace(void);
void NativeGpu_PolyTraceEndFrame(void);

#endif
