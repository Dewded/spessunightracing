#ifndef NATIVE_DISPLAY_H
#define NATIVE_DISPLAY_H

#include <ctr_types.h>

// NOTE: Host display options. Widescreen widens 3D viewports that touch the
// left/right screen edges ("Hor+"), while 2D UI keeps its 4:3 layout centered.
// Render scale draws the frame above PS1 resolution before presentation.

#define NATIVE_DISPLAY_MAX_RENDER_SCALE 8

int NativeDisplay_ConfigureFromArgs(int argc, char **argv);
b32 NativeDisplay_IsWidescreen(void);
b32 NativeDisplay_IsFullscreen(void);
// --retail-karts: keep retail's per-player-count kart models instead of high detail for all.
b32 NativeDisplay_RetailKarts(void);
// --retail-tracks: 2P-4P load the track's reduced multiplayer version instead of the 1P one.
b32 NativeDisplay_RetailTracks(void);
// Corners of polygons jump from one PS1 pixel to the next. Off: they are where they belong.
b32 NativeDisplay_VertexSnapping(void);
// The PS1's dot pattern, and with ray tracing its 15-bit color.
b32 NativeDisplay_Dithering(void);
// Pictures a second: 30, as many as the game makes, or 60 or 120 with some in between
// (game/SpecialNightsBetween.c).
s32 NativeDisplay_GetFrameRate(void);
s32 NativeDisplay_GetRenderScaleOverride(void);
// While the game runs. Fullscreen changes when the window's events are next handled; the
// others show with the next frame, except the retail ones: with the next level.
void NativeDisplay_SetWidescreen(b32 on);
void NativeDisplay_SetFullscreen(b32 on);
void NativeDisplay_SetRetailKarts(b32 on);
void NativeDisplay_SetRetailTracks(b32 on);
void NativeDisplay_SetVertexSnapping(b32 on);
void NativeDisplay_SetDithering(b32 on);
void NativeDisplay_SetFrameRate(s32 perSecond);
void NativeDisplay_SetRenderScale(s32 scale);
// The scale in use, when 0 (auto) is set too.
s32 NativeDisplay_GetRenderScale(void);
s32 NativeDisplay_GetSideExtension(s32 screenWidth);
void NativeDisplay_WidenViewport(s16 *x, s16 *w, s32 screenWidth);
void NativeDisplay_ClampDrawArea(s16 *x, s16 *w, s32 pageX, s32 pageW);

// Native-only texture page bits 12 to 14, which the PS1 GPU ignores for polygons:
// not zero means the page is in the native texture bank instead of PS1 VRAM, in the
// first, second... 512 rows of it. Its CLUT is always in the first, except in the part
// after the last, a guest level's, which has its own. See NativeRenderer_LockTextureBank
// and native_guest.h.
#define NATIVE_TPAGE_BANK_SHIFT       12
#define NATIVE_TPAGE_BANK_MASK        0x7000
#define NATIVE_TPAGE_BANK(part)     (((part) + 1) << NATIVE_TPAGE_BANK_SHIFT)
#define NATIVE_TEXTURE_BANK_PARTS     5
#define NATIVE_TEXTURE_GUEST_PART     NATIVE_TEXTURE_BANK_PARTS
// Which one a texture page is in, from 1; 0 for PS1 VRAM.
#define NATIVE_TPAGE_BANK_OF(tpage)   (NATIVE_TPAGE_IS_TINTED(tpage) ? 0 : (((int)(tpage) & NATIVE_TPAGE_BANK_MASK) >> NATIVE_TPAGE_BANK_SHIFT))

// All of bits 12 to 15 are another mark, for pages in PS1 VRAM: the renderer
// recolours textured primitives carrying it light blue (Special Nights super turbo
// flames).
#define NATIVE_TPAGE_FLAG_TINT_BLUE   0xF000
#define NATIVE_TPAGE_IS_TINTED(tpage) (((int)(tpage) & NATIVE_TPAGE_FLAG_TINT_BLUE) == NATIVE_TPAGE_FLAG_TINT_BLUE)

#endif
