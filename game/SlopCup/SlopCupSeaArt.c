#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: the fourth track's own pictures. Copper gone green, brass kept shiny,
// and everything a little wet. The brushes are in SlopCupArt.c.

#if defined(CTR_NATIVE)

global_variable const struct SlopRgb s_slopSeaSands[5] = {
    {0.24f, 0.24f, 0.34f}, {0.38f, 0.37f, 0.44f}, {0.56f, 0.52f, 0.52f}, {0.74f, 0.68f, 0.60f}, {0.90f, 0.85f, 0.72f}};
global_variable const struct SlopRgb s_slopSeaRocks[5] = {
    {0.05f, 0.10f, 0.19f}, {0.09f, 0.21f, 0.30f}, {0.15f, 0.35f, 0.42f}, {0.27f, 0.51f, 0.53f}, {0.54f, 0.72f, 0.66f}};
global_variable const struct SlopRgb s_slopEmberRocks[5] = {
    {0.17f, 0.07f, 0.11f}, {0.32f, 0.13f, 0.13f}, {0.52f, 0.25f, 0.17f}, {0.72f, 0.41f, 0.24f}, {0.90f, 0.62f, 0.36f}};
global_variable const struct SlopRgb s_slopGravels[5] = {
    {0.20f, 0.13f, 0.14f}, {0.38f, 0.29f, 0.29f}, {0.58f, 0.49f, 0.47f}, {0.78f, 0.69f, 0.64f}, {1.00f, 0.92f, 0.84f}};
global_variable const struct SlopRgb s_slopCoppers[5] = {
    {0.20f, 0.08f, 0.09f}, {0.42f, 0.19f, 0.13f}, {0.68f, 0.35f, 0.20f}, {0.88f, 0.55f, 0.32f}, {1.00f, 0.82f, 0.58f}};
global_variable const struct SlopRgb s_slopVerdigris[4] = {{0.08f, 0.27f, 0.28f}, {0.18f, 0.46f, 0.43f}, {0.36f, 0.67f, 0.58f}, {0.62f, 0.85f, 0.73f}};
global_variable const struct SlopRgb s_slopBrasses[5] = {
    {0.27f, 0.14f, 0.09f}, {0.54f, 0.32f, 0.11f}, {0.82f, 0.57f, 0.19f}, {0.98f, 0.80f, 0.38f}, {1.00f, 0.97f, 0.76f}};
global_variable const struct SlopRgb s_slopOlgas[5] = {
    {0.30f, 0.04f, 0.07f}, {0.60f, 0.09f, 0.10f}, {0.86f, 0.19f, 0.14f}, {0.98f, 0.36f, 0.20f}, {1.00f, 0.62f, 0.34f}};

// Copper that has been under water for a hundred years: green where the wet runs.
internal struct SlopRgb Slop_CopperColor(float u, float v, float light, float green, s32 seed)
{
	const float broad = Slop_Cloud(u, v, 3, 3, 3, seed), brush = Slop_Cloud(u, v, 4, 36, 2, seed + 1), grain = Slop_Cloud(u, v, 30, 30, 2, seed + 2);
	const float tone = light + (broad - 0.5f) * 0.40f + (brush - 0.5f) * 0.16f + (grain - 0.5f) * 0.12f;
	const struct SlopRgb c = Slop_Ramp(s_slopCoppers, 5, tone);
	const float run = 0.55f * Slop_Cloud(u, v, 14, 2, 2, seed + 3) + 0.45f * Slop_Cloud(u, v, 5, 5, 3, seed + 4);
	return Slop_Mix(c, Slop_Ramp(s_slopVerdigris, 4, tone + 0.10f), 0.92f * Slop_Step(0.62f - green * 0.5f, 0.74f - green * 0.5f, run));
}

internal struct SlopRgb Slop_BrassColor(float u, float v, float light, s32 seed)
{
	const float broad = Slop_Cloud(u, v, 4, 4, 3, seed), brush = Slop_Cloud(u, v, 5, 40, 2, seed + 1);
	return Slop_Ramp(s_slopBrasses, 5, light + (broad - 0.5f) * 0.36f + (brush - 0.5f) * 0.20f);
}

// The caves' road: half its width, packed sand with ripples, and what the sea left there.
internal void Slop_PaintSeaSand(s32 variant)
{
	const s32 own = 4100 + variant * 50;
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float in = Slop_Inside(u, v, 0.16f);
		const float broad = Slop_Lerp(Slop_Cloud(u, v, 3, 3, 3, 4001), Slop_Cloud(u, v, 3, 3, 3, own), in);
		const float sway = 0.030f * sinf(6.2832f * (u + 0.2f)) + 0.05f * (Slop_Cloud(u, v, 4, 4, 2, 4003) - 0.5f);
		const float ripple = 0.5f + 0.5f * sinf(6.2832f * (11.0f * (v + sway) + 1.0f * u));
		const float grain = Slop_Cloud(u, v, 60, 60, 1, 4005);
		const float flat = Slop_Step(0.42f, 0.62f, Slop_Cloud(u, v, 3, 3, 2, 4007));
		float tone = 0.30f + 0.52f * broad + 0.16f * (ripple - 0.5f) * (1.0f - 0.7f * flat) + 0.15f * (grain - 0.5f);
		// Two tracks where everybody drives.
		for (s32 k = 0; k < 2; k++)
		{
			const float at = 0.34f + 0.34f * (float)k + 0.02f * sinf(6.2832f * v + (float)k);
			tone -= 0.11f * Slop_Step(0.085f, 0.03f, fabsf(u - at)) * (0.55f + 0.9f * Slop_Cloud(u, v, 26, 4, 2, 4009 + k));
		}
		struct SlopRgb c = Slop_Ramp(s_slopSeaSands, 5, tone);
		// Rock under it, where the sand has gone.
		float plate = 0.0f;
		const float bare = Slop_Step(0.58f, 0.66f, Slop_Lerp(Slop_Cloud(u, v, 4, 4, 3, 4011), Slop_Cloud(u, v, 4, 4, 3, own + 3), in)),
		            edge = Slop_PlateEdge(u, v, 7, 7, 4013, &plate);
		struct SlopRgb rock = Slop_Ramp(s_slopSeaRocks, 5, 0.50f + 0.24f * plate + 0.22f * (grain - 0.5f));
		rock = Slop_Scale(rock, (edge < 0.07f) ? 0.45f : ((edge < 0.13f) ? 1.22f : 1.0f));
		c = Slop_Mix(c, rock, bare * 0.92f);
		// Pebbles, and here and there a shell.
		float lit = 0.0f;
		const float stone = Slop_Pebble(u, v, 9, 0.44f, 4015, own + 5, &lit);
		c = Slop_Mix(c, Slop_Ramp(s_slopSeaRocks, 5, 0.40f + 0.55f * lit), stone);
		const float shell = Slop_Pebble(u, v, 6, 0.24f, 4017, own + 7, &lit);
		c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.82f, 0.44f, 0.48f), Slop_Rgb(1.0f, 0.92f, 0.84f), lit), shell * 0.95f);
		Slop_Put(ix, iy, c);
	}
}

