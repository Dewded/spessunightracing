#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: the third track's own pictures. High summer in the countryside: red
// cottages, birches, bare rock, and a guitar. The brushes are in SlopCupArt.c.

#if defined(CTR_NATIVE)

global_variable const struct SlopRgb s_slopLeaves[5] = {
    {0.06f, 0.17f, 0.10f}, {0.13f, 0.32f, 0.12f}, {0.26f, 0.50f, 0.14f}, {0.48f, 0.68f, 0.20f}, {0.76f, 0.86f, 0.36f}};
global_variable const struct SlopRgb s_slopSpruce[5] = {
    {0.44f, 0.24f, 0.10f}, {0.72f, 0.46f, 0.20f}, {0.90f, 0.66f, 0.34f}, {0.98f, 0.80f, 0.48f}, {1.00f, 0.92f, 0.68f}};
global_variable const struct SlopRgb s_slopRedwood[5] = {
    {0.13f, 0.05f, 0.06f}, {0.30f, 0.11f, 0.08f}, {0.50f, 0.21f, 0.11f}, {0.68f, 0.33f, 0.16f}, {0.88f, 0.54f, 0.28f}};
global_variable const struct SlopRgb s_slopFalun[5] = {
    {0.20f, 0.05f, 0.06f}, {0.40f, 0.09f, 0.08f}, {0.60f, 0.15f, 0.10f}, {0.74f, 0.24f, 0.14f}, {0.88f, 0.44f, 0.28f}};
global_variable const struct SlopRgb s_slopStone[5] = {
    {0.24f, 0.23f, 0.29f}, {0.40f, 0.38f, 0.43f}, {0.58f, 0.54f, 0.55f}, {0.74f, 0.69f, 0.66f}, {0.90f, 0.86f, 0.80f}};
global_variable const struct SlopRgb s_slopPurples[5] = {
    {0.09f, 0.04f, 0.14f}, {0.22f, 0.08f, 0.31f}, {0.40f, 0.15f, 0.50f}, {0.62f, 0.32f, 0.72f}, {0.92f, 0.76f, 0.98f}};
global_variable const struct SlopRgb s_slopWaters[6] = {{0.06f, 0.17f, 0.27f}, {0.09f, 0.25f, 0.36f}, {0.15f, 0.36f, 0.47f},
                                                        {0.28f, 0.52f, 0.62f}, {0.58f, 0.78f, 0.82f}, {1.00f, 1.00f, 0.96f}};

// Meadow grass, with what flowers in it.
internal struct SlopRgb Slop_LawnColor(float u, float v, s32 seed)
{
	struct SlopRgb c = Slop_GrassColor(u, v, seed);
	const float dry = Slop_Step(0.52f, 0.78f, Slop_Cloud(u, v, 3, 3, 3, seed + 31));
	c = Slop_Mix(c, Slop_Rgb(0.72f, 0.70f, 0.32f), dry * 0.45f);
	return Slop_Scale(Slop_Mix(c, Slop_Rgb(0.44f, 0.50f, 0.27f), 0.24f), 0.94f);
}

internal void Slop_PaintLawn(s32 variant)
{
	local_persist const struct SlopRgb petal[4] = {{0.98f, 0.97f, 0.92f}, {0.99f, 0.86f, 0.22f}, {0.52f, 0.46f, 0.90f}, {0.94f, 0.42f, 0.56f}};
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		// The rim is the same on both, so that they can lie side by side.
		const float in = Slop_Inside(u, v, 0.16f);
		struct SlopRgb c = Slop_Mix(Slop_LawnColor(u, v, 1810), Slop_LawnColor(u, v, 1840 + variant * 30), in);
		for (s32 k = 0; k < 2; k++)
		{
			const s32 cells = 13 + k * 6;
			const float fx = u * (float)cells, fy = v * (float)cells;
			const s32 cx = (s32)fx, cy = (s32)fy;
			// They come in drifts.
			if (Slop_Hash(cx, cy, 1901 + variant * 7 + k) > 0.10f + 0.36f * Slop_Step(0.50f, 0.74f, Slop_Cloud(u, v, 4, 4, 2, 1911 + variant)))
			{
				continue;
			}
			const float dx = fx - (float)cx - 0.3f - 0.4f * Slop_Hash(cx, cy, 1903 + k), dy = fy - (float)cy - 0.3f - 0.4f * Slop_Hash(cx, cy, 1905 + k);
			const float d = sqrtf(dx * dx + dy * dy), size = 0.17f + 0.07f * Slop_Hash(cx, cy, 1907);
			const struct SlopRgb own = petal[(s32)(Slop_Hash(cx / 4, cy / 4, 1909 + variant + k) * 3.99f)];
			const float leaf = 0.78f + 0.22f * cosf(atan2f(dy, dx) * 5.0f);
			c = Slop_Mix(c, Slop_Rgb(0.08f, 0.17f, 0.09f), 0.5f * Slop_Step(size * 1.7f, size * 0.9f, d) * in);
			c = Slop_Mix(c, own, Slop_Step(size * leaf, size * leaf * 0.8f, d) * in);
			c = Slop_Mix(c, Slop_Rgb(0.92f, 0.60f, 0.10f), Slop_Step(size * 0.38f, size * 0.26f, d) * in);
		}
		Slop_Put(ix, iy, c);
	}
}

