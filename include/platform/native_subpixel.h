#ifndef PLATFORM_NATIVE_SUBPIXEL_H
#define PLATFORM_NATIVE_SUBPIXEL_H

#include <macros.h>

// Finer places for the corners of polygons than whole pixels.
//
// The GTE rounds every projected corner to a whole PS1 pixel. In a view of a quarter
// of the screen everything is half the size, so the same rounding makes the picture
// wobble twice as much as it does for one player. While a view is open here, each
// projection also notes which half of its pixel the corner fell in, and the renderer
// puts it there. All polygons that meet at a pixel find the same note, so no gaps
// open between them.
//
// With vertex snapping turned off (see native_display.h) every view gets eighths, and
// from a projection without any of the GTE's rounding.

#define NATIVE_SUBPIXEL_VIEWS 4
// For a view's sky: as far away as can be, whatever its own depth says.
#define NATIVE_SUBPIXEL_SKY   (-1)

enum NativeSubpixelMode
{
	NATIVE_SUBPIXEL_WHOLE,
	NATIVE_SUBPIXEL_HALVES,
	NATIVE_SUBPIXEL_EXACT,
};

extern int g_nativeSubpixelActive; // enum NativeSubpixelMode, while a view is open

// A frame begins whose polygons will lie in [primStart, primEnd).
void NativeSubpixel_NewFrame(const void *primStart, const void *primEnd, enum NativeSubpixelMode mode);

// Projections and polygons from here on belong to a view. The next polygon will be put
// at cursor. depthShift makes the depths of models, drawn four times too large, comparable
// to the track's.
void NativeSubpixel_Begin(s32 view, s32 depthShift, const void *cursor);
void NativeSubpixel_End(const void *cursor);

// From the GTE: a projection that fell in this pixel. True if its place in there is
// wanted, and then one of the two below says it: in eighths the way the GTE rounds it on
// its way, or in pixels as it would be without.
b32 NativeSubpixel_Wants(s32 x, s32 y, u32 depth);
// Only for speed: this pixel is about to be asked for.
void NativeSubpixel_Expect(s32 x, s32 y);
void NativeSubpixel_Note(s32 eighthsX, s32 eighthsY);
void NativeSubpixel_NoteExact(f32 x, f32 y);

// The GTE's NCLIP with the finer corners: twice the area, and never 0 if there is any.
s32 NativeSubpixel_Area(const s16 corners[3][2]);

// To the renderer: the notes of the view a polygon belongs to, or NULL.
struct NativeSubpixelView;
// In the frame that was handed over last: the game may already be building the next one.
void NativeSubpixel_HandOver(void);
// The frame that is handed over next also shows polygons of the one that lies in this buffer.
void NativeSubpixel_AlsoDraws(const void *primStart);
const struct NativeSubpixelView *NativeSubpixel_FindView(const void *polygon);
// How far the corner is from its pixel: eighths to the right, -8 to 7, and 16 times the
// eighths down, -7 to 7.
s8 NativeSubpixel_Corner(const struct NativeSubpixelView *view, const s16 *xy);
// Only for speed: these corners are about to be asked for.
void NativeSubpixel_ExpectCorners(const struct NativeSubpixelView *view, const s16 *const *xy, int corners);

#endif