// Broken rock, loose and deep: small stuff everywhere, bigger pieces lying on it, and two
// ruts where the wheels have thrown those aside.
internal void Slop_PaintSeaGravel(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float broad = Slop_Cloud(u, v, 3, 3, 3, 4601), grain = Slop_Cloud(u, v, 64, 64, 1, 4603);
		const float su = u + 0.030f * (Slop_Cloud(u, v, 14, 14, 2, 4605) - 0.5f), sv = v + 0.030f * (Slop_Cloud(u, v, 14, 14, 2, 4607) - 0.5f);
		float rut = 0.0f;
		for (s32 k = 0; k < 2; k++)
		{
			const float at = 0.30f + 0.40f * (float)k + 0.03f * sinf(6.2832f * v + 1.3f * (float)k);
			rut = SLOP_MAX(rut, Slop_Step(0.12f, 0.04f, fabsf(u - at)));
		}
		float own = 0.0f;
		const float fine = Slop_PlateEdge(su, sv, 36, 34, 4613, &own);
		const float tone = 0.30f + 0.34f * own + 0.20f * Slop_Step(0.0f, 0.45f, fine) + 0.34f * (broad - 0.5f) + 0.14f * (grain - 0.5f) - 0.12f * rut;
		struct SlopRgb c = Slop_Ramp(s_slopGravels, 5, tone);
		// The bigger ones: a shadow under each, light on top.
		const float edge = Slop_PlateEdge(su, sv, 12, 11, 4611, &own), high = own * (1.0f - 0.75f * rut);
		if (high > 0.60f)
		{
			const float stone = Slop_Step(0.16f, 0.22f, edge);
			c = Slop_Scale(c, 1.0f - 0.45f * Slop_Step(0.02f, 0.16f, edge));
			c = Slop_Mix(c, Slop_Ramp(s_slopGravels, 5, 0.52f + 0.55f * (own - 0.6f) + 0.42f * Slop_Step(0.16f, 0.62f, edge) + 0.16f * (grain - 0.5f)), stone);
		}
		Slop_Put(ix, iy, c);
	}
}

// Cave walls: big soft shapes with ledges, and what grows on them.
internal void Slop_PaintSeaRock(b32 ember)
{
	const struct SlopRgb *ramp = ember ? s_slopEmberRocks : s_slopSeaRocks;
	const s32 seed = ember ? 4150 : 4120;
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		float plate = 0.0f;
		const float bend = 0.10f * (Slop_Cloud(u, v, 3, 3, 2, seed) - 0.5f), edge = Slop_PlateEdge(u + bend, v + bend * 0.6f, 4, 5, seed + 1, &plate);
		const float broad = Slop_Cloud(u, v, 3, 4, 3, seed + 3), grain = Slop_Cloud(u, v, 26, 22, 2, seed + 4), layer = Slop_Cloud(u, v, 2, 16, 2, seed + 5);
		float tone = 0.20f + 0.40f * broad + 0.22f * (plate - 0.5f) + 0.20f * (grain - 0.5f) + 0.22f * (layer - 0.5f);
		tone += 0.18f * Slop_Step(0.05f, 0.30f, edge) - 0.24f * Slop_Step(0.09f, 0.0f, edge);
		struct SlopRgb c = Slop_Ramp(ramp, 5, tone + 0.12f);
		const float grown = Slop_Step(0.62f, 0.70f, Slop_Cloud(u, v, 5, 5, 3, seed + 7));
		if (ember)
		{
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.56f, 0.20f), 0.55f * grown * Slop_Step(0.10f, 0.0f, edge));
		}
		else
		{
			// Barnacles and a violet crust.
			const float crust = 0.6f + 0.6f * Slop_Cloud(u, v, 30, 30, 1, seed + 9);
			c = Slop_Mix(c, Slop_Scale(Slop_Rgb(0.66f, 0.26f, 0.56f), crust), 0.80f * grown);
			float lit = 0.0f;
			const float spot = Slop_Pebble(u, v, 9, 0.34f, seed + 11, seed + 11, &lit);
			c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.30f, 0.54f, 0.50f), Slop_Rgb(0.90f, 0.98f, 0.82f), lit), spot * 0.9f);
		}
		Slop_Put(ix, iy, c);
	}
}

// Over the boilers: what is behind the ceiling shows through its cracks.
internal void Slop_PaintEmberRoof(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		float own = 0.0f, fine = 0.0f;
		const float bend = 0.07f * (Slop_Cloud(u, v, 5, 5, 2, 4171) - 0.5f);
		const float broad = Slop_PlateEdge(u + bend, v - bend, 4, 4, 4173, &own), small = Slop_PlateEdge(u - bend, v + bend, 9, 9, 4175, &fine);
		const float open = Slop_Cloud(u, v, 3, 3, 2, 4177), wide = 0.05f + 0.12f * Slop_Step(0.35f, 0.75f, open);
		float heat = Slop_Step(wide + 0.13f, wide * 0.3f, broad);
		heat = SLOP_MAX(heat, 0.66f * Slop_Step(0.12f, 0.02f, small) * Slop_Step(0.46f, 0.70f, open));
		const struct SlopRgb rock = Slop_Ramp(s_slopEmberRocks, 5, 0.14f + 0.30f * own + 0.24f * Slop_Cloud(u, v, 16, 16, 2, 4179));
		Slop_Put(ix, iy, Slop_Mix(rock, Slop_Ramp(s_slopHeat, 6, 0.36f + 0.62f * heat), Slop_Step(0.05f, 0.45f, heat)));
	}
}

// Sheets of copper on a wall, lapped and riveted, with a porthole in one.
internal void Slop_PaintCopper(void)
{
	SLOP_PAINT(256, 128)
	{
		SLOP_UV;
		local_persist const float cut[5] = {0.0f, 72.0f, 136.0f, 192.0f, 256.0f};
		local_persist const float split[4] = {48.0f, 84.0f, 40.0f, 74.0f};
		s32 k = 0;
		while ((k < 3) && (x >= cut[k + 1]))
		{
			k++;
		}
		const b32 low = y > split[k];
		const float x0 = cut[k], x1 = cut[k + 1], y0 = low ? split[k] : 0.0f, y1 = low ? 128.0f : split[k];
		const float dx = SLOP_MIN(x - x0, x1 - x), dy = SLOP_MIN(y - y0, y1 - y), edge = SLOP_MIN(dx, dy);
		const s32 plate = k * 2 + (low ? 1 : 0);
		struct SlopRgb c = Slop_CopperColor(u, v, 0.34f + 0.20f * Slop_Hash(plate, 1, 4201), 0.35f + 0.65f * Slop_Hash(plate, 2, 4201), 4203);
		// Green runs down from the seams.
		const float run = Slop_Cloud(u, 0.5f, 44, 1, 1, 4205) * Slop_Step(0.8f, 0.0f, (y - y0) / SLOP_MAX(y1 - y0, 1.0f));
		c = Slop_Mix(c, Slop_Ramp(s_slopVerdigris, 4, 0.35f + 0.6f * Slop_Cloud(u, v, 20, 12, 2, 4207)), 0.85f * Slop_Step(0.46f, 0.62f, run));
		c = Slop_Scale(c, (edge < 1.4f) ? 0.34f : ((edge < 3.2f) ? (((x - x0 < 3.2f) || (y - y0 < 3.2f)) ? 1.32f : 0.70f) : 1.0f));
		float lit = 0.0f;
		const float rx = fmodf(x - x0, 18.0f) - 9.0f, ry = fmodf(y - y0, 18.0f) - 9.0f;
		float rivet = Slop_Rivet(rx, dy - 7.5f, 2.6f, &lit) * ((dx > 5.0f) ? 1.0f : 0.0f);
		c = Slop_Mix(c, Slop_Ramp(s_slopBrasses, 5, 0.25f + 0.8f * lit), rivet * 0.9f);
		rivet = Slop_Rivet(dx - 7.5f, ry, 2.6f, &lit) * ((dy > 12.0f) ? 1.0f : 0.0f);
		c = Slop_Mix(c, Slop_Ramp(s_slopBrasses, 5, 0.25f + 0.8f * lit), rivet * 0.9f);
		// A porthole, with somebody's eyes in it.
		const float px = x - 104.0f, py = y - 42.0f, pr = sqrtf(px * px + py * py);
		if (pr < 25.0f)
		{
			c = Slop_BrassColor(u, v, 0.62f - 0.022f * (px + py), 4211);
			c = Slop_Scale(c, (pr > 23.6f) ? 0.4f : ((pr < 18.4f) ? 0.45f : 1.0f));
			const float a = atan2f(py, px), bolt = fabsf(fmodf(a + 6.2832f, 1.0472f) - 0.5236f) * 21.0f;
			c = ((pr > 18.8f) && (hypotf(bolt, pr - 21.0f) < 1.7f)) ? s_slopBrasses[4] : c;
			if (pr < 17.2f)
			{
				c = Slop_Mix(Slop_Rgb(0.05f, 0.20f, 0.32f), Slop_Rgb(0.02f, 0.06f, 0.14f), pr / 17.0f);
				const float glint = px * 0.7f + py * 0.7f + 7.0f;
				c = ((fabsf(glint) < 1.6f) || (fabsf(glint - 5.0f) < 0.7f)) ? Slop_Rgb(0.42f, 0.74f, 0.80f) : c;
				for (s32 side = -1; side <= 1; side += 2)
				{
					const float ex = px - (float)side * 5.4f, ey = (py - 3.0f) * 0.85f, er = sqrtf(ex * ex + ey * ey);
					c = (er < 4.2f) ? ((er < 1.7f) ? Slop_Rgb(0.04f, 0.02f, 0.06f) : Slop_Rgb(1.0f, 0.90f, 0.42f)) : c;
				}
			}
		}
		Slop_Put(ix, iy, c);
	}
}

