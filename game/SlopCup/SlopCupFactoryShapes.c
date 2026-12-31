#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 2: what the machines look like, those who work them, and what
// comes off the line. What they do is in SlopCupFactoryCast.c.

#if defined(CTR_NATIVE)

#define SLICE(x, y, z, wide, front, back, box, belly, spine) {x, y, z, wide, front, back, box, belly, spine}

#define SLOP_CUP_HIGH                                        413.0f // from the foot to the rim
#define SLOP_CUP_FRAMES                                      8
#define SLOP_PRESS_FRAMES                                    5
#define SLOP_LADLE_FRAMES                                    6 // from pouring to upright
#define SLOP_ARM_LIFTS                                       5
#define SLOP_ARM_FRAMES                                      (SLOP_ARM_LIFTS * 2) // with the foot, and without
#define SLOP_WORKER_FRAMES                                   8
#define SLOP_STREAM_FRAMES                                   4

// The works' own paint.
global_variable const struct SlopRgb s_slopEnamel = {0.62f, 1.16f, 1.06f}, s_slopEnamelDark = {0.34f, 0.66f, 0.68f}, s_slopYolk = {1.12f, 0.80f, 0.20f},
                                     s_slopRod = {0.98f, 1.04f, 1.16f}, s_slopRodDark = {0.42f, 0.45f, 0.58f}, s_slopSoot = {0.16f, 0.14f, 0.18f};

// ------------------------------------------------------------------ parts

// A hoop, lying flat.
internal void Slop_Hoop(struct SlopSculpt *s, float y, float radius, float fat, float tall, s32 sides, s32 texture, struct SlopRgb color, float lift)
{
	enum
	{
		PIECES = 14
	};
	struct SlopRib r[PIECES + 1];
	for (s32 i = 0; i <= PIECES; i++)
	{
		const float a = (float)(i % PIECES) / PIECES * 6.2831853f;
		r[i] = Slop_RibAt(Slop_V3(sinf(a) * radius, y, cosf(a) * radius), fat, tall);
	}
	Slop_Brush(s, texture, 0.15f);
	s->lift = lift;
	Slop_Limb(s, r, PIECES + 1, sides, Slop_V3(0.0f, 1.0f, 0.0f), color, color, false, false);
}

// Rivets all round.
internal void Slop_Rivets(struct SlopSculpt *s, float y, float radius, s32 count, float size, struct SlopRgb color)
{
	Slop_Brush(s, SLOP_FLAT, 0.5f);
	s->lift = 30.0f;
	for (s32 k = 0; k < count; k++)
	{
		const float a = ((float)k + 0.5f) / (float)count * 6.2831853f;
		const struct SlopV3 out = {sinf(a), 0.0f, cosf(a)}, right = {cosf(a), 0.0f, -sinf(a)}, c = {out.x * radius, y, out.z * radius};
		const struct SlopCorner tip = Slop_Corner(Slop_Add(c, Slop_Mul(out, size * 0.8f)), color, 0.0f, 0.0f);
		struct SlopCorner rim[4];
		for (s32 i = 0; i < 4; i++)
		{
			const float b = (float)i * 1.5707963f;
			rim[i] =
			    Slop_Corner(Slop_Add(c, Slop_Add(Slop_Mul(right, cosf(b) * size), Slop_V3(0.0f, sinf(b) * size, 0.0f))), Slop_Scale(color, 0.6f), 0.0f, 0.0f);
		}
		for (s32 i = 0; i < 4; i++)
		{
			Slop_Three(s, &tip, &rim[i], &rim[(i + 1) & 3], out);
		}
	}
}

// A round plate facing up or down.
internal void Slop_Disc(struct SlopSculpt *s, float y, float radius, float bulge, s32 sides, s32 texture, struct SlopRgb middle, struct SlopRgb edge)
{
	const struct SlopV3 out = {0.0f, copysignf(1.0f, bulge), 0.0f};
	const struct SlopCorner m = Slop_Corner(Slop_V3(0.0f, y + bulge, 0.0f), middle, 0.5f, 0.5f);
	Slop_Brush(s, texture, 0.0f);
	s->plain = true;
	for (s32 i = 0; i < sides; i++)
	{
		const float a = (float)i / (float)sides * 6.2831853f, b = (float)((i + 1) % sides) / (float)sides * 6.2831853f;
		const struct SlopCorner p = Slop_Corner(Slop_V3(sinf(a) * radius, y, cosf(a) * radius), edge, 0.5f + 0.5f * sinf(a), 0.5f + 0.5f * cosf(a)),
		                        q = Slop_Corner(Slop_V3(sinf(b) * radius, y, cosf(b) * radius), edge, 0.5f + 0.5f * sinf(b), 0.5f + 0.5f * cosf(b));
		Slop_Three(s, &m, &p, &q, out);
	}
}

// Six fingers that hang from a hub at the origin and close around something this
// wide. (open: 0 to 1.)
internal void Slop_Grabber(struct SlopSculpt *s, float grip, float open, struct SlopRgb skin)
{
	const float hub = grip * 0.52f + 14.0f, drop = grip * 0.55f + 34.0f, fat = 8.0f + grip * 0.055f;
	for (s32 k = 0; k < 6; k++)
	{
		const float a = ((float)k + 0.5f) / 6.0f * 6.2831853f;
		const struct SlopV3 out = {sinf(a), 0.0f, cosf(a)};
		const float knee = grip + 22.0f + 26.0f * open, tip = grip * 0.92f + (24.0f + grip * 0.35f) * open;
		const struct SlopRib r[6] = {Slop_RibAt(Slop_V3(out.x * hub * 0.6f, 0.0f, out.z * hub * 0.6f), fat * 1.2f, fat * 1.2f),
		                             Slop_RibAt(Slop_V3(out.x * knee * 0.8f, -4.0f, out.z * knee * 0.8f), fat, fat),
		                             Slop_RibAt(Slop_V3(out.x * knee, -drop * 0.26f, out.z * knee), fat * 1.25f, fat * 1.25f),
		                             Slop_RibAt(Slop_V3(out.x * (knee + tip) * 0.52f, -drop * 0.62f, out.z * (knee + tip) * 0.52f), fat * 0.95f, fat * 0.95f),
		                             Slop_RibAt(Slop_V3(out.x * tip, -drop * 0.92f, out.z * tip), fat * 1.25f, fat * 1.1f),
		                             Slop_RibAt(Slop_V3(out.x * (tip - 6.0f), -drop * 1.12f, out.z * (tip - 6.0f)), fat * 0.5f, fat * 0.5f)};
		Slop_Brush(s, SLOP_FLAT, 0.25f);
		Slop_Limb(s, r, 4, 5, out, skin, Slop_Scale(skin, 0.8f), false, false);
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, &r[3], 3, 5, out, s_slopRodDark, s_slopSoot, true, true);
	}
	const struct SlopSlice body[6] = {
	    SLICE(0.0f, -14.0f, 0.0f, hub * 0.6f, hub * 0.6f, hub * 0.6f, 1.0f, s_slopSoot, s_slopSoot),
	    SLICE(0.0f, -10.0f, 0.0f, hub, hub, hub, 1.0f, s_slopRodDark, s_slopRodDark),
	    SLICE(0.0f, 8.0f, 0.0f, hub * 1.08f, hub * 1.08f, hub * 1.08f, 1.0f, skin, skin),
	    SLICE(0.0f, 26.0f, 0.0f, hub * 0.9f, hub * 0.9f, hub * 0.9f, 1.0f, skin, skin),
	    SLICE(0.0f, 38.0f, 0.0f, hub * 0.62f, hub * 0.62f, hub * 0.62f, 1.0f, skin, Slop_Scale(skin, 0.7f)),
	    SLICE(0.0f, 42.0f, 0.0f, hub * 0.34f, hub * 0.34f, hub * 0.34f, 1.0f, s_slopRodDark, s_slopRodDark),
	};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, body, 6, 12, true, true);
}

// What it hangs from: thin, then thicker.
internal void Slop_Rod(struct SlopSculpt *s, float from, float to, float fat, float share)
{
	const float mid = Slop_Lerp(from, to, share);
	const struct SlopSlice rod[5] = {SLICE(0.0f, from, 0.0f, fat, fat, fat, 1.0f, s_slopRod, s_slopRodDark),
	                                 SLICE(0.0f, mid, 0.0f, fat, fat, fat, 1.0f, s_slopRod, s_slopRodDark),
	                                 SLICE(0.0f, mid + 6.0f, 0.0f, fat * 1.7f, fat * 1.7f, fat * 1.7f, 1.0f, s_slopYolk, Slop_Scale(s_slopYolk, 0.6f)),
	                                 SLICE(0.0f, mid + 40.0f, 0.0f, fat * 1.7f, fat * 1.7f, fat * 1.7f, 1.0f, s_slopYolk, Slop_Scale(s_slopYolk, 0.6f)),
	                                 SLICE(0.0f, to, 0.0f, fat * 1.45f, fat * 1.45f, fat * 1.45f, 1.0f, s_slopEnamel, s_slopEnamelDark)};
	Slop_Brush(s, SLOP_FLAT, 0.15f);
	Slop_Body(s, rod, 5, 8, false, false);
}

// ------------------------------------------------------------------ what they are building

enum
{
	SLOP_CUP_RIM = 1,
	SLOP_CUP_RIBS = 2,
	SLOP_CUP_FOOT = 4,
	SLOP_CUP_ONE_ARM = 8,
	SLOP_CUP_ARMS = 16,
	SLOP_CUP_FACE = 32,
	SLOP_CUP_FULL = 64,
};

// Everything in the pose the right way up, its foot at the origin.
struct SlopCupLook
{
	u32 parts;
	s32 picture;
	struct SlopRgb low, high;   // of the bowl: next to the stem, next to the rim
	struct SlopRgb trim, metal; // hoops, and the other parts
	s32 frame;                  // it lives (or -1)
};

internal void Slop_CupFoot(struct SlopSculpt *s, s32 picture, struct SlopRgb metal, struct SlopRgb trim)
{
	const struct SlopRgb dark = Slop_Scale(metal, 0.72f);
	const struct SlopSlice base[6] = {
	    SLICE(0.0f, 0.0f, 0.0f, 112.0f, 112.0f, 112.0f, 0.88f, dark, dark),    SLICE(0.0f, 7.0f, 0.0f, 124.0f, 124.0f, 124.0f, 0.88f, metal, metal),
	    SLICE(0.0f, 27.0f, 0.0f, 122.0f, 122.0f, 122.0f, 0.88f, metal, metal), SLICE(0.0f, 33.0f, 0.0f, 106.0f, 106.0f, 106.0f, 0.90f, dark, dark),
	    SLICE(0.0f, 48.0f, 0.0f, 88.0f, 88.0f, 88.0f, 1.0f, metal, metal),     SLICE(0.0f, 60.0f, 0.0f, 44.0f, 44.0f, 44.0f, 1.0f, dark, dark)};
	Slop_Brush(s, picture, 0.3f);
	Slop_CastBody(s, base, 6, 12, true, false);
	const struct SlopSlice stem[9] = {
	    SLICE(0.0f, 58.0f, 0.0f, 40.0f, 40.0f, 40.0f, 1.0f, dark, dark),    SLICE(0.0f, 76.0f, 0.0f, 28.0f, 28.0f, 28.0f, 1.0f, metal, metal),
	    SLICE(0.0f, 94.0f, 0.0f, 30.0f, 30.0f, 30.0f, 1.0f, dark, dark),    SLICE(0.0f, 104.0f, 0.0f, 47.0f, 47.0f, 47.0f, 1.0f, trim, trim),
	    SLICE(0.0f, 120.0f, 0.0f, 50.0f, 50.0f, 50.0f, 1.0f, trim, trim),   SLICE(0.0f, 131.0f, 0.0f, 33.0f, 33.0f, 33.0f, 1.0f, dark, dark),
	    SLICE(0.0f, 148.0f, 0.0f, 26.0f, 26.0f, 26.0f, 1.0f, metal, metal), SLICE(0.0f, 170.0f, 0.0f, 33.0f, 33.0f, 33.0f, 1.0f, metal, metal),
	    SLICE(0.0f, 192.0f, 0.0f, 54.0f, 54.0f, 54.0f, 1.0f, dark, dark)};
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	Slop_Body(s, stem, 9, 8, false, false);
	Slop_Rivets(s, 17.0f, 122.0f, 8, 10.0f, trim);
}

