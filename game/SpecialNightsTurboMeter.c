#include <common.h>

// Special Nights: the turbo meter of races with 3 or 4 players (native builds only).
//
// It shows what the game does with turbos. The lower bar is one press: a slide fills it in
// one second, a press in the first half fizzles, and after that every frame of waiting is
// worth more. Its steps are as high as they are worth. The upper bar is the fire itself:
// as long as the seconds left to burn, as high as it is fast. A new turbo adds seconds, and
// the speed stays that of the best one for as long as the fire never goes out. Both sit at
// the bottom right of every view and fill from left to right.
//
// Nothing here changes how a kart drives: every frame it looks at what the game has done.

#if defined(CTR_NATIVE)

#include <math.h>

#define SN_TM_WIDE    54    // both bars. The original's was 49.
#define SN_TM_TEXT    0.65f // times the small font
#define SN_TM_SECONDS 5     // of fire fill the bar; what is more lies over it
#define SN_TM_ZONES   5
#define SN_TM_TRIES   3 // turbos in a slide
#define SN_TM_NEVER   9999

// How sharp a press was, in ticks (960 in a second) that were left in the meter.
#define SN_TM_PERFECT 100 // the last 3 frames
#define SN_TM_GREAT   230 // the last 7
#define SN_TM_GOOD    320 // before this a turbo burns shorter than the wait for it took
#define SN_TM_WORKS   480

enum SpecialNightsPress
{
	SN_PRESS_NONE,
	SN_PRESS_EARLY, // fizzled
	SN_PRESS_WEAK,  // the wait took longer than it burns
	SN_PRESS_GOOD,
	SN_PRESS_GREAT,
	SN_PRESS_PERFECT,
	SN_PRESS_MISSED, // the meter ran out
};

enum SpecialNightsFire
{
	SN_FIRE_NONE,
	SN_FIRE_TURBO,
	SN_FIRE_HOLY, // a turbo pad's
	SN_FIRE_BLUE, // a super turbo pad's
};

struct SpecialNightsTurboMeter
{
	const struct Driver *driver;
	u32 seen;

	// What it looked like a frame ago.
	s32 left, reserves, attempted, success;
	s32 state;
	enum SpecialNightsFire fire;
	b32 onPad, maskStart;

	// The press.
	enum SpecialNightsPress press;
	s32 pressAge, pressLeft;
	u8 tries[SN_TM_TRIES];
	s32 used, perfects;
	float open;

	// The fire.
	s32 turbos, heldTicks;
	float heat, shown; // seconds shown, catching up with the real ones
	s32 gain, gainAge;

	// What it says.
	const char *word;
	char text[24];
	s32 wordAge, wordLife, wordLook, wordRank;
};

internal struct SpecialNightsTurboMeter s_snTurboMeter[4];

internal enum SpecialNightsFire SpecialNights_FireOf(const struct Driver *d)
{
	if (d->reserves <= 0)
	{
		return SN_FIRE_NONE;
	}
	return (d->fireSpeedCap > d->const_SacredFireSpeed) ? SN_FIRE_BLUE : ((d->fireSpeedCap == d->const_SacredFireSpeed) ? SN_FIRE_HOLY : SN_FIRE_TURBO);
}

// 0..1: how fast the fire is, from the smallest turbo to a super turbo pad.
internal float SpecialNights_FireHeat(const struct Driver *d, enum SpecialNightsFire fire)
{
	const float span = (float)(d->const_SacredFireSpeed - d->const_SingleTurboSpeed);
	if (fire == SN_FIRE_NONE)
	{
		return 0.0f;
	}
	if (fire != SN_FIRE_TURBO)
	{
		return (fire == SN_FIRE_BLUE) ? 1.0f : 0.75f;
	}
	return 0.25f + ((span > 0.0f) ? (0.5f * fminf((float)(d->fireSpeedCap - d->const_SingleTurboSpeed) / span, 1.0f)) : 0.0f);
}

// rank: a more important word is not covered by a lesser one.
internal void SpecialNights_MeterSays(struct SpecialNightsTurboMeter *m, const char *word, s32 look, s32 life, s32 rank)
{
	if ((m->word != NULL) && (rank < m->wordRank) && (m->wordAge < m->wordLife / 2))
	{
		return;
	}
	m->word = word;
	m->wordLook = look;
	m->wordLife = life;
	m->wordRank = rank;
	m->wordAge = 0;
}

