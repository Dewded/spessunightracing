#include "platform/native_subpixel.h"

#include <platform/native_draw.h>
#include <platform/native_prefetch.h>

#define NATIVE_SUBPIXEL_BITS   15 // of a note's place among a view's notes
#define NATIVE_SUBPIXEL_TRIES  8  // places next to it, for corners that meet there
#define NATIVE_SUBPIXEL_NOTES  ((1 << NATIVE_SUBPIXEL_BITS) + NATIVE_SUBPIXEL_TRIES)
#define NATIVE_SUBPIXEL_SWEEPS 100
#define NATIVE_SUBPIXEL_SWEPT  (NATIVE_SUBPIXEL_NOTES / NATIVE_SUBPIXEL_SWEEPS + 1)
#define NATIVE_SUBPIXEL_SPANS  4096
// The game's two buffers of polygons, and those for pictures between its steps.
#define NATIVE_SUBPIXEL_FRAMES 4
// Which eighths of a pixel are told apart for halves. With those a view of a quarter of
// the screen moves just like one player's.
#define NATIVE_SUBPIXEL_PARTS 4

struct NativeSubpixelNote
{
	s16 x;
	s16 y;
	u16 depth;
	s8 part;
	u8 frame;
};

struct NativeSubpixelView
{
	u8 frame;
	struct NativeSubpixelNote notes[NATIVE_SUBPIXEL_SWEEPS * NATIVE_SUBPIXEL_SWEPT];
};

// The polygons that were made while a view was open. Later ones lie behind earlier ones.
struct NativeSubpixelSpan
{
	u32 start;
	u32 end;
	s32 view;
};

// Of those one is on its way to the screen, one may be needed for that as well, and one is
// being built.
struct NativeSubpixelFrame
{
	u32 primStart;
	u32 primEnd;
	struct NativeSubpixelView *views;
	struct NativeSubpixelSpan *spans;
	s32 spanCount;
	s32 found; // the last one asked for, most likely the next one too
	s32 sweep;
	u8 stamp;
	u32 number; // counts all frames
};

int g_nativeSubpixelActive;

global_variable struct
{
	struct NativeSubpixelFrame frames[NATIVE_SUBPIXEL_FRAMES];
	struct NativeSubpixelFrame *drawn; // what the drawing looks in
	struct NativeSubpixelFrame *under; // and for what isn't there, in this one, if any
	struct NativeSubpixelFrame *nextUnder;
	struct NativeSubpixelFrame *building;
	u32 number;
	u8 stamp;
	enum NativeSubpixelMode mode;
	struct NativeSubpixelView *view;
	struct NativeSubpixelNote *note; // the one just asked about
	s32 viewIndex;
	u32 viewStart;
	s32 depthShift;
} s_subpixel;

// The one for this buffer, or else the oldest.
internal struct NativeSubpixelFrame *NativeSubpixel_FindFrame(const void *primStart)
{
	struct NativeSubpixelFrame *oldest = NULL;
	for (s32 i = 0; i < NATIVE_SUBPIXEL_FRAMES; i++)
	{
		struct NativeSubpixelFrame *frame = &s_subpixel.frames[i];
		if ((frame->number != 0) && (frame->primStart == (u32)primStart))
		{
			return frame;
		}
		if ((oldest == NULL) || (frame->number < oldest->number))
		{
			oldest = frame;
		}
	}
	return oldest;
}

void NativeSubpixel_NewFrame(const void *primStart, const void *primEnd, enum NativeSubpixelMode mode)
{
	struct NativeSubpixelFrame *frame;

	s_subpixel.view = NULL;
	g_nativeSubpixelActive = NATIVE_SUBPIXEL_WHOLE;
	frame = NativeSubpixel_FindFrame(primStart);
	s_subpixel.building = frame;
	if ((frame == s_subpixel.drawn) || (frame == s_subpixel.under))
	{
		NativeDraw_Wait();
	}
	if ((frame->views == NULL) && (mode != NATIVE_SUBPIXEL_WHOLE))
	{
		frame->views = (struct NativeSubpixelView *)calloc(NATIVE_SUBPIXEL_VIEWS, sizeof(*frame->views));
		frame->spans = (struct NativeSubpixelSpan *)calloc(NATIVE_SUBPIXEL_SPANS, sizeof(*frame->spans));
	}
	frame->primStart = (u32)primStart;
	frame->primEnd = (u32)primEnd;
	frame->spanCount = 0;
	frame->found = 0;
	frame->number = ++s_subpixel.number;
	// 0 is the frame of notes never written.
	frame->stamp = (u8)((frame->stamp == 255) ? 1 : frame->stamp + 1);
	s_subpixel.stamp = frame->stamp;
	if ((frame->views != NULL) && (mode != NATIVE_SUBPIXEL_WHOLE))
	{
		// Stamps come round again. A few notes go every frame, all of them before that.
		frame->sweep = (frame->sweep + 1) % NATIVE_SUBPIXEL_SWEEPS;
		for (s32 i = 0; i < NATIVE_SUBPIXEL_VIEWS; i++)
		{
			memset(&frame->views[i].notes[frame->sweep * NATIVE_SUBPIXEL_SWEPT], 0, NATIVE_SUBPIXEL_SWEPT * sizeof(struct NativeSubpixelNote));
		}
	}
	s_subpixel.mode = ((frame->views != NULL) && (frame->spans != NULL)) ? mode : NATIVE_SUBPIXEL_WHOLE;
}