// A handle with a hand at the end of it. side 1 is its own left. up: 0 with the
// hand on its hip, 1 waving; sway goes with that.
internal void Slop_CupArm(struct SlopSculpt *s, float side, float up, float sway, struct SlopRgb metal, struct SlopRgb trim)
{
	local_persist const float hip[7][4] = {{160.0f, 344.0f, 0.0f, 21.0f}, {214.0f, 372.0f, 0.0f, 18.0f}, {264.0f, 352.0f, 0.0f, 16.0f},
	                                       {286.0f, 300.0f, 2.0f, 19.0f}, {262.0f, 246.0f, 4.0f, 15.0f}, {216.0f, 218.0f, 6.0f, 13.0f},
	                                       {164.0f, 212.0f, 6.0f, 13.0f}};
	local_persist const float wave[7][4] = {{160.0f, 344.0f, 0.0f, 21.0f},  {212.0f, 352.0f, 2.0f, 18.0f},  {262.0f, 350.0f, 6.0f, 16.0f},
	                                        {298.0f, 376.0f, 10.0f, 19.0f}, {310.0f, 420.0f, 14.0f, 15.0f}, {314.0f, 462.0f, 18.0f, 13.0f},
	                                        {314.0f, 500.0f, 22.0f, 13.0f}};
	const struct SlopPose body = s->pose;
	struct SlopRib r[7];
	for (s32 i = 0; i < 7; i++)
	{
		const float far = up * sway * (float)SLOP_MAX(i - 3, 0) / 3.0f;
		r[i] = Slop_RibAt(Slop_V3((Slop_Lerp(hip[i][0], wave[i][0], up) + far * 34.0f) * side, Slop_Lerp(hip[i][1], wave[i][1], up) - fabsf(far) * 8.0f,
		                          Slop_Lerp(hip[i][2], wave[i][2], up)),
		                  hip[i][3], hip[i][3]);
	}
	Slop_Brush(s, SLOP_FLAT, 0.12f);
	Slop_Limb(s, r, 7, 6, Slop_V3(0.0f, 0.0f, 1.0f), metal, metal, false, false);
	const struct SlopV3 wrist = {r[6].x, r[6].y, r[6].z};
	const struct SlopPose down = Slop_Joint(s->pose, wrist.x, wrist.y, wrist.z, -90.0f * side, -26.0f, 0.0f),
	                      high = Slop_Joint(s->pose, wrist.x, wrist.y, wrist.z, 0.0f, 86.0f, -30.0f * sway * side);
	s->pose = (up > 0.5f) ? high : down;
	const struct SlopRib cuff[3] = {{0.0f, 0.0f, -14.0f, 18.0f, 18.0f}, {0.0f, 0.0f, -4.0f, 23.0f, 23.0f}, {0.0f, 0.0f, 6.0f, 18.0f, 17.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, cuff, 3, 6, Slop_V3(0.0f, 1.0f, 0.0f), trim, trim, true, true);
	const struct SlopPose hand = s->pose;
	s->pose = body;
	Slop_Hand(s, Slop_Sized(hand, -0.98f * side, 0.98f, 0.98f), (up > 0.5f) ? 0.08f : 0.24f, SLOP_FLAT, metal, Slop_Scale(metal, 0.86f));
}

internal void Slop_Cup(struct SlopSculpt *s, const struct SlopCupLook *l)
{
	const float a = (float)SLOP_MAX(l->frame, 0) / SLOP_CUP_FRAMES * 6.2831853f;
	const b32 lives = l->frame >= 0;
	const struct SlopRgb dark = Slop_Scale(l->metal, 0.7f), hole = {0.05f, 0.03f, 0.05f};
	local_persist const float bowl[9][2] = {{196.0f, 52.0f},  {203.0f, 86.0f},  {220.0f, 118.0f}, {248.0f, 146.0f}, {288.0f, 166.0f},
	                                        {330.0f, 174.0f}, {366.0f, 172.0f}, {390.0f, 178.0f}, {402.0f, 184.0f}};
	const struct SlopPose body = s->pose;
	if (l->parts & SLOP_CUP_FOOT)
	{
		Slop_CupFoot(s, l->picture, l->metal, l->trim);
	}
	// Whoever lives, breathes.
	const float puff = lives ? (1.0f + 0.025f * sinf(a)) : 1.0f, lean = lives ? (3.5f * sinf(a)) : 0.0f;
	s->pose = Slop_Joint(s->pose, 0.0f, 190.0f, 0.0f, 0.0f, 0.0f, lean);
	s->pose = Slop_Sized(Slop_Joint(s->pose, 0.0f, -190.0f, 0.0f, 0.0f, 0.0f, 0.0f), puff, 1.0f, puff);

	struct SlopSlice slice[9];
	for (s32 i = 0; i < 9; i++)
	{
		const struct SlopRgb c = Slop_Mix(l->low, l->high, Slop_Smooth((bowl[i][0] - 196.0f) / 206.0f));
		const struct SlopSlice q = SLICE(0.0f, bowl[i][0], 0.0f, bowl[i][1], bowl[i][1], bowl[i][1], 1.0f, c, c);
		slice[i] = q;
	}
	struct SlopSkin plain, fluted;
	Slop_Stretch(&plain, slice, 9, 16, 0, 0.0f, 1.0f, 1.0f);
	Slop_Stretch(&fluted, slice, 9, 16, 8, 0.11f, 1.0f, 1.0f);
	for (s32 r = 0; (r < 9) && (l->parts & SLOP_CUP_RIBS); r++)
	{
		for (s32 i = 0; i <= 16; i++)
		{
			const b32 in = (r >= 1) && (r <= 3);
			plain.k[r][i].p = in ? fluted.k[r][i].p : plain.k[r][i].p;
			plain.k[r][i].c = (in && (i & 1)) ? Slop_Scale(plain.k[r][i].c, 0.62f) : plain.k[r][i].c;
		}
	}
	for (s32 r = 0; r < 9; r++)
	{
		for (s32 i = 0; i <= 16; i++)
		{
			plain.k[r][i].v = 0.19f + 0.62f * plain.k[r][i].v;
		}
	}
	Slop_Brush(s, l->picture, 0.12f);
	Slop_Cover(s, &plain, 0, 8, 0, 16);
	Slop_Close(s, &plain, 0, 6.0f);
	if ((l->parts & SLOP_CUP_FULL) == 0)
	{
		Slop_Disc(s, 398.0f, 180.0f, 0.5f, 12, SLOP_FLAT, hole, hole);
	}
	if (l->parts & SLOP_CUP_RIBS)
	{
		const struct SlopSlice collar[5] = {
		    SLICE(0.0f, 184.0f, 0.0f, 56.0f, 56.0f, 56.0f, 1.0f, dark, dark), SLICE(0.0f, 188.0f, 0.0f, 78.0f, 78.0f, 78.0f, 1.0f, l->trim, l->trim),
		    SLICE(0.0f, 200.0f, 0.0f, 82.0f, 82.0f, 82.0f, 1.0f, l->trim, l->trim), SLICE(0.0f, 207.0f, 0.0f, 98.0f, 98.0f, 98.0f, 1.0f, l->trim, l->trim),
		    SLICE(0.0f, 212.0f, 0.0f, 92.0f, 92.0f, 92.0f, 1.0f, dark, dark)};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		s->lift = 34.0f;
		Slop_Body(s, collar, 5, 12, true, false);
		if ((l->parts & SLOP_CUP_FACE) == 0)
		{
			Slop_Hoop(s, 302.0f, 172.0f, 6.0f, 9.0f, 3, SLOP_FLAT, l->trim, 24.0f);
		}
	}
	if (l->parts & SLOP_CUP_RIM)
	{
		if (!lives)
		{
			Slop_Rivets(s, 376.0f, 172.0f, 12, 10.0f, l->trim);
		}
		Slop_Hoop(s, 400.0f, 183.0f, 16.0f, 14.0f, 5, SLOP_FLAT, l->trim, 24.0f);
	}
	if (l->parts & (SLOP_CUP_ARMS | SLOP_CUP_ONE_ARM))
	{
		Slop_CupArm(s, 1.0f, lives ? 1.0f : 0.0f, sinf(a * 2.0f), l->metal, l->trim);
	}
	if (l->parts & SLOP_CUP_ARMS)
	{
		Slop_CupArm(s, -1.0f, 0.0f, 0.0f, l->metal, l->trim);
	}
	if (l->parts & SLOP_CUP_FULL)
	{
		// Filled to the brim, and over it.
		const struct SlopRgb bright = {1.40f, 1.46f, 1.16f}, deep = {0.98f, 1.12f, 0.80f}, wet = {0.52f, 1.17f, 0.16f}, thick = {0.22f, 0.78f, 0.10f};
		const struct SlopSlice top[4] = {SLICE(0.0f, 400.0f, 0.0f, 172.0f, 172.0f, 172.0f, 1.0f, deep, deep),
		                                 SLICE(8.0f * sinf(a), 430.0f + 3.0f * cosf(a), 4.0f, 142.0f, 136.0f, 146.0f, 1.0f, bright, bright),
		                                 SLICE(14.0f * sinf(a), 456.0f + 6.0f * cosf(a), 4.0f, 92.0f, 98.0f, 88.0f, 1.0f, bright, bright),
		                                 SLICE(20.0f * sinf(a), 470.0f + 9.0f * cosf(a), 4.0f, 34.0f, 34.0f, 34.0f, 1.0f, bright, bright)};
		Slop_Brush(s, SLOP_TEX_SLOP, 0.0f);
		s->plain = true;
		Slop_Body(s, top, 4, 12, false, true);
		for (s32 k = 0; k < 4; k++)
		{
			// Down the outside, where it will.
			local_persist const float at[4] = {0.86f, -1.02f, 2.5f, -2.4f}, far[4] = {104.0f, 80.0f, 118.0f, 96.0f};
			const float turn = at[k], drop = far[k] + 7.0f * sinf(a + (float)k * 1.9f);
			const struct SlopV3 out = {sinf(turn), 0.0f, cosf(turn)};
			const struct SlopRib run[5] = {Slop_RibAt(Slop_V3(out.x * 158.0f, 416.0f, out.z * 158.0f), 44.0f, 12.0f),
			                               Slop_RibAt(Slop_V3(out.x * 202.0f, 408.0f, out.z * 202.0f), 36.0f, 12.0f),
			                               Slop_RibAt(Slop_V3(out.x * 192.0f, 374.0f, out.z * 192.0f), 25.0f, 12.0f),
			                               Slop_RibAt(Slop_V3(out.x * 180.0f, 404.0f - drop * 0.66f, out.z * 180.0f), 15.0f, 10.0f),
			                               Slop_RibAt(Slop_V3(out.x * 181.0f, 404.0f - drop, out.z * 181.0f), 19.0f, 14.0f)};
			Slop_Brush(s, SLOP_FLAT, 0.0f);
			s->lift = 44.0f;
			Slop_Limb(s, run, 5, 5, out, wet, thick, false, true);
		}
	}
	if (l->parts & SLOP_CUP_FACE)
	{
		// Until there is something in it, it sleeps.
		const struct SlopRgb lid = Slop_Scale(l->metal, 0.92f), rim = {0.50f, 0.26f, 0.06f};
		const struct SlopMouth grin = {70.0f,
		                               28.0f,
		                               lives ? 46.0f + 6.0f * sinf(a) : 9.0f,
		                               20.0f,
		                               6,
		                               lives ? 6 : 5,
		                               lives ? 23.0f : 5.0f,
		                               lives ? 17.0f : 4.0f,
		                               9.0f,
		                               Slop_Rgb(1.02f, 0.62f, 0.18f)};
		Slop_Mouth(s, Slop_Joint(s->pose, 0.0f, 262.0f, 152.0f, 0.0f, -10.0f, 0.0f), &grin);
		const float drop = lives ? 0.26f : 0.80f, up = lives ? 0.24f : 0.66f;
		Slop_Eye(s, Slop_Joint(s->pose, 54.0f, 334.0f, 143.0f, 12.0f, 0.0f, 0.0f), 41.0f, drop, lives ? -0.10f : 0.0f, up, false, false, lid, rim);
		Slop_Eye(s, Slop_Joint(s->pose, -54.0f, 334.0f, 143.0f, -12.0f, 0.0f, 0.0f), 41.0f, drop, lives ? -0.10f : 0.0f, up, true, false, lid, rim);
	}
	s->pose = body;
}

// As it goes down the line: head first, whoever thought of that.
internal void Slop_CupOnItsHead(struct SlopSculpt *s, const struct SlopCupLook *l)
{
	const struct SlopPose back = s->pose;
	Slop_Shade(s, 236.0f, 236.0f);
	s->pose = Slop_Joint(s->pose, 0.0f, SLOP_CUP_HIGH, 0.0f, 0.0f, 0.0f, 180.0f);
	Slop_Cup(s, l);
	s->pose = back;
}

#define SLOP_IRON_LOW   {1.30f, 1.32f, 1.46f}
#define SLOP_IRON_HIGH  {1.02f, 1.04f, 1.20f}
#define SLOP_IRON_TRIM  {1.12f, 0.80f, 0.34f}
#define SLOP_IRON_METAL {0.80f, 0.84f, 0.98f}

// Hot from the ladle, in its mould.
internal void Slop_ShapeLump(struct SlopSculpt *s, s32 frame)
{
	const struct SlopRgb iron = {0.86f, 0.82f, 0.90f}, burnt = {0.56f, 0.40f, 0.38f}, hot = {1.70f, 1.40f, 1.10f}, warm = {1.25f, 0.86f, 0.70f};
	(void)frame;
	Slop_Shade(s, 250.0f, 250.0f);
	const struct SlopSlice pan[4] = {
	    SLICE(0.0f, 2.0f, 0.0f, 176.0f, 176.0f, 176.0f, 0.60f, burnt, burnt), SLICE(0.0f, 14.0f, 0.0f, 204.0f, 204.0f, 204.0f, 0.60f, iron, iron),
	    SLICE(0.0f, 50.0f, 0.0f, 212.0f, 212.0f, 212.0f, 0.60f, iron, iron), SLICE(0.0f, 60.0f, 0.0f, 206.0f, 206.0f, 206.0f, 0.60f, burnt, burnt)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.3f);
	Slop_CastBody(s, pan, 4, 16, false, false);
	const struct SlopSlice lip[2] = {SLICE(0.0f, 60.0f, 0.0f, 206.0f, 206.0f, 206.0f, 0.60f, burnt, burnt),
	                                 SLICE(0.0f, 61.0f, 0.0f, 172.0f, 172.0f, 172.0f, 0.66f, warm, warm)};
	Slop_Brush(s, SLOP_FLAT, 0.6f);
	Slop_Body(s, lip, 2, 16, false, false);
	for (s32 side = -1; side <= 1; side += 2)
	{
		// Something to lift it by.
		const float x = (float)side;
		const struct SlopRib grip[5] = {{204.0f * x, 38.0f, 56.0f, 12.0f, 12.0f},
		                                {238.0f * x, 42.0f, 50.0f, 12.0f, 12.0f},
		                                {250.0f * x, 44.0f, 0.0f, 13.0f, 13.0f},
		                                {238.0f * x, 42.0f, -50.0f, 12.0f, 12.0f},
		                                {204.0f * x, 38.0f, -56.0f, 12.0f, 12.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, grip, 5, 6, Slop_V3(0.0f, 1.0f, 0.0f), s_slopRodDark, s_slopRodDark, false, false);
	}
	const struct SlopSlice lump[6] = {
	    SLICE(0.0f, 52.0f, 0.0f, 178.0f, 178.0f, 178.0f, 0.80f, warm, warm),  SLICE(-4.0f, 84.0f, 6.0f, 166.0f, 160.0f, 164.0f, 0.90f, warm, hot),
	    SLICE(6.0f, 116.0f, -4.0f, 142.0f, 146.0f, 132.0f, 0.95f, hot, warm), SLICE(-8.0f, 144.0f, 8.0f, 106.0f, 98.0f, 112.0f, 1.0f, hot, hot),
	    SLICE(2.0f, 164.0f, 2.0f, 58.0f, 62.0f, 54.0f, 1.0f, hot, hot),       SLICE(4.0f, 170.0f, 0.0f, 22.0f, 22.0f, 22.0f, 1.0f, hot, hot)};
	Slop_Brush(s, SLOP_TEX_HOT, 0.0f);
	s->plain = true;
	Slop_Body(s, lump, 6, 12, false, true);
	for (s32 k = 0; k < 4; k++)
	{
		// It boils.
		local_persist const float at[4][4] = {
		    {82.0f, 118.0f, 84.0f, 34.0f}, {-96.0f, 112.0f, 62.0f, 26.0f}, {-40.0f, 136.0f, -84.0f, 30.0f}, {-22.0f, 150.0f, 62.0f, 20.0f}};
		const struct SlopRgb blister = {1.17f, 0.84f, 0.26f}, ember = {1.17f, 0.42f, 0.08f};
		const float *q = at[k], r = q[3];
		const struct SlopSlice bubble[3] = {SLICE(q[0], q[1] - r * 0.3f, q[2], r, r, r, 1.0f, ember, ember),
		                                    SLICE(q[0], q[1] + r * 0.4f, q[2], r * 0.92f, r * 0.92f, r * 0.92f, 1.0f, blister, ember),
		                                    SLICE(q[0], q[1] + r * 0.9f, q[2], r * 0.42f, r * 0.42f, r * 0.42f, 1.0f, blister, blister)};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->plain = true;
		Slop_Body(s, bubble, 3, 7, false, true);
	}
}

// Struck once: a bowl, still glowing.
internal void Slop_ShapeStruck(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {0, SLOP_TEX_HOT, {1.55f, 1.25f, 1.05f}, {0.86f, 0.42f, 0.36f}, SLOP_IRON_TRIM, SLOP_IRON_METAL, -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

// Twice: with a rim, and rivets.
internal void Slop_ShapeRimmed(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {SLOP_CUP_RIM, SLOP_TEX_IRON, {1.95f, 0.62f, 0.14f}, SLOP_IRON_HIGH, SLOP_IRON_TRIM, SLOP_IRON_METAL, -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

// Three times: ribs, and a collar.
internal void Slop_ShapeRibbed(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {SLOP_CUP_RIM | SLOP_CUP_RIBS, SLOP_TEX_IRON, SLOP_IRON_LOW, SLOP_IRON_HIGH, SLOP_IRON_TRIM, SLOP_IRON_METAL, -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

// Now what is that on top of it?
internal void Slop_ShapeStemmed(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {
	    SLOP_CUP_RIM | SLOP_CUP_RIBS | SLOP_CUP_FOOT, SLOP_TEX_IRON, SLOP_IRON_LOW, SLOP_IRON_HIGH, SLOP_IRON_TRIM, SLOP_IRON_METAL, -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

internal void Slop_ShapeOneArm(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {
	    SLOP_CUP_RIM | SLOP_CUP_RIBS | SLOP_CUP_FOOT | SLOP_CUP_ONE_ARM, SLOP_TEX_IRON, SLOP_IRON_LOW, SLOP_IRON_HIGH, SLOP_IRON_TRIM, SLOP_IRON_METAL, -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

internal void Slop_ShapeArmed(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {
	    SLOP_CUP_RIM | SLOP_CUP_RIBS | SLOP_CUP_FOOT | SLOP_CUP_ARMS, SLOP_TEX_IRON, SLOP_IRON_LOW, SLOP_IRON_HIGH, SLOP_IRON_TRIM, SLOP_IRON_METAL, -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

#define SLOP_GOLD_LOW   {1.30f, 1.12f, 0.84f}
#define SLOP_GOLD_HIGH  {1.54f, 1.40f, 1.10f}
#define SLOP_GOLD_TRIM  {1.17f, 0.98f, 0.46f}
#define SLOP_GOLD_METAL {1.10f, 0.78f, 0.22f}

internal void Slop_ShapeGilded(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {SLOP_CUP_RIM | SLOP_CUP_RIBS | SLOP_CUP_FOOT | SLOP_CUP_ARMS | SLOP_CUP_FACE,
	                              SLOP_TEX_GOLD,
	                              SLOP_GOLD_LOW,
	                              SLOP_GOLD_HIGH,
	                              SLOP_GOLD_TRIM,
	                              SLOP_GOLD_METAL,
	                              -1};
	(void)frame;
	Slop_CupOnItsHead(s, &l);
}

// Of course that is what it is.
internal void Slop_ShapeSlopCup(struct SlopSculpt *s, s32 frame)
{
	const struct SlopCupLook l = {SLOP_CUP_RIM | SLOP_CUP_RIBS | SLOP_CUP_FOOT | SLOP_CUP_ARMS | SLOP_CUP_FACE | SLOP_CUP_FULL,
	                              SLOP_TEX_GOLD,
	                              SLOP_GOLD_LOW,
	                              SLOP_GOLD_HIGH,
	                              SLOP_GOLD_TRIM,
	                              SLOP_GOLD_METAL,
	                              frame};
	Slop_Shade(s, 190.0f, 190.0f);
	Slop_Cup(s, &l);
}

// ------------------------------------------------------------------ the machines

// The presses. From bored, over drawn up, to down with its eyes shut.
internal void Slop_ShapePress(struct SlopSculpt *s, s32 frame)
{
	local_persist const float lids[SLOP_PRESS_FRAMES] = {0.46f, 0.08f, 0.14f, 0.92f, 0.60f}, under[SLOP_PRESS_FRAMES] = {0.22f, 0.10f, 0.12f, 0.62f, 0.30f},
	                          tall[SLOP_PRESS_FRAMES] = {1.0f, 1.05f, 1.08f, 0.86f, 0.98f}, fat[SLOP_PRESS_FRAMES] = {1.0f, 0.97f, 0.96f, 1.07f, 1.01f};
	const struct SlopRgb skin = s_slopEnamel, dark = s_slopEnamelDark, iron = {0.92f, 0.92f, 1.04f}, rust = {0.86f, 0.50f, 0.34f};
	const struct SlopRgb lid = {0.44f, 0.80f, 0.74f}, rim = {0.10f, 0.20f, 0.22f};
	const struct SlopPose root = s->pose;
	s->pose = Slop_Sized(s->pose, fat[frame], tall[frame], fat[frame]);
	const struct SlopSlice jaw[5] = {
	    SLICE(0.0f, 40.0f, 4.0f, 168.0f, 160.0f, 156.0f, 0.62f, s_slopSoot, s_slopSoot), SLICE(0.0f, 48.0f, 6.0f, 206.0f, 198.0f, 182.0f, 0.60f, rust, rust),
	    SLICE(0.0f, 60.0f, 6.0f, 216.0f, 210.0f, 188.0f, 0.60f, iron, iron), SLICE(0.0f, 104.0f, 6.0f, 216.0f, 210.0f, 188.0f, 0.60f, iron, iron),
	    SLICE(0.0f, 114.0f, 4.0f, 196.0f, 186.0f, 176.0f, 0.62f, rust, rust)};
	Slop_Brush(s, SLOP_TEX_HAZARD, 0.3f);
	Slop_Body(s, jaw, 5, 16, true, false);
	const struct SlopSlice head[8] = {
	    SLICE(0.0f, 110.0f, 4.0f, 194.0f, 184.0f, 176.0f, 0.62f, dark, dark),  SLICE(0.0f, 126.0f, 6.0f, 206.0f, 200.0f, 182.0f, 0.62f, skin, dark),
	    SLICE(0.0f, 164.0f, 6.0f, 200.0f, 192.0f, 180.0f, 0.62f, skin, dark),  SLICE(0.0f, 206.0f, 0.0f, 184.0f, 170.0f, 172.0f, 0.64f, skin, dark),
	    SLICE(0.0f, 250.0f, 2.0f, 186.0f, 178.0f, 172.0f, 0.66f, skin, dark),  SLICE(0.0f, 282.0f, -4.0f, 166.0f, 152.0f, 156.0f, 0.72f, skin, skin),
	    SLICE(0.0f, 304.0f, -6.0f, 118.0f, 104.0f, 110.0f, 0.85f, dark, skin), SLICE(0.0f, 310.0f, -6.0f, 74.0f, 68.0f, 68.0f, 1.0f, dark, dark)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, head, 8, 16, false, true);
	// It bites things into shape.
	for (s32 k = 0; k < 6; k++)
	{
		const float x = ((float)k - 2.5f) * 60.0f;
		Slop_Tooth(s, Slop_Joint(s->pose, x, 54.0f, 188.0f - 0.0009f * x * x, x * 0.09f, 0.0f, 5.0f * (Slop_Hash(k, 1, 731) - 0.5f)), 29.0f,
		           54.0f + 5.0f * Slop_Hash(k, 2, 731), 20.0f, SLOP_TOOTH_FRONT, (k == 1) ? 3 : ((k == 4) ? 2 : (k & 1)), true);
	}
	for (s32 k = 0; k < 6; k++)
	{
		const float side = (k < 3) ? 1.0f : -1.0f, z = 104.0f - 74.0f * (float)(k % 3);
		Slop_Tooth(s, Slop_Joint(s->pose, side * 194.0f, 54.0f, z, 90.0f * side, 0.0f, 0.0f), 31.0f, 50.0f, 20.0f, SLOP_TOOTH_BACK, k & 1, true);
	}
	Slop_Eye(s, Slop_Joint(s->pose, 76.0f, 200.0f, 158.0f, 8.0f, -10.0f, 0.0f), 54.0f, lids[frame], (frame == 3) ? 0.30f : 0.42f, under[frame], false, false,
	         lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -76.0f, 200.0f, 158.0f, -8.0f, -10.0f, 0.0f), 54.0f, lids[frame], (frame == 3) ? 0.30f : 0.42f, under[frame], true, false,
	         lid, rim);
	for (s32 side = -1; side <= 1; side += 2)
	{
		// Brows of yellow plate, that go up when it does.
		const float x = (float)side, up = (frame == 1) ? 16.0f : ((frame == 3) ? -20.0f : 0.0f);
		const struct SlopRib brow[4] = {{10.0f * x, 226.0f + up, 194.0f, 15.0f, 10.0f},
		                                {66.0f * x, 256.0f + up, 200.0f, 18.0f, 14.0f},
		                                {126.0f * x, 278.0f + up * 0.5f, 172.0f, 16.0f, 13.0f},
		                                {168.0f * x, 282.0f, 128.0f, 9.0f, 9.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 60.0f;
		Slop_Limb(s, brow, 4, 5, s_slopUp, s_slopYolk, Slop_Scale(s_slopYolk, 0.8f), true, true);
		// Hoses.
		const struct SlopRib hose[6] = {{150.0f * x, 250.0f, -96.0f, 17.0f, 17.0f},  {176.0f * x, 300.0f, -104.0f, 17.0f, 17.0f},
		                                {160.0f * x, 366.0f, -100.0f, 17.0f, 17.0f}, {116.0f * x, 416.0f, -80.0f, 17.0f, 17.0f},
		                                {80.0f * x, 470.0f, -50.0f, 17.0f, 17.0f},   {50.0f * x, 500.0f, -20.0f, 17.0f, 17.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		Slop_Limb(s, hose, 6, 6, Slop_V3(0.0f, 0.0f, 1.0f), s_slopSoot, Slop_Rgb(0.30f, 0.26f, 0.30f), false, false);
	}
	s->pose = root;
	// It slides into the beam above: so much of the rod is out. Another floor is right above that.
	local_persist const float rods[SLOP_PRESS_FRAMES] = {540.0f, 480.0f, 600.0f, 800.0f, 720.0f};
	const float neck = 306.0f * tall[frame], top = rods[frame], collar = SLOP_MIN(top - 60.0f, 480.0f);
	const struct SlopSlice rod[7] = {SLICE(0.0f, neck - 6.0f, -6.0f, 72.0f, 72.0f, 72.0f, 1.0f, s_slopRodDark, s_slopRodDark),
	                                 SLICE(0.0f, neck + 14.0f, -6.0f, 72.0f, 72.0f, 72.0f, 1.0f, s_slopRod, s_slopRodDark),
	                                 SLICE(0.0f, neck + 20.0f, -6.0f, 52.0f, 52.0f, 52.0f, 1.0f, s_slopRod, s_slopRodDark),
	                                 SLICE(0.0f, collar, -6.0f, 52.0f, 52.0f, 52.0f, 1.0f, s_slopRod, s_slopRodDark),
	                                 SLICE(0.0f, collar + 8.0f, -6.0f, 78.0f, 78.0f, 78.0f, 1.0f, s_slopYolk, s_slopYolk),
	                                 SLICE(0.0f, collar + 40.0f, -6.0f, 78.0f, 78.0f, 78.0f, 1.0f, s_slopYolk, s_slopYolk),
	                                 SLICE(0.0f, top, -6.0f, 66.0f, 66.0f, 66.0f, 1.0f, s_slopRod, s_slopRodDark)};
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	Slop_Body(s, rod, 7, 10, false, false);
}

// Hangs over the mould with its mouth full. The bucket is its lower jaw.
internal void Slop_ShapeLadle(struct SlopSculpt *s, s32 frame)
{
	local_persist const float tips[SLOP_LADLE_FRAMES] = {-74.0f, -70.0f, -62.0f, -40.0f, -16.0f, 0.0f},
	                          lids[SLOP_LADLE_FRAMES] = {0.84f, 0.76f, 0.40f, 0.16f, 0.28f, 0.42f};
	const b32 pours = frame < 2;
	const struct SlopRgb skin = s_slopEnamel, dark = s_slopEnamelDark, iron = {0.92f, 0.86f, 0.92f}, burnt = {0.60f, 0.34f, 0.28f}, hot = {1.70f, 1.40f, 1.10f},
	                     warm = {1.30f, 0.92f, 0.74f}, lid = {0.44f, 0.80f, 0.74f}, rim = {0.10f, 0.20f, 0.22f};
	const struct SlopPose root = s->pose;
	// Upper jaw, eyes and all.
	const struct SlopSlice head[6] = {
	    SLICE(0.0f, 596.0f, 10.0f, 98.0f, 72.0f, 74.0f, 0.75f, dark, dark), SLICE(0.0f, 606.0f, 10.0f, 122.0f, 92.0f, 84.0f, 0.70f, skin, dark),
	    SLICE(0.0f, 640.0f, 8.0f, 126.0f, 92.0f, 88.0f, 0.70f, skin, dark), SLICE(0.0f, 690.0f, 4.0f, 114.0f, 82.0f, 82.0f, 0.75f, skin, dark),
	    SLICE(0.0f, 716.0f, 0.0f, 78.0f, 56.0f, 60.0f, 0.85f, skin, skin),  SLICE(0.0f, 724.0f, 0.0f, 40.0f, 34.0f, 34.0f, 1.0f, dark, dark)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, head, 6, 14, true, true);
	for (s32 k = 0; k < 4; k++)
	{
		const float x = ((float)k - 1.5f) * 42.0f;
		Slop_Tooth(s, Slop_Joint(s->pose, x, 602.0f, 84.0f - 0.0016f * x * x, x * 0.12f, 0.0f, 6.0f * (Slop_Hash(k, 1, 733) - 0.5f)), 20.0f, 44.0f, 13.0f,
		           SLOP_TOOTH_FRONT, k & 3, true);
	}
	Slop_Eye(s, Slop_Joint(s->pose, 48.0f, 662.0f, 66.0f, 8.0f, -14.0f, 0.0f), 40.0f, lids[frame], -0.12f, 0.26f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -48.0f, 662.0f, 66.0f, -8.0f, -14.0f, 0.0f), 40.0f, lids[frame], -0.12f, 0.26f, true, false, lid, rim);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib yoke[5] = {{100.0f * x, 640.0f, -6.0f, 22.0f, 22.0f},
		                                {150.0f * x, 624.0f, -6.0f, 20.0f, 20.0f},
		                                {174.0f * x, 580.0f, -4.0f, 19.0f, 19.0f},
		                                {174.0f * x, 530.0f, 0.0f, 19.0f, 19.0f},
		                                {172.0f * x, 488.0f, 0.0f, 26.0f, 26.0f}};
		Slop_Brush(s, SLOP_TEX_HAZARD, 0.2f);
		Slop_Limb(s, yoke, 5, 6, Slop_V3(0.0f, 0.0f, 1.0f), s_slopRod, s_slopRod, false, true);
	}
	Slop_Rod(s, 720.0f, 1050.0f, 20.0f, 0.4f);

	// The bucket swings on its yoke.
	s->pose = Slop_Joint(s->pose, 0.0f, 500.0f, 0.0f, 0.0f, tips[frame], 0.0f);
	const struct SlopSlice pail[7] = {
	    SLICE(0.0f, -170.0f, 0.0f, 72.0f, 72.0f, 72.0f, 1.0f, burnt, burnt), SLICE(0.0f, -158.0f, 0.0f, 100.0f, 100.0f, 100.0f, 1.0f, burnt, burnt),
	    SLICE(0.0f, -90.0f, 0.0f, 122.0f, 122.0f, 122.0f, 1.0f, iron, iron), SLICE(0.0f, -20.0f, 2.0f, 134.0f, 136.0f, 134.0f, 1.0f, iron, iron),
	    SLICE(0.0f, 0.0f, 3.0f, 146.0f, 150.0f, 146.0f, 1.0f, iron, iron),   SLICE(0.0f, 22.0f, 6.0f, 146.0f, 158.0f, 146.0f, 1.0f, burnt, burnt),
	    SLICE(0.0f, 30.0f, 8.0f, 142.0f, 164.0f, 142.0f, 1.0f, burnt, burnt)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, pail, 7, 14, true, false);
	Slop_Disc(s, 14.0f, 144.0f, 8.0f, 14, SLOP_TEX_HOT, hot, warm);
	for (s32 k = 0; k < 5; k++)
	{
		const float turn = ((float)k - 2.0f) * 0.31f;
		Slop_Tooth(
		    s, Slop_Joint(s->pose, sinf(turn) * 144.0f, 22.0f, 8.0f + cosf(turn) * 146.0f, turn * 57.3f, 0.0f, 180.0f + 8.0f * (Slop_Hash(k, 3, 733) - 0.5f)),
		    20.0f, (k == 3) ? 26.0f : 40.0f, 13.0f, (k == 0) || (k == 4) ? SLOP_TOOTH_EYE : SLOP_TOOTH_FRONT, k & 3, true);
	}
	s->pose = root;

	// What comes out of it.
	local_persist const float fall[7][4] = {{0.0f, 412.0f, 92.0f, 74.0f},  {0.0f, 376.0f, 150.0f, 62.0f}, {0.0f, 330.0f, 176.0f, 44.0f},
	                                        {0.0f, 260.0f, 186.0f, 34.0f}, {0.0f, 180.0f, 188.0f, 30.0f}, {0.0f, 110.0f, 188.0f, 36.0f},
	                                        {0.0f, 66.0f, 188.0f, 66.0f}};
	struct SlopRib run[7];
	for (s32 i = 0; i < 7; i++)
	{
		const float wide = (i < 2) ? 18.0f : fall[i][3] * 0.8f, sway = (frame == 1) ? 7.0f * sinf((float)i * 1.7f) : 0.0f;
		run[i] = pours ? Slop_RibAt(Slop_V3(sway, fall[i][1], fall[i][2]), fall[i][3], wide) : Slop_RibAt(Slop_V3(0.0f, 470.0f - (float)i, 0.0f), 0.1f, 0.1f);
	}
	Slop_Brush(s, SLOP_TEX_HOT, 0.0f);
	s->plain = true;
	Slop_Limb(s, run, 7, 7, Slop_V3(0.0f, 0.3f, 1.0f), hot, hot, true, true);
}

// ------------------------------------------------------------------ heads

// Its pose is where a neck ends.
internal void Slop_TinHead(struct SlopSculpt *s)
{
	const struct SlopRgb tin = {1.30f, 1.32f, 1.36f}, dull = {0.80f, 0.86f, 0.98f}, rust = {0.92f, 0.52f, 0.32f}, brass = {1.12f, 0.80f, 0.30f},
	                     lid = {0.60f, 0.62f, 0.72f}, rim = {0.20f, 0.20f, 0.26f};
	const struct SlopPose back = s->pose;
	const struct SlopSlice pail[8] = {
	    SLICE(0.0f, -24.0f, 0.0f, 34.0f, 32.0f, 32.0f, 1.0f, rust, rust), SLICE(0.0f, -20.0f, 0.0f, 48.0f, 45.0f, 44.0f, 1.0f, rust, rust),
	    SLICE(0.0f, -13.0f, 0.0f, 48.0f, 45.0f, 44.0f, 1.0f, tin, dull),  SLICE(0.0f, -10.0f, 0.0f, 43.0f, 41.0f, 40.0f, 1.0f, tin, dull),
	    SLICE(0.0f, 26.0f, 0.0f, 40.0f, 38.0f, 37.0f, 1.0f, tin, dull),   SLICE(0.0f, 60.0f, 0.0f, 35.0f, 33.0f, 32.0f, 1.0f, tin, dull),
	    SLICE(0.0f, 68.0f, 0.0f, 27.0f, 26.0f, 26.0f, 1.0f, dull, dull),  SLICE(0.0f, 70.0f, 0.0f, 9.0f, 9.0f, 9.0f, 1.0f, dull, dull)};
	Slop_Brush(s, SLOP_TEX_TIN, 0.25f);
	Slop_CastBody(s, pail, 8, 12, true, true);
	Slop_Eye(s, Slop_Joint(s->pose, 18.0f, 32.0f, 25.0f, 8.0f, 0.0f, 0.0f), 18.0f, 0.16f, -0.35f, 0.12f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -18.0f, 32.0f, 25.0f, -8.0f, 0.0f, 0.0f), 16.0f, 0.16f, -0.35f, 0.12f, true, false, lid, rim);
	// Somebody welded his teeth in.
	struct SlopCorner grin[2][5];
	const struct SlopRgb white = {1.36f, 1.34f, 1.28f};
	for (s32 i = 0; i < 5; i++)
	{
		const float t = (float)i / 4.0f, turn = (t - 0.5f) * 1.3f;
		grin[0][i] = Slop_Corner(Slop_V3(-sinf(turn) * 44.0f, 8.0f, cosf(turn) * 42.0f), white, t, 0.02f);
		grin[1][i] = Slop_Corner(Slop_V3(-sinf(turn) * 46.0f, -7.0f, cosf(turn) * 43.5f), white, t, 0.98f);
	}
	Slop_Brush(s, SLOP_TEX_TEETH, 0.0f);
	s->plain = true;
	s->lift = 14.0f;
	for (s32 i = 0; i < 4; i++)
	{
		Slop_Four(s, &grin[0][i], &grin[0][i + 1], &grin[1][i], &grin[1][i + 1], Slop_V3(0.0f, 0.0f, 1.0f), false);
	}
	for (s32 side = -1; side <= 1; side += 2)
	{
		// Ears off something bigger.
		const float x = (float)side;
		const struct SlopRib ear[4] = {{34.0f * x, 22.0f, 0.0f, 12.0f, 12.0f},
		                               {46.0f * x, 22.0f, 0.0f, 12.0f, 12.0f},
		                               {47.0f * x, 22.0f, 0.0f, 18.0f, 18.0f},
		                               {55.0f * x, 22.0f, 0.0f, 17.0f, 17.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, ear, 4, 6, s_slopUp, brass, brass, false, true);
	}
	const struct SlopRib aerial[4] = {
	    {0.0f, 68.0f, -4.0f, 4.0f, 4.0f}, {3.0f, 86.0f, -8.0f, 3.0f, 3.0f}, {-4.0f, 100.0f, -10.0f, 3.0f, 3.0f}, {2.0f, 114.0f, -12.0f, 3.0f, 3.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Limb(s, aerial, 4, 4, Slop_V3(0.0f, 0.0f, 1.0f), dull, dull, false, false);
	const struct SlopRgb bulb = {1.17f, 0.24f, 0.14f};
	const struct SlopSlice ball[4] = {
	    SLICE(2.0f, 110.0f, -12.0f, 6.0f, 6.0f, 6.0f, 1.0f, bulb, bulb), SLICE(2.0f, 118.0f, -12.0f, 11.0f, 11.0f, 11.0f, 1.0f, bulb, bulb),
	    SLICE(2.0f, 126.0f, -12.0f, 9.0f, 9.0f, 9.0f, 1.0f, bulb, bulb), SLICE(2.0f, 130.0f, -12.0f, 3.0f, 3.0f, 3.0f, 1.0f, bulb, bulb)};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	Slop_Body(s, ball, 4, 6, false, true);
	s->pose = back;
}

// ------------------------------------------------------------------ buckets

#define SLOP_HEAD_SIZE     1.22f // on workers
#define SLOP_BUCKET_HIGH   125.0f
#define SLOP_BUCKET_WIDE   63.0f // at the rim
#define SLOP_BUCKET_PIVOT  62.0f
#define SLOP_BUCKET_HUB    178.0f
#define SLOP_BUCKET_FRAMES 4 // upright, tipping, on its head, and gone
#define SLOP_WORN_FRAMES   6 // for as long as it drips
#define SLOP_TEST_FRAMES   4
#define SLOP_TEST_SIZE     0.42f

global_variable const struct SlopRgb s_slopWet = {0.56f, 1.30f, 0.18f}, s_slopThick = {0.24f, 0.86f, 0.10f};

// Stands at the origin.
internal void Slop_Bucket(struct SlopSculpt *s, b32 full)
{
	const struct SlopRgb tin = {1.30f, 1.32f, 1.36f}, dull = {0.80f, 0.86f, 0.98f}, rust = {0.80f, 0.46f, 0.30f}, dark = {0.10f, 0.12f, 0.10f};
	const struct SlopSlice pail[8] = {
	    SLICE(0.0f, 0.0f, 0.0f, 38.0f, 38.0f, 38.0f, 1.0f, rust, rust),  SLICE(0.0f, 4.0f, 0.0f, 44.0f, 44.0f, 44.0f, 1.0f, rust, rust),
	    SLICE(0.0f, 12.0f, 0.0f, 43.0f, 43.0f, 43.0f, 1.0f, tin, dull),  SLICE(0.0f, 72.0f, 0.0f, 52.0f, 52.0f, 52.0f, 1.0f, tin, dull),
	    SLICE(0.0f, 77.0f, 0.0f, 56.0f, 56.0f, 56.0f, 1.0f, dull, dull), SLICE(0.0f, 82.0f, 0.0f, 53.0f, 53.0f, 53.0f, 1.0f, tin, dull),
	    SLICE(0.0f, 115.0f, 0.0f, 58.0f, 58.0f, 58.0f, 1.0f, tin, dull), SLICE(0.0f, SLOP_BUCKET_HIGH, 0.0f, 59.0f, 59.0f, 59.0f, 1.0f, tin, dull)};
	Slop_Brush(s, SLOP_TEX_TIN, 0.2f);
	Slop_CastBody(s, pail, 8, 14, true, false);
	Slop_Hoop(s, SLOP_BUCKET_HIGH, SLOP_BUCKET_WIDE - 3.0f, 5.0f, 5.0f, 4, SLOP_FLAT, s_slopRod, 8.0f);
	Slop_Hoop(s, 44.0f, 48.5f, 3.0f, 13.0f, 4, SLOP_FLAT, s_slopYolk, 10.0f);
	Slop_Disc(s, SLOP_BUCKET_HIGH - 6.0f, 58.0f, full ? 14.0f : 0.5f, 12, full ? SLOP_TEX_SLOP : SLOP_FLAT, full ? Slop_Rgb(1.40f, 1.46f, 1.16f) : dark,
	          full ? Slop_Rgb(1.10f, 1.24f, 0.90f) : dark);
}

// Over somebody's head, its rim at the origin: what was in it still comes out.
internal void Slop_BucketOver(struct SlopSculpt *s, s32 frame, s32 drips)
{
	const struct SlopPose root = s->pose;
	s->pose = Slop_Joint(s->pose, 0.0f, SLOP_BUCKET_HIGH, 0.0f, 0.0f, 0.0f, 180.0f);
	Slop_Bucket(s, false);
	// Its handle, under the chin.
	struct SlopRib strap[7];
	for (s32 i = 0; i < 7; i++)
	{
		const float a = (float)i / 6.0f * 3.1415927f;
		strap[i] = Slop_RibAt(Slop_V3(cosf(a) * 63.0f, 112.0f + sinf(a) * 74.0f, -22.0f * sinf(a)), 3.4f, 3.4f);
	}
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, strap, 7, 4, Slop_V3(0.0f, 0.0f, 1.0f), s_slopRodDark, s_slopRodDark, false, false);
	s->pose = root;
	Slop_Hoop(s, 0.0f, SLOP_BUCKET_WIDE - 1.0f, 9.0f, 7.0f, 5, SLOP_FLAT, s_slopWet, 26.0f);
	for (s32 k = 0; k < drips; k++)
	{
		const float turn = ((float)k + 0.4f * Slop_Hash(k, 1, 741)) / (float)drips * 6.2831853f;
		const struct SlopV3 out = {sinf(turn), 0.0f, cosf(turn)};
		const float at = fmodf((float)frame / SLOP_WORN_FRAMES + (float)k * 0.382f, 1.0f), grown = SLOP_MIN(at / 0.7f, 1.0f);
		const float back = Slop_Clamp((at - 0.7f) / 0.3f, 0.0f, 1.0f), most = 26.0f + 26.0f * Slop_Hash(k, 2, 741);
		const float low = 12.0f + most * grown * (1.0f - 0.75f * back), far = SLOP_BUCKET_WIDE + 3.0f;
		const struct SlopRib run[4] = {
		    Slop_RibAt(Slop_V3(out.x * far, 9.0f, out.z * far), 15.0f, 6.0f), Slop_RibAt(Slop_V3(out.x * far, -4.0f, out.z * far), 11.0f, 6.0f),
		    Slop_RibAt(Slop_V3(out.x * far, -low * 0.62f, out.z * far), 6.0f, 5.0f), Slop_RibAt(Slop_V3(out.x * far, -low, out.z * far), 7.5f, 7.0f)};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->plain = true;
		Slop_Limb(s, run, 4, 5, out, s_slopWet, s_slopThick, false, true);
		// And a drop that is on its way.
		const float size = (back > 0.0f) ? 6.0f : 0.05f, y = -(12.0f + most + 60.0f * back);
		const struct SlopSlice drop[4] = {SLICE(out.x * far, y - size, out.z * far, size * 0.6f, size * 0.6f, size * 0.6f, 1.0f, s_slopThick, s_slopThick),
		                                  SLICE(out.x * far, y, out.z * far, size, size, size, 1.0f, s_slopWet, s_slopWet),
		                                  SLICE(out.x * far, y + size, out.z * far, size * 0.7f, size * 0.7f, size * 0.7f, 1.0f, s_slopWet, s_slopWet),
		                                  SLICE(out.x * far, y + size * 2.2f, out.z * far, size * 0.1f, size * 0.1f, size * 0.1f, 1.0f, s_slopWet, s_slopWet)};
		Slop_Body(s, drop, 4, 5, true, true);
	}
	for (s32 k = 0; k < 4; k++)
	{
		// What splashed up its side.
		local_persist const float at[4][3] = {{0.5f, 46.0f, 13.0f}, {2.3f, 66.0f, 10.0f}, {3.7f, 38.0f, 14.0f}, {5.3f, 58.0f, 11.0f}};
		const struct SlopV3 out = {sinf(at[k][0]), 0.0f, cosf(at[k][0])};
		const float high = at[k][1], wide = at[k][2], far = 61.0f - high * 0.13f;
		const struct SlopRib run[4] = {Slop_RibAt(Slop_V3(out.x * 62.0f, 2.0f, out.z * 62.0f), wide * 1.4f, 5.0f),
		                               Slop_RibAt(Slop_V3(out.x * 61.0f, high * 0.45f, out.z * 61.0f), wide * 0.8f, 5.0f),
		                               Slop_RibAt(Slop_V3(out.x * far, high * 0.85f, out.z * far), wide, 6.0f),
		                               Slop_RibAt(Slop_V3(out.x * far, high * 1.10f, out.z * far), wide * 0.5f, 4.0f)};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->lift = 16.0f;
		Slop_Limb(s, run, 4, 5, out, s_slopWet, s_slopThick, false, true);
	}
}

// On a kart it goes by the rules for TNT, which is drawn at half its size.
internal void Slop_ShapeWornBucket(struct SlopSculpt *s, s32 frame)
{
	s->pose = Slop_Sized(Slop_Joint(s->pose, 0.0f, 4.0f, 0.0f, 0.0f, -5.0f, 6.0f), 2.05f, 2.05f, 2.05f);
	Slop_BucketOver(s, frame, 9);
}

// A fork with a bucket in it, that tips it towards +z. Its origin is where the rim ends
// up when it stands on its head.
internal void Slop_ShapeBucketHand(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		DROPS = 6
	};
	local_persist const float tip[SLOP_BUCKET_FRAMES] = {0.0f, -104.0f, -180.0f, -180.0f};
	local_persist const float fall[2][DROPS][4] = {{{44.0f, 50.0f, 42.0f, 20.0f},
	                                                {14.0f, 66.0f, 38.0f, 20.0f},
	                                                {-14.0f, 72.0f, 27.0f, 16.0f},
	                                                {-46.0f, 74.0f, 19.0f, 14.0f},
	                                                {-76.0f, 75.0f, 16.0f, 13.0f},
	                                                {-100.0f, 75.0f, 20.0f, 15.0f}},
	                                               {{16.0f, 0.0f, 55.0f, 55.0f},
	                                                {2.0f, 0.0f, 51.0f, 51.0f},
	                                                {-20.0f, 3.0f, 37.0f, 37.0f},
	                                                {-46.0f, -2.0f, 25.0f, 25.0f},
	                                                {-68.0f, 2.0f, 21.0f, 21.0f},
	                                                {-82.0f, 0.0f, 26.0f, 26.0f}}};
	const b32 full = frame == 0, gone = frame == 3, pours = (frame == 1) || (frame == 2);
	const struct SlopPose root = s->pose;
	const float size = gone ? 0.002f : 1.0f;
	s->pose = Slop_Joint(Slop_Joint(root, 0.0f, SLOP_BUCKET_PIVOT, 0.0f, 0.0f, tip[frame], 0.0f), 0.0f, -SLOP_BUCKET_PIVOT * size, 0.0f, 0.0f, 0.0f, 0.0f);
	s->pose = Slop_Sized(s->pose, size, size, size);
	Slop_Bucket(s, full);
	s->pose = root;
	struct SlopRib run[DROPS];
	for (s32 i = 0; i < DROPS; i++)
	{
		const float *q = fall[(frame == 1) ? 0 : 1][i];
		run[i] = pours ? Slop_RibAt(Slop_V3(2.0f * sinf((float)i * 1.7f), q[0], q[1]), q[2], q[3])
		               : Slop_RibAt(Slop_V3(0.0f, SLOP_BUCKET_PIVOT + (float)i * 0.1f, 0.0f), 0.05f, 0.05f);
	}
	Slop_Brush(s, SLOP_TEX_SLOP, 0.0f);
	s->plain = true;
	Slop_Limb(s, run, DROPS, 8, Slop_V3(0.0f, 0.3f, 1.0f), Slop_Rgb(1.36f, 1.46f, 1.10f), Slop_Rgb(1.10f, 1.24f, 0.86f), true, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib arm[5] = {{26.0f * x, SLOP_BUCKET_HUB, 0.0f, 13.0f, 13.0f},
		                               {66.0f * x, SLOP_BUCKET_HUB - 6.0f, 0.0f, 11.0f, 11.0f},
		                               {82.0f * x, 146.0f, 0.0f, 11.0f, 11.0f},
		                               {82.0f * x, 100.0f, 0.0f, 9.0f, 9.0f},
		                               {76.0f * x, SLOP_BUCKET_PIVOT, 0.0f, 13.0f, 13.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.25f);
		Slop_Limb(s, arm, 5, 6, Slop_V3(0.0f, 0.0f, 1.0f), s_slopEnamel, s_slopEnamelDark, false, true);
		const struct SlopRib pin[3] = {{46.0f * x, SLOP_BUCKET_PIVOT, 0.0f, 7.0f, 7.0f},
		                               {88.0f * x, SLOP_BUCKET_PIVOT, 0.0f, 8.0f, 8.0f},
		                               {94.0f * x, SLOP_BUCKET_PIVOT, 0.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, pin, 3, 6, s_slopUp, s_slopYolk, Slop_Scale(s_slopYolk, 0.7f), false, true);
	}
	const struct SlopSlice body[6] = {SLICE(0.0f, SLOP_BUCKET_HUB - 20.0f, 0.0f, 24.0f, 24.0f, 24.0f, 1.0f, s_slopSoot, s_slopSoot),
	                                  SLICE(0.0f, SLOP_BUCKET_HUB - 14.0f, 0.0f, 40.0f, 40.0f, 40.0f, 1.0f, s_slopRodDark, s_slopRodDark),
	                                  SLICE(0.0f, SLOP_BUCKET_HUB + 4.0f, 0.0f, 44.0f, 44.0f, 44.0f, 1.0f, s_slopEnamel, s_slopEnamelDark),
	                                  SLICE(0.0f, SLOP_BUCKET_HUB + 26.0f, 0.0f, 37.0f, 37.0f, 37.0f, 1.0f, s_slopEnamel, s_slopEnamelDark),
	                                  SLICE(0.0f, SLOP_BUCKET_HUB + 40.0f, 0.0f, 25.0f, 25.0f, 25.0f, 1.0f, s_slopEnamel, s_slopEnamelDark),
	                                  SLICE(0.0f, SLOP_BUCKET_HUB + 44.0f, 0.0f, 14.0f, 14.0f, 14.0f, 1.0f, s_slopRodDark, s_slopRodDark)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, body, 6, 12, true, true);
	const struct SlopRgb lid = {0.44f, 0.80f, 0.74f}, rim = {0.10f, 0.20f, 0.22f};
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Eye(s, Slop_Joint(s->pose, 18.0f * (float)side, SLOP_BUCKET_HUB + 20.0f, 36.0f, 0.0f, -14.0f, 0.0f), 18.0f, full ? 0.34f : 0.10f, -0.20f, 0.12f,
		         side < 0, true, lid, rim);
	}
	Slop_Rod(s, SLOP_BUCKET_HUB + 38.0f, 900.0f, 13.0f, 0.35f);
}

// ------------------------------------------------------------------ does it leak?

// A cup without arms in a sling that rolls along a rail. Wet: it does leak.
internal void Slop_TestCup(struct SlopSculpt *s, b32 wet, s32 frame)
{
	const struct SlopCupLook l = {SLOP_CUP_RIM | SLOP_CUP_RIBS | SLOP_CUP_FOOT | (wet ? SLOP_CUP_FULL : 0),
	                              SLOP_TEX_IRON,
	                              SLOP_IRON_LOW,
	                              SLOP_IRON_HIGH,
	                              SLOP_IRON_TRIM,
	                              SLOP_IRON_METAL,
	                              -1};
	const struct SlopPose root = s->pose;
	s->pose = Slop_Sized(s->pose, SLOP_TEST_SIZE, SLOP_TEST_SIZE, SLOP_TEST_SIZE);
	Slop_Cup(s, &l);
	s->pose = root;
	Slop_Hoop(s, 154.0f, 82.0f, 6.0f, 6.0f, 4, SLOP_FLAT, s_slopYolk, 12.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib rod[5] = {{88.0f * x, 150.0f, 0.0f, 7.0f, 7.0f},
		                               {92.0f * x, 190.0f, 0.0f, 5.0f, 5.0f},
		                               {88.0f * x, 236.0f, 0.0f, 5.0f, 5.0f},
		                               {56.0f * x, 266.0f, 0.0f, 6.0f, 6.0f},
		                               {8.0f * x, 278.0f, 0.0f, 8.0f, 8.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, rod, 5, 5, Slop_V3(0.0f, 0.0f, 1.0f), s_slopRod, s_slopRodDark, true, true);
	}
	const struct SlopSlice wheel[4] = {SLICE(0.0f, 270.0f, 0.0f, 16.0f, 16.0f, 16.0f, 1.0f, s_slopEnamelDark, s_slopEnamelDark),
	                                   SLICE(0.0f, 280.0f, 0.0f, 26.0f, 22.0f, 22.0f, 0.8f, s_slopEnamel, s_slopEnamelDark),
	                                   SLICE(0.0f, SLOP_RAIL_OVER + 10.0f, 0.0f, 26.0f, 22.0f, 22.0f, 0.8f, s_slopEnamel, s_slopEnamelDark),
	                                   SLICE(0.0f, SLOP_RAIL_OVER + 20.0f, 0.0f, 16.0f, 12.0f, 12.0f, 0.9f, s_slopEnamelDark, s_slopEnamelDark)};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Body(s, wheel, 4, 8, true, true);
	for (s32 k = 0; wet && (k < 4); k++)
	{
		// In a thin jet, out of every rivet that is not one.
		local_persist const float at[4][3] = {{0.30f, 118.0f, 74.0f}, {-0.85f, 98.0f, 54.0f}, {1.45f, 132.0f, 62.0f}, {3.30f, 112.0f, 70.0f}};
		const struct SlopV3 out = {sinf(at[k][0]), 0.0f, cosf(at[k][0])};
		const float beat = 0.85f + 0.22f * sinf(((float)frame / SLOP_TEST_FRAMES + (float)k * 0.31f) * 6.2831853f), start = 40.0f + 0.26f * at[k][1];
		struct SlopRib jet[6];
		for (s32 i = 0; i < 6; i++)
		{
			const float t = (float)i / 5.0f, far = start + at[k][2] * t * beat, y = at[k][1] + 14.0f * t - 190.0f * t * t;
			const float fat = 4.4f + 1.4f * sinf((float)(i + frame * 2) * 1.9f + (float)k);
			jet[i] = Slop_RibAt(Slop_V3(out.x * far, y, out.z * far), fat, fat);
		}
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->plain = true;
		Slop_Limb(s, jet, 6, 5, Slop_V3(out.z, 0.0f, -out.x), s_slopWet, s_slopThick, true, true);
	}
}

internal void Slop_ShapeTestCup(struct SlopSculpt *s, s32 frame)
{
	Slop_TestCup(s, false, frame);
}

internal void Slop_ShapeLeakyCup(struct SlopSculpt *s, s32 frame)
{
	Slop_TestCup(s, true, frame);
}

// ------------------------------------------------------------------ the staff

enum
{
	SLOP_WORKER_BUSY,
	SLOP_WORKER_BUCKET,
};

// At work, and with a bucket over the head.
internal void Slop_Worker(struct SlopSculpt *s, s32 frame, s32 how)
{
	const float a = (float)frame / SLOP_WORKER_FRAMES * 6.2831853f, swing = sinf(a);
	const struct SlopRgb tin = {1.24f, 1.26f, 1.30f}, dull = {0.80f, 0.84f, 0.96f}, blue = {0.34f, 0.52f, 0.98f}, navy = {0.18f, 0.28f, 0.60f},
	                     boot = {0.66f, 0.36f, 0.20f}, sole = {0.18f, 0.13f, 0.14f}, glove = {1.12f, 0.98f, 0.62f}, green = {0.46f, 1.17f, 0.24f},
	                     deep = {0.14f, 0.52f, 0.12f};
	const struct SlopPose root = s->pose;
	Slop_Shade(s, 80.0f, 76.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side, knock = (how == SLOP_WORKER_BUCKET) ? 7.0f * swing : 0.0f;
		const struct SlopRib leg[5] = {{24.0f * x, 92.0f, 0.0f, 20.0f, 21.0f},
		                               {27.0f * x, 72.0f, 0.0f, 21.0f, 21.0f},
		                               {(27.0f + knock) * x, 52.0f, 5.0f, 18.0f, 18.0f},
		                               {28.0f * x, 34.0f, 0.0f, 20.0f, 20.0f},
		                               {28.0f * x, 22.0f, 0.0f, 23.0f, 23.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, leg, 5, 7, Slop_V3(0.0f, 0.0f, 1.0f), blue, navy, false, true);
		const struct SlopSlice shoe[5] = {
		    SLICE(28.0f * x, 13.0f, -20.0f, 15.0f, 13.0f, 12.0f, 0.85f, sole, boot), SLICE(29.0f * x, 14.0f, 0.0f, 19.0f, 14.0f, 16.0f, 0.85f, sole, boot),
		    SLICE(32.0f * x, 13.0f, 28.0f, 23.0f, 13.0f, 15.0f, 0.85f, sole, boot), SLICE(33.0f * x, 11.0f, 45.0f, 19.0f, 11.0f, 11.0f, 0.90f, sole, boot),
		    SLICE(33.0f * x, 8.0f, 53.0f, 9.0f, 7.0f, 5.0f, 1.0f, sole, boot)};
		Slop_Brush(s, SLOP_FLAT, 0.25f);
		Slop_Body(s, shoe, 5, 8, true, true);
	}
	s->pose = Slop_Joint(s->pose, 0.0f, 1.5f * fabsf(swing), 0.0f, 0.0f, 0.0f, 3.0f * swing);
	// A boiler in dungarees.
	const struct SlopSlice pants[4] = {
	    SLICE(0.0f, 78.0f, 0.0f, 40.0f, 34.0f, 36.0f, 0.9f, navy, navy), SLICE(0.0f, 88.0f, 1.0f, 58.0f, 52.0f, 50.0f, 0.95f, blue, navy),
	    SLICE(0.0f, 112.0f, 4.0f, 66.0f, 62.0f, 54.0f, 1.0f, blue, blue), SLICE(0.0f, 124.0f, 4.0f, 67.0f, 63.0f, 55.0f, 1.0f, blue, blue)};
	Slop_Brush(s, SLOP_FLAT, 0.15f);
	Slop_Body(s, pants, 4, 12, true, false);
	const struct SlopSlice trunk[7] = {SLICE(0.0f, 120.0f, 4.0f, 63.0f, 59.0f, 52.0f, 1.0f, dull, dull),
	                                   SLICE(0.0f, 146.0f, 2.0f, 60.0f, 54.0f, 50.0f, 1.0f, tin, dull),
	                                   SLICE(0.0f, 166.0f, 0.0f, 50.0f, 42.0f, 42.0f, 1.0f, tin, dull),
	                                   SLICE(0.0f, 176.0f, 0.0f, 34.0f, 30.0f, 30.0f, 1.0f, dull, dull),
	                                   SLICE(0.0f, 178.0f, 0.0f, 25.0f, 25.0f, 25.0f, 1.0f, s_slopRodDark, s_slopRodDark),
	                                   SLICE(0.0f, 188.0f, 0.0f, 25.0f, 25.0f, 25.0f, 1.0f, s_slopRod, s_slopRod),
	                                   SLICE(0.0f, 190.0f, 0.0f, 12.0f, 12.0f, 12.0f, 1.0f, s_slopSoot, s_slopSoot)};
	Slop_Brush(s, SLOP_TEX_TIN, 0.2f);
	Slop_CastBody(s, trunk, 7, 12, false, true);
	// The bib, and a window to see what is left in there.
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	s->lift = 10.0f;
	Slop_Panel(s, Slop_V3(-34.0f, 158.0f, 46.0f), Slop_V3(34.0f, 158.0f, 46.0f), Slop_V3(-40.0f, 118.0f, 62.0f), Slop_V3(40.0f, 118.0f, 62.0f),
	           Slop_V3(0.0f, 0.0f, 1.0f), blue, blue);
	struct SlopCorner pane[9];
	for (s32 i = 0; i < 8; i++)
	{
		const float t = (float)i / 8.0f * 6.2831853f, y = 134.0f + cosf(t) * 17.0f;
		pane[i] = Slop_Corner(Slop_V3(sinf(t) * 20.0f, y, 66.0f - (y - 118.0f) * 0.38f), (cosf(t) > 0.1f) ? deep : green, 0.0f, 0.0f);
	}
	pane[8] = Slop_Corner(Slop_V3(0.0f, 134.0f, 62.0f), green, 0.0f, 0.0f);
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->plain = true;
	s->lift = 22.0f;
	for (s32 i = 0; i < 8; i++)
	{
		Slop_Three(s, &pane[8], &pane[i], &pane[(i + 1) & 7], Slop_V3(0.0f, 0.0f, 1.0f));
	}
	for (s32 side = -1; side <= 1; side += 2)
	{
		// At work, or trying to get it off.
		const float x = (float)side, beat = sinf(a + (float)side * 0.9f);
		struct SlopV3 elbow, wrist;
		float pitch, yaw, fist;
		if (how == SLOP_WORKER_BUSY)
		{
			elbow = Slop_V3(86.0f * x, 122.0f + 6.0f * beat, 14.0f);
			wrist = Slop_V3(74.0f * x, 116.0f + 16.0f * beat, 62.0f);
			pitch = 12.0f * beat;
			yaw = -20.0f * x;
			fist = 0.6f;
		}
		else
		{
			elbow = Slop_V3(108.0f * x, 184.0f, 14.0f);
			wrist = Slop_V3((82.0f + 5.0f * beat) * x, 222.0f + 16.0f * beat, 24.0f);
			pitch = 30.0f;
			yaw = -80.0f * x;
			fist = 0.35f;
		}
		const struct SlopRib arm[5] = {Slop_RibAt(Slop_V3(44.0f * x, 158.0f, 0.0f), 15.0f, 15.0f),
		                               Slop_RibAt(Slop_LerpV3(Slop_V3(56.0f * x, 160.0f, 0.0f), elbow, 0.35f), 11.0f, 11.0f), Slop_RibAt(elbow, 13.0f, 13.0f),
		                               Slop_RibAt(Slop_LerpV3(elbow, wrist, 0.55f), 10.0f, 10.0f), Slop_RibAt(wrist, 11.0f, 11.0f)};
		Slop_Brush(s, SLOP_FLAT, 0.15f);
		Slop_Limb(s, arm, 5, 6, Slop_V3(0.0f, 0.3f, 1.0f), dull, tin, false, false);
		Slop_Hand(s, Slop_Sized(Slop_Joint(s->pose, wrist.x, wrist.y, wrist.z, yaw, pitch, 0.0f), -0.72f * x, 0.72f, 0.72f), fist, SLOP_FLAT, glove, glove);
	}
	if (how == SLOP_WORKER_BUCKET)
	{
		s->pose = Slop_Joint(s->pose, 0.0f, 196.0f + 5.0f * fabsf(swing), 0.0f, 14.0f * swing, 4.0f, 5.0f);
		Slop_BucketOver(s, frame % SLOP_WORN_FRAMES, 6);
	}
	else
	{
		s->pose = Slop_Sized(Slop_Joint(s->pose, 0.0f, 218.0f, 0.0f, 9.0f * swing, 0.0f, 0.0f), SLOP_HEAD_SIZE, SLOP_HEAD_SIZE, SLOP_HEAD_SIZE);
		Slop_TinHead(s);
	}
	s->pose = root;
}

internal void Slop_ShapeWorker(struct SlopSculpt *s, s32 frame)
{
	Slop_Worker(s, frame, SLOP_WORKER_BUSY);
}

internal void Slop_ShapeBucketMan(struct SlopSculpt *s, s32 frame)
{
	Slop_Worker(s, frame, SLOP_WORKER_BUCKET);
}

// ------------------------------------------------------------------ more machines

#define SLOP_ARM_REACH 90.0f  // in front of the middle: where what it works on stands
#define SLOP_ARM_LIFT  260.0f // how high it takes the foot

// Puts the foot on. Lifts first, with it and then without.
internal void Slop_ShapeFitter(struct SlopSculpt *s, s32 frame)
{
	const b32 full = frame < SLOP_ARM_LIFTS;
	const float lift = (float)(frame % SLOP_ARM_LIFTS) / (SLOP_ARM_LIFTS - 1) * SLOP_ARM_LIFT;
	const struct SlopRgb skin = s_slopEnamel, dark = s_slopEnamelDark, iron = SLOP_IRON_METAL, trim = SLOP_IRON_TRIM;
	const struct SlopRgb lid = {0.44f, 0.80f, 0.74f}, rim = {0.10f, 0.20f, 0.22f};
	const struct SlopPose root = s->pose;
	const struct SlopSlice foot[7] = {SLICE(0.0f, 0.0f, -190.0f, 112.0f, 100.0f, 100.0f, 0.7f, s_slopSoot, s_slopSoot),
	                                  SLICE(0.0f, 30.0f, -190.0f, 110.0f, 98.0f, 98.0f, 0.7f, dark, dark),
	                                  SLICE(0.0f, 44.0f, -190.0f, 78.0f, 72.0f, 72.0f, 0.9f, skin, dark),
	                                  SLICE(0.0f, 130.0f, -190.0f, 62.0f, 60.0f, 60.0f, 1.0f, skin, dark),
	                                  SLICE(0.0f, 190.0f, -190.0f, 66.0f, 64.0f, 64.0f, 1.0f, skin, dark),
	                                  SLICE(0.0f, 226.0f, -190.0f, 74.0f, 70.0f, 70.0f, 1.0f, skin, dark),
	                                  SLICE(0.0f, 262.0f, -190.0f, 40.0f, 38.0f, 38.0f, 1.0f, dark, dark)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, foot, 7, 12, false, true);
	// Shoulder, elbow, wrist.
	const float one = 340.0f, two = 330.0f;
	const struct SlopV3 shoulder = {0.0f, 236.0f, -190.0f}, wrist = {0.0f, SLOP_CUP_HIGH + 96.0f + lift, SLOP_ARM_REACH};
	const struct SlopV3 way = Slop_Sub(wrist, shoulder);
	const float far = SLOP_MIN(Slop_Length(way), one + two - 4.0f), along = (one * one - two * two + far * far) / (2.0f * far),
	            high = sqrtf(SLOP_MAX(one * one - along * along, 0.0f));
	const struct SlopV3 dir = Slop_Unit(way), over = {0.0f, dir.z, -dir.y};
	const struct SlopV3 elbow = Slop_Add(shoulder, Slop_Add(Slop_Mul(dir, along), Slop_Mul(over, high)));
	const struct SlopRib upper[4] = {Slop_RibAt(shoulder, 34.0f, 44.0f), Slop_RibAt(Slop_LerpV3(shoulder, elbow, 0.3f), 30.0f, 42.0f),
	                                 Slop_RibAt(Slop_LerpV3(shoulder, elbow, 0.75f), 26.0f, 32.0f), Slop_RibAt(elbow, 30.0f, 36.0f)};
	const struct SlopRib lower[4] = {Slop_RibAt(elbow, 28.0f, 34.0f), Slop_RibAt(Slop_LerpV3(elbow, wrist, 0.25f), 26.0f, 36.0f),
	                                 Slop_RibAt(Slop_LerpV3(elbow, wrist, 0.8f), 20.0f, 22.0f), Slop_RibAt(wrist, 26.0f, 26.0f)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_Limb(s, upper, 4, 7, Slop_V3(0.0f, 1.0f, 0.2f), skin, dark, false, false);
	Slop_Brush(s, SLOP_TEX_HAZARD, 0.2f);
	Slop_Limb(s, lower, 4, 7, Slop_V3(0.0f, 1.0f, 0.2f), s_slopRod, s_slopRod, false, false);
	// Looks at its work with its elbow.
	const struct SlopRib joint[4] = {
	    Slop_RibAt(Slop_Add(elbow, Slop_V3(-46.0f, 0.0f, 0.0f)), 44.0f, 44.0f), Slop_RibAt(Slop_Add(elbow, Slop_V3(-38.0f, 0.0f, 0.0f)), 56.0f, 56.0f),
	    Slop_RibAt(Slop_Add(elbow, Slop_V3(38.0f, 0.0f, 0.0f)), 56.0f, 56.0f), Slop_RibAt(Slop_Add(elbow, Slop_V3(46.0f, 0.0f, 0.0f)), 44.0f, 44.0f)};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Limb(s, joint, 4, 10, s_slopUp, dark, dark, true, true);
	Slop_Eye(s, Slop_Joint(s->pose, elbow.x, elbow.y + 6.0f, elbow.z + 30.0f, 0.0f, -34.0f, 0.0f), 44.0f, full ? 0.40f : 0.18f, 0.0f, 0.24f, false, false, lid,
	         rim);
	s->pose = Slop_Joint(root, wrist.x, wrist.y - 30.0f, wrist.z, 0.0f, 0.0f, 0.0f);
	Slop_Grabber(s, 122.0f, full ? 0.0f : 1.0f, skin);
	const float size = full ? 1.0f : 0.002f;
	s->pose = Slop_Sized(Slop_Joint(root, 0.0f, full ? (SLOP_CUP_HIGH + lift) : wrist.y, SLOP_ARM_REACH, 0.0f, 0.0f, 180.0f), size, size, size);
	Slop_CupFoot(s, SLOP_TEX_IRON, iron, trim);
	s->pose = root;
}

// Shoves an arm on from the side: it goes towards +z, and what it brings ends at the
// origin.
internal void Slop_ShapeRam(struct SlopSculpt *s, s32 frame)
{
	const b32 full = frame == 0;
	const struct SlopRgb skin = s_slopEnamel, dark = s_slopEnamelDark, iron = SLOP_IRON_METAL, trim = SLOP_IRON_TRIM;
	const struct SlopRgb lid = {0.44f, 0.80f, 0.74f}, rim = {0.10f, 0.20f, 0.22f};
	const struct SlopPose root = s->pose;
	const float size = full ? 1.0f : 0.002f, y = 118.0f, z = -262.0f;
	// Its own left towards -z, and on its head.
	const struct SlopPose out = Slop_Joint(s->pose, 0.0f, full ? SLOP_CUP_HIGH : y, full ? 172.0f : z, -90.0f, 0.0f, 180.0f);
	s->pose = Slop_Sized(out, size, size, size);
	Slop_CupArm(s, 1.0f, 0.0f, 0.0f, iron, trim);
	s->pose = root;
	const struct SlopSlice head[8] = {
	    SLICE(0.0f, y, z - 150.0f, 52.0f, 50.0f, 50.0f, 0.9f, dark, dark), SLICE(0.0f, y, z - 140.0f, 84.0f, 80.0f, 78.0f, 0.7f, dark, skin),
	    SLICE(0.0f, y, z - 60.0f, 90.0f, 88.0f, 86.0f, 0.7f, dark, skin),  SLICE(0.0f, y, z - 6.0f, 82.0f, 80.0f, 80.0f, 0.72f, dark, skin),
	    SLICE(0.0f, y, z + 4.0f, 98.0f, 94.0f, 94.0f, 0.7f, trim, trim),   SLICE(0.0f, y, z + 26.0f, 98.0f, 94.0f, 94.0f, 0.7f, trim, trim),
	    SLICE(0.0f, y, z + 34.0f, 82.0f, 80.0f, 80.0f, 0.75f, dark, dark), SLICE(0.0f, y, z + 38.0f, 40.0f, 40.0f, 40.0f, 1.0f, s_slopSoot, s_slopSoot)};
	Slop_Brush(s, SLOP_TEX_IRON, 0.2f);
	Slop_CastBody(s, head, 8, 14, false, true);
	for (s32 k = 0; k < 6; k++)
	{
		// Six fingers around the elbow.
		const float a = ((float)k + 0.5f) / 6.0f * 6.2831853f, wide = full ? 1.0f : 1.45f;
		const struct SlopV3 way = {sinf(a), cosf(a), 0.0f};
		const struct SlopRib r[4] = {Slop_RibAt(Slop_V3(way.x * 56.0f, y + way.y * 56.0f, z + 26.0f), 15.0f, 15.0f),
		                             Slop_RibAt(Slop_V3(way.x * 70.0f * wide, y + way.y * 70.0f * wide, z + 76.0f), 14.0f, 14.0f),
		                             Slop_RibAt(Slop_V3(way.x * 52.0f * wide, y + way.y * 52.0f * wide, z + 118.0f), 14.0f, 14.0f),
		                             Slop_RibAt(Slop_V3(way.x * 28.0f * wide, y + way.y * 28.0f * wide, z + 146.0f), 9.0f, 9.0f)};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, r, 4, 5, way, s_slopRod, s_slopRodDark, false, true);
	}
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		Slop_Eye(s, Slop_Joint(s->pose, 44.0f * x, y + 104.0f, z - 34.0f, 22.0f * -x, -16.0f, 0.0f), 38.0f, full ? 0.38f : 0.14f, 0.34f, 0.2f, side < 0, true,
		         lid, rim);
	}
	const struct SlopSlice rod[4] = {SLICE(0.0f, y, z - 900.0f, 44.0f, 44.0f, 44.0f, 1.0f, s_slopRodDark, s_slopRod),
	                                 SLICE(0.0f, y, z - 190.0f, 44.0f, 44.0f, 44.0f, 1.0f, s_slopRodDark, s_slopRod),
	                                 SLICE(0.0f, y, z - 184.0f, 62.0f, 62.0f, 62.0f, 1.0f, s_slopYolk, s_slopYolk),
	                                 SLICE(0.0f, y, z - 148.0f, 62.0f, 62.0f, 62.0f, 1.0f, s_slopYolk, s_slopYolk)};
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	Slop_Body(s, rod, 4, 9, false, false);
}

// Takes things in and out of the bath by their foot, which is at the origin.
internal void Slop_ShapeHoist(struct SlopSculpt *s, s32 frame)
{
	const struct SlopPose root = s->pose;
	const struct SlopRgb lid = {0.44f, 0.80f, 0.74f}, rim = {0.10f, 0.20f, 0.22f};
	(void)frame;
	s->pose = Slop_Joint(s->pose, 0.0f, 62.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	Slop_Grabber(s, 122.0f, 0.0f, s_slopEnamel);
	Slop_Eye(s, Slop_Joint(s->pose, 30.0f, 36.0f, 62.0f, 0.0f, -26.0f, 0.0f), 27.0f, 0.34f, 0.25f, 0.2f, false, true, lid, rim);
	Slop_Eye(s, Slop_Joint(s->pose, -30.0f, 36.0f, 62.0f, 0.0f, -26.0f, 0.0f), 27.0f, 0.34f, 0.25f, 0.2f, true, true, lid, rim);
	s->pose = root;
	Slop_Rod(s, 100.0f, 1050.0f, 18.0f, 0.3f);
}

#define SLOP_WHEEL_RADIUS 356.0f

// Turns what is in it the right way up. The middle is the origin.
internal void Slop_ShapeTurner(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		PIECES = 14
	};
	struct SlopRib r[PIECES + 1];
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	(void)frame;
	for (s32 i = 0; i <= PIECES; i++)
	{
		const float a = (float)(i % PIECES) / PIECES * 6.2831853f;
		r[i] = Slop_RibAt(Slop_V3(sinf(a) * SLOP_WHEEL_RADIUS, cosf(a) * SLOP_WHEEL_RADIUS, 0.0f), 24.0f, 34.0f);
	}
	Slop_Brush(s, SLOP_TEX_HAZARD, 0.2f);
	Slop_Limb(s, r, PIECES + 1, 6, ahead, Slop_Rgb(1.1f, 1.1f, 1.1f), Slop_Rgb(1.1f, 1.1f, 1.1f), false, false);
	for (s32 k = 0; k < 4; k++)
	{
		// Padded, so as not to scratch it. From above, below and behind.
		const float a = (k < 2) ? ((float)k * 3.1415927f) : (((k == 2) ? 0.5f : -0.5f) * 3.1415927f);
		const struct SlopV3 way = {sinf(a), cosf(a), 0.0f};
		const float in = (k < 2) ? 232.0f : 300.0f;
		const struct SlopRib strut[5] = {Slop_RibAt(Slop_Mul(way, SLOP_WHEEL_RADIUS), 20.0f, 20.0f), Slop_RibAt(Slop_Mul(way, in + 24.0f), 17.0f, 17.0f),
		                                 Slop_RibAt(Slop_Mul(way, in + 20.0f), 40.0f, 40.0f), Slop_RibAt(Slop_Mul(way, in + 4.0f), 42.0f, 42.0f),
		                                 Slop_RibAt(Slop_Mul(way, in - 6.0f), 30.0f, 30.0f)};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, strut, 3, 7, ahead, s_slopRod, s_slopRodDark, false, false);
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		Slop_Limb(s, &strut[2], 3, 7, ahead, Slop_Rgb(1.05f, 0.24f, 0.18f), Slop_Rgb(0.80f, 0.16f, 0.14f), true, true);
	}
}

#define SLOP_STREAM_HIGH 520.0f

// Fresh from the pipe.
internal void Slop_ShapeStream(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_STREAM_FRAMES * 6.2831853f;
	const struct SlopRgb bright = {1.40f, 1.46f, 1.16f};
	struct SlopRib r[8];
	for (s32 i = 0; i < 8; i++)
	{
		const float f = (float)i / 7.0f, fat = 44.0f + 9.0f * sinf(a + (float)i * 1.9f) + ((i == 7) ? 34.0f : 0.0f);
		r[i] = Slop_RibAt(Slop_V3(6.0f * sinf(a + (float)i * 1.3f), SLOP_STREAM_HIGH * (1.0f - f), 6.0f * cosf(a + (float)i * 1.1f)), fat, fat);
	}
	Slop_Brush(s, SLOP_TEX_SLOP, 0.0f);
	s->plain = true;
	Slop_Limb(s, r, 8, 8, Slop_V3(0.0f, 0.0f, 1.0f), bright, bright, true, true);
}

// One of the great wheels, on its side of the hall. Turns around z.
internal void Slop_ShapeCog(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		TEETH = 14,
		SPOKES = 6,
	};
	const struct SlopRgb face = {0.96f, 0.92f, 1.00f}, side = {0.62f, 0.54f, 0.58f}, edge = {1.12f, 0.82f, 0.62f};
	(void)frame;
	for (s32 k = 0; k < TEETH * 4; k++)
	{
		// Each tooth: up, across, down, along.
		const float step = 6.2831853f / TEETH;
		local_persist const float part[5] = {0.0f, 0.12f, 0.46f, 0.58f, 1.0f}, high[5] = {0.0f, 1.0f, 1.0f, 0.0f, 0.0f};
		const s32 q = k & 3;
		const float a = ((float)(k / 4) + part[q]) * step, b = ((float)(k / 4) + part[q + 1]) * step;
		const float ra = 412.0f + 88.0f * high[q], rb = 412.0f + 88.0f * high[q + 1], inner = 318.0f;
		const struct SlopV3 pa = {sinf(a), cosf(a), 0.0f}, pb = {sinf(b), cosf(b), 0.0f}, mid = Slop_Unit(Slop_Add(pa, pb));
		for (s32 z = -1; z <= 1; z += 2)
		{
			const struct SlopV3 out = {0.0f, 0.0f, (float)z * 52.0f};
			const float u = (float)(k & 1);
			const struct SlopCorner c[4] = {
			    Slop_Corner(Slop_Add(Slop_Mul(pa, ra), out), edge, u, 0.2f), Slop_Corner(Slop_Add(Slop_Mul(pb, rb), out), edge, 1.0f - u, 0.2f),
			    Slop_Corner(Slop_Add(Slop_Mul(pa, inner), out), face, u, 0.8f), Slop_Corner(Slop_Add(Slop_Mul(pb, inner), out), face, 1.0f - u, 0.8f)};
			if (k == 0)
			{
				Slop_Brush(s, SLOP_TEX_IRON, 0.7f);
			}
			Slop_Four(s, &c[0], &c[1], &c[2], &c[3], out, false);
		}
		const struct SlopV3 deep = {0.0f, 0.0f, 52.0f};
		const struct SlopV3 oa = Slop_Mul(pa, ra), ob = Slop_Mul(pb, rb), ia = Slop_Mul(pa, inner), ib = Slop_Mul(pb, inner);
		const struct SlopV3 way = {ob.y - oa.y, oa.x - ob.x, 0.0f};
		Slop_Panel(s, Slop_Sub(oa, deep), Slop_Sub(ob, deep), Slop_Add(oa, deep), Slop_Add(ob, deep), way, side, side);
		Slop_Panel(s, Slop_Sub(ia, deep), Slop_Sub(ib, deep), Slop_Add(ia, deep), Slop_Add(ib, deep), Slop_Mul(mid, -1.0f), side, side);
	}
	for (s32 k = 0; k < SPOKES; k++)
	{
		const float a = (float)k / SPOKES * 6.2831853f;
		const struct SlopV3 way = {sinf(a), cosf(a), 0.0f};
		const struct SlopRib spoke[3] = {Slop_RibAt(Slop_Mul(way, 70.0f), 26.0f, 44.0f), Slop_RibAt(Slop_Mul(way, 200.0f), 20.0f, 30.0f),
		                                 Slop_RibAt(Slop_Mul(way, 326.0f), 30.0f, 48.0f)};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, spoke, 3, 4, Slop_V3(0.0f, 0.0f, 1.0f), side, side, false, false);
	}
	const struct SlopRib hub[6] = {{0.0f, 0.0f, -96.0f, 40.0f, 40.0f}, {0.0f, 0.0f, -88.0f, 88.0f, 88.0f}, {0.0f, 0.0f, -40.0f, 98.0f, 98.0f},
	                               {0.0f, 0.0f, 40.0f, 98.0f, 98.0f},  {0.0f, 0.0f, 88.0f, 88.0f, 88.0f},  {0.0f, 0.0f, 96.0f, 40.0f, 40.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, hub, 6, 12, s_slopUp, s_slopYolk, s_slopYolk, true, true);
}

#undef SLICE

#endif
