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
#define SLOP_ROOSTER_FRAMES                                  8
#define SLOP_GRANDMA_FRAMES                                  6 // from the lap to the lips
#define SLOP_FROG_FRAMES                                     4 // sits, ducks, flies, lands
#define SLOP_CHICK_FRAMES                                    4 // awake, blinks

#define SLICE(x, y, z, wide, front, back, box, belly, spine) {x, y, z, wide, front, back, box, belly, spine}

// ------------------------------------------------------------------ snakes

// Skin with a zigzag down the middle of the back.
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

// An adder on its way over the rocks, head up. One wave of its body goes by in
// eight frames.
internal void Slop_ShapeViper(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 16
	};
	const float phase = (float)frame / SLOP_VIPER_FRAMES * 6.2831853f;
	const struct SlopRgb pale = {1.12f, 1.08f, 0.92f}, grey = {1.0f, 1.0f, 1.0f}, crown = {0.62f, 0.60f, 0.56f}, chin = {1.30f, 1.24f, 0.96f};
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

// The one in the lake: neck and head out of the water, frame by frame from a shut
// mouth to a yawn. Its neck goes on well below the water.
internal void Slop_ShapeSerpent(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 12
	};
	const float open = (float)frame / (SLOP_SERPENT_FRAMES - 1);
	const struct SlopRgb pale = {1.20f, 1.24f, 0.92f}, skin = {0.60f, 1.02f, 0.92f}, crown = {0.30f, 0.62f, 0.56f}, chin = {1.24f, 1.26f, 0.80f},
	                     fin = {1.36f, 0.62f, 0.24f};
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

// A loop of it over the jetty, both ends in the lake. It slides through itself:
// eight frames move the pattern on by one zigzag.
internal void Slop_ShapeLoop(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 16
	};
	const struct SlopRgb pale = {1.20f, 1.24f, 0.92f}, skin = {0.60f, 1.02f, 0.92f}, fin = {1.36f, 0.62f, 0.24f};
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

// ------------------------------------------------------------------ vegetables