// Half a road: from the verge on the left to the grass between the tracks.
internal void Slop_PaintGravel(s32 variant)
{
	local_persist const struct SlopRgb sand[] = {
	    {0.34f, 0.25f, 0.22f}, {0.52f, 0.41f, 0.33f}, {0.69f, 0.57f, 0.44f}, {0.82f, 0.71f, 0.56f}, {0.94f, 0.86f, 0.72f}};
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float in = Slop_Inside(v, 0.5f, 0.14f);
		const s32 seed = 1950 + variant * 40;
		const float broad = Slop_Lerp(Slop_Cloud(u, v, 3, 3, 3, 1941), Slop_Cloud(u, v, 3, 3, 3, seed), in);
		const float grain = Slop_Cloud(u, v, 46, 46, 2, 1943);
		// The track is worn smooth and pale.
		const float wander = 0.55f + 0.018f * sinf(v * 6.2832f) + 0.03f * (Slop_Cloud(u, v, 2, 4, 2, 1945) - 0.5f);
		const float track = Slop_Step(0.27f, 0.13f, fabsf(u - wander));
		struct SlopRgb c = Slop_Ramp(sand, 5, 0.22f + broad * 0.36f + (grain - 0.5f) * 0.40f + track * 0.18f);
		// Gravel, thrown out of it to both sides.
		for (s32 k = 0; k < 2; k++)
		{
			const s32 cells = 22 + k * 15;
			const float fx = u * (float)cells, fy = v * (float)cells;
			const s32 cx = (s32)fx, cy = (s32)fy;
			if (Slop_Hash(cx, cy, 1947 + k) > 0.62f - track * 0.48f)
			{
				continue;
			}
			const float dx = fx - (float)cx - 0.5f, dy = fy - (float)cy - 0.5f, size = 0.24f + 0.22f * Slop_Hash(cx, cy, 1949 + k);
			const float d = sqrtf(dx * dx + dy * dy * 1.5f), lit = -(dx + dy) / size;
			const float tone = Slop_Hash(cx, cy, 1951 + k);
			struct SlopRgb stone = Slop_Ramp(s_slopStone, 5, 0.30f + 0.42f * tone + 0.26f * lit);
			stone = (tone > 0.8f) ? Slop_Mix(stone, Slop_Rgb(0.76f, 0.44f, 0.36f), 0.5f) : stone;
			c = Slop_Scale(c, 1.0f - 0.34f * Slop_Step(size * 1.6f, size, d));
			c = Slop_Mix(c, stone, Slop_Step(size, size * 0.80f, d));
		}
		// A furrow pressed into it, with tyre marks.
		const float rut = Slop_Step(0.075f, 0.030f, fabsf(u - wander));
		c = Slop_Scale(c, 1.0f - 0.17f * rut * (0.55f + 0.45f * ((fmodf(v * 32.0f + fabsf(u - wander) * 46.0f, 1.0f) < 0.45f) ? 1.0f : 0.0f)));
		// Grass creeps in from both sides.
		const float ragged = 0.10f * (Slop_Cloud(u, v, 18, 18, 3, 1955) - 0.5f) + 0.08f * (Slop_Cloud(u, v, 4, 5, 2, 1957) - 0.5f);
		const float verge = 0.085f - u + ragged, middle = u - 0.875f + ragged, grass = SLOP_MAX(verge, middle);
		c = Slop_Scale(c, 1.0f - 0.36f * Slop_Step(-0.035f, 0.0f, grass));
		if (grass > 0.0f)
		{
			c = Slop_Scale(Slop_LawnColor(u, v, 1810), 0.74f + 0.36f * Slop_Step(0.0f, 0.05f, grass));
		}
		Slop_Put(ix, iy, c);
	}
}

