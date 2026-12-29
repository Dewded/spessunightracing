#include <common.h>

// Special Nights: the turbo meter of races with 3 or 4 players (native builds only).
//
// In front is a bar for the timing of the next press and nothing else. It fills in one second,
// grey as long as a press fizzles. From the taller second half on the whole bar takes the
// colour of what a press is worth right now: red, orange, yellow, and green in the last 3
// frames. The fire has no scale. The time it has left is a fuse that burns down under the bar,
// and behind the bar stands a flame: the more of it and the faster, the bigger. Everything is
// at the bottom right of a view and fills from left to right.
//
// This only draws. What it shows is worked out in SpecialNightsTurboWatch.c.

#if defined(CTR_NATIVE)

#define SN_TM_WIDE    54    // both bars. The original's was 49.
#define SN_TM_TEXT    0.65f // times the small font
#define SN_TM_ZONES   5
#define SN_TM_COMBO      30 // turbos in a row make the number as big as it gets

// Up from the foot of the meter.
#define SN_TM_FUSE       2 // the middle of the fuse
#define SN_TM_BAR        5
#define SN_TM_LOW        4 // the half where a press fizzles
#define SN_TM_HIGH       9 // the half where it works
#define SN_TM_COMBO_FOOT 17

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
	// Sparks and glow stop at the end of the view: next to it is another player's.
	const s32 x = pen->edge - pen->wide + (s32)floorf(along + 0.5f) + pen->shake;
	return (s16)((x < pen->end) ? x : pen->end);
}

// Four corners: the left side's top, the right side's top, and the same at the bottom.
internal void SpecialNights_TmShape(const struct SpecialNightsTmPen *pen, const float at[4][2], const Color color[4], b32 light)
{
	struct GlowPacket
	{
		DR_TPAGE page;
		POLY_G4 poly;
	};
	struct PrimMem *mem = &pen->gGT->backBuffer->primMem;
	u32 *ot = pen->gGT->pushBuffer_UI.ptrOT;
	struct GlowPacket *packet = (struct GlowPacket *)mem->cursor;
	POLY_G4 *p = light ? &packet->poly : (POLY_G4 *)mem->cursor;
	if ((void *)packet > (void *)mem->guardEnd)
	{
		return;
	}
	mem->cursor = (void *)(p + 1);
	setPolyG4(p);
	setRGB0(p, color[0].r, color[0].g, color[0].b);
	setRGB1(p, color[1].r, color[1].g, color[1].b);
	setRGB2(p, color[2].r, color[2].g, color[2].b);
	setRGB3(p, color[3].r, color[3].g, color[3].b);
	p->x0 = SpecialNights_TmX(pen, at[0][0]);
	p->y0 = (s16)floorf(at[0][1] + 0.5f);
	p->x1 = SpecialNights_TmX(pen, at[1][0]);
	p->y1 = (s16)floorf(at[1][1] + 0.5f);
	p->x2 = SpecialNights_TmX(pen, at[2][0]);
	p->y2 = (s16)floorf(at[2][1] + 0.5f);
	p->x3 = SpecialNights_TmX(pen, at[3][0]);
	p->y3 = (s16)floorf(at[3][1] + 0.5f);
	if (!light)
	{
		AddPrim(ot, p);
		return;
	}
	// The draw mode, an empty command and the shape are one packet, as in CTR_Box_DrawClearBox.
	setcode(p, 0x3a);
	p->tag = 0;
	setlen(packet, 10);
	packet->page.code[0] = (1u << 5) | 0xe1000e00u;
	AddPrim(ot, packet);
}

internal void SpecialNights_TmBox(const struct SpecialNightsTmPen *pen, float from, float to, float top, float bottom, Color near0, Color far0, float darker)
{
	const float at[4][2] = {{from, top}, {to, top}, {from, bottom}, {to, bottom}};
	const Color black = {0};
	const Color color[4] = {near0, far0, SpecialNights_TmMix(near0, black, darker), SpecialNights_TmMix(far0, black, darker)};
	SpecialNights_TmShape(pen, at, color, false);
}

