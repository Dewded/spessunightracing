#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <stdlib.h>
#include <platform/native_gpu.h>
#include <platform/native_jobs.h>

// Slop Cup art: every texture is painted here, at load, in the way the disc's
// own are made: small palettes and brush work, with the shading left to the
// corner colours.

#if defined(CTR_NATIVE)

#define SLOP_ART_MAX_SIZE 256
#define SLOP_ART_MIPS     3
#define SLOP_ART_COLORS   64 // smooth, but still clearly paint
#define SLOP_ART_WINDOWS  2048

struct SlopArtTexture
{
	s16 size[2];
	// Where each size version is, in texels of its texture page.
	u16 page[SLOP_ART_MIPS];
	u8 u[SLOP_ART_MIPS];
	u8 v[SLOP_ART_MIPS];
	u16 clut;
	s8 semiTransparent;
};

struct SlopArtWindow
{
	u32 key;
	struct IconGroup4 *icons;
};

struct SlopArtAnimHeader
{
	struct AnimTex anim;
	struct IconGroup4 *frames[16];
};

// One picture of a moving texture in blue. The game only takes textures that lie in the
// level's own memory, so these do too.
#define SLOP_ART_PIECES 16

struct SlopArtBlue
{
	struct IconGroup4 icons;
	// What it is made of right in front of the camera, if there is more to see there.
	struct TextureLayout piece[SLOP_ART_PIECES];
	b32 pieces;
};

struct SlopArtRoom
{
	s16 page, x, y, w, h;
};

// A window on a picture that flows.
struct SlopArtFlow
{
	struct IconGroup4 *icons;
	u8 texture, nu, nv, tu, tv;
};

#define SLOP_ART_FLOWS            48
#define SLOP_ART_ROOMS            384
#define SLOP_ART_MAX_ANIM_WINDOWS 48
#define SLOP_ART_MAX_GUESTS       40
#define SLOP_ART_BLUE_FRAMES      512
#define SLOP_ART_GUEST_BYTES      (SLOP_ART_MAX_GUESTS * (12 + 4 * 32))

global_variable struct
{
	struct SlopArtTexture textures[SLOP_TEX_COUNT];
	struct SlopArtWindow windows[SLOP_ART_WINDOWS];
	s32 windowCount;

	// AnimTex list the level's texture animation walks: records back to back,
	// ended by a word pointing at the first.
	u8 *animList;
	u32 animBytes;
	u32 animKeys[SLOP_ART_MAX_ANIM_WINDOWS];
	struct AnimTex *animPtrs[SLOP_ART_MAX_ANIM_WINDOWS];
	s32 animCount;
	// Moving textures of the level underneath, behind ours in the same list.
	u32 guestBytes;
	const struct AnimTex *guests[SLOP_ART_MAX_GUESTS];
	struct AnimTex *guestPtrs[SLOP_ART_MAX_GUESTS];
	s32 guestCount;
	struct SlopArtBlue *blue; // the same in another colour, or NULL on a track without it
	s32 blueCount;

	struct SlopArtFlow flow[SLOP_ART_FLOWS];
	s32 flowCount;
	struct TextureLayout shine, drops[SLOP_DROP_TILES];

	// Free rectangles of the bank, in texels of their page.
	struct SlopArtRoom room[SLOP_ART_ROOMS];
	s32 roomCount;
	s32 clutCount;

	b32 painted;
} s_slopArt;

// Pictures are painted larger than they end up and filtered down, so edges come
// out blended: the only steps left are the texels themselves.
#define SLOP_FINE 2

struct SlopPicture
{
	s32 w, h;           // in texels
	b32 clampU, clampV; // does not repeat that way
	float (*px)[4];     // as painted
	float (*small)[4];  // filtered down to texels

	// Ready for the bank: three sizes in palette entries.
	u16 clut[SLOP_ART_COLORS];
	u8 *index[SLOP_ART_MIPS];
};

// Each thread paints on its own.
#if defined(_MSC_VER)
global_variable __declspec(thread) struct SlopPicture *s_slopPicture;
#else
global_variable _Thread_local struct SlopPicture *s_slopPicture;
#endif

// ---------------------------------------------------------------- brushes

internal float Slop_Clamp(float v, float lo, float hi)
{
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

internal float Slop_Lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}

internal float Slop_Smooth(float t)
{
	t = Slop_Clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

internal float Slop_Step(float from, float to, float v)
{
	return Slop_Smooth((v - from) / (to - from));
}

internal float Slop_Hash(s32 x, s32 y, s32 seed)
{
	u32 h = (u32)x * 374761393u + (u32)y * 668265263u + (u32)seed * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	h ^= h >> 16;
	return (float)(h & 0xffffu) / 65535.0f;
}

internal s32 Slop_Mod(s32 v, s32 m)
{
	if ((u32)v < (u32)m)
	{
		return v;
	}
	v %= m;
	return (v < 0) ? v + m : v;
}

// Smooth noise that repeats every (px, py) cells.
internal float Slop_Noise(float x, float y, s32 px, s32 py, s32 seed)
{
	// Called tens of millions of times while painting: no library calls here.
	const s32 cx = (s32)x, cy = (s32)y;
	const s32 ix = cx - ((x < (float)cx) ? 1 : 0), iy = cy - ((y < (float)cy) ? 1 : 0);
	const float rx = x - (float)ix, ry = y - (float)iy;
	const float fx = rx * rx * (3.0f - 2.0f * rx), fy = ry * ry * (3.0f - 2.0f * ry);
	const s32 x0 = Slop_Mod(ix, px), x1 = (x0 + 1 == px) ? 0 : x0 + 1;
	const s32 y0 = Slop_Mod(iy, py), y1 = (y0 + 1 == py) ? 0 : y0 + 1;
	const float a = Slop_Lerp(Slop_Hash(x0, y0, seed), Slop_Hash(x1, y0, seed), fx);
	const float b = Slop_Lerp(Slop_Hash(x0, y1, seed), Slop_Hash(x1, y1, seed), fx);
	return Slop_Lerp(a, b, fy);
}

// Layered noise over a whole texture: nx by ny cells at the coarsest.
internal float Slop_Cloud(float u, float v, s32 nx, s32 ny, s32 octaves, s32 seed)
{
	float sum = 0.0f, amount = 0.5f, total = 0.0f;
	for (s32 i = 0; i < octaves; i++)
	{
		sum += amount * Slop_Noise(u * (float)nx, v * (float)ny, nx, ny, seed + i * 17);
		total += amount;
		amount *= 0.55f;
		nx *= 2;
		ny *= 2;
	}
	return sum / total;
}

internal struct SlopRgb Slop_Rgb(float r, float g, float b)
{
	const struct SlopRgb c = {r, g, b};
	return c;
}

internal struct SlopRgb Slop_Mix(struct SlopRgb a, struct SlopRgb b, float t)
{
	t = Slop_Clamp(t, 0.0f, 1.0f);
	return Slop_Rgb(Slop_Lerp(a.r, b.r, t), Slop_Lerp(a.g, b.g, t), Slop_Lerp(a.b, b.b, t));
}

internal struct SlopRgb Slop_Scale(struct SlopRgb a, float s)
{
	return Slop_Rgb(a.r * s, a.g * s, a.b * s);
}

// Brush colours, dark to light, as a painter would mix them (cool darks, warm lights).
internal struct SlopRgb Slop_Ramp(const struct SlopRgb *ramp, s32 count, float t)
{
	t = Slop_Clamp(t, 0.0f, 0.9999f) * (float)(count - 1);
	const s32 i = (s32)t;
	return Slop_Mix(ramp[i], ramp[i + 1], t - (float)i);
}

internal void Slop_Canvas(s32 w, s32 h)
{
	struct SlopPicture *p = s_slopPicture;
	p->w = w;
	p->h = h;
	memset(p->px, 0, sizeof(float[4]) * (size_t)(w * h * SLOP_FINE * SLOP_FINE));
}

// ix and iy count the fine pixels.
internal void Slop_Put(s32 ix, s32 iy, struct SlopRgb c)
{
	float *p = s_slopPicture->px[iy * s_slopPicture->w * SLOP_FINE + ix];
	p[0] = Slop_Clamp(c.r, 0.0f, 1.0f);
	p[1] = Slop_Clamp(c.g, 0.0f, 1.0f);
	p[2] = Slop_Clamp(c.b, 0.0f, 1.0f);
	p[3] = 1.0f;
}

// Lay paint over what is there.
internal void Slop_Over(s32 ix, s32 iy, struct SlopRgb c, float amount)
{
	const float *p = s_slopPicture->px[iy * s_slopPicture->w * SLOP_FINE + ix];
	Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(p[0], p[1], p[2]), c, amount));
}

#define SLOP_EVERYWHERE                                       \
	for (s32 iy = 0; iy < s_slopPicture->h * SLOP_FINE; iy++) \
		for (s32 ix = 0; ix < s_slopPicture->w * SLOP_FINE; ix++)
#define SLOP_PAINT(width, height)   \
	Slop_Canvas((width), (height)); \
	SLOP_EVERYWHERE
// x and y in texels, u and v across the whole picture.
#define SLOP_UV                                            \
	const float x = ((float)ix + 0.5f) / (float)SLOP_FINE; \
	const float y = ((float)iy + 0.5f) / (float)SLOP_FINE; \
	const float u = x / (float)s_slopPicture->w;           \
	const float v = y / (float)s_slopPicture->h;           \
	(void)u;                                               \
	(void)v

// ---------------------------------------------------------------- letters

global_variable const u8 s_slopFont[][5] = {
    {0x7e, 0x11, 0x11, 0x11, 0x7e}, {0x7f, 0x49, 0x49, 0x49, 0x36}, {0x3e, 0x41, 0x41, 0x41, 0x22}, {0x7f, 0x41, 0x41, 0x22, 0x1c},
    {0x7f, 0x49, 0x49, 0x49, 0x41}, {0x7f, 0x09, 0x09, 0x09, 0x01}, {0x3e, 0x41, 0x49, 0x49, 0x7a}, {0x7f, 0x08, 0x08, 0x08, 0x7f},
    {0x00, 0x41, 0x7f, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3f, 0x01}, {0x7f, 0x08, 0x14, 0x22, 0x41}, {0x7f, 0x40, 0x40, 0x40, 0x40},
    {0x7f, 0x02, 0x0c, 0x02, 0x7f}, {0x7f, 0x04, 0x08, 0x10, 0x7f}, {0x3e, 0x41, 0x41, 0x41, 0x3e}, {0x7f, 0x09, 0x09, 0x09, 0x06},
    {0x3e, 0x41, 0x51, 0x21, 0x5e}, {0x7f, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7f, 0x01, 0x01},
    {0x3f, 0x40, 0x40, 0x40, 0x3f}, {0x1f, 0x20, 0x40, 0x20, 0x1f}, {0x3f, 0x40, 0x38, 0x40, 0x3f}, {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x3e, 0x51, 0x49, 0x45, 0x3e}, {0x00, 0x42, 0x7f, 0x40, 0x00},
    {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4b, 0x31}, {0x18, 0x14, 0x12, 0x7f, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3c, 0x4a, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1e},
    {0x00, 0x00, 0x5f, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
};

internal const u8 *Slop_Glyph(char c)
{
	local_persist const u8 ask[5] = {0x02, 0x01, 0x51, 0x09, 0x06}, quote[5] = {0x00, 0x00, 0x07, 0x03, 0x00}, dash[5] = {0x00, 0x08, 0x08, 0x08, 0x00};
	// Two more letters, in the places of the old seven bit ones.
	local_persist const u8 dotsA[5] = {0x78, 0x15, 0x14, 0x15, 0x78}, dotsO[5] = {0x38, 0x45, 0x44, 0x45, 0x38};
	switch (c)
	{
	case '{':
		return dotsA;
	case '|':
		return dotsO;
	case '-':
		return dash;
	case '\'':
		return quote;
	default:
		break;
	}
	if (c == '?')
	{
		return ask;
	}
	if ((c >= 'A') && (c <= 'Z'))
	{
		return s_slopFont[c - 'A'];
	}
	if ((c >= '0') && (c <= '9'))
	{
		return s_slopFont[26 + c - '0'];
	}
	return (c == '!') ? s_slopFont[36] : ((c == '/') ? s_slopFont[37] : NULL);
}

internal b32 Slop_GlyphCell(const u8 *glyph, s32 col, s32 row)
{
	return (col >= 0) && (col < 5) && (row >= 0) && (row < 7) && ((glyph[col] & (1 << row)) != 0);
}

// How much of the letter covers a point (in glyph cells): brush strokes from
// each lit cell to its lit neighbours.
internal float Slop_GlyphInk(const u8 *glyph, float gx, float gy)
{
	local_persist const s8 step[5][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {-1, 1}};
	float best = 0.0f;
	for (s32 col = (s32)floorf(gx) - 2; col <= (s32)floorf(gx) + 2; col++)
	{
		for (s32 row = (s32)floorf(gy) - 2; row <= (s32)floorf(gy) + 2; row++)
		{
			for (s32 k = 0; (k < 5) && Slop_GlyphCell(glyph, col, row); k++)
			{
				const s32 sx = step[k][0], sy = step[k][1];
				if (!Slop_GlyphCell(glyph, col + sx, row + sy) || ((k >= 3) && (Slop_GlyphCell(glyph, col + sx, row) || Slop_GlyphCell(glyph, col, row + sy))))
				{
					continue;
				}
				float dx = gx - ((float)col + 0.5f), dy = gy - ((float)row + 0.5f);
				const float along = (k > 0) ? Slop_Clamp((dx * (float)sx + dy * (float)sy) / (float)(sx * sx + sy * sy), 0.0f, 1.0f) : 0.0f;
				dx -= along * (float)sx;
				dy -= along * (float)sy;
				best = SLOP_MAX(best, 1.0f - sqrtf(dx * dx + dy * dy) / 1.05f);
			}
		}
	}
	return best;
}

// Hand-painted sign lettering: fat letters, each a little crooked, dark outline.
internal void Slop_Letters(const char *text, float x, float y, float w, float h, struct SlopRgb top, struct SlopRgb bottom, struct SlopRgb outline)
{
	const s32 count = (s32)strlen(text);
	const float cell = w / (float)count;
	const s32 x0 = SLOP_MAX((s32)x - 2, 0) * SLOP_FINE, x1 = SLOP_MIN((s32)(x + w) + 3, s_slopPicture->w) * SLOP_FINE;
	const s32 y0 = SLOP_MAX((s32)y - 2, 0) * SLOP_FINE, y1 = SLOP_MIN((s32)(y + h) + 3, s_slopPicture->h) * SLOP_FINE;
	for (s32 iy = y0; iy < y1; iy++)
	{
		for (s32 ix = x0; ix < x1; ix++)
		{
			const float px = ((float)ix + 0.5f) / (float)SLOP_FINE, py = ((float)iy + 0.5f) / (float)SLOP_FINE;
			const s32 i = (s32)Slop_Clamp((px - x) / cell, 0.0f, (float)(count - 1));
			const u8 *glyph = Slop_Glyph(text[i]);
			if (glyph == NULL)
			{
				continue;
			}
			const float tilt = (Slop_Hash(i, 3, count) - 0.5f) * 0.35f;
			const float lift = (Slop_Hash(i, 5, count) - 0.5f) * h * 0.16f;
			const float dx = px - (x + ((float)i + 0.5f) * cell);
			const float dy = py - (y + h * 0.5f + lift);
			const float gx = (dx + dy * tilt) / (cell * 0.88f) * 5.0f + 2.5f;
			const float gy = (dy - dx * tilt) / h * 7.0f + 3.5f;
			const float ink = Slop_GlyphInk(glyph, gx, gy);
			if (ink > 0.42f)
			{
				Slop_Put(ix, iy, Slop_Mix(top, bottom, gy / 7.0f));
			}
			else if (ink > 0.08f)
			{
				Slop_Over(ix, iy, outline, 0.92f);
			}
		}
	}
}

// ---------------------------------------------------------------- pictures

internal struct SlopRgb Slop_DirtColor(float u, float v)
{
	local_persist const struct SlopRgb ramp[] = {
	    {0.34f, 0.21f, 0.15f}, {0.52f, 0.34f, 0.20f}, {0.68f, 0.48f, 0.27f}, {0.80f, 0.61f, 0.36f}, {0.90f, 0.75f, 0.48f}};
	const float broad = Slop_Cloud(u, v, 3, 2, 3, 11);
	const float streak = Slop_Cloud(u, v, 20, 2, 2, 37);
	const float grain = Slop_Cloud(u, v, 26, 18, 2, 23);
	return Slop_Ramp(ramp, 5, 0.22f + broad * 0.50f + (streak - 0.5f) * 0.42f + (grain - 0.5f) * 0.24f);
}

// How far inside a picture: 0 at its border, where all variants must agree.
internal float Slop_Inside(float u, float v, float reach)
{
	const float d = SLOP_MIN(SLOP_MIN(u, 1.0f - u), SLOP_MIN(v, 1.0f - v));
	return Slop_Step(0.0f, reach, d);
}

// Pictures that lie side by side share what happens along their borders: cells
// there take the common seed, the ones further in the picture's own.
internal s32 Slop_CellSeed(s32 cx, s32 cy, s32 cells, s32 common, s32 own)
{
	return ((cx == 0) || (cy == 0) || (cx == cells - 1) || (cy == cells - 1)) ? common : own;
}

// Stones at random spots, some of them across the border into the next picture:
// how much of one covers the point, and how lit that side is.
internal float Slop_Pebble(float u, float v, s32 cells, float chance, s32 common, s32 own, float *lit)
{
	const float x = u * (float)cells, y = v * (float)cells;
	const s32 ix = (s32)floorf(x), iy = (s32)floorf(y);
	for (s32 j = -1; j <= 1; j++)
	{
		for (s32 i = -1; i <= 1; i++)
		{
			const s32 cx = Slop_Mod(ix + i, cells), cy = Slop_Mod(iy + j, cells);
			const s32 seed = Slop_CellSeed(cx, cy, cells, common, own);
			if (Slop_Hash(cx, cy, seed) > chance)
			{
				continue;
			}
			const float r = 0.05f + 0.15f * Slop_Hash(cx, cy, seed + 1) * Slop_Hash(cx, cy, seed + 4);
			const float dx = x - ((float)(ix + i) + Slop_Hash(cx, cy, seed + 2));
			const float dy = (y - ((float)(iy + j) + Slop_Hash(cx, cy, seed + 3))) * 1.25f;
			if ((fabsf(dx) > r * 1.6f) || (fabsf(dy) > r * 1.6f))
			{
				continue;
			}
			// Knobbly, not round.
			const float d =
			    sqrtf(dx * dx + dy * dy + 0.7f * dx * dy * (Slop_Hash(cx, cy, seed + 5) - 0.5f)) / r + 0.14f * sinf(atan2f(dy, dx) * 3.0f + (float)cx);
			if (d < 1.15f)
			{
				*lit = 0.5f - (dx + dy) / (2.4f * r);
				return Slop_Step(1.15f, 0.85f, d);
			}
		}
	}
	return 0.0f;
}

// Lines between the plates of dried mud.
internal float Slop_Cracks(float u, float v, s32 cells, s32 common, s32 own)
{
	const float x = u * (float)cells, y = v * (float)cells;
	const s32 ix = (s32)floorf(x), iy = (s32)floorf(y);
	float one = 9.0f, two = 9.0f;
	for (s32 j = -1; j <= 1; j++)
	{
		for (s32 i = -1; i <= 1; i++)
		{
			const s32 cx = Slop_Mod(ix + i, cells), cy = Slop_Mod(iy + j, cells);
			const s32 seed = Slop_CellSeed(cx, cy, cells, common, own);
			const float dx = (float)(ix + i) + Slop_Hash(cx, cy, seed) - x, dy = (float)(iy + j) + Slop_Hash(cx, cy, seed + 1) - y;
			const float d = sqrtf(dx * dx + dy * dy);
			two = (d < one) ? one : SLOP_MIN(two, d);
			one = SLOP_MIN(one, d);
		}
	}
	return Slop_Step(0.10f, 0.02f, two - one);
}

// Half the road's width and as much of its length: packed dirt with streaks in
// the driving direction, dark swathes churned up by tyres, and stones.
internal void Slop_PaintRoad(s32 variant)
{
	local_persist const float bends[] = {0.10f, -0.13f, 0.05f, -0.05f};
	const float wander = bends[variant];
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float in = Slop_Inside(u, v, 0.20f);
		const s32 seed = 1000 + variant * 40;
		struct SlopRgb c = Slop_DirtColor(u, v);
		// Tone of its own towards the middle.
		c = Slop_Scale(c, 1.0f + in * (Slop_Cloud(u, v, 2, 2, 2, seed) - 0.5f) * 0.34f);

		// The churned swathe: red earth, ragged along its sides.
		const float sway = sinf(v * 3.1416f);
		const float middle = 0.40f + wander * sway * sway;
		const float ragged = (Slop_Cloud(u, v, 9, 5, 3, 1200) - 0.5f) * 0.20f;
		const float half = 0.200f + in * 0.05f * (float)((variant == 3) ? -2 : (variant - 1));
		const float across = fabsf(u - middle) + ragged;
		const float swathe = Slop_Step(half + 0.05f, half - 0.05f, across);
		const struct SlopRgb earth = Slop_Mix(Slop_Rgb(0.33f, 0.17f, 0.12f), Slop_Rgb(0.56f, 0.32f, 0.20f), Slop_Cloud(u, v, 16, 3, 2, 1210));
		c = Slop_Mix(c, earth, swathe * 0.86f);
		c = Slop_Scale(c, 1.0f + 0.22f * Slop_Step(0.05f, 0.0f, fabsf(across - half - 0.03f)));

		// Tread marks pressed into it.
		for (s32 k = 0; k < 3; k++)
		{
			const float at = middle + ((float)k - 1.0f) * 0.135f + 0.02f * sinf(v * 6.2832f + (float)k);
			const float off = (u - at) / 0.046f;
			if (fabsf(off) < 1.0f)
			{
				const float bar = fmodf(v * 24.0f + fabsf(off) * 0.9f * ((k == 1) ? -1.0f : 1.0f) + 2.0f, 1.0f);
				const float press = Slop_Step(1.0f, 0.72f, fabsf(off)) * (0.45f + 0.55f * Slop_Step(0.35f, 0.65f, Slop_Cloud(u, v, 3, 3, 2, 1220 + k)));
				c = Slop_Mix(c, (bar < 0.45f) ? Slop_Rgb(0.20f, 0.10f, 0.09f) : Slop_Rgb(0.62f, 0.38f, 0.24f), press * 0.62f);
			}
		}

		// Dried plates and stones, each picture its own.
		const float dry = Slop_Step(0.54f, 0.70f, Slop_Cloud(u, v, 3, 3, 2, seed + 3)) * Slop_Inside(u, v, 0.07f) * (1.0f - swathe * 0.7f);
		c = Slop_Scale(c, 1.0f - 0.42f * dry * Slop_Cracks(u, v, 9, 1234, seed + 5));
		float lit = 0.0f;
		const float stone = Slop_Pebble(u, v, 11, 0.52f, 1240, seed + 9, &lit);
		c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.30f, 0.20f, 0.16f), Slop_Rgb(0.90f, 0.72f, 0.48f), lit), stone * 0.85f);
		Slop_Put(ix, iy, c);
	}
}