// Rock that has had ten thousand years of ice on it, and moss since.
internal void Slop_PaintGranite(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float broad = Slop_Cloud(u, v, 3, 3, 3, 2001), speck = Slop_Cloud(u, v, 60, 60, 1, 2003), groove = Slop_Cloud(u, v, 26, 3, 2, 2005);
		struct SlopRgb c = Slop_Ramp(s_slopStone, 5, 0.12f + broad * 0.52f + (speck - 0.5f) * 0.30f + (groove - 0.5f) * 0.26f);
		c = Slop_Mix(c, Slop_Rgb(0.74f, 0.50f, 0.44f), 0.46f * Slop_Step(0.44f, 0.70f, Slop_Cloud(u, v, 4, 4, 3, 2007)));
		c = Slop_Mix(c, Slop_Rgb(0.16f, 0.15f, 0.20f), 0.55f * Slop_Step(0.80f, 0.92f, speck));
		// Cracks, and what grows in them.
		float own;
		const float bend = 0.02f * (Slop_Cloud(u, v, 9, 9, 2, 2009) - 0.5f);
		// Most of them run out before they meet another.
		const float crack = Slop_PlateEdge(u + bend, v - bend, 3, 2, 2011, &own) + 0.30f * Slop_Step(0.40f, 0.56f, Slop_Cloud(u, v, 5, 5, 2, 2021));
		const float moss = Slop_Step(0.56f, 0.68f, Slop_Cloud(u, v, 5, 5, 3, 2013)) * Slop_Step(0.24f, 0.03f, crack);
		c = Slop_Scale(c, 0.93f + 0.16f * own);
		c = Slop_Mix(c, Slop_Ramp(s_slopLeaves, 5, 0.30f + 0.5f * Slop_Cloud(u, v, 40, 40, 2, 2015)), moss * 0.9f);
		c = Slop_Scale(c, 1.0f - 0.66f * Slop_Step(0.034f, 0.008f, crack));
		// Lichen: pale rings and yellow blots.
		for (s32 k = 0; k < 9; k++)
		{
			float dx = u - Slop_Hash(k, 1, 2017), dy = v - Slop_Hash(k, 2, 2017);
			dx -= floorf(dx + 0.5f);
			dy -= floorf(dy + 0.5f);
			const float size = 0.030f + 0.045f * Slop_Hash(k, 3, 2017);
			const float d = sqrtf(dx * dx + dy * dy) / size + 0.7f * (Slop_Cloud(u, v, 22, 22, 2, 2019) - 0.5f);
			const struct SlopRgb own2 = (k % 3 == 0) ? Slop_Rgb(0.90f, 0.70f, 0.20f) : Slop_Rgb(0.80f, 0.86f, 0.76f);
			c = Slop_Mix(c, own2, 0.62f * Slop_Step(1.0f, 0.84f, d) * Slop_Lerp(0.55f, 1.0f, Slop_Step(0.4f, 0.8f, d)));
		}
		Slop_Put(ix, iy, c);
	}
}

// Leaves by the thousand. Darker underneath, some of them in bloom.
internal void Slop_PaintHedge(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_Scale(s_slopLeaves[0], 0.55f + 0.5f * Slop_Cloud(u, v, 6, 6, 2, 2031));
		for (s32 k = 0; k < 3; k++)
		{
			// Every leaf lies a little off its place, so look at the neighbours' too.
			const s32 cells = 10 + k * 3;
			const float fx = u * (float)cells, fy = v * (float)cells;
			float best = -1.0f;
			struct SlopRgb leaf = c;
			for (s32 n = 0; n < 9; n++)
			{
				const s32 cx = (s32)fx + n % 3 - 1, cy = (s32)fy + n / 3 - 1, hx = Slop_Mod(cx, cells), hy = Slop_Mod(cy, cells);
				const float turn = 6.2832f * Slop_Hash(hx, hy, 2033 + k), ca = cosf(turn), sa = sinf(turn), top = Slop_Hash(hx, hy, 2039 + k);
				const float dx = fx - (float)cx - 0.1f - 0.8f * Slop_Hash(hx, hy, 2041 + k), dy = fy - (float)cy - 0.1f - 0.8f * Slop_Hash(hx, hy, 2043 + k);
				const float along = dx * ca + dy * sa, side = dy * ca - dx * sa, across = fabsf(side);
				const float width = 0.34f * (1.0f - along * along * 2.6f);
				if ((across < width) && (top > best))
				{
					// One half of each catches the light, and the ones on top most.
					best = top;
					const float light = 0.12f + 0.15f * (float)k + 0.26f * top + ((side > 0.0f) ? 0.11f : 0.0f);
					leaf = Slop_Scale(Slop_Ramp(s_slopLeaves, 5, light), (across < 0.030f) ? 1.20f : ((across > width - 0.06f) ? 0.74f : 1.0f));
				}
				if ((k == 2) && (Slop_Hash(hx, hy, 2037) < 0.05f))
				{
					const float d = sqrtf(dx * dx + dy * dy), star = 0.36f + 0.11f * cosf(5.0f * atan2f(dy, dx));
					if (d < star)
					{
						best = 2.0f;
						leaf = (d < 0.12f) ? Slop_Rgb(1.0f, 0.82f, 0.20f) : Slop_Rgb(0.84f, 0.66f, 0.96f);
					}
				}
			}
			c = leaf;
		}
		Slop_Put(ix, iy, c);
	}
}

