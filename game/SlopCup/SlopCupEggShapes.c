#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 3: what everyone there looks like, frame by frame. What they do
// all day is in SlopCupEggCast.c.

#if defined(CTR_NATIVE)

#define SLOP_VIPER_FRAMES                                    8
#define SLOP_SERPENT_FRAMES                                  6
#define SLOP_LOOP_FRAMES                                     8
#define SLOP_PLANT_FRAMES                                    9 // eight steps, and one with its feet in
#define SLOP_PRIEST_FRAMES                                   8
#define SLOP_BARD_FRAMES                                     8 // down and up over the strings
#define SLOP_BEARER_FRAMES                                   8
#define SLOP_BEARER_BARE                                     SLOP_BEARER_FRAMES // one more: without its egg
#define SLOP_WORN_EGG_FRAMES                                 4
#define SLOP_CHICK_FRAMES                                    4 // awake, blinks

#define SLICE(x, y, z, wide, front, back, box, belly, spine) {x, y, z, wide, front, back, box, belly, spine}

// ------------------------------------------------------------------ snakes

// Skin with diamonds down the middle of the back.
internal void Slop_SnakeSkin(struct SlopSculpt *s, const struct SlopSlice *slice, s32 rows, s32 sides, float turns, b32 last)
{
	struct SlopSkin k;
	Slop_Stretch(&k, slice, rows, sides, 0, 0.0f, 0.5f, turns);
	Slop_Brush(s, SLOP_TEX_VIPER, 0.15f);
	Slop_Cover(s, &k, 0, rows - 1, 0, sides);
	if (last)
	{
		Slop_Close(s, &k, rows - 1, 0.0f);
	}
}

