#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <stdlib.h>
#include <platform/native_jobs.h>

// Slop Cup: the sculptor's tools. A character is built from skins stretched over
// a line of slices, so that a body runs on from tail to beak in one piece. Eyes,
// lids, mouths, teeth and hands are made here too. Light and shade are painted
// into the corners afterwards, creases and all, and the result is written as the
// game's own model format.

#if defined(CTR_NATIVE)

#define SLOP_MAX_FACETS 2400
#define SLOP_FLAT       -1 // no picture, only colours

struct SlopFacet
{
	struct SlopV3 p[3];
	struct SlopRgb c[3];
	float uv[3][2]; // of the whole picture
	s16 texture;
	u8 part;    // light runs smoothly over one part
	b32 plain;  // hardly takes shade: eyes, and shadows on the ground
	float hard; // 0 is round, 1 shows every facet
	float lift; // this much nearer when triangles are sorted: for what lies on something
};

// A place to build in: where it is and which way its sides run. Characters look
// along +z with +y up; +x is then on their left.
struct SlopPose
{
	struct SlopV3 at, x, y, z;
};

struct SlopSculpt
{
	struct SlopFacet facet[SLOP_MAX_FACETS];
	s32 count;
	struct SlopPose pose;
	// What is being built with:
	s16 texture;
	u8 part;
	b32 plain;
	float hard;
	float lift;  // of this part
	float above; // and of all parts, until changed
	b32 coarse;  // for seeing it from afar: round things with half the sides and rows
};

internal struct SlopPose Slop_Ground(void)
{
	const struct SlopPose p = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
	return p;
}

internal struct SlopV3 Slop_PlacedWay(const struct SlopPose *q, struct SlopV3 p)
{
	return Slop_Add(Slop_Mul(q->x, p.x), Slop_Add(Slop_Mul(q->y, p.y), Slop_Mul(q->z, p.z)));
}

internal struct SlopV3 Slop_Placed(const struct SlopPose *q, struct SlopV3 p)
{
	return Slop_Add(q->at, Slop_PlacedWay(q, p));
}

// Moves to a spot in the pose and turns there: yaw to the left, pitch nose up,
// roll to the left side down, all in degrees.
internal struct SlopPose Slop_Joint(struct SlopPose q, float x, float y, float z, float yaw, float pitch, float roll)
{
	const float d = 0.0174533f;
	const float cy = cosf(yaw * d), sy = sinf(yaw * d), cp = cosf(pitch * d), sp = sinf(pitch * d), cr = cosf(roll * d), sr = sinf(roll * d);
	struct SlopPose r;
	const struct SlopV3 z1 = {sy * cp, sp, cy * cp}, x1 = {cy, 0.0f, -sy};
	const struct SlopV3 y1 = Slop_Cross(z1, x1);
	const struct SlopV3 x2 = Slop_Sub(Slop_Mul(x1, cr), Slop_Mul(y1, sr)), y2 = Slop_Add(Slop_Mul(y1, cr), Slop_Mul(x1, sr));
	r.at = Slop_Placed(&q, Slop_V3(x, y, z));
	r.x = Slop_PlacedWay(&q, x2);
	r.y = Slop_PlacedWay(&q, y2);
	r.z = Slop_PlacedWay(&q, z1);
	return r;
}

// The same place, with everything built there larger or smaller; a negative
// width builds the other hand.
internal struct SlopPose Slop_Sized(struct SlopPose q, float x, float y, float z)
{
	q.x = Slop_Mul(q.x, x);
	q.y = Slop_Mul(q.y, y);
	q.z = Slop_Mul(q.z, z);
	return q;
}

// Starts a new part.
internal void Slop_Brush(struct SlopSculpt *s, s32 texture, float hard)
{
	s->texture = (s16)texture;
	s->hard = hard;
	s->plain = false;
	s->lift = 0.0f;
	s->part++;
}

// One triangle, seen from the side out points to (in the pose).
internal void Slop_Facet(struct SlopSculpt *s, const struct SlopV3 *p, const struct SlopRgb *c, const float (*uv)[2], struct SlopV3 out)
{
	struct SlopV3 w[3];
	for (s32 i = 0; i < 3; i++)
	{
		w[i] = Slop_Placed(&s->pose, p[i]);
	}
	const struct SlopV3 n = Slop_Cross(Slop_Sub(w[1], w[0]), Slop_Sub(w[2], w[0]));
	// Folded flat, as at the tip of a tail. It stays, though: every frame of an
	// animation needs the same facets.
	const b32 turned = Slop_Dot(n, Slop_PlacedWay(&s->pose, out)) > 0.0f;
	if (s->count >= SLOP_MAX_FACETS)
	{
		return;
	}
	struct SlopFacet *f = &s->facet[s->count++];
	for (s32 i = 0; i < 3; i++)
	{
		const s32 k = (turned && (i > 0)) ? (3 - i) : i;
		f->p[i] = w[k];
		f->c[i] = c[k];
		f->uv[i][0] = uv[k][0];
		f->uv[i][1] = uv[k][1];
	}
	f->texture = s->texture;
	f->part = s->part;
	f->plain = s->plain;
	f->hard = s->hard;
	f->lift = (s->lift + s->above) * Slop_Length(s->pose.y);
}

struct SlopCorner
{
	struct SlopV3 p;
	struct SlopRgb c;
	float u, v;
};

internal void Slop_Three(struct SlopSculpt *s, const struct SlopCorner *a, const struct SlopCorner *b, const struct SlopCorner *d, struct SlopV3 out)
{
	const struct SlopV3 p[3] = {a->p, b->p, d->p};
	const struct SlopRgb c[3] = {a->c, b->c, d->c};
	const float uv[3][2] = {{a->u, a->v}, {b->u, b->v}, {d->u, d->v}};
	Slop_Facet(s, p, c, uv, out);
}

// Four corners in reading order, folded along the shorter diagonal.
internal void Slop_Four(struct SlopSculpt *s, const struct SlopCorner *tl, const struct SlopCorner *tr, const struct SlopCorner *bl,
                        const struct SlopCorner *br, struct SlopV3 out, b32 other)
{
	if (other)
	{
		Slop_Three(s, tl, tr, br, out);
		Slop_Three(s, tl, br, bl, out);
	}
	else
	{
		Slop_Three(s, tl, tr, bl, out);
		Slop_Three(s, tr, br, bl, out);
	}
}

internal struct SlopCorner Slop_Corner(struct SlopV3 p, struct SlopRgb c, float u, float v)
{
	const struct SlopCorner k = {p, c, u, v};
	return k;
}

// ------------------------------------------------------------------ skins

// One slice through a body: half sizes to the sides, on the belly's side and on
// the back's side of the line.
struct SlopSlice
{
	float x, y, z;
	float wide, front, back;
	float box; // 1 is round, less is squarer
	struct SlopRgb belly, spine;
};

#define SLOP_SKIN_ROWS  20
#define SLOP_SKIN_SIDES 16

struct SlopSkin
{
	struct SlopV3 mid[SLOP_SKIN_ROWS];
	struct SlopCorner k[SLOP_SKIN_ROWS][SLOP_SKIN_SIDES + 1]; // from the belly round the left side
	s32 rows, sides;
};

// Pictures run up and down again, so that they meet themselves without a seam.
internal float Slop_There(float v)
{
	v = fmodf(v, 2.0f);
	return (v > 1.0f) ? 2.0f - v : v;
}

// folds, 0 for none, puts that many pleats around it, this deep.
internal void Slop_Stretch(struct SlopSkin *k, const struct SlopSlice *slice, s32 rows, s32 sides, s32 folds, float deep, float uTurns, float vTurns)
{
	k->rows = rows;
	k->sides = sides;
	for (s32 r = 0; r < rows; r++)
	{
		const struct SlopSlice *a = &slice[SLOP_MAX(r - 1, 0)], *b = &slice[SLOP_MIN(r + 1, rows - 1)], *q = &slice[r];
		struct SlopV3 along = Slop_Unit(Slop_V3(b->x - a->x, b->y - a->y, b->z - a->z));
		// Things that stand keep their slices level.
		along = (fabsf(along.y) > 0.92f) ? Slop_V3(0.0f, copysignf(1.0f, along.y), 0.0f) : along;
		const struct SlopV3 right = Slop_Unit(Slop_Sub(Slop_V3(1.0f, 0.0f, 0.0f), Slop_Mul(along, along.x)));
		const struct SlopV3 front = Slop_Cross(right, along);
		k->mid[r] = Slop_V3(q->x, q->y, q->z);
		for (s32 i = 0; i <= sides; i++)
		{
			const float turn = (float)(i % sides) / (float)sides * 6.2831853f;
			const float c = cosf(turn), d = sinf(turn);
			const float pleat = 1.0f - deep * ((folds > 0) ? (0.5f - 0.5f * cosf(turn * (float)folds)) : 0.0f);
			const float across = copysignf(powf(fabsf(d), q->box), d) * q->wide * pleat;
			const float out = copysignf(powf(fabsf(c), q->box), c) * ((c > 0.0f) ? q->front : q->back) * pleat;
			struct SlopCorner *o = &k->k[r][i];
			o->p = Slop_Add(k->mid[r], Slop_Add(Slop_Mul(right, across), Slop_Mul(front, out)));
			o->c = Slop_Mix(q->belly, q->spine, Slop_Smooth(0.5f - 0.5f * c));
			o->u = Slop_There((float)i / (float)sides * 2.0f * uTurns);
			o->v = Slop_There((float)r / (float)(rows - 1) * vTurns);
		}
	}
}