internal struct SlopRgb Slop_StrataColor(float u, float v)
{
	// Sandstone in uneven bands, purple in the cracks.
	local_persist const struct SlopRgb ramp[] = {
	    {0.24f, 0.13f, 0.18f}, {0.45f, 0.25f, 0.20f}, {0.64f, 0.38f, 0.24f}, {0.79f, 0.55f, 0.34f}, {0.90f, 0.72f, 0.50f}};
	const float bend = (Slop_Cloud(u, v, 5, 2, 3, 51) - 0.5f) * 0.20f;
	const float y = v + bend;
	const float bands = Slop_Noise(u * 2.0f, y * 9.0f, 2, 9, 61);
	const float fine = Slop_Noise(u * 9.0f, y * 26.0f, 9, 26, 67);
	const float crack = Slop_Step(0.30f, 0.14f, Slop_Noise(u * 6.0f, y * 7.0f, 6, 7, 71));
	const float blot = Slop_Cloud(u, v, 14, 6, 3, 73);
	return Slop_Ramp(ramp, 5, 0.10f + bands * 0.55f + (fine - 0.5f) * 0.32f + blot * 0.36f - crack * 0.38f);
}

internal struct SlopRgb Slop_GrassColor(float u, float v, s32 seed)
{
	local_persist const struct SlopRgb ramp[] = {
	    {0.10f, 0.20f, 0.10f}, {0.20f, 0.34f, 0.10f}, {0.36f, 0.50f, 0.12f}, {0.54f, 0.66f, 0.16f}, {0.74f, 0.80f, 0.28f}};
	const float broad = Slop_Cloud(u, v, 3, 3, 2, seed);
	const float blades = Slop_Cloud(u + v * 0.25f, v, 26, 8, 2, seed + 5);
	return Slop_Ramp(ramp, 5, 0.05f + broad * 0.55f + (blades - 0.5f) * 0.62f + 0.22f);
}

internal struct SlopRgb Slop_FloorColor(float u, float v)
{
	// Oily factory floor: blue-grey concrete.
	local_persist const struct SlopRgb ramp[] = {
	    {0.20f, 0.18f, 0.24f}, {0.32f, 0.30f, 0.36f}, {0.45f, 0.43f, 0.46f}, {0.58f, 0.55f, 0.54f}, {0.70f, 0.66f, 0.60f}};
	const float broad = Slop_Cloud(u, v, 3, 3, 3, 101);
	const float grain = Slop_Cloud(u, v, 40, 30, 2, 107);
	const float streak = Slop_Cloud(u, v, 22, 2, 2, 109);
	return Slop_Ramp(ramp, 5, 0.18f + broad * 0.55f + (grain - 0.5f) * 0.20f + (streak - 0.5f) * 0.30f);
}

internal void Slop_PaintFloor(s32 variant)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const s32 seed = 1400 + variant * 30;
		const float in = Slop_Inside(u, v, 0.18f);
		struct SlopRgb c = Slop_FloorColor(u, v);
		c = Slop_Scale(c, 1.0f + in * (Slop_Cloud(u, v, 2, 2, 2, seed) - 0.5f) * 0.30f);
		// Slabs poured whenever somebody felt like it.
		const float seam = (variant == 0) ? 0.62f : 0.31f;
		const float bend = 0.004f * sinf(v * 25.0f);
		float joint = Slop_Step(0.010f, 0.003f, SLOP_MIN(v, 1.0f - v));
		joint = SLOP_MAX(joint, Slop_Step(0.009f, 0.003f, fabsf(v - seam - bend)) * ((variant == 0) ? 1.0f : Slop_Step(0.52f, 0.50f, u)));
		joint = SLOP_MAX(joint, Slop_Step(0.008f, 0.003f, fabsf(u - 0.52f)) * ((variant == 0) ? Slop_Step(0.60f, 0.62f, v) : 1.0f - Slop_Step(0.98f, 1.0f, v)));
		// Oil, rust and what is left of a painted line.
		const float oil = Slop_Step(0.60f, 0.72f, Slop_Cloud(u, v, 4, 4, 3, seed + 3)) * in;
		c = Slop_Mix(c, Slop_Rgb(0.13f, 0.10f, 0.17f), oil * 0.72f);
		const float rust = Slop_Step(0.58f, 0.80f, Slop_Cloud(u, v, 5, 4, 3, seed + 7)) * in;
		c = Slop_Mix(c, Slop_Rgb(0.55f, 0.30f, 0.15f), rust * 0.70f);
		const float line = Slop_Step(0.022f, 0.016f, fabsf(u - 0.13f)) * Slop_Step(0.40f, 0.56f, Slop_Cloud(u, v, 14, 14, 3, 1460));
		c = Slop_Mix(c, Slop_Rgb(0.88f, 0.66f, 0.16f), line * 0.8f);
		// Rubber left by karts.
		for (s32 k = 0; k < 2; k++)
		{
			const float at = 0.36f + 0.20f * (float)k + 0.03f * sinf(v * 6.2832f + (float)variant * in);
			c = Slop_Scale(c, 1.0f - 0.34f * Slop_Step(0.040f, 0.016f, fabsf(u - at)) * (0.4f + 0.8f * Slop_Cloud(u, v, 30, 4, 2, 1470 + k)));
		}
		c = Slop_Scale(c, 1.0f - 0.58f * joint);
		Slop_Put(ix, iy, c);
	}
}

internal struct SlopRgb Slop_RockColor(float u, float v)
{
	// Cave rock: long blue-violet brush strokes, teal where it catches light.
	local_persist const struct SlopRgb ramp[] = {
	    {0.08f, 0.07f, 0.17f}, {0.16f, 0.15f, 0.33f}, {0.24f, 0.28f, 0.47f}, {0.32f, 0.45f, 0.58f}, {0.52f, 0.68f, 0.70f}};
	const float swirl = Slop_Cloud(u, v, 2, 2, 2, 131) * 0.5f;
	const float strokes = Slop_Cloud(u + swirl, v + swirl * 0.6f, 6, 18, 3, 137);
	const float broad = Slop_Cloud(u, v, 3, 3, 2, 139);
	return Slop_Ramp(ramp, 5, broad * 0.55f + (strokes - 0.5f) * 1.05f + 0.26f);
}

internal struct SlopRgb Slop_FleshColor(float u, float v)
{
	// Inside Derek: wet pinks, plum in the folds.
	local_persist const struct SlopRgb ramp[] = {
	    {0.31f, 0.09f, 0.20f}, {0.55f, 0.21f, 0.29f}, {0.77f, 0.37f, 0.40f}, {0.90f, 0.56f, 0.52f}, {1.00f, 0.80f, 0.70f}};
	const float broad = Slop_Cloud(u, v, 3, 3, 3, 511);
	const float grain = Slop_Cloud(u, v, 20, 20, 2, 517);
	return Slop_Ramp(ramp, 5, 0.18f + broad * 0.62f + (grain - 0.5f) * 0.22f);
}

// The slop: thick and glowing. It flows towards the top of the picture.
global_variable const struct SlopRgb s_slopGreens[5] = {
    {0.05f, 0.33f, 0.09f}, {0.15f, 0.58f, 0.09f}, {0.35f, 0.82f, 0.12f}, {0.64f, 0.97f, 0.22f}, {0.94f, 1.00f, 0.62f}};

internal float Slop_SlopHeight(float u, float v)
{
	const float a = Slop_Noise(u * 3.0f + 0.35f * sinf(v * 6.2832f), v * 4.0f, 3, 4, 151);
	const float b = Slop_Noise(u * 5.0f + a * 1.5f, v * 6.0f + a, 5, 6, 157);
	const float ridge = 1.0f - fabsf(b * 2.0f - 1.0f);
	return a * 0.6f + ridge * ridge * 0.4f;
}

internal struct SlopRgb Slop_SlopColor(float u, float v, float phase)
{
	v += phase;
	const float high = Slop_SlopHeight(u, v), slope = high - Slop_SlopHeight(u + 0.020f, v + 0.028f);
	struct SlopRgb c = Slop_Ramp(s_slopGreens, 5, 0.20f + high * 0.56f + slope * 1.2f);
	c = Slop_Mix(c, s_slopGreens[4], 0.50f * Slop_Step(0.055f, 0.130f, slope));
	// Bubbles on their way up.
	float lit = 0.0f;
	const float bubble = Slop_Pebble(u, v, 5, 0.34f, 161, 161, &lit);
	return Slop_Mix(c, Slop_Ramp(s_slopGreens, 5, 0.22f + 0.78f * lit), bubble * 0.8f);
}

// Slop that sits on something. in says how far inside its edge this is: from -1,
// where its shadow ends, over 0, the edge, to 1, where it is as thick as it gets.
// top is how much its surface leans towards the light.
internal struct SlopRgb Slop_Dollop(struct SlopRgb under, struct SlopRgb slop, float in, float top)
{
	if (in < 0.0f)
	{
		return Slop_Mix(under, Slop_Rgb(under.r * 0.42f, under.g * 0.46f, under.b * 0.44f), Slop_Step(-1.0f, 0.0f, in));
	}
	// A dark rim, a fat lip that catches the light, and then the rest of it.
	const float lip = Slop_Step(0.10f, 0.34f, in) * Slop_Step(0.95f, 0.45f, in);
	struct SlopRgb c = Slop_Mix(slop, Slop_Ramp(s_slopGreens, 5, 0.55f + 0.9f * top), lip * 0.8f);
	return Slop_Mix(c, Slop_Rgb(0.05f, 0.19f, 0.09f), 0.9f * Slop_Step(0.20f, 0.04f, in));
}

// Slop on Derek's insides, as above: it is the brightest thing in there, and what it sits on
// is green all round it. (His own light is red: it needs less of that itself to look green.)
internal struct SlopRgb Slop_GlowingDollop(struct SlopRgb under, struct SlopRgb slop, float in, float top)
{
	const struct SlopRgb light = {0.30f, 1.00f, 0.16f};
	if (in < 0.0f)
	{
		const float near = Slop_Step(-1.9f, 0.0f, in);
		return Slop_Mix(Slop_Scale(under, 0.86f), Slop_Rgb(0.20f + 0.30f * under.r, 0.72f, 0.10f), 0.66f * near * near);
	}
	const float lip = Slop_Step(0.0f, 0.30f, in) * Slop_Step(0.95f, 0.40f, in);
	struct SlopRgb c = Slop_Mix(Slop_Rgb(slop.r * 0.62f, SLOP_MIN(slop.g * 1.12f, 1.0f), slop.b * 0.90f), light, 0.45f);
	return Slop_Mix(c, Slop_Rgb(0.70f, 1.00f, 0.42f), Slop_Clamp(lip * (0.45f + 0.9f * top), 0.0f, 1.0f));
}

// Where the stream ends on its left, at one of the moments of its going by.
internal void Slop_PaintShore(float phase)
{
	// Half as wide as the picture above and twice as long; carries on from its left side.
	SLOP_PAINT(64, 256)
	{
		SLOP_UV;
		local_persist const float drops[4][3] = {{0.17f, 0.13f, 0.065f}, {0.24f, 0.46f, 0.045f}, {0.13f, 0.60f, 0.050f}, {0.20f, 0.86f, 0.075f}};
		// The shore stays where it is and only breathes; the slop goes by.
		const float bays = Slop_Noise(0.5f, v * 5.0f, 1, 5, 165) * 0.7f + Slop_Noise(0.5f, v * 13.0f, 1, 13, 167) * 0.3f;
		float far = u - (0.30f + 0.34f * bays + 0.018f * sinf((v * 2.0f + phase) * 6.2832f)), lean = 0.35f;
		for (s32 k = 0; k < 4; k++)
		{
			const float dx = u - drops[k][0], dy = (v - drops[k][1]) * 4.0f;
			const float d = drops[k][2] - sqrtf(dx * dx + dy * dy * 0.6f);
			lean = (d > far) ? 0.25f - (dx + dy) * 6.0f : lean;
			far = SLOP_MAX(far, d);
		}
		if (far >= 0.0f)
		{
			// Nothing of the edge may be left where the other picture takes over.
			const float in = SLOP_MAX(far / 0.26f, Slop_Step(0.80f, 0.95f, u));
			Slop_Put(ix, iy, Slop_Dollop(Slop_Rgb(0.0f, 0.0f, 0.0f), Slop_SlopColor((u - 1.0f) * 0.5f, v * 2.0f, phase), in, lean));
		}
	}
}