internal void SpecialNights_MeterForget(struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	memset(m, 0, sizeof(*m));
	m->driver = d;
	m->pressAge = m->gainAge = SN_TM_NEVER;
	m->reserves = d->reserves;
	m->fire = SpecialNights_FireOf(d);
	m->turbos = (d->reserves > 0) ? 1 : 0;
	m->shown = (float)d->reserves / 960.0f;
	m->state = d->kartState;
	m->left = d->turbo_MeterRoomLeft;
	if (d->kartState == KS_DRIFTING)
	{
		m->attempted = d->KartStates.Drifting.numBoostsAttempted;
		m->success = d->KartStates.Drifting.numBoostsSuccess;
	}
}

internal void SpecialNights_MeterPressed(struct SpecialNightsTurboMeter *m, enum SpecialNightsPress press, s32 left)
{
	m->press = press;
	m->pressAge = 0;
	m->pressLeft = left;
	if (press == SN_PRESS_MISSED)
	{
		while (m->used < SN_TM_TRIES)
		{
			m->tries[m->used++] = SN_PRESS_MISSED;
		}
		return;
	}
	if (m->used < SN_TM_TRIES)
	{
		m->tries[m->used++] = (u8)press;
	}
	if (press == SN_PRESS_PERFECT)
	{
		m->perfects++;
		SpecialNights_MeterSays(m, (m->perfects == SN_TM_TRIES) ? "TRIPLE!" : "PERFECT!", PAPU_YELLOW, (m->perfects == SN_TM_TRIES) ? 40 : 18, 3);
	}
	else if (press == SN_PRESS_GREAT)
	{
		SpecialNights_MeterSays(m, "GREAT!", ORANGE, 16, 2);
	}
	else if (press == SN_PRESS_EARLY)
	{
		SpecialNights_MeterSays(m, "TOO EARLY", SILVER, 16, 1);
	}
}

// The slide: every press is one try of three, and what came out of it is in the counters.
internal void SpecialNights_MeterWatchSlide(struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	const s32 attempted = d->KartStates.Drifting.numBoostsAttempted;
	const s32 success = d->KartStates.Drifting.numBoostsSuccess;
	if (m->state != KS_DRIFTING)
	{
		memset(m->tries, 0, sizeof(m->tries));
		m->used = m->perfects = 0;
		m->attempted = m->success = 0;
	}
	if (attempted != m->attempted)
	{
		enum SpecialNightsPress press = SN_PRESS_EARLY;
		if (success > m->success)
		{
			press = (m->left <= SN_TM_PERFECT) ? SN_PRESS_PERFECT
			                                   : ((m->left <= SN_TM_GREAT) ? SN_PRESS_GREAT : ((m->left <= SN_TM_GOOD) ? SN_PRESS_GOOD : SN_PRESS_WEAK));
		}
		else if (attempted - m->attempted >= SN_TM_TRIES)
		{
			press = SN_PRESS_MISSED;
		}
		SpecialNights_MeterPressed(m, press, m->left);
	}
	m->attempted = attempted;
	m->success = success;
}

internal void SpecialNights_MeterFireOut(struct SpecialNightsTurboMeter *m)
{
	// How long it was kept is what counts.
	const s32 held = m->heldTicks / 960;
	if ((held >= 5) || (m->turbos >= 5))
	{
		sprintf(m->text, "x%d  %d.%ds", (int)m->turbos, (int)held, (int)((m->heldTicks % 960) / 96));
		SpecialNights_MeterSays(m, m->text, (held >= 10) ? PAPU_YELLOW : SILVER, 60, 5);
	}
	m->turbos = 0;
	m->heldTicks = 0;
}