// The face of a gauge, in the red. (r: 1 at its rim.)
internal struct SlopRgb Slop_GaugeColor(float u, float v, float gx, float gy, float r, float hand)
{
	const float a = atan2f(gy, gx), off = fabsf(sinf(a - hand)) * r;
	struct SlopRgb c = (r > 0.80f) ? Slop_BrassColor(u, v, 0.66f - 0.018f * (gx + gy), 4241) : Slop_Rgb(0.96f, 0.93f, 0.80f);
	c = ((r > 0.94f) || ((r > 0.76f) && (r < 0.81f))) ? Slop_Rgb(0.16f, 0.09f, 0.08f) : c;
	c = ((r < 0.74f) && (r > 0.52f) && (a > -0.9f) && (a < 0.5f)) ? Slop_Rgb(0.90f, 0.20f, 0.12f) : c;
	c = ((r < 0.72f) && (r > 0.54f) && (fabsf(sinf(a * 5.0f)) < 0.24f)) ? Slop_Rgb(0.10f, 0.08f, 0.10f) : c;
	return (((r < 0.66f) && (off < 0.07f) && (cosf(a - hand) > -0.2f)) || (r < 0.13f)) ? Slop_Rgb(0.08f, 0.05f, 0.08f) : c;
}

// Her work: pipes all over the wall, elbows, gauges, a rag round a leak.
internal void Slop_PaintPlumbing(void)
{
	SLOP_PAINT(256, 128)
	{
		SLOP_UV;
		struct SlopRgb c = Slop_Scale(Slop_Ramp(s_slopVerdigris, 4, 0.10f + 0.30f * Slop_Cloud(u, v, 6, 5, 3, 4231)), 0.62f);
		// Lying ones first, then a few standing in front of them.
		for (s32 k = 0; k < 6; k++)
		{
			local_persist const float middle[6] = {18.0f, 46.0f, 72.0f, 106.0f, 46.0f, 176.0f}, thick[6] = {12.0f, 9.0f, 14.0f, 17.0f, 11.0f, 14.0f};
			const b32 stands = k >= 4;
			const float across = stands ? x : y, along = stands ? y : x;
			const float every = stands ? 64.0f : 85.333f, ring = fabsf(fmodf(along + 29.0f * (float)k + 256.0f, every) - every * 0.5f);
			const b32 flange = ring < 6.5f;
			const float reach = thick[k] + (flange ? 3.5f : 0.0f), d = (across - middle[k]) / reach;
			c = Slop_Scale(c, 1.0f - 0.55f * Slop_Step(1.7f, 1.0f, fabsf(d - 0.32f)));
			if (fabsf(d) >= 1.0f)
			{
				continue;
			}
			const float round = sqrtf(1.0f - d * d), light = Slop_Clamp(0.12f + round * 0.62f - d * 0.36f, 0.0f, 1.0f);
			c = flange ? Slop_BrassColor(u, v, light + 0.06f, 4233) : Slop_CopperColor(u, v, light, ((k % 3) == 1) ? 1.0f : 0.30f, 4235 + k);
			c = flange ? Slop_Scale(c, (fabsf(ring - 6.5f) < 1.2f) ? 0.45f : 1.0f) : c;
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.96f, 0.88f), 0.42f * Slop_Step(0.16f, 0.04f, fabsf(d + 0.40f)));
		}
		// Two gauges, both in the red.
		for (s32 k = 0; k < 2; k++)
		{
			const float gx = x - ((k == 0) ? 112.0f : 222.0f), gy = y - ((k == 0) ? 40.0f : 66.0f), gr = sqrtf(gx * gx + gy * gy) / ((k == 0) ? 21.0f : 16.0f);
			if (gr < 1.0f)
			{
				c = Slop_GaugeColor(u, v, gx, gy, gr, (k == 0) ? -0.35f : -0.10f);
			}
		}
		Slop_Put(ix, iy, c);
	}
}

// Shiny trim: a bead along both edges and a row of bolts.
internal void Slop_PaintBrass(void)
{
	SLOP_PAINT(64, 64)
	{
		SLOP_UV;
		const float bead = SLOP_MIN(v, 1.0f - v);
		struct SlopRgb c = Slop_BrassColor(u, v, 0.46f + 0.20f * sinf(v * 3.1416f), 4251);
		c = (bead < 0.13f) ? Slop_BrassColor(u, v, 0.30f + 6.0f * SLOP_MIN(bead, 0.13f - bead) + ((v < 0.5f) ? 0.22f : -0.04f), 4253) : c;
		c = Slop_Scale(c, (fabsf(bead - 0.14f) < 0.018f) ? 0.45f : 1.0f);
		c = Slop_Mix(c, Slop_Ramp(s_slopVerdigris, 4, 0.55f), 0.75f * Slop_Step(0.60f, 0.70f, Slop_Cloud(u, v, 5, 5, 3, 4255)) * Slop_Step(0.24f, 0.13f, bead));
		float lit = 0.0f;
		const float bolt = Slop_Rivet(fmodf(x, 32.0f) - 16.0f, y - 32.0f, 6.2f, &lit);
		c = Slop_Scale(c, 1.0f - 0.4f * Slop_Step(8.2f, 6.2f, hypotf(fmodf(x, 32.0f) - 17.0f, y - 33.0f)) * (1.0f - bolt));
		c = Slop_Mix(c, Slop_Ramp(s_slopBrasses, 5, 0.22f + 0.85f * lit), bolt);
		Slop_Put(ix, iy, c);
	}
}

