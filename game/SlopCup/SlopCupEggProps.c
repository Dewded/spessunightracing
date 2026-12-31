#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 3: what the eggplants have put up along the road, and what the
// snakes have taken over. The road, the bay, the jungle, the nest, the huts and the
// guitar are in SlopCupEgg.c.

#if defined(CTR_NATIVE)

// A spot beside the road, level, looking away from it.
internal struct SlopSpot Slop_Yard(float node, float side, float out)
{
	struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 way = Slop_Flatten(s.forward);
	s.pos = Slop_EggGround(node, side, out, &s.segment);
	s.forward = Slop_Mul(Slop_V3(-way.z, 0.0f, way.x), side); // away from the road
	s.right = Slop_V3(-s.forward.z, 0.0f, s.forward.x);
	return s;
}

internal void Slop_YardHut(float node, float side, float out, float turn, float wide, float high)
{
	const struct SlopSpot s = Slop_Yard(node, side, out);
	// The door looks at the road.
	Slop_Hut(s.pos, atan2f(-s.forward.x, -s.forward.z) + turn, wide, high, 110.0f, s.segment);
}

// ------------------------------------------------------------------ carvings

// Heads on heads, cut out of one trunk and painted, with an egg on the topmost.
internal void Slop_Totem(struct SlopV3 foot, float turn, s32 heads, float size, s32 segment)
{
	struct SlopMaterial mask = Slop_Material(SLOP_TEX_MASK, 4, 2, 1.0f), shell = Slop_Material(SLOP_TEX_SHELL, 4, 4, 1.08f),
	                    wing = Slop_Material(SLOP_TEX_WOVEN, 2, 2, 1.0f);
	mask.flags = shell.flags = SLOP_BLOCK_LANDMARK;
	wing.flags = SLOP_BLOCK_LANDMARK | SLOP_BLOCK_DOUBLE_SIDED;
	const float high = 250.0f * size;
	for (s32 k = 0; k < heads; k++)
	{
		// The middle of the picture is the corner between two sides: that is the nose.
		const float wide = (96.0f - 7.0f * (float)k) * size, from = (float)k * high;
		const float ring[3][2] = {{wide * 0.92f, from + high}, {wide * 1.10f, from + high * 0.52f}, {wide * 0.90f, from}};
		mask.tint = ((k & 1) != 0) ? Slop_Rgb(1.30f, 0.92f, 0.62f) : Slop_Rgb(1.04f, 1.0f, 1.0f);
		Slop_Around(foot, turn - 1.9635f, ring, 3, &mask, segment);
	}
	const float rim[3][2] = {{8.0f * size, 16.0f * size}, {70.0f * size, 24.0f * size}, {78.0f * size, 0.0f}};
	mask.texture = SLOP_TEX_TWIGS;
	mask.tint = Slop_Rgb(1.0f, 1.0f, 1.0f);
	const struct SlopV3 top = Slop_Add(foot, Slop_V3(0.0f, (float)heads * high, 0.0f));
	Slop_Around(top, turn, rim, 3, &mask, segment);
	const float egg[5][2] = {
	    {1.0f, 178.0f * size}, {40.0f * size, 150.0f * size}, {62.0f * size, 88.0f * size}, {50.0f * size, 32.0f * size}, {14.0f * size, 4.0f * size}};
	Slop_Lathe(top, egg, 5, 8, false, &shell, segment);
	// Wings, or ears, at the second head.
	const struct SlopV3 f = {sinf(turn), 0.0f, cosf(turn)}, r = {f.z, 0.0f, -f.x};
	for (s32 k = -1; (k <= 1) && (heads > 1); k += 2)
	{
		const float x = (float)k;
		const struct SlopV3 low = Slop_Add(foot, Slop_V3(0.0f, high * 1.22f, 0.0f)), up = Slop_Add(foot, Slop_V3(0.0f, high * 1.80f, 0.0f));
		Slop_Board(Slop_Add(up, Slop_Mul(r, x * 84.0f * size)), Slop_Add(Slop_Add(up, Slop_Mul(r, x * 300.0f * size)), Slop_V3(0.0f, 60.0f * size, 0.0f)),
		           Slop_Add(low, Slop_Mul(r, x * 84.0f * size)), Slop_Add(Slop_Add(low, Slop_Mul(r, x * 210.0f * size)), Slop_V3(0.0f, 50.0f * size, 0.0f)),
		           &wing, segment);
	}
}

