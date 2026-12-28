#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 3: what people have put up along the road. The road, the lake,
// the woods, the nest and the guitar are in SlopCupEgg.c.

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

internal void Slop_YardCottage(float node, float side, float out, float turn, float wide, float deep, float high)
{
	const struct SlopSpot s = Slop_Yard(node, side, out);
	Slop_Cottage(s.pos, atan2f(s.forward.x, s.forward.z) + turn, wide, deep, high, s.segment);
}

// A blue cross on white, half up on a day like this.
internal void Slop_Flag(float node, float side, float out)
{
	const struct SlopSpot s = Slop_Yard(node, side, out);
	struct SlopMaterial white = Slop_Material(SLOP_TEX_WHITEWOOD, 2, 2, 1.08f), blue = white;
	white.flags = blue.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_LANDMARK;
	blue.tint = Slop_Rgb(0.10f, 0.26f, 0.72f);
	const struct SlopMaterial pole = Slop_Material(SLOP_TEX_WHITEWOOD, 2, 2, 1.0f);
	Slop_Box(Slop_At(&s, 0.0f, 560.0f, 0.0f), s.right, s_slopUp, s.forward, 11.0f, 620.0f, 11.0f, &pole, s.segment, false);
	// Five strips across: white, blue, white. It hangs in a wave.
	local_persist const float rows[4] = {0.0f, 116.0f, 188.0f, 304.0f}, columns[4] = {0.0f, 140.0f, 212.0f, 480.0f};
	for (s32 r = 0; r < 3; r++)
	{
		for (s32 c = 0; c < 3; c++)
		{
			struct SlopV3 p[4];
			for (s32 k = 0; k < 4; k++)
			{
				const float x = columns[c + (k & 1)], y = rows[r + (k >> 1)];
				p[k] = Slop_At(&s, 14.0f + x, 1160.0f - y - x * 0.10f, 46.0f * sinf(x * 0.012f));
			}
			Slop_Board(p[0], p[1], p[2], p[3], ((r == 1) || (c == 1)) ? &blue : &white, s.segment);
		}
	}
}

// Washing over the road, from one building to the other.
internal void Slop_Laundry(float node, float height)
{
	const struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopV3 forward = Slop_Flatten(s.forward);
	const struct SlopMaterial rope = Slop_Material(SLOP_TEX_WHITEWOOD, 2, 2, 0.75f);
	struct SlopMaterial cloth = Slop_Material(SLOP_TEX_CLOTH, 2, 2, 1.05f), sheet = Slop_Material(SLOP_TEX_WHITEWOOD, 2, 2, 1.08f);
	cloth.flags = sheet.flags = SLOP_BLOCK_DOUBLE_SIDED;
	const float reach = s.half + 60.0f;
	for (s32 i = 0; i < 6; i++)
	{
		const float a = ((float)i / 6.0f * 2.0f - 1.0f), b = ((float)(i + 1) / 6.0f * 2.0f - 1.0f);
		const struct SlopV3 from = Slop_At(&s, a * reach, height - 70.0f * (1.0f - a * a), 0.0f),
		                    to = Slop_At(&s, b * reach, height - 70.0f * (1.0f - b * b), 0.0f);
		const struct SlopV3 way = Slop_Sub(to, from);
		Slop_Box(Slop_LerpV3(from, to, 0.5f), Slop_Unit(way), Slop_Unit(Slop_Cross(forward, way)), forward, Slop_Length(way) * 0.5f, 4.0f, 4.0f, &rope,
		         s.segment, false);
	}
	// Two towels, a sheet, and somebody's long underwear.
	local_persist const float hang[4][4] = {
	    {-0.66f, 130.0f, 150.0f, 0.0f}, {-0.22f, 230.0f, 190.0f, 1.0f}, {0.24f, 120.0f, 140.0f, 0.0f}, {0.62f, 120.0f, 100.0f, 2.0f}};
	for (s32 i = 0; i < 4; i++)
	{
		const float at = hang[i][0], w = hang[i][1] * 0.5f, h = hang[i][2], top = height - 74.0f * (1.0f - at * at);
		struct SlopMaterial m = (hang[i][3] == 0.0f) ? cloth : sheet;
		m.tint = (i == 2) ? Slop_Rgb(0.62f, 0.85f, 1.2f) : Slop_Rgb(1.0f, 1.0f, 1.0f);
		const float blow = 30.0f - 60.0f * (float)(i & 1);
		if (hang[i][3] < 2.0f)
		{
			Slop_Board(Slop_At(&s, at * reach - w, top, 0.0f), Slop_At(&s, at * reach + w, top, 0.0f), Slop_At(&s, at * reach - w, top - h, blow),
			           Slop_At(&s, at * reach + w, top - h, blow * 0.6f), &m, s.segment);
			continue;
		}
		Slop_Board(Slop_At(&s, at * reach - w, top, 0.0f), Slop_At(&s, at * reach + w, top, 0.0f), Slop_At(&s, at * reach - w, top - 60.0f, blow * 0.4f),
		           Slop_At(&s, at * reach + w, top - 60.0f, blow * 0.4f), &m, s.segment);
		for (s32 leg = 0; leg < 2; leg++)
		{
			const float x = at * reach + ((leg == 0) ? -w : 8.0f);
			Slop_Board(Slop_At(&s, x, top - 60.0f, blow * 0.4f), Slop_At(&s, x + w - 8.0f, top - 60.0f, blow * 0.4f), Slop_At(&s, x + 4.0f, top - 210.0f, blow),
			           Slop_At(&s, x + w - 18.0f, top - 210.0f, blow), &m, s.segment);
		}
	}
}