// A snake's head, its neck behind it and its nose along +z. gape is how far down
// the lower jaw hangs, in degrees; tongue how far that is out.
internal void Slop_SnakeHead(struct SlopSculpt *s, float gape, float tongue, float flick, s32 teeth, struct SlopRgb crown, struct SlopRgb belly)
{
	const struct SlopRgb dark = {0.16f, 0.05f, 0.09f}, gum = {1.15f, 0.42f, 0.46f}, pink = {1.50f, 0.34f, 0.42f}, lid = Slop_Scale(crown, 0.86f),
	                     rim = {0.18f, 0.12f, 0.12f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopPose skull = s->pose;
	const float yawn = SLOP_MIN(gape * 0.35f, 24.0f);

	// The upper half: cheeks, brows and a blunt nose, flat underneath.
	s->pose = Slop_Joint(skull, 0.0f, 0.0f, -10.0f, 0.0f, yawn, 0.0f);
	const struct SlopPose top = s->pose;
	const struct SlopSlice upper[7] = {
	    SLICE(0.0f, 4.0f, -34.0f, 25.0f, 15.0f, 21.0f, 0.95f, belly, crown), SLICE(0.0f, 6.0f, -12.0f, 43.0f, 14.0f, 27.0f, 0.90f, belly, crown),
	    SLICE(0.0f, 7.0f, 14.0f, 52.0f, 11.0f, 32.0f, 0.86f, belly, crown),  SLICE(0.0f, 6.0f, 42.0f, 45.0f, 9.0f, 31.0f, 0.86f, belly, crown),
	    SLICE(0.0f, 4.0f, 70.0f, 33.0f, 8.0f, 22.0f, 0.86f, belly, crown),   SLICE(0.0f, 3.0f, 92.0f, 26.0f, 8.0f, 17.0f, 0.90f, belly, crown),
	    SLICE(0.0f, 3.0f, 102.0f, 15.0f, 5.0f, 10.0f, 1.0f, belly, crown),
	};
	Slop_SnakeSkin(s, upper, 7, 10, 1.0f, true);
	// Its lip, so that there is something to smile with.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib lip[5] = {{50.0f * x, 6.0f, 6.0f, 5.0f, 6.0f},
		                               {51.0f * x, -2.0f, 26.0f, 6.0f, 6.5f},
		                               {43.0f * x, -5.0f, 52.0f, 6.0f, 6.0f},
		                               {32.0f * x, -4.0f, 80.0f, 5.5f, 5.5f},
		                               {14.0f * x, -3.0f, 102.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		s->lift = 14.0f;
		Slop_Limb(s, lip, 5, 4, up, belly, belly, true, true);
		const struct SlopRgb hole = {0.10f, 0.05f, 0.06f};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->lift = 26.0f;
		Slop_Panel(s, Slop_V3(7.0f * x, 13.0f, 105.0f), Slop_V3(13.0f * x, 13.0f, 102.0f), Slop_V3(8.0f * x, 7.0f, 107.0f), Slop_V3(12.0f * x, 8.0f, 105.0f),
		           Slop_V3(0.0f, 0.2f, 1.0f), hole, hole);
	}
	// The roof of its mouth.
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	Slop_Panel(s, Slop_V3(44.0f, -4.0f, 4.0f), Slop_V3(-44.0f, -4.0f, 4.0f), Slop_V3(22.0f, -6.0f, 92.0f), Slop_V3(-22.0f, -6.0f, 92.0f),
	           Slop_V3(0.0f, -1.0f, 0.0f), dark, gum);
	Slop_Eye(s, Slop_Joint(top, 27.0f, 31.0f, 38.0f, 24.0f, 6.0f, 0.0f), 18.0f, 0.42f, 0.50f, 0.24f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(top, -27.0f, 31.0f, 38.0f, -24.0f, 6.0f, 0.0f), 18.0f, 0.42f, 0.50f, 0.24f, true, false, lid, rim);
	// Fangs, and the dentures between them.
	for (s32 k = 0; k < teeth; k++)
	{
		const float t = (teeth > 1) ? ((float)k / (float)(teeth - 1) * 2.0f - 1.0f) : 0.0f, a = t * 1.15f;
		const b32 fang = (k == 1) || (k == teeth - 2);
		Slop_Tooth(s, Slop_Joint(top, sinf(a) * 31.0f, -3.0f, 58.0f + cosf(a) * 38.0f, a * 57.3f, 0.0f, 0.0f), fang ? 6.5f : 7.5f, fang ? 31.0f : 14.0f, 5.0f,
		           fang ? SLOP_TOOTH_EYE : SLOP_TOOTH_FRONT, k & 3, true);
	}

	// The lower jaw.
	s->pose = Slop_Joint(skull, 0.0f, -10.0f, -8.0f, 0.0f, yawn * 0.3f - gape, 0.0f);
	const struct SlopSlice under[5] = {
	    SLICE(0.0f, 0.0f, -12.0f, 34.0f, 14.0f, 4.0f, 0.92f, belly, gum), SLICE(0.0f, -2.0f, 16.0f, 45.0f, 15.0f, 3.0f, 0.90f, belly, gum),
	    SLICE(0.0f, -1.0f, 46.0f, 39.0f, 13.0f, 3.0f, 0.90f, belly, gum), SLICE(0.0f, 1.0f, 78.0f, 27.0f, 11.0f, 3.0f, 0.90f, belly, gum),
	    SLICE(0.0f, 3.0f, 96.0f, 14.0f, 7.0f, 3.0f, 1.0f, belly, gum),
	};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Body(s, under, 5, 9, false, true);
	// A long thin tongue with two ends.
	const struct SlopV3 root = {0.0f, 6.0f, 30.0f}, middle = {4.0f * flick, 8.0f + 6.0f * flick, 40.0f + tongue * 0.62f},
	                    tip = {9.0f * flick, 4.0f + 16.0f * flick, 44.0f + tongue};
	const struct SlopRib string[3] = {{root.x, root.y, root.z, 7.0f, 2.5f}, {middle.x, middle.y, middle.z, 6.0f, 2.5f}, {tip.x, tip.y, tip.z, 4.0f, 2.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	s->lift = 10.0f;
	Slop_Limb(s, string, 3, 4, up, pink, pink, false, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, tip, Slop_Add(tip, Slop_V3(7.0f * x, 3.0f, 0.14f * tongue)), Slop_Add(tip, Slop_V3(15.0f * x, 9.0f * flick, 0.30f * tongue)),
		           Slop_V3(3.0f, 0.0f, 0.0f), 1.5f, pink, pink);
	}
	s->pose = skull;
}

// A small one on its way over the stones, head up. One wave of its body goes by in
// eight frames.
internal void Slop_ShapeViper(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 16
	};
	const float phase = (float)frame / SLOP_VIPER_FRAMES * 6.2831853f;
	const struct SlopRgb pale = {1.12f, 1.08f, 0.92f}, grey = {1.0f, 1.0f, 1.0f}, crown = {0.62f, 1.10f, 0.60f}, chin = {1.34f, 1.18f, 0.66f};
	struct SlopSlice body[ROWS];
	Slop_Shade(s, 95.0f, 270.0f);
	for (s32 i = 0; i < ROWS; i++)
	{
		const float t = (float)i / (float)(ROWS - 1), z = -270.0f + 430.0f * t;
		// Thin at the tail, thick in the middle. The neck comes up off the ground.
		const float fat = 7.0f + 25.0f * Slop_Step(0.0f, 0.42f, t) - 7.0f * Slop_Step(0.72f, 1.0f, t), rise = 74.0f * Slop_Smooth((t - 0.74f) / 0.26f);
		const float swing = 58.0f * (1.0f - 0.55f * Slop_Step(0.60f, 1.0f, t)) * Slop_Step(-0.05f, 0.16f, t);
		const struct SlopSlice one = {sinf(z * 0.0262f - phase) * swing, fat * 0.92f + rise, z, fat, fat * 0.86f, fat, 1.0f, pale, grey};
		body[i] = one;
	}
	Slop_SnakeSkin(s, body, ROWS, 8, 1.875f, false); // so that the picture turns at a slice
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	Slop_Blade(s, Slop_V3(body[0].x, 9.0f, -266.0f), Slop_V3(body[0].x - 6.0f * cosf(phase), 9.0f, -288.0f),
	           Slop_V3(body[0].x - 16.0f * cosf(phase), 8.0f, -312.0f), Slop_V3(5.0f, 0.0f, 0.0f), 4.0f, crown, crown);
	const struct SlopSlice *neck = &body[ROWS - 1];
	s->pose = Slop_Joint(s->pose, neck->x, neck->y + 10.0f, neck->z + 26.0f, 9.0f * cosf(phase), -3.0f + 3.0f * sinf(phase * 2.0f), 0.0f);
	const float out = 0.5f - 0.5f * cosf(phase * 2.0f);
	Slop_SnakeHead(s, 13.0f, 40.0f + 52.0f * out, sinf(phase * 2.0f), 6, crown, chin);
}

// The big one, in the bay: neck and head out of the water, frame by frame from a shut
// mouth to a yawn. Its neck goes on well below the water.
internal void Slop_ShapeSerpent(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 12
	};
	const float open = (float)frame / (SLOP_SERPENT_FRAMES - 1);
	const struct SlopRgb pale = {1.20f, 1.24f, 0.92f}, skin = {0.86f, 1.0f, 1.0f}, crown = {0.46f, 0.96f, 0.56f}, chin = {1.34f, 1.18f, 0.66f},
	                     fin = {1.36f, 0.36f, 0.20f};
	struct SlopSlice neck[ROWS];
	for (s32 i = 0; i < ROWS; i++)
	{
		// Straight up, then over like a crane.
		const float t = (float)i / (float)(ROWS - 1), a = 1.5707963f * Slop_Step(0.42f, 1.0f, t);
		const struct SlopV3 low = {0.0f, -420.0f + 1500.0f * SLOP_MIN(t, 0.42f), -150.0f};
		const float over = SLOP_MAX(t - 0.42f, 0.0f) / 0.58f;
		const struct SlopSlice one = {0.0f,
		                              low.y + 330.0f * sinf(over * 1.5707963f),
		                              low.z - 60.0f * sinf(over * 3.1415927f) + 250.0f * (1.0f - cosf(over * 1.5707963f)),
		                              96.0f - 22.0f * over,
		                              92.0f - 22.0f * over,
		                              96.0f - 20.0f * over,
		                              1.0f,
		                              pale,
		                              skin};
		(void)a;
		neck[i] = one;
	}
	Slop_SnakeSkin(s, neck, ROWS, 10, 2.2f, false);
	// Fins down its back.
	for (s32 i = 3; i < ROWS - 1; i++)
	{
		const struct SlopSlice *n = &neck[i], *b = &neck[i - 1], *c = &neck[i + 1];
		const struct SlopV3 along = Slop_Unit(Slop_V3(c->x - b->x, c->y - b->y, c->z - b->z)), back = Slop_Unit(Slop_V3(0.0f, along.z, -along.y));
		const struct SlopV3 root = Slop_Add(Slop_V3(n->x, n->y, n->z), Slop_Mul(back, n->back * 0.90f));
		const float size = 54.0f + 46.0f * sinf((float)(i - 2) / (float)(ROWS - 3) * 3.14f);
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, root, Slop_Add(root, Slop_Add(Slop_Mul(back, size * 0.5f), Slop_Mul(along, -8.0f))),
		           Slop_Add(root, Slop_Add(Slop_Mul(back, size), Slop_Mul(along, -40.0f))), Slop_Mul(along, 30.0f), 9.0f, fin, Slop_Scale(fin, 0.6f));
	}
	const struct SlopSlice *end = &neck[ROWS - 1];
	s->pose = Slop_Sized(Slop_Joint(s->pose, 0.0f, end->y + 14.0f, end->z + 70.0f, 0.0f, -14.0f, 0.0f), 2.6f, 2.6f, 2.6f);
	Slop_SnakeHead(s, 6.0f + 44.0f * open, 24.0f + 70.0f * open, 0.4f, 8, crown, chin);
	// Ears, or gills. Nobody has been close enough.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		for (s32 k = 0; k < 3; k++)
		{
			const float a = ((float)k - 1.0f) * 0.55f + 0.2f;
			Slop_Brush(s, SLOP_FLAT, 0.5f);
			Slop_Blade(s, Slop_V3(38.0f * x, 10.0f, -8.0f), Slop_V3((56.0f + 8.0f * open) * x, 10.0f + 26.0f * sinf(a), -22.0f),
			           Slop_V3((74.0f + 16.0f * open) * x, 10.0f + 58.0f * sinf(a), -40.0f), Slop_V3(0.0f, 9.0f, 4.0f), 3.0f, crown, fin);
		}
	}
}

