#include <common.h>

// Special Nights: the turbo meter of races with 3 or 4 players (native builds only).
//
// It is put together from what the game has: the speedometer's segments with their white edges
// and black shadow, the grey and the green to red of the slide meter, the sprite of the exhaust for all fire and smoke, the lines of a kart's sparks, and the
// letters of the HUD at their real size.
//
// In front is a swoop for the timing of the next press and nothing else. It fills in one second.
// Green: a press fizzles, as in the original. From the tick in the middle on it works, and the
// bar goes over yellow and orange to red. The fire has no scale. The time it has left is a fuse
// that burns down under the bar, and behind the bar stands a flame: the more of it and the
// faster, the bigger. Everything is at the bottom right of a view and fills from left to right.
//
// This only draws. What it shows is worked out in SpecialNightsTurboWatch.c.

#if defined(CTR_NATIVE)

#define SN_TM_WIDE       54 // the original's was 49
#define SN_TM_ZONES      5
#define SN_TM_COMBO      30 // turbos in a row make the flame as big as the number can make it
#define SN_TM_BIG        10 // from here on the number has the big letters
#define SN_TM_FIRE_ICONS 1  // the sprites of the exhaust: a group that every track has

// Up from the foot of the meter.
#define SN_TM_FUSE       2 // the middle of the fuse
#define SN_TM_BAR        6
#define SN_TM_LOW        2     // the bar's height at its left end
#define SN_TM_HIGH       12    // and at its right one
#define SN_TM_BASE       51.0f // its length at the bottom
#define SN_TM_LEAN       0.25f // to the right for every line up
#define SN_TM_BEND       1.9f
#define SN_TM_POINTS     14
#define SN_TM_COMBO_FOOT 21

#define SN_TM_WIDEST     80 // a word that lands

// What is drawn first is on top.

struct SpecialNightsTmPen
{
	struct GameTracker *gGT;
	s32 edge; // the right end. "along" is counted from the left one.
	s32 end;  // of the view
	s32 wide;
	s32 foot; // the lowest line
	s32 shake;
	u32 time;
	float grow; // the flame, 1: as behind the bar
};

// How a sprite goes over what is behind it: the PS1's modes, from 1.
enum SpecialNightsTmMode
{
	SN_TM_ADD = 2,
	SN_TM_TAKE = 3,
};

internal Color SpecialNights_TmColor(float r, float g, float b)
{
	Color c = {0};
	c.r = (u8)fmaxf(0.0f, fminf(r, 255.0f));
	c.g = (u8)fmaxf(0.0f, fminf(g, 255.0f));
	c.b = (u8)fmaxf(0.0f, fminf(b, 255.0f));
	return c;
}

internal Color SpecialNights_TmMix(Color a, Color b, float t)
{
	return SpecialNights_TmColor((float)a.r + (float)(b.r - a.r) * t, (float)a.g + (float)(b.g - a.g) * t, (float)a.b + (float)(b.b - a.b) * t);
}

internal s16 SpecialNights_TmX(const struct SpecialNightsTmPen *pen, float along)
{
	// Sparks and fire stop at the end of the view: next to it is another player's.
	const s32 x = pen->edge - pen->wide + (s32)floorf(along + 0.5f) + pen->shake;
	return (s16)((x < pen->end) ? x : pen->end);
}

// Four corners: the left side's top, the right side's top, and the same at the bottom.
internal void SpecialNights_TmShape(const struct SpecialNightsTmPen *pen, const float at[4][2], Color c)
{
	struct PrimMem *mem = &pen->gGT->backBuffer->primMem;
	POLY_F4 *p = (POLY_F4 *)mem->cursor;
	if ((void *)p > (void *)mem->guardEnd)
	{
		return;
	}
	mem->cursor = (void *)(p + 1);
	setPolyF4(p);
	setRGB0(p, c.r, c.g, c.b);
	p->x0 = SpecialNights_TmX(pen, at[0][0]);
	p->y0 = (s16)floorf(at[0][1] + 0.5f);
	p->x1 = SpecialNights_TmX(pen, at[1][0]);
	p->y1 = (s16)floorf(at[1][1] + 0.5f);
	p->x2 = SpecialNights_TmX(pen, at[2][0]);
	p->y2 = (s16)floorf(at[2][1] + 0.5f);
	p->x3 = SpecialNights_TmX(pen, at[3][0]);
	p->y3 = (s16)floorf(at[3][1] + 0.5f);
	AddPrim(pen->gGT->pushBuffer_UI.ptrOT, p);
}

