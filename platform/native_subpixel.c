#include "platform/native_subpixel.h"

#define NATIVE_SUBPIXEL_WIDTH  256 // a power of two, as is the height
#define NATIVE_SUBPIXEL_HEIGHT 128
#define NATIVE_SUBPIXEL_NOTES  (NATIVE_SUBPIXEL_WIDTH * NATIVE_SUBPIXEL_HEIGHT)
// Which eighths of a pixel are told apart: 4 are halves, 7 would be all of them. With
// halves a view of a quarter of the screen moves just like one player's.
#ifndef NATIVE_SUBPIXEL_PARTS
#define NATIVE_SUBPIXEL_PARTS 4
#endif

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
	s32 offset[2];
	u8 frame;
	struct NativeSubpixelNote notes[NATIVE_SUBPIXEL_NOTES];
};

// The frame on its way to the screen and the one being built.
struct NativeSubpixelFrame
{
	u32 primStart;
	u32 primEnd;
	struct NativeSubpixelView *views;
};

int g_nativeSubpixelActive;

global_variable struct
{
	struct NativeSubpixelFrame frames[2];
	s32 building;
	u8 stamp;
	b32 on;
	struct NativeSubpixelView *view;
	s32 depthShift;
} s_subpixel;

void NativeSubpixel_NewFrame(const void *primStart, const void *primEnd)
{
	struct NativeSubpixelFrame *frame;

	NativeSubpixel_End();
	if (s_subpixel.frames[s_subpixel.building].primStart != (u32)primStart)
	{
		s_subpixel.building = 1 - s_subpixel.building;
	}
	frame = &s_subpixel.frames[s_subpixel.building];
	if (frame->views == NULL)
	{
		frame->views = (struct NativeSubpixelView *)calloc(NATIVE_SUBPIXEL_VIEWS, sizeof(*frame->views));
	}
	frame->primStart = (u32)primStart;
	frame->primEnd = (u32)primEnd;
	// 0 is the frame of notes never written.
	s_subpixel.stamp = (u8)((s_subpixel.stamp == 255) ? 1 : s_subpixel.stamp + 1);
	s_subpixel.on = (frame->views != NULL);
}

void NativeSubpixel_Off(void)
{
	NativeSubpixel_End();
	s_subpixel.on = false;
	s_subpixel.frames[0].primEnd = 0;
	s_subpixel.frames[1].primEnd = 0;
}

void NativeSubpixel_Begin(s32 view, s32 offsetX, s32 offsetY, s32 depthShift)
{
	NativeSubpixel_End();
	if (!s_subpixel.on || (view < 0) || (view >= NATIVE_SUBPIXEL_VIEWS))
	{
		return;
	}
	s_subpixel.view = &s_subpixel.frames[s_subpixel.building].views[view];
	s_subpixel.view->offset[0] = offsetX;
	s_subpixel.view->offset[1] = offsetY;
	s_subpixel.view->frame = s_subpixel.stamp;
	s_subpixel.depthShift = depthShift;
	g_nativeSubpixelActive = 1;
}

void NativeSubpixel_End(void)
{
	s_subpixel.view = NULL;
	g_nativeSubpixelActive = 0;
}

internal u32 NativeSubpixel_Place(s32 x, s32 y)
{
	return (((u32)y & (NATIVE_SUBPIXEL_HEIGHT - 1)) * NATIVE_SUBPIXEL_WIDTH) + ((u32)x & (NATIVE_SUBPIXEL_WIDTH - 1));
}

void NativeSubpixel_Record(s64 x, s64 y, u32 depth)
{
	const s32 px = (s32)(x >> 16);
	const s32 py = (s32)(y >> 16);
	const u16 near16 = (u16)(depth >> s_subpixel.depthShift);
	struct NativeSubpixelNote *note;

	// Beyond that the GTE clamps the corner to somewhere else.
	if ((px < -1024) || (px > 1023) || (py < -1024) || (py > 1023) || (s_subpixel.view == NULL))
	{
		return;
	}

	// Where several corners fall in one pixel, the nearest one decides for all: it
	// belongs to the biggest polygons.
	note = &s_subpixel.view->notes[NativeSubpixel_Place(px, py)];
	if ((note->frame == s_subpixel.stamp) && (note->depth < near16))
	{
		return;
	}
	note->x = (s16)px;
	note->y = (s16)py;
	note->depth = near16;
	note->part = (s8)((((u32)x >> 13) & NATIVE_SUBPIXEL_PARTS) | ((((u32)y >> 13) & NATIVE_SUBPIXEL_PARTS) << 3));
	note->frame = s_subpixel.stamp;
}

const struct NativeSubpixelView *NativeSubpixel_FindView(const void *polygon, s32 offsetX, s32 offsetY)
{
	for (s32 i = 0; i < 2; i++)
	{
		const struct NativeSubpixelFrame *frame = &s_subpixel.frames[i];

		if (((u32)polygon < frame->primStart) || ((u32)polygon >= frame->primEnd))
		{
			continue;
		}
		for (s32 v = 0; v < NATIVE_SUBPIXEL_VIEWS; v++)
		{
			const struct NativeSubpixelView *view = &frame->views[v];

			if ((view->frame != 0) && (view->offset[0] == offsetX) && (view->offset[1] == offsetY))
			{
				return view;
			}
		}
	}
	return NULL;
}

s8 NativeSubpixel_Corner(const struct NativeSubpixelView *view, const s16 *xy)
{
	const struct NativeSubpixelNote *note = &view->notes[NativeSubpixel_Place(xy[0], xy[1])];

	return ((note->frame == view->frame) && (note->x == xy[0]) && (note->y == xy[1])) ? note->part : 0;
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
		if (abs(area) > abs(ax) + abs(ay) + abs(bx) + abs(by) + 2)
		{
			return area;
		}
	}

	for (s32 i = 0; i < 3; i++)
	{
		const s8 part = (s_subpixel.view != NULL) ? NativeSubpixel_Corner(s_subpixel.view, corners[i]) : 0;

		x[i] = corners[i][0] * 8 + (part & 7);
		y[i] = corners[i][1] * 8 + (part >> 3);
	}
	area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
	if (area > 0)
	{
		return (area < 64) ? 1 : area / 64;
	}
	return ((area < 0) && (area > -64)) ? -1 : area / 64;
}