// Something stirred: from -1 to 1, in curls that join from one picture to the next.
internal float Slop_Swirl(float u, float v, s32 times, float at)
{
	const float turn = 6.2831853f, k = (float)times;
	for (s32 i = 0; i < 3; i++)
	{
		const float x = u + 0.105f / k * sinf(turn * (k * v * (float)(1 + (i & 1)) + at)) + 0.045f / k * sinf(turn * (k * (u + 2.0f * v) + at * 1.7f));
		v += 0.105f / k * cosf(turn * (k * u * (float)(2 - (i & 1)) - at)) + 0.045f / k * cosf(turn * (k * (2.0f * u - v) + at * 0.6f));
		u = x;
		at += 1.37f;
	}
	return sinf(turn * (k * (u + v) + at)) * cosf(turn * (k * (2.0f * v - u) - at));
}

// Light on something wet, as it lies in the game's own water picture: a loose net that
// has no edges anywhere, only places where there is more of it and places without any.
internal void Slop_PaintShine(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float broad = Slop_Swirl(u, v, 1, 0.8f), small = Slop_Swirl(v, u, 2, 0.2f), net = 1.0f - fabsf(broad), fine = 1.0f - fabsf(small);
		const float lit = 0.62f * Slop_Step(0.45f, 1.0f, net) * net + 0.22f * Slop_Step(0.50f, 1.0f, fine) * net + 0.42f * Slop_Step(0.05f, 1.0f, broad);
		const float c = Slop_Clamp(lit - 0.03f, 0.0f, 1.0f);
		if (c > 0.02f)
		{
			Slop_Put(ix, iy, Slop_Rgb(c, c, c));
		}
	}
}

// Lava, hot enough that no crust forms: yellow all over, with slow orange places that have
// no edge. In both tracks that have any.
internal struct SlopRgb Slop_LavaColor(float u, float v)
{
	local_persist const struct SlopRgb ramp[6] = {{0.80f, 0.22f, 0.02f}, {0.95f, 0.40f, 0.02f}, {1.00f, 0.60f, 0.04f},
	                                              {1.00f, 0.77f, 0.08f}, {1.00f, 0.90f, 0.18f}, {1.00f, 0.98f, 0.46f}};
	const float stir = Slop_Swirl(u, v, 1, 0.55f), bend = 0.050f * stir, sway = 0.050f * Slop_Swirl(v, u, 1, 1.15f);
	const float broad = Slop_Cloud(u + bend, v + sway, 2, 2, 2, 2257), small = Slop_Cloud(u - sway, v + bend, 5, 5, 2, 2259);
	const float vein = 1.0f - fabsf(Slop_Swirl(v + sway, u, 1, 2.3f));
	return Slop_Ramp(ramp, 6, 0.10f + 0.78f * broad + 0.34f * (small - 0.5f) + 0.11f * stir + 0.20f * vein * vein * vein);
}

// Water with the sky in it: wide soft streaks that lie across, pale ones on turquoise, and
// nothing that has an edge.
internal struct SlopRgb Slop_WaterColor(float u, float v, const struct SlopRgb *ramp, s32 colors)
{
	const float turn = 6.2831853f;
	const float bu = u + 0.060f * sinf(turn * (v + 0.3f)) + 0.026f * sinf(turn * (2.0f * v - u)),
	            bv = v + 0.040f * sinf(turn * (u + 0.1f)) + 0.018f * sinf(turn * (2.0f * u + v));
	const float broad = Slop_Cloud(bu, bv, 2, 3, 2, 3301), streaks = Slop_Cloud(bu, bv, 2, 9, 2, 3303);
	const float swell = 0.5f + 0.5f * sinf(turn * (2.0f * bv + bu) + 2.2f * broad);
	return Slop_Ramp(ramp, colors, 0.02f + 0.42f * broad + 0.40f * streaks + 0.20f * swell);
}

// Four small pictures at the top left, and two rings; what colour they are comes later.
internal void Slop_PaintDrops(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		if ((x < 64.0f) && (y < 64.0f))
		{
			const s32 tile = ((x >= 32.0f) ? 1 : 0) + ((y >= 32.0f) ? 2 : 0);
			const float px = fmodf(x, 32.0f) / 16.0f - 1.0f, py = fmodf(y, 32.0f) / 16.0f - 1.0f;
			const float d = sqrtf(px * px + py * py), spot = hypotf(px + 0.34f, py + 0.36f);
			if (tile == 0)
			{
				// A drop: fat, with a dark edge below and a light spot above.
				if (d < 0.86f)
				{
					const float lit = 0.70f - 0.15f * (px + py) + 0.35f * Slop_Step(0.34f, 0.12f, spot) - 0.20f * Slop_Step(0.66f, 0.86f, d);
					Slop_Put(ix, iy, Slop_Rgb(lit, lit, lit));
				}
			}
			else if (tile == 1)
			{
				// A bubble: mostly skin.
				if (d < 0.90f)
				{
					const float rim = Slop_Step(0.60f, 0.84f, d), low = Slop_Step(0.1f, 0.9f, px * 0.5f + py * 0.7f);
					const float lit = 0.34f + 0.26f * low + 0.34f * rim * (0.6f + 0.4f * low) + 0.62f * Slop_Step(0.27f, 0.10f, spot);
					Slop_Put(ix, iy, Slop_Rgb(lit, lit, lit));
				}
			}
			else if (tile == 2)
			{
				// Froth: a ragged ball of it.
				const float a = atan2f(py, px), ragged = 0.70f + 0.11f * sinf(a * 5.0f + 0.7f) + 0.07f * sinf(a * 9.0f + 2.0f);
				if (d < ragged)
				{
					const float lit = 0.56f + 0.24f * Slop_Noise(px * 3.0f + 8.0f, py * 3.0f + 8.0f, 16, 16, 181) - 0.16f * (px + py) * 0.7f;
					Slop_Put(ix, iy, Slop_Rgb(lit, lit, lit));
				}
			}
			continue;
		}
		const b32 thin = y >= 64.0f;
		if ((x < 64.0f) || (y >= 128.0f))
		{
			continue;
		}
		const float px = (x - 64.0f) / 32.0f - 1.0f, py = (thin ? y - 64.0f : y) / 32.0f - 1.0f, d = sqrtf(px * px + py * py), a = atan2f(py, px);
		const float middle = 0.84f + 0.025f * sinf(a * 6.0f + 1.0f),
		            wide = thin ? (0.020f + 0.045f * sinf(a * 4.0f)) : (0.055f + 0.030f * sinf(a * 7.0f + 0.5f));
		const float off = fabsf(d - middle) / SLOP_MAX(wide, 0.005f);
		if ((off < 1.0f) && (d < 0.97f))
		{
			const float lit = 0.62f + 0.22f * (1.0f - off);
			Slop_Put(ix, iy, Slop_Rgb(lit, lit, lit));
		}
	}
}

internal void Slop_PaintSignBoard(struct SlopRgb board, struct SlopRgb frame)
{
	SLOP_PAINT(128, 64)
	{
		SLOP_UV;
		const float plank = fmodf(v * 4.0f, 1.0f);
		const float grain = Slop_Cloud(u, v, 4, 20, 2, 201);
		struct SlopRgb c = Slop_Scale(board, 0.72f + grain * 0.5f);
		c = Slop_Scale(c, (plank < 0.10f) ? 0.55f : 1.0f);
		const float edge = SLOP_MIN(SLOP_MIN(x, 128.0f - x), SLOP_MIN(y, 64.0f - y));
		if (edge < 5.0f)
		{
			c = Slop_Scale(frame, (edge < 1.0f) ? 0.45f : ((edge > 4.0f) ? 0.6f : 0.85f + grain * 0.35f));
		}
		Slop_Put(ix, iy, c);
	}
}

// How far a point is from a line, and how far along it.
internal float Slop_LineDistance(float x, float y, float ax, float ay, float bx, float by, float *along)
{
	const float ex = bx - ax, ey = by - ay;
	*along = Slop_Clamp(((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey), 0.0f, 1.0f);
	const float qx = x - (ax + ex * *along), qy = y - (ay + ey * *along);
	return sqrtf(qx * qx + qy * qy);
}

internal void Slop_PaintHand(float cx, float cy, float size, struct SlopRgb ink)
{
	// A hand with six fingers and a thumb it did not need.
	SLOP_EVERYWHERE
	{
		SLOP_UV;
		const float dx = (x - cx) / size;
		const float dy = (y - cy) / size;
		b32 inside = (dx * dx / (0.36f * 0.36f) + (dy - 0.18f) * (dy - 0.18f) / (0.34f * 0.34f)) < 1.0f;
		for (s32 i = 0; (i < 6) && !inside; i++)
		{
			const float t = ((float)i - 2.5f) / 2.5f;
			float along;
			inside = Slop_LineDistance(dx, dy, t * 0.30f, 0.02f, t * 0.62f, -0.62f + t * t * 0.22f, &along) < 0.075f;
		}
		if (inside)
		{
			Slop_Over(ix, iy, ink, 0.88f);
		}
	}
}

// Derek, from the side: long neck, orange beak, more teeth than a goose needs.
// size is the height of the picture he fills; he looks to the right.
internal void Slop_PaintDerek(float cx, float cy, float size)
{
	const struct SlopRgb line = {0.08f, 0.05f, 0.10f};
	SLOP_EVERYWHERE
	{
		SLOP_UV;
		const float dx = (x - cx) / size, dy = (y - cy) / size;
		float along;
		// Neck, a bend from the lower left up into the head.
		const float n1 = Slop_LineDistance(dx, dy, -0.34f, 0.56f, -0.24f, 0.10f, &along) - 0.150f;
		const float n2 = Slop_LineDistance(dx, dy, -0.24f, 0.10f, -0.10f, -0.20f, &along) - 0.145f;
		const float hx = (dx + 0.03f) / 1.12f, hy = dy + 0.22f;
		const float head = sqrtf(hx * hx + hy * hy) - 0.215f;
		const float body = SLOP_MIN(SLOP_MIN(n1, n2), head);
		// The open beak.
		const float upper = Slop_LineDistance(dx, dy, 0.10f, -0.24f, 0.55f, -0.15f, &along) - Slop_Lerp(0.105f, 0.035f, along);
		float below;
		const float lower = Slop_LineDistance(dx, dy, 0.08f, -0.06f, 0.47f, 0.12f, &below) - Slop_Lerp(0.075f, 0.030f, below);
		const float mouth = Slop_LineDistance(dx, dy, 0.06f, -0.13f, 0.40f, 0.0f, &below) - 0.09f;
		if (mouth < 0.0f)
		{
			Slop_Put(ix, iy, Slop_Rgb(0.42f, 0.07f, 0.12f));
		}
		if (SLOP_MIN(body, SLOP_MIN(upper, lower)) < 0.030f)
		{
			Slop_Put(ix, iy, line);
		}
		if (body < 0.0f)
		{
			Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(1.0f, 0.99f, 0.95f), Slop_Rgb(0.62f, 0.66f, 0.80f), Slop_Step(-0.02f, 0.62f, dy - dx * 0.8f)));
		}
		if ((upper < 0.0f) || (lower < 0.0f))
		{
			Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(1.0f, 0.66f, 0.16f), Slop_Rgb(0.90f, 0.36f, 0.08f), Slop_Step(-0.30f, 0.12f, dy)));
		}
		// Two rows of teeth.
		for (s32 k = 0; k < 2; k++)
		{
			float t;
			const float d =
			    (k == 0) ? Slop_LineDistance(dx, dy, 0.13f, -0.115f, 0.50f, -0.085f, &t) : Slop_LineDistance(dx, dy, 0.12f, -0.015f, 0.42f, 0.075f, &t);
			if ((d < 0.036f) && (t > 0.0f) && (t < 1.0f))
			{
				Slop_Put(ix, iy, (fmodf(t * 6.0f, 1.0f) < 0.16f) ? line : Slop_Rgb(1.0f, 0.97f, 0.86f));
			}
		}
		// An eye that has seen you, under a brow that has an opinion.
		const float ex = dx - 0.06f, ey = dy + 0.27f;
		const float eye = sqrtf(ex * ex + ey * ey);
		if (eye < 0.082f)
		{
			Slop_Put(ix, iy, (eye > 0.064f) ? line : (((ex - 0.02f) * (ex - 0.02f) + ey * ey < 0.026f * 0.026f) ? line : Slop_Rgb(1.0f, 0.92f, 0.36f)));
		}
		if (Slop_LineDistance(dx, dy, -0.05f, -0.40f, 0.17f, -0.31f, &along) < 0.026f)
		{
			Slop_Put(ix, iy, line);
		}
	}
}

// Bricks laid by six-fingered masons: courses of 16 texels, every stone its own length.
internal void Slop_PaintBrick(s32 variant)
{
	SLOP_PAINT(256, 128)
	{
		SLOP_UV;
		const s32 row = (s32)(y / 16.0f);
		const float ey = fmodf(y, 16.0f);
		// Seams at jittered places of a 32 texel beat, half a beat over in every other course.
		const float bx = fmodf(x + ((row & 1) ? 16.0f : 0.0f) + 0.8f * sinf(y * 0.4f), 256.0f);
		const s32 cell = (s32)(bx / 32.0f);
		const float s0 = ((float)cell + 0.32f * (Slop_Hash(cell, row, 161) - 0.5f)) * 32.0f;
		const float s1 = ((float)(cell + 1) + 0.32f * (Slop_Hash((cell + 1) & 7, row, 161) - 0.5f)) * 32.0f;
		const s32 stone = (bx < s0) ? ((cell + 7) & 7) : ((bx > s1) ? ((cell + 1) & 7) : cell);
		const float seam = SLOP_MIN(fabsf(bx - s0), fabsf(bx - s1));
		const float tone = Slop_Hash(stone, row, 171 + variant), hue = Slop_Hash(stone, row, 175 + variant);
		const float grain = Slop_Cloud(u, v, 40, 24, 3, 173);
		struct SlopRgb c = Slop_Mix(Slop_Rgb(0.42f, 0.20f, 0.19f), Slop_Rgb(0.72f, 0.40f, 0.28f), tone);
		c = Slop_Mix(c, Slop_Rgb(0.42f, 0.32f, 0.42f), (hue > 0.80f) ? 0.65f : 0.0f);
		c = Slop_Scale(c, 0.68f + grain * 0.62f);
		c = Slop_Scale(c, (ey < 3.0f) ? 1.22f : ((ey > 14.0f) ? 0.74f : 1.0f));
		const float mortar = SLOP_MAX(Slop_Step(1.9f, 0.9f, seam), Slop_Step(1.7f, 0.8f, ey));
		c = Slop_Mix(c, Slop_Rgb(0.20f, 0.14f, 0.18f), mortar);
		// Plaster that has not let go yet, soot, damp.
		const float in = Slop_Inside(u, 0.5f, 0.10f);
		const float plaster = Slop_Step(0.60f, 0.63f, Slop_Cloud(u, v, 5, 3, 3, 181 + variant * 9)) * in;
		c = Slop_Mix(c, Slop_Scale(Slop_Rgb(0.76f, 0.62f, 0.46f), 0.74f + 0.44f * grain), plaster);
		c = Slop_Scale(c, 1.0f - 0.42f * Slop_Step(0.52f, 0.75f, Slop_Cloud(u, v, 4, 2, 2, 191 + variant)));
		Slop_Put(ix, iy, c);
	}
	if (variant == 1)
	{
		Slop_PaintHand(128.0f, 66.0f, 78.0f, Slop_Rgb(0.88f, 0.72f, 0.20f));
	}
}

// Derek's eye, twice the size of a kart. Fills a square around the middle.
internal struct SlopRgb Slop_GooseEye(float dx, float dy)
{
	const float d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
	struct SlopRgb c = Slop_Mix(Slop_Rgb(1.0f, 0.86f, 0.26f), Slop_Rgb(0.92f, 0.42f, 0.06f),
	                            Slop_Step(0.10f, 0.30f, d) * 0.8f + 0.35f * (Slop_Noise(a * 5.0f + 20.0f, d * 6.0f, 64, 64, 541) - 0.5f));
	c = (d < 0.13f) ? Slop_Rgb(0.03f, 0.02f, 0.05f) : c;
	c = Slop_Mix(c, Slop_Rgb(0.10f, 0.04f, 0.06f), Slop_Step(0.27f, 0.31f, d));
	c = (d > 0.325f) ? Slop_Mix(Slop_Rgb(0.96f, 0.50f, 0.16f), Slop_Rgb(0.60f, 0.22f, 0.10f), Slop_Step(0.33f, 0.40f, d)) : c;
	const float glint = sqrtf((dx + 0.07f) * (dx + 0.07f) + (dy + 0.09f) * (dy + 0.09f));
	c = Slop_Mix(c, Slop_Rgb(1.0f, 1.0f, 1.0f), Slop_Step(0.050f, 0.036f, glint));
	// The lid comes down at an angle.
	const float lid = dy + 0.17f - dx * 0.42f;
	c = Slop_Mix(c, Slop_Scale(Slop_Rgb(0.74f, 0.76f, 0.86f), 0.8f + 0.4f * Slop_Noise(dx * 30.0f + 30.0f, dy * 9.0f + 30.0f, 64, 64, 547)),
	             Slop_Step(0.0f, -0.02f, lid));
	return Slop_Mix(c, Slop_Rgb(0.12f, 0.08f, 0.14f), Slop_Step(0.022f, 0.008f, fabsf(lid)) * Slop_Step(0.42f, 0.38f, d));
}

internal struct SlopRgb Slop_FeatherColor(float u, float v)
{
	// Rows of round feathers lying over each other, white with cold shadows.
	struct SlopRgb c = Slop_Rgb(0.62f, 0.66f, 0.82f);
	for (s32 row = 4; row >= -2; row--)
	{
		const float side = u * 3.0f + ((row & 1) ? 0.5f : 0.0f);
		const s32 cell = Slop_Mod((s32)floorf(side), 3), line = Slop_Mod(row, 4);
		const float dx = side - floorf(side) - 0.5f + 0.10f * (Slop_Hash(cell, line, 549) - 0.5f), dy = v * 4.0f - (float)row;
		const float tip = 0.95f + 0.62f * sqrtf(Slop_Clamp(1.0f - 3.6f * dx * dx, 0.0f, 1.0f)) + 0.16f * (Slop_Hash(cell, line, 551) - 0.5f);
		if ((dy < 0.0f) || (dy > tip))
		{
			continue;
		}
		const float barb = Slop_Noise((dx + 1.0f) * 16.0f, dy * 2.0f + fabsf(dx) * 7.0f, 64, 64, 553 + cell);
		c = Slop_Mix(Slop_Rgb(0.72f, 0.75f, 0.88f), Slop_Rgb(1.0f, 0.99f, 0.95f), Slop_Step(0.35f, 1.25f, dy) * 0.85f + barb * 0.30f);
		c = Slop_Mix(c, Slop_Rgb(0.52f, 0.55f, 0.72f), Slop_Step(0.09f, 0.0f, tip - dy) * 0.55f);
		// The row above lies over this one, so keep going.
	}
	return c;
}