internal void SpecialNights_TmBox(const struct SpecialNightsTmPen *pen, float from, float to, float top, float bottom, Color c)
{
	const float at[4][2] = {{from, top}, {to, top}, {from, bottom}, {to, bottom}};
	SpecialNights_TmShape(pen, at, c);
}

// A spark as karts strike them from walls: a line of light that is gone at its tail.
internal void SpecialNights_TmSpark(const struct SpecialNightsTmPen *pen, float x, float y, float tailX, float tailY, Color c)
{
	struct SparkPacket
	{
		DR_TPAGE page;
		LINE_G2 line;
	};
	struct PrimMem *mem = &pen->gGT->backBuffer->primMem;
	struct SparkPacket *packet = (struct SparkPacket *)mem->cursor;
	LINE_G2 *p = &packet->line;
	if ((void *)packet > (void *)mem->guardEnd)
	{
		return;
	}
	mem->cursor = (void *)(packet + 1);
	setRGB0(p, c.r, c.g, c.b);
	setRGB1(p, 0, 0, 0);
	p->x0 = SpecialNights_TmX(pen, x);
	p->y0 = (s16)floorf(y + 0.5f);
	p->x1 = SpecialNights_TmX(pen, tailX);
	p->y1 = (s16)floorf(tailY + 0.5f);
	// The draw mode, an empty command and the line are one packet, as the game's sparks are.
	setcode(p, 0x52);
	p->tag = 0;
	setlen(packet, 6);
	packet->page.code[0] = (1u << 5) | 0xe1000e00u;
	AddPrim(pen->gGT->pushBuffer_UI.ptrOT, packet);
}

// A puff of the exhaust. tall: of the sprite, which fades to its edges.
internal void SpecialNights_TmPuff(const struct SpecialNightsTmPen *pen, float x, float y, float tall, s32 frame, Color c, enum SpecialNightsTmMode mode)
{
	struct IconGroup *group = pen->gGT->iconGroup[SN_TM_FIRE_ICONS];
	struct PrimMem *mem = &pen->gGT->backBuffer->primMem;
	POLY_FT4 *p = (POLY_FT4 *)mem->cursor;
	if ((group == NULL) || (group->numIcons <= 0) || ((void *)p > (void *)mem->guardEnd))
	{
		return;
	}
	frame = (frame < group->numIcons) ? frame : (group->numIcons - 1);
	DecalHUD_DrawPolyFT4((ICONGROUP_GETICONS(group))[frame], 0, 0, mem, pen->gGT->pushBuffer_UI.ptrOT, (u8)mode, FP(1.0));
	if ((void *)p == (void *)mem->cursor)
	{
		return;
	}
	// A unit across is a little over half as long as one down.
	const float wide = tall * 1.75f;
	const s32 left = pen->edge - pen->wide + pen->shake + (s32)floorf(x - wide * 0.5f + 0.5f);
	const s32 right = left + (s32)(wide + 0.5f);
	const s32 top = (s32)floorf(y - tall * 0.5f + 0.5f);
	s32 stop = right;
	if (right > pen->end)
	{
		// Cut at the end of the view.
		stop = (left < pen->end) ? pen->end : left;
		p->u1 = p->u3 = (u8)(p->u0 + (p->u1 - p->u0) * (stop - left) / (right - left));
	}
	setcode(p, 0x2e);
	setRGB0(p, c.r / 2, c.g / 2, c.b / 2);
	p->x0 = p->x2 = (s16)left;
	p->x1 = p->x3 = (s16)stop;
	p->y0 = p->y1 = (s16)top;
	p->y2 = p->y3 = (s16)(top + (s32)(tall + 0.5f));
}

