#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: the third track's own pictures. A jungle island: sand and black rock,
// bamboo and palm straw, an old temple, and a guitar. Whatever people have painted
// or woven there has an egg in it somewhere. The brushes are in SlopCupArt.c.

#if defined(CTR_NATIVE)

global_variable const struct SlopRgb s_slopLeaves[5] = {
    {0.03f, 0.15f, 0.10f}, {0.06f, 0.30f, 0.13f}, {0.16f, 0.50f, 0.15f}, {0.40f, 0.70f, 0.18f}, {0.74f, 0.88f, 0.34f}};
global_variable const struct SlopRgb s_slopSpruce[5] = {
    {0.44f, 0.24f, 0.10f}, {0.72f, 0.46f, 0.20f}, {0.90f, 0.66f, 0.34f}, {0.98f, 0.80f, 0.48f}, {1.00f, 0.92f, 0.68f}};
global_variable const struct SlopRgb s_slopRedwood[5] = {
    {0.13f, 0.05f, 0.06f}, {0.30f, 0.11f, 0.08f}, {0.50f, 0.21f, 0.11f}, {0.68f, 0.33f, 0.16f}, {0.88f, 0.54f, 0.28f}};
global_variable const struct SlopRgb s_slopCanes[5] = {
    {0.26f, 0.15f, 0.06f}, {0.50f, 0.33f, 0.12f}, {0.74f, 0.55f, 0.22f}, {0.90f, 0.74f, 0.36f}, {0.99f, 0.90f, 0.60f}};
global_variable const struct SlopRgb s_slopStone[5] = {
    {0.17f, 0.13f, 0.15f}, {0.30f, 0.24f, 0.25f}, {0.44f, 0.36f, 0.34f}, {0.60f, 0.50f, 0.44f}, {0.78f, 0.69f, 0.60f}};
global_variable const struct SlopRgb s_slopSandstone[5] = {
    {0.24f, 0.21f, 0.18f}, {0.42f, 0.37f, 0.30f}, {0.61f, 0.54f, 0.42f}, {0.78f, 0.70f, 0.54f}, {0.94f, 0.88f, 0.72f}};
global_variable const struct SlopRgb s_slopSands[5] = {
    {0.50f, 0.31f, 0.18f}, {0.70f, 0.48f, 0.27f}, {0.86f, 0.66f, 0.40f}, {0.96f, 0.80f, 0.54f}, {1.00f, 0.92f, 0.72f}};
global_variable const struct SlopRgb s_slopPurples[5] = {
    {0.09f, 0.04f, 0.14f}, {0.22f, 0.08f, 0.31f}, {0.40f, 0.15f, 0.50f}, {0.62f, 0.32f, 0.72f}, {0.92f, 0.76f, 0.98f}};
global_variable const struct SlopRgb s_slopWaters[6] = {{0.02f, 0.26f, 0.42f}, {0.04f, 0.40f, 0.54f}, {0.09f, 0.56f, 0.64f},
                                                        {0.24f, 0.72f, 0.74f}, {0.60f, 0.90f, 0.86f}, {1.00f, 1.00f, 0.96f}};

// How far inside an egg-shaped thing a point is: 1 in the middle, 0 at the rim.
internal float Slop_PlumpAt(float dx, float dy, float wide, float high)
{
	// Narrow at the top.
	const float girth = wide * (0.80f + 0.34f * dy / high), d = sqrtf(dx * dx / (girth * girth) + dy * dy / (high * high));
	return 1.0f - d;
}

internal struct SlopRgb Slop_AubergineColor(float dx, float dy, float wide, float in)
{
	struct SlopRgb c = Slop_Ramp(s_slopPurples, 5, 0.16f + 0.40f * sqrtf(Slop_Clamp(in, 0.0f, 1.0f)) - 0.18f * dx / wide);
	const float shine = Slop_Step(0.17f, 0.06f, fabsf(dx / wide + 0.42f)) * Slop_Step(0.9f, 0.4f, fabsf(dy / wide));
	return Slop_Mix(c, s_slopPurples[4], shine * 0.85f);
}

// Moss and short grass in the shade of bigger things.
internal struct SlopRgb Slop_LawnColor(float u, float v, s32 seed)
{
	struct SlopRgb c = Slop_GrassColor(u, v, seed);
	const float wet = Slop_Step(0.42f, 0.70f, Slop_Cloud(u, v, 3, 3, 3, seed + 31));
	c = Slop_Mix(c, Slop_Rgb(0.08f, 0.40f, 0.20f), 0.30f + wet * 0.30f);
	return Slop_Scale(c, 0.98f);
}

internal void Slop_PaintLawn(s32 variant)
{
	local_persist const struct SlopRgb petal[4] = {{0.98f, 0.30f, 0.42f}, {1.00f, 0.95f, 0.84f}, {1.00f, 0.58f, 0.16f}, {0.86f, 0.36f, 0.86f}};
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		// The rim is the same on both, so that they can lie side by side.
		const float in = Slop_Inside(u, v, 0.16f);
		struct SlopRgb c = Slop_Mix(Slop_LawnColor(u, v, 1810), Slop_LawnColor(u, v, 1840 + variant * 30), in);
		// Broad leaves, each plant a star of them.
		for (s32 k = 0; k < 2; k++)
		{
			const s32 cells = 5 + k * 3;
			const float fx = u * (float)cells, fy = v * (float)cells;
			const s32 cx = (s32)fx, cy = (s32)fy;
			if ((in <= 0.0f) || (Slop_Hash(cx, cy, 1861 + variant * 7 + k) > 0.46f))
			{
				continue;
			}
			const float dx = fx - (float)cx - 0.5f, dy = fy - (float)cy - 0.5f, d = sqrtf(dx * dx + dy * dy);
			const float turn = atan2f(dy, dx) * 1.1141f + 6.2832f * Slop_Hash(cx, cy, 1863 + k); // seven round
			const float leaf = fabsf(fmodf(turn + 31.0f, 1.0f) - 0.5f) * 2.0f, reach = 0.30f + 0.16f * Slop_Hash(cx, cy, 1865);
			const float width = 0.82f * sinf(Slop_Clamp(d / reach, 0.0f, 1.0f) * 3.1416f);
			c = Slop_Scale(c, 1.0f - 0.34f * in * Slop_Step(reach * 1.15f, reach * 0.5f, d));
			if ((d < reach) && (leaf < width))
			{
				const struct SlopRgb own = Slop_Ramp(s_slopLeaves, 5, 0.34f + 0.30f * d / reach + ((leaf < 0.10f) ? 0.22f : -0.12f * leaf) - 0.10f * dy);
				c = Slop_Mix(c, own, in * Slop_Step(width, width * 0.86f, leaf));
			}
		}
		for (s32 k = 0; k < 2; k++)
		{
			const s32 cells = 9 + k * 4;
			const float fx = u * (float)cells, fy = v * (float)cells;
			const s32 cx = (s32)fx, cy = (s32)fy;
			// Flowers come in drifts.
			if (Slop_Hash(cx, cy, 1901 + variant * 7 + k) > 0.02f + 0.40f * Slop_Step(0.52f, 0.76f, Slop_Cloud(u, v, 4, 4, 2, 1911 + variant)))
			{
				continue;
			}
			const float dx = fx - (float)cx - 0.4f - 0.2f * Slop_Hash(cx, cy, 1903 + k), dy = fy - (float)cy - 0.4f - 0.2f * Slop_Hash(cx, cy, 1905 + k);
			const float d = sqrtf(dx * dx + dy * dy), size = 0.24f + 0.10f * Slop_Hash(cx, cy, 1907);
			const struct SlopRgb own = petal[(s32)(Slop_Hash(cx / 3, cy / 3, 1909 + variant + k) * 3.99f)];
			const float star = 0.72f + 0.28f * cosf(atan2f(dy, dx) * 5.0f + (float)cx);
			c = Slop_Mix(c, Slop_Rgb(0.03f, 0.13f, 0.08f), 0.5f * Slop_Step(size * 1.6f, size * 0.9f, d) * in);
			c = Slop_Mix(c, Slop_Scale(own, 0.72f + 0.34f * d / size), Slop_Step(size * star, size * star * 0.84f, d) * in);
			c = Slop_Mix(c, Slop_Rgb(1.00f, 0.86f, 0.24f), Slop_Step(size * 0.30f, size * 0.20f, d) * in);
		}
		Slop_Put(ix, iy, c);
	}
}