// Light that fades to its edges.
internal void SpecialNights_TmGlow(const struct SpecialNightsTmPen *pen, float x, float y, float wide, float tall, Color c)
{
	const Color none = {0};
	for (s32 i = 0; i < 4; i++)
	{
		const float dx = ((i & 1) != 0) ? wide : -wide;
		const float dy = ((i & 2) != 0) ? tall : -tall;
		const float at[4][2] = {{x, y}, {x + dx, y}, {x, y + dy}, {x + dx * 0.7f, y + dy * 0.7f}};
		const Color color[4] = {c, none, none, none};
		SpecialNights_TmShape(pen, at, color, true);
	}
}

// Text that ends `at` units to the left of the right end. When it swells it grows away from
// the end of the view.
internal void SpecialNights_TmText(const struct SpecialNightsTmPen *pen, const char *text, float at, s32 foot, float size, s32 look,
                                   const struct SpecialNightsJuice *j, b32 outline)
{
	const s32 wide = SpecialNights_JuiceWidth(text, FONT_SMALL, size);
	const s32 middle = pen->edge - (s32)at - wide / 2 + pen->shake;
	const s32 last = pen->end - 2 - (s32)((float)wide * j->wide * 0.5f);
	const s32 x = (middle < last) ? middle : last;
	SpecialNights_DrawJuicy(pen->gGT, text, x, foot, FONT_SMALL, size, look, j);
	if (outline)
	{
		// In front of the flame. The shadow has the right and the lower side already.
		static const Color s_dark[4] = {{0}, {0}, {0}, {0}};
		static const s8 s_side[3][2] = {{-1, 0}, {0, -1}, {1, 0}};
		for (s32 i = 0; i < (s32)len(s_side); i++)
		{
			SpecialNights_JuiceLayer(pen->gGT, text, x + s_side[i][0], foot + s_side[i][1] - (s32)j->up, FONT_SMALL, size * j->wide, size * j->tall, s_dark);
		}
	}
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

// t: 0 where the fire comes from .. 1 where it is hottest.
internal Color SpecialNights_FireColor(enum SpecialNightsFire fire, float t)
{
	static const Color s_ramp[4][3] = {
	    {{.r = 70, .g = 66, .b = 72}, {.r = 110, .g = 105, .b = 112}, {.r = 170, .g = 165, .b = 170}},
	    {{.r = 205, .g = 30, .b = 8}, {.r = 255, .g = 118, .b = 0}, {.r = 255, .g = 225, .b = 70}},
	    {{.r = 255, .g = 120, .b = 0}, {.r = 255, .g = 208, .b = 40}, {.r = 255, .g = 255, .b = 220}},
	    {{.r = 20, .g = 60, .b = 225}, {.r = 50, .g = 160, .b = 255}, {.r = 215, .g = 250, .b = 255}},
	};
	t = fmaxf(0.0f, fminf(t, 1.0f)) * 2.0f;
	return (t < 1.0f) ? SpecialNights_TmMix(s_ramp[fire][0], s_ramp[fire][1], t) : SpecialNights_TmMix(s_ramp[fire][1], s_ramp[fire][2], t - 1.0f);
}

internal void SpecialNights_TmSparks(const struct SpecialNightsTmPen *pen, float x, float y, s32 age, s32 count, float far0, Color c)
{
	const float t = (float)age / 10.0f;
	const Color none = {0};
	if ((age < 1) || (age > 10))
	{
		return;
	}
	for (s32 i = 0; i < count; i++)
	{
		const float turn = ((float)i + 0.6f * SpecialNights_TmNoise((u32)i, 7)) * 6.2831853f / (float)count;
		const float out = far0 * (0.6f + 0.4f * SpecialNights_TmNoise((u32)i, 3)) * (1.0f - (1.0f - t) * (1.0f - t));
		const float in0 = out * (0.35f + 0.5f * t);
		// A unit across is a little over half as long as one down.
		const float cx = cosf(turn) * 1.7f, cy = sinf(turn);
		const float at[4][2] = {{x + cx * out, y + cy * out},
		                        {x + cx * in0 - cy * 1.6f, y + cy * in0 + cx * 0.6f},
		                        {x + cx * in0 + cy * 1.6f, y + cy * in0 - cx * 0.6f},
		                        {x + cx * in0 * 0.5f, y + cy * in0 * 0.5f}};
		const Color color[4] = {c, c, c, none};
		SpecialNights_TmShape(pen, at, color, false);
	}
}

// The timing of one press.
internal void SpecialNights_DrawTiming(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	static const s16 s_until[SN_TM_ZONES + 1] = {960, SN_TM_WORKS, SN_TM_GOOD, SN_TM_GREAT, SN_TM_PERFECT, 0};
	static const Color s_worth[SN_TM_ZONES] = {{.r = 135, .g = 140, .b = 160},
	                                           {.r = 225, .g = 45, .b = 20},
	                                           {.r = 255, .g = 125, .b = 0},
	                                           {.r = 255, .g = 225, .b = 30},
	                                           {.r = 70, .g = 255, .b = 70}};
	const Color black = {0}, white = {.r = 255, .g = 255, .b = 255}, empty = {.r = 30, .g = 30, .b = 38}, bad = {.r = 170, .g = 25, .b = 25};
	const b32 revving = d->kartState == KS_ENGINE_REVVING;
	const b32 locked = revving && (d->KartStates.RevEngine.lockoutFlags & REV_ENGINE_LOCKOUT_ALL);
	const b32 running = (d->turbo_MeterRoomLeft > 0) && !locked;
	const b32 works = !revving && (m->press >= SN_PRESS_WEAK) && (m->press <= SN_PRESS_PERFECT);
	const float full = (float)pen->wide;
	const float half = full * 0.5f;
	const float bottom = (float)(pen->foot - SN_TM_BAR);
	const float now = running ? (full * (1.0f - (float)d->turbo_MeterRoomLeft / 960.0f)) : 0.0f;
	// Without a slide it lies low and dark, and the flame has the place.
	float low = (float)SN_TM_LOW * (0.5f + 0.5f * m->open), high = (float)SN_TM_HIGH * (0.4f + 0.6f * m->open);
	s32 zone = 0;

	while (running && (zone < SN_TM_ZONES - 1) && (d->turbo_MeterRoomLeft <= s_until[zone + 1]))
	{
		zone++;
	}
	if (revving && (zone > 0))
	{
		zone = 2;
	}
	const b32 best = zone == SN_TM_ZONES - 1;
	if (best)
	{
		low += 1.0f;
		high += 1.0f;
	}

	// The press that just was: all of the bar flashes, then it sinks into the fire.
	if (works && (m->pressAge < 8))
	{
		const float end = full * (1.0f - (float)m->pressLeft / 960.0f);
		const float left = (m->pressAge < 4) ? 1.0f : (1.0f - 0.22f * (float)(m->pressAge - 3));
		const float grown = (m->pressAge < 2) ? 1.0f : 0.0f;
		const Color c = (m->pressAge < 3) ? white : s_worth[m->press - SN_PRESS_WEAK + 1];
		SpecialNights_TmBox(pen, 0.0f, fminf(half, end), bottom - low * left - grown, bottom, c, c, 0.0f);
		SpecialNights_TmBox(pen, half, fmaxf(half, end), bottom - high * left - grown, bottom, c, c, 0.0f);
	}
	else if (!running && (((m->press == SN_PRESS_MISSED) && (m->pressAge < 14)) || locked))
	{
		// It ran out, or the engine is flooded.
		SpecialNights_TmBox(pen, 0.0f, half, bottom - low, bottom, bad, bad, 0.0f);
		SpecialNights_TmBox(pen, half, full, bottom - high, bottom, bad, bad, 0.0f);
	}
	else if (running)
	{
		const Color c = (!revving && (m->press == SN_PRESS_EARLY) && (m->pressAge < 6)) ? bad : s_worth[zone];
		const float edge = fmaxf(0.0f, now - 2.0f);
		SpecialNights_TmBox(pen, edge, now, bottom - ((now > half) ? high : low), bottom, white, white, 0.0f);
		SpecialNights_TmBox(pen, 0.0f, fminf(half, edge), bottom - low, bottom, c, c, 0.25f);
		if (edge > half)
		{
			SpecialNights_TmBox(pen, half, edge, bottom - high, bottom, c, c, 0.25f);
		}
	}

	// What is still to come: the green box is the one to aim for.
	SpecialNights_TmBox(pen, 0.0f, half, bottom - low, bottom, empty, empty, 0.0f);
	for (s32 i = 1; i < SN_TM_ZONES; i++)
	{
		const float from = full * (1.0f - (float)s_until[i] / 960.0f), to = full * (1.0f - (float)s_until[i + 1] / 960.0f);
		const b32 aim = (i == SN_TM_ZONES - 1) && !revving;
		const Color c = SpecialNights_TmMix(empty, s_worth[revving ? 2 : i], (aim ? 0.65f : 0.33f) * m->open);
		if (aim)
		{
			SpecialNights_TmBox(pen, from, from + 1.0f, bottom - high, bottom, black, black, 0.0f);
		}
		SpecialNights_TmBox(pen, from, to, bottom - high, bottom, c, c, 0.0f);
	}
	SpecialNights_TmBox(pen, -1.0f, half, bottom - low - 1.0f, bottom + 1.0f, black, black, 0.0f);
	SpecialNights_TmBox(pen, half - 1.0f, full + 1.0f, bottom - high - 1.0f, bottom + 1.0f, black, black, 0.0f);

	// Light around it tells the colour to the corner of an eye that is on the road.
	if (works && (m->pressAge < 14) && (m->press >= SN_PRESS_GOOD))
	{
		const b32 perfect = m->press == SN_PRESS_PERFECT;
		const float fade = 1.0f - (float)m->pressAge / 14.0f;
		SpecialNights_TmGlow(pen, full * (1.0f - (float)m->pressLeft / 960.0f), bottom - 4.0f, perfect ? 40.0f : 22.0f, perfect ? 20.0f : 11.0f,
		                     SpecialNights_TmColor(255.0f * fade, 170.0f * fade, 50.0f * fade));
	}
	else if (zone > 0)
	{
		SpecialNights_TmGlow(pen, full * 0.6f, bottom - 4.0f, full * 0.8f, 16.0f, SpecialNights_TmMix(black, s_worth[zone], best ? 0.5f : 0.25f));
	}
}

// Three tries in a slide, or how strong the start is going to be.
internal void SpecialNights_DrawTries(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	static const Color s_try[] = {{.r = 60, .g = 60, .b = 66},   {.r = 95, .g = 95, .b = 110},   {.r = 175, .g = 60, .b = 20}, {.r = 255, .g = 130, .b = 10},
	                              {.r = 255, .g = 205, .b = 40}, {.r = 255, .g = 255, .b = 235}, {.r = 110, .g = 25, .b = 25}};
	const Color black = {0};
	// In the corner over the low half of the bar.
	const float y = (float)(pen->foot - SN_TM_BAR - SN_TM_LOW) - 4.0f;
	s32 ready = 0;
	if (m->open < 0.5f)
	{
		return;
	}
	if (d->kartState == KS_ENGINE_REVVING)
	{
		const s32 third = d->const_SacredFireSpeed / SN_TM_TRIES;
		ready = (third > 0) ? ((d->KartStates.RevEngine.boostMeter - d->const_AccelSpeed_ClassStat + third / 4) / third) : 0;
	}
	for (s32 i = 0; i < SN_TM_TRIES; i++)
	{
		const b32 fresh = (m->pressAge < 5) && (i == m->used - 1);
		const float x = 2.0f + 7.0f * (float)i;
		const float w = fresh ? 4.0f : 2.0f, h = fresh ? 3.0f : 1.0f;
		const Color c = (d->kartState == KS_ENGINE_REVVING) ? ((i < ready) ? s_try[SN_PRESS_GREAT] : s_try[0]) : s_try[m->tries[i]];
		const Color color[4] = {c, c, c, c}, dark[4] = {black, black, black, black};
		const float at[4][2] = {{x, y - h}, {x + w, y}, {x - w, y}, {x, y + h}};
		const float around[4][2] = {{x, y - h - 1.0f}, {x + w + 1.0f, y}, {x - w - 1.0f, y}, {x, y + h + 1.0f}};
		SpecialNights_TmShape(pen, at, color, false);
		SpecialNights_TmShape(pen, around, dark, false);
	}
}

// How long the fire lasts: a fuse that burns from its right end.
internal void SpecialNights_DrawFuse(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	const Color black = {0}, white = {.r = 255, .g = 255, .b = 255}, light = {.r = 214, .g = 178, .b = 120}, dark = {.r = 128, .g = 88, .b = 48};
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

	// The spark that eats it.
	const float big = (dying ? 1.5f : 1.0f) * (fresh ? 1.6f : 1.0f);
	const Color hot = SpecialNights_FireColor(m->fire, 1.0f), warm = SpecialNights_FireColor(m->fire, dying ? 0.0f : 0.5f);
	for (s32 layer = 0; layer < 2; layer++)
	{
		const Color c = (layer == 0) ? white : ((((pen->time >> 1) & 1) != 0) ? hot : warm);
		const Color star[4] = {c, c, c, c};
		for (s32 i = 0; i < 2; i++)
		{
			const float ray = big * (layer + 1) * (1.4f + 1.3f * SpecialNights_TmNoise((u32)(i + 60), pen->time));
			const float thin = big * (layer + 1) * 0.7f;
			const float x = ((i == 0) ? ray : thin) * 1.6f, h = (i == 0) ? thin : ray;
			const float at[4][2] = {{length, y - h}, {length + x, y}, {length - x, y}, {length, y + h}};
			SpecialNights_TmShape(pen, at, star, false);
		}
	}
	// Bits of it fly off.
	for (s32 i = 0; i < 3; i++)
	{
		const u32 life = pen->time + (u32)i * 3u;
		const float t = (float)(life % 9u) / 9.0f;
		const float x = length + (2.0f + 7.0f * SpecialNights_TmNoise((u32)i, life / 9u)) * t;
		const float up = y - (6.0f * SpecialNights_TmNoise((u32)i + 8u, life / 9u) - 2.0f) * t + 3.0f * t * t;
		SpecialNights_TmBox(pen, x, x + 1.0f, up, up + 1.0f, hot, hot, 0.0f);
	}
	// The cord: twisted, light and dark.
	for (float x = 0.0f; x < length; x += 3.0f)
	{
		const float to = fminf(x + 1.5f, length), end = fminf(x + 3.0f, length);
		const Color a = fresh ? white : light, b = fresh ? white : dark;
		SpecialNights_TmBox(pen, x, to, y - 1.0f, y + 1.0f, a, a, 0.3f);
		SpecialNights_TmBox(pen, to, end, y - 1.0f, y + 1.0f, b, b, 0.3f);
	}
	SpecialNights_TmBox(pen, -1.0f, length + 1.0f, y - 2.0f, y + 2.0f, black, black, 0.0f);
}

// How much fire there is: a flame behind the bar.
internal void SpecialNights_DrawFlame(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	enum
	{
		TONGUES = 9
	};
	static const float s_tall[3] = {0.5f, 0.76f, 1.0f}, s_wide[3] = {2.6f, 4.0f, 5.4f}, s_color[3] = {1.0f, 0.5f, 0.0f};
	const Color black = {0};
	const float foot = (float)(pen->foot - SN_TM_BAR);
	const b32 dying = (m->reserves < 960) && !m->onPad;
	const float stack = fminf(m->shown / 6.0f, 1.0f), row = fminf((float)m->turbos / (float)SN_TM_COMBO, 1.0f);
	const float size = 0.4f * m->heat + 0.35f * stack + 0.25f * row;
	const float tall = (dying ? 7.0f : 11.0f) + 17.0f * size + ((m->gainAge < 8) ? (1.0f - (float)m->gainAge / 8.0f) * 8.0f : 0.0f);
	if (m->fire == SN_FIRE_NONE)
	{
		return;
	}
	for (s32 layer = 0; layer < 3; layer++)
	{
		const Color body = SpecialNights_FireColor(m->fire, s_color[layer]);
		const Color tip = SpecialNights_FireColor(m->fire, s_color[layer] - 0.25f);
		const Color color[4] = {tip, body, body, body};
		for (s32 i = 0; i < TONGUES; i++)
		{
			const u32 own = (u32)(i + layer * 16);
			const float part = ((float)i + 0.5f) / (float)TONGUES;
			const float x = part * (float)pen->wide;
			// Highest over the middle, as a fire is.
			const float arch = 0.55f + 0.45f * sinf(part * 3.1415927f);
			const float h = tall * s_tall[layer] * arch * (0.6f + 0.55f * SpecialNights_TmWander(own, pen->time + own, 4));
			const float sway = 5.0f * (SpecialNights_TmWander(own + 50u, pen->time, 5) - 0.5f);
			const float w = s_wide[layer] * (0.8f + 0.4f * size);
			const float at[4][2] = {{x + sway, foot - h}, {x + w + sway * 0.3f, foot - h * 0.4f}, {x - w + sway * 0.3f, foot - h * 0.4f}, {x, foot}};
			SpecialNights_TmShape(pen, at, color, false);
		}
	}
	const float beat = 0.2f + 0.25f * size + 0.08f * SpecialNights_TmNoise(9, pen->time >> 1);
	SpecialNights_TmGlow(pen, (float)pen->wide * 0.5f, foot - tall * 0.4f, 34.0f + 14.0f * size, 12.0f + 12.0f * size,
	                     SpecialNights_TmMix(black, SpecialNights_FireColor(m->fire, 0.35f), beat));
}

// Turbos in a row without the fire going out: the more, the bigger and the hotter.
internal void SpecialNights_DrawCombo(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	static const s16 s_look[] = {SILVER, ORANGE, WHITE, BLUE};
	const b32 dying = (m->reserves < 960) && !m->onPad;
	const s32 look = (dying && ((pen->time & 2) != 0)) ? RED : s_look[m->fire];
	const float heat = fminf((float)m->turbos / (float)SN_TM_COMBO, 1.0f);
	const float size = SN_TM_TEXT + 0.1f + 0.4f * heat;
	const b32 round = (m->turbos % 10) == 0;
	const struct SpecialNightsJuice pop = SpecialNights_JuiceAt(SN_JUICE_FALL + m->gainAge, round ? 1.2f : (0.6f + 0.3f * heat));
	const s32 foot = pen->foot - SN_TM_COMBO_FOOT;
	struct SpecialNightsTmPen own = *pen;
	char text[16];
	sprintf(text, "x%d", (int)m->turbos);
	const s32 wide = SpecialNights_JuiceWidth(text, FONT_SMALL, size);
	const float x = (float)(pen->wide - wide / 2), y = (float)foot - 4.0f * size;
	if (dying)
	{
		// It is about to be lost.
		own.shake += ((pen->time & 1) != 0) ? 1 : -1;
	}
	SpecialNights_TmText(&own, text, 0.0f, foot, size, look, &pop, true);
	if (round)
	{
		SpecialNights_TmSparks(pen, x, y, m->gainAge, 14, 14.0f + 6.0f * heat, SpecialNights_FireColor(m->fire, 1.0f));
	}
	if (m->turbos >= 10)
	{
		const float beat = 0.2f + 0.25f * heat + 0.08f * SpecialNights_TmNoise(11, pen->time >> 1);
		const Color black = {0};
		SpecialNights_TmGlow(pen, x, y, 24.0f + 20.0f * heat, 12.0f + 8.0f * heat, SpecialNights_TmMix(black, SpecialNights_FireColor(m->fire, 0.5f), beat));
	}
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
	if ((m->press == SN_PRESS_EARLY) && (m->pressAge < 8))
	{
		pen.shake = ((m->pressAge & 1) != 0) ? 2 : -2;
	}
	else if ((m->press == SN_PRESS_PERFECT) && (m->pressAge < 4))
	{
		pen.foot += (m->pressAge < 2) ? 1 : -1;
	}

	if (m->word != NULL)
	{
		// At the very side of the view and hardly wider than the bars: it must not cover the road.
		struct SpecialNightsJuice j = SpecialNights_JuiceAt(m->wordAge, (m->wordRank >= 3) ? 0.8f : 0.5f);
		const float room = (float)(pen.wide + 16) / (float)SpecialNights_JuiceWidth(m->word, FONT_SMALL, 1.0f);
		j.up *= 0.4f;
		// The number of turbos in a row is never covered: words go over it.
		SpecialNights_TmText(&pen, m->word, -4.0f, posY - SN_TM_COMBO_FOOT - ((m->turbos > 1) ? 11 : 0), fminf(room, 0.8f), m->wordLook, &j, false);
	}
	// What is drawn first is in front.
	if ((m->fire != SN_FIRE_NONE) && (m->turbos > 1))
	{
		SpecialNights_DrawCombo(&pen, m);
	}
	if ((m->press >= SN_PRESS_GOOD) && (m->press <= SN_PRESS_PERFECT))
	{
		const b32 best = m->press == SN_PRESS_PERFECT;
		SpecialNights_TmSparks(&pen, (float)pen.wide * (1.0f - (float)m->pressLeft / 960.0f), (float)(posY - SN_TM_BAR) - 4.0f, m->pressAge,
		                       best ? 12 : ((m->press == SN_PRESS_GREAT) ? 8 : 5), best ? 15.0f : 9.0f,
		                       SpecialNights_FireColor(SN_FIRE_HOLY, best ? 0.9f : 0.4f));
	}
	SpecialNights_DrawTries(&pen, m, d);
	SpecialNights_DrawTiming(&pen, m, d);
	SpecialNights_DrawFuse(&pen, m);
	SpecialNights_DrawFlame(&pen, m);
}

#endif