internal s32 Slop_SideStep(const struct SlopSculpt *s, s32 sides)
{
	return (s->coarse && (sides >= 6)) ? 2 : 1;
}

// Some of it, or all: rows and sides from and up to.
internal void Slop_Cover(struct SlopSculpt *s, const struct SlopSkin *k, s32 row0, s32 row1, s32 side0, s32 side1)
{
	const s32 rowStep = (s->coarse && (row1 - row0 > 1)) ? 2 : 1, sideStep = Slop_SideStep(s, k->sides);
	for (s32 r = row0; r < row1; r += rowStep)
	{
		const s32 low = SLOP_MIN(r + rowStep, row1);
		for (s32 i = side0; i < side1; i += sideStep)
		{
			const s32 a = Slop_Mod(i, k->sides), b = SLOP_MIN(a + SLOP_MIN(sideStep, side1 - i), k->sides);
			const struct SlopCorner *tl = &k->k[r][a], *tr = &k->k[r][b], *bl = &k->k[low][a], *br = &k->k[low][b];
			const struct SlopV3 mid = Slop_Mul(Slop_Add(k->mid[r], k->mid[low]), 0.5f);
			const struct SlopV3 face = Slop_Mul(Slop_Add(Slop_Add(tl->p, tr->p), Slop_Add(bl->p, br->p)), 0.25f);
			// Folds mirror each other on both sides of the body.
			Slop_Four(s, tl, tr, bl, br, Slop_Sub(face, mid), a >= k->sides / 2);
		}
	}
}

internal void Slop_Close(struct SlopSculpt *s, const struct SlopSkin *k, s32 row, float bulge)
{
	const s32 other = (row == 0) ? 1 : (k->rows - 2);
	const struct SlopV3 out = Slop_Unit(Slop_Sub(k->mid[row], k->mid[other]));
	struct SlopCorner m = k->k[row][0];
	m.p = Slop_Add(k->mid[row], Slop_Mul(out, bulge));
	m.c = Slop_Mix(k->k[row][0].c, k->k[row][k->sides / 2].c, 0.5f);
	m.u = 0.5f * (k->k[row][0].u + k->k[row][k->sides / 2].u);
	const s32 step = Slop_SideStep(s, k->sides);
	for (s32 i = 0; i < k->sides; i += step)
	{
		Slop_Three(s, &m, &k->k[row][i], &k->k[row][SLOP_MIN(i + step, k->sides)], out);
	}
}