// Gangways: wet iron plates between brass strips, a grid to let the water through.
internal void Slop_PaintGrate(s32 variant)
{
	const s32 own = 4270 + variant * 20;
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float in = Slop_Inside(u, v, 0.12f), wet = Slop_Lerp(Slop_Cloud(u, v, 3, 3, 3, 4261), Slop_Cloud(u, v, 3, 3, 3, own), in);
		struct SlopRgb c = Slop_CopperColor(u, v, 0.26f + 0.16f * (wet - 0.5f), 0.95f, 4263);
		c = Slop_Mix(c, Slop_SteelColor(u, v, 0.36f, 4265), 0.50f);
		// The grid in the middle of a plate.
		const float gx = fabsf(u - 0.5f), gy = fabsf(fmodf(v * 2.0f, 1.0f) - 0.5f);
		if ((gx < 0.29f) && (gy < 0.34f))
		{
			const float hx = fmodf(x, 16.0f), hy = fmodf(y, 10.667f);
			const b32 hole = (hx > 3.2f) && (hy > 3.0f);
			c = hole ? Slop_Rgb(0.03f, 0.08f, 0.12f) : Slop_Scale(c, ((hx < 1.4f) || (hy < 1.4f)) ? 1.42f : 0.95f);
			c = (hole && (hy < 4.8f)) ? Slop_Rgb(0.02f, 0.03f, 0.06f) : c;
			// In one of them somebody left a light on.
			const float glow = Slop_Step(0.62f, 0.74f, Slop_Cloud(u, v, 3, 3, 2, own + 3));
			c = hole ? Slop_Mix(c, Slop_Rgb(0.10f, 0.42f, 0.46f), 0.7f * glow) : c;
		}
		else
		{
			const float frame = SLOP_MIN(fabsf(gx - 0.29f), fabsf(gy - 0.34f) * 0.5f);
			c = Slop_Scale(c, ((frame < 0.006f) && (gx < 0.30f) && (gy < 0.36f)) ? 0.45f : 1.0f);
		}
		// Puddles between the plates.
		const float pool = Slop_Step(0.60f, 0.66f, wet) * ((gx > 0.30f) || (gy > 0.35f) ? 1.0f : 0.0f);
		c = Slop_Mix(c, Slop_Mix(Slop_Rgb(0.06f, 0.22f, 0.30f), Slop_Rgb(0.42f, 0.72f, 0.74f), Slop_Step(0.45f, 0.75f, Slop_Cloud(u, v, 3, 22, 2, 4267))),
		             pool * 0.8f);
		// Brass strips along the outside, a seam across.
		const float strip = SLOP_MIN(x, 256.0f - x), seam = fmodf(y + 0.0f, 128.0f), cross = SLOP_MIN(seam, 128.0f - seam);
		if (strip < 9.0f)
		{
			c = Slop_BrassColor(u, v, 0.50f + ((strip < 2.0f) ? 0.25f : 0.0f), 4269);
			c = Slop_Scale(c, (strip > 7.6f) ? 0.45f : 1.0f);
		}
		c = Slop_Scale(c, (cross < 1.5f) ? 0.40f : ((cross < 3.2f) ? 1.28f : 1.0f));
		float lit = 0.0f;
		const float bolt = Slop_Rivet(SLOP_MIN(x, 256.0f - x) - 18.0f, fmodf(y, 32.0f) - 16.0f, 3.4f, &lit);
		c = Slop_Mix(c, Slop_Ramp(s_slopBrasses, 5, 0.25f + 0.75f * lit), bolt * 0.92f);
		Slop_Put(ix, iy, c);
	}
}

// The dome's floor: big plain slabs of pale stone with soft joints, so that it is the
// quietest thing in there. The picture is much wider on the road than it is long.
internal void Slop_PaintTiles(s32 variant)
{
	const s32 own = 4300 + variant * 20;
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		// Two rows of them, the second half a slab along.
		const s32 row = (y < 128.0f) ? 0 : 1;
		const float along = Slop_Mod((s32)floorf(x * 8.0f) + row * 256, 2048) / 8.0f, slab = floorf(along / 64.0f);
		const float dx = SLOP_MIN(fmodf(along, 64.0f), 64.0f - fmodf(along, 64.0f)), dy = SLOP_MIN(fmodf(y, 128.0f), 128.0f - fmodf(y, 128.0f)) * 0.30f,
		            edge = SLOP_MIN(dx, dy);
		const float broad = Slop_Cloud(u, v, 3, 2, 3, 4307), grain = Slop_Cloud(u, v, 20, 10, 2, 4309);
		const float in = Slop_Inside(u, v, 0.12f), wet = Slop_Lerp(0.0f, Slop_Step(0.60f, 0.72f, Slop_Cloud(u, v, 3, 3, 3, own)), in);
		struct SlopRgb c = Slop_Mix(Slop_Rgb(0.80f, 0.69f, 0.50f), Slop_Rgb(0.96f, 0.87f, 0.68f),
		                            Slop_Clamp(0.5f + 1.1f * (broad - 0.5f) + 0.35f * (grain - 0.5f), 0.0f, 1.0f));
		c = Slop_Scale(c, 0.95f + 0.09f * Slop_Hash((s32)slab, row, 4303 + variant));
		c = Slop_Mix(c, Slop_Rgb(0.62f, 0.60f, 0.52f), 0.35f * wet);
		c = Slop_Mix(Slop_Rgb(0.46f, 0.40f, 0.34f), c, Slop_Lerp(0.30f, 1.0f, Slop_Step(0.4f, 2.6f, edge)));
		Slop_Put(ix, iy, c);
	}
}

// The bed of a big pipe: staves with the wet running down them.
internal void Slop_PaintPipeBed(void)
{
	SLOP_PAINT(256, 256)
	{
		SLOP_UV;
		const float stave = fmodf(x, 64.0f), side = SLOP_MIN(stave, 64.0f - stave);
		const s32 number = (s32)(x / 64.0f);
		const float tone = 0.40f + 0.10f * (Slop_Hash(number, 1, 4321) - 0.5f);
		struct SlopRgb c = Slop_CopperColor(u, v, tone, 0.30f + 0.5f * Slop_Hash(number, 2, 4321), 4323);
		// Polished down the middle by a thousand wheels.
		const float worn = Slop_Step(0.44f, 0.62f, Slop_Cloud(u, v, 8, 2, 3, 4325));
		c = Slop_Mix(c, Slop_Ramp(s_slopCoppers, 5, 0.66f + 0.30f * Slop_Cloud(u, v, 40, 3, 2, 4327)), 0.55f * worn);
		const float flow = Slop_Cloud(u + 0.02f * sinf(6.2832f * v), v, 12, 2, 3, 4329);
		c = Slop_Mix(c, Slop_Rgb(0.10f, 0.32f, 0.38f), 0.55f * Slop_Step(0.60f, 0.70f, flow));
		c = Slop_Mix(c, Slop_Rgb(0.66f, 0.90f, 0.88f),
		             0.60f * Slop_Step(0.035f, 0.010f, fabsf(flow - 0.60f)) * Slop_Step(0.35f, 0.60f, Slop_Cloud(u, v, 10, 6, 2, 4331)));
		c = Slop_Scale(c, (side < 1.6f) ? 0.42f : ((side < 3.6f) ? 1.24f : 1.0f));
		// Hoops.
		const float hoop = fabsf(fmodf(y + 64.0f, 128.0f) - 64.0f);
		if (hoop < 9.0f)
		{
			c = Slop_BrassColor(u, v, 0.48f - 0.02f * (fmodf(y + 64.0f, 128.0f) - 64.0f), 4333);
			c = Slop_Scale(c, (hoop > 7.4f) ? 0.42f : 1.0f);
			float lit = 0.0f;
			const float bolt = Slop_Rivet(fmodf(x, 21.333f) - 10.667f, fmodf(y + 64.0f, 128.0f) - 64.0f, 3.6f, &lit);
			c = Slop_Mix(c, Slop_Ramp(s_slopBrasses, 5, 0.2f + 0.85f * lit), bolt);
		}
		Slop_Put(ix, iy, c);
	}
}

