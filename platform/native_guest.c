#include <platform/native_display.h>
#include <platform/native_guest.h>
#include <platform/native_renderer.h>

#include <string.h>

// The game draws into two buffers in turn, each with polygons of its own, and what is shown
// between its steps goes into two more.
#define NATIVE_GUEST_FRAMES 4

struct NativeGuestRange
{
	u32 start;
	u32 end; // 0: nothing
};

global_variable struct
{
	struct NativeGuestRange range[NATIVE_GUEST_FRAMES];
	struct NativeGuestRange drawn[NATIVE_GUEST_FRAMES]; // the same, for the drawing
	u32 open;
} s_guest;

u16 *NativeGuest_LockTextures(void)
{
	return NativeRenderer_LockGuestTextures();
}

u32 NativeGuest_TextureBits(const void *layout)
{
	return NativeGuest_Owns(layout, 1) ? NATIVE_TPAGE_BANK(NATIVE_TEXTURE_GUEST_PART) : 0;
}

void NativeGuest_NewFrame(const void *primStart, const void *primEnd)
{
	s_guest.open = 0;
	for (s32 i = 0; i < NATIVE_GUEST_FRAMES; i++)
	{
		struct NativeGuestRange *range = &s_guest.range[i];
		if ((range->end != 0) && (range->start >= (u32)primStart) && (range->start < (u32)primEnd))
		{
			range->end = 0;
		}
	}
}

void NativeGuest_BeginDrawing(const void *primCursor)
{
	s_guest.open = (u32)primCursor;
}

void NativeGuest_EndDrawing(const void *primCursor)
{
	const u32 start = s_guest.open;
	s_guest.open = 0;
	if ((start == 0) || ((u32)primCursor <= start))
	{
		return;
	}
	struct NativeGuestRange *range = &s_guest.range[0];
	while ((range->end != 0) && (range < &s_guest.range[NATIVE_GUEST_FRAMES - 1]))
	{
		range++;
	}
	range->start = start;
	range->end = (u32)primCursor;
}

void NativeGuest_HandOver(void)
{
	memcpy(s_guest.drawn, s_guest.range, sizeof(s_guest.drawn));
}

b32 NativeGuest_Drew(const void *prim)
{
	for (s32 i = 0; i < NATIVE_GUEST_FRAMES; i++)
	{
		// Nothing lies below 0.
		if (((u32)prim < s_guest.drawn[i].end) && ((u32)prim >= s_guest.drawn[i].start))
		{
			return true;
		}
	}
	return false;
}