// Hay on a stake.
internal void Slop_HayStake(struct SlopV3 foot, float size, s32 segment)
{
	struct SlopMaterial hay = Slop_Material(SLOP_TEX_TWIGS, 2, 2, 1.0f);
	hay.tint = Slop_Rgb(1.45f, 1.25f, 0.62f);
	const struct SlopMaterial pole = Slop_Material(SLOP_TEX_STICK, 2, 2, 1.0f);
	const float ring[5][2] = {{14.0f * size, 330.0f * size},
	                          {86.0f * size, 280.0f * size},
	                          {124.0f * size, 160.0f * size},
	                          {116.0f * size, 70.0f * size},
	                          {70.0f * size, 24.0f * size}};
	Slop_Lathe(foot, ring, 5, 8, false, &hay, segment);
	Slop_Box(Slop_Add(foot, Slop_V3(0.0f, 190.0f * size, 0.0f)), Slop_V3(1.0f, 0.0f, 0.0f), s_slopUp, Slop_V3(0.0f, 0.0f, 1.0f), 9.0f, 210.0f * size, 9.0f,
	         &pole, segment, false);
}

internal void Slop_Boat(struct SlopV3 at, float turn, struct SlopRgb tint, s32 segment)
{
	struct SlopMaterial hull = Slop_Material(SLOP_TEX_WHITEWOOD, 2, 2, 1.0f), seat = Slop_Material(SLOP_TEX_PLANK, 2, 2, 0.9f);
	hull.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_LANDMARK;
	hull.tint = tint;
	const struct SlopV3 f = {sinf(turn), 0.0f, cosf(turn)}, r = {-f.z, 0.0f, f.x};
	struct SlopV3 p[5 * 9];
	for (s32 i = 0; i < 9; i++)
	{
		const float t = (float)i / 4.0f - 1.0f, wide = 84.0f * sqrtf(1.0f - 0.94f * t * t), rise = 34.0f * t * t;
		for (s32 k = 0; k < 5; k++)
		{
			const float a = ((float)k / 2.0f - 1.0f) * 1.35f;
			p[k * 9 + i] = Slop_Add(
			    at, Slop_Add(Slop_Mul(f, t * 230.0f), Slop_Add(Slop_Mul(r, sinf(a) * wide), Slop_V3(0.0f, rise + 78.0f * (1.0f - cosf(a)) - 26.0f, 0.0f))));
		}
	}
	Slop_Sheet(p, 9, 5, &hull, segment);
	for (s32 i = -1; i <= 1; i += 2)
	{
		Slop_Box(Slop_Add(at, Slop_Add(Slop_Mul(f, (float)i * 74.0f), Slop_V3(0.0f, 24.0f, 0.0f))), r, s_slopUp, f, 72.0f, 5.0f, 20.0f, &seat, segment, false);
	}
}