// Glass: nothing but its frame, a few streaks where it catches the light, and the
// dirt nobody ever wipes off.
internal void Slop_PaintGlass(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float fx = SLOP_MIN(x, 128.0f - x), fy = SLOP_MIN(y, 128.0f - y), frame = SLOP_MIN(fx - 3.0f, fy);
		if (frame < 5.5f)
		{
			struct SlopRgb c = Slop_CopperColor(u, v, 0.44f + 0.07f * SLOP_MIN(frame, 5.0f), 0.62f, 4341);
			c = Slop_Scale(c, (frame > 4.2f) ? 0.45f : 1.0f);
			float lit = 0.0f;
			const float bolt =
			    Slop_Rivet((fx < fy) ? (fx - 3.0f) : (fmodf(x, 21.333f) - 10.667f), (fx < fy) ? (fmodf(y, 21.333f) - 10.667f) : (fy - 0.5f), 2.6f, &lit);
			Slop_Put(ix, iy, Slop_Mix(c, Slop_Ramp(s_slopBrasses, 5, 0.3f + 0.7f * lit), bolt));
			continue;
		}
		const float slant = x + y * 0.8f + 7.0f * (Slop_Cloud(u, v, 3, 3, 2, 4343) - 0.5f);
		const float broken = Slop_Cloud(u, v, 6, 6, 2, 4345);
		const b32 streak =
		    ((fabsf(slant - 74.0f) < 2.2f) || (fabsf(slant - 84.0f) < 0.9f) || (fabsf(slant - 158.0f) < 1.7f)) && (broken > 0.40f) && (frame > 9.0f);
		const float moss = Slop_Step(26.0f, 5.0f, fy + 3.0f) * (0.45f + Slop_Cloud(u, v, 12, 9, 3, 4347));
		if (streak)
		{
			Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.40f, 0.72f, 0.78f), Slop_Rgb(0.80f, 0.98f, 0.96f), broken));
		}
		else if (moss > 0.80f)
		{
			Slop_Put(ix, iy, Slop_Ramp(s_slopVerdigris, 4, 0.30f + 0.6f * Slop_Cloud(u, v, 20, 20, 2, 4349)));
		}
	}
}

// The bottom of the sea, a long way off.
internal void Slop_PaintSeaBed(void)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float sway = 0.05f * sinf(6.2832f * (u + v)), ripple = 0.5f + 0.5f * sinf(6.2832f * (7.0f * (v + sway) + 2.0f * u));
		const float broad = Slop_Cloud(u, v, 3, 3, 3, 4361), grain = Slop_Cloud(u, v, 30, 30, 2, 4363);
		struct SlopRgb c = Slop_Ramp(s_slopSeaSands, 5, 0.24f + 0.52f * broad + 0.18f * (ripple - 0.5f) + 0.16f * (grain - 0.5f));
		float lit = 0.0f;
		const float stone = Slop_Pebble(u, v, 7, 0.42f, 4365, 4365, &lit);
		c = Slop_Mix(c, Slop_Ramp(s_slopSeaRocks, 5, 0.32f + 0.55f * lit), stone);
		c = Slop_Mix(c, Slop_Rgb(0.42f, 0.22f, 0.46f), 0.5f * Slop_Step(0.62f, 0.70f, Slop_Cloud(u, v, 5, 5, 3, 4367)));
		Slop_Put(ix, iy, c);
	}
}

// Rock with a reef on it: more coral than rock.
internal void Slop_PaintReef(void)
{
	local_persist const struct SlopRgb coral[4] = {{0.92f, 0.36f, 0.46f}, {0.96f, 0.62f, 0.26f}, {0.62f, 0.32f, 0.72f}, {0.30f, 0.70f, 0.62f}};
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		float own = 0.0f;
		const float bend = 0.06f * (Slop_Cloud(u, v, 5, 5, 2, 4371) - 0.5f), edge = Slop_PlateEdge(u + bend, v + bend, 6, 6, 4373, &own);
		const float grain = Slop_Cloud(u, v, 26, 26, 2, 4375), broad = Slop_Cloud(u, v, 3, 3, 3, 4377);
		struct SlopRgb c = Slop_Ramp(s_slopSeaRocks, 5, 0.18f + 0.40f * broad + 0.25f * (grain - 0.5f));
		if (own > 0.46f)
		{
			// Brain coral, table coral, whatever sticks.
			const s32 kind = SLOP_MIN((s32)((own - 0.46f) * 7.4f), 3);
			const float maze = 0.5f + 0.5f * sinf(34.0f * Slop_Cloud(u, v, 7, 7, 2, 4379 + kind));
			const struct SlopRgb k = Slop_Scale(coral[kind], (0.45f + 0.62f * maze) * (0.60f + 1.1f * SLOP_MIN(edge, 0.45f)));
			c = Slop_Mix(c, k, Slop_Step(0.04f, 0.12f, edge));
		}
		c = Slop_Scale(c, 0.55f + 0.45f * Slop_Step(0.0f, 0.10f, edge));
		Slop_Put(ix, iy, c);
	}
}

// Spots all over, large and small. An arm has two rows of suckers as well, along both
// edges of the picture: that is the side it holds on with.
internal void Slop_PaintOlga(b32 arm)
{
	SLOP_PAINT(128, 128)
	{
		SLOP_UV;
		const float broad = Slop_Cloud(u, v, 3, 3, 3, 4391), grain = Slop_Cloud(u, v, 22, 22, 2, 4393);
		(void)x;
		(void)y;
		struct SlopRgb c = Slop_Ramp(s_slopOlgas, 5, 0.52f + 0.30f * (broad - 0.5f) + 0.16f * (grain - 0.5f));
		// Flat round ones, not warts.
		const float cells = arm ? 5.0f : 4.0f;
		float spot = 0.0f;
		for (s32 j = -1; j <= 1; j++)
		{
			for (s32 i = -1; i <= 1; i++)
			{
				const float cx = floorf(u * cells) + (float)i, cy = floorf(v * cells) + (float)j;
				const s32 hx = Slop_Mod((s32)cx, (s32)cells), hy = Slop_Mod((s32)cy, (s32)cells);
				const float size = 0.10f + 0.26f * Slop_Hash(hx, hy, 4395), dx = u * cells - cx - 0.2f - 0.6f * Slop_Hash(hx, hy, 4396),
				            dy = v * cells - cy - 0.2f - 0.6f * Slop_Hash(hx, hy, 4397);
				spot = SLOP_MAX(spot, Slop_Step(1.12f, 0.86f, hypotf(dx, dy * 1.25f) / size));
			}
		}
		c = Slop_Mix(c, Slop_Ramp(s_slopOlgas, 5, 0.26f), 0.62f * spot);
		if (arm)
		{
			const float edge = SLOP_MIN(u, 1.0f - u); // from the middle of that side
			c = Slop_Mix(c, Slop_Ramp(s_slopOlgas, 5, 0.80f + 0.20f * (broad - 0.5f)), Slop_Step(0.25f, 0.17f, edge));
			// Six along it, round where an arm is as long as SLOP_SUCKERS_APART says.
			const float across = (edge - 0.088f) * 6.2832f, along = (fmodf(v * 6.0f, 1.0f) - 0.5f) * 0.80f, r = hypotf(across, along) / 0.36f;
			if (r < 1.0f)
			{
				const struct SlopRgb ring =
				    Slop_Mix(Slop_Rgb(1.0f, 0.80f, 0.30f), Slop_Rgb(0.95f, 0.50f, 0.12f), Slop_Clamp(0.5f + (along - across) * 1.6f, 0.0f, 1.0f));
				c = (r > 0.84f) ? s_slopOlgas[0] : ((r > 0.46f) ? ring : Slop_Mix(s_slopOlgas[1], s_slopOlgas[3], Slop_Step(0.0f, 0.46f, r)));
			}
		}
		Slop_Put(ix, iy, c);
	}
}