// Boards stained red, once every few summers.
internal struct SlopRgb Slop_FalunColor(float u, float v, float boards)
{
	const float x = u * boards;
	const s32 board = (s32)x;
	const float edge = x - (float)board, grain = Slop_Noise(u * 60.0f, v * 5.0f, 60, 5, 2051), worn = Slop_Cloud(u, v, 10, 4, 3, 2053);
	struct SlopRgb c = Slop_Ramp(s_slopFalun, 5, 0.34f + 0.22f * Slop_Hash(board, 1, 2055) + 0.24f * (grain - 0.5f) + 0.30f * (worn - 0.5f));
	c = Slop_Mix(c, Slop_Rgb(0.55f, 0.46f, 0.42f), 0.55f * Slop_Step(0.62f, 0.80f, worn));
	// A narrow strip nailed over every joint.
	c = (edge < 0.20f) ? Slop_Scale(c, (edge < 0.04f) ? 0.55f : 1.18f) : ((edge < 0.27f) ? Slop_Scale(c, 0.55f) : c);
	return c;
}

internal void Slop_PaintWindowed(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_FalunColor(u, v, 8.0f);
		const float dx = fabsf(x - 64.0f), dy = fabsf(y - 60.0f), wood = 0.90f + 0.16f * Slop_Cloud(u, v, 24, 8, 2, 2061);
		if ((dx < 36.0f) && (dy < 40.0f))
		{
			// White frames, six panes, and somebody's curtains.
			const b32 frame = (dx > 28.0f) || (dy > 32.0f) || (dx < 2.6f) || ((dy < 32.0f) && (fmodf(y - 28.0f, 21.4f) < 3.4f));
			const float sky = Slop_Clamp((y - 28.0f) / 64.0f, 0.0f, 1.0f);
			struct SlopRgb glass = Slop_Mix(Slop_Rgb(0.20f, 0.30f, 0.42f), Slop_Rgb(0.08f, 0.10f, 0.16f), sky);
			glass = Slop_Mix(glass, Slop_Rgb(0.76f, 0.90f, 0.98f), 0.55f * Slop_Step(5.0f, 2.0f, fabsf(fmodf(x + y * 0.8f, 58.0f) - 24.0f)));
			const float hang = 28.0f - 13.0f * Slop_Step(0.0f, 0.62f, sky) - 9.0f * Slop_Step(0.62f, 1.0f, sky);
			glass = (dx > hang) ? Slop_Scale(Slop_Rgb(0.96f, 0.94f, 0.86f), 0.72f + 0.24f * sinf(dx * 1.6f)) : glass;
			c = frame ? Slop_Scale(Slop_Rgb(0.95f, 0.94f, 0.88f), wood * (((dx > 34.5f) || (dy > 38.5f)) ? 0.62f : 1.0f)) : glass;
		}
		else if ((dx < 40.0f) && (y > 98.0f) && (y < 104.0f))
		{
			c = Slop_Scale(Slop_Rgb(0.92f, 0.91f, 0.86f), wood);
		}
		else if ((dx < 40.0f) && (y >= 104.0f) && (y < 109.0f))
		{
			c = Slop_Scale(c, 0.55f);
		}
		Slop_Put(ix, iy, c);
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

internal void Slop_PaintBirchBark(void)
{
	SLOP_PAINT(64, 128)
	{
		SLOP_UV;
		const float peel = Slop_Cloud(u, v, 3, 24, 3, 2121);
		struct SlopRgb c = Slop_Mix(Slop_Rgb(0.70f, 0.66f, 0.62f), Slop_Rgb(1.0f, 0.98f, 0.93f), 0.25f + 1.1f * peel);
		for (s32 k = 0; k < 14; k++)
		{
			// Black scars, wider than they are high.
			float dx = u - Slop_Hash(k, 1, 2123), dy = v - ((float)k + Slop_Hash(k, 2, 2123)) / 14.0f;
			dx -= floorf(dx + 0.5f);
			dy -= floorf(dy + 0.5f);
			const float wide = 0.07f + 0.20f * Slop_Hash(k, 3, 2123), high = 0.010f + 0.016f * Slop_Hash(k, 4, 2123);
			const float d = dx * dx / (wide * wide) + dy * dy / (high * high);
			c = Slop_Mix(c, Slop_Rgb(0.13f, 0.11f, 0.13f), Slop_Step(1.15f, 0.75f, d));
		}
		Slop_Put(ix, iy, Slop_Scale(c, 0.82f + 0.22f * Slop_Step(0.0f, 0.5f, 1.0f - fabsf(u - 0.4f) * 1.6f)));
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

// Slanted split poles between pairs of stakes, tied with withies.
internal void Slop_PaintFence(void)
{
	SLOP_PAINT(128, 64)
	{
		SLOP_UV;
		const float post = fmodf(x + 16.0f, 64.0f);
		b32 put = false;
		struct SlopRgb c = {0.0f, 0.0f, 0.0f};
		for (s32 k = -1; k < 8; k++)
		{
			// Three down on every picture: the next one goes on where this ends.
			const float d = y - 72.0f + (float)k * 12.8f + (x - 64.0f) * 0.30f - 2.0f * sinf((float)k * 2.0944f);
			if (fabsf(d) < 4.2f)
			{
				const float grain = Slop_Cloud(u, v, 5, 30, 2, 2151);
				c = Slop_Scale(Slop_Mix(Slop_Rgb(0.50f, 0.46f, 0.43f), Slop_Rgb(0.88f, 0.84f, 0.76f), grain), 1.0f - 0.16f * (d + 1.0f));
				put = true;
			}
		}
		if ((fabsf(post - 13.0f) < 3.0f) || (fabsf(post - 22.0f) < 3.0f))
		{
			const float d = (post < 17.5f) ? post - 13.0f : post - 22.0f;
			c = Slop_Scale(Slop_Mix(Slop_Rgb(0.40f, 0.34f, 0.31f), Slop_Rgb(0.74f, 0.67f, 0.58f), Slop_Cloud(u, v, 40, 6, 2, 2153)), 1.0f - 0.12f * d);
			put = true;
		}
		if ((post > 9.0f) && (post < 26.0f) && ((fabsf(y - 18.0f) < 1.8f) || (fabsf(y - 44.0f) < 1.8f)))
		{
			c = Slop_Rgb(0.34f, 0.22f, 0.13f);
			put = true;
		}
		if (put && (y > 1.0f))
		{
			Slop_Put(ix, iy, c);
		}
	}
}

// A crown of leaves: many small dabs, with sky between them at the rim.
internal void Slop_PaintBirchLeaves(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		struct SlopRgb c = {0.0f, 0.0f, 0.0f};
		b32 put = false;
		for (s32 k = 0; k < 230; k++)
		{
			// Twigs hang down from the middle: the crown is widest below its middle.
			const float a = Slop_Hash(k, 1, 2161) * 6.2832f, r = sqrtf(Slop_Hash(k, 2, 2161));
			const float cy = 0.50f + 0.45f * r * sinf(a),
			            wide = 0.44f * sqrtf(Slop_Clamp(cy * 1.9f, 0.0f, 1.0f)) * ((cy > 0.75f) ? 1.0f - (cy - 0.75f) * 1.2f : 1.0f);
			const float cx = 0.50f + wide * r * cosf(a), front = (float)k / 230.0f;
			const float dx = (u - cx) * (1.0f + 0.3f * Slop_Hash(k, 3, 2161)), dy = (v - cy) * 0.78f;
			const float size = 0.030f + 0.026f * Slop_Hash(k, 4, 2161), d = sqrtf(dx * dx + dy * dy);
			if (d < size)
			{
				const float light = 0.20f + 0.44f * front + 0.34f * (0.55f - cy) - 0.20f * (dx + dy) / size;
				c = Slop_Ramp(s_slopLeaves, 5, light);
				put = true;
			}
		}
		if (put)
		{
			Slop_Put(ix, iy, c);
		}
	}
}

internal void Slop_PaintFir(void)
{
	local_persist const struct SlopRgb needles[] = {
	    {0.03f, 0.10f, 0.10f}, {0.06f, 0.20f, 0.15f}, {0.12f, 0.32f, 0.18f}, {0.24f, 0.46f, 0.22f}, {0.46f, 0.64f, 0.32f}};
	SLOP_PAINT(128, 256)
	{
		SLOP_UV;
		const float side = u - 0.5f;
		if ((v > 0.90f) && (fabsf(side) < 0.035f))
		{
			Slop_Put(ix, iy, Slop_Rgb(0.30f, 0.20f, 0.15f));
			continue;
		}
		// Tiers of drooping branches, each over the one below it.
		for (s32 k = 0; k < 11; k++)
		{
			const float at = 0.035f + 0.078f * (float)k, reach = 0.05f + 0.041f * (float)k + 0.02f * Slop_Hash(k, 1, 2171);
			const float out = fabsf(side) / reach, droop = at + 0.075f + 0.055f * out * out * (0.4f + 0.06f * (float)k);
			const float fringe = 0.030f * Slop_Noise(u * 34.0f, (float)k, 64, 32, 2173) + 0.018f * Slop_Noise(u * 80.0f, (float)k, 128, 32, 2175);
			if ((out < 1.0f) && (v < droop + fringe) && (v > at - 0.02f + 0.085f * out))
			{
				const float up = (droop + fringe - v) / 0.10f;
				const float light = 0.12f + 0.52f * Slop_Clamp(up, 0.0f, 1.0f) * (0.6f + 0.4f * Slop_Noise(u * 50.0f, v * 60.0f, 64, 64, 2177)) -
				                    ((side > 0.0f) ? 0.12f : -0.08f);
				Slop_Put(ix, iy, Slop_Ramp(needles, 5, light));
				break;
			}
		}
	}
}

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

internal void Slop_PaintReed(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float up = 1.0f - v;
		for (s32 k = 25; k >= 0; k--)
		{
			const b32 cat = (k % 6) == 2;
			const float tall = 0.58f + 0.38f * Slop_Hash(k, 1, 2191), t = up / tall, foot = 0.06f + 0.88f * ((float)((k * 11) % 26) + 0.5f) / 26.0f;
			if (t > 1.0f)
			{
				continue;
			}
			const float d = u - foot - (Slop_Hash(k, 2, 2191) - 0.5f) * 0.24f * t * t;
			if (cat && (t > 0.74f) && (t < 0.95f) && (fabsf(d) < 0.019f))
			{
				Slop_Put(ix, iy, Slop_Rgb(0.42f - 6.0f * d, 0.25f - 4.0f * d, 0.13f));
				break;
			}
			if (fabsf(d) < (cat ? 0.007f : 0.016f * (1.05f - t)))
			{
				Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.22f, 0.36f, 0.12f), Slop_Rgb(0.80f, 0.82f, 0.40f), t * 0.8f + ((d < 0.0f) ? 0.12f : -0.05f)));
				break;
			}
		}
	}
}