internal void Slop_Body(struct SlopSculpt *s, const struct SlopSlice *slice, s32 rows, s32 sides, b32 first, b32 last)
{
	struct SlopSkin k;
	Slop_Stretch(&k, slice, rows, sides, 0, 0.0f, 1.0f, (float)(rows - 1) * 0.5f);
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

// A place along a limb: half sizes across, and towards where up points.
struct SlopRib
{
	float x, y, z;
	float across, up;
};

internal struct SlopRib Slop_RibAt(struct SlopV3 p, float across, float up)
{
	const struct SlopRib r = {p.x, p.y, p.z, across, up};
	return r;
}

internal void Slop_Limb(struct SlopSculpt *s, const struct SlopRib *rib, s32 rows, s32 sides, struct SlopV3 up, struct SlopRgb from, struct SlopRgb to,
                        b32 first, b32 last)
{
	struct SlopSkin k;
	const struct SlopRib *end = &rib[rows - 1];
	const b32 ring = fabsf(rib->x - end->x) + fabsf(rib->y - end->y) + fabsf(rib->z - end->z) < 0.1f;
	k.rows = rows;
	k.sides = sides;
	for (s32 r = 0; r < rows; r++)
	{
		const struct SlopRib *a = (r > 0) ? &rib[r - 1] : (ring ? (end - 1) : rib), *b = (r + 1 < rows) ? &rib[r + 1] : (ring ? &rib[1] : end), *q = &rib[r];
		const struct SlopV3 along = Slop_Unit(Slop_V3(b->x - a->x, b->y - a->y, b->z - a->z));
		const struct SlopV3 side = Slop_Unit(Slop_Cross(up, along)), high = Slop_Cross(along, side);
		k.mid[r] = Slop_V3(q->x, q->y, q->z);
		for (s32 i = 0; i <= sides; i++)
		{
			const float turn = ((float)(i % sides) + 0.5f) / (float)sides * 6.2831853f;
			struct SlopCorner *o = &k.k[r][i];
			o->p = Slop_Add(k.mid[r], Slop_Add(Slop_Mul(side, sinf(turn) * q->across), Slop_Mul(high, cosf(turn) * q->up)));
			o->c = Slop_Mix(from, to, (float)r / (float)(rows - 1));
			o->u = Slop_There((float)i / (float)sides * 2.0f);
			o->v = Slop_There((float)r * 0.5f);
		}
	}
	Slop_Cover(s, &k, 0, rows - 1, 0, sides);
	if (first)
	{
		Slop_Close(s, &k, 0, 0.0f);
	}
	if (last)
	{
		Slop_Close(s, &k, rows - 1, SLOP_MIN(rib[rows - 1].across, rib[rows - 1].up) * 0.4f);
	}
}

// A thin blade with two sides: feathers, fins, leaves. Bends through its middle.
internal void Slop_Blade(struct SlopSculpt *s, struct SlopV3 root, struct SlopV3 middle, struct SlopV3 tip, struct SlopV3 across, float thick,
                         struct SlopRgb from, struct SlopRgb to)
{
	const struct SlopV3 off = Slop_Mul(Slop_Unit(Slop_Cross(Slop_Sub(tip, root), across)), thick);
	const struct SlopRgb half = Slop_Mix(from, to, 0.5f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		const struct SlopV3 out = Slop_Mul(off, (float)side);
		const struct SlopCorner a = Slop_Corner(Slop_Sub(root, Slop_Mul(across, 0.55f)), from, 0.0f, 0.0f),
		                        b = Slop_Corner(Slop_Add(root, Slop_Mul(across, 0.55f)), from, 1.0f, 0.0f);
		const struct SlopCorner c = Slop_Corner(Slop_Sub(middle, across), half, 0.0f, 0.5f), d = Slop_Corner(Slop_Add(middle, across), half, 1.0f, 0.5f);
		const struct SlopCorner m = Slop_Corner(Slop_Add(middle, out), half, 0.5f, 0.5f), t = Slop_Corner(tip, to, 0.5f, 1.0f);
		Slop_Three(s, &a, &b, &m, out);
		Slop_Three(s, &a, &m, &c, out);
		Slop_Three(s, &b, &d, &m, out);
		Slop_Three(s, &c, &m, &t, out);
		Slop_Three(s, &m, &d, &t, out);
	}
}

// A flat piece with a picture on it.
internal void Slop_Panel(struct SlopSculpt *s, struct SlopV3 tl, struct SlopV3 tr, struct SlopV3 bl, struct SlopV3 br, struct SlopV3 out, struct SlopRgb top,
                         struct SlopRgb bottom)
{
	const struct SlopCorner a = Slop_Corner(tl, top, 0.0f, 0.0f), b = Slop_Corner(tr, top, 1.0f, 0.0f), c = Slop_Corner(bl, bottom, 0.0f, 1.0f),
	                        d = Slop_Corner(br, bottom, 1.0f, 1.0f);
	Slop_Four(s, &a, &b, &c, &d, out, false);
}

// ------------------------------------------------------------------ faces

#define SLOP_LID_STEPS 5

// The lids of an eye that looks along +z.
internal void Slop_Lids(struct SlopSculpt *s, float size, float lid, float scowl, float under, b32 noseOnLeft, struct SlopRgb skin, struct SlopRgb rim)
{
	// Two shells over it.
	for (s32 k = 0; k < 2; k++)
	{
		const b32 top = k == 0;
		const s32 strips = top ? 2 : 1;
		if (!top && (under <= 0.0f))
		{
			break;
		}
		struct SlopCorner shell[3][SLOP_LID_STEPS + 1];
		Slop_Brush(s, SLOP_FLAT, 0.15f);
		s->lift = size;
		for (s32 i = 0; i <= SLOP_LID_STEPS; i++)
		{
			const float a = ((float)i / SLOP_LID_STEPS - 0.5f) * 3.1415927f * 1.06f; // from the right to the left
			const float slope = scowl * sinf(a) * (noseOnLeft ? -1.0f : 1.0f);
			const float edge = top ? (1.10f - 2.0f * lid + slope) : (-1.15f + 1.3f * under);
			for (s32 r = 0; r <= strips; r++)
			{
				const float b = (r == 0) ? edge : (top ? Slop_Lerp(edge, 1.75f, (float)r * 0.5f) : Slop_Lerp(edge, -1.60f, (float)r));
				const float big = size * ((r == 0) ? 1.18f : 1.16f);
				shell[r][i] = Slop_Corner(Slop_V3(sinf(a) * cosf(b) * big, sinf(b) * big, cosf(a) * cosf(b) * big), ((r == 0) && top) ? rim : skin, 0.0f, 0.0f);
			}
		}
		for (s32 r = 0; r < strips; r++)
		{
			for (s32 i = 0; i < SLOP_LID_STEPS; i++)
			{
				const struct SlopV3 out = Slop_Add(shell[r][i].p, shell[r + 1][i + 1].p);
				Slop_Four(s, &shell[r][i], &shell[r][i + 1], &shell[r + 1][i], &shell[r + 1][i + 1], out, i >= SLOP_LID_STEPS / 2);
			}
		}
		// The lid's thickness.
		for (s32 i = 0; (i < SLOP_LID_STEPS) && !s->coarse; i++)
		{
			struct SlopCorner in[2] = {shell[0][i], shell[0][i + 1]};
			in[0].p = Slop_Mul(in[0].p, 0.85f);
			in[1].p = Slop_Mul(in[1].p, 0.85f);
			in[0].c = in[1].c = top ? Slop_Scale(rim, 0.6f) : Slop_Scale(skin, 0.9f);
			Slop_Four(s, &shell[0][i], &shell[0][i + 1], &in[0], &in[1], Slop_V3(0.0f, top ? -1.0f : 1.0f, 0.3f), false);
		}
	}
}

// A ball of an eye looking along +z of the pose, in its lids. lid is how far the
// upper one has come down (0 to 1), scowl drops the end next to the nose. A loose one
// is not set in a head, and has a back. under is how far up the lower one is.
internal void Slop_Eye(struct SlopSculpt *s, struct SlopPose at, float size, float lid, float scowl, float under, b32 noseOnLeft, b32 loose,
                       struct SlopRgb skin, struct SlopRgb rim)
{
	enum
	{
		SIDES = 8
	};
	const struct SlopPose back = s->pose;
	const struct SlopRgb white = {1.10f, 1.10f, 1.10f};
	struct SlopCorner ring[2][SIDES + 1];
	s->pose = at;
	Slop_Brush(s, SLOP_TEX_EYE, 0.0f);
	s->plain = true;
	for (s32 r = 0; r < 2; r++)
	{
		const float a = (r == 0) ? 0.70f : 1.50f;
		for (s32 i = 0; i <= SIDES; i++)
		{
			const float t = (float)(i % SIDES) / SIDES * 6.2831853f;
			// The picture is wrapped around the front.
			const float reach = (r == 0) ? 0.25f : 0.485f;
			ring[r][i] =
			    Slop_Corner(Slop_V3(sinf(t) * sinf(a) * size, cosf(t) * sinf(a) * size, cosf(a) * size), white, 0.5f - sinf(t) * reach, 0.5f - cosf(t) * reach);
		}
	}
	const struct SlopCorner front = Slop_Corner(Slop_V3(0.0f, 0.0f, size), white, 0.5f, 0.5f);
	const s32 step = Slop_SideStep(s, SIDES);
	for (s32 i = 0; i < SIDES; i += step)
	{
		const struct SlopV3 out = ring[1][i].p;
		if (step == 1)
		{
			Slop_Three(s, &front, &ring[0][i], &ring[0][i + 1], Slop_V3(0.0f, 0.0f, 1.0f));
			Slop_Four(s, &ring[0][i], &ring[0][i + 1], &ring[1][i], &ring[1][i + 1], Slop_Add(out, Slop_V3(0.0f, 0.0f, 0.3f)), false);
		}
		else
		{
			Slop_Three(s, &front, &ring[1][i], &ring[1][i + step], Slop_Add(out, Slop_V3(0.0f, 0.0f, size)));
		}
	}
	if (loose)
	{
		const struct SlopCorner behind = Slop_Corner(Slop_V3(0.0f, 0.0f, -size * 0.9f), Slop_Scale(skin, 0.7f), 0.0f, 0.0f);
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		for (s32 i = 0; i < SIDES; i += step)
		{
			struct SlopCorner a = ring[1][i], b = ring[1][i + step];
			a.c = b.c = skin;
			a.p = Slop_V3(a.p.x * 1.12f, a.p.y * 1.12f, a.p.z - size * 0.1f);
			b.p = Slop_V3(b.p.x * 1.12f, b.p.y * 1.12f, b.p.z - size * 0.1f);
			Slop_Three(s, &behind, &a, &b, Slop_V3(a.p.x, a.p.y, -size * 0.5f));
		}
	}
	Slop_Lids(s, size, lid, scowl, under, noseOnLeft, skin, rim);
	s->pose = back;
}

// What a goose looks at you with: small, round and dark all over, in a thin ring.
internal void Slop_BeadyEye(struct SlopSculpt *s, struct SlopPose at, float size, float lid, struct SlopRgb skin, struct SlopRgb ring)
{
	enum
	{
		SIDES = 8,
		ROWS = 3
	};
	const struct SlopPose back = s->pose;
	const float layer = 0.4f * size, above = s->above; // it sits in a head
	const struct SlopRgb black = {0.07f, 0.05f, 0.07f}, brown = {0.44f, 0.22f, 0.10f}, white = {1.60f, 1.60f, 1.66f};
	struct SlopCorner ball[ROWS][SIDES + 1];
	struct SlopRib round[SIDES + 1];
	s->pose = at;
	s->above = above + layer;
	for (s32 i = 0; i <= SIDES; i++)
	{
		const float t = (float)(i % SIDES) / SIDES * 6.2831853f;
		for (s32 r = 0; r < ROWS; r++)
		{
			// Some light comes through it from below.
			const float a = 0.52f * (float)(r + 1), shine = (r == 1) ? SLOP_MAX(-cosf(t), 0.0f) : 0.0f;
			ball[r][i] = Slop_Corner(Slop_V3(sinf(t) * sinf(a) * size, cosf(t) * sinf(a) * size, cosf(a) * size), Slop_Mix(black, brown, shine), 0.0f, 0.0f);
		}
		round[i] = Slop_RibAt(Slop_V3(sinf(t) * size * 1.04f, cosf(t) * size * 1.04f, size * 0.10f), size * 0.15f, size * 0.17f);
	}
	const struct SlopCorner front = Slop_Corner(Slop_V3(0.0f, 0.0f, size), black, 0.0f, 0.0f);
	const s32 step = Slop_SideStep(s, SIDES);
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->plain = true;
	for (s32 i = 0; i < SIDES; i += step)
	{
		Slop_Three(s, &front, &ball[0][i], &ball[0][i + step], Slop_V3(0.0f, 0.0f, 1.0f));
		for (s32 r = 0; r + 1 < ROWS; r++)
		{
			Slop_Four(s, &ball[r][i], &ball[r][i + step], &ball[r + 1][i], &ball[r + 1][i + step], Slop_Add(ball[r + 1][i].p, Slop_V3(0.0f, 0.0f, size * 0.3f)),
			          false);
		}
	}
	// The sky in it.
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	s->plain = true;
	s->lift = layer * 2.0f;
	Slop_Panel(s, Slop_V3(-size * 0.44f, size * 0.60f, size * 0.76f), Slop_V3(-size * 0.10f, size * 0.66f, size * 0.82f),
	           Slop_V3(-size * 0.40f, size * 0.32f, size * 0.93f), Slop_V3(-size * 0.12f, size * 0.38f, size * 0.98f), Slop_V3(-0.2f, 0.4f, 1.0f), white,
	           white);
	Slop_Brush(s, SLOP_FLAT, 0.1f);
	s->lift = layer;
	Slop_Limb(s, round, SIDES + 1, 4, Slop_V3(0.0f, 0.0f, 1.0f), ring, ring, false, false);
	s->above = above + layer * 3.0f;
	Slop_Lids(s, size, lid, 0.14f, 0.10f + 0.40f * lid, false, skin, Slop_Scale(skin, 0.45f));
	s->above = above;
	s->pose = back;
}

enum SlopToothKind
{
	SLOP_TOOTH_FRONT, // broad and flat, like a spade
	SLOP_TOOTH_SIDE,  // the same, but slimmer
	SLOP_TOOTH_EYE,   // pointed
	SLOP_TOOTH_BACK,  // a thick one, for grinding
};

// A human tooth, with its root at the pose and its crown down along -y, seen from
// +z. worn picks which of four it looks like. Only round means a back to it.
internal void Slop_Tooth(struct SlopSculpt *s, struct SlopPose at, float w, float h, float d, enum SlopToothKind kind, s32 worn, b32 round)
{
	enum
	{
		ROWS = 4
	};
	local_persist const float shape[4][ROWS][4] = {
	    // down, wide, to the front, to the back
	    {{0.0f, 0.70f, 0.62f, 0.80f}, {0.42f, 0.94f, 1.00f, 0.90f}, {0.84f, 1.00f, 0.82f, 0.60f}, {1.0f, 0.86f, 0.40f, 0.30f}},
	    {{0.0f, 0.74f, 0.62f, 0.80f}, {0.42f, 0.92f, 1.00f, 0.90f}, {0.80f, 0.96f, 0.80f, 0.60f}, {0.97f, 0.70f, 0.40f, 0.30f}},
	    {{0.0f, 0.78f, 0.72f, 0.90f}, {0.40f, 1.00f, 1.12f, 1.00f}, {0.76f, 0.80f, 0.86f, 0.70f}, {1.12f, 0.16f, 0.30f, 0.20f}},
	    {{0.0f, 0.80f, 0.80f, 1.10f}, {0.36f, 1.00f, 1.10f, 1.30f}, {0.76f, 0.98f, 1.00f, 1.20f}, {0.92f, 0.74f, 0.66f, 0.80f}},
	};
	const struct SlopPose back = s->pose;
	struct SlopSlice slice[ROWS];
	struct SlopSkin k;
	const struct SlopRgb crown = {1.32f, 1.32f, 1.30f};
	// Small ones can do with less.
	const b32 small = h < 60.0f;
	const s32 sides = small ? 6 : 8;
	s32 rows = 0;
	s->pose = at;
	for (s32 r = 0; r < ROWS; r++)
	{
		const float *q = shape[kind][r];
		const struct SlopSlice one = {0.0f, -q[0] * h, 0.0f, q[1] * w, q[3] * d, q[2] * d, 0.62f, crown, crown};
		if (!small || (r != 1))
		{
			slice[rows++] = one;
		}
	}
	Slop_Brush(s, SLOP_TEX_TOOTH, 0.25f);
	// Running down, the back's side is the front.
	Slop_Stretch(&k, slice, rows, sides, 0, 0.0f, 1.0f, 1.0f);
	for (s32 r = 0; r < rows; r++)
	{
		for (s32 i = 0; i <= sides; i++)
		{
			const float u = Slop_Clamp(0.5f - 0.48f * k.k[r][i].p.x / SLOP_MAX(w, 1.0f), 0.02f, 0.98f);
			k.k[r][i].u = ((float)(worn & 1) + u) * 0.5f;
			k.k[r][i].v = ((float)((worn >> 1) & 1) + Slop_Clamp(-k.k[r][i].p.y / h, 0.02f, 0.98f)) * 0.5f;
		}
	}
	Slop_Cover(s, &k, 0, rows - 1, round ? 0 : (sides / 2 - 2), round ? sides : (sides / 2 + 2));
	if (round)
	{
		Slop_Close(s, &k, rows - 1, 0.0f);
	}
	s->pose = back;
}

struct SlopMouth
{
	float wide, turn;  // half the width, and how far it runs around the face (degrees each way)
	float open, smile; // how far apart the lips are, and how far the corners go up
	s32 upper, lower;  // teeth
	float upperLong, lowerLong;
	float lip; // thickness
	struct SlopRgb skin;
};

// A mouth, looking along +z of the pose, which is on the skin: lips, gums, teeth
// and the dark behind them.
internal void Slop_Mouth(struct SlopSculpt *s, struct SlopPose at, const struct SlopMouth *m)
{
	enum
	{
		STEPS = 6
	};
	const struct SlopPose back = s->pose;
	const struct SlopRgb dark = {0.16f, 0.05f, 0.09f}, gum = {1.15f, 0.42f, 0.46f}, pale = {1.25f, 0.62f, 0.60f};
	const float half = m->turn * 0.0174533f, round = m->wide / sinf(half);
	struct SlopRib rim[2][STEPS + 1];
	at = Slop_Joint(at, 0.0f, 0.0f, m->lip * 1.1f, 0.0f, 0.0f, 0.0f);
	s->pose = at;
	for (s32 i = 0; i <= STEPS; i++)
	{
		const float t = (float)i / STEPS * 2.0f - 1.0f, a = t * half;
		const float gape = 0.5f * m->open * sqrtf(SLOP_MAX(1.0f - powf(fabsf(t), 5.0f), 0.0f)), up = m->smile * t * t;
		for (s32 k = 0; k < 2; k++)
		{
			const struct SlopRib r = {sinf(a) * round, up + ((k == 0) ? gape : -gape), (cosf(a) - 1.0f) * round, m->lip * (1.15f - 0.45f * t * t),
			                          m->lip * (1.0f - 0.35f * t * t)};
			rim[k][i] = r;
		}
	}
	// The dark.
	Slop_Brush(s, SLOP_FLAT, 0.0f);
	for (s32 i = 0; i < STEPS; i++)
	{
		const float in = m->lip * 0.8f;
		const struct SlopRib *a = &rim[0][i], *b = &rim[0][i + 1], *c = &rim[1][i], *d = &rim[1][i + 1];
		Slop_Panel(s, Slop_V3(a->x * 0.97f, a->y, a->z - in), Slop_V3(b->x * 0.97f, b->y, b->z - in), Slop_V3(c->x * 0.97f, c->y, c->z - in),
		           Slop_V3(d->x * 0.97f, d->y, d->z - in), Slop_V3(0.0f, 0.0f, 1.0f), dark, dark);
	}
	for (s32 k = 0; k < 2; k++)
	{
		const s32 count = (k == 0) ? m->upper : m->lower;
		const float tall = (k == 0) ? m->upperLong : m->lowerLong;
		if (count == 0)
		{
			continue;
		}
		// Broad in the middle, slimmer to the sides.
		float width[16], sum = 0.0f, reach = 0.0f;
		for (s32 i = 0; i < count; i++)
		{
			const float off = fabsf((float)i - 0.5f * (float)(count - 1));
			width[i] = (k == 1) ? 1.0f : ((off < 0.9f) ? 1.35f : ((off < 1.9f) ? 1.0f : 0.92f));
			sum += width[i];
		}
		// What shows of the gums under the lip.
		const float down = (k == 0) ? -1.0f : 1.0f;
		Slop_Brush(s, SLOP_FLAT, 0.1f);
		for (s32 i = 0; i < STEPS; i++)
		{
			const struct SlopRib *a = &rim[k][i], *b = &rim[k][i + 1];
			const float reach = m->lip * 1.45f + tall * 0.10f, out = m->lip * 0.10f;
			const float highA = SLOP_MIN(reach, 0.6f * (rim[0][i].y - rim[1][i].y)), highB = SLOP_MIN(reach, 0.6f * (rim[0][i + 1].y - rim[1][i + 1].y));
			Slop_Panel(s, Slop_V3(a->x, a->y, a->z + out), Slop_V3(b->x, b->y, b->z + out), Slop_V3(a->x * 0.97f, a->y + down * highA, a->z - m->lip * 0.5f),
			           Slop_V3(b->x * 0.97f, b->y + down * highB, b->z - m->lip * 0.5f), Slop_V3(0.0f, 0.0f, 1.0f), pale, gum);
		}
		for (s32 i = 0; i < count; i++)
		{
			const float t = ((reach + width[i] * 0.5f) / sum * 2.0f - 1.0f) * 0.90f, a = t * half;
			const float gape = 0.5f * m->open * sqrtf(1.0f - powf(fabsf(t), 5.0f));
			const float off = fabsf((float)i - 0.5f * (float)(count - 1));
			reach += width[i];
			const struct SlopPose root =
			    Slop_Joint(at, sinf(a) * round * 0.985f, m->smile * t * t + ((k == 0) ? gape : -gape), (cosf(a) - 1.0f) * round - m->lip * 0.35f, a * 57.29578f,
			               0.0f, ((k == 0) ? 0.0f : 180.0f) + 7.0f * (Slop_Hash(i, k, 77 + count) - 0.5f));
			const float w = width[i] / sum * half * round * 0.93f;
			Slop_Tooth(s, root, w, tall * (0.92f + 0.16f * Slop_Hash(i, k, 71)), SLOP_MIN(w * 0.75f, m->lip * 1.1f),
			           (off < 1.9f) ? SLOP_TOOTH_FRONT : ((off < 2.9f) ? SLOP_TOOTH_EYE : SLOP_TOOTH_BACK), (s32)(Slop_Hash(i, k, 73) * 2.99f), false);
		}
	}
	for (s32 k = 0; k < 2; k++)
	{
		Slop_Brush(s, SLOP_FLAT, 0.2f);
		s->lift = m->lip * 2.0f;
		Slop_Limb(s, rim[k], STEPS + 1, 4, Slop_V3(0.0f, 1.0f, 0.0f), m->skin, m->skin, true, true);
	}
	s->pose = back;
}

// A big cartoon hand, fingers along +z, palm down and the thumb on its left
// (mirror the pose for the other hand). fist: 0 is flat, 1 is closed.
internal void Slop_Hand(struct SlopSculpt *s, struct SlopPose at, float fist, s32 texture, struct SlopRgb skin, struct SlopRgb tips)
{
	const struct SlopPose back = s->pose;
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	s->pose = at;
	Slop_Brush(s, texture, 0.2f);
	const struct SlopRib palm[4] = {
	    {0.0f, 0.0f, -6.0f, 13.0f, 11.0f}, {0.0f, 1.0f, 12.0f, 22.0f, 15.0f}, {-1.0f, 2.0f, 40.0f, 28.0f, 14.0f}, {-1.0f, -1.0f, 54.0f, 20.0f, 9.0f}};
	Slop_Limb(s, palm, 4, 7, up, skin, skin, false, true);
	for (s32 k = 0; k < 4; k++)
	{
		const b32 thumb = k == 3;
		const float bend = (thumb ? 0.55f : 1.25f) * fist + 0.12f, more = bend + (thumb ? 0.8f : 1.5f) * fist + 0.15f;
		const float out = thumb ? 0.85f : ((float)k - 1.0f) * -0.16f, long1 = thumb ? 24.0f : ((k == 1) ? 29.0f : 25.0f), long2 = thumb ? 19.0f : 20.0f,
		            fat = thumb ? 11.0f : 10.5f;
		const struct SlopV3 root = thumb ? Slop_V3(19.0f, -2.0f, 14.0f) : Slop_V3(((float)k - 1.0f) * -18.0f - 1.0f, 1.0f, 46.0f);
		const struct SlopV3 one = {sinf(out) * cosf(bend), -sinf(bend), cosf(out) * cosf(bend)},
		                    two = {sinf(out) * cosf(more), -sinf(more), cosf(out) * cosf(more)};
		const struct SlopV3 knee = Slop_Add(root, Slop_Mul(one, long1)), tip = Slop_Add(knee, Slop_Mul(two, long2));
		const struct SlopRib f[4] = {{root.x, root.y, root.z, fat, fat},
		                             {knee.x, knee.y, knee.z, fat * 1.02f, fat * 1.02f},
		                             {knee.x + two.x * long2 * 0.7f, knee.y + two.y * long2 * 0.7f, knee.z + two.z * long2 * 0.7f, fat * 1.05f, fat},
		                             {tip.x, tip.y, tip.z, fat * 0.6f, fat * 0.55f}};
		Slop_Brush(s, texture, 0.2f);
		Slop_Limb(s, f, 4, 4, (more > 1.2f) ? Slop_V3(0.0f, 0.6f, 0.8f) : up, skin, tips, false, true);
	}
	s->pose = back;
}

// A soft shadow under whatever stands here (only where the light is baked).
internal void Slop_Shade(struct SlopSculpt *s, float w, float d)
{
	const struct SlopRgb grey = {0.5f, 0.5f, 0.5f};
	Slop_Brush(s, SLOP_TEX_SHADE, 0.0f);
	s->plain = true;
	Slop_Panel(s, Slop_V3(w, 4.0f, d), Slop_V3(-w, 4.0f, d), Slop_V3(w, 4.0f, -d), Slop_V3(-w, 4.0f, -d), Slop_V3(0.0f, 1.0f, 0.0f), grey, grey);
}

// ------------------------------------------------------------------ painted light

#define SLOP_SHADE_RAYS 28

struct SlopWeld
{
	struct SlopV3 p, n;
	float open; // how much sky it sees
};

// Facets that lie together, and a ball around them: most rays miss it.
struct SlopLump
{
	struct SlopV3 mid;
	float radius;
	s32 first, end;
};

#define SLOP_MAX_LUMPS 160

internal float Slop_HitFacet(const struct SlopFacet *f, struct SlopV3 from, struct SlopV3 way)
{
	const struct SlopV3 a = Slop_Sub(f->p[1], f->p[0]), b = Slop_Sub(f->p[2], f->p[0]), h = Slop_Cross(way, b);
	const float det = Slop_Dot(a, h);
	if (fabsf(det) < 1e-4f)
	{
		return 1e9f;
	}
	const struct SlopV3 q = Slop_Sub(from, f->p[0]);
	const float u = Slop_Dot(q, h) / det;
	if ((u < 0.0f) || (u > 1.0f))
	{
		return 1e9f;
	}
	const struct SlopV3 r = Slop_Cross(q, a);
	const float v = Slop_Dot(way, r) / det, t = Slop_Dot(b, r) / det;
	return ((v < 0.0f) || (u + v > 1.0f) || (t < 0.5f)) ? 1e9f : t;
}

// Light from above, less of it where the character is in its own way.
internal void Slop_PaintShade(struct SlopSculpt *s, b32 stands)
{
	struct SlopWeld *weld = calloc((size_t)s->count * 3, sizeof(*weld));
	s32 *at = calloc((size_t)s->count * 3, sizeof(*at));
	if ((weld == NULL) || (at == NULL))
	{
		free(weld);
		free(at);
		return;
	}
	s32 count = 0, partStart = 0;
	struct SlopV3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
	for (s32 i = 0; i < s->count * 3; i++)
	{
		const struct SlopFacet *f = &s->facet[i / 3];
		partStart = ((i > 0) && (f->part != s->facet[(i - 1) / 3].part)) ? count : partStart;
		const struct SlopV3 p = f->p[i % 3], n = Slop_Cross(Slop_Sub(f->p[2], f->p[0]), Slop_Sub(f->p[1], f->p[0]));
		if (f->texture != SLOP_TEX_SHADE)
		{
			lo = Slop_Min3(lo, p);
			hi = Slop_Max3(hi, p);
		}
		s32 k = partStart;
		while ((k < count) && ((fabsf(weld[k].p.x - p.x) + fabsf(weld[k].p.y - p.y) + fabsf(weld[k].p.z - p.z) > 0.05f)))
		{
			k++;
		}
		if (k == count)
		{
			weld[count++].p = p;
		}
		weld[k].n = Slop_Add(weld[k].n, n);
		at[i] = k;
	}
	struct SlopLump lump[SLOP_MAX_LUMPS];
	s32 lumps = 0;
	for (s32 i = 0; i < s->count; i = lump[lumps++].end)
	{
		struct SlopLump *l = &lump[lumps];
		l->first = i;
		l->mid = Slop_V3(0.0f, 0.0f, 0.0f);
		for (l->end = i; (l->end < s->count) && ((lumps + 1 == SLOP_MAX_LUMPS) || ((l->end < i + 24) && (s->facet[l->end].part == s->facet[i].part))); l->end++)
		{
			l->mid = Slop_Add(l->mid, Slop_Add(s->facet[l->end].p[0], Slop_Add(s->facet[l->end].p[1], s->facet[l->end].p[2])));
		}
		l->mid = Slop_Mul(l->mid, 1.0f / (3.0f * (float)(l->end - i)));
		l->radius = 0.0f;
		for (s32 k = i * 3; k < l->end * 3; k++)
		{
			l->radius = SLOP_MAX(l->radius, Slop_Length(Slop_Sub(s->facet[k / 3].p[k % 3], l->mid)));
		}
	}
	const struct SlopV3 size = Slop_Sub(hi, lo);
	const float reach = 0.42f * SLOP_MAX(size.x, SLOP_MAX(size.y, size.z)), step = SLOP_MAX(reach * 0.004f, 0.4f);
	for (s32 k = 0; k < count; k++)
	{
		struct SlopWeld *w = &weld[k];
		w->n = Slop_Unit(w->n);
		const struct SlopV3 pick = (fabsf(w->n.y) > 0.8f) ? Slop_V3(1.0f, 0.0f, 0.0f) : Slop_V3(0.0f, 1.0f, 0.0f);
		const struct SlopV3 a = Slop_Unit(Slop_Cross(pick, w->n)), b = Slop_Cross(w->n, a);
		const struct SlopV3 from = Slop_Add(w->p, Slop_Mul(w->n, step));
		float shut = 0.0f;
		for (s32 r = 0; r < SLOP_SHADE_RAYS; r++)
		{
			const float d = ((float)r + 0.5f) / SLOP_SHADE_RAYS, turn = (float)r * 2.3999632f, out = sqrtf(d) * 0.98f;
			const struct SlopV3 way = Slop_Add(Slop_Mul(w->n, sqrtf(1.0f - out * out)), Slop_Add(Slop_Mul(a, cosf(turn) * out), Slop_Mul(b, sinf(turn) * out)));
			float nearest = reach;
			for (s32 q = 0; q < lumps; q++)
			{
				const struct SlopV3 to = Slop_Sub(lump[q].mid, from);
				const float along = Slop_Dot(to, way), radius = lump[q].radius;
				if ((along < -radius) || (along - radius > nearest) || (Slop_Dot(to, to) - along * along > radius * radius) ||
				    (s->facet[lump[q].first].texture == SLOP_TEX_SHADE))
				{
					continue;
				}
				for (s32 i = lump[q].first; i < lump[q].end; i++)
				{
					nearest = SLOP_MIN(nearest, Slop_HitFacet(&s->facet[i], from, way));
				}
			}
			float dark = 1.0f - nearest / reach;
			if (stands && (way.y < -0.01f))
			{
				// The ground, which throws some light back.
				dark = SLOP_MAX(dark, 0.55f * (1.0f - SLOP_MIN(from.y / -way.y, reach) / reach));
			}
			shut += dark;
		}
		w->open = 1.0f - shut / SLOP_SHADE_RAYS;
	}
	const struct SlopV3 key = Slop_Unit(Slop_V3(0.40f, 0.80f, 0.50f));
	for (s32 i = 0; i < s->count * 3; i++)
	{
		struct SlopFacet *f = &s->facet[i / 3];
		const struct SlopWeld *w = &weld[at[i]];
		if (f->texture == SLOP_TEX_SHADE)
		{
			continue;
		}
		const struct SlopV3 face = Slop_Unit(Slop_Cross(Slop_Sub(f->p[2], f->p[0]), Slop_Sub(f->p[1], f->p[0])));
		const struct SlopV3 n = Slop_Unit(Slop_LerpV3(w->n, face, f->hard));
		const float open = powf(SLOP_MAX(w->open, 0.0f), 1.35f);
		float light = (0.46f + 0.26f * (0.5f + 0.5f * n.y) + 0.50f * SLOP_MAX(Slop_Dot(n, key), 0.0f)) * Slop_Lerp(0.30f, 1.0f, open);
		light = f->plain ? Slop_Lerp(0.55f, 1.0f, open) : light;
		// Shade is cooler than light, never only darker.
		const float cool = Slop_Clamp(1.0f - light, 0.0f, 1.0f);
		f->c[i % 3] = Slop_Rgb(f->c[i % 3].r * light * (1.0f - 0.10f * cool), f->c[i % 3].g * light * (1.0f - 0.22f * cool),
		                       f->c[i % 3].b * light * (1.0f + 0.12f * cool));
	}
	free(weld);
	free(at);
}

// ------------------------------------------------------------------ into the game's format

#define SLOP_MODEL_COLORS 127 // what a command can point at
#define SLOP_MODEL_FACES  500 // and how many different cuts of pictures

// How a model is seen: close by, from afar, from further away and as a few pixels.
#define SLOP_VIEWS        4

// A finished sculpture, with its corners in every frame.
struct SlopDraft
{
	struct SlopSculpt *s;
	struct SlopV3 *pos;
	s32 frames;
};

// The first frame decides colours and pictures; the others only move corners.
internal void Slop_DraftModel(struct SlopDraft *d, SlopShape shape, s32 frames, b32 stands, b32 coarse)
{
	d->frames = frames;
	d->s = calloc(1, sizeof(*d->s));
	d->pos = calloc((size_t)frames * SLOP_MAX_FACETS * 3, sizeof(*d->pos));
	if ((d->s == NULL) || (d->pos == NULL) || (shape == NULL))
	{
		free(d->s);
		free(d->pos);
		d->s = NULL;
		d->pos = NULL;
		return;
	}
	// Back to front, so that the first frame's colours are what is left.
	for (s32 f = frames - 1; f >= 0; f--)
	{
		d->s->count = 0;
		d->s->part = 0;
		d->s->pose = Slop_Ground();
		d->s->above = 0.0f;
		d->s->coarse = coarse;
		shape(d->s, f);
		for (s32 i = 0; i < d->s->count * 3; i++)
		{
			// What was added last is drawn over the rest: it goes first in the list.
			d->pos[f * SLOP_MAX_FACETS * 3 + i] = d->s->facet[d->s->count - 1 - i / 3].p[i % 3];
		}
	}
	Slop_PaintShade(d->s, stands);
}

// ------------------------------------------------------------------ for seeing it from further away still

struct SlopMeet
{
	s32 corner;
	s32 to;    // the corner that stands for it
	float out; // how far from the middle
};

internal int Slop_ByOut(const void *a, const void *b)
{
	const struct SlopMeet *x = a, *y = b;
	return (x->out != y->out) ? ((x->out < y->out) ? 1 : -1) : ((x->corner < y->corner) ? -1 : (x->corner > y->corner));
}

// Corners that stay within reach of each other in every frame become one: the first of them.
internal void Slop_WeldCorners(const struct SlopDraft *d, struct SlopMeet *weld, s32 count, float reach, s32 *kept)
{
	s32 keeps = 0;
	for (s32 i = 0; i < count; i++)
	{
		const struct SlopV3 *at = &d->pos[weld[i].corner];
		float best = reach * reach;
		weld[i].to = weld[i].corner;
		for (s32 k = 0; k < keeps; k++)
		{
			const struct SlopV3 *other = &d->pos[kept[k]];
			struct SlopV3 off = Slop_Sub(at[0], other[0]);
			const float near0 = Slop_Dot(off, off);
			b32 stays = near0 < best;
			for (s32 f = 1; stays && (f < d->frames); f++)
			{
				off = Slop_Sub(at[f * SLOP_MAX_FACETS * 3], other[f * SLOP_MAX_FACETS * 3]);
				stays = Slop_Dot(off, off) < reach * reach;
			}
			if (stays)
			{
				best = near0;
				weld[i].to = kept[k];
			}
		}
		if (weld[i].to == weld[i].corner)
		{
			kept[keeps++] = weld[i].corner;
		}
	}
}

internal float Slop_Wide(const struct SlopV3 *a, const struct SlopV3 *b, const struct SlopV3 *c)
{
	return Slop_Length(Slop_Cross(Slop_Sub(*b, *a), Slop_Sub(*c, *a)));
}

// Which facets are left when their corners have moved together. Of two in the same place
// the bigger one stays. Returns more than most as soon as there are.
internal s32 Slop_FacetsLeft(const struct SlopDraft *d, const s32 *to, s32 most, s32 *left)
{
	s32 count = 0;
	for (s32 i = 0; (i < d->s->count) && (count <= most); i++)
	{
		const s32 a = to[i * 3], b = to[i * 3 + 1], c = to[i * 3 + 2];
		b32 twin = false;
		if ((a == b) || (b == c) || (c == a))
		{
			continue;
		}
		for (s32 k = 0; (k < count) && !twin; k++)
		{
			const s32 *o = &to[left[k] * 3];
			twin = ((o[0] == a) && (o[1] == b) && (o[2] == c)) || ((o[1] == a) && (o[2] == b) && (o[0] == c)) || ((o[2] == a) && (o[0] == b) && (o[1] == c));
			if (twin && (Slop_Wide(&d->pos[i * 3], &d->pos[i * 3 + 1], &d->pos[i * 3 + 2]) >
			             Slop_Wide(&d->pos[left[k] * 3], &d->pos[left[k] * 3 + 1], &d->pos[left[k] * 3 + 2])))
			{
				left[k] = i;
			}
		}
		if (!twin)
		{
			left[count++] = i;
		}
	}
	return count;
}

// The same with no more than so many facets, for where it is a few pixels tall. Empty if
// it hasn't many more anyway.
internal void Slop_SimpleDraft(struct SlopDraft *d, const struct SlopDraft *from, s32 most)
{
	const s32 corners = (from->s != NULL) ? from->s->count * 3 : 0;
	memset(d, 0, sizeof(*d));
	if (corners < most * 4)
	{
		return;
	}
	struct SlopMeet *weld = malloc((size_t)corners * sizeof(*weld));
	s32 *to = malloc((size_t)corners * sizeof(*to));
	s32 *moved = malloc((size_t)corners * sizeof(*moved));
	s32 *kept = malloc((size_t)corners * sizeof(*kept));
	s32 *left = malloc((size_t)corners * sizeof(*left));
	s32 *best = malloc((size_t)corners * sizeof(*best));
	s32 facets = 0;
	if ((weld != NULL) && (to != NULL) && (moved != NULL) && (kept != NULL) && (left != NULL) && (best != NULL))
	{
		// What is one corner already.
		struct SlopV3 middle = {0.0f, 0.0f, 0.0f};
		for (s32 i = 0; i < corners; i++)
		{
			weld[i].corner = i;
			middle = Slop_Add(middle, Slop_Mul(from->pos[i], 1.0f / (float)corners));
		}
		Slop_WeldCorners(from, weld, corners, 0.01f, kept);
		s32 each = 0;
		float far = 0.0f;
		for (s32 i = 0; i < corners; i++)
		{
			to[i] = weld[i].to;
			if (weld[i].to == i)
			{
				// The outline comes first: it is what is seen from afar.
				weld[each].corner = i;
				weld[each].out = Slop_Length(Slop_Sub(from->pos[i], middle));
				far = SLOP_MAX(far, weld[each].out);
				each++;
			}
		}
		qsort(weld, (size_t)each, sizeof(*weld), Slop_ByOut);

		// As little as it takes.
		float low = 0.0f, high = far;
		for (s32 pass = 0; pass < 9; pass++)
		{
			const float reach = (low + high) * 0.5f;
			Slop_WeldCorners(from, weld, each, reach, kept);
			for (s32 i = 0; i < each; i++)
			{
				moved[weld[i].corner] = weld[i].to;
			}
			for (s32 i = 0; i < corners; i++)
			{
				kept[i] = moved[to[i]];
			}
			const s32 count = Slop_FacetsLeft(from, kept, most, left);
			if (count > most)
			{
				low = reach;
				continue;
			}
			high = reach;
			facets = count;
			for (s32 i = 0; i < count * 3; i++)
			{
				best[i] = kept[left[i / 3] * 3 + i % 3];
			}
			// And which facets they are.
			memcpy(&best[count * 3], left, (size_t)count * sizeof(*left));
		}
		d->s = (facets > 0) ? calloc(1, sizeof(*d->s)) : NULL;
		d->pos = (facets > 0) ? calloc((size_t)from->frames * SLOP_MAX_FACETS * 3, sizeof(*d->pos)) : NULL;
	}
	if ((d->s != NULL) && (d->pos != NULL))
	{
		d->frames = from->frames;
		d->s->count = facets;
		for (s32 i = 0; i < facets; i++)
		{
			// Corners are listed from the last facet to the first.
			d->s->facet[facets - 1 - i] = from->s->facet[from->s->count - 1 - best[facets * 3 + i]];
		}
		for (s32 f = 0; f < d->frames; f++)
		{
			for (s32 i = 0; i < facets * 3; i++)
			{
				d->pos[f * SLOP_MAX_FACETS * 3 + i] = from->pos[f * SLOP_MAX_FACETS * 3 + best[i]];
			}
		}
	}
	else
	{
		free(d->s);
		free(d->pos);
		memset(d, 0, sizeof(*d));
	}
	free(weld);
	free(to);
	free(moved);
	free(kept);
	free(left);
	free(best);
}

internal float Slop_ColorDistance(struct SlopRgb a, struct SlopRgb b)
{
	const float dr = a.r - b.r, dg = a.g - b.g, db = a.b - b.b;
	return dr * dr * 0.8f + dg * dg * 1.4f + db * db * 0.6f;
}

// The colours that fit best. Returns how many; use says which one each gets.
internal s32 Slop_ModelPalette(const struct SlopRgb *want, s32 count, struct SlopRgb *palette, u8 *use)
{
	float *away = malloc((size_t)count * sizeof(*away));
	s32 used = 0;
	if (away == NULL)
	{
		return 0;
	}
	for (s32 i = 0; i < count; i++)
	{
		away[i] = 1e9f;
	}
	while (used < SLOP_MODEL_COLORS)
	{
		s32 far = 0;
		for (s32 i = 1; i < count; i++)
		{
			far = (away[i] > away[far]) ? i : far;
		}
		if (away[far] < 1e-5f)
		{
			break;
		}
		palette[used] = want[far];
		for (s32 i = 0; i < count; i++)
		{
			away[i] = SLOP_MIN(away[i], Slop_ColorDistance(want[i], palette[used]));
		}
		used++;
	}
	for (s32 pass = 0; pass < 5; pass++)
	{
		struct SlopRgb sum[SLOP_MODEL_COLORS];
		s32 share[SLOP_MODEL_COLORS];
		memset(sum, 0, sizeof(sum));
		memset(share, 0, sizeof(share));
		for (s32 i = 0; i < count; i++)
		{
			s32 best = 0;
			for (s32 k = 1; k < used; k++)
			{
				best = (Slop_ColorDistance(want[i], palette[k]) < Slop_ColorDistance(want[i], palette[best])) ? k : best;
			}
			use[i] = (u8)best;
			sum[best] = Slop_Rgb(sum[best].r + want[i].r, sum[best].g + want[i].g, sum[best].b + want[i].b);
			share[best]++;
		}
		for (s32 k = 0; (k < used) && (pass < 4); k++)
		{
			palette[k] = (share[k] > 0) ? Slop_Scale(sum[k], 1.0f / (float)share[k]) : palette[k];
		}
	}
	free(away);
	return used;
}

// Out of room for another cut: the one that differs least will have to do.
internal s32 Slop_NearestCut(const struct TextureLayout *cuts, s32 count, const struct TextureLayout *l)
{
	s32 best = 0, bestOff = 1 << 30;
	for (s32 k = 0; k < count; k++)
	{
		const struct TextureLayout *c = &cuts[k];
		if ((c->tpage != l->tpage) || (c->clut != l->clut))
		{
			continue;
		}
		const s32 off = abs(c->u0 - l->u0) + abs(c->v0 - l->v0) + abs(c->u1 - l->u1) + abs(c->v1 - l->v1) + abs(c->u2 - l->u2) + abs(c->v2 - l->v2);
		if (off < bestOff)
		{
			best = k;
			bestOff = off;
		}
	}
	return best;
}

// Finds or adds the cut of a picture that one facet shows.
internal s32 Slop_ModelCut(struct TextureLayout *cuts, struct TextureLayout **table, s32 *count, s32 room, const struct SlopFacet *f)
{
	const struct TextureLayout *whole = &SlopCup_Texture((enum SlopTexture)f->texture, 1, 1, 0, 0)->near;
	const float w = (float)(whole->u1 - whole->u0), h = (float)(whole->v2 - whole->v0);
	struct TextureLayout l = *whole;
	l.u0 = (u8)(whole->u0 + (s32)(Slop_Clamp(f->uv[0][0], 0.0f, 1.0f) * w + 0.5f));
	l.v0 = (u8)(whole->v0 + (s32)(Slop_Clamp(f->uv[0][1], 0.0f, 1.0f) * h + 0.5f));
	l.u1 = (u8)(whole->u0 + (s32)(Slop_Clamp(f->uv[1][0], 0.0f, 1.0f) * w + 0.5f));
	l.v1 = (u8)(whole->v0 + (s32)(Slop_Clamp(f->uv[1][1], 0.0f, 1.0f) * h + 0.5f));
	l.u2 = (u8)(whole->u0 + (s32)(Slop_Clamp(f->uv[2][0], 0.0f, 1.0f) * w + 0.5f));
	l.v2 = (u8)(whole->v0 + (s32)(Slop_Clamp(f->uv[2][1], 0.0f, 1.0f) * h + 0.5f));
	l.u3 = l.u2;
	l.v3 = l.v2;
	// Solid, but for shadows, which take away from what they lie on.
	l.tpage = (u16)((l.tpage & ~0x60) | ((f->texture == SLOP_TEX_SHADE) ? 0x40 : 0x60));
	for (s32 k = 0; k < *count; k++)
	{
		if (memcmp(&cuts[k], &l, sizeof(l)) == 0)
		{
			return k;
		}
	}
	if (*count >= room)
	{
		return Slop_NearestCut(cuts, *count, &l);
	}
	cuts[*count] = l;
	table[*count] = &cuts[*count];
	return (*count)++;
}

internal b32 Slop_WriteHeader(struct ModelHeader *mh, const char *name, struct SlopDraft *d, struct SlopRgb light)
{
	const struct SlopSculpt *s = d->s;
	const struct SlopV3 *pos = d->pos;
	const s32 frames = d->frames;
	if (s == NULL)
	{
		return false;
	}
	const s32 facets = s->count;
	struct SlopRgb *want = malloc((size_t)facets * 3 * sizeof(*want));
	u8 *use = calloc((size_t)facets * 3, 1);
	if ((want == NULL) || (use == NULL))
	{
		free(want);
		free(use);
		return false;
	}
	struct SlopV3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
	for (s32 f = 0; f < frames; f++)
	{
		for (s32 i = 0; i < facets * 3; i++)
		{
			lo = Slop_Min3(lo, pos[f * SLOP_MAX_FACETS * 3 + i]);
			hi = Slop_Max3(hi, pos[f * SLOP_MAX_FACETS * 3 + i]);
		}
	}

	struct SlopRgb palette[SLOP_MODEL_COLORS];
	for (s32 i = 0; i < facets * 3; i++)
	{
		const struct SlopFacet *f = &s->facet[facets - 1 - i / 3];
		// Half bright leaves a picture as it is; bare colours use the whole range.
		const float whole = (f->texture == SLOP_FLAT) ? 1.7f : 1.0f;
		const struct SlopRgb c = f->c[i % 3];
		want[i] = Slop_Rgb(Slop_Clamp(c.r * light.r * whole, 0.02f, 1.99f), Slop_Clamp(c.g * light.g * whole, 0.02f, 1.99f),
		                   Slop_Clamp(c.b * light.b * whole, 0.02f, 1.99f));
	}
	const s32 colorCount = Slop_ModelPalette(want, facets * 3, palette, use);
	u32 *colors = SlopCup_Alloc((SLOP_MODEL_COLORS + 1) * sizeof(u32));
	for (s32 k = 0; k < colorCount; k++)
	{
		colors[k] = (u32)(palette[k].r * 128.0f) | ((u32)(palette[k].g * 128.0f) << 8) | ((u32)(palette[k].b * 128.0f) << 16);
	}

	u32 *commands = SlopCup_Alloc((u32)(facets * 3 + 2) * sizeof(u32));
	struct TextureLayout *cuts = SlopCup_Alloc(SLOP_MODEL_FACES * sizeof(*cuts));
	struct TextureLayout **table = SlopCup_Alloc(SLOP_MODEL_FACES * sizeof(*table));
	s32 cutCount = 0;
	// A facet's lift goes in three steps.
	float liftStep = 1.0f;
	for (s32 i = 0; i < facets; i++)
	{
		liftStep = SLOP_MAX(liftStep, ceilf(s->facet[i].lift / 3.0f));
	}
	commands[0] = (u32)colorCount;
	// There may not be room for every cut. Shadows go first, then what has sharp
	// lines, up to a point; skin and metal can do with cuts that nearly fit.
	for (s32 pass = 0; pass < 3; pass++)
	{
		for (s32 i = 0; i < facets; i++)
		{
			const struct SlopFacet *f = &s->facet[facets - 1 - i];
			const b32 sharp =
			    (f->texture == SLOP_TEX_TOOTH) || (f->texture == SLOP_TEX_EYE) || (f->texture == SLOP_TEX_TEETH) || (f->texture == SLOP_TEX_OLGA_EYE);
			if (((f->texture == SLOP_TEX_SHADE) ? 0 : (sharp ? 1 : 2)) != pass)
			{
				continue;
			}
			const u32 tex =
			    (f->texture != SLOP_FLAT) ? (u32)Slop_ModelCut(cuts, table, &cutCount, (pass == 1) ? SLOP_MODEL_FACES * 4 / 5 : SLOP_MODEL_FACES, f) + 1u : 0u;
			const u32 lift = (f->lift > 0.0f) ? (u32)SLOP_MAX((s32)(f->lift / liftStep + 0.5f), 1) : 0u;
			for (s32 k = 0; k < 3; k++)
			{
				// Each triangle by itself; only its front is drawn.
				commands[1 + i * 3 + k] =
				    ((0x10u | ((k == 0) ? 0x80u : 0u) | ((k == 0) ? lift : 0u)) << 24) | ((u32)(1 + k) << 16) | ((u32)use[i * 3 + k] << 9) | tex;
			}
		}
	}
	commands[1 + facets * 3] = 0xffffffffu;

	const struct SlopV3 size = Slop_Sub(hi, lo);
	const float step[3] = {SLOP_MAX(size.x, 8.0f) / 254.0f, SLOP_MAX(size.y, 8.0f) / 254.0f, SLOP_MAX(size.z, 8.0f) / 254.0f};
	const u32 frameBytes = (u32)((sizeof(struct ModelFrame) + (size_t)facets * 9 + 3) & ~(size_t)3);
	struct ModelAnim *anim = SlopCup_Alloc((u32)sizeof(*anim) + frameBytes * (u32)frames);
	struct ModelAnim **anims = SlopCup_Alloc(sizeof(*anims));
	for (s32 f = 0; f < frames; f++)
	{
		struct ModelFrame *frame = (struct ModelFrame *)(void *)((u8 *)(anim + 1) + frameBytes * (u32)f);
		u8 *v = (u8 *)(frame + 1);
		frame->pos.x = Slop_ToS16(lo.x / step[0]);
		frame->pos.y = Slop_ToS16(lo.y / step[1]);
		frame->pos.z = Slop_ToS16(lo.z / step[2]);
		frame->vertexOffset = (int)sizeof(*frame);
		for (s32 i = 0; i < facets * 3; i++, v += 3)
		{
			const struct SlopV3 p = pos[f * SLOP_MAX_FACETS * 3 + i];
			v[0] = (u8)Slop_Clamp(floorf(p.x / step[0] + 0.5f) - (float)frame->pos.x, 0.0f, 255.0f);
			v[1] = (u8)Slop_Clamp(floorf(p.z / step[2] + 0.5f) - (float)frame->pos.z, 0.0f, 255.0f);
			v[2] = (u8)Slop_Clamp(floorf(p.y / step[1] + 0.5f) - (float)frame->pos.y, 0.0f, 255.0f);
		}
	}
	strncpy(anim->name, name, sizeof(anim->name) - 1);
	anim->numFrames = (u16)frames;
	anim->frameSize = (s16)frameBytes;
	anim->ptrDeltaArray = NULL;
	anims[0] = anim;
	strncpy(mh->name, name, sizeof(mh->name) - 1);
	mh->maxDistanceLOD = 0x7fff;
	mh->unk1 = (int)liftStep; // see SlopCup_ModelLift
	mh->scale.x = Slop_ToS16(step[0] * 4096.0f);
	mh->scale.y = Slop_ToS16(step[1] * 4096.0f);
	mh->scale.z = Slop_ToS16(step[2] * 4096.0f);
	mh->ptrCommandList = (u32)commands;
	mh->ptrFrameData = (struct ModelFrame *)(void *)(anim + 1);
	mh->ptrTexLayout = table;
	mh->ptrColors = colors;
	mh->numAnimations = (frames > 1) ? 1 : 0;
	mh->ptrAnimations = (frames > 1) ? anims : NULL;
	free(use);
	free(want);
	return true;
}

// The drafts go from what is seen close by to what is a few pixels tall. All but the first
// may be missing.
internal struct Model *Slop_WriteModel(const char *name, struct SlopDraft *draft, struct SlopRgb light)
{
	struct Model *model = NULL;
	if (draft[0].s != NULL)
	{
		struct ModelHeader *mh = SlopCup_Alloc(SLOP_VIEWS * sizeof(*mh) + SLOP_VIEWS);
		u8 *view = (u8 *)(mh + SLOP_VIEWS); // which each is, for Slop_SetModelReach
		s32 count = 0, facets = SLOP_MAX_FACETS + 1;
		for (s32 i = 0; i < SLOP_VIEWS; i++)
		{
			if ((draft[i].s != NULL) && (draft[i].s->count < facets) && Slop_WriteHeader(&mh[count], name, &draft[i], light))
			{
				facets = draft[i].s->count;
				view[count++] = (u8)i;
			}
		}
		if (count > 0)
		{
			model = SlopCup_Alloc(sizeof(*model));
			strncpy(model->name, name, sizeof(model->name) - 1);
			model->id = 0;
			model->numHeaders = (s16)count;
			model->headers = mh;
		}
	}
	for (s32 i = 0; i < SLOP_VIEWS; i++)
	{
		free(draft[i].pos);
		free(draft[i].s);
	}
	return model;
}

// Small on the screen means: this many times its own size away. A quarter of a
// screen shows less than a whole one.
internal void Slop_SetModelReach(struct Model *model, s32 players)
{
	// At the second it is a seventh of a quarter's width, at the third a 16th, at the last a 50th.
	local_persist const float s_from[SLOP_VIEWS] = {0.0f, 7.0f, 16.0f, 50.0f};
	for (s32 i = 1; (model != NULL) && (i < model->numHeaders); i++)
	{
		const struct ModelHeader *mh = model->headers;
		// The scale is that of a 254th of its size.
		const float wide = (float)SLOP_MAX(mh->scale.x, SLOP_MAX(mh->scale.y, mh->scale.z)) / 4096.0f * 127.0f;
		const float from = s_from[((const u8 *)(mh + SLOP_VIEWS))[i]] * ((players > 2) ? 1.0f : ((players == 2) ? (10.0f / 7.0f) : 2.0f));
		model->headers[i - 1].maxDistanceLOD = (s16)Slop_Clamp(wide * from, 1.0f, 32000.0f + (float)i);
	}
}

#endif