// Half a road: from the jungle on the left to the row of white egg stones down the
// middle, which show pilgrims the way.
internal void Slop_PaintPath(s32 variant)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float in = Slop_Inside(v, 0.5f, 0.14f);
		const s32 seed = 1950 + variant * 40;
		const float broad = Slop_Lerp(Slop_Cloud(u, v, 3, 3, 3, 1941), Slop_Cloud(u, v, 3, 3, 3, seed), in);
		const float grain = Slop_Cloud(u, v, 40, 40, 2, 1943), ripple = Slop_Cloud(u, v, 5, 14, 2, 1945);
		// Trodden, and paler where everybody walks.
		const float worn = Slop_Step(0.38f, 0.10f, fabsf(u - 0.56f));
		struct SlopRgb c = Slop_Ramp(s_slopSands, 5, 0.12f + broad * 0.42f + (grain - 0.5f) * 0.20f + (ripple - 0.5f) * 0.26f + worn * 0.22f);
		// Red earth shows through in places.
		c = Slop_Mix(c, Slop_Rgb(0.60f, 0.30f, 0.17f), 0.55f * Slop_Step(0.54f, 0.74f, Slop_Cloud(u, v, 4, 3, 3, 1947)) * (1.0f - 0.6f * worn));
		c = Slop_Scale(c, 0.86f);
		// Dry leaves blown to the side, and a few shells.
		for (s32 k = 0; k < 2; k++)
		{
			const s32 cells = 11 + k * 6;
			const float fx = u * (float)cells, fy = v * (float)cells;
			const s32 cx = (s32)fx, cy = (s32)fy;
			const float turn = 6.2832f * Slop_Hash(cx, cy, 1951 + k), tone = Slop_Hash(cx, cy, 1953 + k), ca = cosf(turn), sa = sinf(turn);
			if (Slop_Hash(cx, cy, 1949 + k + variant * 3) > 0.42f * Slop_Step(0.46f, 0.10f, u) + 0.05f)
			{
				continue;
			}
			const float dx = fx - (float)cx - 0.5f, dy = fy - (float)cy - 0.5f, along = dx * ca + dy * sa, side = dy * ca - dx * sa;
			const float wide = 0.17f * (1.0f - along * along * 5.0f);
			if ((float)cx + 0.5f > 0.50f * (float)cells)
			{
				// A shell: a pale fan.
				const float d = sqrtf(dx * dx + dy * dy) / 0.17f;
				const struct SlopRgb shell = {1.0f, 0.84f, 0.76f};
				c = Slop_Scale(c, 1.0f - 0.35f * Slop_Step(1.7f, 1.0f, d));
				c = Slop_Mix(c, Slop_Scale(shell, 0.82f + 0.2f * cosf(atan2f(side, along) * 9.0f)), Slop_Step(1.0f, 0.84f, d));
				continue;
			}
			c = Slop_Scale(c, 1.0f - 0.36f * Slop_Step(1.9f, 0.9f, fabsf(side - 0.03f) / SLOP_MAX(wide, 0.01f)) * ((fabsf(along) < 0.44f) ? 1.0f : 0.0f));
			if (fabsf(side) < wide)
			{
				const struct SlopRgb leaf =
				    (tone < 0.5f) ? Slop_Rgb(0.76f, 0.44f, 0.14f) : ((tone < 0.8f) ? Slop_Rgb(0.60f, 0.24f, 0.10f) : Slop_Rgb(0.52f, 0.58f, 0.18f));
				c = Slop_Scale(leaf, (fabsf(side) < 0.025f) ? 1.35f : ((side > 0.0f) ? 1.08f : 0.86f));
			}
		}
		// The stones, set in the ground.
		{
			const float row = v * 3.0f, dy = (row - floorf(row) - 0.5f) / 3.0f, dx = 1.0f - u;
			const float in2 = Slop_PlumpAt(dx, dy, 0.092f, 0.118f);
			c = Slop_Scale(c, 1.0f - 0.42f * Slop_Step(-0.30f, 0.0f, in2));
			if (in2 > 0.0f)
			{
				const float tone = 0.74f + 0.30f * Slop_Step(0.0f, 0.42f, in2) - 0.9f * dy + 0.20f * (Slop_Cloud(u, v, 24, 24, 2, 1961) - 0.5f);
				c = Slop_Mix(Slop_Scale(Slop_Rgb(0.88f, 0.85f, 0.77f), tone), Slop_Rgb(0.44f, 0.46f, 0.28f),
				             0.5f * Slop_Step(0.60f, 0.76f, Slop_Cloud(u, v, 9, 9, 2, 1963)));
			}
		}
		// The jungle creeps in.
		const float ragged = 0.11f * (Slop_Cloud(u, v, 18, 18, 3, 1955) - 0.5f) + 0.09f * (Slop_Cloud(u, v, 4, 5, 2, 1957) - 0.5f), verge = 0.085f - u + ragged;
		c = Slop_Scale(c, 1.0f - 0.40f * Slop_Step(-0.045f, 0.0f, verge));
		if (verge > 0.0f)
		{
			c = Slop_Scale(Slop_LawnColor(u, v, 1810), 0.74f + 0.36f * Slop_Step(0.0f, 0.05f, verge));
		}
		Slop_Put(ix, iy, c);
	}
}

// Black rock that once ran down here glowing, and what has grown on it since.
internal void Slop_PaintBasalt(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float bend = 0.05f * (Slop_Cloud(u, v, 5, 5, 2, 2001) - 0.5f);
		float own;
		const float crack = Slop_PlateEdge(u + bend, v - bend, 5, 5, 2011, &own);
		const float broad = Slop_Cloud(u, v, 3, 3, 3, 2003), pore = Slop_Cloud(u, v, 44, 44, 2, 2005), fold = Slop_Cloud(u, v, 7, 16, 3, 2007);
		// Each lump is lit from above.
		struct SlopRgb c =
		    Slop_Ramp(s_slopStone, 5, 0.12f + 0.32f * broad + 0.24f * own + 0.40f * (fold - 0.5f) + 0.26f * (pore - 0.5f) + 0.9f * SLOP_MIN(crack, 0.16f));
		c = Slop_Scale(c, 1.0f - 0.60f * Slop_Step(0.055f, 0.006f, crack));
		c = Slop_Scale(c, 1.0f - 0.34f * Slop_Step(0.70f, 0.84f, pore));
		// Moss on the tops, thickest near the cracks.
		const float green = Slop_Cloud(u, v, 4, 4, 3, 2013) + 0.10f * (Slop_Cloud(u, v, 30, 30, 2, 2015) - 0.5f) + 0.10f * Slop_Step(0.12f, 0.0f, crack);
		const float moss = Slop_Step(0.50f, 0.62f, green);
		c = Slop_Scale(c, 1.0f - 0.35f * moss * Slop_Step(0.66f, 0.54f, green));
		c = Slop_Mix(c, Slop_Ramp(s_slopLeaves, 5, 0.16f + 0.62f * Slop_Cloud(u, v, 34, 34, 2, 2017)), moss * 0.88f);
		Slop_Put(ix, iy, c);
	}
}

// The floor of the old temple: big slabs, none quite level, some with a snake or an
// egg cut into them.
internal void Slop_PaintSlabs(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float bend = 0.010f * (Slop_Cloud(u, v, 8, 8, 2, 2301) - 0.5f);
		const float row = (v + bend) * 3.0f;
		const s32 r = (s32)floorf(row);
		// Two, three and two stones to a row, and never joint over joint.
		const s32 r3 = Slop_Mod(r, 3), many = (r3 == 1) ? 3 : 2;
		const float at = (u + bend) * (float)many + ((r3 == 2) ? 0.42f : 0.0f);
		const s32 k = Slop_Mod((s32)floorf(at), many);
		const float px = at - floorf(at), py = row - floorf(row), wide = 1.0f / (float)many;
		const float ex = SLOP_MIN(px, 1.0f - px) * wide, ey = SLOP_MIN(py, 1.0f - py) / 3.0f, chip = 0.012f * Slop_Cloud(u, v, 22, 22, 2, 2303);
		// Round corners.
		const float cx = SLOP_MAX(0.030f - ex, 0.0f), cy = SLOP_MAX(0.030f - ey, 0.0f),
		            edge = ((cx > 0.0f) && (cy > 0.0f)) ? 0.030f - hypotf(cx, cy) : SLOP_MIN(ex, ey);
		const float own = Slop_Hash(k, r3, 2305), broad = Slop_Cloud(u, v, 5, 5, 3, 2307), grain = Slop_Cloud(u, v, 48, 48, 2, 2309);
		struct SlopRgb c = Slop_Ramp(s_slopSandstone, 5, 0.34f + 0.26f * own + 0.34f * (broad - 0.5f) + 0.20f * (grain - 0.5f));
		c = Slop_Mix(c, Slop_Rgb(0.46f, 0.52f, 0.36f), 0.42f * Slop_Step(0.52f, 0.76f, Slop_Cloud(u, v, 4, 4, 3, 2311)));
		// Bevelled: light at the far edge, dark at the near one.
		const float rim = Slop_Step(0.030f, 0.012f, edge - chip);
		c = Slop_Scale(c, 1.0f + rim * ((py * 0.6f + px * 0.4f < 0.5f) ? 0.24f : -0.30f));
		// What is cut into them.
		const float gx = (px - 0.5f) * wide, gy = (py - 0.5f) / 3.0f;
		float cut = 0.0f;
		if ((r3 == 0) && (k == 1))
		{
			// A snake, rolled up.
			const float d = hypotf(gx, gy * 1.15f), a = atan2f(gy, gx) / 6.2832f + 0.5f, turn = d / 0.036f - a;
			cut = ((d < 0.122f) && (d > 0.012f)) ? Slop_Step(0.30f, 0.16f, fabsf(turn - floorf(turn) - 0.5f)) : 0.0f;
			cut = 1.0f * cut;
		}
		else if ((r3 == 2) && (k == 0))
		{
			// The egg, with light coming off it.
			const float in = Slop_PlumpAt(gx, gy, 0.058f, 0.074f), d = hypotf(gx, gy), a = atan2f(gy, gx) * 12.0f / 6.2832f;
			cut = Slop_Step(0.20f, 0.12f, fabsf(in - 0.10f));
			cut = SLOP_MAX(cut, ((d > 0.094f) && (d < 0.134f)) ? Slop_Step(0.22f, 0.14f, fabsf(a - floorf(a) - 0.5f)) : 0.0f);
		}
		c = Slop_Scale(c, 1.0f - 0.46f * cut);
		// Moss in the joints.
		const float moss = Slop_Step(0.026f, 0.010f, edge - chip * 1.4f * Slop_Step(0.35f, 0.7f, Slop_Cloud(u, v, 6, 6, 2, 2313)));
		c = Slop_Scale(c, 1.0f - 0.55f * Slop_Step(0.012f, 0.004f, edge));
		c = Slop_Mix(c, Slop_Ramp(s_slopLeaves, 5, 0.12f + 0.55f * Slop_Cloud(u, v, 40, 40, 2, 2315)), 0.85f * moss);
		Slop_Put(ix, iy, c);
	}
}