// A loop of it over the bridge, both ends in the bay. It slides through itself:
// eight frames move the pattern on by one diamond.
internal void Slop_ShapeLoop(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 16
	};
	const struct SlopRgb pale = {1.20f, 1.24f, 0.92f}, skin = {0.86f, 1.0f, 1.0f}, fin = {1.36f, 0.36f, 0.20f};
	const float turns = 3.0f, whole = turns + 0.25f, slide = (float)frame / SLOP_LOOP_FRAMES * 0.25f / whole;
	struct SlopSlice body[ROWS];
	s->pose = Slop_Joint(s->pose, 0.0f, 0.0f, 0.0f, 90.0f, 0.0f, 0.0f);
	for (s32 i = 0; i < ROWS; i++)
	{
		const float t = (float)i / (float)(ROWS - 1) * turns / whole + slide, a = (t * 1.36f - 0.18f) * 3.1415927f;
		const float drop = (a < 0.0f) ? a * 560.0f : ((a > 3.1415927f) ? (3.1415927f - a) * 560.0f : 0.0f), b = Slop_Clamp(a, 0.0f, 3.1415927f);
		const struct SlopSlice one = {0.0f, sinf(b) * 690.0f + drop, -cosf(b) * 560.0f, 98.0f, 96.0f, 100.0f, 1.0f, pale, skin};
		body[i] = one;
	}
	Slop_SnakeSkin(s, body, ROWS, 10, turns, false);
	for (s32 i = 2; i < ROWS - 2; i++)
	{
		const struct SlopSlice *n = &body[i], *p = &body[i - 1], *q = &body[i + 1];
		const struct SlopV3 along = Slop_Unit(Slop_V3(0.0f, q->y - p->y, q->z - p->z)), back = {0.0f, along.z, -along.y};
		const struct SlopV3 root = Slop_Add(Slop_V3(0.0f, n->y, n->z), Slop_Mul(back, 92.0f));
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, root, Slop_Add(root, Slop_Add(Slop_Mul(back, 42.0f), Slop_Mul(along, -8.0f))),
		           Slop_Add(root, Slop_Add(Slop_Mul(back, 90.0f), Slop_Mul(along, -42.0f))), Slop_Mul(along, 40.0f), 9.0f, fin, Slop_Scale(fin, 0.6f));
	}
}

// ------------------------------------------------------------------ the eggplants

global_variable const struct SlopRgb s_slopPlum = {0.62f, 0.21f, 0.74f}, s_slopPlumDark = {0.38f, 0.11f, 0.50f}, s_slopStem = {0.44f, 0.80f, 0.20f},
                                     s_slopStemDark = {0.24f, 0.50f, 0.13f}, s_slopStraw = {1.40f, 1.08f, 0.46f}, s_slopStrawDark = {0.86f, 0.56f, 0.20f},
                                     s_slopIvory = {1.50f, 1.42f, 1.18f};

// Bare feet with three round toes. a: where in the step.
internal void Slop_PlantFeet(struct SlopSculpt *s, struct SlopPose ground, float a, float stride, b32 tucked)
{
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float step = tucked ? 0.0f : sinf(a) * (float)side, lift = 0.65f * stride * SLOP_MAX(step, 0.0f),
		            reach = tucked ? 0.0f : stride * cosf(a) * (float)side;
		const float x = 36.0f * (float)side, high = tucked ? 34.0f : 0.0f;
		const struct SlopRib leg[3] = {{x * 0.8f, 66.0f, 0.0f, 13.0f, 13.0f},
		                               {x * 0.95f, 44.0f + lift * 0.6f + high * 0.3f, reach * 0.5f, 11.0f, 11.0f},
		                               {x, 16.0f + lift + high, reach - 6.0f, 11.0f, 11.0f}};
		s->pose = ground;
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, leg, 3, 6, ahead, s_slopStemDark, s_slopStem, false, false);
		s->pose = Slop_Joint(ground, x, lift + high, reach, 12.0f * (float)side, -0.76f * stride * SLOP_MAX(step, 0.0f), 0.0f);
		const struct SlopSlice foot[4] = {SLICE(0.0f, 10.0f, -20.0f, 11.0f, 9.0f, 9.0f, 0.9f, s_slopStemDark, s_slopStem),
		                                  SLICE(0.0f, 11.0f, -6.0f, 16.0f, 10.0f, 13.0f, 0.9f, s_slopStemDark, s_slopStem),
		                                  SLICE(0.0f, 9.0f, 18.0f, 20.0f, 8.0f, 9.0f, 0.9f, s_slopStemDark, s_slopStem),
		                                  SLICE(0.0f, 8.0f, 32.0f, 20.0f, 7.0f, 7.0f, 0.9f, s_slopStemDark, s_slopStem)};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Body(s, foot, 4, 7, true, true);
		for (s32 k = -1; k <= 1; k++)
		{
			const float t = (float)k * 13.0f;
			const struct SlopRib toe[3] = {{t, 8.0f, 28.0f, 7.0f, 7.0f}, {t * 1.1f, 9.0f, 42.0f, 8.5f, 8.0f}, {t * 1.12f, 8.0f, 50.0f, 5.0f, 5.0f}};
			Slop_Brush(s, SLOP_FLAT, 0.2f);
			Slop_Limb(s, toe, 3, 4, Slop_V3(0.0f, 1.0f, 0.0f), s_slopStem, s_slopStem, false, true);
		}
	}
	s->pose = ground;
}