// Cut-outs of what grows on the bottom.
// Water on its way down, streaked; moment: 0 to 1, once round in eight pictures.
internal void Slop_PaintFall(float moment)
{
	SLOP_PAINT(64, 64)
	{
		SLOP_UV;
		const float turn = 6.2832f, at = v - moment, w = u + 0.014f * sinf(turn * at);
		const float streak = 0.5f + 0.20f * sinf(turn * 5.0f * w + 1.4f * sinf(turn * at)) + 0.17f * sinf(turn * 11.0f * w - 1.7f * sinf(turn * at + 2.0f)) +
		                     0.13f * sinf(turn * 19.0f * w + 2.2f * cosf(turn * at));
		const struct SlopRgb c = Slop_Mix(Slop_Rgb(0.05f, 0.24f, 0.46f), Slop_Rgb(0.26f, 0.66f, 0.86f), Slop_Clamp(streak, 0.0f, 1.0f));
		Slop_Put(ix, iy, Slop_Mix(c, Slop_Rgb(0.78f, 0.95f, 1.0f), 0.8f * Slop_Step(0.80f, 0.95f, streak)));
	}
}

// The white of it, in long drops with nothing in between.
internal void Slop_PaintSpray(float moment)
{
	enum
	{
		DROPS = 19
	};
	SLOP_PAINT(64, 64)
	{
		SLOP_UV;
		for (s32 k = 0; k < DROPS; k++)
		{
			const float along = v - moment - Slop_Hash(k, 1, 981), fall = (along - floorf(along)) / (0.26f + 0.42f * Slop_Hash(k, 2, 981));
			const float off = u - ((float)k + 0.7f * Slop_Hash(k, 3, 981)) / (float)DROPS, across = fabsf(off - floorf(off + 0.5f));
			// Thin where it comes from, round in front.
			const float half = (0.012f + 0.022f * Slop_Hash(k, 4, 981)) * ((fall < 0.85f) ? (0.25f + 0.88f * fall) : ((1.0f - fall) * 6.6f));
			if ((fall < 1.0f) && (across < half))
			{
				Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.98f, 1.0f, 1.0f), Slop_Rgb(0.62f, 0.88f, 0.98f), Slop_Step(0.35f, 1.0f, across / half)));
			}
		}
	}
}

internal void Slop_PaintGrowth(enum SlopTexture texture)
{
	if (texture == SLOP_TEX_KELP)
	{
		SLOP_PAINT(64, 128)
		{
			SLOP_UV;
			// Three stems, leaves to both sides.
			for (s32 k = 0; k < 3; k++)
			{
				const float top = 6.0f + 26.0f * (float)((k * 2) % 3), stem = 14.0f + 18.0f * (float)k + 5.0f * sinf(v * 7.0f + (float)k * 2.0f);
				const float d = x - stem;
				if (y < top)
				{
					continue;
				}
				const float at = (y - top) / 13.0f, leaf = at - floorf(at), way = ((s32)at & 1) ? 1.0f : -1.0f;
				const float out = d * way, wide = 3.4f * sinf(3.1416f * Slop_Clamp(leaf * 1.1f, 0.0f, 1.0f)) + 0.4f,
				            reach = 13.0f * (0.5f + 0.5f * Slop_Step(top, top + 40.0f, y));
				const float droop = (leaf - 0.45f) * 13.0f + out * 0.45f;
				const b32 onLeaf = (out > 0.0f) && (out < reach) && (fabsf(droop) < wide * (1.0f - out / (reach + 1.0f)) * 1.5f);
				if ((fabsf(d) < 1.3f) || onLeaf)
				{
					const float tone = (onLeaf ? 0.62f : 0.40f) + 0.25f * Slop_Hash((s32)at, k, 4401) - 0.12f * (float)k + ((droop < 0.0f) ? 0.14f : 0.0f);
					Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.10f, 0.22f, 0.16f), Slop_Rgb(0.62f, 0.74f, 0.26f), Slop_Clamp(tone, 0.0f, 1.0f)));
				}
			}
		}
	}
	else if (texture == SLOP_TEX_SEA_FAN)
	{
		SLOP_PAINT(128, 128)
		{
			SLOP_UV;
			// A fan of twigs, joined up like lace.
			const float dx = x - 64.0f, dy = 126.0f - y, r = sqrtf(dx * dx + dy * dy), a = atan2f(dx, dy);
			const float reach = 112.0f + 9.0f * sinf(a * 7.0f + 1.0f) + 5.0f * sinf(a * 17.0f);
			if ((r > reach) || (fabsf(a) > 1.12f))
			{
				continue;
			}
			const float wave = 0.10f * sinf(r * 0.10f), twigs = (r < 34.0f) ? 5.0f : ((r < 70.0f) ? 10.0f : 20.0f);
			const float ray = fabsf(fmodf((a + wave + 4.0f) * twigs / 1.12f, 1.0f) - 0.5f) / twigs * 1.12f * r;
			const float lace = fabsf(fmodf(r + 5.0f * sinf(a * 30.0f), 9.0f) - 4.5f);
			if ((ray < 1.7f) || ((r > 30.0f) && (lace < 0.9f)) || ((r < 14.0f) && (fabsf(dx) < 3.4f)))
			{
				const float tone = 0.35f + 0.6f * r / 118.0f + 0.2f * (Slop_Cloud(u, v, 6, 6, 2, 4405) - 0.5f);
				Slop_Put(ix, iy, Slop_Mix(Slop_Rgb(0.44f, 0.08f, 0.34f), Slop_Rgb(1.0f, 0.52f, 0.46f), Slop_Clamp(tone, 0.0f, 1.0f)));
			}
		}
	}
	else // SLOP_TEX_ANEMONE
	{
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			// Fat fingers out of one foot, glowing at their tips.
			struct SlopRgb c = {0.0f, 0.0f, 0.0f};
			b32 on = false;
			for (s32 k = 0; k < 9; k++)
			{
				const float lean = ((float)k - 4.0f) * 0.25f, high = 52.0f - 3.2f * fabsf((float)k - 4.0f) - 7.0f * Slop_Hash(k, 1, 4407);
				const float up = 62.0f - y, mid = 32.0f + lean * up * 0.72f + 2.6f * sinf(up * 0.16f + (float)k * 1.7f);
				const float wide = 2.9f + ((up > high - 6.0f) ? 1.1f : 0.0f), d = fabsf(x - mid) / wide, end = SLOP_MAX(up - (high - wide), 0.0f) / wide;
				if ((up >= 0.0f) && (d * d + end * end < 1.0f))
				{
					const float tip = Slop_Step(high - 16.0f, high - 3.0f, up);
					c = Slop_Mix(Slop_Rgb(0.42f, 0.10f, 0.44f), Slop_Rgb(1.0f, 0.48f, 0.78f), 0.35f * (1.0f - d) + 0.35f * up / 52.0f);
					c = Slop_Mix(c, Slop_Rgb(1.0f, 0.94f, 0.80f), 0.9f * tip);
					c = Slop_Scale(c, (k & 1) ? 1.0f : 0.80f);
					on = true;
				}
			}
			if (on)
			{
				Slop_Put(ix, iy, c);
			}
		}
	}
}