// Sand where the waves have been.
internal void Slop_PaintBeach(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float wave = 0.5f + 0.5f * sinf(6.2832f * (v * 5.0f + 0.35f * Slop_Cloud(u, v, 3, 3, 2, 2321) * 3.0f));
		struct SlopRgb c = Slop_Ramp(
		    s_slopSands, 5, 0.52f + 0.26f * (Slop_Cloud(u, v, 3, 3, 3, 2323) - 0.3f) + 0.10f * wave + 0.12f * (Slop_Cloud(u, v, 30, 30, 1, 2325) - 0.5f));
		for (s32 k = 0; k < 9; k++)
		{
			float dx = u - Slop_Hash(k, 1, 2327), dy = v - Slop_Hash(k, 2, 2327);
			dx -= floorf(dx + 0.5f);
			dy -= floorf(dy + 0.5f);
			const float d = hypotf(dx, dy) / (0.016f + 0.012f * Slop_Hash(k, 3, 2327));
			c = Slop_Scale(c, 1.0f - 0.30f * Slop_Step(1.8f, 1.0f, d));
			c = Slop_Mix(c, (k & 1) ? Slop_Rgb(1.0f, 0.95f, 0.88f) : Slop_Rgb(0.98f, 0.66f, 0.54f), Slop_Step(1.0f, 0.8f, d));
		}
		Slop_Put(ix, iy, c);
	}
}

// Leaves as big as a kart. Darker underneath, and here and there something in bloom.
internal void Slop_PaintJungle(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_Scale(s_slopLeaves[0], 0.40f + 0.5f * Slop_Cloud(u, v, 6, 6, 2, 2031));
		for (s32 k = 0; k < 3; k++)
		{
			// Every leaf lies a little off its place, so look at the neighbours' too.
			const s32 cells = 4 + k;
			const float fx = u * (float)cells, fy = v * (float)cells;
			float best = -1.0f;
			struct SlopRgb leaf = c;
			for (s32 n = 0; n < 9; n++)
			{
				const s32 cx = (s32)fx + n % 3 - 1, cy = (s32)fy + n / 3 - 1, hx = Slop_Mod(cx, cells), hy = Slop_Mod(cy, cells);
				// They hang, more or less.
				const float turn = 1.5708f + 2.4f * (Slop_Hash(hx, hy, 2033 + k) - 0.5f), ca = cosf(turn), sa = sinf(turn), top = Slop_Hash(hx, hy, 2039 + k);
				const float dx = fx - (float)cx - 0.15f - 0.7f * Slop_Hash(hx, hy, 2041 + k), dy = fy - (float)cy - 0.15f - 0.7f * Slop_Hash(hx, hy, 2043 + k);
				const float along = (dx * ca + dy * sa) / 0.80f, side = dy * ca - dx * sa, across = fabsf(side);
				// Heart shaped, and slit between the veins.
				const float width = 0.44f * sqrtf(Slop_Clamp((along + 0.72f) * 3.2f, 0.0f, 1.0f)) * Slop_Clamp(1.0f - along * 1.25f, 0.0f, 1.0f) *
				                    ((top > 0.45f) ? (1.0f - 0.40f * Slop_Step(0.62f, 0.90f, 0.5f + 0.5f * sinf((along + across * 0.8f) * 22.0f))) : 1.0f);
				if ((along > -0.72f) && (across < width) && (top > best))
				{
					best = top;
					const float vein = fabsf(sinf((along - across * 0.9f) * 9.0f));
					const float light = 0.08f + 0.16f * (float)k + 0.26f * top + ((side > 0.0f) ? 0.10f : 0.0f) - 0.12f * along;
					leaf = Slop_Scale(Slop_Ramp(s_slopLeaves, 5, light),
					                  (across < 0.030f) ? 1.35f : ((across > width - 0.05f) ? 0.72f : ((vein < 0.12f) ? 1.16f : 1.0f)));
				}
				if ((k == 2) && (Slop_Hash(hx, hy, 2037) < 0.10f))
				{
					const float d = hypotf(dx, dy), star = 0.30f + 0.10f * cosf(5.0f * atan2f(dy, dx));
					if (d < star)
					{
						best = 2.0f;
						leaf = (d < 0.08f) ? Slop_Rgb(1.0f, 0.86f, 0.24f)
						                   : Slop_Scale((hx & 1) ? Slop_Rgb(0.98f, 0.28f, 0.40f) : Slop_Rgb(1.0f, 0.62f, 0.20f), 0.70f + d);
					}
				}
			}
			c = leaf;
		}
		Slop_Put(ix, iy, c);
	}
}

// Canes side by side, tied together above and below.
internal struct SlopRgb Slop_BambooColor(float u, float v, float canes)
{
	const float x = u * canes;
	const s32 cane = (s32)x;
	const float round = (x - (float)cane) * 2.0f - 1.0f, own = Slop_Hash(cane, 1, 2055);
	const float along = fmodf(v * 2.0f + own, 1.0f), knot = fabsf(along - 0.5f);
	const float grain = Slop_Noise(u * 90.0f, v * 4.0f, 90, 4, 2051), old = Slop_Cloud(u, v, 6, 3, 3, 2053);
	struct SlopRgb c =
	    Slop_Ramp(s_slopCanes, 5, 0.86f - 0.62f * round * round - 0.16f * round + 0.24f * (own - 0.5f) + 0.16f * (grain - 0.5f) + 0.34f * (old - 0.5f));
	c = Slop_Mix(c, Slop_Rgb(0.42f, 0.54f, 0.20f), (own > 0.72f) ? 0.34f : 0.0f); // still green
	c = (knot < 0.012f) ? Slop_Scale(c, 0.50f) : ((knot < 0.030f) ? Slop_Scale(c, 1.18f) : c);
	// Rope round every cane.
	const float rope = SLOP_MIN(fabsf(v - 0.13f), fabsf(v - 0.87f));
	if (rope < 0.034f)
	{
		const float strand = fmodf(x * 3.0f + v * 60.0f, 1.0f);
		c = Slop_Scale(Slop_Mix(Slop_Rgb(0.46f, 0.22f, 0.44f), Slop_Rgb(0.80f, 0.56f, 0.74f), strand), (rope > 0.026f) ? 0.55f : (1.1f - 0.4f * fabsf(round)));
	}
	return Slop_Scale(c, (rope > 0.034f) && (rope < 0.052f) ? 0.62f : 1.0f);
}

internal void Slop_PaintHutWindow(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_BambooColor(u, v, 10.0f);
		// An opening shaped like you know what, with a thick rim.
		const float dx = x - 64.0f, dy = y - 56.0f, in = Slop_PlumpAt(dx, dy, 34.0f, 36.0f);
		if (in > -0.22f)
		{
			c = Slop_Scale(Slop_Ramp(s_slopCanes, 5, 0.62f + 0.24f * (Slop_Cloud(u, v, 20, 20, 2, 2061) - 0.5f) - 0.008f * dy), (in < -0.18f) ? 0.55f : 1.0f);
		}
		if (in > 0.0f)
		{
			// Dark, with a lamp somewhere inside. And somebody looks out.
			c = Slop_Mix(Slop_Rgb(0.10f, 0.05f, 0.10f), Slop_Rgb(0.62f, 0.32f, 0.12f), 0.75f * Slop_Step(36.0f, 4.0f, hypotf(dx + 10.0f, dy + 14.0f)));
			const float head = Slop_PlumpAt(dx - 5.0f, dy - 26.0f, 21.0f, 34.0f);
			c = (head > 0.0f) ? Slop_AubergineColor(dx - 5.0f, dy - 26.0f, 21.0f, head * 0.7f) : c;
			for (s32 side = -1; side <= 1; side += 2)
			{
				const float ex = dx - 5.0f - 8.0f * (float)side, ey = dy - 10.0f, e = hypotf(ex, ey * 0.86f);
				c = (e < 7.4f) ? ((ey < -1.8f) ? Slop_Rgb(0.50f, 0.24f, 0.60f)
				                               : ((hypotf(ex + 1.0f, ey - 1.0f) < 2.8f) ? Slop_Rgb(0.06f, 0.03f, 0.06f) : Slop_Rgb(0.98f, 0.96f, 0.88f)))
				               : c;
			}
			c = Slop_Scale(c, 0.55f + 0.45f * Slop_Step(0.0f, 0.16f, in));
		}
		else if ((fabsf(dx) < 32.0f) && (y > 92.0f) && (y < 108.0f + 5.0f * (1.0f - 2.0f * fabsf(fmodf(x / 12.0f, 1.0f) - 0.5f))))
		{
			// A cloth hangs over the sill.
			const float zig = fabsf(fmodf(x / 12.0f, 1.0f) - 0.5f) * 9.0f;
			c = (fabsf(y - 98.0f - zig) < 2.4f) ? Slop_Rgb(1.0f, 0.86f, 0.36f) : Slop_Rgb(0.52f, 0.20f, 0.60f);
			c = Slop_Scale(c, (y < 94.0f) ? 0.6f : (0.9f + 0.1f * Slop_Cloud(u, v, 40, 40, 1, 2063)));
		}
		Slop_Put(ix, iy, c);
	}
}

// Straw in layers, the ends all uneven.
internal void Slop_PaintThatch(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float straw = Slop_Noise(u * 64.0f, v * 3.0f, 64, 3, 2201), fine = Slop_Noise(u * 128.0f, v * 6.0f, 128, 6, 2203);
		const float row = v * 4.0f + 0.30f * (Slop_Noise(u * 40.0f, 0.5f, 40, 1, 2205) - 0.5f) + 0.12f * sinf(u * 18.85f), up = row - floorf(row);
		const float own = Slop_Hash(Slop_Mod((s32)floorf(row), 4), 1, 2207), old = Slop_Cloud(u, v, 3, 3, 3, 2209);
		struct SlopRgb c = Slop_Ramp(s_slopCanes, 5, 0.26f + 0.34f * straw + 0.20f * (fine - 0.5f) + 0.22f * up + 0.12f * own);
		c = Slop_Mix(c, Slop_Rgb(0.44f, 0.46f, 0.24f), 0.48f * Slop_Step(0.54f, 0.74f, old));
		c = Slop_Scale(c, (up < 0.10f) ? 0.42f : ((up < 0.22f) ? 0.72f : 1.0f));
		Slop_Put(ix, iy, c);
	}
}