void NativeSubpixel_Begin(s32 view, s32 depthShift, const void *cursor)
{
	NativeSubpixel_End(cursor);
	if ((s_subpixel.mode == NATIVE_SUBPIXEL_WHOLE) || (view < 0) || (view >= NATIVE_SUBPIXEL_VIEWS))
	{
		return;
	}
	s_subpixel.view = &s_subpixel.building->views[view];
	s_subpixel.view->frame = s_subpixel.stamp;
	s_subpixel.viewIndex = view;
	s_subpixel.viewStart = (u32)cursor;
	s_subpixel.depthShift = depthShift;
	g_nativeSubpixelActive = s_subpixel.mode;
}

void NativeSubpixel_End(const void *cursor)
{
	struct NativeSubpixelFrame *frame = s_subpixel.building;
	const u32 start = s_subpixel.viewStart;
	const u32 end = (u32)cursor;
	const b32 open = (s_subpixel.view != NULL) && (frame != NULL);

	s_subpixel.view = NULL;
	g_nativeSubpixelActive = NATIVE_SUBPIXEL_WHOLE;
	if (!open || (end <= start) || (start < frame->primStart) || (end > frame->primEnd))
	{
		return;
	}

	struct NativeSubpixelSpan *last = (frame->spanCount > 0) ? &frame->spans[frame->spanCount - 1] : NULL;
	if ((last != NULL) && (last->end == start) && (last->view == s_subpixel.viewIndex))
	{
		last->end = end;
		return;
	}
	if ((frame->spanCount == NATIVE_SUBPIXEL_SPANS) || ((last != NULL) && (last->end > start)))
	{
		return;
	}
	last = &frame->spans[frame->spanCount++];
	last->start = start;
	last->end = end;
	last->view = s_subpixel.viewIndex;
}

internal u32 NativeSubpixel_Place(s32 x, s32 y)
{
	return (((u32)x * 0x9e3779b1u) + ((u32)y * 0x85ebca77u)) >> (32 - NATIVE_SUBPIXEL_BITS);
}

void NativeSubpixel_Expect(s32 x, s32 y)
{
	if (s_subpixel.view != NULL)
	{
		NATIVE_PREFETCH(&s_subpixel.view->notes[NativeSubpixel_Place(x, y)]);
	}
}

b32 NativeSubpixel_Wants(s32 x, s32 y, u32 depth)
{
	const u16 near16 = (s_subpixel.depthShift < 0) ? 0xffff : (u16)(depth >> s_subpixel.depthShift);
	struct NativeSubpixelNote *note;

	// Beyond that the GTE clamps the corner to somewhere else.
	if ((x < -1024) || (x > 1023) || (y < -1024) || (y > 1023) || (s_subpixel.view == NULL))
	{
		return false;
	}

	// Where several corners fall in one pixel, the nearest one decides for all: it
	// belongs to the biggest polygons.
	note = &s_subpixel.view->notes[NativeSubpixel_Place(x, y)];
	for (s32 tries = 0; (note->frame == s_subpixel.stamp) && ((note->x != x) || (note->y != y)); tries++, note++)
	{
		if (tries == NATIVE_SUBPIXEL_TRIES - 1)
		{
			return false;
		}
	}
	if ((note->frame == s_subpixel.stamp) && (note->depth < near16))
	{
		return false;
	}
	note->x = (s16)x;
	note->y = (s16)y;
	note->depth = near16;
	note->frame = s_subpixel.stamp;
	s_subpixel.note = note;
	return true;
}

void NativeSubpixel_Note(s32 eighthsX, s32 eighthsY)
{
	s_subpixel.note->part = (s8)((eighthsX & NATIVE_SUBPIXEL_PARTS) + (eighthsY & NATIVE_SUBPIXEL_PARTS) * 16);
}