// A spanner, for signs.
internal void Slop_PaintSpanner(float cx, float cy, float size, float turn, struct SlopRgb ink)
{
	SLOP_EVERYWHERE
	{
		SLOP_UV;
		(void)u;
		(void)v;
		const float ax = (x - cx) / size, ay = (y - cy) / size, dx = ax * cosf(turn) + ay * sinf(turn), dy = ay * cosf(turn) - ax * sinf(turn);
		const float head = hypotf(dx - 1.0f, dy), tail = hypotf(dx + 1.0f, dy);
		const b32 on =
		    ((fabsf(dx) < 0.9f) && (fabsf(dy) < 0.13f)) || ((head < 0.34f) && !((dx > 0.95f) && (fabsf(dy) < 0.13f))) || ((tail < 0.28f) && (tail > 0.11f));
		if (on)
		{
			Slop_Over(ix, iy, ink, 0.95f);
		}
	}
}

// Enamel signs: everything she had to say to her customers.
internal void Slop_PaintSeaSign(enum SlopTexture texture)
{
	const struct SlopRgb white = {0.98f, 0.97f, 0.90f}, ink = {0.06f, 0.10f, 0.20f}, navy = {0.08f, 0.24f, 0.42f}, sun = {1.0f, 0.84f, 0.28f};
	const struct SlopRgb red = {0.86f, 0.20f, 0.16f}, wine = {0.52f, 0.08f, 0.16f}, pink = {0.96f, 0.46f, 0.62f};
	switch ((s32)texture)
	{
	case SLOP_TEX_SIGN_OLGA:
		Slop_PaintSignBoard(navy, sun);
		Slop_Letters("OLGA'S", 26.0f, 7.0f, 76.0f, 25.0f, pink, Slop_Rgb(0.86f, 0.24f, 0.52f), white);
		Slop_Letters("PLUMBING", 10.0f, 35.0f, 108.0f, 21.0f, white, sun, ink);
		break;
	case SLOP_TEX_SIGN_ARMS:
		Slop_PaintSignBoard(white, navy);
		Slop_Letters("8 ARMS", 12.0f, 8.0f, 104.0f, 24.0f, navy, ink, white);
		Slop_Letters("1 PRICE", 18.0f, 34.0f, 92.0f, 22.0f, red, wine, white);
		break;
	case SLOP_TEX_SIGN_LEAKS:
		Slop_PaintSignBoard(Slop_Rgb(0.16f, 0.46f, 0.44f), white);
		Slop_Letters("DAYS WITHOUT", 8.0f, 8.0f, 112.0f, 15.0f, white, white, ink);
		Slop_Letters("A LEAK", 10.0f, 30.0f, 64.0f, 22.0f, white, sun, ink);
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			(void)u;
			(void)v;
			if ((x > 82.0f) && (x < 116.0f) && (y > 27.0f) && (y < 57.0f))
			{
				Slop_Put(ix, iy, white);
			}
		}
		Slop_Letters("0", 86.0f, 29.0f, 26.0f, 26.0f, red, wine, white);
		break;
	case SLOP_TEX_SIGN_FAN:
		Slop_PaintSignBoard(sun, ink);
		Slop_Letters("JOIN OUR", 10.0f, 9.0f, 66.0f, 20.0f, ink, ink, sun);
		Slop_Letters("FAN CLUB", 8.0f, 36.0f, 74.0f, 18.0f, red, wine, sun);
		SLOP_EVERYWHERE
		{
			SLOP_UV;
			(void)u;
			(void)v;
			// Three of them.
			const float dx = x - 102.0f, dy = y - 32.0f, r = hypotf(dx, dy), a = fmodf(atan2f(dy, dx) + 0.055f * r + 6.2832f, 2.0944f);
			if ((r < 4.5f) || ((r < 21.0f) && (a < 1.05f)))
			{
				Slop_Over(ix, iy, ink, 0.95f);
			}
		}
		break;
	case SLOP_TEX_SIGN_GAP:
		Slop_PaintSignBoard(ink, sun);
		Slop_Letters("MIND THE GAP", 9.0f, 8.0f, 110.0f, 19.0f, sun, Slop_Rgb(1.0f, 0.62f, 0.16f), Slop_Rgb(0.30f, 0.16f, 0.06f));
		Slop_Letters("AND THE NEXT ONE", 8.0f, 37.0f, 112.0f, 13.0f, white, white, ink);
		break;
	case SLOP_TEX_SIGN_KNOCK:
		Slop_PaintSignBoard(red, white);
		Slop_Letters("KNOCK ON THE", 9.0f, 8.0f, 110.0f, 17.0f, white, white, wine);
		Slop_Letters("GLASS", 10.0f, 31.0f, 62.0f, 23.0f, white, sun, wine);
		Slop_Letters("AND SEE", 76.0f, 36.0f, 44.0f, 14.0f, white, white, wine);
		break;
	case SLOP_TEX_SIGN_TIPS:
		Slop_PaintSignBoard(Slop_Rgb(0.44f, 0.14f, 0.40f), sun);
		Slop_Letters("LONG WAY UP", 8.0f, 8.0f, 112.0f, 18.0f, white, pink, ink);
		Slop_Letters("SO IS THE BILL", 8.0f, 36.0f, 112.0f, 16.0f, sun, sun, ink);
		break;
	default: // SLOP_TEX_SIGN_VALVE
		Slop_PaintSignBoard(white, red);
		Slop_Letters("WHO TOUCHED", 8.0f, 8.0f, 112.0f, 18.0f, ink, ink, white);
		Slop_Letters("THE VALVE?", 9.0f, 32.0f, 86.0f, 20.0f, red, wine, white);
		Slop_PaintSpanner(106.0f, 44.0f, 10.0f, -0.8f, ink);
		break;
	}
}

// What her works leave behind. It is lit from below: deep green where it is thick, and in
// between it is stirred, in long curls that nearly glow white where they are thinnest.
internal struct SlopRgb Slop_AcidColor(float u, float v)
{
	local_persist const struct SlopRgb ramp[6] = {{0.02f, 0.20f, 0.07f}, {0.05f, 0.37f, 0.07f}, {0.13f, 0.58f, 0.07f},
	                                              {0.33f, 0.82f, 0.09f}, {0.67f, 0.97f, 0.20f}, {0.95f, 1.00f, 0.62f}};
	const float broad = Slop_Swirl(u, v, 1, 0.3f), small = Slop_Swirl(v, u, 2, 1.9f), deep = Slop_Cloud(u, v, 2, 2, 3, 1909);
	const float curl = 1.0f - fabsf(broad), fine = 1.0f - fabsf(small);
	float lit = 0.10f + 0.42f * deep + 0.22f * broad + 0.34f * curl * curl * curl * curl + 0.17f * fine * fine * fine * fine;
	lit += 0.22f * Slop_Step(0.88f, 1.0f, curl) * Slop_Step(0.35f, 0.65f, deep);
	// Bubbles that have not come up yet.
	float shade = 0.0f;
	const float bubble = Slop_Pebble(u, v, 7, 0.24f, 1911, 1911, &shade);
	lit = Slop_Lerp(lit, 0.38f + 0.55f * shade, 0.45f * bubble);
	return Slop_Ramp(ramp, 6, Slop_Clamp(lit, 0.0f, 1.0f));
}