// Ring over ring, where fronds have been.
internal void Slop_PaintPalmTrunk(void)
{
	SLOP_PAINT(64, 128)
	{
		SLOP_UV;
		const float row = v * 9.0f + 0.16f * sinf(u * 12.566f) + 0.10f * (Slop_Cloud(u, v, 6, 6, 2, 2121) - 0.5f), up = row - floorf(row);
		const float grain = Slop_Noise(u * 24.0f, v * 18.0f, 24, 18, 2123);
		struct SlopRgb c = Slop_Mix(Slop_Rgb(0.36f, 0.25f, 0.18f), Slop_Rgb(0.80f, 0.66f, 0.48f), 0.24f + 0.42f * up + 0.34f * (grain - 0.4f));
		c = Slop_Scale(c, (up < 0.12f) ? 0.50f : ((up > 0.86f) ? 1.14f : 1.0f));
		Slop_Put(ix, iy, Slop_Scale(c, 0.78f + 0.30f * Slop_Step(0.0f, 0.5f, 1.0f - fabsf(u - 0.4f) * 1.6f)));
	}
}

// The road's surface on a guitar. Its strings and frets are not painted on.
internal void Slop_PaintRosewood(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float bend = u + 0.016f * sinf(v * 6.2832f + 1.0f) + 0.02f * (Slop_Cloud(u, v, 3, 2, 2, 2071) - 0.5f);
		const float broad = Slop_Noise(bend * 9.0f + 9.0f, v * 2.0f, 9, 2, 2073), grain = Slop_Noise(bend * 70.0f + 70.0f, v * 3.0f, 70, 3, 2075),
		            pore = Slop_Noise(bend * 120.0f + 120.0f, v * 16.0f, 120, 16, 2077);
		struct SlopRgb c = Slop_Ramp(s_slopRedwood, 5, 0.10f + 0.24f * broad + 0.26f * grain);
		c = Slop_Scale(c, 1.0f - 0.45f * Slop_Step(0.80f, 0.92f, pore));
		// Fingers have been here.
		c = Slop_Mix(c, Slop_Rgb(0.58f, 0.36f, 0.24f), 0.24f * Slop_Step(0.55f, 0.78f, Slop_Cloud(u, v, 4, 4, 3, 2079)));
		Slop_Put(ix, iy, c);
	}
}

// Half the top, from the edge to the joint in the middle.
internal void Slop_PaintSoundboard(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		// Straight, close grain, closest at the joint.
		const float lines = u * u * 12.0f + u * 20.0f, ring = fmodf(lines + 0.35f * (Slop_Noise(u * 8.0f, v * 2.0f, 8, 2, 2091) - 0.5f), 1.0f);
		const float silk = Slop_Cloud(u, v, 5, 30, 2, 2093), broad = Slop_Cloud(u, v, 4, 2, 3, 2095);
		struct SlopRgb c =
		    Slop_Ramp(s_slopSpruce, 5, 0.62f + 0.24f * (broad - 0.5f) + 0.16f * (silk - 0.5f) - 0.26f * Slop_Step(0.35f, 0.0f, fabsf(ring - 0.5f)));
		// Sunburst towards the edge.
		c = Slop_Mix(c, Slop_Rgb(0.62f, 0.22f, 0.07f), 0.85f * Slop_Step(0.30f, 0.05f, u));
		c = Slop_Mix(c, Slop_Rgb(0.17f, 0.06f, 0.05f), 0.90f * Slop_Step(0.13f, 0.0f, u));
		// Cream and black round the rim.
		c = (u < 0.030f) ? Slop_Rgb(0.95f, 0.89f, 0.70f) : ((u < 0.040f) ? Slop_Rgb(0.07f, 0.05f, 0.05f) : c);
		c = Slop_Scale(c, 1.0f - 0.22f * Slop_Step(0.006f, 0.0f, 1.0f - u));
		// Scratches from somebody who meant it.
		for (s32 k = 0; k < 7; k++)
		{
			const float y0 = Slop_Hash(k, 1, 2097), x0 = 0.45f + 0.4f * Slop_Hash(k, 2, 2097), slope = 0.5f + 0.5f * Slop_Hash(k, 3, 2097);
			const float dx = u - x0, dy = v - y0 - dx * slope;
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.95f, 0.80f), 0.5f * Slop_Step(0.0045f, 0.001f, fabsf(dy)) * Slop_Step(0.10f, 0.07f, fabsf(dx)));
		}
		Slop_Put(ix, iy, c);
	}
}

internal void Slop_PaintMahogany(void)
{
	SLOP_PAINT(256, 128)
	{
		SLOP_UV;
		const float bend = v + 0.05f * (Slop_Cloud(u, v, 2, 2, 2, 2101) - 0.5f);
		const float stripe = Slop_Noise(u * 3.0f, bend * 10.0f + 10.0f, 3, 10, 2103), grain = Slop_Noise(u * 10.0f, bend * 56.0f + 56.0f, 10, 56, 2105);
		const float flame = 0.5f + 0.5f * sinf(u * 6.2832f * 7.0f + 3.0f * (Slop_Cloud(u, v, 5, 4, 2, 2107) - 0.5f));
		struct SlopRgb c = Slop_Ramp(s_slopRedwood, 5, 0.34f + 0.26f * (stripe - 0.5f) + 0.24f * (grain - 0.5f) + 0.13f * flame);
		// Varnish: a broad soft highlight.
		c = Slop_Mix(c, Slop_Rgb(1.0f, 0.86f, 0.66f), 0.20f * Slop_Step(0.20f, 0.02f, fabsf(v - 0.28f)));
		Slop_Put(ix, iy, c);
	}
}

// Rings of coloured wood around the hole, from the outside in.
internal void Slop_PaintRosette(void)
{
	SLOP_PAINT(64, 64)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_Ramp(s_slopSpruce, 5, 0.66f + 0.2f * (Slop_Cloud(u, v, 8, 20, 2, 2111) - 0.5f));
		const struct SlopRgb ink = {0.08f, 0.06f, 0.07f}, cream = {0.96f, 0.90f, 0.72f}, red = {0.72f, 0.16f, 0.10f}, green = {0.12f, 0.42f, 0.30f};
		if ((v > 0.16f) && (v < 0.92f))
		{
			const float in = (v - 0.16f) / 0.76f;
			c = ink;
			c = ((in > 0.06f) && (in < 0.12f)) || ((in > 0.88f) && (in < 0.94f)) ? cream : c;
			if ((in > 0.20f) && (in < 0.80f))
			{
				// Little eggs, point to point.
				const float ex = fmodf(u * 4.0f, 1.0f) - 0.5f, ey = (in - 0.5f) / 0.27f, wide = 0.36f + 0.07f * ey;
				const float d = ex * ex / (wide * wide) + ey * ey;
				c = (d < 1.0f) ? ((d < 0.45f) ? red : cream) : (((s32)(u * 4.0f) & 1) ? green : Slop_Rgb(0.62f, 0.34f, 0.14f));
			}
		}
		Slop_Put(ix, iy, c);
	}
}

// Wound wire; the live one glows.
internal void Slop_PaintString(b32 live)
{
	SLOP_PAINT(16, 32)
	{
		SLOP_UV;
		const float wind = fmodf(v * 8.0f + u * 0.6f, 1.0f), round = 1.0f - fabsf(u - 0.42f) * 1.7f;
		const float light = Slop_Clamp(round * (0.62f + 0.38f * wind), 0.0f, 1.0f);
		Slop_Put(ix, iy,
		         live ? Slop_Mix(Slop_Rgb(0.30f, 0.55f, 1.0f), Slop_Rgb(1.0f, 1.0f, 1.0f), light * 1.3f)
		              : Slop_Mix(Slop_Rgb(0.30f, 0.20f, 0.14f), Slop_Rgb(1.0f, 0.90f, 0.66f), light));
	}
}

// Dry branches, one over the other.
internal void Slop_PaintTwigs(b32 one)
{
	local_persist const struct SlopRgb wood[] = {
	    {0.13f, 0.08f, 0.08f}, {0.32f, 0.21f, 0.15f}, {0.52f, 0.37f, 0.25f}, {0.70f, 0.55f, 0.38f}, {0.88f, 0.77f, 0.58f}};
	SLOP_PAINT(one ? 64 : 256, one ? 64 : 128)
	{
		SLOP_UV;
		if (one)
		{
			const float grain = Slop_Noise(u * 12.0f, v * 3.0f, 12, 3, 2131), knot = Slop_Cloud(u, v, 5, 5, 2, 2133);
			Slop_Put(ix, iy, Slop_Ramp(wood, 5, 0.28f + 0.44f * grain + 0.34f * (knot - 0.3f)));
			continue;
		}
		struct SlopRgb c = Slop_Scale(wood[0], 0.6f + 0.5f * Slop_Cloud(u, v, 8, 4, 2, 2135));
		for (s32 k = 0; k < 46; k++)
		{
			// Each wraps round at the picture's edges.
			const float turn = (Slop_Hash(k, 1, 2137) - 0.5f) * 1.15f + ((k % 5 == 0) ? 0.9f : 0.0f), ca = cosf(turn), sa = sinf(turn);
			float dx = u * 2.0f - 2.0f * Slop_Hash(k, 2, 2137), dy = v - Slop_Hash(k, 3, 2137);
			dx -= 2.0f * floorf(dx * 0.5f + 0.5f);
			dy -= floorf(dy + 0.5f);
			const float along = dx * ca + dy * sa, across = dy * ca - dx * sa + 0.03f * sinf(along * 5.0f + (float)k);
			const float reach = 0.46f + 0.26f * Slop_Hash(k, 4, 2137), wide = (0.016f + 0.026f * Slop_Hash(k, 5, 2137)) * (1.0f - 0.5f * fabsf(along) / reach);
			if ((fabsf(along) > reach) || (fabsf(across) > wide * 1.6f))
			{
				continue;
			}
			if (fabsf(across) > wide)
			{
				c = Slop_Scale(c, 0.55f);
				continue;
			}
			const float lit = 0.5f - across / wide * 0.5f, front = (float)k / 46.0f;
			c = Slop_Ramp(wood, 5, 0.10f + 0.34f * front + 0.36f * lit + 0.18f * (Slop_Noise(along * 30.0f + 60.0f, (float)k, 256, 64, 2139) - 0.5f));
		}
		Slop_Put(ix, iy, c);
	}
}