// The lake: it repeats, and so does its moment.
internal struct SlopRgb Slop_LakeColor(float u, float v, float moment)
{
	const float turn = 6.2832f, m = moment * turn;
	const float a = sinf(turn * (u + 2.0f * v) + m) + sinf(turn * (3.0f * u - v) - m) + sinf(turn * (-2.0f * u + 3.0f * v) + 2.0f * m);
	const float bu = u + 0.022f * sinf(turn * 2.0f * v + m), bv = v + 0.022f * cosf(turn * 2.0f * u - m);
	const float fine = sinf(turn * (5.0f * bu + 2.0f * bv) + m) + sinf(turn * (-3.0f * bu + 6.0f * bv) - m) + sinf(turn * (2.0f * bu + 7.0f * bv) + 2.0f * m);
	const float wave = 0.5f + 0.09f * a + 0.10f * fine;
	struct SlopRgb c = Slop_Ramp(s_slopWaters, 6, 0.04f + 0.62f * wave);
	return Slop_Mix(c, s_slopWaters[5], 0.8f * Slop_Step(0.88f, 0.99f, wave));
}

internal void Slop_PaintViperSkin(void)
{
	SLOP_PAINT(64, 128)
	{
		SLOP_UV;
		// u runs round the body with the back in the middle, v along it.
		const float back = fabsf(u - 0.5f), zig = fabsf(fmodf(v * 4.0f, 1.0f) - 0.5f) * 0.44f - 0.11f;
		const float row = v * 24.0f, scale = fmodf(u * 14.0f + 0.5f * (float)((s32)row & 1), 1.0f) - 0.5f, cut = fmodf(row, 1.0f) - 0.5f;
		struct SlopRgb c = Slop_Mix(Slop_Rgb(0.62f, 0.62f, 0.58f), Slop_Rgb(0.88f, 0.86f, 0.74f), Slop_Step(0.30f, 0.48f, back));
		c = Slop_Mix(c, Slop_Rgb(0.10f, 0.09f, 0.12f), Slop_Step(0.105f, 0.085f, fabsf(u - 0.5f - zig)));
		// A row of dots down each side.
		const float dot = fmodf(v * 4.0f + 0.5f, 1.0f) - 0.5f;
		c = Slop_Mix(c, Slop_Rgb(0.14f, 0.12f, 0.14f), Slop_Step(1.0f, 0.7f, (back - 0.36f) * (back - 0.36f) * 700.0f + dot * dot * 16.0f));
		c = Slop_Scale(c, 1.06f - 0.30f * Slop_Step(0.30f, 0.52f, sqrtf(scale * scale + cut * cut)));
		Slop_Put(ix, iy, c);
	}
}