// A small table with today's eggs, and nobody to pay but a tin.
internal void Slop_EggStand(float node, float side, float out)
{
	const struct SlopSpot s = Slop_Yard(node, side, out);
	const struct SlopMaterial wood = Slop_Material(SLOP_TEX_PLANK, 2, 2, 1.0f), leg = Slop_Material(SLOP_TEX_STICK, 2, 2, 1.0f),
	                          tin = Slop_Material(SLOP_TEX_TIN, 2, 2, 1.0f);
	struct SlopMaterial cloth = Slop_Material(SLOP_TEX_CLOTH, 2, 2, 1.0f), roof = Slop_Material(SLOP_TEX_CLOTH, 1, 1, 1.05f),
	                    shell = Slop_Material(SLOP_TEX_SHELL, 2, 2, 1.05f);
	roof.flags = SLOP_BLOCK_DOUBLE_SIDED;
	Slop_Box(Slop_At(&s, 0.0f, 118.0f, 0.0f), s.right, s_slopUp, s.forward, 190.0f, 8.0f, 74.0f, &wood, s.segment, true);
	Slop_Board(Slop_At(&s, 190.0f, 127.0f, -77.0f), Slop_At(&s, -190.0f, 127.0f, -77.0f), Slop_At(&s, 190.0f, 30.0f, -84.0f),
	           Slop_At(&s, -190.0f, 30.0f, -84.0f), &cloth, s.segment);
	for (s32 k = 0; k < 4; k++)
	{
		const float x = ((k & 1) != 0) ? 182.0f : -182.0f, z = ((k & 2) != 0) ? 70.0f : -70.0f;
		Slop_Box(Slop_At(&s, x, 180.0f, z), s.right, s_slopUp, s.forward, 9.0f, 210.0f, 9.0f, &leg, s.segment, false);
	}
	Slop_Board(Slop_At(&s, -220.0f, 420.0f, 100.0f), Slop_At(&s, 220.0f, 420.0f, 100.0f), Slop_At(&s, -220.0f, 350.0f, -130.0f),
	           Slop_At(&s, 220.0f, 350.0f, -130.0f), &roof, s.segment);
	for (s32 k = 0; k < 7; k++)
	{
		// One of them is a joke.
		const float size = (k == 4) ? 2.1f : 1.0f, x = -150.0f + 42.0f * (float)k + ((k > 4) ? 40.0f : 0.0f), z = -30.0f + 36.0f * (float)(k & 1);
		const float egg[5][2] = {{0.5f, 46.0f * size}, {13.0f * size, 36.0f * size}, {18.0f * size, 18.0f * size}, {13.0f * size, 4.0f * size}, {0.5f, -1.0f}};
		shell.tint = ((k % 3) == 1) ? Slop_Rgb(1.0f, 0.80f, 0.64f) : Slop_Rgb(1.0f, 1.0f, 1.0f);
		Slop_Lathe(Slop_At(&s, x, 127.0f, z), egg, 5, 6, false, &shell, s.segment);
	}
	Slop_Box(Slop_At(&s, 168.0f, 144.0f, -20.0f), s.right, s_slopUp, s.forward, 16.0f, 18.0f, 16.0f, &tin, s.segment, false);
}

