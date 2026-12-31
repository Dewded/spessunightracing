#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: the second track's own pictures. Cold steel, hot metal, and slop in
// everything. The brushes are in SlopCupArt.c.

#if defined(CTR_NATIVE)

global_variable const struct SlopRgb s_slopSteel[5] = {
    {0.12f, 0.12f, 0.18f}, {0.22f, 0.23f, 0.31f}, {0.35f, 0.37f, 0.44f}, {0.50f, 0.52f, 0.57f}, {0.70f, 0.71f, 0.72f}};
global_variable const struct SlopRgb s_slopHeat[6] = {{0.09f, 0.05f, 0.08f}, {0.24f, 0.08f, 0.08f}, {0.58f, 0.13f, 0.05f},
                                                      {0.96f, 0.36f, 0.05f}, {1.00f, 0.70f, 0.18f}, {1.00f, 0.96f, 0.66f}};
global_variable const struct SlopRgb s_slopGolds[5] = {
    {0.34f, 0.16f, 0.06f}, {0.66f, 0.37f, 0.08f}, {0.92f, 0.64f, 0.14f}, {1.00f, 0.86f, 0.36f}, {1.00f, 0.99f, 0.80f}};

// How far a point is from where two plates meet, in cells.
internal float Slop_PlateEdge(float u, float v, s32 nx, s32 ny, s32 seed, float *own)
{
	const float x = u * (float)nx, y = v * (float)ny;
	const s32 ix = (s32)floorf(x), iy = (s32)floorf(y);
	float one = 9.0f, two = 9.0f;
	for (s32 j = -1; j <= 1; j++)
	{
		for (s32 i = -1; i <= 1; i++)
		{
			const s32 cx = Slop_Mod(ix + i, nx), cy = Slop_Mod(iy + j, ny);
			const float dx = (float)(ix + i) + 0.15f + 0.7f * Slop_Hash(cx, cy, seed) - x,
			            dy = (float)(iy + j) + 0.15f + 0.7f * Slop_Hash(cx, cy, seed + 1) - y;
			const float d = sqrtf(dx * dx + dy * dy);
			if (d < one)
			{
				two = one;
				one = d;
				*own = Slop_Hash(cx, cy, seed + 2);
			}
			else
			{
				two = SLOP_MIN(two, d);
			}
		}
	}
	return two - one;
}

internal struct SlopRgb Slop_SteelColor(float u, float v, float light, s32 seed)
{
	const float broad = Slop_Cloud(u, v, 3, 3, 3, seed), grain = Slop_Cloud(u, v, 34, 30, 2, seed + 1), brush = Slop_Cloud(u, v, 3, 40, 2, seed + 2);
	return Slop_Ramp(s_slopSteel, 5, light + (broad - 0.5f) * 0.44f + (grain - 0.5f) * 0.16f + (brush - 0.5f) * 0.16f);
}

internal struct SlopRgb Slop_Rust(struct SlopRgb c, float amount, float tone)
{
	return Slop_Mix(c, Slop_Mix(Slop_Rgb(0.30f, 0.13f, 0.09f), Slop_Rgb(0.72f, 0.38f, 0.17f), tone), amount);
}

// A rivet: 1 on it, and how lit it is there.
internal float Slop_Rivet(float dx, float dy, float size, float *lit)
{
	const float d = sqrtf(dx * dx + dy * dy) / size;
	*lit = 0.55f - 0.5f * (dx + dy) / size;
	return Slop_Step(1.05f, 0.90f, d);
}

// The left half of the production line, from the road's edge to its middle: rubber with
// cleats on it that has run for years, and the steel it runs in. The right half is the
// same in the mirror.
internal void Slop_PaintLine(float moved)
{
	SLOP_PAINT(128, 64)
	{
		SLOP_UV;
		const float run = fmodf(y + moved, 64.0f), w = run / 64.0f, out = 128.0f - x;
		struct SlopRgb c;
		if (x < 9.0f)
		{
			// This stays where it is.
			float lit;
			const float bolt = Slop_Rivet(x - 4.5f, fmodf(y, 32.0f) - 16.0f, 2.6f, &lit);
			c = Slop_SteelColor(u, v, 0.52f, 2361);
			c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, lit), bolt);
			c = Slop_Scale(c, (x > 7.0f) ? 0.45f : 1.0f);
		}
		else
		{
			const float broad = Slop_Cloud(u, w, 3, 2, 3, 2363), grain = Slop_Cloud(u, w, 40, 20, 2, 2365), slat = fmodf(run, 16.0f);
			c = Slop_Scale(Slop_Mix(Slop_Rgb(0.20f, 0.18f, 0.24f), Slop_Rgb(0.33f, 0.30f, 0.34f), broad), 0.80f + 0.40f * grain);
			// Rubbed bright where most things slide.
			c = Slop_Mix(c, Slop_Rgb(0.46f, 0.43f, 0.47f), 0.40f * Slop_Step(34.0f, 8.0f, fabsf(out - 52.0f)) * grain);
			// An arrow over the middle, most of it still there.
			const float tip = run - 12.0f - out * 0.62f;
			const float arrow = Slop_Step(0.0f, 1.2f, tip) * Slop_Step(15.0f, 13.8f, tip) * Slop_Step(47.0f, 45.8f, out);
			c = Slop_Mix(c, Slop_Rgb(0.96f, 0.64f, 0.16f), arrow * 0.88f * Slop_Step(0.24f, 0.42f, 0.5f * (grain + broad)));
			c = Slop_Scale(c, (slat < 1.5f) ? 1.42f : ((slat < 3.5f) ? 0.56f : 1.0f));
			c = Slop_Scale(c, Slop_Lerp(0.55f, 1.0f, Slop_Step(9.0f, 16.0f, x)));
		}
		Slop_Put(ix, iy, c);
	}
}