// One line of the HUD's letters. at: units from the right end. They have their size and their
// black edge from the game, only landing squashes them.
internal void SpecialNights_TmText(const struct SpecialNightsTmPen *pen, const char *text, s32 at, s32 foot, s32 font, s32 look,
                                   const struct SpecialNightsJuice *j)
{
	const s32 wide = DecalFont_GetLineWidth((char *)text, (s16)font);
	// A long word doesn't get wider: it would be in front of the kart.
	const float stretch = fminf(j->wide, fmaxf(1.0f, (float)SN_TM_WIDEST / (float)wide));
	const s32 middle = pen->edge - at - wide / 2 + pen->shake;
	const s32 last = pen->end - 1 - (s32)((float)wide * stretch * 0.5f);
	SpecialNights_JuiceLayer(pen->gGT, text, (middle < last) ? middle : last, foot - (s32)j->up, font, stretch, j->tall,
	                         (const Color *)data.ptrColor[j->flash ? WHITE : look]);
}

internal float SpecialNights_TmNoise(u32 a, u32 b)
{
	u32 h = a * 374761393u + b * 668265263u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

// The same, wandering from one value to the next in so many frames.
internal float SpecialNights_TmWander(u32 a, u32 time, u32 frames)
{
	const float t = (float)(time % frames) / (float)frames;
	return SpecialNights_TmNoise(a, time / frames) * (1.0f - t) + SpecialNights_TmNoise(a, time / frames + 1) * t;
}

struct SpecialNightsTmFire
{
	Color core, body, tip;
};

// The colours of the exhaust flames, those of a turbo pad and those of a super turbo pad.
internal const struct SpecialNightsTmFire *SpecialNights_TmFire(enum SpecialNightsFire fire)
{
	static const struct SpecialNightsTmFire s_fires[4] = {
	    {{.r = 120, .g = 120, .b = 120}, {.r = 80, .g = 80, .b = 80}, {.r = 40, .g = 40, .b = 40}},
	    {{.r = 255, .g = 190, .b = 60}, {.r = 255, .g = 92, .b = 8}, {.r = 190, .g = 22, .b = 0}},
	    {{.r = 255, .g = 245, .b = 150}, {.r = 255, .g = 160, .b = 20}, {.r = 230, .g = 60, .b = 0}},
	    {{.r = 190, .g = 235, .b = 255}, {.r = 30, .g = 130, .b = 255}, {.r = 0, .g = 40, .b = 210}},
	};
	return &s_fires[fire];
}

internal void SpecialNights_TmSparks(const struct SpecialNightsTmPen *pen, float x, float y, s32 age, s32 count, float far0, Color c)
{
	const float t = (float)age / 10.0f;
	if ((age < 1) || (age > 10))
	{
		return;
	}
	for (s32 i = 0; i < count; i++)
	{
		const float turn = ((float)i + 0.6f * SpecialNights_TmNoise((u32)i, 7)) * 6.2831853f / (float)count;
		const float out = far0 * (0.6f + 0.4f * SpecialNights_TmNoise((u32)i, 3)) * (1.0f - (1.0f - t) * (1.0f - t));
		const float tail = out * (0.35f + 0.5f * t);
		const float cx = cosf(turn) * 1.75f, cy = sinf(turn), fall = 5.0f * t * t;
		SpecialNights_TmSpark(pen, x + cx * out, y + cy * out + fall, x + cx * tail, y + cy * tail + fall * 0.5f, c);
	}
}

// The bar's outline: one clean curve from a thin tip up to the full height.
struct SpecialNightsTmSwoop
{
	s32 count;
	float part[SN_TM_POINTS]; // of the way, 0 .. 1
	float height[SN_TM_POINTS];
};

internal float SpecialNights_TmShut(float open)
{
	return 0.55f + 0.45f * open;
}

internal float SpecialNights_TmHeight(float part, float open)
{
	return ((float)SN_TM_LOW + (float)(SN_TM_HIGH - SN_TM_LOW) * powf(part, SN_TM_BEND)) * SpecialNights_TmShut(open);
}

// The corners are where the curve crosses whole lines of the screen. Anywhere else they would
// be rounded, and the curve would have dents.
internal void SpecialNights_TmBend(struct SpecialNightsTmSwoop *swoop, float open)
{
	const float shut = SpecialNights_TmShut(open), low = (float)SN_TM_LOW * shut, high = (float)SN_TM_HIGH * shut;
	swoop->part[0] = 0.0f;
	swoop->height[0] = low;
	swoop->count = 1;
	for (float line = floorf(low) + 1.0f; (line < high - 0.01f) && (swoop->count < SN_TM_POINTS - 1); line += 1.0f)
	{
		swoop->part[swoop->count] = powf((line / shut - (float)SN_TM_LOW) / (float)(SN_TM_HIGH - SN_TM_LOW), 1.0f / SN_TM_BEND);
		swoop->height[swoop->count++] = line;
	}
	swoop->part[swoop->count] = 1.0f;
	swoop->height[swoop->count++] = high;
}

internal float SpecialNights_TmAlong(float part, float height)
{
	return part * SN_TM_BASE + height * SN_TM_LEAN;
}

// Fills the bar between two places, each 0 .. 1.
internal void SpecialNights_TmFill(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTmSwoop *swoop, float from, float to, Color c)
{
	const float bottom = (float)(pen->foot - SN_TM_BAR);
	for (s32 i = 0; i + 1 < swoop->count; i++)
	{
		const float a = swoop->part[i], b = swoop->part[i + 1], span = b - a;
		const float first = fmaxf(from, a), last = fminf(to, b);
		if (last <= first)
		{
			continue;
		}
		// Rounded up, a cut hides under the line above it.
		const float h0 = (first > a) ? ceilf(swoop->height[i] + (swoop->height[i + 1] - swoop->height[i]) * (first - a) / span) : swoop->height[i];
		const float h1 = (last < b) ? ceilf(swoop->height[i] + (swoop->height[i + 1] - swoop->height[i]) * (last - a) / span) : swoop->height[i + 1];
		const float at[4][2] = {{SpecialNights_TmAlong(first, h0), bottom - h0},
		                        {SpecialNights_TmAlong(last, h1), bottom - h1},
		                        {SpecialNights_TmAlong(first, 0.0f), bottom},
		                        {SpecialNights_TmAlong(last, 0.0f), bottom}};
		SpecialNights_TmShape(pen, at, c);
	}
}

// A line across the bar. It has the corners of what is filled up to there, so nothing shows
// between the two. cap: how far it goes over them, for the corners at both ends.
internal void SpecialNights_TmTick(const struct SpecialNightsTmPen *pen, float part, float height, float cap, Color c, float off)
{
	const float bottom = (float)(pen->foot - SN_TM_BAR) + off;
	const float top = floorf(SpecialNights_TmAlong(part, height) + 0.5f) + off, low = floorf(SpecialNights_TmAlong(part, 0.0f) + 0.5f) + off;
	const float at[4][2] = {{top, bottom - height}, {top + 1.0f, bottom - height}, {low, bottom}, {low + 1.0f, bottom}};
	SpecialNights_TmShape(pen, at, c);
	if (cap > 0.0f)
	{
		SpecialNights_TmBox(pen, top, top + 1.0f, bottom - height - cap, bottom - height, c);
	}
}

// The edges, as the speedometer has them: white lines with a black shadow.
internal void SpecialNights_TmEdges(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTmSwoop *swoop, float open, Color c, float off)
{
	const float bottom = (float)(pen->foot - SN_TM_BAR) + off;
	const float aim = 1.0f - (float)SN_TM_PERFECT / 960.0f;
	for (s32 i = 0; i + 1 < swoop->count; i++)
	{
		const float x0 = SpecialNights_TmAlong(swoop->part[i], swoop->height[i]) + off, y0 = bottom - swoop->height[i];
		const float x1 = SpecialNights_TmAlong(swoop->part[i + 1], swoop->height[i + 1]) + off, y1 = bottom - swoop->height[i + 1];
		const float at[4][2] = {{x0, y0 - 1.0f}, {x1, y1 - 1.0f}, {x0, y0}, {x1, y1}};
		SpecialNights_TmShape(pen, at, c);
	}
	SpecialNights_TmBox(pen, -1.0f + off, SN_TM_BASE + 1.0f + off, bottom, bottom + 1.0f, c);
	// The left end is one unit further out, the thickness of the line.
	SpecialNights_TmTick(pen, -0.98f / SN_TM_BASE, swoop->height[0], 1.0f, c, off);
	SpecialNights_TmTick(pen, 1.0f, swoop->height[swoop->count - 1], 1.0f, c, off);
	// From here on it works, and here is the best of it.
	SpecialNights_TmTick(pen, 0.5f, ceilf(SpecialNights_TmHeight(0.5f, open)), 0.0f, c, off);
	SpecialNights_TmTick(pen, aim, ceilf(SpecialNights_TmHeight(aim, open)), 0.0f, c, off);
}

// The timing of one press.
internal void SpecialNights_DrawTiming(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	static const s16 s_until[SN_TM_ZONES + 1] = {960, SN_TM_WORKS, SN_TM_GOOD, SN_TM_GREAT, SN_TM_PERFECT, 0};
	// The speedometer's green, yellow and red.
	static const Color s_worth[SN_TM_ZONES] = {
	    {.r = 0, .g = 181, .b = 0}, {.r = 255, .g = 209, .b = 0}, {.r = 255, .g = 120, .b = 0}, {.r = 235, .g = 20, .b = 0}, {.r = 255, .g = 0, .b = 0}};
	const Color black = {0}, white = {.r = 255, .g = 255, .b = 255}, grey = {.r = 128, .g = 128, .b = 128}, bad = {.r = 50, .g = 50, .b = 50};
	const Color aim = {.r = 150, .g = 40, .b = 40}, hot = {.r = 255, .g = 235, .b = 130};
	// Where a press fizzles, what is empty is darker.
	const Color shade = {.r = 92, .g = 92, .b = 92}, light = {.r = 152, .g = 152, .b = 152};
	const b32 revving = d->kartState == KS_ENGINE_REVVING;
	const b32 locked = revving && (d->KartStates.RevEngine.lockoutFlags & REV_ENGINE_LOCKOUT_ALL);
	const b32 running = (d->turbo_MeterRoomLeft > 0) && !locked;
	const b32 works = !revving && (m->press >= SN_PRESS_WEAK) && (m->press <= SN_PRESS_PERFECT);
	const float now = running ? (1.0f - (float)d->turbo_MeterRoomLeft / 960.0f) : 0.0f;
	const float pressed = 1.0f - (float)m->pressLeft / 960.0f;
	const float open = m->open;
	struct SpecialNightsTmSwoop swoop;
	s32 zone = 0;

	SpecialNights_TmBend(&swoop, open);
	while (running && (zone < SN_TM_ZONES - 1) && (d->turbo_MeterRoomLeft <= s_until[zone + 1]))
	{
		zone++;
	}
	if (revving && (zone > 0))
	{
		zone = 3;
	}

	SpecialNights_TmEdges(pen, &swoop, open, SpecialNights_TmMix(grey, white, open), 0.0f);
	if (works && (m->pressAge < 9))
	{
		// The press that just was: the bar flashes, then what was filled drops out of it.
		const Color c = (m->pressAge < 2) ? white : s_worth[m->press - SN_PRESS_WEAK + 1];
		SpecialNights_TmFill(pen, &swoop, (m->pressAge < 4) ? 0.0f : (pressed * (float)(m->pressAge - 3) / 6.0f), pressed, c);
	}
	else if (!running && (((m->press == SN_PRESS_MISSED) && (m->pressAge < 14)) || locked))
	{
		// It ran out, or the engine is flooded.
		SpecialNights_TmFill(pen, &swoop, 0.0f, 1.0f, bad);
	}
	else if (running)
	{
		const b32 early = !revving && (m->press == SN_PRESS_EARLY) && (m->pressAge < 6);
		const b32 best = (zone == SN_TM_ZONES - 1) && ((pen->time & 1) != 0);
		SpecialNights_TmFill(pen, &swoop, 0.0f, now, early ? bad : (best ? hot : s_worth[zone]));
	}

	// What is still to come: the red box is the one to aim for.
	if (!revving)
	{
		SpecialNights_TmFill(pen, &swoop, 1.0f - (float)SN_TM_PERFECT / 960.0f, 1.0f, SpecialNights_TmMix(grey, aim, open));
	}
	SpecialNights_TmFill(pen, &swoop, 0.0f, 0.5f, SpecialNights_TmMix(grey, shade, open));
	SpecialNights_TmFill(pen, &swoop, 0.5f, 1.0f, SpecialNights_TmMix(grey, light, open));
	SpecialNights_TmEdges(pen, &swoop, open, black, 1.0f);
}

// How long the fire lasts: a fuse that burns from its right end.
internal void SpecialNights_DrawFuse(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	const struct SpecialNightsTmFire *fire = SpecialNights_TmFire(m->fire);
	const Color black = {0}, white = {.r = 255, .g = 255, .b = 255}, light = {.r = 214, .g = 170, .b = 104}, dark = {.r = 132, .g = 84, .b = 40};
	const float y = (float)(pen->foot - SN_TM_FUSE);
	const b32 dying = (m->reserves < 960) && !m->onPad;
	// A quarter of the bar a second. What would run over its end is pressed into the last part.
	const float quarters = (m->shown < 3.0f) ? m->shown : (3.0f + (m->shown - 3.0f) / (m->shown - 2.0f));
	const float length = quarters * 0.25f * (float)pen->wide;
	const b32 fresh = m->gainAge < 4;
	if (m->fire == SN_FIRE_NONE)
	{
		return;
	}

	// What eats it: a small fire that throws sparks.
	const float big = (dying ? 9.0f : 7.0f) + (fresh ? 4.0f : 0.0f) + 2.0f * SpecialNights_TmNoise(60, pen->time);
	for (s32 i = 0; i < 4; i++)
	{
		const u32 life = pen->time + (u32)i * 2u;
		const float t = (float)(life % 7u + 1u) / 7.0f;
		const float cx = 1.75f * (0.3f + SpecialNights_TmNoise((u32)i, life / 7u)), cy = 1.4f * SpecialNights_TmNoise((u32)i + 8u, life / 7u) - 0.9f;
		const float x = length + 7.0f * cx * t, up = y + 6.0f * cy * t + 3.0f * t * t;
		SpecialNights_TmSpark(pen, x, up, x - 3.0f * cx, up - 3.0f * cy, fire->core);
	}
	SpecialNights_TmPuff(pen, length, y - 1.0f, big, 0, white, SN_TM_ADD);
	SpecialNights_TmPuff(pen, length, y - 1.0f, big * 1.8f, 1, fire->body, SN_TM_ADD);
	// The cord: twisted, light and dark.
	for (float x = 0.0f; x < length; x += 4.0f)
	{
		const float to = fminf(x + 2.0f, length), end = fminf(x + 4.0f, length);
		SpecialNights_TmBox(pen, x, to, y - 1.0f, y + 1.0f, fresh ? white : light);
		SpecialNights_TmBox(pen, to, end, y - 1.0f, y + 1.0f, fresh ? white : dark);
	}
	SpecialNights_TmBox(pen, -1.0f, length + 1.0f, y - 2.0f, y + 2.0f, black);
}

// How much fire there is: a flame behind the bar, of the puffs that come out of an exhaust.
internal void SpecialNights_DrawFlame(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	enum
	{
		TONGUES = 6,
		PUFFS = 4,
		LIFE = 12, // frames
	};
	const struct SpecialNightsTmFire *fire = SpecialNights_TmFire(m->fire);
	const Color black = {0};
	const float foot = (float)(pen->foot - SN_TM_BAR), full = (float)pen->wide;
	const b32 dying = (m->reserves < 960) && !m->onPad;
	const float stack = fminf(m->shown / 6.0f, 1.0f), row = fminf((float)m->turbos / (float)SN_TM_COMBO, 1.0f);
	const float size = 0.4f * m->heat + 0.35f * stack + 0.25f * row;
	const float tall = pen->grow * ((dying ? 11.0f : 17.0f) + 22.0f * size + ((m->gainAge < 8) ? (1.0f - (float)m->gainAge / 8.0f) * 9.0f : 0.0f));
	if (m->fire == SN_FIRE_NONE)
	{
		return;
	}
	// First what lights up, then, behind it, what takes the other colours away: a flame has to
	// be seen in front of snow too.
	for (s32 pass = 0; pass < 2; pass++)
	{
		for (s32 i = 0; i < TONGUES * PUFFS; i++)
		{
			const u32 clock = pen->time + (u32)(SpecialNights_TmNoise((u32)(i % TONGUES), 5) * (float)(LIFE / PUFFS)) + (u32)(i / TONGUES * (LIFE / PUFFS));
			const u32 birth = clock / LIFE;
			const float t = (float)(clock % LIFE) / (float)LIFE;
			const float part = ((float)(i % TONGUES) + 0.35f + 0.3f * SpecialNights_TmNoise((u32)i, birth)) / (float)TONGUES;
			// Highest over the middle, as a fire is.
			const float rise = tall * (0.4f + 0.45f * sinf(part * 3.1415927f) + 0.35f * SpecialNights_TmNoise((u32)(i % TONGUES), pen->time / 5u));
			const float x = part * full + (0.5f - part) * full * 0.3f * t + 3.0f * t * (SpecialNights_TmNoise((u32)i + 80u, birth) - 0.5f);
			// Less than half of the sprite is bright.
			const float puff = pen->grow * (13.0f + 6.0f * size) * (1.0f - 0.5f * t);
			const Color c =
			    (t < 0.35f) ? SpecialNights_TmMix(fire->core, fire->body, t / 0.35f) : SpecialNights_TmMix(fire->body, fire->tip, (t - 0.35f) / 0.65f);
			const float left = 1.0f - t * t * 0.5f;
			const Color rest = SpecialNights_TmColor(255.0f - (float)c.r, 255.0f - (float)c.g, 255.0f - (float)c.b);
			SpecialNights_TmPuff(pen, x, foot - 2.0f - rise * t, puff, 3 - (s32)(t * 4.0f),
			                     SpecialNights_TmMix(black, (pass == 0) ? c : rest, left * ((pass == 0) ? 0.55f : 0.45f)),
			                     (pass == 0) ? SN_TM_ADD : SN_TM_TAKE);
		}
	}
}

// A press that was wasted: the smoke of it.
internal void SpecialNights_DrawFizzle(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	const float t = (float)m->pressAge / 12.0f;
	if (((m->press != SN_PRESS_EARLY) && (m->press != SN_PRESS_MISSED)) || (t >= 1.0f))
	{
		return;
	}
	for (s32 i = 0; i < 4; i++)
	{
		const float x = SN_TM_BASE * (1.0f - (float)m->pressLeft / 960.0f) + 9.0f * ((float)i - 1.5f) * (0.5f + t);
		const float y = (float)(pen->foot - SN_TM_BAR) - 5.0f - (9.0f + 8.0f * SpecialNights_TmNoise((u32)i, 21)) * t;
		const float dark = 150.0f * (1.0f - t);
		SpecialNights_TmPuff(pen, x, y, 8.0f + 9.0f * t, 1 + (s32)(t * 3.0f), SpecialNights_TmColor(dark, dark, dark), SN_TM_TAKE);
	}
}

// Turbos in a row without the fire going out. From ten on in the letters of the place.
internal void SpecialNights_DrawCombo(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	static const s16 s_look[] = {SILVER, ORANGE, PAPU_YELLOW, BLUE};
	const b32 dying = (m->reserves < 960) && !m->onPad;
	const s32 look = (dying && ((pen->time & 2) != 0)) ? RED : s_look[m->fire];
	const float heat = fminf((float)m->turbos / (float)SN_TM_COMBO, 1.0f);
	const b32 round = (m->turbos % 10) == 0;
	const s32 font = (m->turbos >= SN_TM_BIG) ? FONT_BIG : FONT_SMALL;
	const struct SpecialNightsJuice pop = SpecialNights_JuiceAt(SN_JUICE_FALL + m->gainAge, round ? 1.0f : (0.5f + 0.3f * heat));
	const s32 foot = pen->foot - SN_TM_COMBO_FOOT;
	struct SpecialNightsTmPen own = *pen;
	char text[16];
	sprintf(text, "%d", (int)m->turbos);
	const s32 wide = DecalFont_GetLineWidth(text, (s16)font);
	if (dying)
	{
		// It is about to be lost.
		own.shake += ((pen->time & 1) != 0) ? 1 : -1;
	}
	SpecialNights_TmText(&own, text, 0, foot, font, look, &pop);
	// The small x that the fruit has too.
	SpecialNights_TmText(&own, "x", wide, foot - ((font == FONT_BIG) ? 3 : 0), FONT_SMALL, look, &pop);
	if (round)
	{
		SpecialNights_TmSparks(pen, (float)(pen->wide - wide / 2), (float)foot - 6.0f, m->gainAge, 16, 16.0f + 6.0f * heat,
		                       SpecialNights_TmFire(m->fire)->core);
	}
}

// What it says, over everything else and never wider than it has to be: a line for each word.
internal void SpecialNights_DrawWord(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m, s32 foot)
{
	struct SpecialNightsJuice j = SpecialNights_JuiceAt(m->wordAge, (m->wordRank >= 3) ? 0.8f : 0.5f);
	char first[sizeof(m->text)];
	const char *second = strchr(m->word, ' ');
	s32 letters = 0;
	j.up *= 0.4f;
	while ((m->word[letters] != 0) && (m->word[letters] != ' ') && (letters < (s32)sizeof(first) - 1))
	{
		first[letters] = m->word[letters];
		letters++;
	}
	first[letters] = 0;
	while ((second != NULL) && (*second == ' '))
	{
		second++;
	}
	if ((second != NULL) && (*second != 0))
	{
		SpecialNights_TmText(pen, second, 0, foot, FONT_SMALL, m->wordLook, &j);
		foot -= 9;
	}
	SpecialNights_TmText(pen, first, 0, foot, FONT_SMALL, m->wordLook, &j);
}

// posX: the right end of the original meter. posY: its foot.
void SpecialNights_DrawTurboMeter(s32 posX, s32 posY, const struct Driver *d)
{
	struct GameTracker *gGT = GAME_TRACKER;
	const struct SpecialNightsTurboMeter *m = &s_snTurboMeter[d->driverID & 3];
	struct SpecialNightsTmPen pen = {0};

	if (m->driver != d)
	{
		return;
	}
	pen.gGT = gGT;
	pen.edge = posX;
	pen.end = gGT->pushBuffer[d->driverID & 3].rect.x + gGT->pushBuffer[d->driverID & 3].rect.w;
	pen.wide = SN_TM_WIDE;
	pen.foot = posY;
	pen.time = gGT->timer;
	pen.grow = 1.0f;
	if ((m->press == SN_PRESS_EARLY) && (m->pressAge < 8))
	{
		pen.shake = ((m->pressAge & 1) != 0) ? 2 : -2;
	}
	else if ((m->press == SN_PRESS_PERFECT) && (m->pressAge < 4))
	{
		pen.foot += (m->pressAge < 2) ? 1 : -1;
	}

	// What is drawn first is in front.
	const b32 combo = (m->fire != SN_FIRE_NONE) && (m->turbos > 1);
	if (m->word != NULL)
	{
		// The number of turbos in a row is never covered: words go over it.
		SpecialNights_DrawWord(&pen, m, posY - SN_TM_COMBO_FOOT - (combo ? ((m->turbos >= SN_TM_BIG) ? 18 : 10) : 0));
	}
	if (combo)
	{
		SpecialNights_DrawCombo(&pen, m);
	}
	if ((m->press >= SN_PRESS_GOOD) && (m->press <= SN_PRESS_PERFECT))
	{
		const b32 best = m->press == SN_PRESS_PERFECT;
		SpecialNights_TmSparks(&pen, SN_TM_BASE * (1.0f - (float)m->pressLeft / 960.0f), (float)(posY - SN_TM_BAR) - 5.0f, m->pressAge,
		                       best ? 14 : ((m->press == SN_PRESS_GREAT) ? 9 : 5), best ? 17.0f : 10.0f, SpecialNights_TmFire(SN_FIRE_HOLY)->core);
	}
	SpecialNights_DrawTiming(&pen, m, d);
	SpecialNights_DrawFizzle(&pen, m);
	SpecialNights_DrawFuse(&pen, m);
	SpecialNights_DrawFlame(&pen, m);
}

#endif