// The glass house over the side road: a roof on the hedges.
internal void Slop_Greenhouse(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[1];
	struct SlopMaterial glass = Slop_Material(SLOP_TEX_GLASS, 2, 2, 1.05f), wood = Slop_Material(SLOP_TEX_WHITEWOOD, 2, 2, 1.0f), bush = glass;
	glass.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW | SLOP_BLOCK_LANDMARK;
	wood.flags = SLOP_BLOCK_LANDMARK;
	const s32 first = (s32)((float)r->rows * 0.26f) & ~1, last = (s32)((float)r->rows * 0.74f) & ~1;
	const s32 segment = SlopCup_SpotAt(5.3f, 0.0f).segment;
	(void)bush;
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
				Slop_Board(p[0][n], p[0][n + 1], p[1][n], p[1][n + 1], &glass, segment);
			}
			// A rib at every joint.
			const struct SlopV3 way = Slop_Sub(p[0][n + 1], p[0][n]), forward = Slop_Flatten(r->row[i].forward);
			Slop_Box(Slop_LerpV3(p[0][n], p[0][n + 1], 0.5f), Slop_Unit(way), Slop_Unit(Slop_Cross(forward, way)), forward, Slop_Length(way) * 0.5f + 6.0f,
			         9.0f, 12.0f, &wood, segment, true);
		}
	}
}

// Rows of eggplants, and one that won a prize.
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
}

// Where the lake begins, going away from the road there.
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
}

// A hut of grey logs at the water, and its stove is lit.
internal void Slop_Sauna(void)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[2];
	const struct SlopRow *row = &r->row[(s32)((float)(r->rows - 1) * 0.90f)];
	struct SlopSpot s = SlopCup_SpotAt(14.9f, 0.0f);
	s.forward = Slop_Mul(Slop_Flatten(row->right), -1.0f);
	s.right = Slop_V3(-s.forward.z, 0.0f, s.forward.x);
	s.pos = Slop_Add(row->center, Slop_Mul(s.forward, row->half + 300.0f));
	s.pos.y = row->center.y - 10.0f;
	const struct SlopMaterial post = Slop_Material(SLOP_TEX_STICK, 2, 2, 0.8f), deck = Slop_Material(SLOP_TEX_PLANK, 2, 2, 0.9f);
	Slop_Box(Slop_At(&s, 0.0f, -14.0f, -40.0f), s.right, s_slopUp, s.forward, 280.0f, 14.0f, 260.0f, &deck, s.segment, false);
	for (s32 k = 0; k < 4; k++)
	{
		Slop_Box(Slop_At(&s, (k & 1) ? 230.0f : -230.0f, -170.0f, (k & 2) ? 180.0f : -240.0f), s.right, s_slopUp, s.forward, 16.0f, 150.0f, 16.0f, &post,
		         s.segment, false);
	}
	const struct SlopMaterial log = Slop_Material(SLOP_TEX_PLANK, 2, 1, 0.78f), stone = Slop_Material(SLOP_TEX_GRANITE, 4, 4, 0.8f);
	struct SlopMaterial roof = Slop_Material(SLOP_TEX_SHINGLE, 2, 2, 0.9f), door = Slop_Material(SLOP_TEX_DOOR, 2, 2, 0.95f),
	                    lit = Slop_Material(SLOP_TEX_WHITEWOOD, 4, 4, 1.0f);
	roof.flags = SLOP_BLOCK_DOUBLE_SIDED;
	door.sort = lit.sort = -4;
	lit.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
	lit.tint = Slop_Rgb(1.5f, 1.05f, 0.45f);
	Slop_Box(Slop_At(&s, 0.0f, 130.0f, 0.0f), s.right, s_slopUp, s.forward, 230.0f, 170.0f, 190.0f, &log, s.segment, false);
	const struct SlopV3 a = Slop_At(&s, -270.0f, 330.0f, -270.0f), b = Slop_At(&s, 270.0f, 330.0f, -270.0f);
	const struct SlopV3 c = Slop_At(&s, -270.0f, 440.0f, 0.0f), d = Slop_At(&s, 270.0f, 440.0f, 0.0f);
	const struct SlopV3 e = Slop_At(&s, -270.0f, 330.0f, 230.0f), f = Slop_At(&s, 270.0f, 330.0f, 230.0f);
	Slop_Board(c, d, a, b, &roof, s.segment);
	Slop_Board(d, c, f, e, &roof, s.segment);
	for (s32 k = -1; k <= 1; k += 2)
	{
		// The ends under the roof.
		const float x = (float)k * 229.0f;
		Slop_Board(Slop_At(&s, x, 436.0f, 4.0f * (float)k), Slop_At(&s, x, 436.0f, -4.0f * (float)k), Slop_At(&s, x, 298.0f, 190.0f * (float)k),
		           Slop_At(&s, x, 298.0f, -190.0f * (float)k), &log, s.segment);
	}
	Slop_Board(Slop_At(&s, 128.0f, 240.0f, -192.0f), Slop_At(&s, 20.0f, 240.0f, -192.0f), Slop_At(&s, 128.0f, 10.0f, -192.0f),
	           Slop_At(&s, 20.0f, 10.0f, -192.0f), &door, s.segment);
	Slop_Board(Slop_At(&s, -70.0f, 220.0f, -192.0f), Slop_At(&s, -140.0f, 220.0f, -192.0f), Slop_At(&s, -70.0f, 156.0f, -192.0f),
	           Slop_At(&s, -140.0f, 156.0f, -192.0f), &lit, s.segment);
	Slop_Box(Slop_At(&s, -150.0f, 450.0f, 70.0f), s.right, s_slopUp, s.forward, 32.0f, 90.0f, 32.0f, &stone, s.segment, false);
	SlopCup_AddLamp(Slop_At(&s, -105.0f, 190.0f, -300.0f), Slop_Rgb(0.9f, 0.55f, 0.22f), 620.0f);
}