// The factory's road: steel plates as wide as two lanes, with treads where they
// have not been worn off.
internal void Slop_PaintDeck(s32 variant)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const s32 seed = 2100 + variant * 40;
		const float in = Slop_Inside(u, v, 0.14f);
		struct SlopRgb c = Slop_SteelColor(u, v, 0.44f, 2101);
		c = Slop_Scale(c, 1.0f + in * 0.34f * (Slop_Cloud(u, v, 2, 2, 2, seed) - 0.5f));
		// Treads: short bars, every other one the other way.
		const float worn = Slop_Cloud(u, v, 3, 3, 3, seed + 3);
		const float tread = Slop_Step(0.38f, 0.52f, worn) * Slop_Step(0.02f, 0.06f, SLOP_MIN(SLOP_MIN(u, 1.0f - u), SLOP_MIN(v, 1.0f - v)));
		{
			const float gx = x / 10.667f, gy = y / 10.667f;
			const s32 cx = (s32)floorf(gx), cy = (s32)floorf(gy);
			const float dx = gx - (float)cx - 0.5f, dy = gy - (float)cy - 0.5f;
			const float flip = ((cx + cy) & 1) ? 1.0f : -1.0f;
			const float along = (dx + dy * flip) * 0.7071f, across = (dy - dx * flip) * 0.7071f;
			const float bar = Slop_Step(0.20f, 0.10f, fabsf(across)) * Slop_Step(0.44f, 0.34f, fabsf(along));
			const float shade = Slop_Step(0.30f, 0.16f, fabsf(across - 0.10f)) * Slop_Step(0.50f, 0.36f, fabsf(along)) * (1.0f - bar);
			c = Slop_Scale(c, 1.0f - 0.42f * shade * tread);
			c = Slop_Mix(c, s_slopSteel[4], bar * tread * (0.30f + 0.30f * Slop_Hash(cx & 7, cy & 7, 2109)));
		}
		// What is left of a yellow line along the plates' edge.
		const float line = Slop_Step(0.030f, 0.024f, fabsf(u - 0.10f)) * Slop_Step(0.40f, 0.55f, Slop_Cloud(u, v, 12, 10, 3, 2111));
		c = Slop_Mix(c, Slop_Rgb(0.90f, 0.64f, 0.12f), line * 0.78f);
		// Rust, oil, and rubber.
		const float rust = Slop_Step(0.56f, 0.78f, Slop_Cloud(u, v, 5, 4, 3, seed + 7)) * in;
		c = Slop_Rust(c, rust * 0.72f, Slop_Cloud(u, v, 20, 20, 2, 2113));
		const float oil = Slop_Step(0.60f, 0.70f, Slop_Cloud(u, v, 3, 4, 3, seed + 9)) * in;
		c = Slop_Mix(c, Slop_Rgb(0.08f, 0.07f, 0.13f), oil * 0.66f);
		for (s32 k = 0; k < 2; k++)
		{
			const float at = 0.38f + 0.26f * (float)k + 0.025f * sinf(v * 6.2832f + (float)k);
			c = Slop_Scale(c, 1.0f - 0.30f * Slop_Step(0.045f, 0.018f, fabsf(u - at)) * (0.4f + 0.8f * Slop_Cloud(u, v, 30, 5, 2, 2115 + k)));
		}
		// Seams, welded over in one of them, and the rivets along them.
		const float ex = SLOP_MIN(x, 256.0f - x), ey = SLOP_MIN(y, 256.0f - y);
		float seam = Slop_Step(2.6f, 1.0f, SLOP_MIN(ex, ey));
		if (variant == 1)
		{
			const float half = fabsf(y - 128.0f - 0.8f * sinf(x * 0.35f));
			seam = SLOP_MAX(seam, Slop_Step(2.4f, 1.0f, half));
			c = Slop_Mix(c, Slop_Rgb(0.62f, 0.55f, 0.52f), 0.55f * Slop_Step(5.5f, 3.0f, half) * (0.5f + 0.5f * sinf(x * 1.2f)));
		}
		c = Slop_Scale(c, 1.0f - 0.66f * seam);
		{
			const float rx = fmodf(x + 16.0f, 32.0f) - 16.0f, ry = fmodf(y + 16.0f, 32.0f) - 16.0f;
			float lit = 0.0f;
			const float side = Slop_Rivet(ex - 8.0f, ry, 2.7f, &lit) * ((ey > 12.0f) ? 1.0f : 0.0f);
			c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, 0.25f + 0.75f * lit), side * 0.9f);
			const float end = Slop_Rivet(rx, ey - 8.0f, 2.7f, &lit) * ((ex > 12.0f) ? 1.0f : 0.0f);
			c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, 0.25f + 0.75f * lit), end * 0.9f);
		}
		Slop_Put(ix, iy, c);
	}
}