// Canes crossed between posts, and a rail along the top.
internal void Slop_PaintFence(void)
{
	SLOP_PAINT(128, 64)
	{
		SLOP_UV;
		const float post = fmodf(x + 32.0f, 64.0f) - 32.0f, wear = 0.24f * (Slop_Cloud(u, v, 30, 12, 2, 2151) - 0.5f);
		struct SlopRgb c = {0.0f, 0.0f, 0.0f};
		b32 put = false;
		// Two crosses to a picture.
		const float at = fmodf(x, 64.0f) - 32.0f;
		for (s32 k = -1; k <= 1; k += 2)
		{
			const float d = (y - 37.0f - at * 0.62f * (float)k) * 0.85f;
			if ((fabsf(d) < 3.4f) && (y > 14.0f))
			{
				c = Slop_Scale(Slop_Ramp(s_slopCanes, 5, 0.66f - 0.05f * d * fabsf(d) + wear),
				               (fabsf(fmodf(at + 48.0f, 18.0f) - 9.0f) < 0.8f) ? 0.6f : ((k < 0) ? 0.86f : 1.0f));
				put = true;
			}
		}
		if (fabsf(y - 13.0f) < 4.4f)
		{
			c = Slop_Scale(Slop_Ramp(s_slopCanes, 5, 0.74f - 0.030f * (y - 11.5f) * fabsf(y - 11.5f) + wear),
			               (fabsf(fmodf(x + 20.0f, 32.0f) - 9.0f) < 0.9f) ? 0.55f : 1.0f);
			put = true;
		}
		if ((fabsf(post) < 4.6f) && (y > 4.0f))
		{
			c = Slop_Scale(Slop_Ramp(s_slopCanes, 5, 0.70f - 0.028f * (post + 1.0f) * fabsf(post + 1.0f) + wear),
			               (fabsf(fmodf(y, 22.0f) - 20.0f) < 0.9f) ? 0.55f : 1.0f);
			put = true;
		}
		// Purple cord where they meet.
		if (((fabsf(post) < 6.0f) && (fabsf(y - 13.0f) < 5.4f)) || ((fabsf(at) < 4.4f) && (fabsf(y - 37.0f) < 4.0f)))
		{
			c = Slop_Scale(Slop_Rgb(0.62f, 0.32f, 0.62f), (fmodf(x + y, 3.0f) < 1.2f) ? 0.66f : 1.12f);
			put = true;
		}
		if (put && (y > 1.0f))
		{
			Slop_Put(ix, iy, c);
		}
	}
}

// One frond of a palm, from the stalk at the top to the tip.
internal void Slop_PaintFrond(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float side = u - 0.5f, out = fabsf(side), s = v - out * 0.62f;
		if (out < 0.016f * (1.2f - v))
		{
			Slop_Put(ix, iy, Slop_Rgb(0.78f, 0.80f, 0.36f));
			continue;
		}
		if ((s < 0.02f) || (s > 0.97f))
		{
			continue;
		}
		const float reach = 0.49f * powf(sinf(3.1416f * powf(s, 0.62f)), 0.75f), leaf = s * 15.0f + ((side > 0.0f) ? 0.5f : 0.0f), part = leaf - floorf(leaf);
		const float own = Slop_Hash((s32)leaf, (side > 0.0f) ? 1 : 0, 2161), far = out / SLOP_MAX(reach * (0.84f + 0.16f * own), 0.01f);
		// Each leaflet narrows to its tip.
		if ((far < 1.0f) && (fabsf(part - 0.5f) < 0.47f * sqrtf(1.0f - far * far * 0.92f)))
		{
			const float light = 0.30f + 0.30f * far + ((part < 0.5f) ? 0.14f : -0.05f) + 0.18f * (own - 0.5f) - ((side > 0.0f) ? 0.07f : 0.0f);
			Slop_Put(ix, iy, Slop_Ramp(s_slopLeaves, 5, light));
		}
	}
}

// Seen from the road the jungle is trunks, creepers, and crowns like clouds.
internal void Slop_PaintJungleTree(void)
{
	local_persist const float crown[6][4] = {{0.50f, 0.13f, 0.34f, 0.12f}, {0.26f, 0.22f, 0.25f, 0.10f}, {0.75f, 0.21f, 0.24f, 0.10f},
	                                         {0.50f, 0.27f, 0.36f, 0.11f}, {0.30f, 0.36f, 0.20f, 0.07f}, {0.72f, 0.38f, 0.18f, 0.06f}};
	SLOP_PAINT(128, 256)
	{
		SLOP_UV;
		struct SlopRgb c = {0.0f, 0.0f, 0.0f};
		b32 put = false;
		// The trunk, with roots like fins.
		const float bend = 0.03f * sinf(v * 7.0f), wide = 0.034f + 0.12f * powf(Slop_Clamp((v - 0.80f) / 0.20f, 0.0f, 1.0f), 2.0f);
		if ((v > 0.22f) && (fabsf(u - 0.5f - bend) < wide))
		{
			c = Slop_Scale(Slop_Mix(Slop_Rgb(0.28f, 0.20f, 0.15f), Slop_Rgb(0.58f, 0.46f, 0.34f), Slop_Cloud(u, v, 26, 6, 2, 2171)),
			               1.0f - 0.45f * (u - 0.5f - bend) / wide);
			put = true;
		}
		// Creepers hang from the lower crowns.
		for (s32 k = 0; k < 6; k++)
		{
			const float at = 0.16f + 0.135f * (float)k, end = 0.52f + 0.30f * Slop_Hash(k, 1, 2173), d = u - at - 0.012f * sinf(v * 24.0f + (float)k);
			if ((v > 0.26f) && (v < end) && ((fabsf(d) < 0.007f) || ((fabsf(d) < 0.026f) && (fmodf(v * 46.0f + ((d > 0.0f) ? 0.5f : 0.0f), 1.0f) < 0.44f))))
			{
				c = Slop_Ramp(s_slopLeaves, 5, 0.22f + 0.24f * Slop_Hash(k, (s32)(v * 46.0f), 2175));
				put = true;
			}
		}
		for (s32 k = 5; k >= 0; k--)
		{
			const float dx = (u - crown[k][0]) / crown[k][2], dy = (v - crown[k][1]) / crown[k][3];
			const float rough =
			    0.30f * (Slop_Noise(u * 22.0f, v * 44.0f, 22, 44, 2177) - 0.5f) + 0.20f * (Slop_Noise(u * 46.0f, v * 90.0f, 46, 90, 2179) - 0.5f);
			// Flat below, round above.
			const float d = sqrtf(dx * dx + dy * dy * ((dy > 0.0f) ? 2.4f : 1.0f)) + rough;
			if (d < 1.0f)
			{
				const float clump = Slop_Noise(u * 15.0f, v * 30.0f, 15, 30, 2183);
				c = Slop_Ramp(s_slopLeaves, 5, 0.26f - 0.26f * dy - 0.10f * dx + 0.40f * (clump - 0.4f) + 0.45f * rough - ((k > 2) ? 0.10f : 0.0f));
				put = true;
			}
		}
		if (put)
		{
			Slop_Put(ix, iy, c);
		}
	}
}

// An eggplant in the garden: big soft leaves, and what hangs under them.
internal void Slop_PaintBush(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		if ((v > 0.45f) && (fabsf(u - 0.5f + 0.04f * sinf(v * 9.0f)) < 0.022f))
		{
			Slop_Put(ix, iy, Slop_Rgb(0.30f, 0.40f, 0.22f));
		}
		for (s32 k = 0; k < 3; k++)
		{
			local_persist const float at[3][3] = {{0.24f, 0.72f, 0.095f}, {0.53f, 0.80f, 0.115f}, {0.79f, 0.70f, 0.090f}};
			const float dx = u - at[k][0], dy = v - at[k][1], in = Slop_PlumpAt(dx, dy, at[k][2], at[k][2] * 1.75f);
			if (in > 0.0f)
			{
				Slop_Put(ix, iy, Slop_AubergineColor(dx, dy, at[k][2], in));
			}
			const float cap = v - (at[k][1] - at[k][2] * 1.45f);
			if ((fabsf(dx) < at[k][2] * (0.72f - 0.4f * fabsf(sinf(dx * 90.0f)))) && (cap > -0.02f) && (cap < 0.05f))
			{
				Slop_Put(ix, iy, Slop_Rgb(0.34f, 0.52f, 0.18f));
			}
		}
		for (s32 k = 0; k < 15; k++)
		{
			const float turn = (Slop_Hash(k, 1, 2181) - 0.5f) * 2.4f, ca = cosf(turn), sa = sinf(turn);
			const float cx = 0.12f + 0.76f * ((float)((k * 7) % 15) + 0.5f) / 15.0f,
			            cy = 0.24f + 0.34f * Slop_Hash(k, 2, 2181) + 0.5f * (cx - 0.5f) * (cx - 0.5f);
			const float dx = u - cx, dy = v - cy, along = dx * ca + dy * sa, across = dy * ca - dx * sa;
			const float reach = 0.15f, wide = 0.078f * (1.0f - along * along / (reach * reach)) * (0.86f + 0.14f * cosf(along * 90.0f));
			if ((fabsf(along) < reach) && (fabsf(across) < wide))
			{
				const float vein = SLOP_MIN(fabsf(across), fabsf(fmodf(fabsf(along) + fabsf(across) * 0.7f, 0.045f) - 0.022f) + 0.004f);
				Slop_Put(ix, iy,
				         Slop_Scale(Slop_Ramp(s_slopLeaves, 5, 0.24f + 0.030f * (float)k + ((across < 0.0f) ? 0.12f : 0.0f)), (vein < 0.006f) ? 1.35f : 1.0f));
			}
		}
	}
}