// The smallest house, with a heart in its door.
internal void Slop_Outhouse(float node, float side, float out)
{
	const struct SlopSpot s = Slop_Yard(node, side, out);
	const struct SlopMaterial red = Slop_Material(SLOP_TEX_COTTAGE, 2, 2, 1.0f);
	struct SlopMaterial roof = Slop_Material(SLOP_TEX_SHINGLE, 2, 2, 0.95f), door = Slop_Material(SLOP_TEX_DOOR, 2, 2, 1.0f);
	roof.flags = SLOP_BLOCK_DOUBLE_SIDED;
	door.sort = -4;
	Slop_Box(Slop_At(&s, 0.0f, 120.0f, 0.0f), s.right, s_slopUp, s.forward, 84.0f, 150.0f, 84.0f, &red, s.segment, false);
	Slop_Board(Slop_At(&s, -112.0f, 262.0f, 112.0f), Slop_At(&s, 112.0f, 262.0f, 112.0f), Slop_At(&s, -112.0f, 300.0f, -120.0f),
	           Slop_At(&s, 112.0f, 300.0f, -120.0f), &roof, s.segment);
	Slop_Board(Slop_At(&s, 52.0f, 224.0f, -86.0f), Slop_At(&s, -52.0f, 224.0f, -86.0f), Slop_At(&s, 52.0f, 6.0f, -86.0f), Slop_At(&s, -52.0f, 6.0f, -86.0f),
	           &door, s.segment);
}

// Big stones the ice left behind.
// deep: how far it goes into the ground.
#define SLOP_BURROW_OUT 112.0f // that far from the edge of the road