// Machine wall: plates of all sizes, louvres, and somebody's idea of a window.
internal void Slop_PaintPanel(s32 variant)
{
	const b32 lettered = variant == 2;
	const struct SlopRgb green[2] = {{0.24f, 0.36f, 0.34f}, {0.34f, 0.50f, 0.46f}}, red[2] = {{0.40f, 0.16f, 0.13f}, {0.56f, 0.24f, 0.18f}};
	variant &= 1;
	SLOP_PAINT(256, 128)
	{
		SLOP_UV;
		local_persist const float cut[2][5] = {{0.0f, 88.0f, 152.0f, 208.0f, 256.0f}, {0.0f, 64.0f, 120.0f, 200.0f, 256.0f}};
		local_persist const float split[2][4] = {{128.0f, 70.0f, 128.0f, 52.0f}, {84.0f, 128.0f, 44.0f, 128.0f}};
		s32 k = 0;
		while ((k < 3) && (x >= cut[variant][k + 1]))
		{
			k++;
		}
		const b32 low = y > split[variant][k];
		const float x0 = cut[variant][k], x1 = cut[variant][k + 1], y0 = low ? split[variant][k] : 0.0f, y1 = low ? 128.0f : split[variant][k];
		const float dx = SLOP_MIN(x - x0, x1 - x), dy = SLOP_MIN(y - y0, y1 - y), edge = SLOP_MIN(dx, dy);
		const s32 plate = k * 2 + (low ? 1 : 0) + variant * 8;
		const float tone = Slop_Hash(plate, 1, 2201), hue = Slop_Hash(plate, 2, 2201);
		struct SlopRgb c = Slop_SteelColor(u, v, 0.34f + 0.16f * tone, 2203);
		// Some were painted once.
		const float paint = Slop_Step(0.38f, 0.46f, Slop_Cloud(u, v, 9, 6, 3, 2205 + variant));
		const struct SlopRgb *coat = (hue > 0.72f) ? red : green;
		c = Slop_Mix(c, Slop_Mix(coat[0], coat[1], Slop_Cloud(u, v, 6, 4, 2, 2207)), (hue > 0.40f) ? paint * 0.85f : 0.0f);
		// Louvres in a few.
		if ((plate % 5) == 1)
		{
			const float lx = SLOP_MIN(x - x0, x1 - x) - 14.0f, ly = SLOP_MIN(y - y0, y1 - y) - 12.0f;
			if ((lx > 0.0f) && (ly > 0.0f))
			{
				const float slat = fmodf(y - y0 - 12.0f, 9.0f);
				c = (slat < 4.0f) ? Slop_Rgb(0.05f, 0.04f, 0.08f) : Slop_Scale(c, (slat < 5.6f) ? 1.55f : 0.95f);
			}
		}
		// Dirt runs down from the seams.
		const float run = Slop_Cloud(u, 0.5f, 48, 1, 1, 2209) * Slop_Step(0.9f, 0.0f, (y - y0) / SLOP_MAX(y1 - y0, 1.0f));
		c = Slop_Rust(c, 0.75f * Slop_Step(0.50f, 0.85f, run + 0.24f * (Slop_Cloud(u, v, 8, 6, 2, 2211) - 0.4f)), Slop_Cloud(u, v, 26, 9, 2, 2213));
		c = Slop_Scale(c, (edge < 1.3f) ? 0.30f : ((edge < 3.0f) ? ((x - x0 < 3.0f) || (y - y0 < 3.0f) ? 1.35f : 0.70f) : 1.0f));
		float lit = 0.0f;
		const float rx = fmodf(x - x0, 20.0f) - 10.0f, ry = fmodf(y - y0, 20.0f) - 10.0f;
		float rivet = Slop_Rivet(rx, dy - 7.0f, 2.2f, &lit) * ((dx > 5.0f) ? 1.0f : 0.0f);
		c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, 0.20f + 0.8f * lit), rivet * 0.85f);
		rivet = Slop_Rivet(dx - 7.0f, ry, 2.2f, &lit) * ((dy > 12.0f) ? 1.0f : 0.0f);
		c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, 0.20f + 0.8f * lit), rivet * 0.85f);
		Slop_Put(ix, iy, c);
	}
	const struct SlopRgb stencil = {0.92f, 0.80f, 0.46f}, shade = {0.12f, 0.12f, 0.16f};
	if (lettered)
	{
		Slop_Letters("6", 158.0f, 34.0f, 40.0f, 60.0f, stencil, Slop_Scale(stencil, 0.8f), shade);
		Slop_Letters("NOT 7", 14.0f, 34.0f, 62.0f, 26.0f, stencil, Slop_Scale(stencil, 0.8f), shade);
	}
}