// The fruit itself, heavy below and narrow above, in the pose it stands in.
internal void Slop_PlantFruit(struct SlopSculpt *s)
{
	const struct SlopRgb plum = s_slopPlum, dark = s_slopPlumDark;
	const struct SlopSlice fruit[9] = {
	    SLICE(0.0f, -2.0f, 0.0f, 20.0f, 20.0f, 20.0f, 1.0f, dark, dark),    SLICE(0.0f, 8.0f, 0.0f, 58.0f, 56.0f, 56.0f, 1.0f, dark, dark),
	    SLICE(0.0f, 36.0f, 1.0f, 84.0f, 82.0f, 80.0f, 1.0f, plum, dark),    SLICE(0.0f, 70.0f, 1.0f, 88.0f, 86.0f, 84.0f, 1.0f, plum, plum),
	    SLICE(0.0f, 104.0f, 0.0f, 77.0f, 75.0f, 75.0f, 1.0f, plum, plum),   SLICE(1.0f, 136.0f, -2.0f, 61.0f, 59.0f, 60.0f, 1.0f, plum, plum),
	    SLICE(3.0f, 164.0f, -5.0f, 49.0f, 47.0f, 48.0f, 1.0f, plum, plum),  SLICE(5.0f, 184.0f, -9.0f, 38.0f, 36.0f, 37.0f, 1.0f, plum, dark),
	    SLICE(6.0f, 194.0f, -11.0f, 22.0f, 20.0f, 21.0f, 1.0f, dark, dark),
	};
	Slop_Brush(s, SLOP_TEX_EGGPLANT, 0.10f);
	Slop_Body(s, fruit, 9, 12, true, true);
}

// The leaves it grew under, and a crooked stalk where there is room for one.
internal void Slop_PlantLeaves(struct SlopSculpt *s, float a, b32 stalk)
{
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	for (s32 k = 0; k < 6; k++)
	{
		const float turn = ((float)k + 0.3f) / 6.0f * 6.2831853f, x = sinf(turn), z = cosf(turn),
		            droop = 22.0f + 9.0f * (float)(k & 1) + 5.0f * sinf(a * 2.0f + (float)k);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 20.0f;
		Slop_Blade(s, Slop_V3(5.0f + x * 10.0f, 199.0f, -10.0f + z * 10.0f), Slop_V3(4.0f + x * 45.0f, 190.0f - droop * 0.35f, -8.0f + z * 45.0f),
		           Slop_V3(3.0f + x * 72.0f, 176.0f - droop * 1.7f, -7.0f + z * 72.0f), Slop_V3(z * 22.0f, 0.0f, -x * 22.0f), 6.0f, s_slopStem, s_slopStemDark);
	}
	if (stalk)
	{
		const struct SlopRib line[4] = {{6.0f, 194.0f, -11.0f, 15.0f, 15.0f},
		                                {5.0f, 212.0f, -13.0f, 9.0f, 9.0f},
		                                {-2.0f, 228.0f, -18.0f, 8.0f, 8.0f},
		                                {-14.0f, 240.0f, -22.0f, 10.0f, 10.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 24.0f;
		Slop_Limb(s, line, 4, 6, ahead, s_slopStem, s_slopStemDark, false, true);
	}
}

// Straw all round, and a band to hold it. It swings a little behind the step.
internal void Slop_PlantSkirt(struct SlopSculpt *s, float a, float swing)
{
	enum
	{
		STRAWS = 22
	};
	struct SlopRib band[9];
	for (s32 i = 0; i < 9; i++)
	{
		const float turn = (float)(i % 8) / 8.0f * 6.2831853f;
		const struct SlopRib r = {sinf(turn) * 87.0f, 44.0f, cosf(turn) * 85.0f, 5.0f, 8.0f};
		band[i] = r;
	}
	for (s32 k = 0; k < STRAWS; k++)
	{
		const float turn = ((float)k + 0.5f) / STRAWS * 6.2831853f, x = sinf(turn), z = cosf(turn), out = swing * sinf(a + 1.7f * (float)k),
		            low = 9.0f * (float)(k % 3);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 10.0f;
		Slop_Blade(s, Slop_V3(x * 86.0f, 44.0f, z * 84.0f), Slop_V3(x * (99.0f + out), 14.0f, z * (97.0f + out)),
		           Slop_V3(x * (101.0f + out * 1.8f), -20.0f + low, z * (99.0f + out * 1.8f)), Slop_V3(z * 11.5f, 0.0f, -x * 11.5f), 3.0f,
		           (k & 1) ? s_slopStraw : Slop_Scale(s_slopStraw, 0.80f), (k & 1) ? s_slopStrawDark : s_slopStraw);
	}
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	s->lift = 16.0f;
	Slop_Limb(s, band, 9, 4, Slop_V3(0.0f, 1.0f, 0.0f), Slop_Rgb(1.30f, 0.32f, 0.22f), Slop_Rgb(1.30f, 0.32f, 0.22f), false, false);
}

struct SlopPlantMood
{
	float lid, scowl;  // of the eyes
	float open, smile; // of the mouth
	float brow;        // how far down the inner end
};

internal void Slop_PlantFace(struct SlopSculpt *s, struct SlopPose body, const struct SlopPlantMood *m)
{
	const struct SlopRgb lid = {0.44f, 0.20f, 0.56f}, rim = {0.16f, 0.06f, 0.20f};
	const struct SlopMouth mouth = {38.0f, 33.0f, m->open, m->smile, 5, 4, 14.0f, 9.0f, 7.0f, Slop_Rgb(0.50f, 0.22f, 0.60f)};
	Slop_Mouth(s, Slop_Joint(body, 0.0f, 72.0f, 84.0f, 0.0f, 4.0f, 0.0f), &mouth);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		Slop_Eye(s, Slop_Joint(body, 27.0f * x, 122.0f, 54.0f, 14.0f * x, -8.0f, 0.0f), 23.0f, m->lid, m->scowl, 0.28f, side < 0, false, lid, rim);
		// A heavy brow of its own skin.
		const struct SlopRib brow[4] = {{5.0f * x, 138.0f - m->brow, 75.0f, 6.0f, 6.0f},
		                                {24.0f * x, 144.0f - 0.4f * m->brow, 74.0f, 9.0f, 8.0f},
		                                {46.0f * x, 148.0f + 0.1f * m->brow, 56.0f, 8.0f, 7.0f},
		                                {58.0f * x, 150.0f + 0.3f * m->brow, 37.0f, 4.0f, 4.0f}};
		s->pose = body;
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		s->lift = 34.0f;
		Slop_Limb(s, brow, 4, 5, Slop_V3(0.0f, 1.0f, 0.0f), lid, Slop_Scale(lid, 0.8f), true, true);
	}
	s->pose = body;
}

// An arm like a root: over the elbow to the wrist, and the hand on from there.
internal void Slop_PlantArm(struct SlopSculpt *s, struct SlopPose body, float side, struct SlopV3 elbow, struct SlopV3 wrist, float yaw, float pitch,
                            float roll, float fist)
{
	const struct SlopV3 root = {76.0f * side, 100.0f, 0.0f}, mid = Slop_LerpV3(elbow, wrist, 0.5f);
	const struct SlopRib arm[4] = {{root.x, root.y, root.z, 11.0f, 11.0f},
	                               {elbow.x, elbow.y, elbow.z, 8.5f, 8.5f},
	                               {mid.x, mid.y, mid.z, 8.0f, 8.0f},
	                               {wrist.x, wrist.y, wrist.z, 9.0f, 9.0f}};
	const b32 steep = fabsf(wrist.y - elbow.y) > fabsf(wrist.z - elbow.z);
	s->pose = body;
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Limb(s, arm, 4, 6, steep ? Slop_V3(0.0f, 0.0f, 1.0f) : Slop_V3(0.0f, 1.0f, 0.0f), s_slopStemDark, s_slopStem, false, false);
	Slop_Hand(s, Slop_Sized(Slop_Joint(body, wrist.x, wrist.y, wrist.z, yaw, pitch, roll), -0.62f * side, 0.62f, 0.62f), fist, SLOP_FLAT, s_slopStem,
	          s_slopStemDark);
	s->pose = body;
}

// One of the runners, or with its feet in, one that rolls.
internal void Slop_ShapeEggplant(struct SlopSculpt *s, s32 frame)
{
	const b32 tucked = frame == SLOP_PLANT_FRAMES - 1;
	const float a = tucked ? 0.0f : (float)frame / (SLOP_PLANT_FRAMES - 1) * 6.2831853f, moves = tucked ? 0.0f : 1.0f;
	const struct SlopPose ground = s->pose;
	const struct SlopPlantMood mood = {0.36f, 0.44f, 22.0f, -7.0f, 14.0f};
	Slop_Shade(s, 92.0f, 88.0f);
	Slop_PlantFeet(s, ground, a, 34.0f, tucked);
	s->pose = Slop_Joint(ground, 0.0f, 46.0f + moves * 7.0f * fabsf(cosf(a)), 0.0f, moves * 5.0f * cosf(a), moves * -5.0f, moves * -6.0f * sinf(a));
	const struct SlopPose body = s->pose;
	Slop_PlantFruit(s);
	Slop_PlantLeaves(s, moves * a, true);
	Slop_PlantSkirt(s, a, moves * 7.0f);
	Slop_PlantFace(s, body, &mood);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side, swing = moves * -30.0f * cosf(a) * x;
		Slop_PlantArm(s, body, x, Slop_V3(104.0f * x, 82.0f, swing * 0.4f), Slop_V3(103.0f * x, 46.0f, swing * 1.2f + 18.0f), 0.0f, -60.0f, 0.0f, 0.7f);
	}
	s->pose = ground;
}