// Young bamboo and tall grass at the water.
internal void Slop_PaintReed(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float up = 1.0f - v;
		struct SlopRgb c = {0.0f, 0.0f, 0.0f};
		b32 put = false;
		for (s32 k = 0; k < 9; k++)
		{
			const float tall = 0.62f + 0.36f * Slop_Hash(k, 1, 2191), foot = 0.12f + 0.095f * (float)((k * 5) % 9), t = up / tall;
			const float middle = foot + (Slop_Hash(k, 2, 2191) - 0.5f) * 0.26f * t * t;
			if ((t < 1.0f) && (fabsf(u - middle) < 0.015f * (1.15f - 0.6f * t)))
			{
				const float knot = fmodf(up * 8.0f + 0.3f * (float)k, 1.0f);
				c = Slop_Scale(Slop_Mix(Slop_Rgb(0.42f, 0.56f, 0.16f), Slop_Rgb(0.84f, 0.84f, 0.38f), 0.5f - 24.0f * (u - middle)),
				               (knot < 0.09f) ? 0.55f : 1.0f);
				put = true;
			}
			// Narrow leaves at every other knot.
			for (s32 n = 0; n < 4; n++)
			{
				const float at = tall * (0.44f + 0.18f * (float)n), side = ((n + k) & 1) ? 1.0f : -1.0f;
				const float root = foot + (Slop_Hash(k, 2, 2191) - 0.5f) * 0.26f * (at / tall) * (at / tall);
				const float dx = (u - root) * side, dy = up - at, along = dx * 0.88f + dy * 0.47f + dx * dx * 1.6f,
				            across = dy * 0.88f - dx * 0.47f + dx * dx * 2.4f;
				const float reach = 0.16f + 0.05f * Slop_Hash(k, n + 3, 2191);
				if ((dx > 0.0f) && (along < reach) && (fabsf(across) < 0.020f * sinf(Slop_Clamp(along / reach + 0.08f, 0.0f, 1.0f) * 3.1416f)))
				{
					c = Slop_Ramp(s_slopLeaves, 5, 0.42f + 0.05f * (float)n + ((across > 0.0f) ? 0.14f : 0.0f));
					put = true;
				}
			}
		}
		if (put)
		{
			Slop_Put(ix, iy, c);
		}
	}
}

// The sea: it repeats, and so does its moment.
internal struct SlopRgb Slop_SeaColor(float u, float v, float moment)
{
	const float turn = 6.2832f, m = moment * turn;
	const float a = sinf(turn * (u + 2.0f * v) + m) + sinf(turn * (3.0f * u - v) - m) + sinf(turn * (-2.0f * u + 3.0f * v) + 2.0f * m);
	const float bu = u + 0.022f * sinf(turn * 2.0f * v + m), bv = v + 0.022f * cosf(turn * 2.0f * u - m);
	const float fine = sinf(turn * (5.0f * bu + 2.0f * bv) + m) + sinf(turn * (-3.0f * bu + 6.0f * bv) - m) + sinf(turn * (2.0f * bu + 7.0f * bv) + 2.0f * m);
	const float wave = 0.5f + 0.09f * a + 0.10f * fine;
	struct SlopRgb c = Slop_Ramp(s_slopWaters, 6, 0.04f + 0.62f * wave);
	return Slop_Mix(c, s_slopWaters[5], 0.8f * Slop_Step(0.88f, 0.99f, wave));
}

// Emerald, with dark diamonds down the back. Small or huge, they are one family.
internal void Slop_PaintViperSkin(void)
{
	SLOP_PAINT(64, 128)
	{
		SLOP_UV;
		// u runs round the body with the back in the middle, v along it.
		const float back = fabsf(u - 0.5f), at = fmodf(v * 4.0f, 1.0f) - 0.5f, diamond = back / 0.20f + fabsf(at) / 0.40f;
		const float row = v * 24.0f, scale = fmodf(u * 14.0f + 0.5f * (float)((s32)row & 1), 1.0f) - 0.5f, cut = fmodf(row, 1.0f) - 0.5f;
		struct SlopRgb c = Slop_Mix(Slop_Rgb(0.18f, 0.62f, 0.26f), Slop_Rgb(0.98f, 0.88f, 0.42f), Slop_Step(0.27f, 0.42f, back));
		c = (diamond < 1.22f) ? Slop_Rgb(1.00f, 0.84f, 0.24f) : c;
		c = (diamond < 1.0f) ? Slop_Rgb(0.20f, 0.08f, 0.26f) : c;
		c = (diamond < 0.42f) ? Slop_Rgb(0.86f, 0.24f, 0.22f) : c;
		// Small ones in between, lower down.
		const float far = fabsf(fabsf(at) - 0.5f);
		c = ((back - 0.27f) * (back - 0.27f) * 900.0f + far * far * 160.0f < 1.0f) ? Slop_Rgb(0.20f, 0.08f, 0.26f) : c;
		c = Slop_Scale(c, 1.08f - 0.30f * Slop_Step(0.30f, 0.52f, sqrtf(scale * scale + cut * cut)));
		Slop_Put(ix, iy, c);
	}
}

// ---------------------------------------------------------------- faces

struct SlopFace
{
	struct SlopRgb skin, white, ink, teeth;
	b32 stone;
};

// A face as they carve them there: heavy brow, round eyes, and all of its teeth.
// x and y from the middle, 1 at the edge of the picture.
internal struct SlopRgb Slop_CarvedFace(struct SlopRgb c, float x, float y, const struct SlopFace *f)
{
	const float a = fabsf(x);
	// Nose: a long wedge.
	const float nose = 0.07f + 0.14f * Slop_Clamp((y + 0.35f) / 0.55f, 0.0f, 1.0f);
	const b32 onNose = (y > -0.42f) && (y < 0.20f) && (a < nose);
	// Eyes, under one brow.
	const float ex = a - 0.40f, ey = y + 0.18f, eye = hypotf(ex, ey * 1.12f);
	const float brow = y + 0.46f - 0.24f * a;
	if ((fabsf(brow) < 0.075f) && (a < 0.80f))
	{
		c = Slop_Scale(f->skin, (brow < 0.0f) ? 1.36f : 1.05f);
	}
	else if ((brow >= 0.075f) && (brow < 0.13f) && (a < 0.80f))
	{
		c = Slop_Scale(c, 0.42f);
	}
	if (!onNose && (eye < 0.28f))
	{
		c = (eye < 0.085f) ? f->ink : ((eye < 0.215f) ? f->white : f->ink);
		c = ((eye >= 0.085f) && (eye < 0.215f)) ? Slop_Scale(c, 0.86f + 0.5f * ey) : c;
	}
	if (onNose)
	{
		c = Slop_Scale(f->skin, (a > nose - 0.030f) ? 0.45f : ((y > 0.10f) ? ((hypotf(a - 0.10f, y - 0.15f) < 0.035f) ? 0.30f : 1.12f) : (1.26f - 0.5f * x)));
	}
	// The mouth, square and full.
	const float mx = a / 0.62f, my = (y - 0.53f + 0.05f * mx * mx) / 0.21f, rim = SLOP_MAX(mx, fabsf(my));
	if (rim < 1.0f)
	{
		c = f->ink;
		if (rim < 0.84f)
		{
			const float tooth = fmodf(x / 0.62f * 2.5f + 10.5f, 1.0f), gap = 0.10f + 0.26f * fabsf(tooth - 0.5f);
			c = ((fabsf(my) > gap * 0.7f) && (fabsf(tooth - 0.5f) < 0.43f)) ? Slop_Scale(f->teeth, 0.96f - 0.30f * fabsf(tooth - 0.36f)) : f->ink;
		}
	}
	else if (rim < 1.14f)
	{
		c = Slop_Scale(f->skin, (my < 0.0f) ? 1.30f : 0.72f);
	}
	return c;
}

// One of the old ones, in stone. It is looking at the egg.
internal void Slop_PaintIdol(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const struct SlopFace face = {Slop_Rgb(0.60f, 0.54f, 0.44f), Slop_Rgb(0.90f, 0.86f, 0.74f), Slop_Rgb(0.14f, 0.11f, 0.11f),
		                              Slop_Rgb(0.88f, 0.84f, 0.70f), true};
		const float broad = Slop_Cloud(u, v, 4, 4, 3, 2401), pore = Slop_Cloud(u, v, 40, 40, 2, 2403);
		struct SlopRgb c = Slop_Ramp(s_slopSandstone, 5, 0.42f + 0.40f * (broad - 0.5f) + 0.22f * (pore - 0.5f));
		const float fx = (x - 64.0f) / 50.0f, fy = (y - 72.0f) / 56.0f;
		// A band round its head, with eggs on it.
		if ((y > 12.0f) && (y < 30.0f))
		{
			const float ex = fmodf(x, 16.0f) - 8.0f, ey = y - 21.0f;
			c = Slop_Scale(c, ((y < 14.0f) || (y > 28.0f)) ? 0.50f : 0.84f);
			c = (Slop_PlumpAt(ex, ey, 5.0f, 6.4f) > 0.0f) ? Slop_Scale(Slop_Rgb(0.96f, 0.90f, 0.76f), 1.0f - 0.05f * ey) : c;
		}
		c = Slop_CarvedFace(c, fx, fy, &face);
		c = Slop_Scale(c, 0.80f + 0.40f * pore);
		// Moss where the rain runs down.
		const float moss = Slop_Step(0.56f, 0.66f, Slop_Cloud(u, v, 7, 4, 3, 2405) + 0.10f * (v - 0.5f));
		c = Slop_Mix(c, Slop_Ramp(s_slopLeaves, 5, 0.20f + 0.50f * Slop_Cloud(u, v, 36, 36, 2, 2407)),
		             0.72f * moss * Slop_Step(0.62f, 0.95f, SLOP_MAX(fabsf(fx), fabsf(fy))));
		Slop_Put(ix, iy, c);
	}
}