// Pipes along a wall. One of them is glass, so that everybody can see what is in it.
internal void Slop_PaintPipes(void)
{
	SLOP_PAINT(256, 128)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_Scale(Slop_SteelColor(u, v, 0.16f, 2231), 0.8f);
		local_persist const float middle[4] = {20.0f, 53.0f, 84.0f, 111.0f}, thick[4] = {15.0f, 13.0f, 11.0f, 9.0f};
		for (s32 k = 0; k < 4; k++)
		{
			const float every = (k == 0) ? 128.0f : ((k == 1) ? 85.333f : ((k == 2) ? 64.0f : 128.0f));
			const float ring = fabsf(fmodf(x + 23.0f * (float)k + 256.0f, every) - every * 0.5f);
			const b32 flange = ring < 6.0f;
			const float reach = thick[k] + (flange ? 3.0f : 0.0f), d = (y - middle[k]) / reach;
			// The shadow it throws on the wall.
			c = Slop_Scale(c, 1.0f - 0.5f * Slop_Step(1.7f, 1.0f, fabsf(d - 0.35f)));
			if (fabsf(d) >= 1.0f)
			{
				continue;
			}
			const float round = sqrtf(1.0f - d * d), light = Slop_Clamp(round * 0.55f - d * 0.42f, 0.0f, 1.0f),
			            glint = Slop_Step(0.16f, 0.05f, fabsf(d + 0.42f));
			const float grime = Slop_Cloud(u, v, 14, 10, 2, 2233 + k);
			if ((k == 1) && !flange)
			{
				c = Slop_SlopColor(v * 1.2f, u * 2.0f, 0.0f);
				c = Slop_Mix(Slop_Scale(c, 0.45f + 0.85f * round), Slop_Rgb(0.92f, 1.0f, 0.86f), glint * 0.75f);
				continue;
			}
			local_persist const struct SlopRgb coat[4] = {{0.56f, 0.58f, 0.66f}, {0.62f, 0.60f, 0.62f}, {0.76f, 0.40f, 0.22f}, {0.44f, 0.56f, 0.56f}};
			c = Slop_Scale(coat[k], 0.22f + 0.95f * light + 0.22f * (grime - 0.5f));
			c = Slop_Rust(c, 0.7f * Slop_Step(0.58f, 0.76f, grime), light);
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.98f, 0.94f), glint * 0.42f);
			c = flange ? Slop_Scale(c, (fabsf(ring - 6.0f) < 1.2f) ? 0.45f : 1.12f) : c;
		}
		// A valve that must never be turned, and has been.
		const float vx = x - 190.0f, vy = y - 82.0f, vr = sqrtf(vx * vx + vy * vy), va = atan2f(vy, vx);
		if ((vr < 23.0f) && ((vr > 16.0f) || (vr < 5.0f) || (fabsf(sinf(va * 1.5f + 0.4f)) < 0.20f)))
		{
			c = Slop_Scale(Slop_Rgb(0.86f, 0.17f, 0.11f), 0.62f + 0.5f * Slop_Step(18.0f, -18.0f, vx + vy));
		}
		Slop_Put(ix, iy, c);
	}
}