internal void Slop_Boulder(struct SlopV3 foot, float size, float deep, s32 seed, s32 segment)
{
	const struct SlopMaterial rock = Slop_Material(SLOP_TEX_GRANITE, 2, 2, 0.95f);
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

// Where an adder lives: a hole under a stone in the bank.
internal void Slop_Burrow(float node, float side, s32 seed)
{
	struct SlopSpot s = SlopCup_SpotAt(node, 0.0f);
	const struct SlopMaterial rock = Slop_Material(SLOP_TEX_GRANITE, 2, 2, 0.95f);
	struct SlopMaterial lip = Slop_Material(SLOP_TEX_GRANITE, 2, 1, 0.90f), dark = Slop_Material(SLOP_TEX_GRANITE, 1, 1, 0.06f);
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

// Leaves on the water, for whoever wants to sit there.
internal void Slop_LilyPads(float node, float side, s32 seed)
{
	struct SlopV3 p;
	s32 segment;
	if (!Slop_ShoreFrom(node, side, &p, &segment))
	{
		return;
	}
	const struct SlopV3 out = Slop_Mul(Slop_Flatten(SlopCup_SpotAt(node, 0.0f).right), side), along = {out.z, 0.0f, -out.x};
	struct SlopMaterial leaf = Slop_Material(SLOP_TEX_LAWN_A, 4, 4, 1.0f);
	leaf.flags = SLOP_BLOCK_NO_SHADOW;
	for (s32 i = 0; i < 4; i++)
	{
		const float size = (i == 0) ? 96.0f : (44.0f + 40.0f * Slop_Hash(seed, i, 919));
		const struct SlopV3 c =
		    Slop_Add(p, Slop_Add(Slop_Mul(out, 210.0f + ((i == 0) ? 0.0f : (90.0f * (float)i - 130.0f))),
		                         Slop_Add(Slop_Mul(along, (i == 0) ? 0.0f : (150.0f * (float)(i - 2) + 60.0f)), Slop_V3(0.0f, 7.0f, 0.0f))));
		struct SlopV3 disc[2 * 9];
		const float turn = 6.28f * Slop_Hash(seed, i, 921);
		for (s32 k = 0; k < 9; k++)
		{
			// With a slice missing.
			const float a = turn - (float)k / 8.0f * 5.7f;
			disc[k] = c;
			disc[9 + k] = Slop_Add(c, Slop_V3(cosf(a) * size, 5.0f, sinf(a) * size));
		}
		Slop_Sheet(disc, 9, 2, &leaf, segment);
	}
}

internal void Slop_EggVillage(void)
{
	struct SlopSpot s;
	s32 segment;

	// ---- home, at the start: a cottage, a flag, and what grows there
	Slop_YardCottage(1.25f, -1.0f, 760.0f, 0.25f, 210.0f, 330.0f, 270.0f);
	Slop_Flag(2.05f, -1.0f, 640.0f);
	Slop_EggStand(2.85f, -1.0f, 330.0f);
	Slop_EggplantField();
	s = SlopCup_SpotAt(1.75f, 0.0f);
	Slop_SignPost(&s, -s.half - 96.0f, -s.half - 20.0f, 420.0f, 230.0f, -0.40f, SLOP_TEX_SIGN_EGG);
	s = SlopCup_SpotAt(2.42f, 0.0f);
	Slop_SignPost(&s, s.half + 96.0f, s.half + 20.0f, 400.0f, 200.0f, 0.40f, SLOP_TEX_SIGN_EGGPLANTS);
	s = SlopCup_SpotAt(3.02f, 0.0f);
	Slop_SignPost(&s, -s.half - 96.0f, -s.half - 20.0f, 400.0f, 200.0f, -0.40f, SLOP_TEX_SIGN_FRESH);

	// ---- the garden and the farm
	Slop_Greenhouse();
	Slop_Laundry(7.28f, 560.0f);
	Slop_Laundry(8.55f, 580.0f);

	// ---- the bay
	Slop_YardCottage(9.75f, -1.0f, 700.0f, -0.20f, 190.0f, 280.0f, 250.0f);
	Slop_Reeds(9.70f, 10.60f, -1.0f, 0.10f);
	Slop_Reeds(11.10f, 15.20f, -1.0f, 0.13f);
	Slop_Reeds(36.10f, 39.60f, 1.0f, 0.12f);
	s = SlopCup_SpotAt(12.05f, 0.0f);
	Slop_SignPost(&s, -s.half - 80.0f, -s.half, 400.0f, 200.0f, -0.40f, SLOP_TEX_SIGN_SNAKES);
	Slop_Sauna();
	s = SlopCup_SpotAt(15.35f, 0.0f);
	Slop_SignPost(&s, -s.half - 80.0f, -s.half, 390.0f, 190.0f, -0.40f, SLOP_TEX_SIGN_SAUNA);
	{
		struct SlopV3 p;
		if (Slop_ShoreFrom(10.35f, -1.0f, &p, &segment))
		{
			Slop_Boat(Slop_Add(p, Slop_Mul(Slop_Flatten(SlopCup_SpotAt(10.35f, 0.0f).right), -260.0f)), 0.7f, Slop_Rgb(0.42f, 0.72f, 0.66f), segment);
		}
		if (Slop_ShoreFrom(37.7f, 1.0f, &p, &segment))
		{
			Slop_Boat(Slop_Add(p, Slop_Mul(Slop_Flatten(SlopCup_SpotAt(37.7f, 0.0f).right), 240.0f)), 1.9f, Slop_Rgb(1.05f, 0.45f, 0.30f), segment);
		}
	}

	// ---- the guitar and the egg
	s = SlopCup_SpotAt(19.25f, 0.0f);
	Slop_SignPost(&s, -s.half - 86.0f, -s.half - 10.0f, 420.0f, 220.0f, -0.40f, SLOP_TEX_SIGN_STAIRS);
	s = SlopCup_SpotAt(31.35f, 0.0f);
	Slop_SignPost(&s, -s.half - 86.0f, -s.half - 10.0f, 420.0f, 220.0f, -0.40f, SLOP_TEX_SIGN_TOUCH);
	s = SlopCup_SpotAt(36.45f, 0.0f);
	Slop_SignPost(&s, s.half + 86.0f, s.half + 10.0f, 420.0f, 220.0f, 0.40f, SLOP_TEX_SIGN_WEATHER);

	// ---- rocks, and the way home through the hay
	s = SlopCup_SpotAt(39.75f, 0.0f);
	Slop_SignPost(&s, s.half + 86.0f, s.half + 10.0f, 410.0f, 210.0f, 0.40f, SLOP_TEX_SIGN_SNAKES);
	for (s32 i = 0; i < 9; i++)
	{
		local_persist const float at[9][4] = {{10.90f, 1.0f, 760.0f, 220.0f},  {11.90f, 1.0f, 820.0f, 260.0f},  {14.10f, 1.0f, 760.0f, 200.0f},
		                                      {36.70f, -1.0f, 460.0f, 130.0f}, {38.40f, -1.0f, 520.0f, 170.0f}, {41.40f, 1.0f, 780.0f, 240.0f},
		                                      {42.60f, -1.0f, 800.0f, 280.0f}, {44.10f, 1.0f, 760.0f, 230.0f},  {17.80f, -1.0f, 420.0f, 120.0f}};
		const struct SlopV3 foot = Slop_EggGround(at[i][0], at[i][1], at[i][2], &segment);
		Slop_Boulder(foot, at[i][3], at[i][3] * 0.25f, i, segment);
	}
	for (s32 i = 0; i < 9; i++)
	{
		const struct SlopV3 foot = Slop_EggGround(46.35f + 0.42f * (float)(i % 5) + 0.2f * (float)(i / 5), -1.0f, 380.0f + 330.0f * (float)(i / 5), &segment);
		Slop_HayStake(foot, 0.9f + 0.25f * Slop_Hash(i, 1, 913), segment);
	}
	Slop_Outhouse(50.15f, -1.0f, 420.0f);

	// ---- for the ones in SlopCupEggCast.c
	for (s32 i = 0; i < 4; i++)
	{
		local_persist const float home[4] = {11.55f, 41.75f, 42.60f, 44.95f};
		for (s32 side = -1; side <= 1; side += 2)
		{
			Slop_Burrow(home[i], (float)side, 20 + i * 2 + side);
		}
	}
	Slop_LilyPads(37.25f, 1.0f, 1);
	Slop_LilyPads(37.70f, 1.0f, 2);
	Slop_LilyPads(38.10f, 1.0f, 3);
	Slop_LilyPads(12.80f, -1.0f, 4);
	Slop_AddPuddles();
	Slop_YardCottage(34.3f, -1.0f, 760.0f, 0.0f, 190.0f, 280.0f, 250.0f);
}

#endif