// Stone, on a block of stone, and there before any of them. It looks at the road.
internal void Slop_Idol(struct SlopV3 foot, float turn, float size, s32 seed, s32 segment)
{
	struct SlopMaterial face = Slop_Material(SLOP_TEX_IDOL, 4, 4, 1.0f), back = Slop_Material(SLOP_TEX_BASALT, 4, 4, 1.15f),
	                    hat = Slop_Material(SLOP_TEX_BASALT, 4, 2, 1.0f);
	hat.tint = Slop_Rgb(1.65f, 0.86f, 0.70f);
	local_persist const float shape[5][2] = {{0.42f, 1.00f}, {0.86f, 0.86f}, {0.98f, 0.55f}, {1.06f, 0.24f}, {0.92f, -0.12f}};
	const float tilt = 0.10f * (Slop_Hash(seed, 1, 913) - 0.5f), high = 500.0f * size, wide = 126.0f * size;
	const struct SlopV3 f = {sinf(turn), 0.0f, cosf(turn)}, r = {-f.z, 0.0f, f.x};
	const struct SlopMaterial block = Slop_Material(SLOP_TEX_SLABS, 2, 2, 1.0f);
	Slop_Box(Slop_Add(foot, Slop_V3(0.0f, 50.0f, 0.0f)), r, s_slopUp, f, wide * 1.22f, 66.0f, wide * 1.10f, &block, segment, false);
	foot.y += 166.0f;
	for (s32 half = 0; half < 2; half++)
	{
		struct SlopV3 p[5 * 5];
		for (s32 r = 0; r < 5; r++)
		{
			for (s32 k = 0; k < 5; k++)
			{
				// The front is most of what one sees, and the picture is on it.
				local_persist const float front[5] = {-1.40f, -0.62f, 0.0f, 0.62f, 1.40f}, behind[5] = {1.40f, 2.20f, 3.1416f, 4.08f, 4.8832f};
				const float a = turn + ((half == 0) ? front[k] : behind[k]);
				float out = shape[r][0] * wide;
				if (half == 0)
				{
					// A brow that stands out, eyes that lie deep, a long nose.
					local_persist const float carve[5][5] = {
					    {0, 0, 0, 0, 0}, {0, 0.10f, 0.14f, 0.10f, 0}, {0, -0.10f, 0.24f, -0.10f, 0}, {0, 0.02f, 0.12f, 0.02f, 0}, {0, 0.06f, 0.10f, 0.06f, 0}};
					out += carve[r][k] * wide;
				}
				const float y = shape[r][1] * high;
				p[r * 5 + k] = Slop_Add(foot, Slop_V3(sinf(a) * out + tilt * y, y, cosf(a) * out * 0.92f));
			}
		}
		Slop_Sheet(p, 5, 5, (half == 0) ? &face : &back, segment);
	}
	const float knot[5][2] = {{1.0f, 96.0f}, {62.0f, 88.0f}, {84.0f, 50.0f}, {80.0f, 6.0f}, {60.0f, -14.0f}};
	float ring[5][2];
	for (s32 i = 0; i < 5; i++)
	{
		ring[i][0] = knot[i][0] * size;
		ring[i][1] = knot[i][1] * size;
	}
	Slop_Lathe(Slop_Add(foot, Slop_V3(tilt * high, high - 6.0f * size, 0.0f)), ring, 5, 8, false, &hat, segment);
}

// ------------------------------------------------------------------ light and colour

internal void Slop_Flame(struct SlopV3 at, float size, s32 segment)
{
	struct SlopMaterial hot = Slop_Material(SLOP_TEX_SHELL, 4, 4, 1.0f), core = hot;
	hot.flags = core.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	hot.tint = Slop_Rgb(1.90f, 0.78f, 0.18f);
	core.tint = Slop_Rgb(1.99f, 1.70f, 0.80f);
	core.sort = -2;
	const float outer[5][2] = {{0.5f, 92.0f * size},
	                           {13.0f * size, 56.0f * size},
	                           {25.0f * size, 24.0f * size},
	                           {20.0f * size, 4.0f * size},
	                           {6.0f * size, -4.0f * size}},
	            inner[3][2] = {{0.5f, 54.0f * size}, {12.0f * size, 20.0f * size}, {2.0f, 2.0f}};
	Slop_Lathe(at, outer, 5, 6, false, &hot, segment);
	Slop_Lathe(at, inner, 3, 4, false, &core, segment);
}

internal void Slop_Torch(struct SlopV3 foot, s32 segment)
{
	const u16 also = SlopCup_Track()->also;
	SlopCup_Track()->also = SLOP_BLOCK_SMALL;
	const struct SlopMaterial pole = Slop_Material(SLOP_TEX_CANE, 2, 1, 0.95f), cup = Slop_Material(SLOP_TEX_WOVEN, 2, 2, 1.0f);
	const struct SlopV3 x = {1.0f, 0.0f, 0.0f}, z = {0.0f, 0.0f, 1.0f};
	Slop_Box(Slop_Add(foot, Slop_V3(0.0f, 100.0f, 0.0f)), x, s_slopUp, z, 9.0f, 170.0f, 9.0f, &pole, segment, false);
	const float ring[3][2] = {{34.0f, 312.0f}, {30.0f, 280.0f}, {11.0f, 252.0f}};
	Slop_Lathe(foot, ring, 3, 6, false, &cup, segment);
	Slop_Flame(Slop_Add(foot, Slop_V3(0.0f, 306.0f, 0.0f)), 1.0f, segment);
	SlopCup_AddLamp(Slop_Add(foot, Slop_V3(0.0f, 370.0f, 0.0f)), Slop_Rgb(0.62f, 0.33f, 0.11f), 760.0f);
	SlopCup_Track()->also = also;
}

internal void Slop_YardTorch(float node, float side, float out)
{
	const struct SlopSpot s = Slop_Yard(node, side, out);
	Slop_Torch(s.pos, s.segment);
}

// Pennants over the road from roof to roof, and two lanterns like eggs.
internal void Slop_Garland(float node, float height)
{
	const u16 also = SlopCup_Track()->also;
	SlopCup_Track()->also = SLOP_BLOCK_SMALL;
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 forward = Slop_Flatten(s.forward);
	const struct SlopMaterial rope = Slop_Material(SLOP_TEX_STICK, 2, 2, 0.8f);
	struct SlopMaterial cloth = Slop_Material(SLOP_TEX_WOVEN, 2, 2, 1.05f), lantern = Slop_Material(SLOP_TEX_SHELL, 4, 4, 1.0f);
	cloth.flags = SLOP_BLOCK_DOUBLE_SIDED;
	lantern.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	lantern.tint = Slop_Rgb(1.80f, 1.20f, 0.52f);
	const float reach = s.half + 60.0f;
	for (s32 i = 0; i < 6; i++)
	{
		const float a = ((float)i / 6.0f * 2.0f - 1.0f), b = ((float)(i + 1) / 6.0f * 2.0f - 1.0f);
		const struct SlopV3 from = Slop_At(&s, a * reach, height - 90.0f * (1.0f - a * a), 0.0f),
		                    to = Slop_At(&s, b * reach, height - 90.0f * (1.0f - b * b), 0.0f);
		const struct SlopV3 way = Slop_Sub(to, from);
		Slop_Box(Slop_LerpV3(from, to, 0.5f), Slop_Unit(way), Slop_Unit(Slop_Cross(forward, way)), forward, Slop_Length(way) * 0.5f, 4.0f, 4.0f, &rope,
		         s.segment, false);
	}
	for (s32 i = 0; i < 10; i++)
	{
		const float at = ((float)i + 0.5f) / 5.0f - 1.0f, w = 58.0f, top = height - 93.0f * (1.0f - at * at), blow = 26.0f - 40.0f * (float)(i & 1);
		if ((i == 2) || (i == 7))
		{
			const float egg[5][2] = {{1.0f, 0.0f}, {28.0f, -22.0f}, {44.0f, -66.0f}, {34.0f, -106.0f}, {4.0f, -124.0f}};
			Slop_Lathe(Slop_At(&s, at * reach, top, 0.0f), egg, 5, 6, false, &lantern, s.segment);
			SlopCup_AddLamp(Slop_At(&s, at * reach, top - 90.0f, 0.0f), Slop_Rgb(0.50f, 0.32f, 0.14f), 700.0f);
			continue;
		}
		const struct SlopV3 tip = Slop_At(&s, at * reach, top - 150.0f, blow);
		Slop_Board(Slop_At(&s, at * reach - w, top, 0.0f), Slop_At(&s, at * reach + w, top, 0.0f), Slop_Add(tip, Slop_Mul(s.right, -5.0f)),
		           Slop_Add(tip, Slop_Mul(s.right, 5.0f)), &cloth, s.segment);
	}
	SlopCup_Track()->also = also;
}