internal void SpecialNights_MeterWatchFire(struct SpecialNightsTurboMeter *m, const struct Driver *d, s32 elapsed)
{
	const enum SpecialNightsFire fire = SpecialNights_FireOf(d);
	const s32 burnt = (m->reserves > elapsed) ? (m->reserves - elapsed) : 0;
	const s32 more = d->reserves - burnt;

	// On a turbo pad the time stands still, which is not a turbo.
	if (more > elapsed + 8)
	{
		m->gain = more;
		m->gainAge = 0;
		m->turbos++;
		if ((m->state == KS_ENGINE_REVVING) && !m->maskStart &&
		    (d->fireSpeedCap >= d->const_SingleTurboSpeed + (d->const_SacredFireSpeed - d->const_SingleTurboSpeed) / 2))
		{
			SpecialNights_MeterSays(m, "GREAT START!", PAPU_YELLOW, 40, 3);
		}
	}
	if (d->reserves > 0)
	{
		m->heldTicks += elapsed;
	}
	else if (m->reserves > 0)
	{
		SpecialNights_MeterFireOut(m);
	}
	if (fire != m->fire)
	{
		if (fire == SN_FIRE_BLUE)
		{
			SpecialNights_MeterSays(m, "BLUE FIRE!", BLUE, 32, 4);
		}
		else if ((fire == SN_FIRE_HOLY) && (m->fire != SN_FIRE_BLUE))
		{
			SpecialNights_MeterSays(m, "HOLY FIRE!", PAPU_YELLOW, 32, 4);
		}
	}
	m->fire = fire;
	m->reserves = d->reserves;

	const float real = (float)d->reserves / 960.0f;
	m->shown += (real - m->shown) * ((real > m->shown) ? 0.35f : 1.0f);
	m->heat += (SpecialNights_FireHeat(d, fire) - m->heat) * 0.4f;
}

internal void SpecialNights_MeterWatch(struct SpecialNightsTurboMeter *m, const struct Driver *d, const struct GameTracker *gGT)
{
	const s32 elapsed = gGT->elapsedTimeMS;
	m->pressAge += (m->pressAge < SN_TM_NEVER);
	m->gainAge += (m->gainAge < SN_TM_NEVER);
	if ((m->word != NULL) && (++m->wordAge >= m->wordLife))
	{
		m->word = NULL;
	}
	if (d->kartState == KS_DRIFTING)
	{
		SpecialNights_MeterWatchSlide(m, d);
	}
	SpecialNights_MeterWatchFire(m, d, elapsed);
	const b32 busy = (d->kartState == KS_DRIFTING) || (d->kartState == KS_ENGINE_REVVING) || (m->pressAge < 14);
	m->open += ((busy ? 1.0f : 0.0f) - m->open) * (busy ? 0.6f : 0.3f);
	m->maskStart = (d->kartState == KS_ENGINE_REVVING) && d->KartStates.RevEngine.boolMaskGrab;
	m->onPad = (d->stepFlagSet & COLL_STEP_TRIGGER_TURBO_PAD_MASK) != 0;
	m->state = d->kartState;
	m->left = d->turbo_MeterRoomLeft;
}

// ---- drawing. What is drawn first is on top.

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

// Text that ends `at` units to the left of the right end.
internal void SpecialNights_TmText(const struct SpecialNightsTmPen *pen, const char *text, float at, s32 foot, float size, s32 look,
                                   const struct SpecialNightsJuice *j)
{
	const s32 wide = SpecialNights_JuiceWidth(text, FONT_SMALL, size);
	SpecialNights_DrawJuicy(pen->gGT, text, pen->edge - (s32)at - wide / 2 + pen->shake, foot, FONT_SMALL, size, look, j);
}