// Tall grass seen from the side, cut out: a dark row at the back, lighter blades
// in front of it, and a few in seed.
internal void Slop_PaintBlades(void)
{
	enum
	{
		BLADES = 26
	};
	local_persist const struct SlopRgb ramp[] = {
	    {0.10f, 0.26f, 0.07f}, {0.20f, 0.43f, 0.09f}, {0.36f, 0.60f, 0.12f}, {0.64f, 0.79f, 0.23f}, {0.88f, 0.90f, 0.46f}};
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float up = 1.0f - v;
		for (s32 k = BLADES - 1; k >= 0; k--)
		{
			// The foremost blade wins.
			const float front = (float)k / (float)BLADES;
			const b32 seeds = (k == 7) || (k == 18);
			const float tall = seeds ? 0.90f + 0.08f * Slop_Hash(k, 1, 511) : 0.55f + 0.38f * Slop_Hash(k, 1, 511) * (1.0f - front * 0.35f);
			const float foot = 0.10f + 0.80f * ((float)((k * 11) % BLADES) + Slop_Hash(k, 2, 511)) / (float)BLADES;
			const float lean = (Slop_Hash(k, 3, 511) - 0.5f) * 0.42f + (foot - 0.5f) * 0.16f;
			// Each stands a little higher or lower, and thins out towards the root.
			const float root = 0.09f * Slop_Hash(k, 5, 511), t = (up - root) / (tall - root);
			if ((t < 0.0f) || (t > 1.0f))
			{
				continue;
			}
			const float d = u - Slop_Clamp(foot + lean * t * t, 0.05f, 0.95f);
			const float width =
			    seeds ? 0.010f : 0.040f * powf(1.0f - t, 0.65f) * (0.35f + 0.65f * Slop_Step(0.0f, 0.25f, t)) * (0.7f + 0.5f * Slop_Hash(k, 4, 511));
			const float head = seeds ? 0.023f * sqrtf(Slop_Clamp((t - 0.72f) * 7.0f, 0.0f, 1.0f)) * sqrtf(Slop_Clamp((1.0f - t) * 6.0f, 0.0f, 1.0f)) : 0.0f;
			if (fabsf(d) < head)
			{
				const float grain = 0.5f + 0.5f * sinf(up * 210.0f + fabsf(d) * 160.0f);
				Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.55f, 0.33f, 0.14f), Slop_Rgb(0.96f, 0.80f, 0.44f), grain * 0.7f + ((d < 0.0f) ? 0.3f : 0.0f)));
				break;
			}
			if (fabsf(d) < width)
			{
				// One half of a blade catches the light.
				const float light = 0.16f + 0.52f * t + 0.18f * front + ((d < width * 0.1f) ? 0.10f : -0.08f);
				Slop_Put(ix, iy, Slop_Ramp(ramp, 5, light));
				break;
			}
		}
	}
}

internal void Slop_PaintFactory(enum SlopTexture texture);
internal void Slop_PaintEgg(enum SlopTexture texture);
internal void Slop_PaintSea(enum SlopTexture texture);

// A conveyor belt's rubber, with chevrons that point up the picture.
// Boost pad: hot chevrons, or cold ones for a super turbo pad.
internal void Slop_PaintPad(s32 step, b32 blue)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		(void)u;
		(void)v;
		const float run = fmodf(y + fabsf(x - 64.0f) + 32.0f * (float)step, 64.0f), d = fabsf(run - 16.0f) / 16.0f, edge = SLOP_MIN(x, 128.0f - x);
		struct SlopRgb c = Slop_Rgb(0.42f, 0.08f, 0.10f);
		c = (d < 1.0f) ? Slop_Mix(Slop_Rgb(1.0f, 0.96f, 0.56f), Slop_Rgb(1.0f, 0.42f, 0.06f), d) : c;
		c = blue ? Slop_Rgb(c.b, 0.15f + 0.85f * c.g, c.r) : c;
		Slop_Put(ix, iy, (edge < 7.0f) ? Slop_Rgb(0.55f, 0.46f, 0.36f) : c);
	}
}

internal void Slop_PaintBelt(s32 height, float moved, float steep)
{
	SLOP_PAINT(128, height)
	{
		SLOP_UV;
		const float run = y + moved;
		const float slat = fmodf(run, 16.0f);
		const float arrow = fmodf(run + 40.0f + steep * 64.0f - fabsf(x - 64.0f) * steep, 64.0f);
		const float grain = Slop_Cloud(u, v, 18, 18, 3, 321);
		struct SlopRgb c = Slop_Scale(Slop_Rgb(0.26f, 0.24f, 0.29f), 0.72f + 0.6f * grain);
		const float paint = ((arrow < 20.0f) && (fabsf(x - 64.0f) < 46.0f)) ? Slop_Step(0.30f, 0.44f, grain) : 0.0f;
		c = Slop_Mix(c, Slop_Rgb(1.0f, 0.66f, 0.14f), paint * 0.92f);
		c = Slop_Scale(c, (slat < 1.6f) ? 0.42f : ((slat < 3.4f) ? 1.2f : 1.0f));
		c = ((x < 7.0f) || (x > 121.0f)) ? Slop_Scale(Slop_Rgb(0.50f, 0.48f, 0.50f), (slat < 8.0f) ? 0.7f : 1.1f) : c;
		Slop_Put(ix, iy, c);
	}
}