// An egg, standing on its broad end.
internal void Slop_EggIn(struct SlopSculpt *s, struct SlopV3 foot, float wide, float high, s32 sides)
{
	local_persist const float cut[7][2] = {{0.42f, 0.00f}, {0.84f, 0.13f}, {1.00f, 0.36f}, {0.92f, 0.58f}, {0.68f, 0.80f}, {0.36f, 0.95f}, {0.10f, 1.00f}};
	struct SlopRib ring[7];
	for (s32 i = 0; i < 7; i++)
	{
		const struct SlopRib r = {foot.x, foot.y + cut[i][1] * high, foot.z, cut[i][0] * wide, cut[i][0] * wide};
		ring[i] = r;
	}
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	Slop_Limb(s, ring, 7, sides, Slop_V3(0.0f, 0.0f, 1.0f), Slop_Scale(s_slopIvory, 0.78f), Slop_Scale(s_slopIvory, 0.98f), true, true);
}

// It keeps the egg shiny: in the long robe and with all the feathers there are. It
// faces the karts, and rubs to its left.
internal void Slop_ShapePriest(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_PRIEST_FRAMES * 6.2831853f, rub = sinf(a), reach = cosf(a);
	const struct SlopRgb white = {1.10f, 1.08f, 1.05f}, red = {1.34f, 0.28f, 0.18f}, gold = {1.66f, 1.16f, 0.30f}, teal = {0.20f, 0.74f, 0.66f};
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	const struct SlopPose ground = Slop_Sized(s->pose, -1.0f, 1.0f, 1.0f); // left-handed
	const struct SlopPlantMood mood = {0.58f, 0.10f, 17.0f, 6.0f, 2.0f};
	s->pose = ground;
	Slop_Shade(s, 104.0f, 104.0f);
	// It puts its whole back into it.
	s->pose = Slop_Joint(ground, 6.0f * reach, 40.0f, 0.0f, 6.0f * rub, 0.0f, 5.0f * reach);
	const struct SlopPose body = s->pose;
	Slop_PlantFruit(s);
	const struct SlopRib robe[4] = {{0.0f, 46.0f, 0.0f, 88.0f, 87.0f},
	                                {0.0f, 30.0f, 0.0f, 96.0f, 94.0f},
	                                {3.0f * reach, -4.0f, 0.0f, 101.0f, 99.0f},
	                                {6.0f * reach, -36.0f, 0.0f, 112.0f, 110.0f}};
	Slop_Brush(s, SLOP_TEX_WOVEN, 0.2f);
	s->lift = 8.0f;
	Slop_Limb(s, robe, 4, 12, ahead, white, white, false, false);
	// A string of eggs.
	for (s32 k = -2; k <= 2; k++)
	{
		const float turn = (float)k * 0.42f;
		s->lift = 20.0f;
		Slop_EggIn(s, Slop_V3(sinf(turn) * 92.0f, 20.0f + 5.0f * (float)(k * k), cosf(turn) * 90.0f), 11.0f, 28.0f, 5);
	}
	// Feathers from ear to ear, a band, and one more egg.
	for (s32 k = 0; k < 9; k++)
	{
		const float fan = ((float)k - 4.0f) / 4.0f, turn = fan * 1.25f, sway = 5.0f * sinf(a + (float)k * 0.5f), tall = 166.0f - 34.0f * fan * fan;
		const struct SlopV3 root = {3.0f + sinf(turn) * 34.0f, 160.0f + cosf(turn) * 22.0f, -24.0f}, way = {sinf(turn), cosf(turn), -0.10f};
		const struct SlopRgb c = (k & 1) ? gold : ((k % 4 == 0) ? red : teal);
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, root, Slop_Add(root, Slop_Add(Slop_Mul(way, tall * 0.62f), Slop_V3(sway * 0.5f, 0.0f, 0.0f))),
		           Slop_Add(root, Slop_Add(Slop_Mul(way, tall), Slop_V3(sway, 0.0f, -10.0f))), Slop_V3(cosf(turn) * 17.0f, -sinf(turn) * 17.0f, 0.0f), 5.0f, c,
		           Slop_Scale(c, 0.55f));
	}
	const struct SlopRib band[3] = {{2.0f, 160.0f, -4.0f, 53.0f, 53.0f}, {3.0f, 173.0f, -7.0f, 50.0f, 50.0f}, {3.0f, 186.0f, -9.0f, 45.0f, 45.0f}};
	Slop_Brush(s, SLOP_TEX_WOVEN, 0.2f);
	s->lift = 24.0f;
	Slop_Limb(s, band, 3, 10, ahead, white, white, true, true);
	s->lift = 30.0f;
	Slop_EggIn(s, Slop_V3(3.0f, 156.0f, 46.0f), 13.0f, 34.0f, 6);
	Slop_PlantFace(s, body, &mood);
	// The arm that works, with a cloth in the hand, and the one on its hip.
	const float y = 122.0f + 48.0f * rub, z = 20.0f + 36.0f * reach;
	Slop_PlantArm(s, body, -1.0f, Slop_V3(-104.0f, 112.0f + 22.0f * rub, 6.0f + 14.0f * reach), Slop_V3(-122.0f, y - 4.0f, z - 10.0f), -30.0f, 10.0f, 80.0f,
	              0.2f);
	for (s32 k = -1; k <= 1; k += 2)
	{
		Slop_Brush(s, SLOP_TEX_WOVEN, 0.4f);
		s->plain = true;
		s->lift = 12.0f;
		Slop_Panel(s, Slop_V3(-134.0f, y + 30.0f, z - 32.0f), Slop_V3(-136.0f, y + 34.0f, z + 32.0f), Slop_V3(-128.0f, y - 38.0f - 8.0f * rub, z - 36.0f),
		           Slop_V3(-126.0f, y - 34.0f, z + 36.0f), Slop_V3((float)k, 0.1f, 0.0f), white, white);
	}
	Slop_PlantArm(s, body, 1.0f, Slop_V3(124.0f, 84.0f, 4.0f), Slop_V3(102.0f, 54.0f, 22.0f), -60.0f, -10.0f, 0.0f, 0.6f);
	s->pose = ground;
}