// The same face, cut in wood and painted: this one is of the family.
internal void Slop_PaintMask(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const struct SlopFace face = {Slop_Rgb(0.54f, 0.22f, 0.64f), Slop_Rgb(1.00f, 0.97f, 0.88f), Slop_Rgb(0.12f, 0.05f, 0.12f),
		                              Slop_Rgb(1.00f, 0.95f, 0.80f), false};
		const float grain = Slop_Noise(u * 26.0f, v * 4.0f, 26, 4, 2411);
		struct SlopRgb c = Slop_Scale(face.skin, 0.80f + 0.34f * grain);
		// Leaves for hair, and a band below the chin.
		const float zig = fabsf(fmodf(x / 16.0f, 1.0f) - 0.5f) * 2.0f;
		c = (y < 12.0f + 12.0f * zig) ? Slop_Scale(Slop_Rgb(0.32f, 0.62f, 0.20f), 0.76f + 0.4f * grain) : c;
		c = ((y >= 12.0f + 12.0f * zig) && (y < 15.0f + 12.0f * zig)) ? face.ink : c;
		if (y > 112.0f)
		{
			c = (fabsf(y - 120.0f - 4.0f * (zig * 2.0f - 1.0f)) < 2.6f) ? Slop_Rgb(1.0f, 0.84f, 0.30f)
			                                                            : Slop_Scale(Slop_Rgb(0.78f, 0.24f, 0.18f), 0.8f + 0.3f * grain);
			c = (y < 114.0f) ? face.ink : c;
		}
		else
		{
			c = Slop_CarvedFace(c, (x - 64.0f) / 54.0f, (y - 68.0f) / 52.0f, &face);
			// War paint, or just for the look of it.
			const float dot = hypotf(fabsf(x - 64.0f) - 45.0f, fmodf(y, 12.0f) - 6.0f);
			c = ((y > 60.0f) && (y < 96.0f) && (dot < 3.0f)) ? Slop_Rgb(1.0f, 0.90f, 0.50f) : c;
		}
		// Worn paint.
		c = Slop_Mix(c, Slop_Rgb(0.44f, 0.30f, 0.20f), 0.7f * Slop_Step(0.70f, 0.80f, Slop_Cloud(u, v, 9, 14, 3, 2413)));
		Slop_Put(ix, iy, c);
	}
}

