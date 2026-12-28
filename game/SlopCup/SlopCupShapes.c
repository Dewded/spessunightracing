#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: what everyone on the first track looks like, frame by frame. What
// they do all day is in SlopCupCast.c.

#if defined(CTR_NATIVE)

#define SLOP_WALK_FRAMES                                     8
#define SLOP_BIN_FRAMES                                      8
#define SLOP_HAND_FRAMES                                     5

#define SLICE(x, y, z, wide, front, back, box, belly, spine) {x, y, z, wide, front, back, box, belly, spine}

// Their face, from the neck up; the pose is where it sits. sleepy: how far the lids are down.
internal void Slop_GoslingFace(struct SlopSculpt *s, float sleepy)
{
	const struct SlopRgb olive = {1.00f, 0.78f, 0.34f}, yellow = {1.72f, 1.34f, 0.50f}, cream = {1.80f, 1.60f, 1.00f};
	const struct SlopRgb orange = {1.34f, 0.62f, 0.14f}, deep = {0.84f, 0.30f, 0.09f}, lid = {0.72f, 0.52f, 0.20f}, rim = {0.40f, 0.24f, 0.10f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopSlice head[7] = {
	    SLICE(0.0f, 20.0f, -39.0f, 5.0f, 6.0f, 4.0f, 1.0f, olive, olive),     SLICE(0.0f, 18.0f, -30.0f, 25.0f, 22.0f, 20.0f, 1.0f, yellow, olive),
	    SLICE(0.0f, 16.0f, -8.0f, 38.0f, 30.0f, 33.0f, 0.95f, yellow, olive), SLICE(0.0f, 12.0f, 14.0f, 39.0f, 30.0f, 32.0f, 0.95f, cream, olive),
	    SLICE(0.0f, 5.0f, 32.0f, 31.0f, 25.0f, 21.0f, 0.95f, cream, yellow),  SLICE(0.0f, 0.0f, 42.0f, 22.0f, 19.0f, 11.0f, 0.95f, yellow, yellow),
	    SLICE(0.0f, -1.0f, 46.0f, 13.0f, 12.0f, 6.0f, 1.0f, yellow, yellow),
	};
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
	Slop_Body(s, head, 7, 10, true, true);
	// Hair that has not been told what to do.
	for (s32 k = -1; k <= 1; k++)
	{
		const float x = (float)k;
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, Slop_V3(4.0f * x, 44.0f, -6.0f), Slop_V3(15.0f * x + 2.0f, 63.0f, -10.0f), Slop_V3(24.0f * x + 5.0f, 72.0f - 7.0f * fabsf(x), -27.0f),
		           Slop_V3(5.5f, 0.0f, 3.0f), 3.0f, olive, yellow);
	}
	// The beak: a high bridge, a dip and a spoon at the end.
	const struct SlopSlice upper[6] = {
	    SLICE(0.0f, 6.0f, 36.0f, 23.0f, 5.0f, 17.0f, 0.9f, deep, orange), SLICE(0.0f, 3.0f, 50.0f, 21.0f, 4.0f, 12.0f, 0.9f, deep, orange),
	    SLICE(0.0f, 1.0f, 64.0f, 21.0f, 3.0f, 7.0f, 0.9f, deep, orange),  SLICE(0.0f, 2.0f, 77.0f, 23.0f, 3.0f, 6.0f, 0.9f, deep, orange),
	    SLICE(0.0f, 2.0f, 88.0f, 17.0f, 4.0f, 6.0f, 0.9f, deep, orange),  SLICE(0.0f, -1.0f, 93.0f, 7.0f, 4.0f, 4.0f, 1.0f, deep, deep),
	};
	const struct SlopSlice under[4] = {
	    SLICE(0.0f, -24.0f, 34.0f, 19.0f, 6.0f, 3.0f, 0.9f, deep, orange), SLICE(0.0f, -26.0f, 56.0f, 19.0f, 6.0f, 3.0f, 0.9f, deep, orange),
	    SLICE(0.0f, -24.0f, 73.0f, 18.0f, 5.0f, 3.0f, 0.9f, deep, orange), SLICE(0.0f, -22.0f, 82.0f, 9.0f, 3.0f, 3.0f, 1.0f, deep, orange)};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	s->lift = 28.0f;
	Slop_Body(s, upper, 6, 8, false, true);
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Body(s, under, 4, 8, false, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const struct SlopRgb hole = {0.24f, 0.07f, 0.03f};
		const float x = (float)side;
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->lift = 34.0f;
		Slop_Panel(s, Slop_V3(5.0f * x, 13.5f, 56.0f), Slop_V3(10.0f * x, 11.8f, 55.0f), Slop_V3(5.0f * x, 10.4f, 63.0f), Slop_V3(9.0f * x, 9.4f, 62.0f), up,
		           hole, hole);
	}
	// The family teeth.
	struct SlopCorner grin[2][7];
	for (s32 i = 0; i < 7; i++)
	{
		const float t = (float)i / 6.0f * 2.0f - 1.0f, turn = t * 1.5707963f;
		const float x = -sinf(turn) * 18.5f, z = 40.0f + 40.0f * powf(SLOP_MAX(cosf(turn), 0.0f), 0.55f);
		const struct SlopRgb white = {1.42f, 1.38f, 1.30f};
		grin[0][i] = Slop_Corner(Slop_V3(-x, 0.0f, z), white, (float)i / 6.0f, 0.02f);
		grin[1][i] = Slop_Corner(Slop_V3(-x * 0.97f, -23.0f, z * 0.985f), white, (float)i / 6.0f, 0.98f);
	}
	Slop_Brush(s, SLOP_TEX_TEETH, 0.0f);
	s->plain = true;
	for (s32 i = 0; i < 6; i++)
	{
		Slop_Four(s, &grin[0][i], &grin[0][i + 1], &grin[1][i], &grin[1][i + 1], Slop_Sub(grin[0][i].p, Slop_V3(0.0f, 0.0f, 30.0f)), false);
	}
	Slop_Eye(s, Slop_Joint(s->pose, 16.5f, 27.0f, 25.0f, 10.0f, 8.0f, 0.0f), 18.5f, sleepy, 0.46f, 0.30f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -16.5f, 27.0f, 25.0f, -10.0f, 8.0f, 0.0f), 18.5f, sleepy, 0.46f, 0.30f, true, false, lid, rim);
}

internal void Slop_GoslingHead(struct SlopSculpt *s)
{
	Slop_GoslingFace(s, 0.42f);
}

// Derek's children take after him.
internal void Slop_ShapeGosling(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_WALK_FRAMES * 6.2831853f;
	const struct SlopRgb olive = {1.00f, 0.78f, 0.34f}, yellow = {1.72f, 1.34f, 0.50f}, cream = {1.80f, 1.60f, 1.00f};
	const struct SlopRgb orange = {1.34f, 0.62f, 0.14f}, deep = {0.84f, 0.30f, 0.09f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f}, ahead = {0.0f, 0.0f, 1.0f};
	Slop_Shade(s, 74.0f, 80.0f);

	// Webbed feet, too big for it.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float step = sinf(a) * (float)side, lift = 17.0f * SLOP_MAX(step, 0.0f), reach = 22.0f * cosf(a) * (float)side;
		const float x = 21.0f * (float)side;
		const struct SlopRib leg[4] = {{x * 0.9f, 60.0f, 2.0f, 15.0f, 18.0f},
		                               {x, 44.0f, 0.0f, 10.0f, 11.0f},
		                               {x * 1.05f, 32.0f + lift * 0.6f, 5.0f + reach * 0.4f, 5.5f, 5.5f},
		                               {x * 1.1f, 9.0f + lift, reach - 2.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, leg, 4, 6, ahead, yellow, orange, false, false);
		const struct SlopPose body = s->pose;
		s->pose = Slop_Joint(s->pose, x * 1.1f, 2.0f + lift, reach - 2.0f, 12.0f * (float)side, -24.0f * SLOP_MAX(step, 0.0f), 0.0f);
		// Heel, and three toes with the web hanging between them.
		local_persist const float web[8][3] = {{-7.0f, 3.0f, -13.0f}, {-13.0f, 3.0f, 4.0f}, {-25.0f, 4.0f, 31.0f}, {-11.0f, 1.0f, 24.0f},
		                                       {0.0f, 4.0f, 42.0f},   {11.0f, 1.0f, 24.0f}, {25.0f, 4.0f, 31.0f},  {13.0f, 3.0f, 4.0f}};
		const struct SlopCorner top = Slop_Corner(Slop_V3(0.0f, 14.0f, -1.0f), orange, 0.0f, 0.0f),
		                        sole = Slop_Corner(Slop_V3(0.0f, -1.0f, 4.0f), deep, 0.0f, 0.0f);
		Slop_Brush(s, SLOP_FLAT, 0.7f);
		for (s32 k = 0; k < 8; k++)
		{
			const float *p = web[k], *q = web[(k + 1) & 7];
			const struct SlopCorner b = Slop_Corner(Slop_V3(p[0], p[1], p[2]), (k & 1) ? deep : orange, 0.0f, 0.0f),
			                        c = Slop_Corner(Slop_V3(q[0], q[1], q[2]), (k & 1) ? orange : deep, 0.0f, 0.0f);
			Slop_Three(s, &top, &b, &c, up);
			Slop_Three(s, &sole, &b, &c, Slop_V3(0.0f, -1.0f, 0.0f));
		}
		s->pose = body;
	}

	// Tail, belly and neck are one long curve.
	const float roll = -10.0f * sinf(a), sway = 7.0f * sinf(a);
	s->pose = Slop_Joint(s->pose, 0.0f, 5.0f * fabsf(cosf(a)), 0.0f, 5.0f * cosf(a), 0.0f, roll);
	const struct SlopSlice body[9] = {
	    SLICE(-sway, 116.0f, -98.0f, 2.0f, 2.0f, 2.0f, 1.0f, olive, olive),
	    SLICE(-sway * 0.6f, 100.0f, -80.0f, 17.0f, 9.0f, 7.0f, 1.0f, yellow, olive),
	    SLICE(-sway * 0.3f, 84.0f, -54.0f, 36.0f, 27.0f, 19.0f, 1.0f, yellow, olive),
	    SLICE(0.0f, 74.0f, -22.0f, 50.0f, 40.0f, 31.0f, 0.95f, cream, olive),
	    SLICE(0.0f, 74.0f, 12.0f, 49.0f, 43.0f, 33.0f, 0.95f, cream, olive),
	    SLICE(sway * 0.2f, 88.0f, 38.0f, 35.0f, 33.0f, 27.0f, 1.0f, cream, olive),
	    SLICE(sway * 0.5f, 112.0f, 46.0f, 21.0f, 19.0f, 19.0f, 1.0f, yellow, olive),
	    SLICE(sway * 0.8f, 134.0f, 40.0f, 18.0f, 17.0f, 17.0f, 1.0f, yellow, olive),
	    SLICE(sway, 156.0f, 34.0f, 20.0f, 18.0f, 20.0f, 1.0f, yellow, olive),
	};
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
	Slop_Body(s, body, 9, 10, false, false);

	// Stubs of wings, held out for balance.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side, flap = 13.0f * sinf(a * 2.0f + 0.6f);
		const struct SlopRib arm[4] = {{38.0f * x, 92.0f, 20.0f, 9.0f, 15.0f},
		                               {56.0f * x, 88.0f + flap * 0.3f, 4.0f, 9.0f, 21.0f},
		                               {70.0f * x, 84.0f + flap * 0.7f, -18.0f, 7.0f, 19.0f},
		                               {77.0f * x, 82.0f + flap, -34.0f, 3.0f, 10.0f}};
		Slop_Brush(s, SLOP_TEX_FLUFF, 0.25f);
		Slop_Limb(s, arm, 4, 6, up, yellow, olive, true, true);
		for (s32 k = 0; k < 3; k++)
		{
			const float drop = ((float)k - 1.0f) * 13.0f;
			Slop_Brush(s, SLOP_FLAT, 0.5f);
			Slop_Blade(s, Slop_V3(72.0f * x, 84.0f + flap * 0.8f - drop, -22.0f), Slop_V3(80.0f * x, 82.0f + flap - drop * 1.3f, -40.0f),
			           Slop_V3((88.0f - 3.0f * (float)k) * x, 86.0f + flap * 1.2f - drop * 1.7f, -58.0f + 5.0f * (float)k), Slop_V3(0.0f, 6.5f, 0.0f), 3.0f,
			           olive, Slop_Scale(olive, 0.6f));
		}
	}

	// The head stays level while the rest of it waddles.
	s->pose = Slop_Joint(s->pose, sway, 158.0f, 34.0f, -4.0f * cosf(a), 3.0f * cosf(a * 2.0f), -roll * 0.75f);
	Slop_GoslingHead(s);
}