internal float SpecialNights_TmNoise(u32 a, u32 b)
{
	u32 h = a * 374761393u + b * 668265263u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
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

// The bar of one press.
internal void SpecialNights_DrawPressBar(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	static const s16 s_until[SN_TM_ZONES + 1] = {960, SN_TM_WORKS, SN_TM_GOOD, SN_TM_GREAT, SN_TM_PERFECT, 0};
	static const u8 s_high[SN_TM_ZONES] = {2, 3, 4, 6, 8};
	static const Color s_color[SN_TM_ZONES] = {{.r = 120, .g = 125, .b = 140},
	                                           {.r = 175, .g = 45, .b = 15},
	                                           {.r = 255, .g = 110, .b = 0},
	                                           {.r = 255, .g = 195, .b = 30},
	                                           {.r = 255, .g = 255, .b = 235}};
	const Color black = {0}, white = {.r = 255, .g = 255, .b = 255};
	const float bottom = (float)pen->foot - 7.0f;
	const b32 revving = d->kartState == KS_ENGINE_REVVING;
	const b32 running = d->turbo_MeterRoomLeft > 0;
	const b32 after = !running && (m->pressAge < 14) && !revving;
	const s32 left = running ? d->turbo_MeterRoomLeft : (after ? m->pressLeft : 960);
	const float full = (float)pen->wide;
	const float now = full * (1.0f - (float)left / 960.0f);
	const b32 locked = revving && (d->KartStates.RevEngine.lockoutFlags & REV_ENGINE_LOCKOUT_ALL);
	// With a super turbo pad's fire every turbo but its own makes the kart slower.
	const b32 keep = !revving && (m->fire == SN_FIRE_BLUE) && (d->reserves > 400);

	if (running || after)
	{
		// The needle.
		const float high = 8.0f * m->open;
		SpecialNights_TmBox(pen, now - 1.0f, now + 1.0f, bottom - high, bottom + 1.0f, white, white, 0.0f);
		SpecialNights_TmBox(pen, now - 2.0f, now + 2.0f, bottom - high - 1.0f, bottom + 2.0f, black, black, 0.0f);
	}
	for (s32 i = 0; i < SN_TM_ZONES; i++)
	{
		const float from = full * (1.0f - (float)s_until[i] / 960.0f) + ((i > 0) ? 1.0f : 0.0f);
		const float to = full * (1.0f - (float)s_until[i + 1] / 960.0f);
		const float high = fmaxf(1.0f, (revving ? ((i > 0) ? 5.0f : 2.0f) : (float)s_high[i]) * (0.4f + 0.6f * m->open));
		const float top = bottom - high;
		Color c = revving ? ((i > 0) ? s_color[2] : s_color[0]) : s_color[i];
		float dim = 0.3f;
		if (keep && (i > 0))
		{
			c = SpecialNights_TmColor(40.0f, 70.0f, 130.0f);
		}
		if (locked || (after && (m->press == SN_PRESS_MISSED)))
		{
			c = SpecialNights_TmColor(110.0f, 30.0f, 30.0f);
		}
		else if ((i > 0) && (left <= SN_TM_WORKS) && running)
		{
			// Now a turbo works.
			dim = 0.55f;
		}
		if ((i == SN_TM_ZONES - 1) && running && !keep && !revving && ((pen->time & 1) != 0) && (left < SN_TM_WORKS))
		{
			dim = 1.0f;
		}
		const Color low = SpecialNights_TmMix(black, c, dim);
		const b32 hit = (m->pressAge < 6) && (m->press >= SN_PRESS_WEAK) && (m->press <= SN_PRESS_PERFECT) && (m->pressLeft <= s_until[i]) &&
		                (m->pressLeft > s_until[i + 1]);
		const Color lit = c;
		const float until = fmaxf(from, fminf(now, to));
		if (hit)
		{
			// Where the press landed jumps up.
			const float up = (m->pressAge < 3) ? 3.0f : 1.0f;
			SpecialNights_TmBox(pen, from, to, top - up, bottom, white, white, 0.1f);
			SpecialNights_TmBox(pen, from - 1.0f, to + 1.0f, top - up - 1.0f, bottom + 1.0f, black, black, 0.0f);
			continue;
		}
		if ((running || after) && (until > from))
		{
			SpecialNights_TmBox(pen, from, until, top, bottom, lit, lit, 0.35f);
		}
		if (until < to)
		{
			SpecialNights_TmBox(pen, until, to, top, bottom, low, low, 0.35f);
		}
		SpecialNights_TmBox(pen, from - 1.0f, to + 1.0f, top - 1.0f, bottom + 1.0f, black, black, 0.0f);
	}
	if ((m->pressAge < 14) && (m->press >= SN_PRESS_GOOD) && (m->press <= SN_PRESS_PERFECT))
	{
		const b32 best = m->press == SN_PRESS_PERFECT;
		const float fade = 1.0f - (float)m->pressAge / 14.0f;
		SpecialNights_TmGlow(pen, full * (1.0f - (float)m->pressLeft / 960.0f), bottom - 4.0f, best ? 40.0f : 22.0f, best ? 20.0f : 11.0f,
		                     SpecialNights_TmColor(255.0f * fade, 170.0f * fade, 50.0f * fade));
	}
}

// Three tries in a slide, or how strong the start is going to be.
internal void SpecialNights_DrawTries(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m, const struct Driver *d)
{
	static const Color s_try[] = {{.r = 60, .g = 60, .b = 66},   {.r = 95, .g = 95, .b = 110},   {.r = 175, .g = 60, .b = 20}, {.r = 255, .g = 130, .b = 10},
	                              {.r = 255, .g = 205, .b = 40}, {.r = 255, .g = 255, .b = 235}, {.r = 110, .g = 25, .b = 25}};
	const Color black = {0};
	const float y = (float)pen->foot - 2.0f;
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

internal void SpecialNights_DrawFire(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	const Color black = {0}, white = {.r = 255, .g = 255, .b = 255};
	const float bottom = (float)pen->foot - 18.0f;
	const float second = (float)pen->wide / (float)SN_TM_SECONDS;
	const float high = 2.0f + 4.0f * m->heat;
	const b32 dying = (m->reserves < 960) && !m->onPad;
	const enum SpecialNightsFire fire = (dying && ((pen->time & 2) != 0)) ? SN_FIRE_NONE : m->fire;
	const s32 layers = (m->shown > (float)SN_TM_SECONDS) ? 2 : 1;
	const float length = fminf(m->shown, (float)SN_TM_SECONDS) * second;
	const float over = fmaxf(0.0f, fminf(m->shown - (float)SN_TM_SECONDS, (float)SN_TM_SECONDS)) * second;

	if (m->fire == SN_FIRE_NONE)
	{
		return;
	}
	// Tongues of fire: the end that burns has the tallest.
	const float tall = (3.0f + 6.0f * m->heat) * (1.0f + 0.03f * (float)((m->turbos < 12) ? m->turbos : 12)) * ((m->gainAge < 6) ? 1.35f : 1.0f);
	const s32 tongues = (s32)(length / 3.0f) + 1;
	for (s32 i = 0; i < tongues; i++)
	{
		const float x = fminf(length, 1.5f + 3.0f * (float)i);
		const float part = (length > 0.0f) ? (x / length) : 1.0f;
		const float h = tall * (0.35f + 0.65f * part) * (0.45f + 0.55f * SpecialNights_TmNoise((u32)i, pen->time >> 1));
		const float sway = 3.0f * (SpecialNights_TmNoise((u32)i + 40u, pen->time >> 1) - 0.5f);
		const float foot = bottom - high + 1.0f;
		const float inner[4][2] = {{x + sway * 0.6f, foot - h * 0.55f}, {x + 1.2f, foot}, {x - 1.2f, foot}, {x, foot}};
		const float outer[4][2] = {{x + sway, foot - h}, {x + 2.6f, foot}, {x - 2.6f, foot}, {x, foot}};
		const Color hot = SpecialNights_FireColor(fire, 0.6f + 0.4f * part), mid = SpecialNights_FireColor(fire, 0.5f * part),
		            tip = SpecialNights_FireColor(fire, 0.0f);
		const Color in4[4] = {mid, hot, hot, hot}, out4[4] = {tip, mid, mid, mid};
		SpecialNights_TmShape(pen, inner, in4, false);
		SpecialNights_TmShape(pen, outer, out4, false);
	}
	for (s32 layer = layers - 1; layer >= 0; layer--)
	{
		const float end = (layer == 1) ? over : length;
		for (s32 i = 0; (float)i * second < end; i++)
		{
			const float from = (float)i * second + ((i > 0) ? 1.0f : 0.0f);
			const float to = fminf((float)(i + 1) * second, end);
			// What lies over the full bar is the hotter half of the colours.
			const float lift = (layer == 1) ? 0.6f : 0.0f;
			const float reach = (layer == 1) ? 0.4f : ((layers == 2) ? 0.35f : 1.0f);
			const b32 fresh = (m->gainAge < 4) && (to > end - (float)m->gain / 960.0f * second);
			const Color a = fresh ? white : SpecialNights_FireColor(fire, lift + reach * from / fmaxf(end, 1.0f));
			const Color b = fresh ? white : SpecialNights_FireColor(fire, lift + reach * to / fmaxf(end, 1.0f));
			if (to > from)
			{
				SpecialNights_TmBox(pen, from, to, bottom - high, bottom, a, b, 0.25f);
			}
		}
	}
	SpecialNights_TmBox(pen, -1.0f, length + 1.0f, bottom - high - 1.0f, bottom + 1.0f, black, black, 0.0f);
	SpecialNights_TmBox(pen, -1.0f, (float)pen->wide + 1.0f, bottom - 2.0f, bottom + 1.0f, black, black, 0.0f);
	if (m->fire >= SN_FIRE_HOLY)
	{
		const float beat = 0.32f + 0.1f * SpecialNights_TmNoise(9, pen->time >> 1);
		const Color c = SpecialNights_FireColor(m->fire, 0.35f);
		SpecialNights_TmGlow(pen, length * 0.6f, bottom - high, 18.0f + length * 0.5f, 16.0f, SpecialNights_TmMix(black, c, beat));
	}
}

internal void SpecialNights_DrawFireNumbers(const struct SpecialNightsTmPen *pen, const struct SpecialNightsTurboMeter *m)
{
	static const s16 s_look[] = {SILVER, ORANGE, PAPU_YELLOW, BLUE};
	const b32 dying = (m->reserves < 960) && !m->onPad;
	const struct SpecialNightsJuice pop = SpecialNights_JuiceAt(SN_JUICE_FALL + m->gainAge, 0.6f);
	char text[16];
	s32 along = 0;
	if (m->fire == SN_FIRE_NONE)
	{
		return;
	}
	// The seconds are under the bars, next to the tries.
	const s32 look = (dying && ((pen->time & 2) != 0)) ? RED : s_look[m->fire];
	sprintf(text, "%d.%d", (int)(m->reserves / 960), (int)((m->reserves % 960) / 96));
	SpecialNights_TmText(pen, text, 0.0f, pen->foot, SN_TM_TEXT, look, &pop);

	// Over the fire: how many turbos in a row, and what the last one brought.
	if (m->word != NULL)
	{
		return;
	}
	if (m->turbos > 1)
	{
		sprintf(text, "x%d", (int)m->turbos);
		SpecialNights_TmText(pen, text, 0.0f, pen->foot - 28, SN_TM_TEXT, look, &pop);
		along = SpecialNights_JuiceWidth(text, FONT_SMALL, SN_TM_TEXT) + 4;
	}
	if ((m->gainAge < 32) && (m->gain >= 96))
	{
		struct SpecialNightsJuice still = {1.0f, 1.0f, 0.0f, false};
		still.flash = m->gainAge < 3;
		sprintf(text, "+%d.%d", (int)(m->gain / 960), (int)((m->gain % 960) / 96));
		SpecialNights_TmText(pen, text, (float)along, pen->foot - 28, SN_TM_TEXT, PAPU_YELLOW, &still);
	}
}

// posX: the right end of the original meter. posY: its foot.
void SpecialNights_DrawTurboMeter(s32 posX, s32 posY, const struct Driver *d)
{
	struct GameTracker *gGT = GAME_TRACKER;
	struct SpecialNightsTurboMeter *m = &s_snTurboMeter[d->driverID & 3];
	const b32 paused = (gGT->gameMode1 & PAUSE_ALL) != 0;
	struct SpecialNightsTmPen pen = {0};

	if ((m->driver != d) || (gGT->timer - m->seen > 2))
	{
		SpecialNights_MeterForget(m, d);
	}
	else if (!paused && (gGT->timer != m->seen))
	{
		SpecialNights_MeterWatch(m, d, gGT);
	}
	m->seen = gGT->timer;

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
		SpecialNights_TmText(&pen, m->word, -4.0f, posY - 28, fminf(room, 0.8f), m->wordLook, &j);
	}
	// What is drawn first is in front: the seconds stay readable through the sparks.
	SpecialNights_DrawFireNumbers(&pen, m);
	if ((m->press >= SN_PRESS_GOOD) && (m->press <= SN_PRESS_PERFECT))
	{
		const b32 best = m->press == SN_PRESS_PERFECT;
		SpecialNights_TmSparks(&pen, (float)pen.wide * (1.0f - (float)m->pressLeft / 960.0f), (float)posY - 11.0f, m->pressAge,
		                       best ? 12 : ((m->press == SN_PRESS_GREAT) ? 8 : 5), best ? 15.0f : 9.0f,
		                       SpecialNights_FireColor(SN_FIRE_HOLY, best ? 0.9f : 0.4f));
	}
	SpecialNights_DrawTries(&pen, m, d);
	SpecialNights_DrawPressBar(&pen, m, d);
	SpecialNights_DrawFire(&pen, m);
}

#endif