// It plays to the egg all day, on a guitar of its own size, sitting on a drum that
// nobody needs just now.
internal void Slop_ShapeBard(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_BARD_FRAMES * 6.2831853f, beat = sinf(a), slow = cosf(a);
	const struct SlopRgb white = {1.10f, 1.08f, 1.05f}, spruce = {1.62f, 1.10f, 0.52f}, cherry = {0.62f, 0.20f, 0.10f}, ebony = {0.24f, 0.13f, 0.10f},
	                     hole = {0.10f, 0.05f, 0.04f}, wood = {0.86f, 0.50f, 0.24f};
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f}, up = {0.0f, 1.0f, 0.0f};
	const struct SlopPose ground = s->pose;
	const struct SlopPlantMood mood = {0.80f, -0.10f, 15.0f + 5.0f * beat, 8.0f, -4.0f};
	Slop_Shade(s, 96.0f, 110.0f);
	// The drum.
	const struct SlopRib drum[5] = {{0.0f, 2.0f, 0.0f, 62.0f, 62.0f},
	                                {0.0f, 12.0f, 0.0f, 70.0f, 70.0f},
	                                {0.0f, 46.0f, 0.0f, 60.0f, 60.0f},
	                                {0.0f, 78.0f, 0.0f, 76.0f, 76.0f},
	                                {0.0f, 86.0f, 0.0f, 70.0f, 70.0f}};
	Slop_Brush(s, SLOP_TEX_WOVEN, 0.2f);
	Slop_Limb(s, drum, 5, 12, ahead, white, white, true, true);
	// Both feet out in front, one of them keeping time.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = 40.0f * (float)side, tap = (side > 0) ? 16.0f * SLOP_MAX(beat, 0.0f) : 0.0f;
		const struct SlopRib leg[4] = {{x * 0.8f, 96.0f, 52.0f, 13.0f, 13.0f},
		                               {x, 84.0f, 96.0f, 12.0f, 12.0f},
		                               {x * 1.05f, 46.0f, 106.0f, 11.0f, 11.0f},
		                               {x * 1.1f, 14.0f, 104.0f, 11.0f, 11.0f}};
		s->pose = ground;
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, leg, 4, 6, (side > 0) ? Slop_V3(1.0f, 0.0f, 0.0f) : Slop_V3(-1.0f, 0.0f, 0.0f), s_slopStemDark, s_slopStem, false, false);
		s->pose = Slop_Joint(ground, x * 1.1f, 0.0f, 106.0f, 14.0f * (float)side, tap, 0.0f);
		const struct SlopSlice foot[4] = {SLICE(0.0f, 10.0f, -14.0f, 11.0f, 9.0f, 9.0f, 0.9f, s_slopStemDark, s_slopStem),
		                                  SLICE(0.0f, 11.0f, 0.0f, 16.0f, 10.0f, 13.0f, 0.9f, s_slopStemDark, s_slopStem),
		                                  SLICE(0.0f, 9.0f, 24.0f, 20.0f, 8.0f, 9.0f, 0.9f, s_slopStemDark, s_slopStem),
		                                  SLICE(0.0f, 8.0f, 40.0f, 18.0f, 7.0f, 7.0f, 0.9f, s_slopStemDark, s_slopStem)};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Body(s, foot, 4, 7, true, true);
	}
	s->pose = Slop_Joint(ground, 0.0f, 92.0f + 3.0f * fabsf(beat), 0.0f, 5.0f * slow, 0.0f, 5.0f * beat);
	const struct SlopPose body = s->pose;
	Slop_PlantFruit(s);
	Slop_PlantLeaves(s, a * 0.5f, true);
	Slop_PlantFace(s, body, &mood);
	// The guitar: its neck up to the left hand, its face to the front.
	struct SlopPose guitar;
	const struct SlopV3 neck = Slop_Unit(Slop_V3(0.95f, 0.30f, -0.06f)), face = Slop_Unit(Slop_Cross(neck, Slop_Cross(Slop_V3(0.0f, 0.10f, 1.0f), neck)));
	guitar.at = Slop_Placed(&body, Slop_V3(-28.0f, 22.0f, 100.0f));
	guitar.x = Slop_PlacedWay(&body, Slop_Cross(face, neck));
	guitar.y = Slop_PlacedWay(&body, face);
	guitar.z = Slop_PlacedWay(&body, neck);
	s->pose = guitar;
	const struct SlopSlice box[9] = {
	    SLICE(0.0f, 0.0f, -64.0f, 16.0f, 11.0f, 11.0f, 0.4f, cherry, spruce), SLICE(0.0f, 0.0f, -58.0f, 40.0f, 13.0f, 13.0f, 0.4f, cherry, spruce),
	    SLICE(0.0f, 0.0f, -38.0f, 54.0f, 14.0f, 13.0f, 0.4f, cherry, spruce), SLICE(0.0f, 0.0f, -12.0f, 52.0f, 14.0f, 13.0f, 0.4f, cherry, spruce),
	    SLICE(0.0f, 0.0f, 10.0f, 36.0f, 13.0f, 13.0f, 0.4f, cherry, spruce),  SLICE(0.0f, 0.0f, 28.0f, 38.0f, 13.0f, 13.0f, 0.4f, cherry, spruce),
	    SLICE(0.0f, 0.0f, 44.0f, 40.0f, 13.0f, 13.0f, 0.4f, cherry, spruce),  SLICE(0.0f, 0.0f, 58.0f, 29.0f, 12.0f, 12.0f, 0.4f, cherry, spruce),
	    SLICE(0.0f, 0.0f, 64.0f, 12.0f, 10.0f, 10.0f, 0.4f, cherry, spruce)};
	Slop_Brush(s, SLOP_FLAT, 0.5f);
	s->lift = 26.0f;
	Slop_Body(s, box, 9, 8, true, true);
	{
		struct SlopRib ring[2] = {{0.0f, 13.6f, 14.0f, 14.0f, 14.0f}, {0.0f, 14.6f, 14.0f, 14.0f, 14.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->lift = 34.0f;
		Slop_Limb(s, ring, 2, 8, ahead, hole, hole, false, true);
		const struct SlopRib board[3] = {{0.0f, 15.0f, 24.0f, 7.0f, 4.0f}, {0.0f, 16.0f, 90.0f, 6.0f, 4.0f}, {0.0f, 16.0f, 152.0f, 6.0f, 4.0f}},
		                     head[3] = {{0.0f, 15.0f, 150.0f, 8.0f, 4.0f}, {0.0f, 11.0f, 160.0f, 12.0f, 4.0f}, {0.0f, 4.0f, 184.0f, 13.0f, 4.0f}},
		                     bridge[2] = {{-20.0f, 15.0f, -28.0f, 5.0f, 3.0f}, {20.0f, 15.0f, -28.0f, 5.0f, 3.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 36.0f;
		Slop_Limb(s, board, 3, 4, up, ebony, ebony, false, false);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 30.0f;
		Slop_Limb(s, head, 3, 4, up, cherry, wood, false, true);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 34.0f;
		Slop_Limb(s, bridge, 2, 4, up, ebony, ebony, true, true);
		for (s32 k = -1; k <= 1; k++)
		{
			const float x = 3.4f * (float)k;
			Slop_Brush(s, SLOP_FLAT, 0.0f);
			s->lift = 40.0f;
			Slop_Panel(s, Slop_V3(x + 0.9f, 19.5f, 152.0f), Slop_V3(x - 0.9f, 19.5f, 152.0f), Slop_V3(x + 1.2f, 19.0f, -28.0f),
			           Slop_V3(x - 1.2f, 19.0f, -28.0f), up, s_slopIvory, s_slopIvory);
		}
	}
	// One hand up and down over the strings, the other from chord to chord.
	const float chord = (frame < SLOP_BARD_FRAMES / 2) ? 0.0f : -20.0f;
	const struct SlopV3 grip = Slop_Add(Slop_V3(-28.0f, 22.0f, 100.0f), Slop_Mul(neck, 134.0f + chord));
	s->lift = 44.0f;
	Slop_PlantArm(s, body, 1.0f, Slop_V3(122.0f, 58.0f, 46.0f), Slop_Add(grip, Slop_V3(8.0f, -26.0f, 0.0f)), -40.0f, 52.0f, 0.0f, 0.9f);
	Slop_PlantArm(s, body, -1.0f, Slop_V3(-112.0f, 66.0f, 54.0f), Slop_V3(-52.0f, 34.0f + 18.0f * beat, 124.0f), 72.0f, -22.0f + 16.0f * beat, 0.0f, 0.5f);
	s->pose = ground;
}

#define SLOP_BEARER_EGG 206.0f // how high

// It brings an egg, both hands on it, and looks neither left nor right.
internal void Slop_ShapeBearer(struct SlopSculpt *s, s32 frame)
{
	const b32 bare = frame == SLOP_BEARER_BARE;
	const float a = (bare ? 0.25f : ((float)frame / SLOP_BEARER_FRAMES)) * 6.2831853f;
	const struct SlopRgb white = {1.10f, 1.08f, 1.05f};
	const struct SlopPose ground = s->pose;
	const struct SlopPlantMood mood = {0.20f, -0.30f, 9.0f, -4.0f, -9.0f};
	Slop_Shade(s, 92.0f, 88.0f);
	Slop_PlantFeet(s, ground, a, 26.0f, false);
	s->pose = Slop_Joint(ground, 0.0f, 46.0f + 5.0f * fabsf(cosf(a)), 0.0f, 3.0f * cosf(a), 0.0f, -4.0f * sinf(a));
	const struct SlopPose body = s->pose;
	Slop_PlantFruit(s);
	Slop_PlantLeaves(s, a, false);
	Slop_PlantSkirt(s, a, 5.0f);
	Slop_PlantFace(s, body, &mood);
	struct SlopRib ring[9];
	for (s32 i = 0; i < 9; i++)
	{
		const float turn = (float)(i % 8) / 8.0f * 6.2831853f;
		const struct SlopRib r = {5.0f + sinf(turn) * 32.0f, 206.0f, -10.0f + cosf(turn) * 32.0f, 11.0f, 11.0f};
		ring[i] = r;
	}
	Slop_Brush(s, SLOP_TEX_WOVEN, 0.2f);
	s->lift = 30.0f;
	Slop_Limb(s, ring, 9, 5, Slop_V3(0.0f, 1.0f, 0.0f), white, white, false, false);
	s->lift = 32.0f;
	Slop_EggIn(s, Slop_V3(5.0f, SLOP_BEARER_EGG, -10.0f), bare ? 0.2f : 58.0f, bare ? 0.2f : 150.0f, 10);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		s->lift = 36.0f;
		Slop_PlantArm(s, body, x, Slop_V3(116.0f * x, 148.0f, 6.0f), Slop_V3(76.0f * x, 216.0f, 2.0f), -14.0f * x, 66.0f, 0.0f, 0.15f);
	}
	s->pose = ground;
}

// How wide an egg of 1 is at this height.
internal float Slop_EggWide(float at)
{
	local_persist const float cut[7][2] = {{0.42f, 0.00f}, {0.84f, 0.13f}, {1.00f, 0.36f}, {0.92f, 0.58f}, {0.68f, 0.80f}, {0.36f, 0.95f}, {0.10f, 1.00f}};
	s32 i = 0;
	while ((i < 5) && (at > cut[i + 1][1]))
	{
		i++;
	}
	return Slop_Lerp(cut[i][0], cut[i + 1][0], Slop_Clamp((at - cut[i][1]) / (cut[i + 1][1] - cut[i][1]), 0.0f, 1.0f));
}

// The egg on somebody's head, which goes by the rules for TNT and is drawn at half its
// size like one. Somebody wants to get out: with every frame it is cracked further open.
internal void Slop_ShapeWornEgg(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		TEETH = 18
	};
	local_persist const float gape[SLOP_WORN_EGG_FRAMES] = {0.05f, 2.5f, 7.0f, 13.0f};
	const float wide = 92.0f, high = 236.0f, open = gape[frame];
	const struct SlopRgb glow = {2.00f, 1.05f, 0.22f}, deep = {1.70f, 0.42f, 0.10f}, lid = {1.72f, 1.34f, 0.50f}, rim = {0.36f, 0.22f, 0.10f};
	const struct SlopPose root = s->pose;
	s->lift = 0.0f;
	Slop_EggIn(s, Slop_V3(0.0f, -8.0f, 0.0f), wide, high, 12);
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->lift = 14.0f;
	for (s32 i = 0; i < TEETH; i++)
	{
		struct SlopV3 mid[2], out[2];
		for (s32 k = 0; k < 2; k++)
		{
			const float turn = (float)((i + k) % TEETH) / TEETH * 6.2831853f, at = 0.54f + ((((i + k) & 1) != 0) ? 0.055f : -0.055f);
			const float far = Slop_EggWide(at) * wide * 1.045f;
			out[k] = Slop_V3(sinf(turn), 0.1f, cosf(turn));
			mid[k] = Slop_V3(sinf(turn) * far, high * at - 8.0f, cosf(turn) * far);
		}
		const struct SlopV3 up = {0.0f, open, 0.0f};
		Slop_Panel(s, Slop_Add(mid[0], up), Slop_Add(mid[1], up), Slop_Sub(mid[0], up), Slop_Sub(mid[1], up), Slop_Add(out[0], out[1]), glow, deep);
	}
	// It looks back, at whoever is behind that kart.
	s->lift = 20.0f;
	const float size = (frame == SLOP_WORN_EGG_FRAMES - 1) ? 24.0f : 0.05f;
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		Slop_Eye(s, Slop_Joint(root, 30.0f * x, high * 0.54f - 8.0f, -84.0f, 180.0f - 19.0f * x, 0.0f, 0.0f), size, 0.34f, -0.10f, 0.12f, side > 0, true, lid,
		         rim);
	}
	s->pose = root;
}

