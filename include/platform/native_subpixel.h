#ifndef PLATFORM_NATIVE_SUBPIXEL_H
#define PLATFORM_NATIVE_SUBPIXEL_H

#include <macros.h>

// Half pixels for the corners of polygons.
//
// The GTE rounds every projected corner to a whole PS1 pixel. In a view of a quarter
// of the screen everything is half the size, so the same rounding makes the picture
// wobble twice as much as it does for one player. While a view is open here, each
// projection also notes which half of its pixel the corner fell in, and the renderer
// puts it there. All polygons that meet at a pixel find the same note, so no gaps
// open between them.

#define NATIVE_SUBPIXEL_VIEWS 4

extern int g_nativeSubpixelActive;

// A frame begins whose polygons will lie in [primStart, primEnd). Off: they stay whole.
void NativeSubpixel_NewFrame(const void *primStart, const void *primEnd);
void NativeSubpixel_Off(void);

// Projections from here on belong to a view, which is drawn at this offset. depthShift
// makes the depths of models, drawn four times too large, comparable to the track's.
void NativeSubpixel_Begin(s32 view, s32 offsetX, s32 offsetY, s32 depthShift);
void NativeSubpixel_End(void);

// From the GTE: a projection, in 1/65536 pixels.
void NativeSubpixel_Record(s64 x, s64 y, u32 depth);

// The GTE's NCLIP with the finer corners: twice the area, and never 0 if there is any.
s32 NativeSubpixel_Area(const s16 corners[3][2]);

// To the renderer: the notes of the view that is drawn at this offset, or NULL.
struct NativeSubpixelView;
const struct NativeSubpixelView *NativeSubpixel_FindView(const void *polygon, s32 offsetX, s32 offsetY);
// The corner's place in its pixel: eighths to the right, eighths down times 8.
s8 NativeSubpixel_Corner(const struct NativeSubpixelView *view, const s16 *xy);

#endif