// Slop on the floor, glowing: cut out, with a fat edge and a few splashes.
internal void Slop_PaintSpill(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float dx = u - 0.5f, dy = v - 0.5f, a = atan2f(dy, dx), d = sqrtf(dx * dx + dy * dy);
		const float reach = 0.335f + 0.045f * sinf(a * 3.0f + 0.8f) + 0.035f * sinf(a * 5.0f + 2.1f) + 0.022f * sinf(a * 9.0f);
		float in = (reach - d) / 0.13f, lean = 0.10f - (dx + dy) * 0.7f;
		local_persist const float drop[6][3] = {{0.10f, 0.16f, 0.050f}, {0.90f, 0.22f, 0.062f},  {0.86f, 0.88f, 0.048f},
		                                        {0.14f, 0.84f, 0.068f}, {0.50f, 0.055f, 0.036f}, {0.05f, 0.52f, 0.034f}};
		for (s32 k = 0; k < 6; k++)
		{
			const float ex = u - drop[k][0], ey = v - drop[k][1], far = (drop[k][2] - sqrtf(ex * ex + ey * ey)) / 0.05f;
			lean = (far > in) ? 0.2f - (ex + ey) * 5.0f : lean;
			in = SLOP_MAX(in, far);
		}
		if (in < 0.0f)
		{
			continue;
		}
		struct SlopRgb c = Slop_Dollop(Slop_Rgb(0.0f, 0.0f, 0.0f), Slop_SlopColor(u, v, 0.2f), in, lean);
		c = Slop_Mix(c, Slop_Rgb(0.80f, 1.0f, 0.42f), 0.45f * Slop_Step(0.9f, 2.2f, in));
		Slop_Put(ix, iy, c);
	}
}

internal void Slop_PaintHazard(s32 w, s32 h, float wide)
{
	SLOP_PAINT(w, h)
	{
		SLOP_UV;
		const b32 yellow = fmodf(x + y, wide * 2.0f) < wide;
		const float worn = Slop_Cloud(u, v, 6, 6, 3, 2271);
		struct SlopRgb c = yellow ? Slop_Rgb(0.98f, 0.74f, 0.12f) : Slop_Rgb(0.10f, 0.08f, 0.12f);
		c = Slop_Scale(c, 0.78f + 0.40f * worn);
		c = Slop_Mix(c, Slop_SteelColor(u, v, 0.5f, 2273), 0.9f * Slop_Step(0.62f, 0.70f, worn));
		Slop_Put(ix, iy, c);
	}
}

// The rail along the factory's roads: ribs, a hand rail in warning colours.
internal void Slop_PaintRail(void)
{
	SLOP_PAINT(128, 64)
	{
		SLOP_UV;
		const float rib = fabsf(fmodf(x, 42.667f) - 21.333f);
		struct SlopRgb c = Slop_SteelColor(u, v, 0.36f, 2281);
		c = Slop_Scale(c, 0.72f + 0.5f * Slop_Step(0.95f, 0.30f, v));
		c = (rib < 4.0f) ? Slop_Scale(c, (rib > 2.8f) ? 0.55f : 1.45f) : c;
		c = Slop_Rust(c, 0.75f * Slop_Step(0.52f, 0.72f, Slop_Cloud(u, v, 7, 3, 3, 2283) + 0.25f * (v - 0.5f)), Slop_Cloud(u, v, 20, 12, 2, 2285));
		if (y < 17.0f)
		{
			const b32 yellow = fmodf(x + y, 25.6f) < 12.8f;
			c = yellow ? Slop_Rgb(0.98f, 0.72f, 0.12f) : Slop_Rgb(0.11f, 0.09f, 0.13f);
			c = Slop_Scale(c, (y < 3.0f) ? 1.2f : ((y > 14.5f) ? 0.5f : 0.92f));
			c = Slop_Mix(c, Slop_Rgb(0.42f, 0.36f, 0.36f), 0.85f * Slop_Step(0.60f, 0.68f, Slop_Cloud(u, v, 12, 5, 3, 2287)));
		}
		Slop_Put(ix, iy, c);
	}
}

// Latticework, cut out.
internal void Slop_PaintGirder(void)
{
	SLOP_PAINT(128, 64)
	{
		SLOP_UV;
		const float cell = fmodf(x, 64.0f), edge = SLOP_MIN(y, 64.0f - y);
		float t;
		const float one = Slop_LineDistance(cell, y, 0.0f, 4.0f, 64.0f, 60.0f, &t), two = Slop_LineDistance(cell, y, 64.0f, 4.0f, 0.0f, 60.0f, &t);
		const float post = SLOP_MIN(cell, 64.0f - cell);
		const b32 chord = edge < 9.0f;
		if (!chord && (one > 4.4f) && (two > 4.4f) && (post > 4.0f))
		{
			continue;
		}
		struct SlopRgb c = Slop_SteelColor(u, v, 0.44f, 2291);
		c = Slop_Rust(c, 0.8f * Slop_Step(0.48f, 0.70f, Slop_Cloud(u, v, 9, 5, 3, 2293)), Slop_Cloud(u, v, 22, 14, 2, 2295));
		if (chord)
		{
			c = Slop_Scale(c, (edge < 2.0f) ? 1.35f : ((edge > 7.4f) ? 0.45f : 1.0f));
		}
		else
		{
			const float off = SLOP_MIN(SLOP_MIN(one, two), post);
			c = Slop_Scale(c, (off > 3.0f) ? 0.50f : 0.95f);
		}
		// Plates with bolts where the bars meet.
		float lit = 0.0f;
		const float bx = SLOP_MIN(cell, 64.0f - cell), bolt = Slop_Rivet(bx - 5.0f, edge - 4.5f, 2.4f, &lit);
		c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, 0.30f + 0.7f * lit), bolt);
		Slop_Put(ix, iy, c);
	}
}