// ------------------------------------------------------------------ in the egg

// The one who was in there all the time, up to the neck.
internal void Slop_ShapeChick(struct SlopSculpt *s, s32 frame)
{
	local_persist const float lid[SLOP_CHICK_FRAMES] = {0.06f, 0.34f, 0.72f, 0.98f};
	const struct SlopRgb olive = {1.00f, 0.78f, 0.34f}, yellow = {1.72f, 1.34f, 0.50f}, cream = {1.80f, 1.60f, 1.00f};
	const struct SlopSlice neck[6] = {
	    SLICE(0.0f, -190.0f, -18.0f, 66.0f, 60.0f, 60.0f, 1.0f, cream, olive), SLICE(0.0f, -140.0f, -14.0f, 62.0f, 56.0f, 56.0f, 1.0f, cream, olive),
	    SLICE(0.0f, -96.0f, -8.0f, 48.0f, 44.0f, 44.0f, 1.0f, cream, olive),   SLICE(0.0f, -58.0f, -4.0f, 34.0f, 31.0f, 32.0f, 1.0f, yellow, olive),
	    SLICE(0.0f, -26.0f, -2.0f, 29.0f, 26.0f, 28.0f, 1.0f, yellow, olive),  SLICE(0.0f, 0.0f, 0.0f, 28.0f, 25.0f, 27.0f, 1.0f, yellow, olive),
	};
	s->pose = Slop_Sized(s->pose, 10.0f, 10.0f, 10.0f);
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
	Slop_Body(s, neck, 6, 12, false, false);
	Slop_GoslingFace(s, lid[frame]);
}