// ------------------------------------------------------------------ at the water

internal void Slop_Canoe(struct SlopV3 at, float turn, s32 segment)
{
	struct SlopMaterial hull = Slop_Material(SLOP_TEX_WOVEN, 8, 2, 0.95f), seat = Slop_Material(SLOP_TEX_PLANK, 2, 2, 0.9f),
	                    pole = Slop_Material(SLOP_TEX_CANE, 2, 2, 0.95f);
	hull.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_LANDMARK;
	hull.texture = SLOP_TEX_STICK;
	hull.tint = Slop_Rgb(1.25f, 0.95f, 0.72f);
	const struct SlopV3 f = {sinf(turn), 0.0f, cosf(turn)}, r = {-f.z, 0.0f, f.x};
	struct SlopV3 p[5 * 9];
	for (s32 i = 0; i < 9; i++)
	{
		// Long and thin, both ends turned up.
		const float t = (float)i / 4.0f - 1.0f, wide = 58.0f * sqrtf(1.0f - 0.95f * t * t), rise = 74.0f * t * t * t * t;
		for (s32 k = 0; k < 5; k++)
		{
			const float a = ((float)k / 2.0f - 1.0f) * 1.35f;
			p[k * 9 + i] = Slop_Add(
			    at, Slop_Add(Slop_Mul(f, t * 330.0f), Slop_Add(Slop_Mul(r, sinf(a) * wide), Slop_V3(0.0f, rise + 72.0f * (1.0f - cosf(a)) - 24.0f, 0.0f))));
		}
	}
	Slop_Sheet(p, 9, 5, &hull, segment);
	for (s32 i = -1; i <= 1; i += 2)
	{
		Slop_Box(Slop_Add(at, Slop_Add(Slop_Mul(f, (float)i * 90.0f), Slop_V3(0.0f, 24.0f, 0.0f))), r, s_slopUp, f, 50.0f, 5.0f, 18.0f, &seat, segment, false);
		// And a float on one side, so that it does not roll over.
		Slop_Box(Slop_Add(at, Slop_Add(Slop_Add(Slop_Mul(f, (float)i * 120.0f), Slop_Mul(r, 90.0f)), Slop_V3(0.0f, 36.0f, 0.0f))), r, s_slopUp, f, 120.0f, 6.0f,
		         6.0f, &pole, segment, false);
	}
	Slop_Box(Slop_Add(at, Slop_Add(Slop_Mul(r, 200.0f), Slop_V3(0.0f, 16.0f, 0.0f))), r, s_slopUp, f, 14.0f, 13.0f, 230.0f, &pole, segment, false);
}

// Under a roof of straw: what everybody has brought. It is mostly eggs.
internal void Slop_GiftTable(float node, float side, float out)
{
	const u16 also = SlopCup_Track()->also;
	SlopCup_Track()->also = SLOP_BLOCK_SMALL;
	const struct SlopSpot s = Slop_Yard(node, side, out);
	const struct SlopMaterial wood = Slop_Material(SLOP_TEX_PLANK, 2, 2, 1.0f), leg = Slop_Material(SLOP_TEX_CANE, 2, 2, 1.0f);
	struct SlopMaterial cloth = Slop_Material(SLOP_TEX_WOVEN, 1, 2, 1.0f), roof = Slop_Material(SLOP_TEX_THATCH, 1, 2, 1.05f),
	                    shell = Slop_Material(SLOP_TEX_SHELL, 2, 2, 1.05f), nut = Slop_Material(SLOP_TEX_STICK, 2, 2, 0.8f);
	roof.flags = SLOP_BLOCK_DOUBLE_SIDED;
	Slop_Box(Slop_At(&s, 0.0f, 118.0f, 0.0f), s.right, s_slopUp, s.forward, 190.0f, 8.0f, 74.0f, &wood, s.segment, true);
	Slop_Board(Slop_At(&s, 190.0f, 127.0f, -77.0f), Slop_At(&s, -190.0f, 127.0f, -77.0f), Slop_At(&s, 190.0f, 30.0f, -84.0f),
	           Slop_At(&s, -190.0f, 30.0f, -84.0f), &cloth, s.segment);
	for (s32 k = 0; k < 4; k++)
	{
		const float x = ((k & 1) != 0) ? 182.0f : -182.0f, z = ((k & 2) != 0) ? 70.0f : -70.0f;
		Slop_Box(Slop_At(&s, x, 170.0f, z), s.right, s_slopUp, s.forward, 10.0f, 200.0f, 10.0f, &leg, s.segment, false);
	}
	Slop_Board(Slop_At(&s, 236.0f, 480.0f, 0.0f), Slop_At(&s, -236.0f, 480.0f, 0.0f), Slop_At(&s, 236.0f, 330.0f, -150.0f),
	           Slop_At(&s, -236.0f, 330.0f, -150.0f), &roof, s.segment);
	Slop_Board(Slop_At(&s, -236.0f, 480.0f, 0.0f), Slop_At(&s, 236.0f, 480.0f, 0.0f), Slop_At(&s, -236.0f, 330.0f, 150.0f), Slop_At(&s, 236.0f, 330.0f, 150.0f),
	           &roof, s.segment);
	for (s32 k = 0; k < 8; k++)
	{
		const b32 coconut = (k == 1) || (k == 6);
		const float size = (k == 4) ? 2.1f : 1.0f, x = -156.0f + 42.0f * (float)k + ((k > 4) ? 26.0f : 0.0f), z = -30.0f + 36.0f * (float)(k & 1);
		const float egg[5][2] = {{0.5f, 46.0f * size}, {13.0f * size, 36.0f * size}, {18.0f * size, 18.0f * size}, {13.0f * size, 4.0f * size}, {0.5f, -1.0f}},
		            ball[5][2] = {{0.5f, 44.0f}, {18.0f, 36.0f}, {24.0f, 20.0f}, {17.0f, 5.0f}, {0.5f, -1.0f}};
		shell.tint = ((k % 3) == 0) ? Slop_Rgb(1.0f, 0.80f, 0.64f) : Slop_Rgb(1.0f, 1.0f, 1.0f);
		Slop_Lathe(Slop_At(&s, x, 127.0f, z), coconut ? ball : egg, 5, 6, false, coconut ? &nut : &shell, s.segment);
	}
	SlopCup_Track()->also = also;
}