// A bin that has been fed for years. From shut, with only his eyes looking out
// from under the lid, to wide open.
internal void Slop_ShapeBin(struct SlopSculpt *s, s32 frame)
{
	const float open = (float)frame / (SLOP_BIN_FRAMES - 1);
	const struct SlopRgb tin = {0.86f, 1.12f, 0.92f}, dull = {0.50f, 0.72f, 0.66f}, rust = {0.86f, 0.46f, 0.26f}, dark = {0.12f, 0.06f, 0.10f},
	                     gum = {1.10f, 0.40f, 0.44f};
	const struct SlopRgb lid = {0.44f, 0.60f, 0.52f}, rim = {0.24f, 0.30f, 0.28f}, glove = {1.24f, 1.20f, 1.12f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	struct SlopSkin skin;
	Slop_Shade(s, 150.0f, 150.0f);

	// Somebody's shoes.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = 38.0f * (float)side;
		const struct SlopRgb brown = {0.62f, 0.32f, 0.20f}, sole = {0.22f, 0.14f, 0.14f};
		const struct SlopSlice shoe[4] = {
		    SLICE(x, 15.0f, 48.0f, 21.0f, 14.0f, 18.0f, 0.8f, sole, brown), SLICE(x * 1.14f, 14.0f, 108.0f, 26.0f, 13.0f, 18.0f, 0.8f, sole, brown),
		    SLICE(x * 1.20f, 13.0f, 126.0f, 20.0f, 12.0f, 11.0f, 0.8f, sole, brown), SLICE(x * 1.21f, 10.0f, 133.0f, 9.0f, 8.0f, 4.0f, 1.0f, sole, brown)};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Body(s, shoe, 4, 7, false, true);
	}

	// Dented, pot-bellied and leaning.
	const struct SlopSlice foot[3] = {SLICE(0.0f, 8.0f, 0.0f, 84.0f, 84.0f, 82.0f, 1.0f, rust, rust),
	                                  SLICE(0.0f, 26.0f, 0.0f, 92.0f, 92.0f, 90.0f, 1.0f, rust, dull),
	                                  SLICE(0.0f, 31.0f, 0.0f, 70.0f, 72.0f, 68.0f, 1.0f, dull, dull)};
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	Slop_Body(s, foot, 3, 12, false, false);
	const struct SlopSlice barrel[9] = {
	    SLICE(0.0f, 24.0f, 0.0f, 84.0f, 86.0f, 82.0f, 1.0f, dull, dull),     SLICE(4.0f, 58.0f, 4.0f, 97.0f, 104.0f, 88.0f, 1.0f, tin, dull),
	    SLICE(8.0f, 90.0f, 5.0f, 101.0f, 110.0f, 90.0f, 1.0f, tin, dull),    SLICE(7.0f, 114.0f, 3.0f, 95.0f, 101.0f, 89.0f, 1.0f, tin, dull),
	    SLICE(6.0f, 117.0f, 2.0f, 105.0f, 111.0f, 99.0f, 1.0f, rust, rust),  SLICE(4.0f, 129.0f, 1.0f, 104.0f, 108.0f, 99.0f, 1.0f, rust, rust),
	    SLICE(3.0f, 132.0f, 0.0f, 93.0f, 96.0f, 89.0f, 1.0f, tin, dull),     SLICE(-4.0f, 154.0f, -2.0f, 97.0f, 96.0f, 94.0f, 1.0f, tin, dull),
	    SLICE(-4.0f, 184.0f, 0.0f, 102.0f, 100.0f, 98.0f, 1.0f, dull, dull),
	};
	struct SlopSkin smooth;
	Slop_Stretch(&skin, barrel, 9, 12, 6, 0.10f, 1.0f, 1.0f);
	Slop_Stretch(&smooth, barrel, 9, 12, 0, 0.0f, 1.0f, 1.0f);
	// No flutes under the band.
	for (s32 i = 0; i <= 12; i++)
	{
		skin.k[3][i].p = smooth.k[3][i].p;
		skin.k[6][i].p = smooth.k[6][i].p;
	}
	Slop_Brush(s, SLOP_TEX_TIN, 0.35f);
	Slop_Cover(s, &skin, 0, 3, 0, 12);
	Slop_Cover(s, &skin, 6, 8, 0, 12);
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Cover(s, &smooth, 3, 6, 0, 12);

	// The rim is his lower lip; it hangs in the middle.
	struct SlopRib lip[13], ridge[7];
	for (s32 i = 0; i < 13; i++)
	{
		const float turn = ((float)i / 12.0f - 0.5f) * 6.2831853f, ahead = SLOP_MAX(cosf(turn), 0.0f);
		const struct SlopRib r = {-4.0f + sinf(turn) * 102.0f, 190.0f - 20.0f * ahead * ahead + 5.0f * sinf(turn * 3.0f), cosf(turn) * (101.0f + 8.0f * ahead),
		                          9.0f + 5.0f * ahead, 9.0f + 6.0f * ahead};
		lip[i] = r;
	}
	const struct SlopV3 well = {-4.0f, 164.0f, 0.0f};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	for (s32 i = 0; i < 12; i++)
	{
		const struct SlopCorner m = Slop_Corner(well, dark, 0.0f, 0.0f),
		                        p = Slop_Corner(Slop_V3(lip[i].x, lip[i].y, lip[i].z), Slop_Scale(gum, 0.55f), 0.0f, 0.0f),
		                        q = Slop_Corner(Slop_V3(lip[i + 1].x, lip[i + 1].y, lip[i + 1].z), Slop_Scale(gum, 0.55f), 0.0f, 0.0f);
		Slop_Three(s, &m, &p, &q, up);
	}
	for (s32 i = 0; i < 7; i++)
	{
		ridge[i] = lip[3 + i];
		ridge[i].x = -4.0f + (ridge[i].x + 4.0f) * 0.90f;
		ridge[i].z *= 0.90f;
		ridge[i].y += 6.0f;
		ridge[i].across = ridge[i].up = 8.0f;
	}
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	Slop_Limb(s, ridge, 7, 4, up, gum, gum, false, false);
	local_persist const float jaw[7] = {-1.12f, -0.74f, -0.37f, 0.0f, 0.37f, 0.74f, 1.12f};
	for (s32 k = 0; k < 7; k++)
	{
		const float turn = jaw[k], ahead = cosf(turn);
		Slop_Tooth(s,
		           Slop_Joint(s->pose, -4.0f + sinf(turn) * 92.0f, 192.0f - 20.0f * ahead * ahead + 5.0f * sinf(turn * 3.0f), ahead * 98.0f, turn * 57.3f, 0.0f,
		                      180.0f + 9.0f * (Slop_Hash(k, 1, 701) - 0.5f)),
		           16.0f, (k == 4) ? 17.0f : 27.0f, 9.0f, (abs(k - 3) == 2) ? SLOP_TOOTH_EYE : SLOP_TOOTH_FRONT, (k == 4) ? 2 : (k & 1), true);
	}
	Slop_Brush(s, SLOP_FLAT, 0.25f);
	s->lift = 45.0f;
	Slop_Limb(s, lip, 13, 5, up, rust, rust, false, false);

	// His tongue comes out before the rest of him.
	const struct SlopRgb pink = {1.55f, 0.66f, 0.72f}, deep = {1.10f, 0.36f, 0.46f};
	local_persist const float in[6][3] = {{0.0f, 168.0f, -44.0f}, {0.0f, 176.0f, -10.0f}, {0.0f, 180.0f, 26.0f},
	                                      {0.0f, 180.0f, 52.0f},  {0.0f, 178.0f, 70.0f},  {0.0f, 176.0f, 80.0f}};
	local_persist const float out[6][3] = {{0.0f, 174.0f, -30.0f},  {0.0f, 192.0f, 40.0f},   {6.0f, 202.0f, 104.0f},
	                                       {12.0f, 172.0f, 140.0f}, {22.0f, 116.0f, 146.0f}, {34.0f, 74.0f, 164.0f}};
	local_persist const float fat[6][2] = {{28.0f, 13.0f}, {36.0f, 14.0f}, {40.0f, 14.0f}, {44.0f, 14.0f}, {43.0f, 13.0f}, {24.0f, 10.0f}};
	struct SlopSlice tongue[6];
	for (s32 i = 0; i < 6; i++)
	{
		const float f = Slop_Smooth(open);
		const struct SlopSlice r = {Slop_Lerp(in[i][0], out[i][0], f),
		                            Slop_Lerp(in[i][1], out[i][1], f),
		                            Slop_Lerp(in[i][2], out[i][2], f),
		                            fat[i][0],
		                            fat[i][1],
		                            fat[i][1],
		                            0.8f,
		                            deep,
		                            pink};
		tongue[i] = r;
	}
	Slop_Brush(s, SLOP_TEX_HIDE, 0.05f);
	Slop_Stretch(&skin, tongue, 6, 8, 0, 0.0f, 1.0f, 2.0f);
	for (s32 i = 0; i < 6; i++)
	{
		// A groove along the top.
		skin.k[i][4].p = Slop_LerpV3(skin.k[i][4].p, skin.mid[i], (i < 5) ? 0.75f : 0.3f);
		skin.k[i][4].c = deep;
	}
	Slop_Cover(s, &skin, 0, 5, 0, 8);
	Slop_Close(s, &skin, 5, 5.0f);

	// Drainpipes for arms, and his good gloves.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side, lift = open * 96.0f;
		const struct SlopRib pipe[5] = {{92.0f * x, 138.0f, 6.0f, 12.0f, 12.0f},
		                                {120.0f * x, 136.0f, 8.0f, 12.0f, 12.0f},
		                                {137.0f * x, 122.0f + lift * 0.4f, 14.0f, 13.0f, 13.0f},
		                                {140.0f * x, 98.0f + lift * 0.8f, 30.0f, 11.0f, 11.0f},
		                                {142.0f * x, 88.0f + lift, 44.0f, 11.0f, 11.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, pipe, 5, 5, Slop_V3(0.0f, 0.4f, 1.0f), dull, tin, false, false);
		const struct SlopPose wrist = Slop_Joint(s->pose, 142.0f * x, 88.0f + lift, 46.0f, 8.0f * x, -42.0f + 90.0f * open, 14.0f * x);
		const struct SlopPose body = s->pose;
		s->pose = wrist;
		const struct SlopRib cuff[3] = {{0.0f, 0.0f, -6.0f, 14.0f, 14.0f}, {0.0f, 0.0f, -1.0f, 18.0f, 18.0f}, {0.0f, 0.0f, 6.0f, 15.0f, 14.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, cuff, 3, 7, up, glove, glove, true, false);
		s->pose = body;
		Slop_Hand(s, Slop_Sized(wrist, -0.86f * x, 0.86f, 0.86f), 0.75f - 0.65f * open, SLOP_FLAT, glove, glove);
	}

	// The lid, hinged at the back.
	s->pose = Slop_Joint(s->pose, -4.0f, 204.0f, -98.0f, 0.0f, 3.0f + open * 62.0f, 0.0f);
	struct SlopRib brim[13];
	for (s32 i = 0; i < 13; i++)
	{
		const float turn = ((float)i / 12.0f - 0.5f) * 6.2831853f, ahead = SLOP_MAX(cosf(turn), 0.0f);
		const struct SlopRib r = {sinf(turn) * 110.0f, 9.0f + 13.0f * ahead * ahead, 98.0f + cosf(turn) * (108.0f + 8.0f * ahead), 10.0f, 9.0f + 4.0f * ahead};
		brim[i] = r;
	}
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	for (s32 i = 0; i < 12; i++)
	{
		const struct SlopCorner m = Slop_Corner(Slop_V3(0.0f, 30.0f, 98.0f), dark, 0.0f, 0.0f),
		                        p = Slop_Corner(Slop_V3(brim[i].x, brim[i].y, brim[i].z), Slop_Scale(gum, 0.5f), 0.0f, 0.0f),
		                        q = Slop_Corner(Slop_V3(brim[i + 1].x, brim[i + 1].y, brim[i + 1].z), Slop_Scale(gum, 0.5f), 0.0f, 0.0f);
		Slop_Three(s, &m, &p, &q, Slop_V3(0.0f, -1.0f, 0.0f));
	}
	for (s32 k = 0; k < 6; k++)
	{
		const float turn = ((float)k - 2.5f) * 0.39f, ahead = cosf(turn);
		Slop_Tooth(s,
		           Slop_Joint(s->pose, sinf(turn) * 100.0f, 9.0f + 13.0f * ahead * ahead, 98.0f + ahead * 104.0f, turn * 57.3f, 0.0f,
		                      8.0f * (Slop_Hash(k, 2, 701) - 0.5f)),
		           18.0f, 30.0f, 9.0f, ((k == 0) || (k == 5)) ? SLOP_TOOTH_EYE : SLOP_TOOTH_FRONT, (k == 2) ? 3 : (k == 4), true);
	}
	const struct SlopSlice dome[6] = {
	    SLICE(0.0f, 14.0f, 98.0f, 111.0f, 116.0f, 108.0f, 1.0f, tin, dull), SLICE(0.0f, 30.0f, 97.0f, 104.0f, 108.0f, 102.0f, 1.0f, tin, dull),
	    SLICE(-3.0f, 48.0f, 94.0f, 86.0f, 84.0f, 86.0f, 1.0f, tin, tin),    SLICE(-6.0f, 62.0f, 92.0f, 58.0f, 54.0f, 58.0f, 1.0f, tin, tin),
	    SLICE(-6.0f, 66.0f, 92.0f, 34.0f, 32.0f, 34.0f, 1.0f, dull, dull),  SLICE(-6.0f, 68.0f, 92.0f, 10.0f, 10.0f, 10.0f, 1.0f, dull, dull),
	};
	Slop_Brush(s, SLOP_TEX_TIN, 0.35f);
	Slop_Stretch(&skin, dome, 6, 12, 6, 0.06f, 1.0f, 1.0f);
	Slop_Cover(s, &skin, 0, 5, 0, 12);
	Slop_Close(s, &skin, 5, 0.0f);
	Slop_Brush(s, SLOP_FLAT, 0.25f);
	Slop_Limb(s, brim, 13, 5, up, rust, rust, false, false);
	const struct SlopRib handle[5] = {{-38.0f, 60.0f, 90.0f, 7.0f, 7.0f},
	                                  {-32.0f, 84.0f, 88.0f, 7.0f, 7.0f},
	                                  {-6.0f, 96.0f, 86.0f, 8.0f, 7.0f},
	                                  {20.0f, 84.0f, 88.0f, 7.0f, 7.0f},
	                                  {26.0f, 60.0f, 90.0f, 7.0f, 7.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Limb(s, handle, 5, 4, Slop_V3(0.0f, 0.0f, 1.0f), rust, rust, false, false);
	// Last week's lunch.
	const struct SlopRgb peel = {1.90f, 1.60f, 0.40f}, bruise = {1.10f, 0.72f, 0.20f};
	for (s32 k = 0; k < 4; k++)
	{
		const float turn = (float)k * 1.5707963f + 0.5f;
		const struct SlopV3 way = {sinf(turn), 0.0f, cosf(turn)}, side = {cosf(turn) * 14.0f, 0.0f, -sinf(turn) * 14.0f}, root = {62.0f, 74.0f, 70.0f};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Blade(s, root, Slop_Add(root, Slop_Add(Slop_Mul(way, 28.0f), Slop_V3(0.0f, 4.0f, 0.0f))),
		           Slop_Add(root, Slop_Add(Slop_Mul(way, 52.0f), Slop_V3(0.0f, -22.0f, 0.0f))), side, 4.0f, peel, bruise);
	}
	// He looks out from under the brim, one eye wider than the other.
	Slop_Eye(s, Slop_Joint(s->pose, 38.0f, 58.0f, 158.0f, 8.0f, -4.0f - 50.0f * open, 0.0f), 35.0f, 0.46f - 0.22f * open, 0.36f, 0.0f, false, true, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -38.0f, 54.0f, 160.0f, -8.0f, -4.0f - 50.0f * open, 0.0f), 29.0f, 0.36f - 0.22f * open, 0.36f, 0.0f, true, true, lid, rim);
}

// The keeper of the swill.
internal void Slop_ShapeGorp(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_WALK_FRAMES * 6.2831853f;
	const struct SlopRgb belly = {1.36f, 1.46f, 0.78f}, hide = {0.72f, 1.04f, 0.46f}, back = {0.44f, 0.66f, 0.36f}, nose = {1.46f, 0.90f, 0.60f};
	const struct SlopRgb boot = {1.06f, 0.66f, 0.10f}, sole = {0.30f, 0.20f, 0.14f}, white = {1.0f, 1.0f, 1.0f}, steel = {0.98f, 1.02f, 1.16f},
	                     dull = {0.50f, 0.52f, 0.64f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f}, ahead = {0.0f, 0.0f, 1.0f};
	struct SlopSkin skin;
	Slop_Shade(s, 190.0f, 170.0f);

	// Rubber boots, on short legs that have a lot to carry.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float lift = 24.0f * SLOP_MAX(sinf(a) * (float)side, 0.0f), x = 70.0f * (float)side;
		const struct SlopPose body = s->pose;
		s->pose = Slop_Joint(s->pose, x, lift, 0.0f, 14.0f * (float)side, -10.0f * SLOP_MAX(sinf(a) * (float)side, 0.0f), 0.0f);
		const struct SlopSlice foot[6] = {
		    SLICE(0.0f, 24.0f, -30.0f, 34.0f, 24.0f, 28.0f, 0.75f, sole, boot), SLICE(0.0f, 26.0f, 6.0f, 36.0f, 26.0f, 34.0f, 0.75f, sole, boot),
		    SLICE(0.0f, 24.0f, 38.0f, 42.0f, 24.0f, 24.0f, 0.75f, sole, boot),  SLICE(0.0f, 24.0f, 68.0f, 46.0f, 24.0f, 25.0f, 0.75f, sole, boot),
		    SLICE(0.0f, 21.0f, 92.0f, 36.0f, 21.0f, 17.0f, 0.75f, sole, boot),  SLICE(0.0f, 16.0f, 102.0f, 16.0f, 12.0f, 8.0f, 0.9f, sole, boot),
		};
		Slop_Brush(s, SLOP_FLAT, 0.25f);
		Slop_Body(s, foot, 6, 7, true, true);
		const struct SlopSlice shaft[4] = {
		    SLICE(0.0f, 34.0f, -4.0f, 32.0f, 32.0f, 30.0f, 0.9f, boot, boot), SLICE(0.0f, 90.0f, -4.0f, 40.0f, 40.0f, 37.0f, 0.9f, boot, boot),
		    SLICE(0.0f, 98.0f, -4.0f, 50.0f, 50.0f, 45.0f, 0.9f, boot, sole), SLICE(0.0f, 112.0f, -4.0f, 47.0f, 47.0f, 42.0f, 0.9f, boot, sole)};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Body(s, shaft, 4, 8, false, false);
		s->pose = body;
	}

	// He is mostly belly. It swings after him.
	const float sway = 10.0f * sinf(a + 0.8f);
	s->pose = Slop_Joint(s->pose, 0.0f, 8.0f * fabsf(cosf(a)), 0.0f, 0.0f, 0.0f, -6.0f * sinf(a));
	const struct SlopSlice body[8] = {
	    SLICE(0.0f, 84.0f, -4.0f, 48.0f, 40.0f, 44.0f, 0.9f, hide, back),
	    SLICE(sway * 0.8f, 98.0f, 4.0f, 104.0f, 100.0f, 80.0f, 0.9f, belly, back),
	    SLICE(sway, 134.0f, 14.0f, 146.0f, 146.0f, 104.0f, 0.9f, belly, back),
	    SLICE(sway * 0.8f, 178.0f, 14.0f, 154.0f, 152.0f, 114.0f, 0.9f, belly, back),
	    SLICE(sway * 0.4f, 224.0f, 4.0f, 140.0f, 118.0f, 118.0f, 0.9f, belly, back),
	    SLICE(0.0f, 264.0f, -14.0f, 122.0f, 84.0f, 112.0f, 0.9f, belly, back),
	    SLICE(0.0f, 300.0f, -28.0f, 112.0f, 62.0f, 100.0f, 0.9f, hide, back),
	    SLICE(0.0f, 340.0f, -22.0f, 66.0f, 44.0f, 74.0f, 0.9f, hide, back),
	};
	Slop_Brush(s, SLOP_TEX_HIDE, 0.15f);
	Slop_Stretch(&skin, body, 8, 12, 0, 0.0f, 2.0f, 4.0f);
	Slop_Cover(s, &skin, 0, 7, 0, 12);

	// The apron follows him round the front, and then hangs.
	struct SlopCorner cloth[6][7];
	for (s32 r = 0; r < 6; r++)
	{
		for (s32 i = 0; i < 7; i++)
		{
			struct SlopCorner *o = &cloth[r][i];
			const s32 side = i - 3;
			const struct SlopCorner *b = &skin.k[SLOP_MAX(6 - r, 2)][Slop_Mod(side, 12)];
			const struct SlopV3 mid = skin.mid[SLOP_MAX(6 - r, 2)];
			const float tight = (r == 0) ? 0.70f : 1.0f; // a bib at the top
			struct SlopV3 p = Slop_Add(mid, Slop_Mul(Slop_Sub(b->p, mid), 1.055f));
			p.x = mid.x + (p.x - mid.x) * tight;
			if (r == 5)
			{
				p.y -= 74.0f + 8.0f * (float)(i & 1);
				p.z += 6.0f + 10.0f * (float)(i & 1) + 8.0f * cosf(a * 2.0f);
			}
			*o = Slop_Corner(p, white, (float)i / 6.0f, (float)r / 5.0f);
		}
	}
	Slop_Brush(s, SLOP_TEX_APRON, 0.2f);
	for (s32 r = 0; r < 5; r++)
	{
		for (s32 i = 0; i < 6; i++)
		{
			const struct SlopV3 out = Slop_Sub(cloth[r][i].p, Slop_V3(0.0f, cloth[r][i].p.y, -60.0f));
			Slop_Four(s, &cloth[r][i], &cloth[r][i + 1], &cloth[r + 1][i], &cloth[r + 1][i + 1], out, i >= 3);
			if (r == 4)
			{
				// The skirt has a back to it.
				Slop_Four(s, &cloth[r][i], &cloth[r][i + 1], &cloth[r + 1][i], &cloth[r + 1][i + 1], Slop_Mul(out, -1.0f), i >= 3);
			}
		}
	}
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib strap[3] = {
		    {36.0f * x, 316.0f, 34.0f, 9.0f, 4.0f}, {56.0f * x, 346.0f, -14.0f, 9.0f, 4.0f}, {30.0f * x, 332.0f, -98.0f, 9.0f, 4.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, strap, 3, 4, up, Slop_Rgb(1.10f, 1.02f, 0.92f), Slop_Rgb(0.90f, 0.82f, 0.74f), false, false);
	}

	// Arms of somebody who has stirred all his life. One stirs, one scratches.
	const struct SlopV3 grip = {176.0f, 206.0f + 26.0f * sinf(a), 118.0f + 34.0f * cosf(a)};
	const struct SlopV3 itch = {-138.0f + sway, 188.0f + 9.0f * sinf(a * 2.0f), 122.0f};
	for (s32 k = 0; k < 2; k++)
	{
		const float x = (k == 0) ? 1.0f : -1.0f;
		const struct SlopV3 hand = (k == 0) ? grip : itch;
		const struct SlopV3 elbow = {(k == 0) ? 206.0f : -226.0f, (k == 0) ? 214.0f : 206.0f, (k == 0) ? 0.0f : 8.0f};
		const struct SlopRib arm[7] = {
		    {70.0f * x, 284.0f, -30.0f, 30.0f, 34.0f},
		    {132.0f * x, 284.0f, -24.0f, 43.0f, 45.0f},
		    {Slop_Lerp(134.0f * x, elbow.x, 0.6f), Slop_Lerp(290.0f, elbow.y, 0.55f), -10.0f, 36.0f, 36.0f},
		    {elbow.x, elbow.y, elbow.z, 29.0f, 29.0f},
		    {Slop_Lerp(elbow.x, hand.x, 0.42f), Slop_Lerp(elbow.y, hand.y, 0.42f), Slop_Lerp(elbow.z, hand.z, 0.42f), 43.0f, 41.0f},
		    {Slop_Lerp(elbow.x, hand.x, 0.84f), Slop_Lerp(elbow.y, hand.y, 0.84f), Slop_Lerp(elbow.z, hand.z, 0.84f), 24.0f, 22.0f},
		    {hand.x, hand.y, hand.z, 21.0f, 18.0f},
		};
		Slop_Brush(s, SLOP_TEX_HIDE, 0.15f);
		Slop_Limb(s, arm, 7, 7, up, hide, belly, false, false);
	}
	const struct SlopPose stir = Slop_Joint(s->pose, grip.x, grip.y, grip.z, -8.0f, -6.0f, 78.0f);
	Slop_Hand(s, Slop_Sized(stir, -1.35f, 1.35f, 1.35f), 0.92f, SLOP_TEX_HIDE, belly, belly);
	Slop_Hand(s, Slop_Sized(Slop_Joint(s->pose, itch.x, itch.y, itch.z, 68.0f, 4.0f, 70.0f), 1.30f, 1.30f, 1.30f), 0.30f, SLOP_TEX_HIDE, belly, belly);
	// The ladle, as long as he is wide.
	const struct SlopV3 end = {grip.x + 4.0f, grip.y + 128.0f, grip.z - 26.0f}, bowl = {grip.x - 16.0f + 10.0f * sinf(a), grip.y - 128.0f, grip.z + 92.0f};
	const struct SlopRib rod[6] = {{end.x - 4.0f, end.y - 14.0f, end.z - 24.0f, 6.0f, 6.0f},
	                               {end.x, end.y + 6.0f, end.z - 16.0f, 7.0f, 7.0f},
	                               {end.x, end.y, end.z, 7.0f, 7.0f},
	                               {grip.x - 2.0f, grip.y, grip.z + 38.0f, 7.0f, 7.0f},
	                               {bowl.x, bowl.y + 40.0f, bowl.z - 34.0f, 8.0f, 8.0f},
	                               {bowl.x, bowl.y + 10.0f, bowl.z - 40.0f, 9.0f, 8.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, rod, 6, 4, ahead, dull, steel, true, false);
	const struct SlopSlice cup[4] = {SLICE(bowl.x, bowl.y - 36.0f, bowl.z, 12.0f, 12.0f, 12.0f, 1.0f, dull, dull),
	                                 SLICE(bowl.x, bowl.y - 28.0f, bowl.z, 34.0f, 34.0f, 34.0f, 1.0f, dull, dull),
	                                 SLICE(bowl.x, bowl.y - 6.0f, bowl.z, 48.0f, 48.0f, 48.0f, 1.0f, steel, dull),
	                                 SLICE(bowl.x, bowl.y + 18.0f, bowl.z, 54.0f, 54.0f, 54.0f, 1.0f, steel, steel)};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Body(s, cup, 4, 8, true, false);
	const struct SlopRgb green = {0.62f, 1.20f, 0.22f}, light = {1.10f, 1.60f, 0.50f}, deep = {0.14f, 0.52f, 0.22f};
	const struct SlopSlice blob[4] = {SLICE(bowl.x, bowl.y + 10.0f, bowl.z, 50.0f, 50.0f, 50.0f, 1.0f, deep, deep),
	                                  SLICE(bowl.x + 4.0f, bowl.y + 26.0f, bowl.z, 40.0f, 42.0f, 38.0f, 1.0f, green, green),
	                                  SLICE(bowl.x + 8.0f, bowl.y + 38.0f, bowl.z - 4.0f, 22.0f, 20.0f, 24.0f, 1.0f, light, green),
	                                  SLICE(bowl.x + 10.0f, bowl.y + 43.0f, bowl.z - 6.0f, 7.0f, 7.0f, 7.0f, 1.0f, light, light)};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	Slop_Body(s, blob, 4, 8, false, true);
	const float drop = 26.0f + 14.0f * sinf(a);
	const struct SlopRib drip[4] = {{bowl.x + 44.0f, bowl.y + 20.0f, bowl.z + 20.0f, 11.0f, 9.0f},
	                                {bowl.x + 52.0f, bowl.y + 4.0f, bowl.z + 24.0f, 10.0f, 8.0f},
	                                {bowl.x + 53.0f, bowl.y - drop, bowl.z + 25.0f, 5.0f, 5.0f},
	                                {bowl.x + 53.0f, bowl.y - drop - 18.0f, bowl.z + 25.0f, 9.0f, 9.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	Slop_Limb(s, drip, 4, 4, ahead, green, light, false, true);

	// A jaw like a drawer, hardly any forehead, and no neck at all.
	s->pose = Slop_Joint(s->pose, 0.0f, 338.0f, 38.0f, 9.0f * sinf(a), -2.0f, 7.0f * sinf(a + 0.6f));
	const struct SlopSlice head[8] = {
	    SLICE(0.0f, -46.0f, 14.0f, 40.0f, 34.0f, 26.0f, 0.85f, belly, back), SLICE(0.0f, -34.0f, 18.0f, 78.0f, 62.0f, 44.0f, 0.82f, belly, back),
	    SLICE(0.0f, -8.0f, 18.0f, 92.0f, 72.0f, 54.0f, 0.82f, belly, back),  SLICE(0.0f, 18.0f, 12.0f, 84.0f, 62.0f, 58.0f, 0.85f, hide, back),
	    SLICE(0.0f, 42.0f, 4.0f, 66.0f, 50.0f, 56.0f, 0.9f, hide, back),     SLICE(0.0f, 66.0f, -2.0f, 62.0f, 50.0f, 54.0f, 0.9f, hide, back),
	    SLICE(0.0f, 86.0f, -8.0f, 54.0f, 40.0f, 48.0f, 0.9f, hide, back),    SLICE(0.0f, 100.0f, -10.0f, 38.0f, 26.0f, 34.0f, 1.0f, hide, back),
	};
	Slop_Brush(s, SLOP_TEX_HIDE, 0.15f);
	Slop_Body(s, head, 8, 10, false, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		// Ears like two dried mushrooms.
		const float x = (float)side;
		const struct SlopRib ear[4] = {{58.0f * x, 44.0f, -4.0f, 8.0f, 13.0f},
		                               {82.0f * x, 52.0f, -10.0f, 9.0f, 22.0f},
		                               {104.0f * x, 60.0f, -20.0f, 7.0f, 20.0f},
		                               {116.0f * x, 60.0f, -28.0f, 3.0f, 8.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, ear, 4, 5, up, hide, nose, false, true);
	}
	const struct SlopMouth mouth = {64.0f, 27.0f, 33.0f, 9.0f, 5, 6, 15.0f, 17.0f, 8.0f, Slop_Rgb(0.62f, 0.62f, 0.34f)};
	Slop_Mouth(s, Slop_Joint(s->pose, 0.0f, -2.0f, 90.0f, 0.0f, 2.0f, 0.0f), &mouth);
	// Two that do not fit inside.
	s->above = 32.0f;
	Slop_Tooth(s, Slop_Joint(s->pose, 50.0f, -14.0f, 96.0f, 24.0f, 0.0f, 172.0f), 12.0f, 42.0f, 10.0f, SLOP_TOOTH_EYE, 1, true);
	Slop_Tooth(s, Slop_Joint(s->pose, -50.0f, -14.0f, 96.0f, -24.0f, 0.0f, 188.0f), 12.0f, 36.0f, 10.0f, SLOP_TOOTH_EYE, 2, true);
	s->above = 0.0f;
	const struct SlopRib bulb[5] = {{0.0f, 70.0f, 40.0f, 15.0f, 10.0f},
	                                {0.0f, 58.0f, 58.0f, 17.0f, 15.0f},
	                                {3.0f, 42.0f, 82.0f, 25.0f, 21.0f},
	                                {7.0f, 24.0f, 96.0f, 26.0f, 19.0f},
	                                {9.0f, 11.0f, 98.0f, 14.0f, 9.0f}};
	Slop_Brush(s, SLOP_TEX_HIDE, 0.05f);
	Slop_Limb(s, bulb, 5, 7, Slop_V3(0.0f, 0.5f, 1.0f), hide, nose, false, true);
	Slop_Eye(s, Slop_Joint(s->pose, 31.0f, 67.0f, 42.0f, 9.0f, 0.0f, 0.0f), 26.0f, 0.50f, 0.34f, 0.40f, false, false, hide, back);
	Slop_Eye(s, Slop_Joint(s->pose, -30.0f, 70.0f, 42.0f, -9.0f, 0.0f, 0.0f), 21.0f, 0.30f, 0.34f, 0.34f, true, false, hide, back);
	// One eyebrow is enough for both.
	const struct SlopRib brow[5] = {{62.0f, 86.0f, 40.0f, 7.0f, 6.0f},
	                                {36.0f, 92.0f, 60.0f, 10.0f, 9.0f},
	                                {2.0f, 79.0f, 62.0f, 10.0f, 9.0f},
	                                {-32.0f, 95.0f, 57.0f, 10.0f, 9.0f},
	                                {-58.0f, 93.0f, 38.0f, 7.0f, 6.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.5f);
	s->lift = 45.0f;
	Slop_Limb(s, brow, 5, 4, up, Slop_Rgb(0.26f, 0.20f, 0.14f), Slop_Rgb(0.26f, 0.20f, 0.14f), true, true);
	// The hat he was given, for thirty years without a complaint that could be proved.
	s->pose = Slop_Joint(s->pose, 0.0f, 92.0f, -10.0f, 0.0f, -8.0f, -7.0f - 5.0f * sinf(a - 0.5f));
	const struct SlopRgb linen = {1.16f, 1.12f, 1.06f}, dusk = {0.92f, 0.86f, 0.88f};
	const struct SlopSlice hoop[3] = {SLICE(0.0f, -2.0f, 0.0f, 56.0f, 50.0f, 52.0f, 1.0f, linen, dusk),
	                                  SLICE(0.0f, 30.0f, -2.0f, 57.0f, 51.0f, 53.0f, 1.0f, linen, dusk),
	                                  SLICE(0.0f, 36.0f, -2.0f, 50.0f, 44.0f, 46.0f, 1.0f, dusk, dusk)};
	Slop_Brush(s, SLOP_FLAT, 0.25f);
	Slop_Body(s, hoop, 3, 12, false, false);
	const struct SlopSlice puff[6] = {
	    SLICE(0.0f, 32.0f, -2.0f, 48.0f, 42.0f, 44.0f, 1.0f, dusk, dusk),     SLICE(4.0f, 46.0f, -4.0f, 84.0f, 72.0f, 76.0f, 1.0f, dusk, dusk),
	    SLICE(10.0f, 66.0f, -8.0f, 98.0f, 84.0f, 90.0f, 1.0f, linen, dusk),   SLICE(18.0f, 86.0f, -12.0f, 84.0f, 70.0f, 78.0f, 1.0f, linen, linen),
	    SLICE(24.0f, 98.0f, -16.0f, 54.0f, 44.0f, 50.0f, 1.0f, linen, linen), SLICE(27.0f, 103.0f, -18.0f, 16.0f, 14.0f, 15.0f, 1.0f, dusk, dusk),
	};
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	Slop_Stretch(&skin, puff, 6, 12, 6, 0.10f, 1.0f, 1.0f);
	Slop_Cover(s, &skin, 0, 5, 0, 12);
	Slop_Close(s, &skin, 5, 0.0f);
}

// Cast in one go: the picture once from bottom to top, without its rows of rivets.
internal void Slop_CastBody(struct SlopSculpt *s, const struct SlopSlice *slice, s32 rows, s32 sides, b32 first, b32 last)
{
	struct SlopSkin k;
	Slop_Stretch(&k, slice, rows, sides, 0, 0.0f, 1.0f, 1.0f);
	for (s32 r = 0; r < rows; r++)
	{
		for (s32 i = 0; i <= sides; i++)
		{
			k.k[r][i].v = 0.19f + 0.62f * k.k[r][i].v;
		}
	}
	Slop_Cover(s, &k, 0, rows - 1, 0, sides);
	if (first)
	{
		Slop_Close(s, &k, 0, 0.0f);
	}
	if (last)
	{
		Slop_Close(s, &k, rows - 1, 0.0f);
	}
}

// The press. From fingers curled up to stretched out flat.
internal void Slop_ShapeKlonk(struct SlopSculpt *s, s32 frame)
{
	const float flat = (float)frame / (SLOP_HAND_FRAMES - 1), curl = 1.0f - flat;
	const struct SlopRgb brass = {1.72f, 1.22f, 0.52f}, dark = {0.96f, 0.54f, 0.30f}, steel = {1.16f, 1.26f, 1.44f}, shade = {0.62f, 0.66f, 0.86f};
	const struct SlopRgb rubber = {0.92f, 0.20f, 0.13f}, rim = {0.44f, 0.24f, 0.12f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f}, ahead = {0.0f, 0.0f, 1.0f};

	// Six of them. He is very proud.
	for (s32 k = 0; k < 6; k++)
	{
		local_persist const float place[6] = {-1.42f, -0.60f, -0.21f, 0.21f, 0.60f, 1.42f};
		const b32 thumb = (k == 0) || (k == 5);
		const float a = place[k], size = thumb ? 0.86f : ((fabsf(a) < 0.3f) ? 1.08f : 1.0f);
		const struct SlopV3 way = {sinf(a), 0.0f, cosf(a)};
		const float first = -0.42f * curl + 0.16f, second = first + 1.55f * curl + 0.12f; // down from level
		const struct SlopV3 one = {way.x * cosf(first), -sinf(first), way.z * cosf(first)}, two = {way.x * cosf(second), -sinf(second), way.z * cosf(second)};
		const struct SlopV3 root = thumb ? Slop_V3(way.x * 104.0f, 66.0f, 8.0f) : Slop_V3(way.x * 146.0f, 66.0f, 92.0f - 26.0f * fabsf(a));
		const struct SlopV3 knee = Slop_Add(root, Slop_Mul(one, 88.0f * size)), tip = Slop_Add(knee, Slop_Mul(two, 78.0f * size));
		const struct SlopV3 lean = Slop_Unit(Slop_Add(up, Slop_Mul(way, curl * 0.9f)));
		struct SlopRib bone[4], end[6];
		local_persist const float fat[4] = {33.0f, 24.0f, 30.0f, 29.0f}, pad[6] = {28.0f, 31.0f, 23.0f, 27.0f, 32.0f, 18.0f},
		                          at[6] = {-0.08f, 0.04f, 0.30f, 0.56f, 0.82f, 1.02f};
		for (s32 i = 0; i < 4; i++)
		{
			const float f = (float)i / 3.0f * 1.06f - 0.04f;
			const struct SlopRib r = {root.x + (knee.x - root.x) * f, root.y + (knee.y - root.y) * f, root.z + (knee.z - root.z) * f, fat[i] * size,
			                          fat[i] * size};
			bone[i] = r;
		}
		for (s32 i = 0; i < 6; i++)
		{
			const struct SlopRib r = {knee.x + (tip.x - knee.x) * at[i], knee.y + (tip.y - knee.y) * at[i], knee.z + (tip.z - knee.z) * at[i], pad[i] * size,
			                          pad[i] * size * ((i > 2) ? 0.86f : 1.0f)};
			end[i] = r;
		}
		Slop_Brush(s, SLOP_TEX_IRON, 0.25f);
		Slop_Limb(s, bone, 4, 6, up, steel, shade, false, true);
		Slop_Brush(s, SLOP_TEX_IRON, 0.25f);
		Slop_Limb(s, end, 4, 6, lean, brass, brass, true, false);
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		Slop_Limb(s, &end[3], 3, 6, lean, rubber, Slop_Scale(rubber, 0.62f), false, true);
	}
	// The palm: a cushion of cast brass, with knuckles.
	const struct SlopSlice palm[6] = {
	    SLICE(0.0f, 28.0f, 6.0f, 84.0f, 70.0f, 72.0f, 0.75f, dark, dark),     SLICE(0.0f, 36.0f, 8.0f, 122.0f, 96.0f, 96.0f, 0.72f, dark, dark),
	    SLICE(0.0f, 64.0f, 8.0f, 134.0f, 108.0f, 102.0f, 0.72f, brass, dark), SLICE(0.0f, 92.0f, 6.0f, 122.0f, 100.0f, 94.0f, 0.74f, brass, brass),
	    SLICE(0.0f, 114.0f, 2.0f, 92.0f, 78.0f, 76.0f, 0.8f, brass, brass),   SLICE(0.0f, 126.0f, 0.0f, 72.0f, 66.0f, 66.0f, 0.9f, dark, dark),
	};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, palm, 6, 12, true, false);
	const struct SlopSlice wrist[6] = {
	    SLICE(0.0f, 116.0f, 0.0f, 68.0f, 64.0f, 64.0f, 1.0f, shade, shade), SLICE(0.0f, 124.0f, 0.0f, 84.0f, 82.0f, 80.0f, 1.0f, steel, shade),
	    SLICE(0.0f, 132.0f, 0.0f, 70.0f, 68.0f, 66.0f, 1.0f, shade, shade), SLICE(0.0f, 140.0f, 0.0f, 86.0f, 84.0f, 82.0f, 1.0f, steel, shade),
	    SLICE(0.0f, 148.0f, 0.0f, 72.0f, 70.0f, 68.0f, 1.0f, shade, shade), SLICE(0.0f, 158.0f, 0.0f, 80.0f, 80.0f, 76.0f, 1.0f, shade, shade)};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Body(s, wrist, 6, 12, false, false);

	// The cuff grew a face at some point. Nobody dares to ask.
	const struct SlopSlice head[9] = {
	    SLICE(0.0f, 152.0f, 4.0f, 84.0f, 84.0f, 78.0f, 0.9f, dark, dark),       SLICE(0.0f, 162.0f, 8.0f, 112.0f, 112.0f, 92.0f, 0.82f, brass, dark),
	    SLICE(0.0f, 192.0f, 12.0f, 124.0f, 122.0f, 100.0f, 0.80f, brass, dark), SLICE(0.0f, 222.0f, 6.0f, 112.0f, 106.0f, 100.0f, 0.82f, brass, dark),
	    SLICE(0.0f, 246.0f, 2.0f, 108.0f, 98.0f, 100.0f, 0.84f, brass, dark),   SLICE(0.0f, 276.0f, 4.0f, 116.0f, 112.0f, 102.0f, 0.84f, brass, brass),
	    SLICE(0.0f, 296.0f, 0.0f, 104.0f, 96.0f, 96.0f, 0.86f, brass, brass),   SLICE(0.0f, 314.0f, -2.0f, 74.0f, 66.0f, 72.0f, 0.95f, dark, brass),
	    SLICE(0.0f, 318.0f, -2.0f, 48.0f, 46.0f, 48.0f, 1.0f, dark, dark),
	};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, head, 9, 14, true, true);
	const struct SlopMouth mouth = {78.0f, 29.0f, 42.0f, -7.0f, 6, 6, 20.0f, 19.0f, 9.0f, Slop_Rgb(0.60f, 0.34f, 0.16f)};
	Slop_Mouth(s, Slop_Joint(s->pose, 0.0f, 192.0f, 135.0f, 0.0f, 0.0f, 0.0f), &mouth);
	const struct SlopRgb lid = {1.00f, 0.62f, 0.24f};
	Slop_Eye(s, Slop_Joint(s->pose, 44.0f, 250.0f, 84.0f, 10.0f, -6.0f, 0.0f), 38.0f, 0.44f, 0.42f, 0.30f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -44.0f, 250.0f, 84.0f, -10.0f, -6.0f, 0.0f), 38.0f, 0.44f, 0.42f, 0.30f, true, false, lid, rim);
	for (s32 side = -1; side <= 1; side += 2)
	{
		// A brow of steel plate, and exhaust pipes where ears would be.
		const float x = (float)side;
		const struct SlopRib brow[4] = {{6.0f * x, 262.0f, 126.0f, 13.0f, 9.0f},
		                                {42.0f * x, 284.0f, 124.0f, 16.0f, 12.0f},
		                                {84.0f * x, 302.0f, 98.0f, 14.0f, 12.0f},
		                                {108.0f * x, 312.0f, 66.0f, 8.0f, 8.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		s->lift = 50.0f;
		Slop_Limb(s, brow, 4, 5, up, Slop_Rgb(0.46f, 0.46f, 0.58f), Slop_Rgb(0.70f, 0.72f, 0.86f), true, true);
		const struct SlopRib pipe[6] = {{96.0f * x, 240.0f, -34.0f, 17.0f, 17.0f},  {138.0f * x, 246.0f, -40.0f, 17.0f, 17.0f},
		                                {160.0f * x, 272.0f, -44.0f, 17.0f, 17.0f}, {166.0f * x, 322.0f, -50.0f, 16.0f, 16.0f},
		                                {168.0f * x, 334.0f, -52.0f, 23.0f, 23.0f}, {170.0f * x, 348.0f, -54.0f, 22.0f, 22.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, pipe, 5, 7, ahead, Slop_Rgb(0.50f, 0.52f, 0.66f), Slop_Rgb(0.84f, 0.88f, 1.04f), false, false);
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, &pipe[4], 2, 7, ahead, Slop_Rgb(0.84f, 0.88f, 1.04f), Slop_Rgb(0.20f, 0.18f, 0.22f), false, true);
	}
}

// What Klonk hangs from. A model of its own, or his face would get coarse.
internal void Slop_ShapePiston(struct SlopSculpt *s, s32 frame)
{
	const struct SlopRgb steel = {1.30f, 1.36f, 1.50f}, shade = {0.66f, 0.70f, 0.86f}, stripe = {1.50f, 1.40f, 1.30f};
	(void)frame;
	const struct SlopSlice foot[6] = {
	    SLICE(0.0f, 300.0f, 0.0f, 58.0f, 58.0f, 58.0f, 1.0f, shade, shade), SLICE(0.0f, 334.0f, 0.0f, 58.0f, 58.0f, 58.0f, 1.0f, steel, shade),
	    SLICE(0.0f, 340.0f, 0.0f, 74.0f, 74.0f, 74.0f, 1.0f, steel, shade), SLICE(0.0f, 366.0f, 0.0f, 74.0f, 74.0f, 74.0f, 1.0f, steel, shade),
	    SLICE(0.0f, 374.0f, 0.0f, 48.0f, 48.0f, 48.0f, 1.0f, shade, shade), SLICE(0.0f, 700.0f, 0.0f, 46.0f, 46.0f, 46.0f, 1.0f, steel, shade)};
	const struct SlopSlice sleeve[4] = {
	    SLICE(0.0f, 690.0f, 0.0f, 46.0f, 46.0f, 46.0f, 1.0f, stripe, stripe), SLICE(0.0f, 700.0f, 0.0f, 84.0f, 84.0f, 84.0f, 1.0f, stripe, stripe),
	    SLICE(0.0f, 980.0f, 0.0f, 84.0f, 84.0f, 84.0f, 1.0f, stripe, stripe), SLICE(0.0f, 1300.0f, 0.0f, 84.0f, 84.0f, 84.0f, 1.0f, stripe, stripe)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.1f);
	Slop_Body(s, foot, 6, 12, false, false);
	Slop_Brush(s, SLOP_TEX_KERB, 0.1f);
	Slop_Body(s, sleeve, 4, 12, true, false);
}

// Hangs from its root at the origin.
internal void Slop_ShapeDangle(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_WALK_FRAMES * 6.2831853f, puff = 5.0f * sinf(a);
	const struct SlopRgb pink = {1.70f, 0.78f, 0.76f}, deep = {0.96f, 0.26f, 0.32f}, pale = {1.90f, 1.10f, 1.00f}, lid = {1.10f, 0.42f, 0.42f},
	                     rim = {0.52f, 0.12f, 0.20f};
	// Heavy cheeks, and a cleft where a chin should be. Going down, the belly's side is the back.
	const struct SlopSlice body[15] = {
	    SLICE(0.0f, 70.0f, 0.0f, 250.0f, 200.0f, 200.0f, 1.0f, deep, deep),
	    SLICE(0.0f, -20.0f, 0.0f, 142.0f, 120.0f, 120.0f, 1.0f, deep, deep),
	    SLICE(5.0f, -150.0f, 0.0f, 88.0f, 80.0f, 80.0f, 1.0f, deep, pink),
	    SLICE(9.0f, -330.0f, 5.0f, 66.0f, 62.0f, 62.0f, 1.0f, deep, pink),
	    SLICE(-2.0f, -490.0f, 4.0f, 60.0f, 57.0f, 57.0f, 1.0f, deep, pink),
	    SLICE(-6.0f, -590.0f, 0.0f, 72.0f, 68.0f, 66.0f, 1.0f, deep, pink),
	    SLICE(0.0f, -664.0f, 2.0f, 110.0f, 94.0f, 100.0f, 0.95f, deep, pink),
	    SLICE(0.0f, -726.0f, 4.0f, 142.0f, 118.0f, 130.0f, 0.92f, deep, pink),
	    SLICE(0.0f, -790.0f, 4.0f, 150.0f, 126.0f, 132.0f, 0.9f, deep, pink),
	    SLICE(0.0f, -850.0f, 6.0f, 164.0f + puff, 134.0f, 148.0f, 0.9f, deep, pink),
	    SLICE(0.0f, -912.0f, 8.0f, 182.0f + puff, 140.0f, 162.0f, 0.88f, deep, pale),
	    SLICE(0.0f, -968.0f, 6.0f, 172.0f, 132.0f, 150.0f, 0.88f, deep, pink),
	    SLICE(0.0f, -1014.0f, 2.0f, 132.0f, 104.0f, 112.0f, 0.9f, deep, pink),
	    SLICE(0.0f, -1044.0f, 0.0f, 78.0f, 62.0f, 64.0f, 1.0f, deep, deep),
	    SLICE(0.0f, -1052.0f, 0.0f, 24.0f, 20.0f, 20.0f, 1.0f, deep, deep),
	};
	Slop_Brush(s, SLOP_TEX_HIDE, 0.12f);
	Slop_Body(s, body, 15, 12, false, true);
	// It has been woken up by karts again.
	const struct SlopMouth mouth = {108.0f, 26.0f, 66.0f + 12.0f * sinf(a), -20.0f, 6, 6, 32.0f, 28.0f, 15.0f, Slop_Rgb(1.02f, 0.34f, 0.36f)};
	Slop_Mouth(s, Slop_Joint(s->pose, 0.0f, -918.0f, 171.0f, 0.0f, 0.0f, 0.0f), &mouth);
	Slop_Eye(s, Slop_Joint(s->pose, 62.0f, -790.0f, 108.0f, 10.0f, -4.0f, 0.0f), 56.0f, 0.54f + 0.05f * sinf(a), 0.32f, 0.0f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -62.0f, -792.0f, 100.0f, -10.0f, -4.0f, 0.0f), 56.0f, 0.46f + 0.05f * sinf(a), 0.32f, 0.0f, true, false, lid, rim);
	for (s32 side = -1; side <= 1; side += 2)
	{
		// The folds over its eyes.
		const float x = (float)side;
		const struct SlopRib fold[5] = {{8.0f * x, -760.0f, 138.0f, 18.0f, 13.0f},
		                                {46.0f * x, -732.0f, 148.0f, 22.0f, 17.0f},
		                                {92.0f * x, -712.0f, 124.0f, 22.0f, 17.0f},
		                                {128.0f * x, -722.0f, 82.0f, 18.0f, 14.0f},
		                                {146.0f * x, -742.0f, 36.0f, 8.0f, 7.0f}};
		Slop_Brush(s, SLOP_TEX_HIDE, 0.1f);
		s->lift = 70.0f;
		Slop_Limb(s, fold, 5, 6, Slop_V3(0.0f, 1.0f, 0.0f), pink, pink, true, true);
	}
}

// ------------------------------------------------------------------ Derek's mouth

#define SLOP_BEAK_LONG  1130.0f
#define SLOP_BEAK_MID   420.0f // the model hangs from here, so that it is sorted by its middle
#define SLOP_BEAK_ROWS  9
#define SLOP_BEAK_ROUND 10

// The outline of the beak from below: straight sides, a round front.
internal float Slop_BeakWide(float z)
{
	const float f = Slop_Clamp((z - 360.0f) / (SLOP_BEAK_LONG - 360.0f), 0.0f, 1.0f);
	return Slop_Lerp(900.0f, 790.0f, Slop_Clamp(z / SLOP_BEAK_LONG, 0.0f, 1.0f)) * powf(SLOP_MAX(1.0f - powf(f, 2.6f), 0.0f), 0.42f);
}

// Along that outline, starting from the middle of the front. Gives the way out.
internal struct SlopV3 Slop_AlongBeak(float reach, float in, struct SlopV3 *out)
{
	const float side = (reach < 0.0f) ? -1.0f : 1.0f;
	struct SlopV3 last = {0.0f, 0.0f, SLOP_BEAK_LONG}, p = last;
	float left = fabsf(reach);
	reach = SLOP_MAX(left, 1.0f);
	left = reach;
	for (s32 i = 1; i <= 160; i++)
	{
		const float t = (float)i / 160.0f, z = SLOP_BEAK_LONG * (1.0f - t * t);
		p = Slop_V3(Slop_BeakWide(z), 0.0f, z);
		const float step = Slop_Length(Slop_Sub(p, last));
		if (step >= left)
		{
			break;
		}
		left -= step;
		last = p;
	}
	const struct SlopV3 way = Slop_Unit(Slop_Sub(p, last));
	*out = Slop_V3(-way.z * side, 0.0f, way.x);
	const struct SlopV3 at = Slop_Add(last, Slop_Mul(way, left));
	return Slop_V3((at.x + way.z * in) * side, 0.0f, at.z - way.x * in);
}

// Sizes from the middle to the back, the way they grow in people.
struct SlopJawTooth
{
	float wide, tall;
	enum SlopToothKind kind;
};

global_variable const struct SlopJawTooth s_slopJaw[] = {
    {92.0f, 190.0f, SLOP_TOOTH_FRONT}, {72.0f, 164.0f, SLOP_TOOTH_SIDE}, {70.0f, 178.0f, SLOP_TOOTH_EYE},  {66.0f, 146.0f, SLOP_TOOTH_BACK},
    {68.0f, 138.0f, SLOP_TOOTH_BACK},  {88.0f, 132.0f, SLOP_TOOTH_BACK}, {86.0f, 124.0f, SLOP_TOOTH_BACK},
};

global_variable const float s_slopBeakRow[SLOP_BEAK_ROWS] = {0.0f, 210.0f, 420.0f, 620.0f, 800.0f, 940.0f, 1040.0f, 1100.0f, 1126.0f};
global_variable const float s_slopBeakTall[SLOP_BEAK_ROWS] = {900.0f, 890.0f, 810.0f, 640.0f, 480.0f, 390.0f, 320.0f, 220.0f, 90.0f};
global_variable const float s_slopBeakHang[SLOP_BEAK_ROWS] = {0.0f, 16.0f, 26.0f, 22.0f, 6.0f, -8.0f, -16.0f, -22.0f, -24.0f};

// On top of the beak, x to the side and z out.
internal struct SlopV3 Slop_OnBeak(float x, float z, float lift)
{
	s32 r = 0;
	while ((r < SLOP_BEAK_ROWS - 2) && (z > s_slopBeakRow[r + 1]))
	{
		r++;
	}
	const float f = (z - s_slopBeakRow[r]) / (s_slopBeakRow[r + 1] - s_slopBeakRow[r]);
	const float wide = Slop_Lerp(Slop_BeakWide(s_slopBeakRow[r]), Slop_BeakWide(s_slopBeakRow[r + 1]), f);
	const float up = sqrtf(SLOP_MAX(1.0f - (x / wide) * (x / wide), 0.0f));
	return Slop_V3(x,
	               Slop_Lerp(s_slopBeakHang[r], s_slopBeakHang[r + 1], f) +
	                   Slop_Lerp(s_slopBeakTall[r], s_slopBeakTall[r + 1], f) * powf(up, 0.92f) * (0.94f + 0.10f * powf(up, 6.0f)) + lift,
	               z);
}

// Derek's upper beak, seen from its hinge: out along +z, open at the bottom.
internal void Slop_ShapeBeak(struct SlopSculpt *s, s32 frame)
{
	const float *rows = s_slopBeakRow, *tall = s_slopBeakTall, *hang = s_slopBeakHang;
	struct SlopCorner out[SLOP_BEAK_ROWS][SLOP_BEAK_ROUND + 1], in[SLOP_BEAK_ROWS][SLOP_BEAK_ROUND + 1];
	const struct SlopRgb orange = {1.30f, 1.14f, 0.98f}, edge = {1.02f, 0.74f, 0.58f}, pink = {1.30f, 0.62f, 0.62f}, deep = {0.62f, 0.22f, 0.28f};
	const struct SlopRgb gum = {1.42f, 0.62f, 0.62f}, root = {1.12f, 0.38f, 0.44f}, hole = {0.16f, 0.06f, 0.06f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	(void)frame;
	s->pose = Slop_Joint(s->pose, 0.0f, 0.0f, -SLOP_BEAK_MID, 0.0f, 0.0f, 0.0f);
	for (s32 z = 0; z < SLOP_BEAK_ROWS; z++)
	{
		const float wide = Slop_BeakWide(rows[z]);
		for (s32 k = 0; k <= SLOP_BEAK_ROUND; k++)
		{
			const float a = (float)k / SLOP_BEAK_ROUND * 3.1415927f;
			// A ridge along the top, hollow cheeks under it.
			const float ridge = powf(sinf(a), 6.0f) * 0.10f, cheek = 1.0f - 0.10f * powf(sinf(2.0f * a), 2.0f);
			const float x = cosf(a) * cheek, y = powf(SLOP_MAX(sinf(a), 0.0f), 0.92f) * (0.94f + ridge) * cheek;
			const struct SlopRgb c = Slop_Mix(Slop_Mix(edge, orange, powf(SLOP_MAX(sinf(a), 0.0f), 0.6f)), Slop_Scale(edge, 0.85f),
			                                  Slop_Clamp(((float)z - 5.0f) / 4.0f, 0.0f, 0.8f));
			out[z][k] = Slop_Corner(Slop_V3(x * wide, hang[z] + y * tall[z], rows[z]), c, Slop_There((float)k * 0.5f), Slop_There((float)z * 0.5f));
			in[z][k] = Slop_Corner(
			    Slop_V3(x * SLOP_MAX(wide - 70.0f, 0.0f), hang[z] + 26.0f + y * SLOP_MAX(tall[z] - 90.0f, 10.0f), rows[z] - ((z > 5) ? 34.0f : 0.0f)),
			    Slop_Mix(deep, pink, (float)z / SLOP_BEAK_ROWS), Slop_There((float)k * 0.5f), Slop_There((float)z * 0.5f));
		}
	}
	Slop_Brush(s, SLOP_TEX_BEAK, 0.25f);
	for (s32 z = 0; z + 1 < SLOP_BEAK_ROWS; z++)
	{
		for (s32 k = 0; k < SLOP_BEAK_ROUND; k++)
		{
			const struct SlopV3 way = {out[z][k].p.x + out[z][k + 1].p.x, 0.5f * (out[z][k].p.y + out[z][k + 1].p.y) + 150.0f, 200.0f};
			Slop_Four(s, &out[z][k], &out[z][k + 1], &out[z + 1][k], &out[z + 1][k + 1], way, k >= SLOP_BEAK_ROUND / 2);
		}
	}
	for (s32 k = 0; k < SLOP_BEAK_ROUND; k++)
	{
		const struct SlopCorner tip = Slop_Corner(Slop_V3(0.0f, hang[SLOP_BEAK_ROWS - 1] + 30.0f, SLOP_BEAK_LONG + 16.0f), edge, 0.5f, 0.0f);
		Slop_Three(s, &tip, &out[SLOP_BEAK_ROWS - 1][k], &out[SLOP_BEAK_ROWS - 1][k + 1], Slop_V3(0.0f, 0.2f, 1.0f));
	}
	Slop_Brush(s, SLOP_TEX_HIDE, 0.1f);
	for (s32 z = 0; z + 1 < SLOP_BEAK_ROWS; z++)
	{
		for (s32 k = 0; k < SLOP_BEAK_ROUND; k++)
		{
			const struct SlopV3 way = {-(in[z][k].p.x + in[z][k + 1].p.x), -300.0f - in[z][k].p.y, 0.0f};
			Slop_Four(s, &in[z][k], &in[z][k + 1], &in[z + 1][k], &in[z + 1][k + 1], way, k >= SLOP_BEAK_ROUND / 2);
		}
	}

	// A lip along the whole edge, then gums, then the famous teeth.
	struct SlopRib lip[14], ridge[14];
	for (s32 i = 0; i < 14; i++)
	{
		const float reach = ((float)i / 13.0f * 2.0f - 1.0f) * 1560.0f;
		struct SlopV3 way;
		const struct SlopV3 p = Slop_AlongBeak(reach, 20.0f, &way), q = Slop_AlongBeak(reach * 0.985f, 92.0f, &way);
		const float sag = Slop_Lerp(-20.0f, 20.0f, Slop_Clamp(fabsf(reach) / 1000.0f, 0.0f, 1.0f));
		const struct SlopRib one = {p.x, sag + 6.0f, p.z, 40.0f, 34.0f}, two = {q.x, sag + 2.0f, q.z, 56.0f, 46.0f};
		lip[i] = one;
		ridge[i] = two;
	}
	Slop_Brush(s, SLOP_FLAT, 0.05f);
	Slop_Limb(s, ridge, 14, 6, up, root, root, true, true);
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	s->lift = 130.0f;
	Slop_Limb(s, lip, 14, 6, up, Slop_Rgb(1.20f, 0.52f, 0.14f), Slop_Rgb(1.20f, 0.52f, 0.14f), false, false);
	for (s32 side = -1; side <= 1; side += 2)
	{
		float reach = 4.0f;
		for (s32 k = 0; k < (s32)len(s_slopJaw); k++)
		{
			const struct SlopJawTooth *t = &s_slopJaw[k];
			struct SlopV3 way;
			const struct SlopV3 p = Slop_AlongBeak((float)side * (reach + t->wide), 88.0f, &way);
			const float sag = Slop_Lerp(-20.0f, 20.0f, Slop_Clamp(reach / 1000.0f, 0.0f, 1.0f));
			const s32 worn = (k == 2) ? ((side > 0) ? 3 : 2) : ((k == 0) ? 0 : (s32)(Slop_Hash(k, side + 5, 711) * 1.99f));
			reach += t->wide * 2.0f + 7.0f;
			// Each one with its own bit of gum.
			const struct SlopPose place =
			    Slop_Joint(s->pose, p.x, sag - 6.0f, p.z, atan2f(way.x, way.z) * 57.29578f, 0.0f, 5.0f * (Slop_Hash(k, side + 5, 713) - 0.5f));
			const struct SlopPose home = s->pose;
			s->pose = place;
			const struct SlopRib lump[3] = {
			    {-t->wide * 0.92f, -10.0f, 4.0f, 34.0f, 22.0f}, {0.0f, -2.0f, 8.0f, 46.0f, 34.0f}, {t->wide * 0.92f, -10.0f, 4.0f, 34.0f, 22.0f}};
			Slop_Brush(s, SLOP_FLAT, 0.0f);
			Slop_Limb(s, lump, 3, 6, up, gum, gum, true, true);
			s->pose = home;
			Slop_Tooth(s, place, t->wide, t->tall, 42.0f, t->kind, worn, true);
		}
		// Nostrils, with a rim around them.
		const float x = (float)side;
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		Slop_Panel(s, Slop_OnBeak(130.0f * x, 450.0f, 16.0f), Slop_OnBeak(270.0f * x, 470.0f, 16.0f), Slop_OnBeak(118.0f * x, 640.0f, 16.0f),
		           Slop_OnBeak(214.0f * x, 640.0f, 16.0f), Slop_V3(0.0f, 1.0f, 0.2f), hole, hole);
		struct SlopRib brim[5];
		local_persist const float around[5][3] = {
		    {116.0f, 660.0f, 20.0f}, {118.0f, 540.0f, 28.0f}, {196.0f, 436.0f, 36.0f}, {278.0f, 500.0f, 28.0f}, {222.0f, 650.0f, 18.0f}};
		for (s32 i = 0; i < 5; i++)
		{
			const struct SlopV3 p = Slop_OnBeak(around[i][0] * x, around[i][1], 10.0f);
			const struct SlopRib r = {p.x, p.y, p.z, around[i][2], around[i][2] * 1.1f};
			brim[i] = r;
		}
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		Slop_Limb(s, brim, 5, 5, up, Slop_Rgb(1.24f, 0.56f, 0.16f), Slop_Rgb(1.10f, 0.44f, 0.12f), true, true);
	}
}

// One side of the lower jaw: the teeth he lands on you with. Out along +z like
// the beak, the inside of the mouth on its left.
internal void Slop_JawRow(struct SlopSculpt *s, float mirror)
{
	const struct SlopRgb gum = {1.42f, 0.62f, 0.62f}, root = {1.12f, 0.38f, 0.44f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	local_persist const float line[8][2] = {{-6.0f, -480.0f}, {0.0f, -330.0f}, {4.0f, -180.0f}, {6.0f, -30.0f},
	                                        {8.0f, 120.0f},   {14.0f, 270.0f}, {38.0f, 400.0f}, {110.0f, 500.0f}};
	struct SlopRib ridge[8];
	s->pose = Slop_Sized(s->pose, mirror, 1.0f, 1.0f);
	for (s32 i = 0; i < 8; i++)
	{
		const struct SlopRib r = {line[i][0], 0.0f, line[i][1], 54.0f, 58.0f};
		ridge[i] = r;
	}
	Slop_Brush(s, SLOP_TEX_HIDE, 0.05f);
	Slop_Limb(s, ridge, 8, 6, up, root, root, true, true);
	for (s32 k = 0; k < 7; k++)
	{
		// The last ones turn the corner.
		const float at[7] = {-412.0f, -262.0f, -122.0f, 6.0f, 134.0f, 268.0f, 404.0f};
		const struct SlopJawTooth *t = &s_slopJaw[6 - k];
		const float turn = (k == 6) ? -36.0f : ((k == 5) ? -72.0f : -90.0f), x = (k == 6) ? 46.0f : ((k == 5) ? 16.0f : 4.0f);
		const struct SlopPose home = s->pose, place = Slop_Joint(s->pose, x, 22.0f, at[k], turn, 0.0f, 180.0f + 6.0f * (Slop_Hash(k, 3, 717) - 0.5f));
		s->pose = place;
		const struct SlopRib lump[3] = {
		    {-t->wide * 0.90f, -10.0f, 0.0f, 40.0f, 24.0f}, {0.0f, -2.0f, 4.0f, 50.0f, 34.0f}, {t->wide * 0.90f, -10.0f, 0.0f, 40.0f, 24.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		Slop_Limb(s, lump, 3, 6, up, gum, gum, true, true);
		s->pose = home;
		Slop_Tooth(s, place, t->wide * 0.80f, t->tall * 0.82f, 40.0f, t->kind, ((k == 4) && (mirror > 0.0f)) ? 2 : (s32)(Slop_Hash(k, 7, 719) * 1.99f), true);
	}
}

internal void Slop_ShapeJawLeft(struct SlopSculpt *s, s32 frame)
{
	(void)frame;
	Slop_JawRow(s, 1.0f);
}

internal void Slop_ShapeJawRight(struct SlopSculpt *s, s32 frame)
{
	(void)frame;
	Slop_JawRow(s, -1.0f);
}

#define SLOP_BLINK_FRAMES 4 // wide open, as always, nearly shut, shut
#define SLOP_DEREK_EYE    350.0f

// Derek's own eyes. This one is on his left.
internal void Slop_DerekEye(struct SlopSculpt *s, s32 frame, float mirror)
{
	local_persist const float lid[SLOP_BLINK_FRAMES] = {0.22f, 0.40f, 0.72f, 0.98f}, under[SLOP_BLINK_FRAMES] = {0.16f, 0.28f, 0.40f, 0.52f};
	const struct SlopRgb white = {1.62f, 1.62f, 1.80f}, lilac = {1.02f, 1.00f, 1.42f}, rim = {0.36f, 0.30f, 0.50f}, lids = {0.92f, 0.90f, 1.20f};
	const float size = SLOP_DEREK_EYE, down = 0.10f * (float)(frame - 1) * size;
	s->pose = Slop_Sized(s->pose, mirror, 1.0f, 1.0f);
	Slop_Eye(s, s->pose, size, lid[frame], 0.40f, under[frame], false, false, lids, rim);
	// A brow of feathers that never got the good news.
	const struct SlopRib brow[6] = {
	    {-size * 1.02f, size * 0.30f - down, size * 0.86f, 58.0f, 66.0f},       {-size * 0.62f, size * 0.60f - down, size * 1.00f, 96.0f, 92.0f},
	    {0.0f, size * 0.98f - down * 0.8f, size * 0.90f, 118.0f, 100.0f},       {size * 0.58f, size * 1.20f - down * 0.6f, size * 0.58f, 110.0f, 88.0f},
	    {size * 1.02f, size * 1.28f - down * 0.4f, size * 0.18f, 74.0f, 58.0f}, {size * 1.38f, size * 1.36f, -size * 0.20f, 16.0f, 14.0f}};
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.25f);
	s->above = size * 3.0f;
	Slop_Limb(s, brow, 6, 7, Slop_V3(0.0f, 1.0f, 0.0f), lilac, white, true, true);
	for (s32 k = 0; k < 4; k++)
	{
		// Loose ends.
		const struct SlopRib *r = &brow[k + 1];
		const struct SlopV3 root = {r->x, r->y + r->up * 0.5f, r->z}, lean = {60.0f + 34.0f * (float)k, 88.0f - 8.0f * (float)k, -40.0f};
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, root, Slop_Add(root, Slop_Mul(lean, 0.9f)), Slop_Add(root, Slop_Mul(lean, 1.9f)), Slop_V3(34.0f, -22.0f, 0.0f), 14.0f, lilac, white);
	}
}

internal void Slop_ShapeEyeLeft(struct SlopSculpt *s, s32 frame)
{
	Slop_DerekEye(s, frame, 1.0f);
}

internal void Slop_ShapeEyeRight(struct SlopSculpt *s, s32 frame)
{
	Slop_DerekEye(s, frame, -1.0f);
}

internal void Slop_ShapeShade(struct SlopSculpt *s, s32 frame)
{
	(void)frame;
	Slop_Shade(s, 256.0f, 256.0f);
}

#undef SLICE

#endif