internal void Slop_PaintPicture(enum SlopTexture texture)
{
	const struct SlopRgb white = {0.98f, 0.95f, 0.82f};
	const struct SlopRgb black = {0.07f, 0.04f, 0.08f};
	const struct SlopRgb red[2] = {{0.84f, 0.12f, 0.12f}, {0.58f, 0.06f, 0.10f}};

	switch ((s32)texture)
	{
	case SLOP_TEX_DIRT_A:
	case SLOP_TEX_DIRT_B:
	case SLOP_TEX_DIRT_C:
	case SLOP_TEX_DIRT_D:
		Slop_PaintRoad(texture - SLOP_TEX_DIRT_A);
		break;
	case SLOP_TEX_FOOTPRINT:
		// Three toes and a heel, webbed, pressed deep into the road.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			float deep = 9.0f;
			for (s32 k = 0; k < 3; k++)
			{
				float along;
				const float t = (float)(k - 1);
				const float d = Slop_LineDistance(u, v, 0.5f, 0.86f, 0.5f + t * 0.36f, 0.12f + 0.16f * t * t, &along) - Slop_Lerp(0.070f, 0.050f, along);
				deep = SLOP_MIN(deep, d);
			}
			// Webbing between the toes.
			const float fan = fabsf(u - 0.5f) - (0.90f - v) * 0.42f;
			const float web = SLOP_MAX(fan, 0.30f + 0.10f * cosf((u - 0.5f) * 16.0f) - v);
			deep = SLOP_MIN(deep, SLOP_MAX(web, v - 0.88f) + 0.012f);
			deep += (Slop_Cloud(u, v, 14, 14, 2, 561) - 0.5f) * 0.05f;
			if (deep > 0.045f)
			{
				continue;
			}
			const struct SlopRgb mud = Slop_Mix(Slop_Rgb(0.26f, 0.13f, 0.11f), Slop_Rgb(0.46f, 0.27f, 0.18f), Slop_Cloud(u, v, 10, 10, 3, 563));
			struct SlopRgb c = Slop_Mix(mud, Slop_Scale(mud, 0.55f), Slop_Step(-0.02f, 0.0f, deep));
			c = (deep > 0.0f) ? Slop_Scale(Slop_DirtColor(u, v), 1.18f) : c; // the rim pushed up
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_SHOULDER:
		// Top: rough grass. Bottom: the dirt of the road.
		SLOP_PAINT(256, 64)
		{
			SLOP_UV;
			const float edge = 0.46f + (Slop_Cloud(u, 0.5f, 22, 1, 3, 81) - 0.5f) * 0.55f;
			const struct SlopRgb grass = Slop_Scale(Slop_GrassColor(u * 2.0f, v, 87), 0.86f);
			const float k = Slop_Step(edge - 0.10f, edge + 0.07f, v);
			struct SlopRgb c = Slop_Mix(grass, Slop_DirtColor(u * 2.0f, v * 0.5f), k);
			c = Slop_Scale(c, 1.0f - 0.35f * Slop_Step(0.16f, 0.0f, fabsf(v - edge)) * (1.0f - k * 0.4f));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_STRATA:
		SLOP_PAINT(256, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_StrataColor(u, v));
		}
		break;
	case SLOP_TEX_GRASS_LIP:
		// Grass hanging in tongues over the rock.
		SLOP_PAINT(256, 64)
		{
			SLOP_UV;
			const float tongue = 0.42f + (Slop_Cloud(u, 0.5f, 17, 1, 3, 91) - 0.5f) * 0.95f;
			struct SlopRgb rock = Slop_Scale(Slop_StrataColor(u, v * 0.5f), 0.62f + 0.45f * Slop_Step(0.0f, 0.35f, v - tongue));
			struct SlopRgb grass = Slop_Scale(Slop_GrassColor(u * 2.0f, v * 0.6f, 93), 1.12f - 0.5f * v);
			Slop_Put(ix, iy, Slop_Mix(grass, rock, Slop_Step(tongue - 0.03f, tongue + 0.03f, v)));
		}
		break;
	case SLOP_TEX_GRASS:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_GrassColor(u, v, 97));
		}
		break;
	case SLOP_TEX_TALL_GRASS:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			const float lean = sinf((u + v) * 6.2832f) * 0.02f;
			const float blade = Slop_Noise((u + lean) * 52.0f, v * 9.0f, 52, 9, 99);
			struct SlopRgb c = Slop_Scale(Slop_GrassColor(u, v, 103), 0.45f + 0.85f * blade);
			// A flower here and there.
			float lit = 0.0f;
			const float petal = Slop_Pebble(u, v, 8, 0.24f, 111, 111, &lit);
			c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.90f, 0.50f, 0.66f), Slop_Rgb(1.0f, 0.90f, 0.94f), lit), petal);
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_BLADES:
		Slop_PaintBlades();
		break;
	case SLOP_TEX_FLOOR_A:
	case SLOP_TEX_FLOOR_B:
		Slop_PaintFloor(texture - SLOP_TEX_FLOOR_A);
		break;
	case SLOP_TEX_KERB:
		SLOP_PAINT(128, 32)
		{
			SLOP_UV;
			const b32 yellow = fmodf(x + y, 32.0f) < 16.0f;
			const float wear = Slop_Cloud(u, v, 14, 5, 3, 121);
			struct SlopRgb c = yellow ? Slop_Rgb(0.92f, 0.70f, 0.14f) : Slop_Rgb(0.17f, 0.13f, 0.17f);
			c = Slop_Scale(c, 0.74f + wear * 0.45f);
			c = Slop_Mix(c, Slop_FloorColor(u, v), Slop_Step(0.64f, 0.70f, wear));
			Slop_Put(ix, iy, Slop_Scale(c, (y < 2.0f) ? 1.2f : ((y > 30.0f) ? 0.5f : 1.0f)));
		}
		break;
	case SLOP_TEX_BRICK_A:
	case SLOP_TEX_BRICK_B:
		Slop_PaintBrick(texture - SLOP_TEX_BRICK_A);
		break;
	case SLOP_TEX_PLATE:
		SLOP_PAINT(256, 128)
		{
			SLOP_UV;
			// Sheets of three widths.
			const float left = (x < 72.0f) ? 0.0f : ((x < 168.0f) ? 72.0f : 168.0f), right = (x < 72.0f) ? 72.0f : ((x < 168.0f) ? 168.0f : 256.0f);
			const float ex = SLOP_MIN(x - left, right - x), ey = SLOP_MIN(y, 128.0f - y);
			const float streak = Slop_Cloud(u, v, 34, 2, 3, 181);
			const float tone = Slop_Hash((s32)left, 3, 183);
			struct SlopRgb c = Slop_Mix(Slop_Rgb(0.26f, 0.32f, 0.38f), Slop_Rgb(0.54f, 0.60f, 0.60f), streak * 0.8f + tone * 0.25f);
			c = Slop_Mix(c, Slop_Rgb(0.56f, 0.29f, 0.14f), Slop_Step(0.50f, 0.72f, Slop_Cloud(u, v, 15, 2, 3, 187)) * Slop_Step(0.05f, 0.9f, v));
			c = Slop_Scale(c, ((x - left < 1.5f) || (y < 1.5f)) ? 1.35f : (((right - x < 1.5f) || (y > 126.5f)) ? 0.42f : 1.0f));
			if ((ex < 12.0f) || (ey < 12.0f))
			{
				const float rx = (ex < 12.0f) ? ex - 6.0f : fmodf(x, 16.0f) - 8.0f, ry = (ex < 12.0f) ? fmodf(y, 16.0f) - 8.0f : ey - 6.0f;
				const float d = sqrtf(rx * rx + ry * ry);
				c = Slop_Scale(c, (d < 2.6f) ? 1.1f - 0.20f * (fmodf(x, 16.0f) - 8.0f + fmodf(y, 16.0f) - 8.0f) * 0.5f : ((d < 3.8f) ? 0.72f : 1.0f));
			}
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_WINDOW:
		// A furnace mouth in the wall: bars in front of the glow.
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			const float dx = (x - 32.0f) / 26.0f;
			const float arch = 6.0f + 12.0f * dx * dx;
			const float grain = Slop_Cloud(u, v, 9, 9, 3, 189);
			struct SlopRgb c = Slop_Scale(Slop_Rgb(0.52f, 0.27f, 0.22f), 0.62f + 0.6f * grain);
			if ((y > arch) && (y < 60.0f) && (fabsf(dx) < 1.0f))
			{
				const float glow = 1.0f - fabsf(dx) * 0.55f - ((60.0f - y) / 64.0f) * 0.55f + (Slop_Cloud(u, v, 6, 6, 2, 191) - 0.5f) * 0.6f;
				const b32 rim = (fabsf(dx) > 0.88f) || (y > 57.0f) || (y < arch + 3.5f);
				const b32 bar = (fmodf(x + 3.0f, 12.0f) < 3.0f) || ((y >= 34.0f) && (y < 37.5f));
				c = Slop_Mix(Slop_Rgb(0.86f, 0.24f, 0.06f), Slop_Rgb(1.0f, 0.88f, 0.42f), glow);
				c = rim ? Slop_Rgb(0.34f, 0.30f, 0.36f) : (bar ? Slop_Rgb(0.22f, 0.10f, 0.10f) : c);
			}
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_PEEK:
		// A porthole. Somebody is looking in.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float dx = u - 0.5f, dy = v - 0.5f, d = sqrtf(dx * dx + dy * dy);
			if (d > 0.49f)
			{
				continue;
			}
			struct SlopRgb c = Slop_GooseEye(dx * 1.06f, dy * 1.06f);
			if (d > 0.40f)
			{
				const float a = fmodf(atan2f(dy, dx) / 6.2832f * 12.0f + 12.0f, 1.0f) - 0.5f;
				const float bolt = sqrtf(a * a * 0.052f + (d - 0.445f) * (d - 0.445f));
				c = Slop_Scale(Slop_Rgb(0.62f, 0.50f, 0.34f), 0.75f + 0.5f * sinf((d - 0.40f) / 0.09f * 3.1416f) - 0.5f * dy);
				c = (bolt < 0.020f) ? Slop_Rgb(0.90f, 0.78f, 0.54f) : ((bolt < 0.028f) ? Slop_Rgb(0.26f, 0.18f, 0.16f) : c);
				c = ((d < 0.412f) || (d > 0.478f)) ? Slop_Rgb(0.18f, 0.12f, 0.14f) : c;
			}
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_GULLET:
		// Throat: a ring of muscle, a fold, a ring of muscle.
		SLOP_PAINT(128, 256)
		{
			SLOP_UV;
			const float bend = 0.03f * sinf(v * 12.566f) + 0.03f * (Slop_Cloud(u, v, 2, 5, 2, 519) - 0.5f);
			const float ring = fmodf((u + bend) * 2.0f + 2.0f, 1.0f);
			const float round = sinf(ring * 3.1416f);
			struct SlopRgb c = Slop_Scale(Slop_FleshColor(u, v), 0.42f + 0.72f * round);
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.84f, 0.78f),
			             Slop_Step(0.10f, 0.0f, fabsf(ring - 0.36f)) * Slop_Step(0.45f, 0.70f, Slop_Cloud(u, v, 5, 12, 2, 521)) * 0.7f);
			const float vein = Slop_Step(0.035f, 0.0f, fabsf(Slop_Cloud(u, v, 4, 7, 2, 523) - 0.5f));
			c = Slop_Mix(c, Slop_Rgb(0.46f, 0.12f, 0.40f), vein * 0.45f);
			// What runs down the walls.
			const float run = Slop_Cloud(u, v, 9, 3, 2, 527);
			c = Slop_GlowingDollop(c, Slop_Ramp(s_slopGreens, 5, 0.62f + 0.30f * Slop_Cloud(u, v, 12, 6, 2, 529)), (run - 0.665f) * 11.0f,
			                       (run - Slop_Cloud(u + 0.014f, v - 0.010f, 9, 3, 2, 527)) * 7.0f + 0.2f);
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_TONGUE:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			struct SlopRgb c = Slop_FleshColor(u, v);
			const float streak = Slop_Cloud(u, v, 26, 3, 2, 531);
			c = Slop_Scale(c, 0.74f + 0.42f * streak);
			float lit = 0.0f;
			const float bump = Slop_Pebble(u, v, 16, 0.75f, 533, 533, &lit);
			c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.58f, 0.16f, 0.24f), Slop_Rgb(1.0f, 0.78f, 0.70f), lit), bump * 0.55f);
			// Somebody came through here before you.
			for (s32 k = 0; k < 2; k++)
			{
				const float at = 0.34f + 0.24f * (float)k + 0.03f * sinf(v * 6.2832f);
				const float off = fabsf(u - at) / 0.036f;
				if (off < 1.0f)
				{
					const float bar = fmodf(v * 22.0f + off * 0.8f, 1.0f);
					c = Slop_Scale(c, (bar < 0.45f) ? 0.66f : 0.92f);
				}
			}
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_STOMACH:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			const float swirl = Slop_Cloud(u, v, 2, 2, 2, 535);
			const float fold = Slop_Noise(u * 4.0f + swirl * 2.0f, v * 9.0f + swirl * 3.0f, 4, 9, 537);
			const float ridge = 1.0f - fabsf(fold * 2.0f - 1.0f);
			struct SlopRgb c = Slop_Mix(Slop_Rgb(0.26f, 0.07f, 0.24f), Slop_FleshColor(u, v), 0.18f + ridge * 0.95f);
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.76f, 0.80f), Slop_Step(0.86f, 0.98f, ridge) * 0.45f);
			const float pool = Slop_Cloud(u, v, 6, 5, 2, 539);
			c = Slop_GlowingDollop(c, Slop_Mix(Slop_SlopColor(u * 3.0f, v * 3.0f, 0.0f), s_slopGreens[3], 0.45f), (pool - 0.680f) * 10.0f,
			                       (pool - Slop_Cloud(u + 0.010f, v + 0.012f, 6, 5, 2, 539)) * 7.0f + 0.2f);
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_FEATHER:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_FeatherColor(u, v));
		}
		break;
	case SLOP_TEX_BEAK:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			local_persist const struct SlopRgb ramp[] = {{0.52f, 0.16f, 0.06f}, {0.84f, 0.36f, 0.06f}, {0.98f, 0.58f, 0.12f}, {1.0f, 0.80f, 0.34f}};
			Slop_Put(ix, iy, Slop_Ramp(ramp, 4, 0.15f + Slop_Cloud(u, v, 3, 3, 3, 557) * 0.6f + (Slop_Cloud(u, v, 5, 24, 2, 559) - 0.5f) * 0.6f));
		}
		break;
	case SLOP_TEX_TOOTH:
		// Four human teeth: a good one, one for coffee, a cracked one and the gold one.
		// The gums are at the top.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const s32 own = ((u < 0.5f) ? 0 : 1) + ((v < 0.5f) ? 0 : 2);
			const float tu = fmodf(u * 2.0f, 1.0f), tv = fmodf(v * 2.0f, 1.0f);
			const float side = SLOP_MIN(tu, 1.0f - tu), grain = Slop_Cloud(u, v, 40, 10, 2, 571);
			struct SlopRgb c = Slop_Mix(Slop_Rgb(0.99f, 0.96f, 0.86f), Slop_Rgb(0.90f, 0.72f, 0.40f), 0.85f * Slop_Step(0.48f, 0.02f, tv));
			// Glassy at the cutting edge, with the three bumps a front tooth has.
			const float ridge = 0.5f + 0.5f * cosf((tu - 0.5f) * 18.85f);
			c = Slop_Mix(c, Slop_Rgb(0.80f, 0.84f, 0.88f), 0.75f * Slop_Step(0.74f + 0.08f * ridge, 0.98f, tv));
			c = Slop_Scale(c, 0.88f + 0.08f * ridge + 0.14f * (grain - 0.5f));
			if (own == 1)
			{
				c = Slop_Mix(c, Slop_Rgb(0.62f, 0.42f, 0.20f),
				             0.75f * Slop_Step(0.45f, 0.72f, Slop_Cloud(u, v, 9, 7, 3, 573) + 0.25f * Slop_Step(0.4f, 0.0f, tv)));
			}
			else if (own == 2)
			{
				const float line = tu - 0.55f - 0.10f * sinf(tv * 9.0f) - 0.06f * (Slop_Noise(tv * 14.0f, 0.5f, 64, 64, 575) - 0.5f);
				c = (fabsf(line) < 0.022f) ? Slop_Rgb(0.42f, 0.28f, 0.22f) : c;
				c = Slop_Mix(c, Slop_Rgb(0.78f, 0.60f, 0.36f), 0.5f * Slop_Step(0.09f, 0.0f, fabsf(line)));
			}
			else if (own == 3)
			{
				const float shine = Slop_Step(0.16f, 0.0f, fabsf(tu + tv * 0.5f - 0.62f));
				c = Slop_Mix(Slop_Scale(Slop_Rgb(0.96f, 0.66f, 0.14f), 0.72f + 0.40f * grain), Slop_Rgb(1.0f, 0.96f, 0.66f), 0.85f * shine);
			}
			// Light from the upper left on a rounded front.
			c = Slop_Mix(c, Slop_Rgb(1.0f, 1.0f, 1.0f),
			             0.5f * Slop_Step(0.10f, 0.0f, fabsf(tu - 0.30f)) * Slop_Step(0.22f, 0.40f, tv) * Slop_Step(0.80f, 0.60f, tv));
			c = Slop_Scale(c, 0.52f + 0.48f * Slop_Step(0.0f, 0.17f, side));
			c = Slop_Scale(c, 0.66f + 0.34f * Slop_Step(0.0f, 0.13f, tv));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_ROCK:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_RockColor(u, v));
		}
		break;
	case SLOP_TEX_CAVE_FLOOR:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			struct SlopRgb c = Slop_Mix(Slop_Scale(Slop_DirtColor(u, v), 0.74f), Slop_RockColor(v, u), 0.46f + 0.5f * (Slop_Cloud(u, v, 4, 4, 2, 233) - 0.5f));
			float lit = 0.0f;
			const float stone = Slop_Pebble(u, v, 8, 0.5f, 235, 235, &lit);
			c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.14f, 0.12f, 0.24f), Slop_Rgb(0.46f, 0.50f, 0.58f), lit), stone * 0.75f);
			Slop_Put(ix, iy, Slop_Scale(c, 1.0f - 0.5f * Slop_Cracks(u, v, 6, 237, 237) * Slop_Step(0.45f, 0.65f, Slop_Cloud(u, v, 3, 3, 2, 239))));
		}
		break;
	case SLOP_TEX_PLANK:
	{
		// Boards of all widths, none of them quite straight.
		local_persist const float edges[] = {0.0f, 20.0f, 37.0f, 60.0f, 74.0f, 98.0f, 118.0f, 133.0f, 158.0f, 176.0f, 199.0f, 214.0f, 238.0f, 256.0f};
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			s32 board = 0;
			const float tilt = y + ((float)(s32)(x / 256.0f)) + 1.2f * sinf(u * 6.2832f);
			const float at = Slop_Clamp(tilt, 0.0f, 255.9f);
			while (at >= edges[board + 1])
			{
				board++;
			}
			const float ey = at - edges[board], width = edges[board + 1] - edges[board];
			// Where this course's boards meet end to end.
			const float butt = 256.0f * Slop_Hash(board, 7, 243);
			const float tone = Slop_Hash(board, (x < butt) ? 1 : 2, 241), hue = Slop_Hash(board, (x < butt) ? 3 : 4, 245);
			const float grain = Slop_Noise(u * 5.0f, v * 90.0f + 3.0f * sinf(u * 6.2832f + (float)board), 5, 90, 251 + board);
			const float knot = Slop_Cloud(u, v, 9, 26, 2, 253);
			struct SlopRgb c = Slop_Mix(Slop_Rgb(0.42f, 0.24f, 0.13f), Slop_Rgb(0.84f, 0.58f, 0.32f), tone * 0.50f + grain * 0.36f + knot * 0.20f);
			c = Slop_Mix(c, Slop_Rgb(0.56f, 0.50f, 0.44f), (hue > 0.66f) ? 0.42f : 0.0f);
			c = Slop_Scale(c, (ey < 2.0f) ? 0.30f : ((ey < 3.6f) ? 1.20f : ((ey > width - 2.0f) ? 0.62f : 1.0f)));
			c = Slop_Scale(c, 1.0f - 0.68f * Slop_Step(1.8f, 0.8f, fabsf(x - butt)));
			for (s32 k = 0; k < 4; k++)
			{
				const float nx = x - (((k & 1) ? butt + 6.0f : butt - 6.0f) + ((k & 2) ? 128.0f : 0.0f)), ny = ey - width * 0.5f;
				const float wrap = nx - 256.0f * floorf(nx / 256.0f + 0.5f);
				c = Slop_Mix(c, Slop_Rgb(0.18f, 0.11f, 0.12f), Slop_Step(2.4f, 1.3f, sqrtf(wrap * wrap + ny * ny)));
			}
			Slop_Put(ix, iy, c);
		}
		break;
	}
	case SLOP_TEX_FLUFF:
		// Down: soft streaks, all falling the same way but not in step. Characters'
		// pictures are nearly white: the corners bring the colour.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float bend = u + 0.035f * (Slop_Cloud(u, v, 6, 6, 2, 601) - 0.5f);
			const float fine = Slop_Noise(bend * 44.0f, v * 9.0f, 44, 9, 603), broad = Slop_Noise(bend * 20.0f + 0.5f, v * 6.0f, 20, 6, 605);
			float tone = 0.70f + 0.16f * fine + 0.18f * broad + 0.14f * (Slop_Cloud(u, v, 3, 3, 2, 607) - 0.5f);
			// Here and there a tuft that stands out.
			for (s32 k = 0; k < 2; k++)
			{
				const float row = v * 6.0f + 0.5f * (float)k, cu = u * 7.0f + 0.5f * (float)k;
				const s32 cy = (s32)floorf(row), cx = (s32)floorf(cu);
				const s32 hx = Slop_Mod(cx, 7), hy = Slop_Mod(cy, 6);
				if (Slop_Hash(hx, hy, 611 + k) < 0.55f)
				{
					const float fx = cu - (float)cx - 0.5f + 0.3f * (Slop_Hash(hx, hy, 613 + k) - 0.5f), fy = (row - (float)cy) * 1.25f;
					const float in = 0.30f * SLOP_MAX(1.0f - fy, 0.0f) * Slop_Step(0.0f, 0.3f, fy) - fabsf(fx);
					tone += (in > 0.0f) ? 0.12f * fy : ((in > -0.05f) ? -0.10f * Slop_Step(0.0f, 0.5f, fy) * Slop_Step(1.0f, 0.8f, fy) : 0.0f);
				}
			}
			Slop_Put(ix, iy, Slop_Rgb(tone, tone * 0.985f, tone * 0.94f));
		}
		break;
	case SLOP_TEX_HIDE:
		// Damp skin: pores, wrinkles and warts.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float blotch = Slop_Cloud(u, v, 4, 4, 3, 611), pores = Slop_Cloud(u, v, 34, 34, 1, 613);
			const float bend = v + 0.05f * (Slop_Cloud(u, v, 5, 3, 2, 615) - 0.5f);
			const float crease =
			    Slop_Step(0.10f, 0.0f, fabsf(Slop_Noise(u * 3.0f, bend * 11.0f, 3, 11, 617) - 0.5f)) * Slop_Step(0.35f, 0.6f, Slop_Cloud(u, v, 3, 5, 2, 619));
			float lit = 0.0f, tone = 0.70f + 0.30f * blotch + 0.10f * (pores - 0.5f) - 0.17f * crease;
			const float wart = Slop_Pebble(u, v, 7, 0.42f, 621, 621, &lit);
			struct SlopRgb c = Slop_Rgb(tone, tone * (0.93f + 0.07f * blotch), tone * (0.90f + 0.10f * blotch));
			c = Slop_Mix(c, Slop_Rgb(0.60f + 0.45f * lit, 0.52f + 0.42f * lit, 0.50f + 0.36f * lit), wart * 0.85f);
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_TIN:
		// A bin that has seen things: flutes, dents and rust.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float dent = Slop_Cloud(u, v, 3, 3, 2, 631);
			const float flute = fmodf(u * 8.0f + 0.12f * (dent - 0.5f) + 8.0f, 1.0f);
			float tone = 0.62f + 0.34f * sinf(flute * 6.2832f) * 0.6f + 0.22f * (dent - 0.5f);
			tone += 0.26f * Slop_Step(0.14f, 0.0f, fabsf(flute - 0.24f)) * Slop_Cloud(u, v, 9, 5, 2, 633);
			const float seam = fabsf(fmodf(v * 2.0f + 0.5f, 1.0f) - 0.5f);
			tone *= 0.72f + 0.28f * Slop_Step(0.0f, 0.05f, seam);
			tone += 0.18f * Slop_Step(0.03f, 0.0f, fabsf(seam - 0.07f));
			struct SlopRgb c = Slop_Rgb(tone, tone, tone * 1.02f);
			const float rust = Slop_Cloud(u, v, 5, 4, 4, 635) + 0.22f * Slop_Step(0.16f, 0.0f, seam) + 0.12f * (Slop_Cloud(u, v, 24, 2, 2, 637) - 0.5f);
			c = Slop_Mix(c, Slop_Scale(Slop_Rgb(1.0f, 0.56f, 0.30f), 0.55f + 0.5f * Slop_Cloud(u, v, 20, 20, 2, 639)), 0.92f * Slop_Step(0.62f, 0.78f, rust));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_IRON:
		// Cast metal: hammered, scratched and worn bright, with oil in its corners.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float hammer = Slop_Noise(u * 9.0f, v * 9.0f, 9, 9, 641), broad = Slop_Cloud(u, v, 3, 3, 3, 643);
			float tone = 0.58f + 0.26f * hammer + 0.30f * (broad - 0.4f);
			const float scratch = Slop_Step(0.045f, 0.0f, fabsf(Slop_Noise(u * 4.0f + v * 6.0f, v * 21.0f - u * 9.0f, 1024, 1024, 645) - 0.5f)) *
			                      Slop_Step(0.52f, 0.66f, Slop_Cloud(u, v, 6, 6, 2, 647));
			tone += 0.30f * scratch;
			struct SlopRgb c = Slop_Rgb(tone, tone * 0.98f, tone * 0.95f);
			c = Slop_Mix(c, Slop_Rgb(0.26f, 0.20f, 0.20f), 0.8f * Slop_Step(0.62f, 0.80f, Slop_Cloud(u, v, 5, 3, 3, 649)));
			// Rivets, a row of them at the top and the bottom.
			const float du = fmodf(u * 6.0f, 1.0f) - 0.5f, dv = (v < 0.5f) ? (v - 0.09f) * 6.0f : (v - 0.91f) * 6.0f;
			const float d = sqrtf(du * du + dv * dv);
			c = (d < 0.27f) ? Slop_Scale(Slop_Rgb(1.0f, 0.97f, 0.90f), 0.92f - 0.9f * (du + dv)) : ((d < 0.36f) ? Slop_Scale(c, 0.45f) : c);
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_APRON:
		// It was white once.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float weave = 0.03f * (sinf(x * 3.1416f) + sinf(y * 3.1416f)), fold = Slop_Cloud(u, v, 5, 2, 2, 651);
			struct SlopRgb c = Slop_Scale(Slop_Rgb(1.0f, 0.97f, 0.90f), 0.78f + weave + 0.26f * fold);
			const float hem = SLOP_MIN(SLOP_MIN(x, 128.0f - x), SLOP_MIN(y, 128.0f - y));
			c = ((hem > 5.0f) && (hem < 6.6f) && (fmodf(x + y, 5.0f) < 3.0f)) ? Slop_Rgb(0.52f, 0.46f, 0.44f) : c;
			const float grease = Slop_Cloud(u, v, 4, 4, 3, 653), slop = Slop_Cloud(u, v, 5, 4, 3, 655);
			c = Slop_Mix(c, Slop_Rgb(0.62f, 0.46f, 0.26f), 0.55f * Slop_Step(0.55f, 0.72f, grease));
			c = Slop_Mix(c, Slop_Rgb(0.30f, 0.44f, 0.12f), 0.9f * Slop_Step(0.60f, 0.63f, slop));
			c = Slop_Mix(c, Slop_Rgb(0.60f, 0.86f, 0.24f), 0.9f * Slop_Step(0.635f, 0.67f, slop));
			Slop_Put(ix, iy, c);
		}
		// He wipes his hands on it. Six fingers each.
		Slop_PaintHand(88.0f, 64.0f, 44.0f, Slop_Rgb(0.55f, 0.24f, 0.18f));
		break;
	case SLOP_TEX_CHECKER:
		// The start line: big squares, kept clean.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const b32 on = ((s32)(x / 32.0f) + (s32)(y / 32.0f)) & 1;
			const float soft = Slop_Cloud(u, v, 5, 5, 3, 281);
			const struct SlopRgb c = on ? Slop_Rgb(0.97f, 0.97f, 0.98f) : Slop_Rgb(0.06f, 0.05f, 0.09f);
			Slop_Put(ix, iy, Slop_Mix(Slop_Scale(c, 0.93f + 0.10f * soft), Slop_Rgb(0.62f, 0.48f, 0.34f), 0.13f * Slop_Step(0.55f, 0.8f, soft)));
		}
		break;
	case SLOP_TEX_BANNER:
		// Hung over the line only when the disc's own banner is not there.
		SLOP_PAINT(256, 64)
		{
			SLOP_UV;
			const b32 end = (x < 40.0f) || (x > 216.0f);
			const b32 on = ((s32)(x / 13.3f) + (s32)(y / 16.0f)) & 1;
			struct SlopRgb c = end ? (on ? Slop_Rgb(0.98f, 0.76f, 0.12f) : Slop_Rgb(0.08f, 0.06f, 0.10f)) : Slop_Rgb(0.97f, 0.97f, 0.99f);
			c = Slop_Scale(c, 0.88f + 0.14f * sinf(u * 25.0f));
			Slop_Put(ix, iy, c);
		}
		Slop_Letters(SlopCup_Course()->banner, 74.0f, 14.0f, 108.0f, 36.0f, Slop_Rgb(1.0f, 0.70f, 0.12f), Slop_Rgb(0.88f, 0.20f, 0.10f),
		             Slop_Rgb(0.10f, 0.14f, 0.42f));
		break;
	case SLOP_TEX_SHUTTER:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float slat = fmodf(y, 12.8f);
			const b32 yellow = fmodf(x + y, 48.0f) < 24.0f;
			struct SlopRgb c = (y >= 102.4f) ? (yellow ? Slop_Rgb(0.95f, 0.74f, 0.12f) : Slop_Rgb(0.14f, 0.10f, 0.14f))
			                                 : Slop_Mix(Slop_Rgb(0.36f, 0.40f, 0.46f), Slop_Rgb(0.60f, 0.64f, 0.66f), Slop_Cloud(u, v, 7, 4, 3, 291));
			c = Slop_Scale(c, (slat < 1.6f) ? 0.42f : ((slat < 4.0f) ? 1.22f : 0.90f));
			Slop_Put(ix, iy, c);
		}
		Slop_Letters("DEREK ONLY", 12.0f, 40.0f, 104.0f, 26.0f, red[0], red[1], Slop_Rgb(0.30f, 0.30f, 0.34f));
		break;
	case SLOP_TEX_BARK:
		SLOP_PAINT(64, 128)
		{
			SLOP_UV;
			const float ring = fmodf(v * 7.0f + Slop_Noise(u * 5.0f, v * 7.0f, 5, 7, 301) * 0.6f, 1.0f);
			struct SlopRgb c = Slop_Mix(Slop_Rgb(0.36f, 0.20f, 0.12f), Slop_Rgb(0.78f, 0.52f, 0.26f), ring * 0.6f + Slop_Cloud(u, v, 14, 9, 2, 303) * 0.5f);
			Slop_Put(ix, iy, Slop_Scale(c, 0.45f + 0.55f * Slop_Step(0.05f, 0.16f, ring)));
		}
		break;
	case SLOP_TEX_LEAF:
		// A frond: cut out, so the sky shows between the blades.
		SLOP_PAINT(128, 64)
		{
			SLOP_UV;
			const float spine = fabsf(v - 0.5f);
			const float width = 0.50f * sqrtf(Slop_Clamp(u * 3.0f, 0.0f, 1.0f)) * sqrtf(Slop_Clamp((1.0f - u) * 1.6f, 0.0f, 1.0f));
			const float cut = fmodf(u * 11.0f + spine * 6.0f, 1.0f);
			if ((spine > width) || ((cut < 0.26f) && (spine > 0.09f)))
			{
				continue;
			}
			struct SlopRgb c = Slop_Mix(Slop_Rgb(0.08f, 0.26f, 0.12f), Slop_Rgb(0.50f, 0.66f, 0.18f), cut * 0.75f + (0.4f - spine) * 0.5f);
			Slop_Put(ix, iy, (spine < 0.035f) ? Slop_Rgb(0.76f, 0.76f, 0.34f) : c);
		}
		break;
	case SLOP_TEX_CRATE:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float edge = SLOP_MIN(SLOP_MIN(x, 128.0f - x), SLOP_MIN(y, 128.0f - y));
			const float grain = Slop_Cloud(u, v, 5, 40, 2, 311);
			struct SlopRgb c =
			    Slop_Scale(Slop_Mix(Slop_Rgb(0.46f, 0.27f, 0.15f), Slop_Rgb(0.76f, 0.52f, 0.28f), grain), (fmodf(y, 25.6f) < 2.0f) ? 0.45f : 0.92f);
			c = (edge < 17.0f) ? Slop_Scale(Slop_Rgb(0.74f, 0.48f, 0.23f), ((edge < 2.0f) || (edge > 15.0f)) ? 0.45f : 0.8f + grain * 0.5f) : c;
			Slop_Put(ix, iy, c);
		}
		Slop_Letters("SLOP", 24.0f, 46.0f, 80.0f, 34.0f, red[0], red[1], Slop_Rgb(0.30f, 0.14f, 0.10f));
		break;
	case SLOP_TEX_SIGN_SLOP:
		Slop_PaintSignBoard(Slop_Rgb(0.20f, 0.34f, 0.24f), Slop_Rgb(0.55f, 0.52f, 0.46f));
		Slop_Letters("SLOP", 12.0f, 8.0f, 104.0f, 32.0f, Slop_Rgb(0.92f, 1.0f, 0.50f), Slop_Rgb(0.26f, 0.78f, 0.24f), Slop_Rgb(0.03f, 0.12f, 0.08f));
		Slop_Letters("HE LOVES IT", 14.0f, 44.0f, 100.0f, 11.0f, white, white, Slop_Rgb(0.03f, 0.12f, 0.08f));
		break;
	case SLOP_TEX_SIGN_FINGERS:
		Slop_PaintSignBoard(Slop_Rgb(0.94f, 0.74f, 0.16f), Slop_Rgb(0.18f, 0.13f, 0.16f));
		Slop_Letters("0 DAYS", 48.0f, 10.0f, 70.0f, 16.0f, red[0], red[1], white);
		Slop_Letters("SINCE", 50.0f, 28.0f, 46.0f, 10.0f, black, black, Slop_Rgb(0.94f, 0.74f, 0.16f));
		Slop_Letters("LSAT FINGRE", 46.0f, 42.0f, 74.0f, 11.0f, black, black, Slop_Rgb(0.94f, 0.74f, 0.16f));
		Slop_PaintHand(26.0f, 37.0f, 30.0f, black);
		break;
	case SLOP_TEX_SIGN_STARS:
		Slop_PaintSignBoard(Slop_Rgb(0.52f, 0.20f, 0.46f), Slop_Rgb(0.86f, 0.66f, 0.26f));
		Slop_Letters("6/5", 12.0f, 9.0f, 48.0f, 30.0f, Slop_Rgb(1.0f, 0.92f, 0.40f), Slop_Rgb(0.98f, 0.62f, 0.16f), black);
		Slop_Letters("SATRS", 64.0f, 14.0f, 54.0f, 22.0f, white, white, black);
		Slop_Letters("WOULD SLOP AGAIN", 10.0f, 45.0f, 108.0f, 10.0f, white, white, Slop_Rgb(0.30f, 0.08f, 0.28f));
		break;
	case SLOP_TEX_SIGN_BEWARE:
		Slop_PaintSignBoard(Slop_Rgb(0.86f, 0.84f, 0.74f), Slop_Rgb(0.60f, 0.16f, 0.14f));
		Slop_Letters("BEWARE", 14.0f, 9.0f, 100.0f, 18.0f, red[0], red[1], white);
		Slop_Letters("OF DEREK", 18.0f, 33.0f, 92.0f, 20.0f, black, black, Slop_Rgb(0.90f, 0.88f, 0.78f));
		break;
	case SLOP_TEX_SIGN_DUCK:
		Slop_PaintSignBoard(Slop_Rgb(0.24f, 0.40f, 0.62f), Slop_Rgb(0.80f, 0.76f, 0.66f));
		Slop_Letters("DEREK", 20.0f, 7.0f, 88.0f, 17.0f, white, white, black);
		Slop_Letters("IS NOT", 32.0f, 25.0f, 64.0f, 12.0f, Slop_Rgb(1.0f, 0.86f, 0.30f), Slop_Rgb(1.0f, 0.70f, 0.20f), black);
		Slop_Letters("A DUKC", 22.0f, 40.0f, 84.0f, 16.0f, white, white, black);
		break;
	case SLOP_TEX_SIGN_FEED:
		Slop_PaintSignBoard(Slop_Rgb(0.94f, 0.90f, 0.78f), Slop_Rgb(0.20f, 0.30f, 0.24f));
		Slop_Letters("DO NOT FEED", 10.0f, 11.0f, 108.0f, 15.0f, red[0], red[1], Slop_Rgb(0.94f, 0.90f, 0.78f));
		Slop_Letters("DEREK", 20.0f, 31.0f, 88.0f, 24.0f, black, black, Slop_Rgb(0.94f, 0.90f, 0.78f));
		break;
	case SLOP_TEX_SIGN_WANTED:
		Slop_PaintSignBoard(Slop_Rgb(0.86f, 0.72f, 0.46f), Slop_Rgb(0.40f, 0.22f, 0.12f));
		Slop_PaintDerek(31.0f, 33.0f, 46.0f);
		Slop_Letters("LSOT", 66.0f, 10.0f, 52.0f, 18.0f, red[0], red[1], Slop_Rgb(0.92f, 0.82f, 0.60f));
		Slop_Letters("ANSWERS", 66.0f, 33.0f, 52.0f, 9.0f, black, black, Slop_Rgb(0.90f, 0.78f, 0.54f));
		Slop_Letters("TO DEREK", 66.0f, 46.0f, 52.0f, 9.0f, black, black, Slop_Rgb(0.90f, 0.78f, 0.54f));
		break;
	case SLOP_TEX_SIGN_LATE:
		Slop_PaintSignBoard(Slop_Rgb(0.80f, 0.14f, 0.12f), Slop_Rgb(0.96f, 0.86f, 0.40f));
		Slop_Letters("TOO LTAE", 10.0f, 14.0f, 108.0f, 36.0f, Slop_Rgb(1.0f, 0.98f, 0.80f), Slop_Rgb(1.0f, 0.80f, 0.20f), black);
		break;
	case SLOP_TEX_SIGN_EXIT:
		Slop_PaintSignBoard(Slop_Rgb(0.12f, 0.46f, 0.28f), Slop_Rgb(0.90f, 0.92f, 0.86f));
		Slop_Letters("EXIT", 18.0f, 8.0f, 92.0f, 28.0f, white, white, Slop_Rgb(0.03f, 0.16f, 0.10f));
		Slop_Letters("ONLY", 34.0f, 40.0f, 60.0f, 15.0f, white, white, Slop_Rgb(0.03f, 0.16f, 0.10f));
		break;
	case SLOP_TEX_SIGN_KIDS:
		Slop_PaintSignBoard(Slop_Rgb(0.96f, 0.78f, 0.18f), Slop_Rgb(0.16f, 0.12f, 0.14f));
		Slop_PaintDerek(28.0f, 34.0f, 40.0f);
		Slop_Letters("SOLW", 58.0f, 10.0f, 60.0f, 20.0f, black, black, Slop_Rgb(0.98f, 0.84f, 0.40f));
		Slop_Letters("SMALL DEREKS", 54.0f, 38.0f, 66.0f, 12.0f, black, black, Slop_Rgb(0.98f, 0.84f, 0.40f));
		break;
	case SLOP_TEX_SIGN_ARROW:
		Slop_PaintSignBoard(Slop_Rgb(0.20f, 0.16f, 0.22f), Slop_Rgb(0.90f, 0.68f, 0.14f));
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			if ((x > 8.0f) && (x < 120.0f) && (y > 8.0f) && (y < 56.0f) && (fmodf(x + fabsf(y - 32.0f), 36.0f) < 18.0f))
			{
				Slop_Over(ix, iy, Slop_Rgb(0.98f, 0.76f, 0.16f), 0.92f);
			}
		}
		break;
	case SLOP_TEX_SLOP:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_SlopColor(u, v, 0.0f));
		}
		break;
	case SLOP_TEX_GOOP:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_SlopColor(u * 2.0f, v * 2.0f, 0.0f));
		}
		break;
	case SLOP_TEX_SHINE:
		Slop_PaintShine();
		break;
	case SLOP_TEX_DROPS:
		Slop_PaintDrops();
		break;
	case SLOP_TEX_BELT_0:
	case SLOP_TEX_BELT_1:
	case SLOP_TEX_BELT_2:
	case SLOP_TEX_BELT_3:
		// Running forward (up the texture).
		Slop_PaintBelt(128, (float)(texture - SLOP_TEX_BELT_0) * 16.0f, 0.5f);
		break;
	case SLOP_TEX_PAD_0:
	case SLOP_TEX_PAD_1:
		Slop_PaintPad(texture - SLOP_TEX_PAD_0, false);
		break;
	case SLOP_TEX_EYE:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			// Cut out round, for cartoon eyes stuck on faces.
			const float d = sqrtf((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f));
			if (d > 0.495f)
			{
				continue;
			}
			struct SlopRgb c = Slop_Mix(Slop_Rgb(1.0f, 1.0f, 0.97f), Slop_Rgb(0.80f, 0.80f, 0.84f), Slop_Step(0.30f, 0.50f, d));
			const float pupil = sqrtf((u - 0.5f) * (u - 0.5f) + (v - 0.52f) * (v - 0.52f));
			c = (pupil < 0.24f) ? Slop_Rgb(0.88f, 0.60f, 0.08f) : c;
			c = ((pupil < 0.15f) || (fabsf(pupil - 0.24f) < 0.025f)) ? Slop_Rgb(0.05f, 0.03f, 0.05f) : c;
			c = (d > 0.455f) ? Slop_Rgb(0.12f, 0.06f, 0.08f) : c;
			c = (((u - 0.43f) * (u - 0.43f) + (v - 0.44f) * (v - 0.44f)) < 0.0032f) ? Slop_Rgb(1.0f, 1.0f, 1.0f) : c;
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_TEETH:
		// Human teeth, for small mouths: gums, two big ones in the middle, and all the
		// others right up to the corners.
		SLOP_PAINT(128, 64)
		{
			SLOP_UV;
			local_persist const float place[2][8] = {{0.0f, 13.0f, 23.0f, 33.0f, 43.0f, 52.0f, 60.0f, 66.0f},
			                                         {0.0f, 8.0f, 16.5f, 25.0f, 34.0f, 43.0f, 52.0f, 61.0f}};
			const b32 low = y > 33.0f;
			const float from = fabsf(x - 64.0f);
			s32 k = 0;
			while ((k < 6) && (from >= place[low ? 1 : 0][k + 1]))
			{
				k++;
			}
			const float a = place[low ? 1 : 0][k], b = place[low ? 1 : 0][k + 1];
			const float half = (b - a) * 0.5f - 0.55f, dx = fabsf(from - (a + b) * 0.5f);
			// Down from the gums: the eye teeth are longer, the back ones shorter.
			const float deep = low ? (64.0f - y) : y, gumline = (low ? 9.0f : 8.0f) - 3.0f * (1.0f - (dx / half) * (dx / half));
			const float reach = (low ? 28.5f : 31.5f) - ((k == 1) ? 2.0f : 0.0f) - ((k > 2) ? 0.9f * (float)(k - 2) : 0.0f) + ((k == 2) ? 0.6f : 0.0f);
			const float corner = SLOP_MAX(dx - (half - 3.2f), 0.0f), foot = SLOP_MAX(deep - (reach - 3.4f), 0.0f);
			const b32 inside = (dx < half) && (deep < reach) && (corner * corner + foot * foot < 11.5f);
			struct SlopRgb c = Slop_Rgb(0.16f, 0.04f, 0.08f);
			if (deep < gumline)
			{
				c = Slop_Scale(Slop_Mix(Slop_Rgb(0.86f, 0.34f, 0.38f), Slop_Rgb(1.0f, 0.62f, 0.60f), Slop_Step(6.0f, 0.0f, dx) * 0.7f),
				               0.72f + 0.28f * Slop_Step(0.0f, 5.0f, deep));
			}
			else if (inside)
			{
				const float f = deep / reach;
				c = Slop_Mix(Slop_Rgb(0.93f, 0.78f, 0.50f), Slop_Rgb(1.0f, 0.97f, 0.88f), Slop_Step(0.24f, 0.55f, f));
				c = Slop_Mix(c, Slop_Rgb(0.80f, 0.84f, 0.88f), 0.7f * Slop_Step(0.80f, 1.0f, f));
				c = Slop_Scale(c, 0.60f + 0.40f * Slop_Step(0.0f, 2.6f, half - dx));
				c = Slop_Scale(c, 0.98f - 0.045f * (float)k + 0.10f * (Slop_Cloud(u, v, 30, 9, 2, 331) - 0.5f));
			}
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_SHADE:
		// A soft round shadow, taken away from what is under it.
		SLOP_PAINT(32, 32)
		{
			SLOP_UV;
			const float d = 2.0f * sqrtf((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f));
			if (d < 0.98f)
			{
				const float dark = 0.42f * (1.0f - Slop_Step(0.35f, 1.0f, d));
				Slop_Put(ix, iy, Slop_Rgb(dark, dark, dark * 0.85f));
			}
		}
		break;
	default:
		if ((texture >= SLOP_TEX_STREAM_0) && (texture < SLOP_TEX_STREAM_0 + 16))
		{
			SLOP_PAINT(128, 128)
			{
				SLOP_UV;
				Slop_Put(ix, iy, Slop_SlopColor(u, v, (float)(texture - SLOP_TEX_STREAM_0) * 0.0625f));
			}
			break;
		}
		if ((texture >= SLOP_TEX_SHORE_0) && (texture < SLOP_TEX_SHORE_0 + 16))
		{
			Slop_PaintShore((float)(texture - SLOP_TEX_SHORE_0) * 0.0625f);
			break;
		}
		if (texture >= SLOP_TEX_EGG_END)
		{
			Slop_PaintSea(texture);
		}
		else if (texture >= SLOP_TEX_FACTORY_END)
		{
			Slop_PaintEgg(texture);
		}
		else
		{
			Slop_PaintFactory(texture);
		}
		break;
	}
}