// The roof over the side road: creepers on canes, and little ones hanging from them.
internal void Slop_Eggplant(struct SlopV3 top, float size, s32 segment);

internal void Slop_Arbour(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[1];
	struct SlopMaterial roof = Slop_Material(SLOP_TEX_VINES, 2, 2, 1.10f), wood = Slop_Material(SLOP_TEX_CANE, 2, 2, 1.0f);
	roof.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_LANDMARK;
	wood.flags = SLOP_BLOCK_LANDMARK;
	const s32 first = (s32)((float)r->rows * 0.26f) & ~1, last = (s32)((float)r->rows * 0.74f) & ~1;
	const s32 segment = SlopCup_SpotAt(5.3f, 0.0f).segment;
	for (s32 i = first; i <= last; i += 2)
	{
		struct SlopV3 p[2][5];
		for (s32 k = 0; k < 2; k++)
		{
			const struct SlopRow *row = &r->row[SLOP_MIN(i + k * 2, last)];
			local_persist const float at[5][2] = {{-90.0f, 250.0f}, {-80.0f, 470.0f}, {0.0f, 660.0f}, {80.0f, 470.0f}, {90.0f, 250.0f}};
			for (s32 n = 0; n < 5; n++)
			{
				const float x = (n == 2) ? 0.0f : ((n < 2) ? -row->half : row->half) + at[n][0];
				p[k][n] = Slop_Add(row->center, Slop_Add(Slop_Mul(row->right, x), Slop_V3(0.0f, at[n][1], 0.0f)));
			}
		}
		for (s32 n = 0; n < 4; n++)
		{
			if (i < last)
			{
				Slop_Board(p[0][n], p[0][n + 1], p[1][n], p[1][n + 1], &roof, segment);
			}
			// A rib at every other joint.
			if ((i - first) % 4 != 0)
			{
				continue;
			}
			const struct SlopV3 way = Slop_Sub(p[0][n + 1], p[0][n]), forward = Slop_Flatten(r->row[i].forward);
			Slop_Box(Slop_LerpV3(p[0][n], p[0][n + 1], 0.5f), Slop_Unit(way), Slop_Unit(Slop_Cross(forward, way)), forward, Slop_Length(way) * 0.5f + 6.0f,
			         11.0f, 13.0f, &wood, segment, false);
		}
		if (i < last)
		{
			// Little ones, asleep.
			SlopCup_Track()->also = SLOP_BLOCK_SMALL;
			const float t = 0.30f + 0.25f * Slop_Hash(i, 1, 905);
			Slop_Eggplant(Slop_LerpV3(Slop_LerpV3(p[0][1], p[0][2], t), Slop_LerpV3(p[1][1], p[1][2], t), 0.5f), 62.0f, segment);
			Slop_Eggplant(Slop_LerpV3(Slop_LerpV3(p[0][3], p[0][2], t + 0.2f), Slop_LerpV3(p[1][3], p[1][2], t + 0.2f), 0.3f), 54.0f, segment);
			SlopCup_Track()->also = 0;
		}
	}
}

// One that is nearly ripe.
internal void Slop_Eggplant(struct SlopV3 top, float size, s32 segment)
{
	local_persist const float fruit[5][2] = {{0.10f, 0.0f}, {0.34f, -0.35f}, {0.52f, -1.0f}, {0.40f, -1.45f}, {0.02f, -1.62f}};
	float ring[5][2];
	for (s32 i = 0; i < 5; i++)
	{
		ring[i][0] = fruit[i][0] * size;
		ring[i][1] = fruit[i][1] * size;
	}
	struct SlopMaterial skin = Slop_Material(SLOP_TEX_EGGPLANT, 1, 1, 1.0f);
	skin.tint = Slop_Rgb(0.62f, 0.22f, 0.76f);
	skin.flags = SLOP_BLOCK_NO_SHADOW;
	Slop_Lathe(top, ring, 5, 6, false, &skin, segment);
}

