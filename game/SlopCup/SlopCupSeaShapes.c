#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup, track 4: what everyone at Olga's Plumbing looks like, frame by frame.
// What they do all day is in SlopCupSeaCast.c.

#if defined(CTR_NATIVE)

#define SLOP_OLGA_FRAMES   9  // eight while she breathes, and one with her eyes shut
#define SLOP_ARM_SWAYS     8  // upright
#define SLOP_GRAB_FRAMES   14 // then back, over, and flat on the floor
#define SLOP_PUFFER_SWIMS  4
#define SLOP_PUFFER_FRAMES 9 // then bigger and bigger
#define SLOP_CRAB_FRAMES   8
#define SLOP_ANGLER_FRAMES 6 // from a shut mouth to a yawn
#define SLOP_JELLY_FRAMES  8
#define SLOP_SPARK_FRAMES  4
#define SLOP_HERMIT_FRAMES 4

global_variable const struct SlopRgb s_slopInk = {0.16f, 0.12f, 0.16f}, s_slopOveralls = {0.22f, 0.52f, 1.10f}, s_slopSteelTool = {0.98f, 1.06f, 1.16f},
                                     s_slopValveRed = {1.55f, 0.20f, 0.14f}, s_slopShellOrange = {1.62f, 0.62f, 0.20f}, s_slopShellDark = {0.92f, 0.28f, 0.12f},
                                     s_slopBellyPale = {1.66f, 1.44f, 1.04f};

// ------------------------------------------------------------------ her arms

// How much thinner an arm gets from one slice to the next, and how far those are
// apart: in step with how thick it is, so that the suckers stay round to the tip.
#define SLOP_SUCKERS_APART 2.4f

// One of them along a line, suckers on the side that starts out facing `under`, and
// turned by `roll` a little further on. root, if any, is where its first corners are:
// in the skin it grows out of, whose part it then belongs to.
internal void Slop_OlgaArm(struct SlopSculpt *s, const struct SlopV3 *line, const float *fat, s32 rows, s32 sides, struct SlopV3 under, float roll,
                           const struct SlopV3 *root)
{
	const struct SlopRgb pale = {1.12f, 1.12f, 1.12f}, skin = {1.0f, 1.0f, 1.0f};
	struct SlopSkin k;
	k.rows = rows;
	k.sides = sides;
	for (s32 r = 0; r < rows; r++)
	{
		const struct SlopV3 along = Slop_Unit(Slop_Sub(line[SLOP_MIN(r + 1, rows - 1)], line[SLOP_MAX(r - 1, 0)]));
		under = Slop_Unit(Slop_Sub(under, Slop_Mul(along, Slop_Dot(under, along))));
		const struct SlopV3 across = Slop_Cross(under, along);
		k.mid[r] = line[r];
		for (s32 i = 0; i <= sides; i++)
		{
			const float turn = (float)(i % sides) / (float)sides * 6.2831853f, on = turn - roll * SLOP_MIN((float)r / 4.0f, 1.0f);
			struct SlopCorner *o = &k.k[r][i];
			o->p = ((r == 0) && (root != NULL)) ? root[i % sides]
			                                    : Slop_Add(line[r], Slop_Add(Slop_Mul(across, sinf(on) * fat[r]), Slop_Mul(under, cosf(on) * fat[r] * 0.88f)));
			o->c = Slop_Mix(pale, skin, 0.5f - 0.5f * cosf(turn));
			o->u = (float)i / (float)sides;
			o->v = Slop_There((float)r * 0.5f);
		}
	}
	const u8 part = s->part;
	Slop_Brush(s, SLOP_TEX_TENTACLE, 0.06f);
	s->part = (root != NULL) ? part : s->part;
	Slop_Cover(s, &k, 0, rows - 1, 0, sides);
	Slop_Close(s, &k, rows - 1, fat[rows - 1]);
}

// The end of an arm, wound round something that stands along `axis`.
internal void Slop_Wind(struct SlopV3 *line, const float *fat, s32 from, s32 rows, struct SlopV3 middle, struct SlopV3 axis, float thick, float turn)
{
	const struct SlopV3 off = Slop_Sub(line[from - 1], middle), x = Slop_Unit(Slop_Sub(off, Slop_Mul(axis, Slop_Dot(off, axis)))), y = Slop_Cross(axis, x);
	float up = 0.0f;
	for (s32 r = from; r < rows; r++)
	{
		const float a = turn * (float)(r - from), out = thick + fat[r] * 0.9f;
		line[r] = Slop_Add(middle, Slop_Add(Slop_Mul(axis, up), Slop_Add(Slop_Mul(x, cosf(a) * out), Slop_Mul(y, sinf(a) * out))));
		up += fat[r] * 0.62f;
	}
}