// An eggplant with somewhere to be.
internal void Slop_ShapeEggplant(struct SlopSculpt *s, s32 frame)
{
	const b32 tucked = frame == SLOP_PLANT_FRAMES - 1;
	const float a = (float)frame / (SLOP_PLANT_FRAMES - 1) * 6.2831853f;
	const struct SlopRgb plum = {0.62f, 0.21f, 0.74f}, dark = {0.38f, 0.11f, 0.50f}, green = {0.44f, 0.80f, 0.20f}, moss = {0.24f, 0.50f, 0.13f};
	const struct SlopRgb boot = {0.86f, 0.56f, 0.14f}, sole = {0.34f, 0.20f, 0.10f}, sock = {1.30f, 1.24f, 1.10f}, lid = {0.44f, 0.20f, 0.56f},
	                     rim = {0.16f, 0.06f, 0.20f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f}, ahead = {0.0f, 0.0f, 1.0f};
	const struct SlopPose ground = s->pose;
	Slop_Shade(s, 92.0f, 88.0f);

	// Rubber boots.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float step = tucked ? 0.0f : sinf(a) * (float)side, lift = 22.0f * SLOP_MAX(step, 0.0f), reach = tucked ? 0.0f : 34.0f * cosf(a) * (float)side;
		const float x = 36.0f * (float)side, high = tucked ? 34.0f : 0.0f;
		const struct SlopRib leg[3] = {{x * 0.8f, 66.0f, 0.0f, 11.0f, 11.0f},
		                               {x * 0.95f, 50.0f + lift * 0.6f + high * 0.3f, reach * 0.5f, 10.0f, 10.0f},
		                               {x, 34.0f + lift + high, reach, 11.0f, 11.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, leg, 3, 5, ahead, sock, sock, false, false);
		s->pose = Slop_Joint(ground, x, lift + high, reach, 10.0f * (float)side, -26.0f * SLOP_MAX(step, 0.0f), 0.0f);
		const struct SlopSlice foot[5] = {
		    SLICE(0.0f, 14.0f, -20.0f, 15.0f, 13.0f, 12.0f, 0.8f, sole, boot), SLICE(0.0f, 14.0f, 4.0f, 18.0f, 13.0f, 14.0f, 0.8f, sole, boot),
		    SLICE(0.0f, 13.0f, 28.0f, 20.0f, 12.0f, 13.0f, 0.8f, sole, boot), SLICE(0.0f, 12.0f, 42.0f, 16.0f, 11.0f, 8.0f, 0.8f, sole, boot),
		    SLICE(0.0f, 9.0f, 48.0f, 7.0f, 6.0f, 4.0f, 1.0f, sole, boot)};
		const struct SlopRib shaft[3] = {{0.0f, 18.0f, -4.0f, 15.0f, 16.0f}, {0.0f, 36.0f, -5.0f, 15.0f, 15.0f}, {0.0f, 40.0f, -5.0f, 18.0f, 18.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.25f);
		Slop_Body(s, foot, 5, 7, true, true);
		Slop_Brush(s, SLOP_FLAT, 0.25f);
		Slop_Limb(s, shaft, 3, 7, ahead, boot, boot, false, true);
		s->pose = ground;
	}

	// The body: heavy below, narrow above, and leaning into each step.
	const float bob = tucked ? 0.0f : 7.0f * fabsf(cosf(a)), sway = tucked ? 0.0f : 6.0f * sinf(a);
	s->pose = Slop_Joint(ground, 0.0f, 46.0f + bob, 0.0f, tucked ? 0.0f : 5.0f * cosf(a), tucked ? 0.0f : -5.0f, -sway);
	const struct SlopPose body = s->pose;
	const struct SlopSlice fruit[9] = {
	    SLICE(0.0f, -2.0f, 0.0f, 20.0f, 20.0f, 20.0f, 1.0f, dark, dark),    SLICE(0.0f, 8.0f, 0.0f, 58.0f, 56.0f, 56.0f, 1.0f, dark, dark),
	    SLICE(0.0f, 36.0f, 1.0f, 84.0f, 82.0f, 80.0f, 1.0f, plum, dark),    SLICE(0.0f, 70.0f, 1.0f, 88.0f, 86.0f, 84.0f, 1.0f, plum, plum),
	    SLICE(0.0f, 104.0f, 0.0f, 77.0f, 75.0f, 75.0f, 1.0f, plum, plum),   SLICE(1.0f, 136.0f, -2.0f, 61.0f, 59.0f, 60.0f, 1.0f, plum, plum),
	    SLICE(3.0f, 164.0f, -5.0f, 49.0f, 47.0f, 48.0f, 1.0f, plum, plum),  SLICE(5.0f, 184.0f, -9.0f, 38.0f, 36.0f, 37.0f, 1.0f, plum, dark),
	    SLICE(6.0f, 194.0f, -11.0f, 22.0f, 20.0f, 21.0f, 1.0f, dark, dark),
	};
	Slop_Brush(s, SLOP_TEX_EGGPLANT, 0.10f);
	Slop_Body(s, fruit, 9, 12, true, true);

	// Its hat: the leaves it grew under, and a crooked stalk.
	for (s32 k = 0; k < 6; k++)
	{
		const float turn = ((float)k + 0.3f) / 6.0f * 6.2831853f, x = sinf(turn), z = cosf(turn);
		const float droop = 22.0f + 9.0f * (float)(k & 1) + (tucked ? 0.0f : 5.0f * sinf(a * 2.0f + (float)k));
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 20.0f;
		Slop_Blade(s, Slop_V3(5.0f + x * 10.0f, 199.0f, -10.0f + z * 10.0f), Slop_V3(4.0f + x * 45.0f, 190.0f - droop * 0.35f, -8.0f + z * 45.0f),
		           Slop_V3(3.0f + x * 72.0f, 176.0f - droop * 1.7f, -7.0f + z * 72.0f), Slop_V3(z * 22.0f, 0.0f, -x * 22.0f), 6.0f, green, moss);
	}
	const struct SlopRib stalk[4] = {
	    {6.0f, 194.0f, -11.0f, 15.0f, 15.0f}, {5.0f, 212.0f, -13.0f, 9.0f, 9.0f}, {-2.0f, 228.0f, -18.0f, 8.0f, 8.0f}, {-14.0f, 240.0f, -22.0f, 10.0f, 10.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	s->lift = 24.0f;
	Slop_Limb(s, stalk, 4, 6, ahead, green, moss, false, true);

	// Not a happy vegetable.
	const struct SlopMouth mouth = {38.0f, 33.0f, 24.0f, -9.0f, 5, 4, 14.0f, 9.0f, 7.0f, Slop_Rgb(0.50f, 0.22f, 0.60f)};
	Slop_Mouth(s, Slop_Joint(body, 0.0f, 62.0f, 84.0f, 0.0f, 2.0f, 0.0f), &mouth);
	Slop_Eye(s, Slop_Joint(body, 27.0f, 118.0f, 55.0f, 14.0f, -8.0f, 0.0f), 23.0f, 0.36f, 0.44f, 0.28f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(body, -27.0f, 118.0f, 55.0f, -14.0f, -8.0f, 0.0f), 23.0f, 0.36f, 0.44f, 0.28f, true, false, lid, rim);
	// A heavy brow of its own skin.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib brow[4] = {{5.0f * x, 122.0f, 77.0f, 6.0f, 6.0f},
		                                {24.0f * x, 134.0f, 77.0f, 9.0f, 8.0f},
		                                {46.0f * x, 146.0f, 58.0f, 8.0f, 7.0f},
		                                {58.0f * x, 152.0f, 38.0f, 4.0f, 4.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		s->lift = 34.0f;
		Slop_Limb(s, brow, 4, 5, up, lid, Slop_Scale(lid, 0.8f), true, true);
		// Arms like roots, swinging.
		const float swing = tucked ? 0.0f : -30.0f * cosf(a) * x;
		const struct SlopRib arm[4] = {{76.0f * x, 96.0f, 0.0f, 9.0f, 9.0f},
		                               {98.0f * x, 84.0f, swing * 0.3f, 7.0f, 7.0f},
		                               {108.0f * x, 62.0f, swing * 0.8f + 6.0f, 7.0f, 7.0f},
		                               {104.0f * x, 44.0f, swing * 1.2f + 18.0f, 8.0f, 8.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, arm, 4, 5, ahead, moss, green, false, false);
		s->pose = body;
		Slop_Hand(s, Slop_Sized(Slop_Joint(body, 103.0f * x, 42.0f, swing * 1.2f + 20.0f, 0.0f, -60.0f, 0.0f), -0.62f * x, 0.62f, 0.62f), 0.7f, SLOP_FLAT,
		          green, moss);
		s->pose = body;
	}
	s->pose = ground;
}

// ------------------------------------------------------------------ poultry

// He keeps the egg shiny: faces the karts, and rubs to his left.
internal void Slop_ShapeRooster(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_ROOSTER_FRAMES * 6.2831853f;
	const struct SlopRgb rust = {1.40f, 0.66f, 0.30f}, gold = {1.72f, 1.16f, 0.42f}, cream = {1.76f, 1.52f, 1.02f}, red = {1.30f, 0.16f, 0.13f},
	                     blood = {0.76f, 0.07f, 0.09f};
	const struct SlopRgb leg = {1.36f, 0.90f, 0.20f}, claw = {0.84f, 0.48f, 0.12f}, teal = {0.12f, 0.42f, 0.40f}, ink = {0.10f, 0.16f, 0.26f},
	                     lid = {1.10f, 0.42f, 0.26f}, rim = {0.36f, 0.10f, 0.08f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f}, ahead = {0.0f, 0.0f, 1.0f};
	const struct SlopPose ground = Slop_Sized(s->pose, -1.0f, 1.0f, 1.0f); // left-winged
	s->pose = ground;
	Slop_Shade(s, 70.0f, 70.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = 24.0f * (float)side;
		const struct SlopRib shin[4] = {
		    {x * 0.9f, 78.0f, 0.0f, 17.0f, 19.0f}, {x, 58.0f, 2.0f, 9.0f, 10.0f}, {x * 1.1f, 42.0f, 4.0f, 5.5f, 5.5f}, {x * 1.2f, 8.0f, 0.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, shin, 4, 6, ahead, rust, leg, false, false);
		for (s32 k = 0; k < 4; k++)
		{
			const float turn = (k == 3) ? 3.14f : ((float)k - 1.0f) * 0.62f, far = (k == 3) ? 22.0f : 40.0f;
			const struct SlopRib toe[3] = {{x * 1.2f, 6.0f, 0.0f, 5.0f, 5.0f},
			                               {x * 1.2f + sinf(turn) * far * 0.6f, 7.0f, cosf(turn) * far * 0.6f, 4.5f, 4.5f},
			                               {x * 1.2f + sinf(turn) * far, 2.0f, cosf(turn) * far, 1.5f, 1.5f}};
			Slop_Brush(s, SLOP_FLAT, 0.3f);
			Slop_Limb(s, toe, 3, 4, up, leg, claw, false, true);
		}
	}
	// He puts his whole back into it.
	const float rub = sinf(a), reach = cosf(a);
	s->pose = Slop_Joint(ground, 6.0f * reach, 0.0f, 0.0f, 6.0f * rub, 0.0f, 5.0f * reach);
	const struct SlopPose body = s->pose;
	const struct SlopSlice trunk[9] = {
	    SLICE(0.0f, 128.0f, -84.0f, 16.0f, 14.0f, 14.0f, 1.0f, rust, rust), SLICE(0.0f, 112.0f, -62.0f, 34.0f, 28.0f, 25.0f, 1.0f, rust, rust),
	    SLICE(0.0f, 104.0f, -28.0f, 50.0f, 42.0f, 34.0f, 1.0f, gold, rust), SLICE(0.0f, 106.0f, 6.0f, 54.0f, 46.0f, 38.0f, 1.0f, gold, rust),
	    SLICE(0.0f, 122.0f, 32.0f, 46.0f, 40.0f, 36.0f, 1.0f, cream, gold), SLICE(0.0f, 148.0f, 40.0f, 36.0f, 32.0f, 32.0f, 1.0f, cream, gold),
	    SLICE(0.0f, 176.0f, 38.0f, 28.0f, 25.0f, 27.0f, 1.0f, cream, gold), SLICE(0.0f, 202.0f, 36.0f, 23.0f, 21.0f, 24.0f, 1.0f, gold, gold),
	    SLICE(0.0f, 218.0f, 36.0f, 21.0f, 20.0f, 21.0f, 1.0f, gold, gold),
	};
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
	Slop_Body(s, trunk, 9, 10, true, false);
	// Cape and tail, all of it feathers.
	for (s32 k = 0; k < 9; k++)
	{
		const float turn = (float)k / 9.0f * 6.2831853f, x = sinf(turn), z = cosf(turn);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 12.0f;
		Slop_Blade(s, Slop_V3(x * 22.0f, 200.0f, 37.0f + z * 22.0f), Slop_V3(x * 38.0f, 168.0f, 38.0f + z * 36.0f),
		           Slop_V3(x * 56.0f, 132.0f, 36.0f + z * 50.0f), Slop_V3(z * 13.0f, 0.0f, -x * 13.0f), 4.0f, gold, (k & 1) ? rust : cream);
	}
	for (s32 k = 0; k < 7; k++)
	{
		const float fan = ((float)k - 3.0f) / 3.0f, wag = 6.0f * reach;
		const struct SlopV3 root = {fan * 9.0f, 128.0f, -82.0f};
		const struct SlopRgb c = (k % 3 == 0) ? ink : ((k % 3 == 1) ? teal : blood);
		Slop_Brush(s, SLOP_FLAT, 0.5f);
		Slop_Blade(s, root, Slop_V3(fan * 42.0f + wag * 0.4f, 206.0f - 22.0f * fabsf(fan), -122.0f),
		           Slop_V3(fan * 96.0f + wag, 178.0f - 64.0f * fabsf(fan), -198.0f), Slop_V3(11.0f, 0.0f, 9.0f), 5.0f, c, Slop_Scale(c, 0.7f));
	}
	// The wing that works, with a cloth in it, and the one on his hip.
	{
		const float y = 176.0f + 48.0f * rub, z = 20.0f + 40.0f * reach;
		const struct SlopRib arm[5] = {{-42.0f, 142.0f, 14.0f, 20.0f, 13.0f},
		                               {-66.0f, 150.0f + 12.0f * rub, 12.0f + 8.0f * reach, 22.0f, 11.0f},
		                               {-90.0f, 160.0f + 28.0f * rub, 14.0f + 20.0f * reach, 20.0f, 9.0f},
		                               {-112.0f, y - 6.0f, z - 4.0f, 14.0f, 8.0f},
		                               {-124.0f, y, z, 7.0f, 6.0f}};
		Slop_Brush(s, SLOP_TEX_FLUFF, 0.25f);
		Slop_Limb(s, arm, 5, 6, up, rust, gold, false, true);
		const struct SlopRgb white = {1.10f, 1.08f, 1.05f};
		Slop_Brush(s, SLOP_TEX_CLOTH, 0.4f);
		s->plain = true;
		s->lift = 12.0f;
		Slop_Panel(s, Slop_V3(-134.0f, y + 26.0f, z - 30.0f), Slop_V3(-136.0f, y + 30.0f, z + 28.0f), Slop_V3(-126.0f, y - 34.0f - 8.0f * rub, z - 34.0f),
		           Slop_V3(-124.0f, y - 30.0f, z + 32.0f), Slop_V3(1.0f, 0.2f, 0.0f), white, white);
		Slop_Panel(s, Slop_V3(-134.0f, y + 26.0f, z - 30.0f), Slop_V3(-136.0f, y + 30.0f, z + 28.0f), Slop_V3(-126.0f, y - 34.0f - 8.0f * rub, z - 34.0f),
		           Slop_V3(-124.0f, y - 30.0f, z + 32.0f), Slop_V3(-1.0f, 0.0f, 0.0f), white, white);
		const struct SlopRib hip[5] = {{44.0f, 146.0f, 12.0f, 20.0f, 13.0f},
		                               {72.0f, 134.0f, 2.0f, 22.0f, 10.0f},
		                               {82.0f, 112.0f, -4.0f, 18.0f, 9.0f},
		                               {66.0f, 96.0f, 6.0f, 12.0f, 8.0f},
		                               {52.0f, 96.0f, 20.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_TEX_FLUFF, 0.25f);
		Slop_Limb(s, hip, 5, 6, ahead, rust, gold, false, true);
	}
	// The head stays where it is, and keeps an eye on you.
	s->pose = Slop_Joint(body, 0.0f, 226.0f, 38.0f, -6.0f * rub - 6.0f, 3.0f * reach, -5.0f * reach);
	const struct SlopPose head = s->pose;
	const struct SlopSlice skull[5] = {
	    SLICE(0.0f, 4.0f, -24.0f, 13.0f, 13.0f, 12.0f, 1.0f, gold, gold), SLICE(0.0f, 6.0f, -10.0f, 27.0f, 25.0f, 24.0f, 1.0f, gold, gold),
	    SLICE(0.0f, 5.0f, 8.0f, 29.0f, 26.0f, 26.0f, 1.0f, cream, gold), SLICE(0.0f, 3.0f, 22.0f, 23.0f, 20.0f, 20.0f, 1.0f, cream, gold),
	    SLICE(0.0f, 2.0f, 30.0f, 13.0f, 12.0f, 11.0f, 1.0f, gold, gold)};
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
	Slop_Body(s, skull, 5, 9, true, true);
	for (s32 k = 0; k < 4; k++)
	{
		const float z = 20.0f - 14.0f * (float)k, high = (k == 1) ? 38.0f : ((k == 0) ? 26.0f : 32.0f - 4.0f * (float)k);
		const struct SlopRib comb[3] = {
		    {0.0f, 26.0f, z, 6.0f, 10.0f}, {0.0f, 32.0f + high * 0.5f, z - 4.0f, 7.0f, 10.0f}, {2.0f * reach, 32.0f + high, z - 10.0f, 4.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		s->lift = 8.0f;
		Slop_Limb(s, comb, 3, 5, ahead, blood, red, false, true);
	}
	const struct SlopSlice upper[4] = {
	    SLICE(0.0f, 3.0f, 24.0f, 13.0f, 3.0f, 12.0f, 0.9f, claw, leg), SLICE(0.0f, 3.0f, 40.0f, 10.0f, 3.0f, 10.0f, 0.9f, claw, leg),
	    SLICE(0.0f, 0.0f, 54.0f, 6.0f, 3.0f, 8.0f, 0.9f, claw, leg), SLICE(0.0f, -9.0f, 62.0f, 2.0f, 2.0f, 3.0f, 1.0f, claw, leg)};
	const struct SlopSlice under[3] = {SLICE(0.0f, -8.0f, 22.0f, 10.0f, 5.0f, 2.0f, 0.9f, claw, leg),
	                                   SLICE(0.0f, -10.0f, 38.0f, 8.0f, 5.0f, 2.0f, 0.9f, claw, leg),
	                                   SLICE(0.0f, -9.0f, 50.0f, 3.0f, 2.0f, 2.0f, 1.0f, claw, leg)};
	Slop_Brush(s, SLOP_FLAT, 0.35f);
	s->lift = 14.0f;
	Slop_Body(s, upper, 4, 7, false, true);
	Slop_Brush(s, SLOP_FLAT, 0.35f);
	Slop_Body(s, under, 3, 6, false, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib wattle[4] = {{8.0f * x, -10.0f, 28.0f, 5.0f, 4.0f},
		                                  {10.0f * x, -22.0f, 29.0f + 2.0f * reach, 7.0f, 5.0f},
		                                  {10.0f * x, -36.0f, 28.0f + 5.0f * reach, 8.0f, 6.0f},
		                                  {9.0f * x, -44.0f, 27.0f + 6.0f * reach, 3.0f, 3.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		s->lift = 16.0f;
		Slop_Limb(s, wattle, 4, 5, ahead, red, blood, false, true);
	}
	Slop_Eye(s, Slop_Joint(head, 16.0f, 18.0f, 16.0f, 26.0f, 2.0f, 0.0f), 13.0f, 0.34f, 0.40f, 0.22f, false, false, lid, rim);
	Slop_Eye(s, Slop_Joint(head, -16.0f, 18.0f, 16.0f, -26.0f, 2.0f, 0.0f), 13.0f, 0.34f, 0.40f, 0.22f, true, false, lid, rim);
	s->pose = ground;
}

// The one who was in there all the time, up to the neck.
internal void Slop_ShapeChick(struct SlopSculpt *s, s32 frame)
{
	local_persist const float lid[SLOP_CHICK_FRAMES] = {0.30f, 0.52f, 0.80f, 0.98f};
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

// ------------------------------------------------------------------ people

// She has seen it all, and she has coffee.
internal void Slop_ShapeGrandma(struct SlopSculpt *s, s32 frame)
{
	const float sip = Slop_Smooth((float)frame / (SLOP_GRANDMA_FRAMES - 1));
	const struct SlopRgb wood = {0.90f, 0.52f, 0.26f}, oak = {0.62f, 0.32f, 0.16f}, skin = {1.52f, 1.06f, 0.82f}, blush = {1.50f, 0.74f, 0.62f},
	                     scarf = {1.0f, 1.0f, 1.0f};
	const struct SlopRgb dress = {0.34f, 0.46f, 0.86f}, navy = {0.18f, 0.24f, 0.52f}, wool = {1.36f, 1.26f, 1.06f}, slipper = {0.92f, 0.26f, 0.30f},
	                     china = {1.62f, 1.62f, 1.60f}, coffee = {0.28f, 0.13f, 0.07f};
	const struct SlopRgb lid = {1.36f, 0.88f, 0.70f}, rim = {0.50f, 0.26f, 0.20f}, glass = {0.86f, 0.62f, 0.16f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f}, ahead = {0.0f, 0.0f, 1.0f}, side = {1.0f, 0.0f, 0.0f};
	const struct SlopPose ground = s->pose;
	Slop_Shade(s, 96.0f, 112.0f);

	// The chair: two runners, four legs, arms and a tall back.
	for (s32 k = -1; k <= 1; k += 2)
	{
		const float x = 62.0f * (float)k;
		struct SlopRib runner[6];
		for (s32 i = 0; i < 6; i++)
		{
			const float t = (float)i / 5.0f * 2.0f - 1.0f;
			const struct SlopRib r = {x, 6.0f + 26.0f * t * t, t * 126.0f, 7.0f, 6.0f};
			runner[i] = r;
		}
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, runner, 6, 4, up, wood, wood, true, true);
		const struct SlopRib front[2] = {{x, 10.0f, 56.0f, 6.0f, 6.0f}, {x, 136.0f, 54.0f, 6.0f, 6.0f}},
		                     back[3] = {{x, 12.0f, -56.0f, 6.0f, 6.0f}, {x, 90.0f, -58.0f, 7.0f, 7.0f}, {x * 0.96f, 262.0f, -100.0f, 6.0f, 6.0f}};
		const struct SlopRib arm[4] = {{x, 138.0f, -66.0f, 8.0f, 5.0f},
		                               {x * 1.05f, 138.0f, 0.0f, 10.0f, 5.0f},
		                               {x * 1.05f, 140.0f, 58.0f, 11.0f, 5.0f},
		                               {x * 1.05f, 134.0f, 72.0f, 9.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, front, 2, 5, ahead, oak, wood, false, false);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, back, 3, 5, side, oak, wood, false, true);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, arm, 4, 5, up, wood, wood, true, true);
	}
	for (s32 k = 0; k < 5; k++)
	{
		const float x = ((float)k - 2.0f) * 24.0f;
		const struct SlopRib slat[2] = {{x, 84.0f, -60.0f, 5.0f, 5.0f}, {x * 0.96f, 250.0f, -98.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, slat, 2, 4, side, oak, wood, false, false);
	}
	{
		const struct SlopRib rail[3] = {{-66.0f, 248.0f, -98.0f, 10.0f, 6.0f}, {0.0f, 266.0f, -102.0f, 16.0f, 6.0f}, {66.0f, 248.0f, -98.0f, 10.0f, 6.0f}};
		const struct SlopSlice seat[3] = {SLICE(0.0f, 82.0f, -58.0f, 64.0f, 6.0f, 6.0f, 0.5f, oak, wood),
		                                  SLICE(0.0f, 78.0f, 0.0f, 68.0f, 6.0f, 6.0f, 0.5f, oak, wood),
		                                  SLICE(0.0f, 82.0f, 60.0f, 64.0f, 6.0f, 6.0f, 0.5f, oak, wood)};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, rail, 3, 6, ahead, wood, wood, true, true);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Body(s, seat, 3, 8, true, true);
	}

	// Slippers, stockings, and a skirt over most of it.
	for (s32 k = -1; k <= 1; k += 2)
	{
		const float x = 24.0f * (float)k;
		const struct SlopRib shin[3] = {{x, 78.0f, 74.0f, 15.0f, 15.0f}, {x, 50.0f, 78.0f, 14.0f, 14.0f}, {x, 24.0f, 74.0f, 12.0f, 12.0f}};
		const struct SlopSlice shoe[4] = {
		    SLICE(x, 13.0f, 60.0f, 13.0f, 11.0f, 14.0f, 0.9f, navy, slipper), SLICE(x, 12.0f, 82.0f, 16.0f, 10.0f, 15.0f, 0.9f, navy, slipper),
		    SLICE(x, 11.0f, 100.0f, 15.0f, 9.0f, 12.0f, 0.9f, navy, slipper), SLICE(x, 9.0f, 110.0f, 8.0f, 6.0f, 5.0f, 1.0f, navy, slipper)};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, shin, 3, 6, ahead, wool, wool, false, false);
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Body(s, shoe, 4, 7, true, true);
		const struct SlopRib ball[3] = {{x, 24.0f, 98.0f, 7.0f, 7.0f}, {x, 30.0f, 98.0f, 9.0f, 9.0f}, {x, 36.0f, 98.0f, 5.0f, 5.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		s->lift = 8.0f;
		Slop_Limb(s, ball, 3, 5, ahead, wool, wool, false, true);
	}
	const struct SlopSlice skirt[5] = {
	    SLICE(0.0f, 96.0f, -40.0f, 54.0f, 16.0f, 30.0f, 0.9f, dress, dress), SLICE(0.0f, 98.0f, 10.0f, 58.0f, 18.0f, 26.0f, 0.9f, dress, dress),
	    SLICE(0.0f, 98.0f, 56.0f, 58.0f, 20.0f, 20.0f, 0.86f, dress, dress), SLICE(0.0f, 82.0f, 82.0f, 56.0f, 22.0f, 16.0f, 0.84f, navy, dress),
	    SLICE(0.0f, 54.0f, 92.0f, 58.0f, 22.0f, 14.0f, 0.84f, navy, dress)};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Body(s, skirt, 5, 10, true, false);

	// A round body in a knitted cardigan.
	const struct SlopSlice trunk[6] = {
	    SLICE(0.0f, 96.0f, -26.0f, 54.0f, 48.0f, 34.0f, 0.95f, dress, wool), SLICE(0.0f, 124.0f, -28.0f, 60.0f, 54.0f, 36.0f, 0.95f, dress, wool),
	    SLICE(0.0f, 156.0f, -34.0f, 58.0f, 50.0f, 34.0f, 0.95f, wool, wool), SLICE(0.0f, 184.0f, -42.0f, 48.0f, 36.0f, 30.0f, 0.95f, wool, wool),
	    SLICE(0.0f, 200.0f, -44.0f, 30.0f, 24.0f, 24.0f, 1.0f, wool, wool),  SLICE(0.0f, 210.0f, -40.0f, 18.0f, 18.0f, 18.0f, 1.0f, skin, skin)};
	Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
	Slop_Body(s, trunk, 6, 10, false, false);
	// One hand rests, the other has the cup.
	{
		const struct SlopRib rest[4] = {{44.0f, 180.0f, -40.0f, 16.0f, 16.0f},
		                                {70.0f, 156.0f, -22.0f, 17.0f, 17.0f},
		                                {68.0f, 148.0f, 14.0f, 15.0f, 15.0f},
		                                {64.0f, 148.0f, 34.0f, 13.0f, 13.0f}};
		Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
		Slop_Limb(s, rest, 4, 6, up, wool, wool, true, false);
		Slop_Hand(s, Slop_Sized(Slop_Joint(ground, 63.0f, 150.0f, 36.0f, 0.0f, 10.0f, 0.0f), -0.55f, 0.55f, 0.55f), 0.35f, SLOP_FLAT, skin, blush);
		s->pose = ground;
		const struct SlopV3 hand = {-34.0f + 14.0f * sip, 150.0f + 74.0f * sip, 52.0f - 18.0f * sip}, elbow = {-78.0f, 146.0f + 22.0f * sip, 0.0f};
		const struct SlopRib arm[4] = {{-44.0f, 180.0f, -40.0f, 16.0f, 16.0f},
		                               {-70.0f, 158.0f + 12.0f * sip, -20.0f, 17.0f, 17.0f},
		                               {elbow.x, elbow.y, elbow.z, 16.0f, 16.0f},
		                               {hand.x - 10.0f, hand.y - 2.0f, hand.z - 10.0f, 13.0f, 13.0f}};
		Slop_Brush(s, SLOP_TEX_FLUFF, 0.2f);
		Slop_Limb(s, arm, 4, 6, up, wool, wool, true, false);
		Slop_Hand(s, Slop_Sized(Slop_Joint(ground, hand.x - 9.0f, hand.y, hand.z - 8.0f, 40.0f, 6.0f, 70.0f), 0.55f, 0.55f, 0.55f), 0.8f, SLOP_FLAT, skin,
		          blush);
		s->pose = Slop_Joint(ground, hand.x + 12.0f, hand.y - 14.0f, hand.z + 12.0f, 0.0f, 38.0f * sip, 0.0f);
		const struct SlopSlice cup[4] = {
		    SLICE(0.0f, 0.0f, 0.0f, 9.0f, 9.0f, 9.0f, 1.0f, china, china), SLICE(0.0f, 5.0f, 0.0f, 14.0f, 14.0f, 14.0f, 1.0f, china, china),
		    SLICE(0.0f, 18.0f, 0.0f, 18.0f, 18.0f, 18.0f, 1.0f, china, china), SLICE(0.0f, 27.0f, 0.0f, 19.0f, 19.0f, 19.0f, 1.0f, dress, dress)};
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		s->lift = 10.0f;
		Slop_Body(s, cup, 4, 8, true, false);
		const struct SlopSlice brew[2] = {SLICE(0.0f, 21.0f, 0.0f, 17.0f, 17.0f, 17.0f, 1.0f, coffee, coffee),
		                                  SLICE(0.0f, 24.0f, 0.0f, 17.0f, 17.0f, 17.0f, 1.0f, coffee, coffee)};
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->lift = 14.0f;
		Slop_Body(s, brew, 2, 8, false, true);
	}

	// Her face, small and wrinkled under the scarf, and the glasses that see everything.
	s->pose = Slop_Joint(ground, 0.0f, 236.0f, -26.0f, 0.0f, 9.0f * sip - 4.0f, 0.0f);
	const struct SlopPose head = s->pose;
	const struct SlopSlice face[7] = {
	    SLICE(0.0f, -30.0f, 6.0f, 16.0f, 16.0f, 16.0f, 1.0f, skin, skin), SLICE(0.0f, -22.0f, 6.0f, 32.0f, 30.0f, 28.0f, 1.0f, skin, skin),
	    SLICE(0.0f, -6.0f, 4.0f, 40.0f, 36.0f, 36.0f, 1.0f, blush, skin), SLICE(0.0f, 14.0f, 2.0f, 40.0f, 34.0f, 38.0f, 1.0f, skin, skin),
	    SLICE(0.0f, 32.0f, 0.0f, 34.0f, 30.0f, 34.0f, 1.0f, skin, skin),  SLICE(0.0f, 44.0f, -2.0f, 22.0f, 20.0f, 22.0f, 1.0f, skin, skin),
	    SLICE(0.0f, 48.0f, -2.0f, 6.0f, 6.0f, 6.0f, 1.0f, skin, skin)};
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	Slop_Body(s, face, 7, 10, true, true);
	const struct SlopRib nose[4] = {
	    {0.0f, 12.0f, 34.0f, 6.0f, 6.0f}, {0.0f, 4.0f, 46.0f, 8.0f, 8.0f}, {0.0f, -4.0f, 52.0f, 10.0f, 9.0f}, {0.0f, -8.0f, 46.0f, 7.0f, 6.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	s->lift = 8.0f;
	Slop_Limb(s, nose, 4, 6, up, skin, blush, false, true);
	const struct SlopMouth mouth = {19.0f, 34.0f, 9.0f, 7.0f, 2, 1, 6.0f, 5.0f, 3.5f, Slop_Rgb(1.24f, 0.62f, 0.52f)};
	Slop_Mouth(s, Slop_Joint(head, 0.0f, -17.0f, 37.0f, 0.0f, 4.0f, 0.0f), &mouth);
	for (s32 k = -1; k <= 1; k += 2)
	{
		const float x = (float)k;
		Slop_Eye(s, Slop_Joint(head, 17.0f * x, 14.0f, 25.0f, 10.0f * x, 0.0f, 0.0f), 13.5f, 0.44f, -0.12f, 0.36f, k < 0, false, lid, rim);
		struct SlopRib hoop[9];
		for (s32 i = 0; i < 9; i++)
		{
			const float t = (float)(i % 8) / 8.0f * 6.2831853f;
			const struct SlopRib r = {17.5f * x + sinf(t) * 18.0f, 14.0f + cosf(t) * 17.0f, 43.0f - 3.0f * fabsf(17.5f * x + sinf(t) * 18.0f) * 0.12f, 2.2f,
			                          2.2f};
			hoop[i] = r;
		}
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->lift = 20.0f;
		Slop_Limb(s, hoop, 9, 4, ahead, glass, glass, false, false);
	}
	// The scarf, knotted under the chin.
	const struct SlopSlice hood[5] = {
	    SLICE(0.0f, -6.0f, -4.0f, 45.0f, 26.0f, 42.0f, 1.0f, scarf, scarf), SLICE(0.0f, 14.0f, -4.0f, 46.0f, 28.0f, 46.0f, 1.0f, scarf, scarf),
	    SLICE(0.0f, 36.0f, -5.0f, 41.0f, 33.0f, 42.0f, 1.0f, scarf, scarf), SLICE(0.0f, 51.0f, -6.0f, 28.0f, 24.0f, 30.0f, 1.0f, scarf, scarf),
	    SLICE(0.0f, 58.0f, -8.0f, 8.0f, 8.0f, 8.0f, 1.0f, scarf, scarf)};
	struct SlopSkin k;
	Slop_Brush(s, SLOP_TEX_CLOTH, 0.2f);
	Slop_Stretch(&k, hood, 5, 12, 0, 0.0f, 2.0f, 2.0f);
	Slop_Cover(s, &k, 2, 4, 0, 12);
	Slop_Cover(s, &k, 0, 2, 2, 10);
	Slop_Close(s, &k, 4, 0.0f);
	for (s32 i = -1; i <= 1; i += 2)
	{
		const float x = (float)i;
		Slop_Brush(s, SLOP_TEX_CLOTH, 0.4f);
		Slop_Blade(s, Slop_V3(3.0f * x, -34.0f, 30.0f), Slop_V3(16.0f * x, -42.0f, 34.0f), Slop_V3(24.0f * x, -60.0f, 30.0f), Slop_V3(9.0f, 5.0f * x, 0.0f),
		           3.0f, scarf, scarf);
		const struct SlopRib band[3] = {{40.0f * x, -4.0f, 10.0f, 9.0f, 4.0f}, {27.0f * x, -26.0f, 20.0f, 9.0f, 4.0f}, {2.0f * x, -35.0f, 28.0f, 8.0f, 5.0f}};
		Slop_Brush(s, SLOP_TEX_CLOTH, 0.2f);
		s->lift = 6.0f;
		Slop_Limb(s, band, 3, 5, Slop_V3(x, 0.0f, 0.4f), scarf, scarf, false, true);
	}
	s->pose = ground;
}

// ------------------------------------------------------------------ and the rest

internal void Slop_ShapeFrog(struct SlopSculpt *s, s32 frame)
{
	local_persist const float high[SLOP_FROG_FRAMES] = {24.0f, 16.0f, 34.0f, 26.0f}, nod[SLOP_FROG_FRAMES] = {17.0f, 6.0f, 20.0f, -14.0f};
	const b32 flies = frame == 2;
	const struct SlopRgb green = {0.62f, 1.08f, 0.24f}, dark = {0.26f, 0.58f, 0.16f}, belly = {1.42f, 1.44f, 0.78f}, lid = {0.48f, 0.90f, 0.20f},
	                     rim = {0.16f, 0.30f, 0.08f};
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopPose ground = s->pose;
	Slop_Shade(s, 62.0f, 62.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib fold[5] = {{30.0f * x, 26.0f, -20.0f, 14.0f, 13.0f},
		                                {58.0f * x, 30.0f, -2.0f, 13.0f, 13.0f},
		                                {62.0f * x, 16.0f, -26.0f, 8.0f, 8.0f},
		                                {52.0f * x, 7.0f, -36.0f, 6.0f, 6.0f},
		                                {66.0f * x, 5.0f, -4.0f, 11.0f, 4.0f}};
		const struct SlopRib kick[5] = {{24.0f * x, 30.0f, -30.0f, 13.0f, 12.0f},
		                                {38.0f * x, 28.0f, -62.0f, 12.0f, 11.0f},
		                                {34.0f * x, 22.0f, -92.0f, 7.0f, 7.0f},
		                                {36.0f * x, 16.0f, -118.0f, 6.0f, 5.0f},
		                                {44.0f * x, 8.0f, -148.0f, 13.0f, 3.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, flies ? kick : fold, 5, 6, up, green, dark, false, true);
		const struct SlopRib hand[4] = {{26.0f * x, 24.0f, 24.0f, 8.0f, 8.0f},
		                                {40.0f * x, flies ? 26.0f : 16.0f, flies ? 46.0f : 32.0f, 6.0f, 6.0f},
		                                {42.0f * x, flies ? 22.0f : 7.0f, flies ? 66.0f : 38.0f, 5.0f, 5.0f},
		                                {48.0f * x, flies ? 18.0f : 4.0f, flies ? 82.0f : 52.0f, 9.0f, 3.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, hand, 4, 5, up, green, dark, false, true);
	}
	s->pose = Slop_Joint(ground, 0.0f, high[frame], 0.0f, 0.0f, nod[frame], 0.0f);
	const struct SlopPose body = s->pose;
	const struct SlopSlice trunk[7] = {
	    SLICE(0.0f, 2.0f, -50.0f, 10.0f, 7.0f, 8.0f, 1.0f, belly, dark),     SLICE(0.0f, 4.0f, -34.0f, 32.0f, 20.0f, 19.0f, 1.0f, belly, dark),
	    SLICE(0.0f, 8.0f, -8.0f, 44.0f, 28.0f, 27.0f, 0.95f, belly, green),  SLICE(0.0f, 14.0f, 18.0f, 49.0f, 30.0f, 28.0f, 0.90f, belly, green),
	    SLICE(0.0f, 16.0f, 38.0f, 47.0f, 26.0f, 22.0f, 0.88f, belly, green), SLICE(0.0f, 15.0f, 54.0f, 36.0f, 19.0f, 13.0f, 0.90f, belly, green),
	    SLICE(0.0f, 14.0f, 62.0f, 18.0f, 9.0f, 6.0f, 1.0f, belly, green)};
	Slop_Brush(s, SLOP_FLAT, 0.15f);
	Slop_Body(s, trunk, 7, 10, true, true);
	// A smile from one side to the other.
	const struct SlopMouth mouth = {38.0f, 62.0f, 7.0f, 10.0f, 4, 0, 6.0f, 0.0f, 3.5f, dark};
	Slop_Mouth(s, Slop_Joint(body, 0.0f, 12.0f, 62.0f, 0.0f, 0.0f, 0.0f), &mouth);
	Slop_Eye(s, Slop_Joint(body, 26.0f, 42.0f, 22.0f, 16.0f, -4.0f, 0.0f), 17.0f, 0.36f, 0.10f, 0.20f, false, true, lid, rim);
	Slop_Eye(s, Slop_Joint(body, -26.0f, 42.0f, 22.0f, -16.0f, -4.0f, 0.0f), 17.0f, 0.36f, 0.10f, 0.20f, true, true, lid, rim);
	s->pose = ground;
}

// Somebody thought of the rain.
internal void Slop_ShapeUmbrella(struct SlopSculpt *s, s32 frame)
{
	const struct SlopRgb white = {1.05f, 1.05f, 1.05f}, blue = {0.62f, 0.80f, 1.30f}, steel = {0.70f, 0.72f, 0.80f}, wood = {0.80f, 0.44f, 0.20f};
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	(void)frame;
	const struct SlopRib stick[2] = {{0.0f, 0.0f, 0.0f, 4.0f, 4.0f}, {0.0f, 200.0f, 0.0f, 4.0f, 4.0f}},
	                     hook[3] = {{0.0f, 26.0f, 0.0f, 6.0f, 6.0f}, {0.0f, -2.0f, 0.0f, 6.0f, 6.0f}, {0.0f, -8.0f, 13.0f, 6.0f, 6.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, stick, 2, 4, ahead, steel, steel, false, true);
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Limb(s, hook, 3, 5, ahead, wood, wood, true, true);
	for (s32 k = 0; k < 8; k++)
	{
		const float a = (float)k / 8.0f * 6.2831853f, b = (float)(k + 1) / 8.0f * 6.2831853f, m = (a + b) * 0.5f;
		const struct SlopRgb c = (k & 1) ? white : blue;
		const struct SlopCorner tip = Slop_Corner(Slop_V3(0.0f, 198.0f, 0.0f), c, 0.5f, 0.0f),
		                        p = Slop_Corner(Slop_V3(sinf(a) * 84.0f, 176.0f, cosf(a) * 84.0f), c, 0.0f, 0.5f),
		                        q = Slop_Corner(Slop_V3(sinf(b) * 84.0f, 176.0f, cosf(b) * 84.0f), c, 1.0f, 0.5f);
		const struct SlopCorner e = Slop_Corner(Slop_V3(sinf(a) * 136.0f, 136.0f, cosf(a) * 136.0f), c, 0.0f, 1.0f),
		                        f = Slop_Corner(Slop_V3(sinf(b) * 136.0f, 136.0f, cosf(b) * 136.0f), c, 1.0f, 1.0f),
		                        g = Slop_Corner(Slop_V3(sinf(m) * 122.0f, 146.0f, cosf(m) * 122.0f), c, 0.5f, 0.95f);
		const struct SlopV3 out = {sinf(m), 1.2f, cosf(m)}, in = {-sinf(m), -1.2f, -cosf(m)};
		for (s32 face = 0; face < 2; face++)
		{
			const struct SlopV3 way = (face == 0) ? out : in;
			Slop_Brush(s, SLOP_TEX_CLOTH, 0.2f);
			Slop_Three(s, &tip, &p, &q, way);
			Slop_Three(s, &p, &e, &g, way);
			Slop_Three(s, &p, &g, &q, way);
			Slop_Three(s, &q, &g, &f, way);
		}
	}
}

#undef SLICE

#endif