internal void Slop_EggplantField(void)
{
	const u16 also = SlopCup_Track()->also;
	SlopCup_Track()->also = SLOP_BLOCK_SMALL;
	s32 segment;
	for (s32 row = 0; row < 4; row++)
	{
		for (s32 i = 0; i < 8; i++)
		{
			const float node = 1.72f + 0.185f * (float)i;
			const struct SlopV3 foot = Slop_EggGround(node, 1.0f, 330.0f + 190.0f * (float)row, &segment);
			Slop_Bush(foot, 0.82f + 0.2f * Slop_Hash(row, i, 901), SLOP_TEX_BUSH, row * 8 + i, segment);
			for (s32 k = 0; (k < 2) && (row < 2); k++)
			{
				// On the side of the road.
				const struct SlopSpot home = SlopCup_SpotAt(node, 0.0f);
				const float along = (k == 0) ? -62.0f : 54.0f;
				Slop_Eggplant(Slop_Add(foot, Slop_Add(Slop_Mul(Slop_Flatten(home.right), -104.0f),
				                                      Slop_Add(Slop_Mul(Slop_Flatten(home.forward), along),
				                                               Slop_V3(0.0f, 128.0f + 40.0f * Slop_Hash(row * 8 + i, k, 903), 0.0f)))),
				              54.0f, segment);
			}
		}
	}
	SlopCup_Track()->also = also;
}

// Where the bay begins, going away from the road there.
internal b32 Slop_ShoreFrom(float node, float side, struct SlopV3 *out, s32 *segment)
{
	for (float away = 220.0f; away < 2600.0f; away += 60.0f)
	{
		const struct SlopV3 p = Slop_EggGround(node, side, away, segment);
		if (p.y < SLOP_WATER_Y - 8.0f)
		{
			*out = Slop_V3(p.x, SLOP_WATER_Y, p.z);
			return Slop_LandAt(p.x, p.z).road > 200.0f;
		}
	}
	return false;
}

internal b32 Slop_UnderJetty(struct SlopV3 p, float room)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[2];
	for (s32 i = 0; i < r->rows; i++)
	{
		const struct SlopV3 to = Slop_Sub(p, r->row[i].center), way = Slop_Flatten(r->row[i].forward);
		if ((fabsf(to.x * way.x + to.z * way.z) < 200.0f) && (fabsf(to.x * way.z - to.z * way.x) < r->row[i].half + room))
		{
			return true;
		}
	}
	return false;
}

internal void Slop_Reeds(float from, float to, float side, float step)
{
	const u16 also = SlopCup_Track()->also;
	SlopCup_Track()->also = SLOP_BLOCK_SMALL;
	struct SlopMaterial reed = Slop_Material(SLOP_TEX_REED, 2, 2, 1.0f);
	reed.flags = SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_DOUBLE_SIDED;
	s32 seed = (s32)(from * 100.0f);
	for (float t = from; t < to; t += step * (0.6f + 0.8f * Slop_Hash(seed, 1, 907)), seed++)
	{
		struct SlopV3 p;
		s32 segment;
		if (!Slop_ShoreFrom(t, side, &p, &segment) || Slop_UnderJetty(p, 110.0f))
		{
			continue;
		}
		const float size = 200.0f + 90.0f * Slop_Hash(seed, 2, 907), turn = 3.14f * Slop_Hash(seed, 3, 907);
		reed.tint = Slop_Rgb(0.9f + 0.2f * Slop_Hash(seed, 4, 907), 1.0f, 0.9f);
		Slop_Card(Slop_Sub(p, Slop_V3(0.0f, 24.0f, 0.0f)), turn, size * 1.3f, size, 20.0f, &reed, segment);
		Slop_Card(Slop_Sub(p, Slop_V3(0.0f, 24.0f, 0.0f)), turn + 1.4f, size * 1.1f, size * 0.86f, -20.0f, &reed, segment);
	}
	SlopCup_Track()->also = also;
}

// At the far end of the bridge, on long legs: whoever waits there for fish has seen
// something else in the water.
internal void Slop_FishingHut(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[2];
	const struct SlopRow *row = &r->row[(s32)((float)(r->rows - 1) * 0.90f)];
	const s32 segment = SlopCup_SpotAt(14.9f, 0.0f).segment;
	const struct SlopV3 way = Slop_Flatten(row->right);
	struct SlopV3 foot = Slop_Sub(row->center, Slop_Mul(way, row->half + 330.0f));
	const float floor = row->center.y - SLOP_WATER_Y;
	foot.y = SLOP_WATER_Y;
	Slop_Hut(foot, atan2f(way.x, way.z), 210.0f, 250.0f, SLOP_MAX(floor, 160.0f), segment);
	SlopCup_AddLamp(Slop_Add(foot, Slop_Add(Slop_Mul(way, 330.0f), Slop_V3(0.0f, floor + 190.0f, 0.0f))), Slop_Rgb(0.70f, 0.42f, 0.18f), 620.0f);
}

// Lumps of black rock. deep: how far it goes into the ground.
#define SLOP_BURROW_OUT 112.0f // that far from the edge of the road

internal void Slop_Boulder(struct SlopV3 foot, float size, float deep, s32 seed, s32 segment)
{
	const struct SlopMaterial rock = Slop_Material(SLOP_TEX_BASALT, 2, 2, 0.95f);
	struct SlopV3 p[5 * 9];
	for (s32 r = 0; r < 5; r++)
	{
		for (s32 k = 0; k < 9; k++)
		{
			local_persist const float shape[5][2] = {{0.05f, 0.92f}, {0.62f, 0.80f}, {0.95f, 0.42f}, {1.06f, 0.10f}, {1.04f, -0.25f}};
			const s32 at = k % 8;
			const float a = (float)(8 - k) / 8.0f * 6.2831853f, rough = 0.80f + 0.42f * Slop_Hash(at + seed * 9, r, 911);
			p[r * 9 + k] = Slop_Add(foot, Slop_V3(cosf(a) * shape[r][0] * rough * size, (r == 4) ? -deep : (shape[r][1] * size * (0.86f + 0.2f * rough)),
			                                      sinf(a) * shape[r][0] * rough * size * 0.8f));
		}
	}
	Slop_Sheet(p, 9, 5, &rock, segment);
}