// Everything the second track has and the first has not.
internal void Slop_PaintFactory(enum SlopTexture texture)
{
	const struct SlopRgb white = {0.98f, 0.95f, 0.82f}, black = {0.10f, 0.07f, 0.12f}, hot[2] = {{1.0f, 0.86f, 0.30f}, {1.0f, 0.46f, 0.08f}},
	                     red[2] = {{0.94f, 0.26f, 0.18f}, {0.66f, 0.08f, 0.10f}}, slop[2] = {{0.88f, 1.0f, 0.50f}, {0.30f, 0.82f, 0.24f}};
	const struct SlopRgb plate = {0.30f, 0.33f, 0.42f}, rim = {0.74f, 0.70f, 0.66f}, yellow = {0.98f, 0.76f, 0.16f}, night = {0.10f, 0.10f, 0.18f};
	switch ((s32)texture)
	{
	case SLOP_TEX_DECK_A:
	case SLOP_TEX_DECK_B:
		Slop_PaintDeck(texture - SLOP_TEX_DECK_A);
		break;
	case SLOP_TEX_PANEL_A:
	case SLOP_TEX_PANEL_B:
	case SLOP_TEX_PANEL_C:
		Slop_PaintPanel(texture - SLOP_TEX_PANEL_A);
		break;
	case SLOP_TEX_PIPES:
		Slop_PaintPipes();
		break;
	case SLOP_TEX_MOLTEN:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_Scale(Slop_LavaColor(u * 2.0f, v * 2.0f), 0.86f)); // flows, see s_slopFlow; how hot it is there comes from the corners
		}
		break;
	case SLOP_TEX_HOT:
		// Metal as it is poured: it runs down the picture.
		SLOP_PAINT(64, 128)
		{
			SLOP_UV;
			const float run = Slop_Noise(u * 6.0f + 0.5f * sinf(v * 6.2832f), v * 3.0f, 6, 3, 2301), skin = Slop_Cloud(u, v, 5, 7, 3, 2303);
			Slop_Put(ix, iy, Slop_Ramp(s_slopHeat, 6, 0.52f + 0.52f * run - 0.42f * Slop_Step(0.52f, 0.76f, skin)));
		}
		break;
	case SLOP_TEX_SPILL:
		Slop_PaintSpill();
		break;
	case SLOP_TEX_HAZARD:
		Slop_PaintHazard(64, 64, 16.0f);
		break;
	case SLOP_TEX_RAIL:
		Slop_PaintRail();
		break;
	case SLOP_TEX_GIRDER:
		Slop_PaintGirder();
		break;
	case SLOP_TEX_CURTAIN:
		// Rubber strips. What goes on behind them is nobody's business.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float strip = u * 6.0f, at = fmodf(strip, 1.0f);
			const s32 k = (s32)strip;
			const float sway = 0.10f * sinf(v * 5.0f + (float)k * 2.0f);
			float tone = 0.20f + 0.34f * sinf(Slop_Clamp(at + sway, 0.0f, 1.0f) * 3.1416f) * (0.75f + 0.4f * Slop_Hash(k, 1, 2311));
			tone *= 0.72f + 0.5f * Slop_Cloud(u, v, 12, 9, 2, 2313);
			struct SlopRgb c = Slop_Rgb(tone * 0.78f, tone * 0.72f, tone);
			c = (y < 13.0f) ? (((s32)(fmodf(x + y, 21.333f) / 10.667f) == 0) ? Slop_Rgb(0.92f, 0.68f, 0.12f) : Slop_Rgb(0.10f, 0.08f, 0.11f)) : c;
			c = Slop_Scale(c, ((at < 0.05f) || (at > 0.95f) || ((y > 13.0f) && (y < 16.0f))) ? 0.35f : 1.0f);
			c = Slop_Mix(c, Slop_Ramp(s_slopGreens, 5, 0.3f + 0.5f * at), 0.8f * Slop_Step(0.62f, 0.67f, Slop_Cloud(u, v, 5, 4, 3, 2315) + 0.14f * v));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_GOLD:
		// Polished by somebody who takes pride in it: a horizon and a window in the shine.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float bend = v + 0.030f * sinf(u * 12.566f) + 0.05f * (Slop_Cloud(u, v, 4, 4, 2, 2321) - 0.5f);
			const float band = 0.5f + 0.5f * sinf(bend * 12.566f), fine = Slop_Cloud(u, v, 24, 3, 2, 2323);
			struct SlopRgb c = Slop_Ramp(s_slopGolds, 5, 0.20f + 0.62f * band * band + 0.22f * (fine - 0.5f));
			const float scratch = Slop_Step(0.05f, 0.0f, fabsf(Slop_Noise(u * 7.0f + v * 4.0f, v * 23.0f - u * 6.0f, 1024, 1024, 2325) - 0.5f));
			c = Slop_Mix(c, s_slopGolds[4], 0.35f * scratch * Slop_Step(0.5f, 0.65f, Slop_Cloud(u, v, 5, 5, 2, 2327)));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_SECRET:
		// What is in the crates? Nobody here says.
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			const float edge = SLOP_MIN(SLOP_MIN(x, 128.0f - x), SLOP_MIN(y, 128.0f - y)), slat = fmodf(x, 21.333f);
			const float grain = Slop_Cloud(u, v, 34, 4, 2, 2331);
			struct SlopRgb c = Slop_Scale(Slop_Mix(Slop_Rgb(0.40f, 0.26f, 0.18f), Slop_Rgb(0.72f, 0.52f, 0.32f), grain), (slat < 1.8f) ? 0.4f : 0.95f);
			if (edge < 14.0f)
			{
				c = Slop_Scale(Slop_SteelColor(u, v, 0.46f, 2333), ((edge < 1.6f) || (edge > 12.4f)) ? 0.45f : 1.05f);
				float lit = 0.0f;
				const float bx = fmodf(x + 2.0f, 24.8f) - 9.0f, by = fmodf(y + 2.0f, 24.8f) - 9.0f;
				const float bolt = Slop_Rivet((SLOP_MIN(x, 128.0f - x) < 14.0f) ? SLOP_MIN(x, 128.0f - x) - 7.0f : bx,
				                              (SLOP_MIN(y, 128.0f - y) < 14.0f) ? SLOP_MIN(y, 128.0f - y) - 7.0f : by, 2.6f, &lit);
				c = Slop_Mix(c, Slop_Ramp(s_slopSteel, 5, 0.3f + 0.7f * lit), bolt);
			}
			Slop_Put(ix, iy, c);
		}
		Slop_Letters("?", 38.0f, 26.0f, 52.0f, 76.0f, slop[0], slop[1], Slop_Rgb(0.10f, 0.14f, 0.08f));
		break;
	case SLOP_TEX_SIGN_WORKS:
		// As long as the building needs it to be.
		SLOP_PAINT(256, 64)
		{
			SLOP_UV;
			const float edge = SLOP_MIN(SLOP_MIN(x, 256.0f - x), SLOP_MIN(y, 64.0f - y));
			struct SlopRgb c = Slop_Scale(Slop_Mix(night, Slop_Rgb(0.20f, 0.18f, 0.30f), Slop_Cloud(u, v, 12, 4, 3, 2341)), 0.9f);
			if (edge < 6.0f)
			{
				// Light bulbs, not all of them.
				const float at = (SLOP_MIN(y, 64.0f - y) < 6.0f) ? x : y;
				const s32 k = (s32)(at / 10.667f);
				const float bx = fmodf(at, 10.667f) - 5.333f, d = sqrtf(bx * bx + (edge - 3.0f) * (edge - 3.0f));
				const b32 dead = Slop_Hash(k, (y < 32.0f) ? 1 : 2, 2343) < 0.2f;
				c = Slop_Scale(rim, (edge < 1.0f) ? 0.4f : 0.5f);
				c = (d < 2.6f) ? (dead ? Slop_Rgb(0.24f, 0.20f, 0.22f) : Slop_Mix(Slop_Rgb(1.0f, 0.98f, 0.8f), hot[0], d / 2.6f)) : c;
			}
			Slop_Put(ix, iy, c);
		}
		Slop_Letters("SLOP", 14.0f, 13.0f, 84.0f, 38.0f, slop[0], slop[1], Slop_Rgb(0.03f, 0.16f, 0.08f));
		Slop_Letters("FACTORY", 108.0f, 14.0f, 136.0f, 36.0f, hot[0], hot[1], Slop_Rgb(0.26f, 0.06f, 0.06f));
		break;
	case SLOP_TEX_SIGN_TEST:
		Slop_PaintSignBoard(Slop_Rgb(0.86f, 0.84f, 0.76f), Slop_Rgb(0.30f, 0.32f, 0.40f));
		Slop_Letters("LEAK", 26.0f, 8.0f, 76.0f, 24.0f, slop[0], slop[1], Slop_Rgb(0.06f, 0.20f, 0.08f));
		Slop_Letters("TSET", 32.0f, 36.0f, 64.0f, 19.0f, black, black, Slop_Rgb(0.94f, 0.92f, 0.86f));
		break;
	case SLOP_TEX_SIGN_MIND:
		Slop_PaintSignBoard(yellow, black);
		Slop_Letters("MIND YOUR", 12.0f, 9.0f, 104.0f, 15.0f, black, black, Slop_Rgb(1.0f, 0.86f, 0.36f));
		Slop_Letters("HAED", 26.0f, 28.0f, 76.0f, 27.0f, red[0], red[1], Slop_Rgb(1.0f, 0.90f, 0.50f));
		break;
	case SLOP_TEX_SIGN_WRONG:
		Slop_PaintSignBoard(Slop_Rgb(0.78f, 0.14f, 0.12f), white);
		Slop_Letters("WRONG", 14.0f, 8.0f, 100.0f, 24.0f, white, white, Slop_Rgb(0.30f, 0.03f, 0.05f));
		Slop_Letters("BLET", 32.0f, 35.0f, 64.0f, 20.0f, yellow, hot[1], Slop_Rgb(0.30f, 0.03f, 0.05f));
		break;
	case SLOP_TEX_SIGN_SECRET:
		Slop_PaintSignBoard(night, Slop_Rgb(0.60f, 0.62f, 0.68f));
		Slop_Letters("TOP", 34.0f, 7.0f, 60.0f, 21.0f, white, white, black);
		Slop_Letters("SERCET", 14.0f, 31.0f, 100.0f, 24.0f, slop[0], slop[1], Slop_Rgb(0.03f, 0.14f, 0.08f));
		break;
	case SLOP_TEX_SIGN_DAYS:
		Slop_PaintSignBoard(Slop_Rgb(0.18f, 0.42f, 0.30f), white);
		Slop_Letters("0 DAYS", 16.0f, 7.0f, 96.0f, 20.0f, yellow, hot[1], black);
		Slop_Letters("SINCE LAST", 14.0f, 30.0f, 100.0f, 11.0f, white, white, Slop_Rgb(0.03f, 0.14f, 0.09f));
		Slop_Letters("LEAK", 38.0f, 43.0f, 52.0f, 14.0f, white, white, Slop_Rgb(0.03f, 0.14f, 0.09f));
		break;
	case SLOP_TEX_SIGN_SHIP:
		Slop_PaintSignBoard(plate, yellow);
		Slop_Letters("SHIPPING", 10.0f, 10.0f, 108.0f, 24.0f, white, white, black);
		Slop_Letters("ALMOST DOEN", 14.0f, 40.0f, 100.0f, 13.0f, slop[0], slop[1], black);
		break;
	case SLOP_TEX_SIGN_PRIZE:
		Slop_PaintSignBoard(Slop_Rgb(0.44f, 0.16f, 0.42f), Slop_Rgb(1.0f, 0.80f, 0.26f));
		Slop_Letters("1ST PLCAE", 9.0f, 9.0f, 110.0f, 26.0f, hot[0], hot[1], Slop_Rgb(0.16f, 0.04f, 0.16f));
		Slop_Letters("YOU ARE A WINRAR", 10.0f, 42.0f, 108.0f, 11.0f, white, white, Slop_Rgb(0.16f, 0.04f, 0.16f));
		break;
	case SLOP_TEX_SIGN_WAY:
		Slop_PaintSignBoard(Slop_Rgb(0.12f, 0.11f, 0.17f), Slop_Rgb(0.56f, 0.58f, 0.64f));
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			if ((x > 8.0f) && (x < 120.0f) && (y > 8.0f) && (y < 56.0f) && (fmodf(x + fabsf(y - 32.0f), 37.333f) < 17.0f))
			{
				Slop_Over(ix, iy, Slop_Mix(slop[0], slop[1], fabsf(y - 32.0f) / 24.0f), 0.96f);
			}
		}
		break;
	default:
		// The line itself.
		if ((texture >= SLOP_TEX_LINE_0) && (texture < SLOP_TEX_LINE_0 + 16))
		{
			Slop_PaintLine((float)(texture - SLOP_TEX_LINE_0) * 4.0f);
		}
		break;
	}
}

#endif