// An open-ended wrench along +y of the pose, held in the middle.
internal void Slop_Wrench(struct SlopSculpt *s, struct SlopPose at, float size)
{
	const struct SlopPose back = s->pose;
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	const struct SlopRgb steel = s_slopSteelTool, dull = {0.62f, 0.68f, 0.78f};
	s->pose = Slop_Sized(at, size, size, size);
	const struct SlopRib shaft[4] = {
	    {0.0f, -88.0f, 0.0f, 13.0f, 8.0f}, {0.0f, -70.0f, 0.0f, 17.0f, 9.0f}, {0.0f, 40.0f, 0.0f, 12.0f, 8.0f}, {0.0f, 84.0f, 0.0f, 22.0f, 11.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.6f);
	Slop_Limb(s, shaft, 4, 6, ahead, dull, steel, true, false);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib jaw[4] = {{6.0f * x, 80.0f, 0.0f, 20.0f, 12.0f},
		                               {30.0f * x, 102.0f, 0.0f, 17.0f, 13.0f},
		                               {33.0f * x, 126.0f, 0.0f, 13.0f, 12.0f},
		                               {25.0f * x, 144.0f, 0.0f, 7.0f, 10.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.6f);
		Slop_Limb(s, jaw, 4, 5, ahead, steel, steel, false, true);
	}
	s->pose = back;
}

// What unblocks drains, held where the stick ends, its cup along +y.
internal void Slop_Plunger(struct SlopSculpt *s, struct SlopPose at, float size)
{
	const struct SlopPose back = s->pose;
	const struct SlopRgb wood = {1.30f, 0.84f, 0.42f}, rubber = {1.34f, 0.22f, 0.16f}, dark = {0.70f, 0.10f, 0.10f};
	s->pose = Slop_Sized(at, size, size, size);
	const struct SlopRib stick[3] = {{0.0f, -60.0f, 0.0f, 9.0f, 9.0f}, {0.0f, 30.0f, 0.0f, 9.0f, 9.0f}, {0.0f, 118.0f, 0.0f, 9.0f, 9.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Limb(s, stick, 3, 5, Slop_V3(0.0f, 0.0f, 1.0f), wood, wood, true, false);
	const struct SlopSlice cup[4] = {{0.0f, 104.0f, 0.0f, 14.0f, 14.0f, 14.0f, 1.0f, rubber, rubber},
	                                 {0.0f, 122.0f, 0.0f, 32.0f, 32.0f, 32.0f, 1.0f, rubber, rubber},
	                                 {0.0f, 146.0f, 0.0f, 44.0f, 44.0f, 44.0f, 1.0f, rubber, dark},
	                                 {0.0f, 166.0f, 0.0f, 48.0f, 48.0f, 48.0f, 1.0f, dark, dark}};
	Slop_Brush(s, SLOP_FLAT, 0.2f);
	Slop_Body(s, cup, 4, 8, true, true);
	s->pose = back;
}

// ------------------------------------------------------------------ Olga

// An arm that lies on the ground, and what its end does there.
struct SlopOlgaArm
{
	float yaw;
	float fat;
	float curl;  // degrees from slice to slice, at the end
	float lean;  // 0 winds up in the air, 90 flat on the ground; below 0 to the other side
	float roll;  // turns the suckers to where they are seen
	float drift; // degrees it wanders to the side before that
};

// The six corners an arm that looks along yaw starts from, as Slop_OlgaArm counts them.
internal void Slop_OlgaRoot(struct SlopV3 *root, const struct SlopV3 *over, const struct SlopV3 *below, float yaw)
{
	const s32 at = Slop_Mod((s32)floorf(yaw / 22.5f + 0.5f), 16), less = Slop_Mod(at - 1, 16), more = Slop_Mod(at + 1, 16);
	root[0] = below[at];
	root[1] = below[less];
	root[2] = over[less];
	root[3] = over[at];
	root[4] = over[more];
	root[5] = below[more];
}

internal void Slop_OlgaTurn(struct SlopV3 *line, s32 rows, float yaw)
{
	const struct SlopPose q = Slop_Joint(Slop_Ground(), 0.0f, 0.0f, 0.0f, yaw, 0.0f, 0.0f);
	for (s32 i = 0; i < rows; i++)
	{
		line[i] = Slop_Placed(&q, line[i]);
	}
}

// An eye that is part of the head: gold with a bar across it, lying in the opening
// between two folds of her own skin. Looks along +z of the pose, from its surface.
internal void Slop_OctopusEye(struct SlopSculpt *s, b32 shut, float side)
{
	enum
	{
		SIDES = 12
	};
	const struct SlopRgb white = {1.0f, 1.0f, 1.0f}, fold = {1.22f, 1.18f, 1.12f}, edge = {0.70f, 0.60f, 0.62f}, gold = {1.20f, 1.20f, 1.20f};
	struct SlopCorner lid[3][SIDES + 1], ball[2][SIDES + 1];
	for (s32 i = 0; i <= SIDES; i++)
	{
		const float t = (float)(i % SIDES) / (float)SIDES * 6.2831853f, x = cosf(t), y = sinf(t), u = Slop_There((float)i * 0.5f);
		// The upper fold hangs lower next to the other eye.
		const float open = shut ? -7.0f : ((y > 0.0f) ? (y * (25.0f + 8.0f * x * side)) : (y * 27.0f)), wide = 48.0f * x;
		const float high = 26.0f * (1.0f - (wide * wide) / (64.0f * 64.0f) - (open * open) / (50.0f * 50.0f));
		lid[0][i] = Slop_Corner(Slop_V3(76.0f * x, 68.0f * y, -34.0f), white, u, 0.0f);
		lid[1][i] = Slop_Corner(Slop_V3(60.0f * x, ((y > 0.0f) ? 47.0f : 43.0f) * y, 16.0f + 14.0f * SLOP_MAX(y, 0.0f)), fold, u, 0.5f);
		lid[2][i] = Slop_Corner(Slop_V3(wide, open, high + (shut ? 13.0f : 4.0f)), edge, u, 0.8f);
		for (s32 r = 0; r < 2; r++)
		{
			// It ends at the edge of the folds, so that nothing of it can show through them.
			const float out = (r == 0) ? 0.55f : 1.0f, bx = wide * out, by = open * out,
			            bulge = 1.0f - (bx * bx) / (64.0f * 64.0f) - (by * by) / (50.0f * 50.0f);
			ball[r][i] = Slop_Corner(Slop_V3(bx, by, 26.0f * bulge + ((r == 0) ? 0.0f : 3.0f)), gold, 0.5f + 0.485f * bx / 58.0f, 0.5f - 0.485f * by / 45.0f);
		}
	}
	const struct SlopCorner middle = Slop_Corner(Slop_V3(0.0f, shut ? -7.0f : 0.0f, 26.0f), gold, 0.5f, 0.5f);
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	const s32 step = Slop_SideStep(s, SIDES);
	Slop_Brush(s, SLOP_TEX_OLGA_EYE, 0.0f);
	s->plain = true;
	s->lift = 6.0f;
	for (s32 i = 0; i < SIDES; i += step)
	{
		Slop_Three(s, &middle, &ball[0][i], &ball[0][i + step], ahead);
		Slop_Four(s, &ball[0][i], &ball[0][i + step], &ball[1][i], &ball[1][i + step], ahead, false);
	}
	Slop_Brush(s, SLOP_TEX_OLGA, 0.05f);
	for (s32 r = 0; r < 2; r++)
	{
		s->lift = (r == 0) ? 40.0f : 20.0f;
		for (s32 i = 0; i < SIDES; i += step)
		{
			const struct SlopV3 out = Slop_Add(Slop_Mul(lid[r][i].p, 0.01f), ahead);
			Slop_Four(s, &lid[r][i], &lid[r][i + step], &lid[r + 1][i], &lid[r + 1][i + step], (r == 0) ? out : ahead, false);
		}
	}
}

// On a rock outside the dome: a bag of a head that has flopped over to one side, eyes
// in two bumps, and eight arms that come out from under it with skin between
// them. Two of them hold something.
internal void Slop_ShapeOlga(struct SlopSculpt *s, s32 frame)
{
	const b32 shut = frame == SLOP_OLGA_FRAMES - 1;
	const float a = shut ? 0.0f : ((float)frame / (float)(SLOP_OLGA_FRAMES - 1) * 6.2831853f), breath = sinf(a);
	const struct SlopRgb skin = {1.0f, 1.0f, 1.0f}, light = {1.14f, 1.14f, 1.14f};
	const struct SlopPose ground = s->pose;

	// Where the head ends and the arms begin, all the way round: an odd corner is the
	// middle of an arm, an even one the skin between two of them, which they share. All
	// of it is one hide.
	enum
	{
		SIDES = 16
	};
	struct SlopV3 over[SIDES], below[SIDES];
	for (s32 i = 0; i < SIDES; i++)
	{
		const float turn = (float)i / (float)SIDES * 6.2831853f, out = (i & 1) ? 206.0f : 158.0f, in = (i & 1) ? 176.0f : 144.0f;
		over[i] = Slop_V3(sinf(turn) * out, (i & 1) ? 128.0f : 82.0f, cosf(turn) * out);
		below[i] = Slop_V3(sinf(turn) * in, (i & 1) ? 4.0f : 34.0f, cosf(turn) * in);
	}
	s->part++;

	for (s32 n = 0; n < 6; n++)
	{
		enum
		{
			ROWS = 13,
			LIES = 6
		};
		local_persist const struct SlopOlgaArm arm[6] = {{22.5f, 62.0f, 52.0f, 40.0f, -58.0f, 3.0f},  {-22.5f, 60.0f, 55.0f, -50.0f, 60.0f, -5.0f},
		                                                 {112.5f, 62.0f, 51.0f, 6.0f, -34.0f, -3.0f}, {-112.5f, 62.0f, 54.0f, -4.0f, 34.0f, 4.0f},
		                                                 {157.5f, 58.0f, 52.0f, -30.0f, 0.0f, -6.0f}, {-157.5f, 58.0f, 52.0f, 30.0f, 0.0f, 6.0f}};
		const struct SlopOlgaArm *q = &arm[n];
		const float moves = sinf(a + (float)n * 2.3f), d = 0.0174533f;
		struct SlopV3 line[ROWS], way = {0.0f, -0.14f, 0.99f}, up = {0.0f, 0.99f, 0.14f}, root[6];
		float fat[ROWS];
		line[0] = Slop_V3(0.0f, 66.0f, 172.0f);
		fat[0] = q->fat;
		for (s32 i = 1; i < ROWS; i++)
		{
			const b32 lies = i < LIES;
			const struct SlopV3 side = Slop_Cross(up, way);
			// Round the side axis it goes up, round the upright one to the side.
			const float turn = lies ? ((q->drift + 2.0f * moves) * d) : (q->curl * (1.0f + 0.09f * moves) * d * ((i == LIES) ? 0.6f : 1.0f));
			const float lean = lies ? 1.5707963f : (q->lean * d);
			const struct SlopV3 pull = Slop_Add(Slop_Mul(up, cosf(lean)), Slop_Mul(side, sinf(lean)));
			const struct SlopV3 was = way;
			way = Slop_Unit(Slop_Add(Slop_Mul(was, cosf(turn)), Slop_Mul(pull, sinf(turn))));
			up = Slop_Unit(Slop_Sub(up, Slop_Mul(way, Slop_Dot(up, way))));
			fat[i] = fat[i - 1] * 0.862f;
			line[i] = Slop_Add(line[i - 1], Slop_Mul(way, SLOP_SUCKERS_APART * fat[i - 1]));
			if (lies && (line[i].y < fat[i] * 0.88f))
			{
				// Down on the rock, and along it from there.
				line[i].y = fat[i] * 0.88f;
				way = Slop_Unit(Slop_V3(way.x, -0.04f, way.z));
				up = Slop_V3(0.0f, 1.0f, 0.0f);
			}
		}
		Slop_OlgaRoot(root, over, below, q->yaw);
		Slop_OlgaTurn(line, ROWS, q->yaw);
		Slop_OlgaArm(s, line, fat, ROWS, 6, Slop_V3(0.0f, -1.0f, 0.0f), q->roll * d, root);
	}

	// Two that work.
	struct SlopPose tool[2];
	for (s32 side = -1; side <= 1; side += 2)
	{
		enum
		{
			ROWS = 15,
			HOLDS = 10
		};
		const float x = (float)side, wave = sinf(a + 1.2f * x);
		const struct SlopPose arm = Slop_Joint(Slop_Ground(), 0.0f, 0.0f, 0.0f, 67.5f * x, 0.0f, 0.0f);
		const struct SlopV3 grip = {0.0f, 372.0f + 22.0f * wave, 392.0f + 10.0f * wave};
		const struct SlopPose held = Slop_Joint(arm, grip.x, grip.y, grip.z, -67.5f * x, 7.0f * wave, 14.0f * x);
		const struct SlopV3 axis = {Slop_Dot(held.y, arm.x), Slop_Dot(held.y, arm.y), Slop_Dot(held.y, arm.z)};
		// Out, down, and up again to the tool.
		const struct SlopV3 from = {0.0f, 66.0f, 172.0f}, out = {0.0f, -150.0f, 640.0f}, to = {0.0f, grip.y - 40.0f, grip.z + 40.0f},
		                    in = {60.0f * x, 640.0f, -420.0f};
		struct SlopV3 line[ROWS], root[6];
		float fat[ROWS], sum = 0.0f, whole = 0.0f;
		for (s32 i = 0; i < ROWS; i++)
		{
			fat[i] = 58.0f * powf(0.878f, (float)i);
			whole += (i < HOLDS - 1) ? fat[i] : 0.0f;
		}
		for (s32 i = 0; i < HOLDS; i++)
		{
			const float t = sum / whole, t2 = t * t, t3 = t2 * t;
			line[i] = Slop_Add(Slop_Add(Slop_Mul(from, 2.0f * t3 - 3.0f * t2 + 1.0f), Slop_Mul(out, t3 - 2.0f * t2 + t)),
			                   Slop_Add(Slop_Mul(to, 3.0f * t2 - 2.0f * t3), Slop_Mul(in, t3 - t2)));
			sum += fat[i];
		}
		Slop_Wind(line, fat, HOLDS, ROWS, Slop_Sub(grip, Slop_Mul(axis, 26.0f)), axis, 15.0f, -1.25f * x);
		Slop_OlgaRoot(root, over, below, 67.5f * x);
		Slop_OlgaTurn(line, ROWS, 67.5f * x);
		Slop_OlgaArm(s, line, fat, ROWS, 6, Slop_V3(0.0f, -1.0f, 0.0f), 0.55f * x, root);
		tool[(side > 0) ? 1 : 0] =
		    Slop_Joint(Slop_Joint(ground, 0.0f, 0.0f, 0.0f, 67.5f * x, 0.0f, 0.0f), grip.x, grip.y, grip.z, -67.5f * x, 7.0f * wave, 14.0f * x);
	}

	// All of her above that, from the skin between the arms to where the bag ends.
	const float full = 1.0f + 0.030f * breath, sag = 6.0f * breath;
	enum
	{
		ROWS = 13
	};
	const struct SlopSlice body[ROWS] = {
	    {0.0f, 100.0f, 0.0f, 200.0f, 200.0f, 200.0f, 1.0f, skin, skin},
	    {0.0f, 158.0f, 0.0f, 156.0f, 156.0f, 156.0f, 1.0f, skin, skin},
	    {0.0f, 194.0f, 0.0f, 134.0f, 134.0f, 134.0f, 1.0f, light, skin},
	    {0.0f, 226.0f, 0.0f, 126.0f, 122.0f, 124.0f, 1.0f, light, skin},
	    {0.0f, 264.0f, -10.0f, 134.0f, 122.0f, 132.0f, 1.0f, light, skin},
	    {-4.0f, 316.0f, -30.0f, 142.0f, 122.0f, 144.0f, 1.0f, light, skin},
	    {-16.0f, 368.0f + sag * 0.3f, -66.0f, 178.0f * full, 146.0f * full, 176.0f * full, 1.0f, skin, skin},
	    {-38.0f, 424.0f + sag * 0.6f, -116.0f, 222.0f * full, 188.0f * full, 210.0f * full, 1.0f, skin, skin},
	    {-64.0f, 478.0f + sag, -184.0f, 246.0f * full, 218.0f * full, 228.0f * full, 1.0f, skin, skin},
	    {-90.0f, 514.0f + sag, -268.0f, 238.0f * full, 218.0f * full, 214.0f * full, 1.0f, skin, skin},
	    {-112.0f, 526.0f + sag, -354.0f, 196.0f * full, 184.0f * full, 174.0f * full, 1.0f, skin, skin},
	    {-128.0f, 516.0f + sag, -428.0f, 126.0f * full, 120.0f * full, 112.0f * full, 1.0f, skin, skin},
	    {-138.0f, 498.0f + sag, -474.0f, 48.0f, 46.0f, 44.0f, 1.0f, skin, skin},
	};
	struct SlopSkin k;
	s->pose = ground;
	Slop_Stretch(&k, body, ROWS, SIDES, 0, 0.0f, 4.0f, 6.0f);
	for (s32 i = 0; i <= SIDES; i++)
	{
		// The folds between the arms run out further up.
		const float pull = (i & 1) ? 1.06f : 0.92f;
		k.k[0][i].p = over[i % SIDES];
		k.k[1][i].p.x *= pull;
		k.k[1][i].p.z *= pull;
		k.k[1][i].p.y += (i & 1) ? 6.0f : -14.0f;
	}
	// Two bumps for the eyes, pushed out of it.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const struct SlopV3 c = {78.0f * (float)side, (side > 0) ? 296.0f : 288.0f, 56.0f};
		for (s32 r = 3; r < 9; r++)
		{
			for (s32 i = 0; i <= SIDES; i++)
			{
				const struct SlopV3 off = Slop_Sub(k.k[r][i].p, c);
				const float away = Slop_Length(off), round = 76.0f;
				if ((away < round) && (away > 1.0f))
				{
					k.k[r][i].p = Slop_Add(c, Slop_Mul(off, round / away));
				}
			}
		}
	}
	const u8 hide = s->part;
	Slop_Brush(s, SLOP_TEX_OLGA, 0.06f);
	s->part = hide;
	Slop_Cover(s, &k, 0, ROWS - 1, 0, SIDES);
	Slop_Close(s, &k, ROWS - 1, 20.0f);
	Slop_Plunger(s, tool[0], 1.40f);
	Slop_Wrench(s, tool[1], 1.45f);

	// Not impressed.
	for (s32 side = -1; side <= 1; side += 2)
	{
		s->pose = Slop_Joint(ground, 104.0f * (float)side, (side > 0) ? 302.0f : 294.0f, 112.0f, 27.0f * (float)side, 4.0f, 0.0f);
		Slop_OctopusEye(s, shut, (float)side);
	}
	s->pose = ground;

	// Her cap, with the firm's lamp on it.
	s->pose = Slop_Sized(Slop_Joint(ground, -30.0f, 586.0f + sag * 0.7f, -56.0f, -4.0f, 6.0f, 10.0f), 0.62f, 0.66f, 0.62f);
	const struct SlopRgb cloth = s_slopOveralls, fold = Slop_Scale(s_slopOveralls, 0.62f), band = {1.60f, 1.22f, 0.36f};
	const struct SlopSlice cap[6] = {
	    {0.0f, -28.0f, 0.0f, 186.0f, 172.0f, 186.0f, 1.0f, band, band},    {0.0f, 8.0f, 0.0f, 188.0f, 174.0f, 188.0f, 1.0f, band, band},
	    {0.0f, 12.0f, 0.0f, 192.0f, 180.0f, 194.0f, 1.0f, fold, fold},     {0.0f, 58.0f, -4.0f, 196.0f, 180.0f, 202.0f, 1.0f, cloth, cloth},
	    {0.0f, 104.0f, -14.0f, 148.0f, 132.0f, 160.0f, 1.0f, cloth, fold}, {0.0f, 122.0f, -20.0f, 60.0f, 52.0f, 66.0f, 1.0f, cloth, cloth}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	s->lift = 34.0f;
	Slop_Body(s, cap, 6, 12, false, true);
	const struct SlopSlice visor[4] = {{0.0f, -14.0f, 120.0f, 150.0f, 10.0f, 10.0f, 0.8f, fold, cloth},
	                                   {0.0f, -22.0f, 200.0f, 146.0f, 10.0f, 10.0f, 0.8f, fold, cloth},
	                                   {0.0f, -36.0f, 246.0f, 112.0f, 9.0f, 9.0f, 0.8f, fold, cloth},
	                                   {0.0f, -44.0f, 262.0f, 60.0f, 7.0f, 7.0f, 0.8f, fold, cloth}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	s->lift = 64.0f;
	Slop_Body(s, visor, 4, 8, false, true);
	const struct SlopSlice lamp[3] = {{0.0f, 46.0f, 160.0f, 40.0f, 40.0f, 40.0f, 1.0f, band, band},
	                                  {0.0f, 48.0f, 196.0f, 46.0f, 46.0f, 46.0f, 1.0f, band, band},
	                                  {0.0f, 48.0f, 197.0f, 36.0f, 36.0f, 36.0f, 1.0f, Slop_Rgb(2.0f, 1.9f, 1.3f), Slop_Rgb(2.0f, 1.9f, 1.3f)}};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->lift = 84.0f;
	s->plain = true;
	Slop_Body(s, lamp, 3, 8, false, true);
	s->pose = ground;
}

// ------------------------------------------------------------------ an arm of hers, by itself

#define SLOP_ARM_LONG 1010.0f // from its hole to the end of the wrench, once it is down

internal struct SlopV3 Slop_ArmPoint(s32 frame, float t)
{
	const float a = (float)frame / (float)SLOP_ARM_SWAYS * 6.2831853f;
	const struct SlopV3 up = {46.0f * sinf(a + t * 3.2f) * t, 640.0f * t, 130.0f * sinf(t * 2.6f + 0.35f * sinf(a)) * t + 30.0f * cosf(a) * t},
	                    back = {0.0f, 640.0f * sinf(t * 1.75f) / sinf(1.75f) * 0.86f, -230.0f * t * t}, over = {0.0f, 560.0f * sinf(t * 2.2f), 620.0f * t * t},
	                    flat = {0.0f, Slop_Lerp(170.0f * sinf(SLOP_MIN(t * 5.0f, 3.1415927f)), 0.0f, Slop_Step(0.45f, 0.65f, t)) + 46.0f - 26.0f * t,
	                            830.0f * t};
	switch (frame)
	{
	case 8:
		return Slop_LerpV3(Slop_V3(0.0f, up.y, 120.0f * sinf(t * 2.6f) * t), back, 0.5f);
	case 9:
		return back;
	case 10:
		return Slop_LerpV3(back, over, 0.45f);
	case 11:
		return over;
	case 12:
		return flat;
	case 13:
		return Slop_LerpV3(flat, Slop_V3(0.0f, 600.0f * t, 300.0f * t), 0.55f);
	default:
		return up;
	}
}

internal void Slop_ShapeArm(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		ROWS = 16,
		HOLDS = 11
	};
	struct SlopV3 line[ROWS];
	float fat[ROWS], sum = 0.0f, whole = 0.0f;
	for (s32 i = 0; i < ROWS; i++)
	{
		fat[i] = 78.0f * powf(0.888f, (float)i);
		whole += (i < HOLDS - 1) ? fat[i] : 0.0f;
	}
	for (s32 i = 0; i < HOLDS; i++)
	{
		line[i] = Slop_ArmPoint(frame, sum / whole);
		line[i].y -= (i == 0) ? 30.0f : 0.0f;
		sum += fat[i];
	}
	// The end of it is round the shaft.
	const struct SlopV3 tip = line[HOLDS - 1], way = Slop_Unit(Slop_Sub(tip, line[HOLDS - 3])), sunk = {tip.x, tip.y - 8.0f, tip.z};
	Slop_Wind(line, fat, HOLDS, ROWS, Slop_Add(sunk, Slop_Mul(way, 26.0f)), way, 12.0f, 1.30f);
	Slop_OlgaArm(s, line, fat, ROWS, 8, Slop_V3(0.0f, 0.0f, 1.0f), 0.0f, NULL);
	Slop_Wrench(
	    s,
	    Slop_Joint(s->pose, tip.x + way.x * 74.0f, tip.y + way.y * 74.0f + 6.0f, tip.z + way.z * 74.0f, 0.0f, atan2f(way.y, way.z) * 57.29578f - 90.0f, 0.0f),
	    1.25f);
}

// ------------------------------------------------------------------ valve wheels

#define SLOP_WHEEL_ROUND 150.0f

// As big as a kart, looking along +z.
internal void Slop_ShapeWheel(struct SlopSculpt *s, s32 frame)
{
	enum
	{
		STEPS = 20
	};
	const struct SlopV3 ahead = {0.0f, 0.0f, 1.0f};
	const struct SlopRgb red = s_slopValveRed, dark = {0.86f, 0.08f, 0.08f}, hub = {1.42f, 1.12f, 0.42f};
	(void)frame;
	struct SlopSkin k;
	k.rows = 15;
	k.sides = 6;
	for (s32 r = 0; r < 15; r++)
	{
		// Bumps for fingers all round.
		const float a = (float)(r % 14) / 14.0f * 6.2831853f, fat = (r & 1) ? 23.0f : 18.0f, round = SLOP_WHEEL_ROUND - 22.0f;
		const struct SlopV3 out = {sinf(a), cosf(a), 0.0f};
		k.mid[r] = Slop_Mul(out, round);
		for (s32 i = 0; i <= 6; i++)
		{
			const float b = (float)(i % 6) / 6.0f * 6.2831853f;
			k.k[r][i] =
			    Slop_Corner(Slop_Add(k.mid[r], Slop_Add(Slop_Mul(out, cosf(b) * fat), Slop_V3(0.0f, 0.0f, sinf(b) * fat))), (r & 1) ? red : dark, 0.0f, 0.0f);
		}
	}
	Slop_Brush(s, SLOP_FLAT, 0.15f);
	Slop_Cover(s, &k, 0, 14, 0, 6);
	for (s32 i = 0; i < 5; i++)
	{
		const float a = (float)i / 5.0f * 6.2831853f;
		const struct SlopRib spoke[3] = {{sinf(a) * 18.0f, cosf(a) * 18.0f, 0.0f, 17.0f, 12.0f},
		                                 {sinf(a) * 74.0f, cosf(a) * 74.0f, 0.0f, 12.0f, 10.0f},
		                                 {sinf(a) * 124.0f, cosf(a) * 124.0f, 0.0f, 16.0f, 11.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Limb(s, spoke, 3, 5, ahead, dark, red, false, false);
	}
	const struct SlopSlice nut[5] = {{0.0f, 0.0f, -34.0f, 24.0f, 24.0f, 24.0f, 1.0f, hub, hub},
	                                 {0.0f, 0.0f, -20.0f, 38.0f, 38.0f, 38.0f, 1.0f, hub, hub},
	                                 {0.0f, 0.0f, 20.0f, 38.0f, 38.0f, 38.0f, 1.0f, hub, hub},
	                                 {0.0f, 0.0f, 34.0f, 24.0f, 24.0f, 24.0f, 1.0f, hub, hub},
	                                 {0.0f, 0.0f, 40.0f, 10.0f, 10.0f, 10.0f, 1.0f, hub, hub}};
	Slop_Brush(s, SLOP_FLAT, 0.5f);
	Slop_Body(s, nut, 5, 6, true, true);
}

// ------------------------------------------------------------------ the pufferfish

// How big he is in a frame, from 0 to 1.
internal float Slop_PufferSize(s32 frame)
{
	local_persist const float size[SLOP_PUFFER_FRAMES] = {0.0f, 0.0f, 0.0f, 0.0f, 0.38f, 0.74f, 1.08f, 0.98f, 1.0f};
	return size[frame];
}

#define SLOP_PUFFER_SMALL 58.0f
#define SLOP_PUFFER_BIG   172.0f

// In the middle of himself, looking along +z.
internal void Slop_ShapePuffer(struct SlopSculpt *s, s32 frame)
{
	const float puff = Slop_PufferSize(frame), a = (float)(frame % SLOP_PUFFER_SWIMS) / (float)SLOP_PUFFER_SWIMS * 6.2831853f, wag = sinf(a);
	const float r = Slop_Lerp(SLOP_PUFFER_SMALL, SLOP_PUFFER_BIG, puff), longer = Slop_Lerp(1.35f, 0.96f, puff);
	const struct SlopRgb back = {1.40f, 0.86f, 0.14f}, side = {1.70f, 1.30f, 0.30f}, belly = s_slopBellyPale, fin = {1.60f, 0.52f, 0.16f},
	                     spine = {1.30f, 1.16f, 0.80f};
	const struct SlopPose middle = s->pose;
	struct SlopSlice body[9];
	for (s32 i = 0; i < 9; i++)
	{
		const float t = (float)i / 8.0f, b = (t * 0.94f + 0.03f) * 3.1415927f, wide = r * sinf(b);
		const struct SlopSlice one = {0.0f, 0.0f,  -cosf(b) * r * longer,     wide, wide * Slop_Lerp(0.90f, 1.04f, puff), wide * 0.96f,
		                              1.0f, belly, Slop_Mix(side, back, 0.6f)};
		body[i] = one;
	}
	Slop_Brush(s, SLOP_FLAT, 0.08f);
	Slop_Body(s, body, 9, 12, true, true);
	// Spikes, or what will be.
	for (s32 i = 0; i < 34; i++)
	{
		const float v = 1.0f - 2.0f * ((float)i + 0.5f) / 34.0f, turn = (float)i * 2.39996f, ring = sqrtf(1.0f - v * v);
		const struct SlopV3 n = {ring * cosf(turn), v, ring * sinf(turn)};
		// None in his face.
		const float keep = ((n.z > 0.62f) && (n.y > -0.55f)) ? 0.0f : 1.0f;
		const struct SlopV3 root = {n.x * r * 0.95f, n.y * r * 0.93f, n.z * r * longer * 0.95f};
		const float tall = keep * Slop_Lerp(9.0f, 62.0f, puff), foot = keep * Slop_Lerp(5.0f, 15.0f, puff) + 0.2f;
		const struct SlopV3 one = Slop_Unit(Slop_Cross(n, Slop_V3(0.3f, 0.2f, 1.0f))), two = Slop_Cross(n, one), tip = Slop_Add(root, Slop_Mul(n, tall + 0.2f));
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 20.0f;
		for (s32 k = 0; k < 3; k++)
		{
			const float c = (float)k * 2.0944f, d = c + 2.0944f;
			const struct SlopV3 p = Slop_Add(root, Slop_Mul(Slop_Add(Slop_Mul(one, cosf(c)), Slop_Mul(two, sinf(c))), foot)),
			                    q = Slop_Add(root, Slop_Mul(Slop_Add(Slop_Mul(one, cosf(d)), Slop_Mul(two, sinf(d))), foot));
			const struct SlopCorner x = Slop_Corner(p, side, 0.0f, 0.0f), y = Slop_Corner(q, side, 0.0f, 0.0f), z = Slop_Corner(tip, spine, 0.0f, 0.0f);
			Slop_Three(s, &x, &y, &z, Slop_Add(Slop_Mul(one, cosf(c + 1.0472f)), Slop_Mul(two, sinf(c + 1.0472f))));
		}
	}
	const float eye = Slop_Lerp(23.0f, 40.0f, puff), up = Slop_Lerp(0.42f, 0.36f, puff), out = Slop_Lerp(0.62f, 0.46f, puff);
	for (s32 k = -1; k <= 1; k += 2)
	{
		const float x = (float)k;
		const struct SlopV3 n = Slop_Unit(Slop_V3(out * x, up, 1.0f));
		Slop_Eye(s, Slop_Joint(middle, n.x * r * 0.94f, n.y * r * 0.94f, n.z * r * longer * 0.90f, 16.0f * x, 8.0f, 0.0f), eye, Slop_Lerp(0.30f, 0.16f, puff),
		         Slop_Lerp(0.55f, 0.90f, puff), Slop_Lerp(0.22f, 0.10f, puff), k < 0, false, back, s_slopInk);
		// Fins too small to get him anywhere.
		const float flap = 0.5f * sinf(a + 1.0f) * x, size = Slop_Lerp(0.8f, 1.15f, puff);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		s->lift = 24.0f;
		const struct SlopV3 root = {r * 0.94f * x, -0.12f * r, 0.10f * r};
		Slop_Blade(s, root, Slop_Add(root, Slop_V3(30.0f * size * x, 10.0f * size + 20.0f * flap * x, -14.0f * size)),
		           Slop_Add(root, Slop_V3(62.0f * size * x, 4.0f * size + 44.0f * flap * x, -40.0f * size)), Slop_V3(0.0f, 26.0f * size, 12.0f * size), 5.0f,
		           fin, Slop_Scale(fin, 0.7f));
	}
	const struct SlopV3 tail = {0.0f, 0.0f, -r * longer * 0.96f};
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	Slop_Blade(s, tail, Slop_Add(tail, Slop_V3(16.0f * wag, 0.0f, -36.0f)), Slop_Add(tail, Slop_V3(42.0f * wag, 0.0f, -74.0f)), Slop_V3(0.0f, 30.0f, 0.0f),
	           5.0f, fin, Slop_Scale(fin, 0.7f));
	const struct SlopMouth mouth = {.wide = Slop_Lerp(20.0f, 40.0f, puff),
	                                .turn = 34.0f,
	                                .open = Slop_Lerp(12.0f, 34.0f, puff),
	                                .smile = -5.0f,
	                                .upper = 4,
	                                .lower = 4,
	                                .upperLong = Slop_Lerp(7.0f, 17.0f, puff),
	                                .lowerLong = Slop_Lerp(5.0f, 13.0f, puff),
	                                .lip = Slop_Lerp(6.0f, 11.0f, puff),
	                                .skin = {1.66f, 0.66f, 0.42f}};
	Slop_Mouth(s, Slop_Joint(middle, 0.0f, -0.16f * r, r * longer * 0.95f, 0.0f, -8.0f, 0.0f), &mouth);
}

// ------------------------------------------------------------------ crabs that weld

internal void Slop_ShapeCrab(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_CRAB_FRAMES * 6.2831853f, bob = 5.0f * sinf(a * 2.0f);
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopRgb shell = s_slopShellOrange, dark = s_slopShellDark, pale = s_slopBellyPale;
	const struct SlopPose ground = s->pose;
	Slop_Shade(s, 120.0f, 84.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		for (s32 k = 0; k < 3; k++)
		{
			const float x = (float)side, step = a + (float)k * 2.1f + ((side > 0) ? 0.0f : 3.1415927f), lift = 18.0f * SLOP_MAX(sinf(step), 0.0f),
			            slide = 20.0f * cosf(step);
			const float z = 26.0f - 34.0f * (float)k;
			const struct SlopRib leg[4] = {{52.0f * x, 42.0f + bob, z * 0.7f, 10.0f, 9.0f},
			                               {88.0f * x + slide * 0.5f, 76.0f + lift * 0.6f, z, 9.0f, 8.0f},
			                               {112.0f * x + slide, 40.0f + lift, z * 1.2f, 7.0f, 6.0f},
			                               {126.0f * x + slide, 3.0f + lift, z * 1.3f, 2.0f, 2.0f}};
			Slop_Brush(s, SLOP_FLAT, 0.3f);
			Slop_Limb(s, leg, 4, 4, Slop_V3(0.0f, 0.0f, 1.0f), shell, dark, false, false);
		}
	}
	s->pose = Slop_Joint(ground, 0.0f, bob, 0.0f, 0.0f, 0.0f, 0.0f);
	const struct SlopPose body = s->pose;
	const struct SlopSlice back[7] = {
	    {0.0f, 50.0f, -52.0f, 34.0f, 12.0f, 16.0f, 0.9f, pale, dark}, {0.0f, 52.0f, -34.0f, 66.0f, 22.0f, 34.0f, 0.9f, pale, dark},
	    {0.0f, 54.0f, -8.0f, 84.0f, 26.0f, 46.0f, 0.9f, pale, shell}, {0.0f, 55.0f, 18.0f, 82.0f, 24.0f, 42.0f, 0.9f, pale, shell},
	    {0.0f, 54.0f, 38.0f, 66.0f, 18.0f, 28.0f, 0.9f, pale, shell}, {0.0f, 53.0f, 50.0f, 46.0f, 12.0f, 14.0f, 0.9f, pale, shell},
	    {0.0f, 53.0f, 54.0f, 20.0f, 6.0f, 6.0f, 0.9f, pale, shell}};
	Slop_Brush(s, SLOP_FLAT, 0.12f);
	Slop_Body(s, back, 7, 10, true, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		const struct SlopRib stalk[3] = {{22.0f * x, 78.0f, 36.0f, 7.0f, 7.0f}, {27.0f * x, 100.0f, 42.0f, 6.0f, 6.0f}, {30.0f * x, 118.0f, 44.0f, 8.0f, 8.0f}};
		Slop_Brush(s, SLOP_FLAT, 0.3f);
		Slop_Limb(s, stalk, 3, 5, Slop_V3(0.0f, 0.0f, 1.0f), shell, shell, false, false);
		Slop_Eye(s, Slop_Joint(body, 31.0f * x, 134.0f + 2.0f * x, 46.0f, 8.0f * x, 0.0f, 0.0f), 23.0f, 0.34f, 0.60f, 0.10f, side < 0, true, shell, s_slopInk);
	}
	const struct SlopMouth mouth = {
	    .wide = 27.0f, .turn = 30.0f, .open = 14.0f, .smile = 5.0f, .upper = 6, .lower = 0, .upperLong = 11.0f, .lip = 5.0f, .skin = dark};
	Slop_Mouth(s, Slop_Joint(body, 0.0f, 58.0f, 48.0f, 0.0f, 0.0f, 0.0f), &mouth);
	// A welder's mask, pushed up over the shell.
	const struct SlopRgb iron = {0.42f, 0.46f, 0.54f}, glass = {0.12f, 0.34f, 0.20f};
	s->pose = Slop_Joint(body, 0.0f, 112.0f, 4.0f, 0.0f, 62.0f, 0.0f);
	const struct SlopSlice mask[4] = {{0.0f, -34.0f, 0.0f, 32.0f, 20.0f, 4.0f, 0.7f, iron, iron},
	                                  {0.0f, -6.0f, 0.0f, 40.0f, 26.0f, 4.0f, 0.7f, iron, iron},
	                                  {0.0f, 26.0f, 0.0f, 38.0f, 24.0f, 4.0f, 0.7f, iron, iron},
	                                  {0.0f, 44.0f, 0.0f, 24.0f, 14.0f, 4.0f, 0.7f, iron, iron}};
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	s->lift = 30.0f;
	Slop_Body(s, mask, 4, 8, true, true);
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->lift = 40.0f;
	Slop_Panel(s, Slop_V3(-24.0f, 24.0f, 27.0f), Slop_V3(24.0f, 24.0f, 27.0f), Slop_V3(-24.0f, 4.0f, 28.0f), Slop_V3(24.0f, 4.0f, 28.0f),
	           Slop_V3(0.0f, 0.0f, 1.0f), glass, glass);
	// Claws, one of them with the torch.
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side, swing = 6.0f * sinf(a + x);
		const struct SlopRib arm[4] = {{60.0f * x, 56.0f, 30.0f, 11.0f, 11.0f},
		                               {96.0f * x, 72.0f + swing, 54.0f, 10.0f, 10.0f},
		                               {92.0f * x, 92.0f + swing, 82.0f, 13.0f, 13.0f},
		                               {82.0f * x, 100.0f + swing, 100.0f, 17.0f, 20.0f}};
		s->pose = body;
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, arm, 4, 6, up, dark, shell, false, false);
		for (s32 k = -1; k <= 1; k += 2)
		{
			const float y = (float)k;
			const struct SlopRib claw[4] = {{82.0f * x, 100.0f + swing + 9.0f * y, 96.0f, 16.0f, 13.0f},
			                                {78.0f * x, 101.0f + swing + 23.0f * y, 120.0f, 14.0f, 12.0f},
			                                {68.0f * x, 101.0f + swing + 22.0f * y, 144.0f, 10.0f, 8.0f},
			                                {60.0f * x, 101.0f + swing + 11.0f * y, 160.0f, 3.0f, 3.0f}};
			Slop_Brush(s, SLOP_FLAT, 0.2f);
			Slop_Limb(s, claw, 4, 6, up, shell, (k > 0) ? shell : pale, false, false);
		}
	}
	const float flare = 0.7f + 0.5f * Slop_Hash(frame, 3, 71);
	const struct SlopRib torch[3] = {{66.0f, 101.0f, 128.0f, 7.0f, 7.0f}, {58.0f, 104.0f, 162.0f, 7.0f, 7.0f}, {50.0f, 108.0f, 190.0f, 4.0f, 4.0f}};
	const struct SlopRgb hot = {1.1f, 1.8f, 2.0f}, cool = {0.4f, 1.0f, 2.0f};
	s->pose = body;
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	Slop_Limb(s, torch, 3, 5, up, iron, s_slopSteelTool, true, false);
	const struct SlopSlice flame[4] = {{50.0f, 108.0f, 188.0f, 3.0f, 3.0f, 3.0f, 1.0f, hot, hot},
	                                   {48.0f, 109.0f, 196.0f, 9.0f * flare, 9.0f * flare, 9.0f * flare, 1.0f, hot, hot},
	                                   {45.0f, 110.0f, 208.0f, 7.0f * flare, 7.0f * flare, 7.0f * flare, 1.0f, cool, cool},
	                                   {40.0f, 112.0f, 208.0f + 26.0f * flare, 1.0f, 1.0f, 1.0f, 1.0f, cool, cool}};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->plain = true;
	Slop_Body(s, flame, 4, 6, false, false);
	s->pose = ground;
}

// ------------------------------------------------------------------ behind the glass

// All mouth. Its middle at the pose, looking along +z.
internal void Slop_ShapeAngler(struct SlopSculpt *s, s32 frame)
{
	const float open = (float)frame / (float)(SLOP_ANGLER_FRAMES - 1), gape = Slop_Lerp(10.0f, 58.0f, open);
	const struct SlopRgb skin = {0.34f, 0.46f, 0.86f}, dark = {0.18f, 0.24f, 0.52f}, belly = {0.72f, 0.70f, 0.92f}, gum = {1.05f, 0.34f, 0.50f},
	                     black = {0.10f, 0.05f, 0.12f};
	const struct SlopPose middle = s->pose;
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopSlice body[7] = {
	    {0.0f, 0.0f, -190.0f, 16.0f, 20.0f, 24.0f, 1.0f, belly, dark},  {0.0f, 2.0f, -150.0f, 44.0f, 50.0f, 50.0f, 1.0f, belly, dark},
	    {0.0f, 4.0f, -96.0f, 84.0f, 88.0f, 86.0f, 1.0f, belly, dark},   {0.0f, 6.0f, -36.0f, 112.0f, 112.0f, 108.0f, 1.0f, belly, skin},
	    {0.0f, 8.0f, 18.0f, 118.0f, 108.0f, 110.0f, 1.0f, belly, skin}, {0.0f, 22.0f, 58.0f, 108.0f, 62.0f, 88.0f, 1.0f, gum, skin},
	    {0.0f, 34.0f, 82.0f, 84.0f, 24.0f, 58.0f, 1.0f, gum, skin}};
	Slop_Brush(s, SLOP_FLAT, 0.10f);
	Slop_Body(s, body, 7, 12, true, true);
	// The dark in there, then the jaw that hangs in front of it.
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	Slop_Panel(s, Slop_V3(-86.0f, 28.0f, 70.0f), Slop_V3(86.0f, 28.0f, 70.0f), Slop_V3(-92.0f, -70.0f, 40.0f), Slop_V3(92.0f, -70.0f, 40.0f),
	           Slop_V3(0.0f, 0.0f, 1.0f), black, black);
	const struct SlopPose jaw = Slop_Joint(middle, 0.0f, -18.0f, 0.0f, 0.0f, -gape, 0.0f);
	s->pose = jaw;
	const struct SlopSlice under[6] = {
	    {0.0f, -26.0f, -20.0f, 104.0f, 70.0f, 10.0f, 0.9f, belly, gum}, {0.0f, -14.0f, 30.0f, 118.0f, 68.0f, 8.0f, 0.9f, belly, gum},
	    {0.0f, -4.0f, 76.0f, 112.0f, 52.0f, 8.0f, 0.9f, belly, gum},    {0.0f, 4.0f, 112.0f, 86.0f, 34.0f, 8.0f, 0.9f, belly, gum},
	    {0.0f, 8.0f, 134.0f, 52.0f, 20.0f, 8.0f, 0.9f, belly, gum},     {0.0f, 9.0f, 142.0f, 20.0f, 8.0f, 6.0f, 0.9f, belly, gum}};
	Slop_Brush(s, SLOP_FLAT, 0.12f);
	Slop_Body(s, under, 6, 10, false, true);
	for (s32 k = 0; k < 7; k++)
	{
		const float a = ((float)k - 3.0f) * 0.42f;
		Slop_Tooth(s, Slop_Joint(jaw, sinf(a) * 92.0f, 4.0f, 34.0f + cosf(a) * 92.0f, a * 57.3f, 10.0f, 180.0f), 15.0f, 40.0f + 22.0f * (float)((k * 5) % 3),
		           11.0f, ((k & 1) != 0) ? SLOP_TOOTH_EYE : SLOP_TOOTH_SIDE, k & 3, true);
	}
	for (s32 k = 0; k < 6; k++)
	{
		const float a = ((float)k - 2.5f) * 0.44f;
		Slop_Tooth(s, Slop_Joint(middle, sinf(a) * 76.0f, 22.0f, 24.0f + cosf(a) * 62.0f, a * 57.3f, 6.0f, 0.0f), 14.0f, 30.0f + 20.0f * (float)((k * 7) % 3),
		           10.0f, ((k & 1) != 0) ? SLOP_TOOTH_FRONT : SLOP_TOOTH_EYE, (k + 1) & 3, true);
	}
	s->pose = middle;
	// Two eyes, and only one of them is on you.
	Slop_Eye(s, Slop_Joint(middle, 56.0f, 92.0f, 48.0f, 26.0f, 4.0f, 0.0f), 33.0f, 0.18f, 0.60f, 0.0f, false, false, skin, black);
	Slop_Eye(s, Slop_Joint(middle, -58.0f, 96.0f, 42.0f, -40.0f, 24.0f, 0.0f), 26.0f, 0.36f, 0.30f, 0.20f, true, false, skin, black);
	// The lamp it carries around.
	const float bob = 10.0f * open;
	const struct SlopRib rod[6] = {{0.0f, 112.0f, 10.0f, 9.0f, 9.0f},        {0.0f, 168.0f, 26.0f, 7.0f, 7.0f},
	                               {0.0f, 206.0f, 74.0f, 6.0f, 6.0f},        {0.0f, 208.0f - bob, 124.0f, 5.0f, 5.0f},
	                               {0.0f, 188.0f - bob, 160.0f, 5.0f, 5.0f}, {0.0f, 160.0f - bob, 172.0f, 5.0f, 5.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Limb(s, rod, 6, 5, Slop_V3(0.0f, 0.3f, 1.0f), dark, skin, false, false);
	const struct SlopRgb light = {2.0f, 1.9f, 1.05f}, warm = {2.0f, 1.45f, 0.6f};
	const struct SlopSlice bulb[5] = {{0.0f, 166.0f - bob, 172.0f, 7.0f, 7.0f, 7.0f, 1.0f, warm, warm},
	                                  {0.0f, 154.0f - bob, 172.0f, 21.0f, 21.0f, 21.0f, 1.0f, light, light},
	                                  {0.0f, 136.0f - bob, 172.0f, 27.0f, 27.0f, 27.0f, 1.0f, light, light},
	                                  {0.0f, 118.0f - bob, 172.0f, 20.0f, 20.0f, 20.0f, 1.0f, light, light},
	                                  {0.0f, 110.0f - bob, 172.0f, 6.0f, 6.0f, 6.0f, 1.0f, light, light}};
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->plain = true;
	Slop_Body(s, bulb, 5, 8, true, true);
	// Fins and a tail.
	const float wag = 16.0f * (open - 0.5f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side;
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Blade(s, Slop_V3(108.0f * x, -14.0f, -34.0f), Slop_V3(150.0f * x, -6.0f + wag, -66.0f), Slop_V3(186.0f * x, -26.0f + wag, -112.0f),
		           Slop_V3(0.0f, 40.0f, 12.0f), 7.0f, skin, dark);
		Slop_Brush(s, SLOP_FLAT, 0.4f);
		Slop_Blade(s, Slop_V3(0.0f, 0.0f, -182.0f), Slop_V3(wag, 40.0f * x, -226.0f), Slop_V3(2.0f * wag, 96.0f * x, -270.0f), Slop_V3(0.0f, 20.0f, 22.0f),
		           7.0f, skin, dark);
	}
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	Slop_Blade(s, Slop_V3(0.0f, 104.0f, -50.0f), Slop_V3(0.0f, 136.0f, -88.0f), Slop_V3(0.0f, 150.0f, -146.0f), Slop_V3(0.0f, 14.0f, 40.0f), 8.0f, skin, dark);
	(void)up;
}

internal void Slop_ShapeJelly(struct SlopSculpt *s, s32 frame)
{
	const float a = (float)frame / SLOP_JELLY_FRAMES * 6.2831853f, pulse = 0.5f + 0.5f * sinf(a), wide = 1.0f + 0.16f * pulse, tall = 1.0f - 0.16f * pulse;
	const struct SlopRgb top = {1.86f, 1.00f, 1.62f}, rim = {1.30f, 0.46f, 1.30f}, under = {1.90f, 1.44f, 1.80f};
	const struct SlopSlice bell[6] = {{0.0f, 96.0f * tall, 0.0f, 14.0f, 14.0f, 14.0f, 1.0f, top, top},
	                                  {0.0f, 86.0f * tall, 0.0f, 48.0f, 48.0f, 48.0f, 1.0f, top, top},
	                                  {0.0f, 54.0f * tall, 0.0f, 82.0f * wide, 82.0f * wide, 82.0f * wide, 1.0f, top, top},
	                                  {0.0f, 12.0f, 0.0f, 94.0f * wide, 94.0f * wide, 94.0f * wide, 1.0f, rim, rim},
	                                  {0.0f, -8.0f, 0.0f, 84.0f * wide, 84.0f * wide, 84.0f * wide, 1.0f, rim, rim},
	                                  {0.0f, 8.0f, 0.0f, 30.0f, 30.0f, 30.0f, 1.0f, under, under}};
	struct SlopSkin k;
	Slop_Stretch(&k, bell, 6, 12, 6, 0.10f, 1.0f, 1.0f);
	Slop_Brush(s, SLOP_FLAT, 0.05f);
	s->plain = true;
	Slop_Cover(s, &k, 0, 5, 0, 12);
	Slop_Close(s, &k, 0, 0.0f);
	for (s32 i = 0; i < 6; i++)
	{
		const float turn = (float)i / 6.0f * 6.2831853f, x = sinf(turn), z = cosf(turn), r = (i & 1) ? 58.0f : 30.0f, longer = (i & 1) ? 190.0f : 250.0f;
		struct SlopRib line[6];
		for (s32 j = 0; j < 6; j++)
		{
			const float t = (float)j / 5.0f, sway = 20.0f * t * sinf(a - t * 4.0f + (float)i);
			const struct SlopRib one = {x * (r - 16.0f * t) + z * sway, 4.0f - longer * t, z * (r - 16.0f * t) - x * sway, 9.0f * (1.0f - 0.8f * t),
			                            6.0f * (1.0f - 0.8f * t)};
			line[j] = one;
		}
		Slop_Brush(s, SLOP_FLAT, 0.0f);
		s->plain = true;
		Slop_Limb(s, line, 6, 4, Slop_V3(x, 0.0f, z), under, rim, false, false);
	}
}

// Both sides of a picture that is cut out.
internal void Slop_Cutout(struct SlopSculpt *s, enum SlopTexture texture, struct SlopV3 middle, struct SlopV3 right, struct SlopV3 up, b32 turned,
                          struct SlopRgb c)
{
	const struct SlopV3 tl = Slop_Add(Slop_Sub(middle, right), up), tr = Slop_Add(Slop_Add(middle, right), up), bl = Slop_Sub(Slop_Sub(middle, right), up),
	                    br = Slop_Sub(Slop_Add(middle, right), up), n = Slop_Cross(right, up);
	for (s32 k = 0; k < 2; k++)
	{
		Slop_Brush(s, texture, 0.0f);
		s->plain = true;
		if (turned)
		{
			Slop_Panel(s, tr, tl, br, bl, (k == 0) ? n : Slop_Mul(n, -1.0f), c, c);
		}
		else
		{
			Slop_Panel(s, tl, tr, bl, br, (k == 0) ? n : Slop_Mul(n, -1.0f), c, c);
		}
	}
}

// Three rows of them, one behind the other, swimming along +z.
internal void Slop_ShapeSchool(struct SlopSculpt *s, s32 frame)
{
	const struct SlopRgb white = {1.3f, 1.3f, 1.3f};
	(void)frame;
	for (s32 i = 0; i < 3; i++)
	{
		const float x = 90.0f * ((float)i - 1.0f);
		Slop_Cutout(s, SLOP_TEX_FISH, Slop_V3(x, 34.0f * (float)(i & 1), 60.0f * (float)((i * 2) % 3)), Slop_V3(0.0f, 0.0f, 190.0f - 20.0f * (float)i),
		            Slop_V3(0.0f, 95.0f, 0.0f), i == 1, white);
	}
}

// Lightning from one side to the other, a thousand units along x.
internal void Slop_ShapeSpark(struct SlopSculpt *s, s32 frame)
{
	const struct SlopRgb hot = {2.0f, 2.0f, 2.0f};
	for (s32 i = 0; i < 3; i++)
	{
		const float x = -333.0f + 333.0f * (float)i, b = (float)((frame * 7 + i * 3) % 5) * 1.3f;
		Slop_Cutout(s, SLOP_TEX_SPARK, Slop_V3(x, 0.0f, 0.0f), Slop_V3(167.0f, 0.0f, 0.0f), Slop_V3(0.0f, cosf(b) * 105.0f, sinf(b) * 105.0f),
		            ((frame + i) & 1) != 0, hot);
		Slop_Cutout(s, SLOP_TEX_SPARK, Slop_V3(x, 0.0f, 0.0f), Slop_V3(167.0f, 0.0f, 0.0f), Slop_V3(0.0f, -sinf(b) * 90.0f, cosf(b) * 90.0f),
		            ((frame + i) & 1) == 0, hot);
	}
}

// Somebody has moved into a diver's helmet, and comes out to see the race.
internal void Slop_ShapeHermit(struct SlopSculpt *s, s32 frame)
{
	const float out = 0.5f - 0.5f * cosf((float)frame / SLOP_HERMIT_FRAMES * 6.2831853f);
	const struct SlopRgb white = {1.0f, 1.0f, 1.0f}, gold = {1.72f, 1.22f, 0.34f}, bronze = {1.05f, 0.62f, 0.18f}, black = {0.08f, 0.10f, 0.14f},
	                     shell = s_slopShellOrange, dark = s_slopShellDark;
	const struct SlopPose ground = s->pose;
	Slop_Shade(s, 110.0f, 110.0f);
	const struct SlopSlice helmet[8] = {
	    {0.0f, 6.0f, -8.0f, 92.0f, 88.0f, 92.0f, 0.95f, bronze, gold},  {0.0f, 30.0f, -8.0f, 96.0f, 92.0f, 96.0f, 0.95f, bronze, gold},
	    {0.0f, 38.0f, -6.0f, 70.0f, 68.0f, 72.0f, 1.0f, bronze, gold},  {0.0f, 62.0f, -4.0f, 84.0f, 82.0f, 86.0f, 1.0f, bronze, gold},
	    {0.0f, 100.0f, -4.0f, 96.0f, 94.0f, 98.0f, 1.0f, bronze, gold}, {0.0f, 140.0f, -4.0f, 88.0f, 86.0f, 90.0f, 1.0f, bronze, gold},
	    {0.0f, 172.0f, -4.0f, 58.0f, 56.0f, 58.0f, 1.0f, bronze, gold}, {0.0f, 184.0f, -4.0f, 22.0f, 22.0f, 22.0f, 1.0f, bronze, gold},
	};
	Slop_Brush(s, SLOP_FLAT, 0.12f);
	Slop_Body(s, helmet, 8, 12, false, true);
	// The window, open.
	const struct SlopSlice frameRing[4] = {{0.0f, 108.0f, 78.0f, 56.0f, 56.0f, 56.0f, 1.0f, bronze, gold},
	                                       {0.0f, 108.0f, 104.0f, 58.0f, 58.0f, 58.0f, 1.0f, bronze, gold},
	                                       {0.0f, 108.0f, 105.0f, 45.0f, 45.0f, 45.0f, 1.0f, black, black},
	                                       {0.0f, 108.0f, 88.0f, 43.0f, 43.0f, 43.0f, 1.0f, black, black}};
	Slop_Brush(s, SLOP_FLAT, 0.3f);
	Slop_Body(s, frameRing, 4, 10, false, true);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const float x = (float)side, z = 84.0f + 44.0f * out;
		const struct SlopRib stalk[3] = {
		    {14.0f * x, 92.0f, 74.0f, 6.0f, 6.0f}, {17.0f * x, 104.0f, z - 16.0f, 6.0f, 6.0f}, {19.0f * x, 114.0f + 8.0f * out, z, 7.0f, 7.0f}};
		s->pose = ground;
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		Slop_Limb(s, stalk, 3, 5, Slop_V3(0.0f, 1.0f, 0.0f), dark, shell, false, false);
		Slop_Eye(s, Slop_Joint(ground, 20.0f * x, 122.0f + 8.0f * out, z + 6.0f, 10.0f * x, 0.0f, 0.0f), 18.0f, 0.30f, 0.0f, 0.10f, side < 0, true, shell,
		         s_slopInk);
		// A pipe on each side for the air it does not need.
		const struct SlopRib pipe[4] = {{78.0f * x, 116.0f, -20.0f, 15.0f, 15.0f},
		                                {112.0f * x, 118.0f, -24.0f, 15.0f, 15.0f},
		                                {122.0f * x, 96.0f, -34.0f, 14.0f, 14.0f},
		                                {120.0f * x, 66.0f, -40.0f, 14.0f, 14.0f}};
		Slop_Brush(s, SLOP_TEX_COPPER, 0.2f);
		Slop_Limb(s, pipe, 4, 6, Slop_V3(0.0f, 0.0f, 1.0f), white, white, false, true);
		for (s32 k = 0; k < 2; k++)
		{
			const float zz = 60.0f - 50.0f * (float)k;
			const struct SlopRib leg[4] = {{58.0f * x, 20.0f, zz, 10.0f, 9.0f},
			                               {104.0f * x, 50.0f + 8.0f * out, zz * 1.3f, 9.0f, 8.0f},
			                               {128.0f * x, 24.0f, zz * 1.5f, 7.0f, 6.0f},
			                               {138.0f * x, 2.0f, zz * 1.6f, 2.0f, 2.0f}};
			Slop_Brush(s, SLOP_FLAT, 0.3f);
			Slop_Limb(s, leg, 4, 4, Slop_V3(0.0f, 0.0f, 1.0f), dark, shell, false, false);
		}
	}
	s->pose = ground;
}

// What goes up and down in the big pumps.
internal void Slop_ShapePump(struct SlopSculpt *s, s32 frame)
{
	const struct SlopRgb white = {1.0f, 1.0f, 1.0f}, steel = s_slopSteelTool;
	(void)frame;
	const struct SlopRib rod[3] = {{0.0f, -420.0f, 0.0f, 30.0f, 30.0f}, {0.0f, -160.0f, 0.0f, 30.0f, 30.0f}, {0.0f, 40.0f, 0.0f, 30.0f, 30.0f}};
	Slop_Brush(s, SLOP_FLAT, 0.4f);
	Slop_Limb(s, rod, 3, 8, Slop_V3(0.0f, 0.0f, 1.0f), steel, steel, false, false);
	const struct SlopSlice head[6] = {
	    {0.0f, 20.0f, 0.0f, 60.0f, 60.0f, 60.0f, 1.0f, white, white},    {0.0f, 34.0f, 0.0f, 104.0f, 104.0f, 104.0f, 1.0f, white, white},
	    {0.0f, 96.0f, 0.0f, 108.0f, 108.0f, 108.0f, 1.0f, white, white}, {0.0f, 110.0f, 0.0f, 84.0f, 84.0f, 84.0f, 1.0f, white, white},
	    {0.0f, 128.0f, 0.0f, 60.0f, 60.0f, 60.0f, 1.0f, white, white},   {0.0f, 132.0f, 0.0f, 30.0f, 30.0f, 30.0f, 1.0f, white, white}};
	Slop_Brush(s, SLOP_TEX_BRASS, 0.3f);
	Slop_Body(s, head, 6, 10, true, true);
}

#endif