// How high the rock beside the road is, that far from its middle.
internal float Slop_BankAt(float node, float across)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	const s32 row = SLOP_MIN((s32)(SlopCup_NodeToRow(node) + 0.5f), r->rows - 1);
	const struct SlopRow *at = &r->row[row];
	float before = 0.0f, low = 0.0f;
	for (s32 c = 0; c < r->perRow; c++)
	{
		const struct SlopV3 p = t->pos[Slop_RowVertex(r, row, c)], d = Slop_Sub(p, at->center);
		const float out = d.x * at->right.x + d.z * at->right.z;
		if (out >= across)
		{
			return (c == 0) ? p.y : Slop_Lerp(low, p.y, (across - before) / SLOP_MAX(out - before, 1.0f));
		}
		before = out;
		low = p.y;
	}
	return low;
}

// Where a snake lives: a hole under a stone in the bank.
internal void Slop_Burrow(float node, float side, s32 seed)
{
	struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopMaterial rock = Slop_Material(SLOP_TEX_BASALT, 2, 2, 0.95f);
	struct SlopMaterial lip = Slop_Material(SLOP_TEX_BASALT, 2, 1, 0.90f), dark = Slop_Material(SLOP_TEX_BASALT, 1, 1, 0.06f);
	const float size = 215.0f, middle = side * (s.half + SLOP_BURROW_OUT + 225.0f), foot = Slop_BankAt(node, side * (s.half + SLOP_BURROW_OUT));
	struct SlopV3 p[5 * 9];
	s.forward = Slop_Flatten(s.forward);
	for (s32 r = 0; r < 5; r++)
	{
		for (s32 k = 0; k < 9; k++)
		{
			local_persist const float shape[5][2] = {{0.05f, 1.08f}, {0.60f, 0.98f}, {0.92f, 0.62f}, {1.02f, 0.26f}, {1.02f, 0.0f}};
			const s32 at = k % 8;
			const float a = (float)k / 8.0f * 6.2831853f, rough = 0.86f + 0.26f * Slop_Hash(at + seed * 9, r, 917);
			const float x = cosf(a) * shape[r][0] * rough * size, z = sinf(a) * shape[r][0] * rough * size;
			struct SlopV3 q = Slop_Add(s.pos, Slop_Add(Slop_Mul(s.right, middle + x), Slop_Mul(s.forward, z)));
			const float bank = Slop_BankAt(node + z / 1630.0f, middle + x);
			q.y = (r == 4) ? (bank - 24.0f) : SLOP_MAX(foot + shape[r][1] * rough * size, bank + 6.0f);
			p[r * 9 + k] = q;
		}
	}
	Slop_Sheet(p, 9, 5, &rock, s.segment);

	lip.flags |= SLOP_BLOCK_DOUBLE_SIDED;
	for (s32 r = 0; r < 3; r++)
	{
		for (s32 k = 0; k < 5; k++)
		{
			local_persist const float in[3] = {-12.0f, 20.0f, 170.0f}, wide[3] = {116.0f, 142.0f, 150.0f};
			const float a = (float)((side > 0.0f) ? (4 - k) : k) / 4.0f * 3.1415927f, rough = 0.92f + 0.18f * Slop_Hash(k + seed * 5, r, 919);
			const float across = side * (s.half + SLOP_BURROW_OUT + in[r]);
			struct SlopV3 q = Slop_Add(s.pos, Slop_Add(Slop_Mul(s.right, across), Slop_Mul(s.forward, cosf(a) * wide[r] * rough)));
			q.y = SLOP_MAX(foot - 14.0f + sinf(a) * wide[r] * rough * ((r == 2) ? 1.3f : 1.0f),
			               Slop_BankAt(node + cosf(a) * wide[r] * rough / 1630.0f, across) - 10.0f);
			p[r * 5 + k] = q;
		}
	}
	Slop_Sheet(p, 5, 3, &lip, s.segment);

	// And dark inside.
	dark.flags |= SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	for (s32 r = 0; r < 3; r++)
	{
		for (s32 k = 0; k < 5; k++)
		{
			const float a = (float)k / 4.0f * 3.1415927f, wide = 122.0f * (1.0f - 0.49f * (float)r);
			struct SlopV3 q = Slop_Add(s.pos, Slop_Add(Slop_Mul(s.right, side * (s.half + SLOP_BURROW_OUT)), Slop_Mul(s.forward, cosf(a) * wide)));
			q.y = foot - 14.0f + sinf(a) * wide;
			p[r * 5 + k] = q;
		}
	}
	Slop_Sheet(p, 5, 3, &dark, s.segment);
}

// Water that stands on the road once it has rained for a while. Drawn as large as it
// is wet, see Slop_ShowPuddles.
struct SlopPuddle
{
	s32 vertex;
	struct SlopV3 rest[9];
	float late; // some fill sooner than others
};

#define SLOP_PUDDLES 26

global_variable struct SlopPuddle s_slopPuddle[SLOP_PUDDLES];
global_variable s32 s_slopPuddles;
global_variable float s_slopPuddlesShown; // how large