internal void Slop_PaintEgg(enum SlopTexture texture)
{
	const struct SlopRgb white = {0.98f, 0.97f, 0.92f}, ink = {0.09f, 0.06f, 0.08f}, cream = {0.96f, 0.90f, 0.72f}, sun = {1.0f, 0.86f, 0.24f};
	switch ((s32)texture)
	{
	case SLOP_TEX_PATH_A:
		Slop_PaintPath(0);
		break;
	case SLOP_TEX_PATH_B:
		Slop_PaintPath(1);
		break;
	case SLOP_TEX_LAWN_A:
		Slop_PaintLawn(0);
		break;
	case SLOP_TEX_LAWN_B:
		Slop_PaintLawn(1);
		break;
	case SLOP_TEX_JUNGLE:
		Slop_PaintJungle();
		break;
	case SLOP_TEX_BAMBOO:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_BambooColor(u, v, 10.0f));
		}
		break;
	case SLOP_TEX_HUT_WINDOW:
		Slop_PaintHutWindow();
		break;
	case SLOP_TEX_THATCH:
		Slop_PaintThatch();
		break;
	case SLOP_TEX_BASALT:
		Slop_PaintBasalt();
		break;
	case SLOP_TEX_TWIGS:
		Slop_PaintTwigs(false);
		break;
	case SLOP_TEX_STICK:
		Slop_PaintTwigs(true);
		break;
	case SLOP_TEX_ROSEWOOD:
		Slop_PaintRosewood();
		break;
	case SLOP_TEX_SOUNDBOARD:
		Slop_PaintSoundboard();
		break;
	case SLOP_TEX_MAHOGANY:
		Slop_PaintMahogany();
		break;
	case SLOP_TEX_ROSETTE:
		Slop_PaintRosette();
		break;
	case SLOP_TEX_STRING:
		Slop_PaintString(false);
		break;
	case SLOP_TEX_STRING_LIVE:
		Slop_PaintString(true);
		break;
	case SLOP_TEX_FRET:
		SLOP_PAINT(64, 16)
		{
			SLOP_UV;
			const float round = 1.0f - fabsf(v - 0.40f) * 1.9f, worn = Slop_Cloud(u, v, 12, 2, 2, 2211);
			Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.38f, 0.28f, 0.16f), Slop_Rgb(1.0f, 0.95f, 0.76f), round * 0.8f + 0.4f * (worn - 0.4f)));
		}
		break;
	case SLOP_TEX_PALM_TRUNK:
		Slop_PaintPalmTrunk();
		break;
	case SLOP_TEX_CANE:
		SLOP_PAINT(32, 64)
		{
			SLOP_UV;
			// One thick cane.
			const float grain = Slop_Noise(u * 16.0f, v * 4.0f, 16, 4, 2221), knot = fabsf(v - 0.5f);
			struct SlopRgb c = Slop_Ramp(s_slopCanes, 5, 0.86f - 1.3f * (u - 0.42f) * (u - 0.42f) + 0.22f * (grain - 0.5f));
			Slop_Put(ix, iy, Slop_Scale(c, (knot < 0.018f) ? 0.55f : ((knot < 0.045f) ? 1.14f : 1.0f)));
		}
		break;
	case SLOP_TEX_HUT_DOOR:
		SLOP_PAINT(64, 128)
		{
			SLOP_UV;
			// Canes on three sides, and strings of beads instead of a door.
			const float dx = fabsf(x - 32.0f), grain = 0.24f * (Slop_Cloud(u, v, 14, 4, 2, 2231) - 0.5f);
			struct SlopRgb c = Slop_Ramp(s_slopCanes, 5, 0.70f + grain - 0.05f * fabsf(SLOP_MAX(dx - 28.0f, 5.0f - y)));
			if ((dx < 24.0f) && (y > 10.0f))
			{
				const float strand = fmodf(x + 1.5f, 6.0f) - 3.0f, bead = fmodf(y + 4.0f * (float)((s32)((x + 1.5f) / 6.0f) & 1), 8.0f) - 4.0f;
				const s32 own = (s32)((y + 40.0f) / 8.0f) % 3;
				c = Slop_Mix(Slop_Rgb(0.09f, 0.04f, 0.09f), Slop_Rgb(0.42f, 0.20f, 0.10f), 0.6f * Slop_Step(40.0f, 4.0f, hypotf(x - 32.0f, y - 50.0f)));
				if ((y < 116.0f) && (hypotf(strand, bead * 0.8f) < 2.5f))
				{
					c = (own == 0) ? Slop_Rgb(0.60f, 0.28f, 0.68f) : ((own == 1) ? Slop_Rgb(0.98f, 0.92f, 0.76f) : Slop_Rgb(0.96f, 0.70f, 0.22f));
					c = Slop_Scale(c, 1.0f - 0.12f * (strand + bead));
				}
			}
			c = ((dx > 24.0f) && (dx < 25.5f)) ? ink : c;
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_EGGPLANT:
		// Nearly white, as all skins are: the corners bring the purple.
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			const float tone =
			    0.72f + 0.20f * Slop_Cloud(u, v, 3, 2, 2, 2241) + 0.50f * Slop_Step(0.10f, 0.03f, fabsf(u - 0.30f)) * Slop_Step(0.38f, 0.2f, fabsf(v - 0.42f));
			Slop_Put(ix, iy, Slop_Rgb(tone, tone, tone * 1.02f));
		}
		break;
	case SLOP_TEX_VIPER:
		Slop_PaintViperSkin();
		break;
	case SLOP_TEX_SHELL:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			const float tone = 0.86f + 0.12f * Slop_Cloud(u, v, 5, 5, 3, 2251) + 0.08f * (Slop_Cloud(u, v, 24, 24, 1, 2253) - 0.5f);
			Slop_Put(ix, iy, Slop_Rgb(tone, tone * 0.985f, tone * 0.93f));
		}
		break;
	case SLOP_TEX_WOVEN:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			// Zigzags, and a row of eggs between them.
			const float zig = fabsf(fmodf(u * 4.0f, 1.0f) - 0.5f) * 2.0f, row = v * 64.0f, weave = 0.86f + 0.20f * Slop_Cloud(u, v, 30, 30, 1, 2261);
			struct SlopRgb c = Slop_Rgb(0.56f, 0.22f, 0.64f);
			c = (fabsf(row - 10.0f - 7.0f * zig) < 2.6f) ? sun : c;
			c = (fabsf(row - 17.0f - 7.0f * zig) < 1.8f) ? cream : c;
			if ((row > 30.0f) && (row < 52.0f))
			{
				c = ((row < 32.0f) || (row > 50.0f)) ? ink : Slop_Rgb(0.80f, 0.26f, 0.20f);
				c = (Slop_PlumpAt(fmodf(x, 16.0f) - 8.0f, row - 41.0f, 4.6f, 6.6f) > 0.0f) ? white : c;
			}
			c = (row > 58.0f) ? sun : c;
			Slop_Put(ix, iy, Slop_Scale(c, weave));
		}
		break;
	case SLOP_TEX_SLABS:
		Slop_PaintSlabs();
		break;
	case SLOP_TEX_BEACH:
		Slop_PaintBeach();
		break;
	case SLOP_TEX_IDOL:
		Slop_PaintIdol();
		break;
	case SLOP_TEX_MASK:
		Slop_PaintMask();
		break;
	case SLOP_TEX_FENCE:
		Slop_PaintFence();
		break;
	case SLOP_TEX_INLAY:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			const float dx = u - 0.5f, dy = v - 0.5f, in = Slop_PlumpAt(dx, -dy, 0.36f, 0.45f);
			if (in > 0.0f)
			{
				// It plays in every colour.
				const float play = Slop_Cloud(u, v, 4, 4, 3, 2271), hue = 6.2832f * (play * 1.6f + 0.3f * u);
				const struct SlopRgb pearl = {0.86f + 0.12f * sinf(hue), 0.90f + 0.09f * sinf(hue + 2.1f), 0.90f + 0.10f * sinf(hue + 4.2f)};
				Slop_Put(ix, iy, Slop_Scale(pearl, (in < 0.09f) ? 0.62f : 1.0f));
			}
		}
		break;
	case SLOP_TEX_VINES:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			// Canes tied into squares, and what has climbed over them.
			const float px = fabsf(fmodf(x + 8.0f, 42.7f) - 8.0f), py = fabsf(fmodf(y + 8.0f, 42.7f) - 8.0f);
			struct SlopRgb c = {0.0f, 0.0f, 0.0f};
			b32 put = false;
			if ((px < 3.2f) || (py < 3.2f))
			{
				c = Slop_Ramp(s_slopCanes, 5, 0.74f - 0.05f * powf(SLOP_MIN(px, py), 2.0f) + 0.2f * (Slop_Cloud(u, v, 12, 12, 2, 2281) - 0.5f));
				put = true;
			}
			for (s32 k = 0; k < 74; k++)
			{
				// Along the canes, mostly.
				const float along = 128.0f * Slop_Hash(k, 1, 2283), at = 42.7f * (float)((k * 5) % 3) + 12.0f * (Slop_Hash(k, 2, 2283) - 0.5f);
				float dx = x - ((k & 1) ? along : at), dy = y - ((k & 1) ? at : along);
				dx -= 128.0f * floorf(dx / 128.0f + 0.5f);
				dy -= 128.0f * floorf(dy / 128.0f + 0.5f);
				const float turn = 6.2832f * Slop_Hash(k, 3, 2283), l = dx * cosf(turn) + dy * sinf(turn), w = dy * cosf(turn) - dx * sinf(turn);
				if (fabsf(w) < 4.6f * (1.0f - l * l / 81.0f))
				{
					c = Slop_Scale(Slop_Ramp(s_slopLeaves, 5, 0.26f + 0.005f * (float)k + ((w > 0.0f) ? 0.14f : 0.0f)), (fabsf(w) < 0.7f) ? 1.3f : 1.0f);
					put = true;
				}
				if ((k % 9 == 4) && (hypotf(dx, dy) < 4.4f + 1.6f * cosf(5.0f * atan2f(dy, dx))))
				{
					c = (hypotf(dx, dy) < 1.8f) ? sun : Slop_Rgb(0.98f, 0.40f, 0.52f);
				}
			}
			if (put)
			{
				Slop_Put(ix, iy, c);
			}
		}
		break;
	case SLOP_TEX_FROND:
		Slop_PaintFrond();
		break;
	case SLOP_TEX_JUNGLE_TREE:
		Slop_PaintJungleTree();
		break;
	case SLOP_TEX_BUSH:
		Slop_PaintBush();
		break;
	case SLOP_TEX_REED:
		Slop_PaintReed();
		break;
	case SLOP_TEX_PUDDLE:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float dx = u - 0.5f, dy = v - 0.5f, a = atan2f(dy, dx);
			const float r = 2.0f * sqrtf(dx * dx + dy * dy) / (0.86f + 0.09f * sinf(a * 3.0f + 1.0f) + 0.05f * sinf(a * 5.0f));
			if (r < 1.0f)
			{
				const float ring = Slop_Step(0.05f, 0.0f, fabsf(hypotf(dx - 0.12f, dy + 0.08f) - 0.09f)) +
				                   Slop_Step(0.05f, 0.0f, fabsf(hypotf(dx + 0.16f, dy - 0.12f) - 0.06f));
				struct SlopRgb c = Slop_Mix(Slop_Rgb(0.34f, 0.42f, 0.52f), Slop_Rgb(0.66f, 0.74f, 0.80f), Slop_Cloud(u, v, 2, 4, 2, 2291));
				c = Slop_Mix(c, white, 0.45f * ring);
				Slop_Put(ix, iy, (r > 0.90f) ? Slop_Rgb(0.36f, 0.29f, 0.26f) : c);
			}
		}
		break;
	case SLOP_TEX_SIGN_EGG:
		Slop_PaintSignBoard(Slop_Rgb(0.40f, 0.16f, 0.48f), Slop_Rgb(0.92f, 0.74f, 0.36f));
		Slop_Letters("KIILT{V{", 10.0f, 8.0f, 108.0f, 22.0f, white, sun, ink);
		Slop_Letters("MUNA", 24.0f, 32.0f, 80.0f, 25.0f, sun, Slop_Rgb(0.96f, 0.58f, 0.12f), ink);
		break;
	case SLOP_TEX_SIGN_WEATHER:
		Slop_PaintSignBoard(cream, Slop_Rgb(0.46f, 0.28f, 0.14f));
		Slop_Letters("SHINES IN", 9.0f, 8.0f, 110.0f, 18.0f, s_slopPurples[2], s_slopPurples[1], white);
		Slop_Letters("ANY WEATHER", 7.0f, 33.0f, 114.0f, 22.0f, Slop_Rgb(0.86f, 0.36f, 0.12f), Slop_Rgb(0.60f, 0.14f, 0.10f), white);
		break;
	case SLOP_TEX_SIGN_SNAKES:
		Slop_PaintSignBoard(sun, ink);
		Slop_Letters("SNAKES", 14.0f, 7.0f, 100.0f, 19.0f, ink, ink, sun);
		Slop_Letters("WANT OUR EGG", 8.0f, 28.0f, 112.0f, 14.0f, ink, ink, sun);
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			const float body = 52.0f + 3.4f * sinf(x * 0.24f), thick = (x > 78.0f) ? 3.2f : 2.4f * Slop_Step(14.0f, 34.0f, x);
			if ((x > 14.0f) && (x < 86.0f) && (fabsf(y - body) < thick))
			{
				Slop_Over(ix, iy, ink, 0.95f);
			}
			else if ((x >= 86.0f) && (x < 94.0f) && (fabsf(fabsf(y - body) - (x - 86.0f) * 0.25f) < 0.7f))
			{
				Slop_Over(ix, iy, Slop_Rgb(0.80f, 0.10f, 0.08f), 0.95f);
			}
			else if (Slop_PlumpAt(x - 106.0f, y - 51.0f, 5.6f, 7.0f) > 0.0f)
			{
				Slop_Over(ix, iy, white, 0.95f);
			}
		}
		break;
	case SLOP_TEX_SIGN_NURSERY:
		Slop_PaintSignBoard(Slop_Rgb(0.94f, 0.88f, 0.70f), Slop_Rgb(0.30f, 0.46f, 0.18f));
		Slop_Letters("NURSERY", 10.0f, 9.0f, 108.0f, 20.0f, s_slopPurples[2], s_slopPurples[1], white);
		Slop_Letters("SSSH...", 14.0f, 36.0f, 60.0f, 18.0f, Slop_Rgb(0.32f, 0.54f, 0.18f), Slop_Rgb(0.16f, 0.36f, 0.12f), white);
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			// One of them, asleep.
			const float ax = x - 98.0f, ay = y - 46.0f, dx = ax * 0.42f + ay * 0.90f, dy = ax * 0.90f - ay * 0.42f, in = Slop_PlumpAt(dx, dy, 8.5f, 15.0f);
			if (in > 0.0f)
			{
				Slop_Put(ix, iy, (dy < -9.0f) ? Slop_Rgb(0.32f, 0.54f, 0.18f) : Slop_AubergineColor(dx, dy, 8.5f, in));
			}
		}
		break;
	case SLOP_TEX_SIGN_TOUCH:
		Slop_PaintSignBoard(white, Slop_Rgb(0.76f, 0.14f, 0.12f));
		Slop_Letters("DO NOT TOUCH", 8.0f, 9.0f, 112.0f, 19.0f, Slop_Rgb(0.78f, 0.14f, 0.12f), Slop_Rgb(0.54f, 0.08f, 0.08f), white);
		Slop_Letters("THE EGG", 14.0f, 32.0f, 100.0f, 24.0f, ink, ink, white);
		break;
	case SLOP_TEX_SIGN_GIFTS:
		Slop_PaintSignBoard(Slop_Rgb(0.46f, 0.28f, 0.14f), Slop_Rgb(0.92f, 0.74f, 0.36f));
		Slop_Letters("GIFTS FOR", 12.0f, 8.0f, 104.0f, 20.0f, white, cream, ink);
		Slop_Letters("THE EGG", 16.0f, 32.0f, 96.0f, 24.0f, sun, Slop_Rgb(0.98f, 0.66f, 0.18f), ink);
		break;
	case SLOP_TEX_SIGN_STAIRS:
		Slop_PaintSignBoard(Slop_Rgb(0.16f, 0.13f, 0.15f), Slop_Rgb(0.92f, 0.74f, 0.36f));
		Slop_Letters("NO", 48.0f, 7.0f, 32.0f, 18.0f, Slop_Rgb(1.0f, 0.40f, 0.26f), Slop_Rgb(0.86f, 0.16f, 0.12f), ink);
		Slop_Letters("STAIRWAY", 10.0f, 29.0f, 108.0f, 25.0f, white, cream, ink);
		break;
	case SLOP_TEX_SIGN_BITES:
		Slop_PaintSignBoard(Slop_Rgb(0.10f, 0.44f, 0.46f), Slop_Rgb(0.92f, 0.74f, 0.36f));
		Slop_Letters("SHORT CUT", 10.0f, 8.0f, 108.0f, 20.0f, white, cream, ink);
		Slop_Letters("IT BITES", 16.0f, 33.0f, 96.0f, 23.0f, Slop_Rgb(1.0f, 0.62f, 0.24f), Slop_Rgb(0.92f, 0.26f, 0.12f), ink);
		break;
	default:
		if ((texture >= SLOP_TEX_WATER_0) && (texture < SLOP_TEX_WATER_0 + 8))
		{
			SLOP_PAINT(128, 128)
			{
				SLOP_UV;
				Slop_Put(ix, iy, Slop_SeaColor(u, v, (float)(texture - SLOP_TEX_WATER_0) * 0.125f));
			}
		}
		break;
	}
}

#endif