// Eighths from the pixel the GTE chose to where the corner really is. Too far apart: the
// GTE had to clamp something, and its own place is as good as any.
internal s32 NativeSubpixel_Eighths(f32 off, s32 low)
{
	if (!((off > -2.0f) && (off < 3.0f)))
	{
		return 0;
	}
	const s32 eighths = (s32)(off * 8.0f + 16.0f) - 16; // rounds down
	return (eighths < low) ? low : ((eighths > 7) ? 7 : eighths);
}

void NativeSubpixel_NoteExact(f32 x, f32 y)
{
	struct NativeSubpixelNote *note = s_subpixel.note;
	note->part = (s8)(NativeSubpixel_Eighths(x - (f32)note->x, -8) + NativeSubpixel_Eighths(y - (f32)note->y, -7) * 16);
}

void NativeSubpixel_HandOver(void)
{
	s_subpixel.drawn = s_subpixel.building;
	s_subpixel.under = s_subpixel.nextUnder;
	s_subpixel.nextUnder = NULL;
}

void NativeSubpixel_AlsoDraws(const void *primStart)
{
	struct NativeSubpixelFrame *frame = NativeSubpixel_FindFrame(primStart);
	s_subpixel.nextUnder = (frame->primStart == (u32)primStart) ? frame : NULL;
}

const struct NativeSubpixelView *NativeSubpixel_FindView(const void *polygon)
{
	const u32 at = (u32)polygon;
	struct NativeSubpixelFrame *frame = s_subpixel.drawn;

	if ((frame != NULL) && ((at < frame->primStart) || (at >= frame->primEnd)))
	{
		frame = s_subpixel.under;
	}
	if ((frame == NULL) || (at < frame->primStart) || (at >= frame->primEnd))
	{
		return NULL;
	}

	s32 low = 0;
	s32 high = frame->spanCount - 1;
	if (frame->found <= high)
	{
		const struct NativeSubpixelSpan *span = &frame->spans[frame->found];
		if ((at >= span->start) && (at < span->end))
		{
			return &frame->views[span->view];
		}
	}
	while (low <= high)
	{
		const s32 middle = (low + high) / 2;
		const struct NativeSubpixelSpan *span = &frame->spans[middle];

		if (at < span->start)
		{
			high = middle - 1;
		}
		else if (at >= span->end)
		{
			low = middle + 1;
		}
		else
		{
			frame->found = middle;
			return &frame->views[span->view];
		}
	}
	return NULL;
}

void NativeSubpixel_ExpectCorners(const struct NativeSubpixelView *view, const s16 *const *xy, int corners)
{
	for (int i = 0; (view != NULL) && (i < corners); i++)
	{
		NATIVE_PREFETCH(&view->notes[NativeSubpixel_Place(xy[i][0], xy[i][1])]);
	}
}

s8 NativeSubpixel_Corner(const struct NativeSubpixelView *view, const s16 *xy)
{
	const struct NativeSubpixelNote *note = &view->notes[NativeSubpixel_Place(xy[0], xy[1])];

	for (s32 tries = 0; (tries < NATIVE_SUBPIXEL_TRIES) && (note->frame == view->frame); tries++, note++)
	{
		if ((note->x == xy[0]) && (note->y == xy[1]))
		{
			return note->part;
		}
	}
	return 0;
}

s32 NativeSubpixel_Area(const s16 corners[3][2])
{
	s32 x[3];
	s32 y[3];
	s32 area;

	// Most triangles are far too big for a part of a pixel to turn them around.
	{
		const s32 ax = corners[1][0] - corners[0][0];
		const s32 ay = corners[1][1] - corners[0][1];
		const s32 bx = corners[2][0] - corners[0][0];
		const s32 by = corners[2][1] - corners[0][1];

		area = ax * by - bx * ay;
		if (abs(area) > (abs(ax) + abs(ay) + abs(bx) + abs(by) + 4) * 2)
		{
			return area;
		}
	}

	for (s32 i = 0; i < 3; i++)
	{
		const s32 part = (s_subpixel.view != NULL) ? NativeSubpixel_Corner(s_subpixel.view, corners[i]) : 0;
		const s32 right = ((part + 8) & 15) - 8;

		x[i] = corners[i][0] * 8 + right;
		y[i] = corners[i][1] * 8 + (part - right) / 16;
	}
	area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
	if (area > 0)
	{
		return (area < 64) ? 1 : area / 64;
	}
	return ((area < 0) && (area > -64)) ? -1 : area / 64;
}