// ---------------------------------------------------------------- to the bank

internal u16 Slop_Pack15(const float *c)
{
	const s32 r = (s32)Slop_Clamp(c[0] * 31.0f + 0.5f, 0.0f, 31.0f);
	const s32 g = (s32)Slop_Clamp(c[1] * 31.0f + 0.5f, 0.0f, 31.0f);
	const s32 b = (s32)Slop_Clamp(c[2] * 31.0f + 0.5f, 0.0f, 31.0f);
	const u16 packed = (u16)(r | (g << 5) | (b << 10));
	// 0 is see-through on the PS1; the darkest visible colour is one step up.
	return (packed == 0) ? (u16)0x0421 : packed;
}

// The colours that fit the picture best (entry 0 stays see-through).
internal void Slop_Palette(const float (*px)[4], s32 count, float palette[SLOP_ART_COLORS][3])
{
	s32 used = 0;
	for (s32 i = 0; i + 1 < SLOP_ART_COLORS; i++)
	{
		// Start from the pixels furthest from the colours picked so far.
		s32 best = -1;
		float bestDistance = -1.0f;
		for (s32 p = 0; p < count; p += (count > 1024) ? 5 : 1)
		{
			if (px[p][3] < 0.5f)
			{
				continue;
			}
			float nearest = 1e9f;
			for (s32 k = 1; k <= used; k++)
			{
				const float dr = px[p][0] - palette[k][0], dg = px[p][1] - palette[k][1], db = px[p][2] - palette[k][2];
				nearest = SLOP_MIN(nearest, dr * dr * 0.8f + dg * dg * 1.4f + db * db * 0.6f);
			}
			if (nearest > bestDistance)
			{
				bestDistance = nearest;
				best = p;
			}
		}
		if ((best < 0) || (bestDistance <= 1e-6f))
		{
			break;
		}
		used++;
		memcpy(palette[used], px[best], sizeof(palette[used]));
	}

	for (s32 pass = 0; pass < 3; pass++)
	{
		float sum[SLOP_ART_COLORS][4];
		memset(sum, 0, sizeof(sum));
		for (s32 p = 0; p < count; p += (count > 1024) ? 3 : 1)
		{
			if (px[p][3] < 0.5f)
			{
				continue;
			}
			s32 best = 1;
			float bestDistance = 1e9f;
			for (s32 k = 1; k <= used; k++)
			{
				const float dr = px[p][0] - palette[k][0], dg = px[p][1] - palette[k][1], db = px[p][2] - palette[k][2];
				const float d = dr * dr * 0.8f + dg * dg * 1.4f + db * db * 0.6f;
				if (d < bestDistance)
				{
					bestDistance = d;
					best = k;
				}
			}
			for (s32 c = 0; c < 3; c++)
			{
				sum[best][c] += px[p][c];
			}
			sum[best][3] += 1.0f;
		}
		for (s32 k = 1; k <= used; k++)
		{
			for (s32 c = 0; (c < 3) && (sum[k][3] > 0.0f); c++)
			{
				palette[k][c] = sum[k][c] / sum[k][3];
			}
		}
	}
	for (s32 k = used + 1; k < SLOP_ART_COLORS; k++)
	{
		memcpy(palette[k], palette[SLOP_MAX(used, 1)], sizeof(palette[k]));
	}
}