// ------------------------------------------------------------------ when it rains

// One leaf keeps the rain off two of them, if they stand close.
internal void Slop_ShapeLeaf(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 9
	};
	const struct SlopRgb rib = {0.86f, 0.98f, 0.40f}, light = {0.34f, 0.74f, 0.22f}, dark = {0.16f, 0.44f, 0.15f};
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	(void)frame;
	const struct SlopRib stem[4] = {
	    {0.0f, -10.0f, -20.0f, 7.0f, 7.0f}, {0.0f, 80.0f, -36.0f, 6.0f, 6.0f}, {0.0f, 150.0f, -50.0f, 5.0f, 5.0f}, {0.0f, 186.0f, -70.0f, 5.0f, 5.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, stem, 4, 5, ahead, rib, rib, false, false);
	for (s32 i = 0; i + 1 < ROWS; i++)
	{
		struct SlopV3 mid[2], edge[2][2][2];
		for (s32 k = 0; k < 2; k++)
		{
			// Broad, and bent over at the tip. Its edge has notches where the wind was.
			const float t = (float)(i + k) / (float)(ROWS - 1),
			            wide = 128.0f * powf(sinf(3.1416f * powf(t, 0.72f) * 0.97f + 0.08f), 0.7f) * ((((i + k) & 1) != 0) ? 0.90f : 1.0f);
			mid[k] = Slop_V3(0.0f, 186.0f + 46.0f * sinf(t * 2.7f) - 96.0f * t * t * t, -78.0f + 268.0f * t);
			for (s32 side = 0; side < 2; side++)
			{
				const float x = side ? 1.0f : -1.0f;
				edge[k][side][0] = Slop_Add(mid[k], Slop_V3(x * wide * 0.55f, 10.0f, -4.0f));
				edge[k][side][1] = Slop_Add(mid[k], Slop_V3(x * wide, -26.0f, -16.0f));
			}
		}
		const struct SlopRgb own = Slop_Scale(light, (i & 1) ? 0.90f : 1.04f);
		for (s32 side = 0; side < 2; side++)
		{
			for (s32 face = -1; face <= 1; face += 2)
			{
				const struct SlopV3 out = {0.0f, (float)face, 0.0f};
				const struct SlopCorner a = Slop_Corner(mid[0], rib, 0.0f, 0.0f), b = Slop_Corner(edge[0][side][0], own, 0.0f, 0.0f),
				                        c = Slop_Corner(mid[1], rib, 0.0f, 0.0f), d = Slop_Corner(edge[1][side][0], own, 0.0f, 0.0f),
				                        e = Slop_Corner(edge[0][side][1], dark, 0.0f, 0.0f), f = Slop_Corner(edge[1][side][1], dark, 0.0f, 0.0f);
				Slop_Brush(s, SLOP_FLAT, 0.2f);
				Slop_Four(s, &a, &b, &c, &d, out, side == 0);
				Slop_Four(s, &b, &e, &d, &f, out, side == 0);
			}
		}
	}
}

#undef SLICE

#endif