internal void Slop_PaintSea(enum SlopTexture texture)
{
	switch ((s32)texture)
	{
	case SLOP_TEX_SEA_SAND_A:
	case SLOP_TEX_SEA_SAND_B:
		Slop_PaintSeaSand(texture - SLOP_TEX_SEA_SAND_A);
		break;
	case SLOP_TEX_SEA_GRAVEL:
		Slop_PaintSeaGravel();
		break;
	case SLOP_TEX_SEA_ROCK:
	case SLOP_TEX_EMBER_ROCK:
		Slop_PaintSeaRock(texture == SLOP_TEX_EMBER_ROCK);
		break;
	case SLOP_TEX_EMBER_ROOF:
		Slop_PaintEmberRoof();
		break;
	case SLOP_TEX_COPPER:
		Slop_PaintCopper();
		break;
	case SLOP_TEX_PLUMBING:
		Slop_PaintPlumbing();
		break;
	case SLOP_TEX_BRASS:
		Slop_PaintBrass();
		break;
	case SLOP_TEX_GRATE_A:
	case SLOP_TEX_GRATE_B:
		Slop_PaintGrate(texture - SLOP_TEX_GRATE_A);
		break;
	case SLOP_TEX_TILES_A:
	case SLOP_TEX_TILES_B:
		Slop_PaintTiles(texture - SLOP_TEX_TILES_A);
		break;
	case SLOP_TEX_PIPE_BED:
		Slop_PaintPipeBed();
		break;
	case SLOP_TEX_SEA_BED:
		Slop_PaintSeaBed();
		break;
	case SLOP_TEX_REEF:
		Slop_PaintReef();
		break;
	case SLOP_TEX_OLGA:
	case SLOP_TEX_TENTACLE:
		Slop_PaintOlga(texture == SLOP_TEX_TENTACLE);
		break;
	case SLOP_TEX_OLGA_EYE:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			const float dx = u - 0.5f, dy = v - 0.5f, d = hypotf(dx, dy) * 2.0f, streaks = Slop_Noise(atan2f(dy, dx) * 3.8197f + 12.0f, d * 2.0f, 24, 4, 4397);
			struct SlopRgb c = Slop_Mix(Slop_Rgb(1.0f, 0.80f, 0.28f), Slop_Rgb(0.74f, 0.36f, 0.08f),
			                            Slop_Clamp(Slop_Step(0.30f, 0.95f, d) + 0.5f * (streaks - 0.5f), 0.0f, 1.0f));
			// The bar gets a little thicker towards its ends, which are round.
			const float along = fabsf(dx), thick = 0.060f + 0.10f * along, bar = (along < 0.24f) ? (fabsf(dy) / thick) : (hypotf(along - 0.24f, dy) / 0.084f);
			(void)x;
			(void)y;
			c = Slop_Mix(Slop_Rgb(0.07f, 0.03f, 0.05f), c, Slop_Step(0.94f, 1.12f, bar));
			c = Slop_Mix(c, Slop_Rgb(0.20f, 0.05f, 0.06f), Slop_Step(0.84f, 0.95f, d));
			c = Slop_Mix(c, Slop_Rgb(1.0f, 0.96f, 0.82f), 0.75f * Slop_Step(0.055f, 0.030f, hypotf(dx + 0.15f, dy + 0.15f)));
			Slop_Put(ix, iy, c);
		}
		break;
	case SLOP_TEX_BLUE_PAD_0:
	case SLOP_TEX_BLUE_PAD_1:
		Slop_PaintPad(texture - SLOP_TEX_BLUE_PAD_0, true);
		break;
	case SLOP_TEX_STRIPES:
		Slop_PaintHazard(64, 64, 16.0f);
		break;
	case SLOP_TEX_NEON:
	case SLOP_TEX_LANTERN:
		SLOP_PAINT(32, 32)
		{
			SLOP_UV;
			const b32 cold = texture == SLOP_TEX_NEON;
			const float core = 1.0f - 1.7f * fabsf(v - 0.5f), flicker = Slop_Cloud(u, v, 4, 4, 2, 4451);
			(void)x;
			(void)y;
			const struct SlopRgb rim = cold ? Slop_Rgb(0.10f, 0.62f, 0.92f) : Slop_Rgb(1.0f, 0.46f, 0.12f);
			const struct SlopRgb heart = cold ? Slop_Rgb(0.80f, 1.0f, 1.0f) : Slop_Rgb(1.0f, 0.94f, 0.64f);
			Slop_Put(ix, iy, Slop_Mix(rim, heart, Slop_Clamp(core * 0.9f + 0.3f * (flicker - 0.4f), 0.0f, 1.0f)));
		}
		break;
	case SLOP_TEX_GLASS:
		Slop_PaintGlass();
		break;
	case SLOP_TEX_GAUGE:
		SLOP_PAINT(64, 64)
		{
			SLOP_UV;
			const float gx = x - 32.0f, gy = y - 32.0f, r = sqrtf(gx * gx + gy * gy) / 31.0f;
			if (r < 1.0f)
			{
				Slop_Put(ix, iy, Slop_GaugeColor(u, v, gx * 0.7f, gy * 0.7f, r, -0.55f));
			}
		}
		break;
	case SLOP_TEX_POOL:
		// The bay's water, further from the sky.
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			local_persist const struct SlopRgb ramp[5] = {
			    {0.12f, 0.38f, 0.47f}, {0.21f, 0.50f, 0.58f}, {0.36f, 0.64f, 0.70f}, {0.56f, 0.79f, 0.83f}, {0.82f, 0.94f, 0.97f}};
			Slop_Put(ix, iy, Slop_WaterColor(u * 2.0f, v * 2.0f, ramp, 5));
		}
		break;
	case SLOP_TEX_LAVA:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_LavaColor(u * 2.0f, v * 2.0f));
		}
		break;
	case SLOP_TEX_ACID:
		SLOP_PAINT(256, 256)
		{
			SLOP_UV;
			Slop_Put(ix, iy, Slop_AcidColor(u * 2.0f, v * 2.0f));
		}
		break;
	case SLOP_TEX_KELP:
	case SLOP_TEX_SEA_FAN:
	case SLOP_TEX_ANEMONE:
		Slop_PaintGrowth(texture);
		break;
	default:
		if ((texture >= SLOP_TEX_FALL_0) && (texture < SLOP_TEX_FALL_0 + 8))
		{
			Slop_PaintFall((float)(texture - SLOP_TEX_FALL_0) * 0.125f);
			break;
		}
		if ((texture >= SLOP_TEX_SPRAY_0) && (texture < SLOP_TEX_SPRAY_0 + 8))
		{
			Slop_PaintSpray((float)(texture - SLOP_TEX_SPRAY_0) * 0.125f);
			break;
		}
		Slop_PaintSeaSign(texture);
		break;
	}
}

#endif