// Pages of 256x256 texels, 128 bank columns wide, in rows of six. The columns
// to the right of them hold the CLUTs.
// The last pages and CLUT rows are the menu's (SlopCupMenu.c): two pages and four
// rows for each track.
#define SLOP_ART_PAGES       (12 * NATIVE_TEXTURE_BANK_PARTS - 2 * SLOP_COURSES)
#define SLOP_ART_CLUT_ROWS   (512 - 4 * SLOP_COURSES)
#define SLOP_ART_CLUT_COLUMN 768
#define SLOP_PAGE_X(page)    (((page) % 6) * 128)
#define SLOP_PAGE_Y(page)    (((page) / 6) * 256)
// A mirror's pictures come last, two pages for each half of the world in each weather.
#define SLOP_MIRROR_PAGES    (2 * 2 * SLOP_WEATHERS)

internal s32 Slop_ArtPageX(s32 page)
{
	return SLOP_PAGE_X(page);
}

internal s32 Slop_ArtPageY(s32 page)
{
	return SLOP_PAGE_Y(page);
}

// Cuts a picture's place out of the tightest free rectangle. Sizes are powers of
// two and come tallest first, so hardly anything goes to waste.
internal b32 Slop_BankPlace(s32 w, s32 h, u16 *page, u8 *u, u8 *v)
{
	struct SlopArtRoom *best = NULL;
	for (s32 i = 0; i < s_slopArt.roomCount; i++)
	{
		struct SlopArtRoom *room = &s_slopArt.room[i];
		if ((room->w >= w) && (room->h >= h) && ((best == NULL) || (room->w * room->h < best->w * best->h)))
		{
			best = room;
		}
	}
	if ((best == NULL) || (s_slopArt.roomCount >= SLOP_ART_ROOMS))
	{
		return false;
	}
	const struct SlopArtRoom taken = *best;
	*page = (u16)taken.page;
	*u = (u8)taken.x;
	*v = (u8)taken.y;
	// What is left beside it and below it.
	const struct SlopArtRoom beside = {taken.page, (s16)(taken.x + w), taken.y, (s16)(taken.w - w), (s16)h};
	const struct SlopArtRoom below = {taken.page, taken.x, (s16)(taken.y + h), taken.w, (s16)(taken.h - h)};
	*best = beside;
	s_slopArt.room[s_slopArt.roomCount++] = below;
	return true;
}

// Filters the painting down to texels. Reaches a little past each texel's edges,
// as a scan of a painting would.
internal void Slop_FilterPicture(void)
{
	local_persist const float weight[4] = {1.0f, 3.0f, 3.0f, 1.0f};
	struct SlopPicture *p = s_slopPicture;
	const s32 fw = p->w * SLOP_FINE, fh = p->h * SLOP_FINE;
	for (s32 y = 0; y < p->h; y++)
	{
		for (s32 x = 0; x < p->w; x++)
		{
			float sum[4] = {0.0f, 0.0f, 0.0f, 0.0f}, total = 0.0f;
			for (s32 j = 0; j < 4; j++)
			{
				const s32 sy = y * SLOP_FINE + j - 1;
				const s32 fy = p->clampV ? SLOP_MIN(SLOP_MAX(sy, 0), fh - 1) : Slop_Mod(sy, fh);
				for (s32 i = 0; i < 4; i++)
				{
					const s32 sx = x * SLOP_FINE + i - 1;
					const s32 fx = p->clampU ? SLOP_MIN(SLOP_MAX(sx, 0), fw - 1) : Slop_Mod(sx, fw);
					const float *c = p->px[fy * fw + fx];
					const float amount = weight[i] * weight[j];
					sum[0] += c[0] * c[3] * amount;
					sum[1] += c[1] * c[3] * amount;
					sum[2] += c[2] * c[3] * amount;
					sum[3] += c[3] * amount;
					total += amount;
				}
			}
			float *out = p->small[y * p->w + x];
			out[0] = (sum[3] > 0.0f) ? sum[0] / sum[3] : 0.0f;
			out[1] = (sum[3] > 0.0f) ? sum[1] / sum[3] : 0.0f;
			out[2] = (sum[3] > 0.0f) ? sum[2] / sum[3] : 0.0f;
			// Cut-outs are all or nothing on the PS1.
			out[3] = (sum[3] >= total * 0.5f) ? 1.0f : 0.0f;
		}
	}
}

// Picks the colours and writes the picture in three sizes.
internal void Slop_ReducePicture(void)
{
	struct SlopPicture *p = s_slopPicture;
	float palette[SLOP_ART_COLORS][3];
	memset(palette, 0, sizeof(palette));
	Slop_Palette((const float (*)[4])p->small, p->w * p->h, palette);
	p->clut[0] = 0;
	for (s32 k = 1; k < SLOP_ART_COLORS; k++)
	{
		p->clut[k] = Slop_Pack15(palette[k]);
	}

	s32 w = p->w, h = p->h;
	for (s32 mip = 0; mip < SLOP_ART_MIPS; mip++)
	{
		for (s32 i = 0; i < w * h; i++)
		{
			const float *c = p->small[i];
			u8 index = 0;
			if (c[3] >= 0.5f)
			{
				float bestDistance = 1e9f;
				for (u8 k = 1; k < SLOP_ART_COLORS; k++)
				{
					const float dr = c[0] - palette[k][0], dg = c[1] - palette[k][1], db = c[2] - palette[k][2];
					const float d = dr * dr * 0.8f + dg * dg * 1.4f + db * db * 0.6f;
					if (d < bestDistance)
					{
						bestDistance = d;
						index = k;
					}
				}
			}
			p->index[mip][i] = index;
		}

		// Half size for the next one.
		const s32 nw = SLOP_MAX(w / 2, 4), nh = SLOP_MAX(h / 2, 4);
		for (s32 y = 0; y < nh; y++)
		{
			for (s32 x = 0; x < nw; x++)
			{
				float sum[4] = {0.0f, 0.0f, 0.0f, 0.0f};
				for (s32 k = 0; k < 4; k++)
				{
					const s32 sx = SLOP_MIN(x * w / nw + (k & 1), w - 1), sy = SLOP_MIN(y * h / nh + (k >> 1), h - 1);
					const float *c = p->small[sy * w + sx];
					for (s32 n = 0; n < 3; n++)
					{
						sum[n] += c[n] * c[3];
					}
					sum[3] += c[3];
				}
				float *out = p->small[y * nw + x];
				for (s32 n = 0; n < 3; n++)
				{
					out[n] = (sum[3] > 0.0f) ? sum[n] / sum[3] : 0.0f;
				}
				out[3] = (sum[3] >= 2.0f) ? 1.0f : 0.0f;
			}
		}
		w = nw;
		h = nh;
	}
}

// Whether the track that is being built has any use for it.
internal b32 Slop_TextureWanted(s32 texture)
{
	const struct SlopCourse *course = SlopCup_Course();
	return (texture < SLOP_TEX_SHARED) || ((texture >= course->firstTexture) && (texture <= course->lastTexture));
}

internal void Slop_PaintJob(void *context, s32 index)
{
	const enum SlopTexture texture = (enum SlopTexture)index;
	if (!Slop_TextureWanted(index))
	{
		return;
	}
	struct SlopPicture *p = &((struct SlopPicture *)context)[index];
	const size_t texels = SLOP_ART_MAX_SIZE * SLOP_ART_MAX_SIZE;
	p->px = malloc(texels * SLOP_FINE * SLOP_FINE * sizeof(*p->px));
	p->small = malloc(texels * sizeof(*p->small));
	p->index[0] = malloc(texels + texels / 4 + texels / 16);
	if ((p->px != NULL) && (p->small != NULL) && (p->index[0] != NULL))
	{
		const b32 sign =
		    ((texture >= SLOP_TEX_SIGN_SLOP) && (texture <= SLOP_TEX_SIGN_ARROW)) || ((texture >= SLOP_TEX_SECRET) && (texture <= SLOP_TEX_SIGN_WAY)) ||
		    ((texture >= SLOP_TEX_SIGN_EGG) && (texture <= SLOP_TEX_SIGN_BITES)) || (texture == SLOP_TEX_HUT_DOOR) || (texture >= SLOP_TEX_SIGN_OLGA);
		const b32 spray = (texture >= SLOP_TEX_SPRAY_0) && (texture < SLOP_TEX_SPRAY_0 + 8);
		const b32 cutOut = spray || (texture == SLOP_TEX_DROPS) || (texture == SLOP_TEX_LEAF) || (texture == SLOP_TEX_EYE) || (texture == SLOP_TEX_FOOTPRINT) ||
		                   (texture == SLOP_TEX_PEEK) || (texture == SLOP_TEX_BANNER) || (texture == SLOP_TEX_SHADE) || (texture == SLOP_TEX_BLADES) ||
		                   (texture == SLOP_TEX_SPILL) || ((texture >= SLOP_TEX_FENCE) && (texture < SLOP_TEX_SIGN_EGG)) ||
		                   ((texture > SLOP_TEX_GLASS) && (texture < SLOP_TEX_SIGN_OLGA));
		s_slopPicture = p;
		p->index[1] = p->index[0] + texels;
		p->index[2] = p->index[1] + texels / 4;
		p->clampU = sign || (cutOut && !spray && (texture != SLOP_TEX_FENCE)) || ((texture >= SLOP_TEX_SHORE_0) && (texture < SLOP_TEX_SHORE_0 + 16));
		p->clampV = sign || (cutOut && !spray) || (texture == SLOP_TEX_SHOULDER) || (texture == SLOP_TEX_GRASS_LIP) || (texture == SLOP_TEX_GIRDER) ||
		            (texture == SLOP_TEX_RAIL) || (texture == SLOP_TEX_FRET);
		Slop_PaintPicture(texture);
		Slop_FilterPicture();
		Slop_ReducePicture();
		for (s32 k = 1; (k < SLOP_ART_COLORS) && ((texture == SLOP_TEX_SHADE) || (texture == SLOP_TEX_SHINE)); k++)
		{
			p->clut[k] |= 0x8000; // blends
		}
	}
	free(p->px);
	free(p->small);
}

// Puts one size of a finished picture in the texture bank.
internal b32 Slop_StorePicture(struct SlopArtTexture *t, const struct SlopPicture *p, s32 mip)
{
	const s32 w = SLOP_MAX(p->w >> mip, 4), h = SLOP_MAX(p->h >> mip, 4);
	u16 *bank = NativeRenderer_LockTextureBank();
	if (!Slop_BankPlace(w, h, &t->page[mip], &t->u[mip], &t->v[mip]))
	{
		return false;
	}
	const s32 baseX = SLOP_PAGE_X(t->page[mip]);
	const s32 baseY = SLOP_PAGE_Y(t->page[mip]) + t->v[mip];
	for (s32 y = 0; y < h; y++)
	{
		for (s32 x = 0; x < w; x++)
		{
			const s32 tx = t->u[mip] + x;
			u16 *cell = &bank[(baseY + y) * VRAM_WIDTH + baseX + (tx >> 1)];
			const u32 shift = (u32)(tx & 1) * 8u;
			*cell = (u16)((*cell & ~(0xffu << shift)) | ((u32)p->index[mip][y * w + x] << shift));
		}
	}
	return true;
}

// They are stretched wide, and texels as large as that make it look like tiles.
internal b32 Slop_IsLiquid(s32 texture)
{
	switch (texture)
	{
	case SLOP_TEX_SLOP:
	case SLOP_TEX_GOOP:
	case SLOP_TEX_SHINE:
	case SLOP_TEX_DROPS:
	case SLOP_TEX_MOLTEN:
	case SLOP_TEX_HOT:
	case SLOP_TEX_SPILL:
	case SLOP_TEX_WATER:
	case SLOP_TEX_POOL:
	case SLOP_TEX_ACID:
	case SLOP_TEX_LAVA:
		return true;
	default:
		break;
	}
	return ((texture >= SLOP_TEX_STREAM_0) && (texture < SLOP_TEX_DEREK_END)) || ((texture >= SLOP_TEX_FALL_0) && (texture < SLOP_TEX_GLASS));
}

internal void Slop_StoreColors(s32 texture, const struct SlopPicture *p)
{
	struct SlopArtTexture *t = &s_slopArt.textures[texture];
	const s32 clutX = SLOP_ART_CLUT_COLUMN + (s_slopArt.clutCount & 3) * SLOP_ART_COLORS;
	const s32 clutY = s_slopArt.clutCount >> 2;
	s_slopArt.clutCount++;
	t->size[0] = (s16)p->w;
	t->size[1] = (s16)p->h;
	t->clut = (u16)((clutY << 6) | (clutX >> 4));
	memcpy(&NativeRenderer_LockTextureBank()[clutY * VRAM_WIDTH + clutX], p->clut, sizeof(p->clut));
	if (Slop_IsLiquid(texture))
	{
		NativeGpu_AddSmoothPicture(t->clut);
	}
}

// Before another track is built.
void SlopCup_ForgetTextures(void)
{
	memset(&s_slopArt, 0, sizeof(s_slopArt));
}

b32 SlopCup_PaintTextures(void)
{
	if (s_slopArt.painted)
	{
		return true;
	}
	struct SlopPicture *pictures = calloc(SLOP_TEX_COUNT, sizeof(*pictures));
	if (pictures == NULL)
	{
		return false;
	}
	Platform_RunJobs(Slop_PaintJob, pictures, SLOP_TEX_COUNT);
	b32 fits = SLOP_TEX_COUNT <= SLOP_ART_CLUT_ROWS * 4;
	NativeRenderer_LockTextureBank(); // nothing is being drawn from here on
	NativeGpu_ForgetSmoothPictures();
	for (s32 i = 0; i < SLOP_TEX_COUNT; i++)
	{
		if (pictures[i].index[0] != NULL)
		{
			Slop_StoreColors(i, &pictures[i]);
		}
	}
	const s32 pages = SLOP_ART_PAGES - ((SlopCup_Course()->mirror != NULL) ? SLOP_MIRROR_PAGES : 0);
	for (s32 page = 0; page < pages; page++)
	{
		s_slopArt.room[s_slopArt.roomCount++] = (struct SlopArtRoom){(s16)page, 0, 0, 256, 256};
	}
	for (s32 height = SLOP_ART_MAX_SIZE; height >= 4; height /= 2)
	{
		for (s32 i = 0; i < SLOP_TEX_COUNT * SLOP_ART_MIPS; i++)
		{
			const struct SlopPicture *p = &pictures[i / SLOP_ART_MIPS];
			const s32 mip = i % SLOP_ART_MIPS;
			if ((p->index[0] != NULL) && (SLOP_MAX(p->h >> mip, 4) == height))
			{
				fits = Slop_StorePicture(&s_slopArt.textures[i / SLOP_ART_MIPS], p, mip) && fits;
			}
		}
	}
	if (!fits)
	{
		Platform_LogError("[Slop Cup] The textures do not fit\n");
	}
	for (s32 i = 0; i < SLOP_TEX_COUNT; i++)
	{
		free(pictures[i].index[0]);
	}
	free(pictures);
	s_slopArt.painted = fits;
	return fits;
}