internal void Slop_PaintEgg(enum SlopTexture texture)
{
	const struct SlopRgb white = {0.98f, 0.97f, 0.92f}, ink = {0.09f, 0.06f, 0.08f}, cream = {0.96f, 0.90f, 0.72f}, sun = {1.0f, 0.86f, 0.24f};
	switch ((s32)texture)
	{
	case SLOP_TEX_GRAVEL_A:
		Slop_PaintGravel(0);
		break;
	case SLOP_TEX_GRAVEL_B:
		Slop_PaintGravel(1);
		break;
	case SLOP_TEX_LAWN_A:
		Slop_PaintLawn(0);
		break;
	case SLOP_TEX_LAWN_B:
		Slop_PaintLawn(1);
		break;
	case SLOP_TEX_HEDGE:
		Slop_PaintHedge();
		break;
	case SLOP_TEX_COTTAGE:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_FalunColor(u, v, 8.0f));
		}
		break;
	case SLOP_TEX_PANES:
		Slop_PaintWindowed();
		break;
	case SLOP_TEX_SHINGLE:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			// Curved tiles, row over row.
			const float row = v * 8.0f, up = fmodf(row, 1.0f), wave = fmodf(u * 8.0f, 1.0f);
			const float tone = Slop_Hash((s32)(u * 8.0f), (s32)row, 2201), old = Slop_Cloud(u, v, 4, 4, 3, 2203);
			struct SlopRgb c =
			    Slop_Mix(Slop_Rgb(0.42f, 0.17f, 0.12f), Slop_Rgb(0.82f, 0.42f, 0.26f), 0.24f + 0.34f * tone + 0.36f * sinf(wave * 3.1416f) - 0.1f);
			c = Slop_Mix(c, Slop_Rgb(0.38f, 0.44f, 0.24f), 0.60f * Slop_Step(0.56f, 0.72f, old));
			c = Slop_Scale(c, (up > 0.86f) ? 0.46f : ((wave < 0.10f) ? 0.6f : (0.82f + 0.24f * up)));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_GRANITE:
		Slop_PaintGranite();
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
	case SLOP_TEX_BIRCH:
		Slop_PaintBirchBark();
		break;
	case SLOP_TEX_WHITEWOOD:
		SLOP_PAINT(32, 32)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_Scale(Slop_Rgb(0.95f, 0.94f, 0.88f), 0.80f + 0.26f * Slop_Cloud(u, v, 9, 3, 2, 2221)));
		}
		break;
	case SLOP_TEX_DOOR:
		SLOP_PAINT(64, 128)
		{
			SLOP_UV;
			const float dx = fabsf(x - 32.0f), grain = 0.80f + 0.3f * Slop_Cloud(u, v, 14, 4, 2, 2231);
			struct SlopRgb c = Slop_Scale(Slop_Rgb(0.95f, 0.94f, 0.88f), grain);
			if ((dx < 24.0f) && (y > 9.0f))
			{
				// Green, with two panels and a brass handle.
				c = Slop_Scale(Slop_Rgb(0.26f, 0.46f, 0.36f), grain);
				const float py = (y < 68.0f) ? fabsf(y - 40.0f) - 20.0f : fabsf(y - 98.0f) - 20.0f, edge = SLOP_MAX(dx - 15.0f, py);
				c = Slop_Scale(c, (edge < -3.0f) ? 0.86f : ((edge < 0.0f) ? 0.55f : 1.0f));
				c = (hypotf(x - 50.0f, y - 70.0f) < 2.8f) ? Slop_Rgb(1.0f, 0.86f, 0.40f) : c;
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
	case SLOP_TEX_CLOTH:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			// Checked, like every kitchen towel.
			const b32 a = fmodf(u * 4.0f, 1.0f) < 0.5f, b = fmodf(v * 4.0f, 1.0f) < 0.5f;
			const float weave = 0.90f + 0.14f * Slop_Cloud(u, v, 30, 30, 1, 2261);
			Slop_Put(ix, iy, Slop_Scale((a && b) ? Slop_Rgb(0.80f, 0.20f, 0.20f) : ((a || b) ? Slop_Rgb(0.95f, 0.60f, 0.56f) : white), weave));
		}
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
	case SLOP_TEX_GLASS:
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float px = fabsf(fmodf(x + 2.0f, 42.0f) - 2.0f), py = fabsf(fmodf(y + 2.0f, 62.0f) - 2.0f),
			            wood = 0.84f + 0.2f * Slop_Cloud(u, v, 12, 12, 2, 2281);
			// Bars, and on the glass between them only what light it throws back.
			const float gleam = fabsf(fmodf(x * 0.9f + y + 20.0f, 74.0f) - 30.0f);
			if ((px < 3.0f) || (py < 3.0f))
			{
				Slop_Put(ix, iy, Slop_Scale(white, wood));
			}
			else if ((gleam < 5.0f) || ((gleam > 8.0f) && (gleam < 10.0f)))
			{
				Slop_Put(ix, iy, Slop_Rgb(0.80f, 0.93f, 0.96f));
			}
		}
		break;
	case SLOP_TEX_BIRCH_LEAVES:
		Slop_PaintBirchLeaves();
		break;
	case SLOP_TEX_FIR:
		Slop_PaintFir();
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
		Slop_PaintSignBoard(Slop_Rgb(0.18f, 0.34f, 0.56f), Slop_Rgb(0.94f, 0.92f, 0.86f));
		Slop_Letters("KIILT{V{", 10.0f, 8.0f, 108.0f, 22.0f, white, sun, ink);
		Slop_Letters("MUNA", 24.0f, 32.0f, 80.0f, 25.0f, sun, Slop_Rgb(0.96f, 0.58f, 0.12f), ink);
		break;
	case SLOP_TEX_SIGN_WEATHER:
		Slop_PaintSignBoard(cream, Slop_Rgb(0.62f, 0.18f, 0.12f));
		Slop_Letters("AIVAN JOKA", 9.0f, 9.0f, 110.0f, 18.0f, Slop_Rgb(0.18f, 0.24f, 0.50f), Slop_Rgb(0.10f, 0.14f, 0.34f), white);
		Slop_Letters("S{{LL{", 20.0f, 31.0f, 88.0f, 25.0f, Slop_Rgb(0.80f, 0.22f, 0.14f), Slop_Rgb(0.50f, 0.10f, 0.10f), white);
		break;
	case SLOP_TEX_SIGN_SNAKES:
		Slop_PaintSignBoard(sun, ink);
		Slop_Letters("VARO", 34.0f, 7.0f, 60.0f, 18.0f, ink, ink, sun);
		Slop_Letters("K{{RMEIT{", 8.0f, 26.0f, 112.0f, 17.0f, ink, ink, sun);
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			const float body = 51.0f + 3.6f * sinf(x * 0.24f), thick = (x > 92.0f) ? 3.4f : 2.4f * Slop_Step(18.0f, 40.0f, x);
			if ((x > 18.0f) && (x < 99.0f) && (fabsf(y - body) < thick))
			{
				Slop_Over(ix, iy, ink, 0.95f);
			}
			else if ((x >= 99.0f) && (x < 108.0f) && (fabsf(fabsf(y - body) - (x - 99.0f) * 0.25f) < 0.7f))
			{
				Slop_Over(ix, iy, Slop_Rgb(0.80f, 0.10f, 0.08f), 0.95f);
			}
		}
		break;
	case SLOP_TEX_SIGN_EGGPLANTS:
		Slop_PaintSignBoard(Slop_Rgb(0.88f, 0.86f, 0.74f), Slop_Rgb(0.30f, 0.46f, 0.24f));
		Slop_Letters("MUNAKOISO", 8.0f, 9.0f, 112.0f, 19.0f, s_slopPurples[2], s_slopPurples[1], white);
		Slop_Letters("2 E/KG", 12.0f, 34.0f, 62.0f, 20.0f, Slop_Rgb(0.74f, 0.18f, 0.12f), Slop_Rgb(0.46f, 0.08f, 0.08f), white);
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			const float ax = x - 99.0f, ay = y - 45.0f, dx = ax * 0.42f + ay * 0.90f, dy = ax * 0.90f - ay * 0.42f, in = Slop_PlumpAt(dx, dy, 8.5f, 16.0f);
			if (in > 0.0f)
			{
				Slop_Put(ix, iy, (dy < -10.0f) ? Slop_Rgb(0.32f, 0.54f, 0.18f) : Slop_AubergineColor(dx, dy, 8.5f, in));
			}
		}
		break;
	case SLOP_TEX_SIGN_TOUCH:
		Slop_PaintSignBoard(white, Slop_Rgb(0.76f, 0.14f, 0.12f));
		Slop_Letters("{L{ NOJAA", 10.0f, 8.0f, 108.0f, 21.0f, Slop_Rgb(0.78f, 0.14f, 0.12f), Slop_Rgb(0.54f, 0.08f, 0.08f), white);
		Slop_Letters("MUNAAN", 14.0f, 32.0f, 100.0f, 24.0f, ink, ink, white);
		break;
	case SLOP_TEX_SIGN_FRESH:
		Slop_PaintSignBoard(Slop_Rgb(0.40f, 0.26f, 0.16f), Slop_Rgb(0.72f, 0.56f, 0.36f));
		Slop_Letters("TUOREITA", 12.0f, 8.0f, 104.0f, 21.0f, white, cream, ink);
		Slop_Letters("MUNIA", 20.0f, 32.0f, 88.0f, 24.0f, sun, Slop_Rgb(0.98f, 0.66f, 0.18f), ink);
		break;
	case SLOP_TEX_SIGN_STAIRS:
		Slop_PaintSignBoard(Slop_Rgb(0.16f, 0.13f, 0.15f), Slop_Rgb(0.80f, 0.64f, 0.36f));
		Slop_Letters("EI", 50.0f, 7.0f, 28.0f, 18.0f, Slop_Rgb(1.0f, 0.40f, 0.26f), Slop_Rgb(0.86f, 0.16f, 0.12f), ink);
		Slop_Letters("STAIRWAYTA", 8.0f, 29.0f, 112.0f, 24.0f, white, cream, ink);
		break;
	case SLOP_TEX_SIGN_SAUNA:
		Slop_PaintSignBoard(Slop_Rgb(0.62f, 0.44f, 0.27f), Slop_Rgb(0.30f, 0.19f, 0.12f));
		Slop_Letters("SAUNA", 20.0f, 8.0f, 88.0f, 24.0f, ink, Slop_Rgb(0.30f, 0.12f, 0.08f), cream);
		Slop_Letters("ON L{MMIN", 16.0f, 37.0f, 96.0f, 18.0f, Slop_Rgb(0.80f, 0.20f, 0.10f), Slop_Rgb(0.60f, 0.10f, 0.08f), cream);
		break;
	default:
		if ((texture >= SLOP_TEX_WATER_0) && (texture < SLOP_TEX_WATER_0 + 8))
		{
			SLOP_PAINT(128, 128)
			{
				SLOP_UV;
				Slop_Put(ix, iy, Slop_LakeColor(u, v, (float)(texture - SLOP_TEX_WATER_0) * 0.125f));
			}
		}
		break;
	}
}

#endif