internal void Slop_AddPuddles(void)
{
	local_persist const float at[SLOP_PUDDLES][3] = {{1.55f, -0.42f, 230.0f},  {2.30f, 0.50f, 260.0f},   {3.40f, -0.20f, 220.0f},  {4.30f, 0.45f, 200.0f},
	                                                 {5.95f, -0.48f, 230.0f},  {7.05f, 0.30f, 240.0f},   {8.20f, -0.40f, 260.0f},  {9.30f, 0.48f, 230.0f},
	                                                 {10.60f, -0.25f, 250.0f}, {11.95f, 0.45f, 190.0f},  {13.40f, -0.45f, 260.0f}, {14.30f, 0.40f, 230.0f},
	                                                 {16.60f, 0.20f, 240.0f},  {18.30f, -0.35f, 250.0f}, {31.10f, 0.30f, 210.0f},  {34.10f, -0.48f, 230.0f},
	                                                 {36.35f, 0.35f, 260.0f},  {37.45f, -0.40f, 240.0f}, {38.90f, 0.10f, 250.0f},  {40.20f, -0.50f, 180.0f},
	                                                 {42.20f, 0.40f, 200.0f},  {44.60f, -0.35f, 210.0f}, {46.40f, 0.42f, 250.0f},  {47.30f, -0.30f, 260.0f},
	                                                 {48.90f, 0.35f, 230.0f},  {50.30f, -0.45f, 240.0f}};
	void *tex[4];
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_Texture(SLOP_TEX_PUDDLE, 2, 2, f & 1, f >> 1);
	}
	s_slopPuddles = 0;
	s_slopPuddlesShown = -1.0f;
	for (s32 i = 0; i < SLOP_PUDDLES; i++)
	{
		struct SlopPuddle *p = &s_slopPuddle[s_slopPuddles++];
		p->vertex = SlopCup_Track()->vertCount;
		p->late = Slop_Hash(i, 1, 917);
		Slop_Decal(at[i][0], at[i][1], at[i][2], at[i][2] * (0.62f + 0.3f * Slop_Hash(i, 2, 917)), 4.0f, tex, 0, TERRAIN_NONE, SLOP_BLOCK_NO_SHADOW);
		for (s32 k = 0; k < 9; k++)
		{
			p->rest[k] = SlopCup_Track()->pos[p->vertex + k];
		}
	}
}

// ------------------------------------------------------------------ the old temple

// high: how much of the shaft still stands.
internal void Slop_Column(const struct SlopSpot *s, float across, float high, b32 whole)
{
	const struct SlopMaterial stone = Slop_Material(SLOP_TEX_SLABS, 2, 1, 1.0f), block = Slop_Material(SLOP_TEX_SLABS, 4, 4, 1.05f);
	const struct SlopV3 f = Slop_Flatten(s->forward);
	Slop_Box(Slop_At(s, across, 20.0f, 0.0f), s->right, s_slopUp, f, 124.0f, 110.0f, 124.0f, &block, s->segment, false);
	Slop_Box(Slop_At(s, across, 130.0f + high * 0.5f, 0.0f), s->right, s_slopUp, f, 84.0f, high * 0.5f, 84.0f, &stone, s->segment, false);
	if (whole)
	{
		Slop_Box(Slop_At(s, across, 160.0f + high, 0.0f), s->right, s_slopUp, f, 116.0f, 34.0f, 116.0f, &block, s->segment, true);
	}
}

// Four columns, a beam, and a face that has seen everybody come and go.
internal void Slop_TempleGate(float node)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 f = Slop_Flatten(s.forward);
	const struct SlopMaterial beam = Slop_Material(SLOP_TEX_SLABS, 1, 2, 1.0f), block = Slop_Material(SLOP_TEX_SLABS, 2, 2, 0.9f),
	                          face = Slop_Material(SLOP_TEX_IDOL, 2, 2, 1.08f);
	const float high = 620.0f, reach = s.half + 290.0f;
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Column(&s, (float)side * reach, high, true);
	}
	Slop_Box(Slop_At(&s, 0.0f, high + 258.0f, 0.0f), s.right, s_slopUp, f, reach + 190.0f, 66.0f, 100.0f, &beam, s.segment, true);
	Slop_Box(Slop_At(&s, 0.0f, high + 350.0f, 0.0f), s.right, s_slopUp, f, 330.0f, 40.0f, 90.0f, &block, s.segment, false);
	Slop_Box(Slop_At(&s, 0.0f, high + 470.0f, 0.0f), s.right, s_slopUp, f, 170.0f, 170.0f, 118.0f, &face, s.segment, false);
}