internal void Slop_WriteLayout(struct TextureLayout *layout, const struct SlopArtTexture *t, s32 mip, s32 nu, s32 nv, s32 tu, s32 tv)
{
	const b32 mirrored = nu < 0, turned = nv < 0;
	nu = mirrored ? -nu : nu;
	nv = turned ? -nv : nv;
	const s32 w = SLOP_MAX(t->size[0] >> mip, 4) / nu;
	const s32 h = SLOP_MAX(t->size[1] >> mip, 4) / nv;
	const s32 u0 = t->u[mip] + tu * w;
	const s32 top = t->v[mip] + tv * h, bottom = top + SLOP_MAX(h - 1, 0);
	const s32 v0 = turned ? bottom : top;
	const s32 far = u0 + SLOP_MAX(w - 1, 0);
	const s32 u1 = mirrored ? u0 : far;
	const s32 left = mirrored ? far : u0;
	const s32 v1 = turned ? top : bottom;
	layout->u0 = (u8)left;
	layout->v0 = (u8)v0;
	layout->u1 = (u8)u1;
	layout->v1 = (u8)v0;
	layout->u2 = (u8)left;
	layout->v2 = (u8)v1;
	layout->u3 = (u8)u1;
	layout->v3 = (u8)v1;
	layout->clut = t->clut;
	const s32 y = SLOP_PAGE_Y(t->page[mip]);
	layout->tpage = (u16)((SLOP_PAGE_X(t->page[mip]) >> 6) | ((y & 256) >> 4) | (1 << 7) | NATIVE_TPAGE_BANK(y >> 9)); // 8 bits a texel
	// The game draws a polygon with "adds a quarter" as a solid one, and those go to the
	// graphics card thousands at a time. One that might let something through goes alone.
	layout->tpage |= (t == &s_slopArt.textures[SLOP_TEX_SHADE]) ? 0 : ((t == &s_slopArt.textures[SLOP_TEX_SHINE]) ? 0x20 : 0x60);
}

internal u32 Slop_WindowKey(s32 what, s32 nu, s32 nv, s32 tu, s32 tv)
{
	const u32 seen = ((nu < 0) ? 0x80000000u : 0u) | ((nv < 0) ? 0x40000000u : 0u);
	return seen | ((u32)what << 16) | ((u32)((nu < 0) ? -nu : nu) << 12) | ((u32)((nv < 0) ? -nv : nv) << 8) | ((u32)tu << 4) | (u32)tv;
}

struct IconGroup4 *SlopCup_Texture(enum SlopTexture texture, s32 nu, s32 nv, s32 tu, s32 tv)
{
	const u32 key = Slop_WindowKey((s32)texture, nu, nv, tu, tv);
	for (s32 i = 0; i < s_slopArt.windowCount; i++)
	{
		if (s_slopArt.windows[i].key == key)
		{
			return s_slopArt.windows[i].icons;
		}
	}
	if (s_slopArt.windowCount >= SLOP_ART_WINDOWS)
	{
		return s_slopArt.windows[0].icons;
	}

	const struct SlopArtTexture *t = &s_slopArt.textures[texture];
	struct IconGroup4 *icons = SlopCup_Alloc(sizeof(*icons));
	Slop_WriteLayout(&icons->far, t, 2, nu, nv, tu, tv);
	Slop_WriteLayout(&icons->middle, t, 1, nu, nv, tu, tv);
	Slop_WriteLayout(&icons->near, t, 0, nu, nv, tu, tv);
	Slop_WriteLayout(&icons->mosaic, t, 0, nu, nv, tu, tv);
	s_slopArt.windows[s_slopArt.windowCount].key = key;
	s_slopArt.windows[s_slopArt.windowCount].icons = icons;
	s_slopArt.windowCount++;
	return icons;
}

internal void Slop_CloseAnimationList(void)
{
	*(u32 *)(s_slopArt.animList + s_slopArt.animBytes + s_slopArt.guestBytes) = (u32)s_slopArt.animList;
}

void *SlopCup_AnimatedTexture(enum SlopAnimation animation, s32 nu, s32 nv, s32 tu, s32 tv)
{
	local_persist const struct
	{
		u8 first, frames, skip;
	} kinds[SLOP_ANIM_COUNT] = {
	    {SLOP_TEX_STREAM_0, 16, 1}, {SLOP_TEX_SHORE_0, 16, 1},   {SLOP_TEX_BELT_0, 4, 0}, {SLOP_TEX_PAD_0, 2, 2},
	    {SLOP_TEX_LINE_0, 8, 1},    {SLOP_TEX_BLUE_PAD_0, 2, 2}, {SLOP_TEX_FALL_0, 8, 0}, {SLOP_TEX_SPRAY_0, 8, 0},
	};
	const u32 key = Slop_WindowKey((s32)animation, nu, nv, tu, tv);
	for (s32 i = 0; i < s_slopArt.animCount; i++)
	{
		if (s_slopArt.animKeys[i] == key)
		{
			return (void *)((u32)s_slopArt.animPtrs[i] | 1u);
		}
	}
	if (s_slopArt.animList == NULL)
	{
		s_slopArt.animList = SlopCup_Alloc(SLOP_ART_MAX_ANIM_WINDOWS * sizeof(struct SlopArtAnimHeader) + SLOP_ART_GUEST_BYTES + sizeof(u32));
	}
	if ((animation == SLOP_ANIM_BLUE_PAD) && (s_slopArt.blue == NULL))
	{
		s_slopArt.blue = SlopCup_Alloc(SLOP_ART_BLUE_FRAMES * sizeof(struct SlopArtBlue));
	}
	if (s_slopArt.animCount >= SLOP_ART_MAX_ANIM_WINDOWS)
	{
		return (void *)((u32)s_slopArt.animPtrs[0] | 1u);
	}

	struct AnimTex *anim = (struct AnimTex *)(s_slopArt.animList + s_slopArt.animBytes);
	struct IconGroup4 **frames = ANIMTEX_GETARRAY(anim);
	anim->numFrames = kinds[animation].frames;
	anim->frameSkip = kinds[animation].skip;
	anim->frameOffset = 0;
	anim->frameCurr = 0;
	for (s32 i = 0; i < kinds[animation].frames; i++)
	{
		frames[i] = SlopCup_Texture((enum SlopTexture)(kinds[animation].first + i), nu, nv, tu, tv);
	}
	anim->ptrActiveTex = (int *)frames[0];
	s_slopArt.animBytes += (u32)(sizeof(*anim) + (size_t)kinds[animation].frames * sizeof(frames[0]));
	Slop_CloseAnimationList();
	s_slopArt.animKeys[s_slopArt.animCount] = key;
	s_slopArt.animPtrs[s_slopArt.animCount] = anim;
	s_slopArt.animCount++;
	return (void *)((u32)anim | 1u);
}

// ---------------------------------------------------------------- what flows

// Pictures whose tile is there twice each way: a window on them can start anywhere.
struct SlopFlowPlan
{
	u8 texture;
	float u, v;       // tiles a second
	float sway, pace; // how far its corners stray, in tiles, and how many times a second
};

global_variable const struct SlopFlowPlan s_slopFlow[] = {
    {SLOP_TEX_GOOP, 0.013f, 0.047f, 0.035f, 0.11f},  {SLOP_TEX_MOLTEN, 0.018f, 0.055f, 0.045f, 0.13f}, {SLOP_TEX_WATER, 0.031f, 0.043f, 0.040f, 0.19f},
    {SLOP_TEX_POOL, -0.022f, 0.030f, 0.045f, 0.21f}, {SLOP_TEX_ACID, 0.019f, 0.052f, 0.045f, 0.17f},   {SLOP_TEX_LAVA, 0.018f, 0.055f, 0.045f, 0.13f},
};

internal const struct SlopFlowPlan *Slop_FlowOf(s32 texture)
{
	for (s32 i = 0; i < (s32)len(s_slopFlow); i++)
	{
		if ((s32)s_slopFlow[i].texture == texture)
		{
			return &s_slopFlow[i];
		}
	}
	return NULL;
}

struct IconGroup4 *SlopCup_FlowingTexture(enum SlopTexture texture, s32 nu, s32 nv, s32 tu, s32 tv)
{
	for (s32 i = 0; i < s_slopArt.flowCount; i++)
	{
		const struct SlopArtFlow *f = &s_slopArt.flow[i];
		if (((s32)f->texture == (s32)texture) && (f->nu == nu) && (f->nv == nv) && (f->tu == tu) && (f->tv == tv))
		{
			return f->icons;
		}
	}
	if ((Slop_FlowOf((s32)texture) == NULL) || (s_slopArt.flowCount >= SLOP_ART_FLOWS))
	{
		return SlopCup_Texture(texture, nu * 2, nv * 2, tu, tv);
	}
	const struct SlopArtTexture *t = &s_slopArt.textures[texture];
	struct IconGroup4 *icons = SlopCup_Alloc(sizeof(*icons));
	Slop_WriteLayout(&icons->far, t, 2, nu * 2, nv * 2, tu, tv);
	Slop_WriteLayout(&icons->middle, t, 1, nu * 2, nv * 2, tu, tv);
	Slop_WriteLayout(&icons->near, t, 0, nu * 2, nv * 2, tu, tv);
	icons->mosaic = icons->near;
	s_slopArt.flow[s_slopArt.flowCount++] =
	    (struct SlopArtFlow){.icons = icons, .texture = (u8)texture, .nu = (u8)nu, .nv = (u8)nv, .tu = (u8)tu, .tv = (u8)tv};
	return icons;
}

// Where in its picture a window's corner is. Each corner of the tiles strays on its own, the
// same one the same way wherever it is seen, so that windows next to each other stay joined.
internal void Slop_FlowLayout(struct TextureLayout *layout, const struct SlopArtFlow *f, const struct SlopFlowPlan *plan, s32 mip, float seconds)
{
	const struct SlopArtTexture *t = &s_slopArt.textures[f->texture];
	const float tile = (float)(t->size[0] >> (mip + 1)), turn = 6.2831853f;
	const float wide = tile / (float)f->nu, high = tile / (float)f->nv;
	float u = (float)f->tu * wide + tile * (seconds * plan->u - floorf(seconds * plan->u)),
	      v = (float)f->tv * high + tile * (seconds * plan->v - floorf(seconds * plan->v));
	// Not so near its edge that a corner could stray over it.
	const float margin = tile * plan->sway + 1.0f;
	const b32 sways = (f->nu > 1) && (f->nv > 1);
	u = fmodf(u, tile);
	v = fmodf(v, tile);
	u += (sways && (u < margin)) ? tile : 0.0f;
	v += (sways && (v < margin)) ? tile : 0.0f;
	u8 *at[4][2] = {{&layout->u0, &layout->v0}, {&layout->u1, &layout->v1}, {&layout->u2, &layout->v2}, {&layout->u3, &layout->v3}};
	for (s32 k = 0; k < 4; k++)
	{
		const s32 right = k & 1, low = k >> 1;
		float x = u + (float)right * wide, y = v + (float)low * high;
		if (sways)
		{
			const float cu = (float)((f->tu + right) % f->nu) / (float)f->nu, cv = (float)((f->tv + low) % f->nv) / (float)f->nv;
			x += tile * plan->sway * sinf(turn * (seconds * plan->pace + cv + 0.37f * cu));
			y += tile * plan->sway * sinf(turn * (seconds * plan->pace * 0.83f + cu + 0.61f * cv));
		}
		const s32 most = (s32)(tile * 2.0f) - 1;
		// (Nothing that flows shows its texels: what lies between two of them is mixed, and
		// one window ends exactly where the next one begins.)
		*at[k][0] = (u8)(t->u[mip] + SLOP_MIN(SLOP_MAX((s32)(x + 0.5f), 0), most));
		*at[k][1] = (u8)(t->v[mip] + SLOP_MIN(SLOP_MAX((s32)(y + 0.5f), 0), most));
	}
}

void SlopCup_MoveTextures(float seconds)
{
	for (s32 i = 0; i < s_slopArt.flowCount; i++)
	{
		const struct SlopArtFlow *f = &s_slopArt.flow[i];
		const struct SlopFlowPlan *plan = Slop_FlowOf(f->texture);
		Slop_FlowLayout(&f->icons->far, f, plan, 2, seconds);
		Slop_FlowLayout(&f->icons->middle, f, plan, 1, seconds);
		Slop_FlowLayout(&f->icons->near, f, plan, 0, seconds);
		f->icons->mosaic = f->icons->near;
	}
}

struct TextureLayout *SlopCup_ShinePicture(void)
{
	Slop_WriteLayout(&s_slopArt.shine, &s_slopArt.textures[SLOP_TEX_SHINE], 0, 1, 1, 0, 0);
	return &s_slopArt.shine;
}

const struct TextureLayout *SlopCup_DropPicture(s32 tile)
{
	struct TextureLayout *layout = &s_slopArt.drops[tile];
	if (layout->clut == 0)
	{
		const struct SlopArtTexture *t = &s_slopArt.textures[SLOP_TEX_DROPS];
		if (tile < SLOP_DROP_TILE_RING)
		{
			Slop_WriteLayout(layout, t, 0, 4, 4, tile & 1, tile >> 1);
		}
		else
		{
			Slop_WriteLayout(layout, t, 0, 2, 2, 1, tile - SLOP_DROP_TILE_RING);
		}
	}
	return layout;
}

struct AnimTex *SlopCup_AnimationList(void)
{
	return (struct AnimTex *)s_slopArt.animList;
}

void SlopCup_ForgetGuestAnimations(void)
{
	s_slopArt.guestBytes = 0;
	s_slopArt.guestCount = 0;
	s_slopArt.blueCount = 0;
	Slop_CloseAnimationList();
}

void *SlopCup_GuestAnimation(const void *tex)
{
	const struct AnimTex *from = (const struct AnimTex *)((u32)tex & ~1u);
	if (((u32)tex & 1u) == 0)
	{
		return NULL;
	}
	for (s32 i = 0; i < s_slopArt.guestCount; i++)
	{
		if (s_slopArt.guests[i] == from)
		{
			return (void *)((u32)s_slopArt.guestPtrs[i] | 1u);
		}
	}
	if ((from->numFrames < 1) || (from->numFrames > 64) || (s_slopArt.guestCount >= SLOP_ART_MAX_GUESTS))
	{
		return NULL;
	}
	const u32 bytes = (u32)(sizeof(*from) + (size_t)from->numFrames * sizeof(struct IconGroup4 *));
	if (s_slopArt.guestBytes + bytes > SLOP_ART_GUEST_BYTES)
	{
		return NULL;
	}
	struct AnimTex *to = (struct AnimTex *)(s_slopArt.animList + s_slopArt.animBytes + s_slopArt.guestBytes);
	memcpy(to, from, bytes);
	s_slopArt.guestBytes += bytes;
	s_slopArt.guests[s_slopArt.guestCount] = from;
	s_slopArt.guestPtrs[s_slopArt.guestCount++] = to;
	Slop_CloseAnimationList();
	return (void *)((u32)to | 1u);
}

internal struct TextureLayout Slop_Bluer(struct TextureLayout layout)
{
	layout.tpage |= NATIVE_TPAGE_FLAG_TINT_BLUE;
	return layout;
}

// A picture in blue, with everything it consists of. NULL when there is no room.
internal struct IconGroup4 *Slop_BlueIcons(const struct IconGroup4 *own)
{
	if ((own == NULL) || (s_slopArt.blue == NULL) || (s_slopArt.blueCount >= SLOP_ART_BLUE_FRAMES))
	{
		return NULL;
	}
	struct SlopArtBlue *blue = &s_slopArt.blue[s_slopArt.blueCount++];
	blue->icons.far = Slop_Bluer(own->far);
	blue->icons.middle = Slop_Bluer(own->middle);
	blue->icons.near = Slop_Bluer(own->near);
	// The last one is a texture or, at its start, the address of the pieces.
	const struct TextureLayout *piece = DrawLevelOvr1P_PiecesOf(&own->far);
	blue->pieces = piece != NULL;
	if (piece == NULL)
	{
		blue->icons.mosaic = Slop_Bluer(own->mosaic);
		return &blue->icons;
	}
	for (s32 i = 0; i < SLOP_ART_PIECES; i++)
	{
		blue->piece[i] = Slop_Bluer(piece[i]);
	}
	const u32 first = (u32)&blue->piece[0];
	memcpy(&blue->icons.mosaic, &first, sizeof(first));
	return &blue->icons;
}

// The last word of a texture of ours is never an address, but for the blue ones made of
// pieces. Without this it can be taken for one, and the texture for something else.
b32 SlopCup_IsPlainTexture(const void *slot)
{
	if (!SlopCup_OwnsSpan((u32)slot, sizeof(u32)))
	{
		return false;
	}
	const u32 at = (u32)slot - (u32)s_slopArt.blue;
	return (s_slopArt.blue == NULL) || ((u32)slot < (u32)s_slopArt.blue) || (at >= SLOP_ART_BLUE_FRAMES * sizeof(struct SlopArtBlue)) ||
	       !s_slopArt.blue[at / sizeof(struct SlopArtBlue)].pieces;
}

// The picture that stands for a texture from afar. There the game does not look whether it moves.
const void *SlopCup_StillTexture(const void *tex)
{
	const struct AnimTex *anim = (const struct AnimTex *)((u32)tex & ~1u);
	return (((u32)tex & 1u) == 0) ? tex : (const void *)(ANIMTEX_GETARRAY(anim))[0];
}

// The same moving texture, but blue. NULL when there is no room.
void *SlopCup_BlueGuest(const void *tex)
{
	struct AnimTex *from = (struct AnimTex *)((u32)tex & ~1u);
	if (((u32)tex & 1u) == 0)
	{
		return NULL;
	}
	const s32 known = s_slopArt.guestCount;
	struct AnimTex *to = (struct AnimTex *)((u32)SlopCup_GuestAnimation(tex) & ~1u);
	if ((to == NULL) || (s_slopArt.guestCount == known))
	{
		return (to != NULL) ? (void *)((u32)to | 1u) : NULL;
	}
	struct IconGroup4 **frames = ANIMTEX_GETARRAY(to), **was = ANIMTEX_GETARRAY(from);
	for (s32 i = 0; i < to->numFrames; i++)
	{
		frames[i] = Slop_BlueIcons(was[i]);
		if (frames[i] == NULL)
		{
			return NULL;
		}
	}
	to->ptrActiveTex = (int *)frames[0];
	return (void *)((u32)to | 1u);
}

#endif