internal void Slop_EggVillage(void)
{
	struct SlopSpot s;
	s32 segment;

	// ---- the start: somebody's hut, gifts for the egg, and where the little ones grow
	Slop_YardHut(1.18f, -1.0f, 820.0f, 0.30f, 230.0f, 280.0f);
	Slop_GiftTable(2.85f, -1.0f, 330.0f);
	Slop_EggplantField();
	s = SlopCup_SpotAt(2.05f, 0.0f);
	// The ground first: it says which piece of the road these go with.
	const struct SlopV3 totem = Slop_EggGround(2.05f, -1.0f, 520.0f, &segment);
	Slop_Totem(totem, atan2f(-s.forward.x + s.right.x, -s.forward.z + s.right.z), 2, 1.0f, segment);
	s = SlopCup_SpotAt(1.75f, 0.0f);
	Slop_SignPost(&s, -s.half - 96.0f, -s.half - 20.0f, 420.0f, 230.0f, -0.40f, SLOP_TEX_SIGN_EGG);
	s = SlopCup_SpotAt(2.42f, 0.0f);
	Slop_SignPost(&s, s.half + 96.0f, s.half + 20.0f, 400.0f, 200.0f, 0.40f, SLOP_TEX_SIGN_NURSERY);
	s = SlopCup_SpotAt(3.02f, 0.0f);
	Slop_SignPost(&s, -s.half - 96.0f, -s.half - 20.0f, 400.0f, 200.0f, -0.40f, SLOP_TEX_SIGN_GIFTS);

	// ---- the side road and the village
	Slop_Arbour();
	Slop_Garland(7.28f, 600.0f);
	Slop_Garland(8.55f, 620.0f);

	// ---- the bay
	Slop_YardHut(9.80f, -1.0f, 720.0f, -0.20f, 210.0f, 260.0f);
	Slop_Reeds(9.70f, 10.60f, -1.0f, 0.10f);
	Slop_Reeds(11.10f, 15.20f, -1.0f, 0.13f);
	Slop_Reeds(36.10f, 39.60f, 1.0f, 0.12f);
	s = SlopCup_SpotAt(10.15f, 0.0f);
	Slop_SignPost(&s, -s.half - 80.0f, -s.half, 400.0f, 200.0f, -0.40f, SLOP_TEX_SIGN_BITES);
	s = SlopCup_SpotAt(12.05f, 0.0f);
	Slop_SignPost(&s, -s.half - 80.0f, -s.half, 400.0f, 200.0f, -0.40f, SLOP_TEX_SIGN_SNAKES);
	Slop_FishingHut();
	{
		struct SlopV3 p;
		if (Slop_ShoreFrom(10.35f, -1.0f, &p, &segment))
		{
			Slop_Canoe(Slop_Add(p, Slop_Mul(Slop_Flatten(SlopCup_SpotAt(10.35f, 0.0f).right), -330.0f)), 0.7f, segment);
		}
		if (Slop_ShoreFrom(37.7f, 1.0f, &p, &segment))
		{
			Slop_Canoe(Slop_Add(p, Slop_Mul(Slop_Flatten(SlopCup_SpotAt(37.7f, 0.0f).right), 330.0f)), 1.9f, segment);
		}
		if (Slop_ShoreFrom(38.6f, 1.0f, &p, &segment))
		{
			Slop_Canoe(Slop_Add(p, Slop_Mul(Slop_Flatten(SlopCup_SpotAt(38.6f, 0.0f).right), 420.0f)), 2.7f, segment);
		}
	}

	// ---- the guitar and the egg
	s = SlopCup_SpotAt(19.25f, 0.0f);
	Slop_SignPost(&s, -s.half - 86.0f, -s.half - 10.0f, 420.0f, 220.0f, -0.40f, SLOP_TEX_SIGN_STAIRS);
	s = SlopCup_SpotAt(31.35f, 0.0f);
	Slop_SignPost(&s, -s.half - 86.0f, -s.half - 10.0f, 420.0f, 220.0f, -0.40f, SLOP_TEX_SIGN_TOUCH);
	s = SlopCup_SpotAt(36.45f, 0.0f);
	Slop_SignPost(&s, s.half + 86.0f, s.half + 10.0f, 420.0f, 220.0f, 0.40f, SLOP_TEX_SIGN_WEATHER);
	Slop_YardHut(34.3f, -1.0f, 780.0f, 0.0f, 210.0f, 260.0f);

	// ---- the temple, which belongs to the snakes now
	s = SlopCup_SpotAt(39.55f, 0.0f);
	Slop_SignPost(&s, s.half + 86.0f, s.half + 10.0f, 410.0f, 210.0f, 0.40f, SLOP_TEX_SIGN_SNAKES);
	Slop_TempleGate(40.02f);
	for (s32 i = 0; i < 9; i++)
	{
		local_persist const float at[9][3] = {{11.22f, 1.0f, 330.0f},  {12.10f, 1.0f, 190.0f}, {41.55f, -1.0f, 360.0f},
		                                      {41.70f, 1.0f, 170.0f},  {42.95f, 1.0f, 400.0f}, {43.20f, -1.0f, 240.0f},
		                                      {44.45f, -1.0f, 420.0f}, {44.50f, 1.0f, 300.0f}, {45.35f, 1.0f, 210.0f}};
		s = SlopCup_SpotAt(at[i][0], 0.0f);
		s.pos.y = Slop_BankAt(at[i][0], at[i][1] * (s.half + 330.0f)) - 70.0f;
		Slop_Column(&s, at[i][1] * (s.half + 330.0f), at[i][2], false);
	}
	for (s32 i = 0; i < 7; i++)
	{
		local_persist const float at[7][4] = {{10.90f, 1.0f, 760.0f, 220.0f},  {11.90f, 1.0f, 820.0f, 260.0f},  {14.10f, 1.0f, 760.0f, 200.0f},
		                                      {36.70f, -1.0f, 460.0f, 130.0f}, {38.40f, -1.0f, 520.0f, 170.0f}, {42.60f, -1.0f, 800.0f, 280.0f},
		                                      {17.80f, -1.0f, 420.0f, 120.0f}};
		const struct SlopV3 foot = Slop_EggGround(at[i][0], at[i][1], at[i][2], &segment);
		Slop_Boulder(foot, at[i][3], at[i][3] * 0.25f, i, segment);
	}

	// ---- the way home, past the old ones
	for (s32 i = 0; i < 5; i++)
	{
		const float node = 46.30f + 0.62f * (float)i;
		s = SlopCup_SpotAt(node, 0.0f);
		// A little towards whoever comes.
		const struct SlopV3 foot = Slop_EggGround(node, -1.0f, 400.0f, &segment);
		Slop_Idol(foot, atan2f(s.right.x - 0.55f * s.forward.x, s.right.z - 0.55f * s.forward.z), 0.86f + 0.30f * Slop_Hash(i, 1, 915), i, segment);
	}
	Slop_YardHut(50.05f, -1.0f, 680.0f, 0.25f, 220.0f, 270.0f);

	// ---- fire, wherever they walk at night
	local_persist const float torch[][3] = {
	    {0.55f, -1.0f, 190.0f},  {0.55f, 1.0f, 190.0f},   {3.30f, -1.0f, 200.0f},  {9.30f, -1.0f, 210.0f},  {16.60f, 1.0f, 210.0f},  {17.60f, 1.0f, 210.0f},
	    {18.60f, 1.0f, 210.0f},  {19.60f, 1.0f, 180.0f},  {19.60f, -1.0f, 180.0f}, {32.30f, -1.0f, 210.0f}, {33.60f, -1.0f, 210.0f}, {35.00f, -1.0f, 210.0f},
	    {46.62f, -1.0f, 260.0f}, {47.42f, -1.0f, 260.0f}, {48.22f, -1.0f, 260.0f}, {49.30f, 1.0f, 210.0f},  {50.40f, 1.0f, 200.0f}};
	for (s32 i = 0; i < (s32)len(torch); i++)
	{
		Slop_YardTorch(torch[i][0], torch[i][1], torch[i][2]);
	}

	// ---- for the ones in SlopCupEggCast.c
	for (s32 i = 0; i < 4; i++)
	{
		local_persist const float home[4] = {11.55f, 41.75f, 42.60f, 44.95f};
		for (s32 side = -1; side <= 1; side += 2)
		{
			Slop_Burrow(home[i], (float)side, 20 + i * 2 + side);
		}
	}
	Slop_AddPuddles();
}

#endif
