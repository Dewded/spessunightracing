#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: the tools for scenery. Everything is a few big faces: sheets, boards,
// boxes and tubes, and what is made of them on every track.

#if defined(CTR_NATIVE)

struct SlopMaterial
{
	enum SlopTexture texture;
	s32 nu, nv;
	struct SlopRgb tint;
	u16 quadFlags;
	u16 flags;
	s8 sort;
};

internal struct SlopMaterial Slop_Material(enum SlopTexture texture, s32 nu, s32 nv, float shade)
{
	const struct SlopMaterial m = {texture, nu, nv, {shade, shade, shade}, 0, 0, 0};
	return m;
}

// What gives way when a kart comes: plants, cloth, liquids, and boards with something on them.
internal b32 Slop_IsSoft(enum SlopTexture texture)
{
	local_persist const struct
	{
		s16 first, last;
	} soft[] = {
	    {SLOP_TEX_FLUFF, SLOP_TEX_FLUFF},
	    {SLOP_TEX_BANNER, SLOP_TEX_BANNER},
	    {SLOP_TEX_SLOP, SLOP_TEX_SHADE},
	    {SLOP_TEX_FOOTPRINT, SLOP_TEX_FOOTPRINT},
	    {SLOP_TEX_GRASS_LIP, SLOP_TEX_PEEK},
	    {SLOP_TEX_FEATHER, SLOP_TEX_FEATHER},
	    {SLOP_TEX_LEAF, SLOP_TEX_SHORE_0 + 15},
	    {SLOP_TEX_MOLTEN, SLOP_TEX_SPILL},
	    {SLOP_TEX_CURTAIN, SLOP_TEX_CURTAIN},
	    {SLOP_TEX_SIGN_WORKS, SLOP_TEX_LINE_0 + 15},
	    {SLOP_TEX_STRING, SLOP_TEX_STRING_LIVE},
	    {SLOP_TEX_INLAY, SLOP_TEX_WATER},
	    {SLOP_TEX_BLUE_PAD_0, SLOP_TEX_BLUE_PAD_1},
	    {SLOP_TEX_NEON, SLOP_TEX_SPRAY_0 + 7},
	    {SLOP_TEX_KELP, SLOP_TEX_SIGN_VALVE},
	};
	for (s32 i = 0; i < (s32)len(soft); i++)
	{
		if (((s32)texture >= soft[i].first) && ((s32)texture <= soft[i].last))
		{
			return true;
		}
	}
	return false;
}

// A sheet of quadblocks over a grid of points (odd counts both ways), seen
// with the first point at the top left.
internal void Slop_Sheet(const struct SlopV3 *points, s32 columns, s32 rows, const struct SlopMaterial *m, s32 segment)
{
	u16 index[25 * 25];
	const u16 flags = m->flags | (Slop_IsSoft(m->texture) ? 0 : SLOP_BLOCK_HARD);
	for (s32 i = 0; i < columns * rows; i++)
	{
		index[i] = (u16)SlopCup_AddVertex(points[i], m->tint);
	}
	for (s32 y = 0; y + 2 < rows; y += 2)
	{
		for (s32 x = 0; x + 2 < columns; x += 2)
		{
			const u16 *a = &index[y * columns + x], *b = a + columns, *c = b + columns;
			const u16 v[9] = {a[0], a[2], c[0], c[2], a[1], b[0], b[1], b[2], c[1]};
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				// In a mirror the columns run the other way as well.
				const s32 across = (m->nu < 0) ? (-m->nu - 1 - (x + (f & 1)) % -m->nu) : ((x + (f & 1)) % m->nu);
				tex[f] = SlopCup_Texture(m->texture, m->nu, m->nv, across, (y + (f >> 1)) % m->nv);
			}
			SlopCup_AddBlock(v, tex, m->quadFlags, TERRAIN_NONE, segment, flags)->sort = m->sort;
		}
	}
}

// A board between four corners, seen from the front.
internal void Slop_Board(struct SlopV3 tl, struct SlopV3 tr, struct SlopV3 bl, struct SlopV3 br, const struct SlopMaterial *m, s32 segment)
{
	struct SlopV3 p[9];
	for (s32 y = 0; y < 3; y++)
	{
		for (s32 x = 0; x < 3; x++)
		{
			p[y * 3 + x] = Slop_LerpV3(Slop_LerpV3(tl, tr, (float)x * 0.5f), Slop_LerpV3(bl, br, (float)x * 0.5f), (float)y * 0.5f);
		}
	}
	Slop_Sheet(p, 3, 3, m, segment);
}

// A box: half sizes along right, up and forward.
internal void Slop_Box(struct SlopV3 c, struct SlopV3 right, struct SlopV3 up, struct SlopV3 forward, float w, float h, float d, const struct SlopMaterial *m,
                       s32 segment, b32 bottom)
{
	const struct SlopV3 r = Slop_Mul(right, w), u = Slop_Mul(up, h), f = Slop_Mul(forward, d);
	struct SlopV3 k[8];
	for (s32 i = 0; i < 8; i++)
	{
		k[i] = Slop_Add(Slop_Add(c, Slop_Mul(r, (i & 1) ? 1.0f : -1.0f)), Slop_Add(Slop_Mul(u, (i & 2) ? 1.0f : -1.0f), Slop_Mul(f, (i & 4) ? 1.0f : -1.0f)));
	}
	Slop_Board(k[2], k[3], k[0], k[1], m, segment); // near side, facing back down the road
	Slop_Board(k[7], k[6], k[5], k[4], m, segment); // far side
	Slop_Board(k[6], k[2], k[4], k[0], m, segment); // left
	Slop_Board(k[3], k[7], k[1], k[5], m, segment); // right
	Slop_Board(k[6], k[7], k[2], k[3], m, segment); // top
	if (bottom)
	{
		Slop_Board(k[0], k[1], k[4], k[5], m, segment);
	}
}

#define SLOP_TUBE_SIDES 6
#define SLOP_TUBE_RINGS 13

// A tube along a line of points, thick as told. Six sided: this is the PS1.
internal void Slop_Tube(const struct SlopV3 *line, const float *radius, s32 rings, float flatten, const struct SlopMaterial *m, s32 segment)
{
	struct SlopV3 p[SLOP_TUBE_RINGS * (SLOP_TUBE_SIDES + 1)];
	struct SlopV3 side = {0.0f, 0.0f, 0.0f};
	for (s32 r = 0; r < rings; r++)
	{
		const struct SlopV3 along = Slop_Unit(Slop_Sub(line[SLOP_MIN(r + 1, rings - 1)], line[SLOP_MAX(r - 1, 0)]));
		if (r == 0)
		{
			const struct SlopV3 pick = (fabsf(along.y) > 0.8f) ? Slop_V3(1.0f, 0.0f, 0.0f) : Slop_V3(0.0f, 1.0f, 0.0f);
			side = Slop_Unit(Slop_Cross(pick, along));
		}
		side = Slop_Unit(Slop_Sub(side, Slop_Mul(along, Slop_Dot(side, along))));
		const struct SlopV3 other = Slop_Cross(along, side);
		for (s32 k = 0; k <= SLOP_TUBE_SIDES; k++)
		{
			const float a = (float)k / SLOP_TUBE_SIDES * 6.2831853f;
			// Rings run from the far end (top of the picture) back to the start.
			p[(rings - 1 - r) * (SLOP_TUBE_SIDES + 1) + k] =
			    Slop_Add(line[r], Slop_Add(Slop_Mul(side, cosf(a) * radius[r]), Slop_Mul(other, sinf(a) * radius[r] * flatten)));
		}
	}
	Slop_Sheet(p, SLOP_TUBE_SIDES + 1, rings, m, segment);
}

// Points and thicknesses along a bend from a to c through b.
internal void Slop_Bend(struct SlopV3 a, struct SlopV3 b, struct SlopV3 c, float from, float middle, float to, s32 rings, struct SlopV3 *line, float *radius)
{
	for (s32 i = 0; i < rings; i++)
	{
		const float t = (float)i / (float)(rings - 1);
		line[i] = Slop_LerpV3(Slop_LerpV3(a, b, t), Slop_LerpV3(b, c, t), t);
		radius[i] = (t < 0.5f) ? Slop_Lerp(from, middle, t * 2.0f) : Slop_Lerp(middle, to, t * 2.0f - 1.0f);
	}
}

internal struct SlopV3 Slop_Flatten(struct SlopV3 v)
{
	return Slop_Unit(Slop_V3(v.x, 0.0f, v.z));
}

internal struct SlopV3 Slop_At(const struct SlopSpot *s, float right, float up, float forward)
{
	struct SlopV3 p = Slop_Add(s->pos, Slop_Add(Slop_Mul(s->right, right), Slop_Mul(s->forward, forward)));
	p.y += up;
	return p;
}

// A sign standing at the roadside: the post right of the middle of the road by
// post, the board's middle by board, so that it stays clear of the walls.
internal void Slop_SignPost(const struct SlopSpot *s, float post, float board, float height, float width, float turn, enum SlopTexture sign)
{
	const struct SlopMaterial wood = Slop_Material(SLOP_TEX_PLANK, 4, 4, 0.9f);
	struct SlopMaterial face = Slop_Material(sign, 2, 2, 1.08f);
	const struct SlopMaterial back = Slop_Material(SLOP_TEX_PLANK, 4, 4, 0.7f);
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	face.sort = -8; // before its own post
	// turn: how far the board swings round to face the road.
	const struct SlopV3 r = Slop_Unit(Slop_Add(s->right, Slop_Mul(Slop_Flatten(s->forward), turn)));
	const struct SlopV3 f = Slop_Unit(Slop_V3(r.z, 0.0f, -r.x));
	const struct SlopV3 c = Slop_At(s, board, height, 0.0f);
	const struct SlopV3 w = Slop_Mul(r, width), h = Slop_Mul(up, width * 0.5f), out = Slop_Mul(f, -14.0f);
	// The post stands behind the board, wherever that has swung to.
	Slop_Box(Slop_At(s, post, height * 0.5f + 20.0f, (post - board) * turn + 34.0f), r, up, f, 16.0f, height * 0.5f + 100.0f, 14.0f, &wood, s->segment, false);
	Slop_Board(Slop_Add(Slop_Add(Slop_Sub(c, w), h), out), Slop_Add(Slop_Add(Slop_Add(c, w), h), out), Slop_Add(Slop_Sub(Slop_Sub(c, w), h), out),
	           Slop_Add(Slop_Sub(Slop_Add(c, w), h), out), &face, s->segment);
	Slop_Board(Slop_Add(Slop_Add(c, w), h), Slop_Add(Slop_Sub(c, w), h), Slop_Sub(Slop_Add(c, w), h), Slop_Sub(Slop_Sub(c, w), h), &back, s->segment);
}

// A board hung across the road from two posts, or from the ceiling.
internal void Slop_SignOver(const struct SlopSpot *s, float middle, float height, float width, float tilt, enum SlopTexture sign, b32 posts)
{
	const struct SlopMaterial wood = Slop_Material(SLOP_TEX_PLANK, 4, 4, 0.9f);
	const struct SlopMaterial face = Slop_Material(sign, 2, 2, 1.10f);
	const struct SlopMaterial back = Slop_Material(SLOP_TEX_PLANK, 4, 4, 0.7f);
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopV3 f = Slop_Flatten(s->forward);
	const float h = width * 0.5f;
	if (posts)
	{
		for (s32 side = -1; side <= 1; side += 2)
		{
			Slop_Box(Slop_At(s, (float)side * (s->half + 22.0f), (height + h) * 0.5f - 60.0f, 20.0f), s->right, up, f, 24.0f, (height + h) * 0.5f + 110.0f,
			         24.0f, &wood, s->segment, false);
		}
		Slop_Box(Slop_At(s, 0.0f, height + h + 24.0f, 20.0f), s->right, up, f, s->half + 90.0f, 22.0f, 22.0f, &wood, s->segment, true);
	}
	else
	{
		for (s32 side = -1; side <= 1; side += 2)
		{
			Slop_Box(Slop_At(s, middle + (float)side * width * 0.7f, height + h + 170.0f, 6.0f), s->right, up, f, 7.0f, 180.0f, 7.0f, &wood, s->segment, false);
		}
	}
	const struct SlopV3 tl = Slop_At(s, middle - width, height + h + tilt, 0.0f), tr = Slop_At(s, middle + width, height + h - tilt, 0.0f);
	const struct SlopV3 bl = Slop_At(s, middle - width, height - h + tilt, 0.0f), br = Slop_At(s, middle + width, height - h - tilt, 0.0f);
	Slop_Board(tl, tr, bl, br, &face, s->segment);
	const struct SlopV3 off = Slop_Mul(f, 10.0f);
	Slop_Board(Slop_Add(tr, off), Slop_Add(tl, off), Slop_Add(br, off), Slop_Add(bl, off), &back, s->segment);
}

internal void Slop_Chimney(struct SlopV3 foot, float height, float radius, s32 segment)
{
	struct SlopMaterial brick = Slop_Material(SLOP_TEX_BRICK_A, 4, 2, 0.95f);
	struct SlopMaterial band = Slop_Material(SLOP_TEX_KERB, 2, 2, 1.0f);
	struct SlopV3 line[5];
	float r[5];
	brick.flags = band.flags = SLOP_BLOCK_LANDMARK;
	Slop_Bend(foot, Slop_Add(foot, Slop_V3(0.0f, height * 0.5f, 0.0f)), Slop_Add(foot, Slop_V3(0.0f, height, 0.0f)), radius, radius * 0.82f, radius * 0.70f, 5,
	          line, r);
	Slop_Tube(line, r, 5, 1.0f, &brick, segment);
	Slop_Bend(line[4], Slop_Add(line[4], Slop_V3(0.0f, 60.0f, 0.0f)), Slop_Add(line[4], Slop_V3(0.0f, 120.0f, 0.0f)), radius * 0.86f, radius * 0.90f,
	          radius * 0.86f, 3, line, r);
	Slop_Tube(line, r, 3, 1.0f, &band, segment);
}

internal void Slop_CrateStack(const struct SlopSpot *s, float right, float forward, s32 seed)
{
	struct SlopMaterial crate = Slop_Material(SLOP_TEX_CRATE, 2, 2, 1.0f);
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	crate.quadFlags = QUADBLOCK_FLAG_COLLISION_SURFACE;
	for (s32 i = 0; i < 3; i++)
	{
		const float size = 74.0f;
		const float turn = (Slop_Hash(seed, i, 21) - 0.5f) * 0.6f;
		const struct SlopV3 r = Slop_Unit(Slop_Add(s->right, Slop_Mul(s->forward, turn)));
		const struct SlopV3 f = Slop_V3(r.z, 0.0f, -r.x);
		const float x = (i == 2) ? 74.0f : (float)i * 156.0f;
		Slop_Box(Slop_At(s, right, ((i == 2) ? 3.0f : 1.0f) * size, forward + x), r, up, f, size, size, size, &crate, s->segment, false);
	}
}

struct SlopV3 SlopCup_Drape(float node, float side, float across, float along, float lift)
{
	float row;
	const struct SlopRibbon *r = SlopCup_RoadOf(node, &row);
	const float perRow = SLOP_MAX(r->row[SLOP_MIN((s32)row + 1, r->rows - 1)].along - r->row[(s32)row].along, 50.0f);
	const float at = Slop_Clamp(row + along / perRow, 0.0f, (float)(r->rows - 1) - 0.01f);
	const float wide = Slop_Clamp(side + across / SlopCup_SpotAt(node, side).half, -1.0f, 1.0f);
	struct SlopV3 p = Slop_LerpV3(SlopCup_RoadPoint(r, (s32)at, wide), SlopCup_RoadPoint(r, (s32)at + 1, wide), at - floorf(at));
	p.y += lift;
	return p;
}

// Where a quadblock keeps its nine corners, on a 3x3 grid from the far left.
global_variable const u8 s_slopCorner[9] = {0, 2, 6, 8, 1, 3, 4, 5, 7};

// The middle of the piece of road a place is on. What is painted on the road keeps
// to one piece, so that the two never disagree about which is nearer.
internal float Slop_PieceMiddle(float node)
{
	float row;
	const struct SlopRibbon *r = SlopCup_RoadOf(node, &row);
	return SLOP_ON_SIDE_ROAD(r - SlopCup_Track()->ribbon, r->row[SLOP_MIN((s32)(row * 0.5f) * 2 + 1, r->rows - 2)].t);
}

// The road goes behind what lies on it. (Pulling that forward instead would put it before the karts.)
internal void Slop_SortFlat(void)
{
	struct SlopTrack *t = SlopCup_Track();
	for (s32 i = 0; i < t->blockCount; i++)
	{
		const struct SlopBlock *flat = &t->block[i];
		if (((flat->flags & SLOP_BLOCK_FLAT) == 0) || ((flat->flags & SLOP_BLOCK_HIDDEN) != 0))
		{
			continue;
		}
		struct SlopV3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
		for (s32 c = 0; c < 4; c++)
		{
			lo = Slop_Min3(lo, t->pos[flat->v[c]]);
			hi = Slop_Max3(hi, t->pos[flat->v[c]]);
		}
		for (s32 k = 0; k < t->blockCount; k++)
		{
			struct SlopBlock *road = &t->block[k];
			if (((road->quadFlags & QUADBLOCK_FLAG_GROUND) == 0) || (road->ribbon != flat->ribbon) || (abs(road->segment - flat->segment) > 1) ||
			    (road->sort >= SLOP_UNDER_FLAT))
			{
				continue;
			}
			struct SlopV3 from = {1e9f, 1e9f, 1e9f}, to = {-1e9f, -1e9f, -1e9f};
			for (s32 c = 0; c < 4; c++)
			{
				from = Slop_Min3(from, t->pos[road->v[c]]);
				to = Slop_Max3(to, t->pos[road->v[c]]);
			}
			if ((from.x < hi.x) && (to.x > lo.x) && (from.z < hi.z) && (to.z > lo.z))
			{
				road->sort = SLOP_UNDER_FLAT;
			}
		}
	}

	// A pad right before a jump: the ground below the edge goes back as far as the ramp did, or it would
	// be drawn over the end of the ramp.
	const struct SlopRibbon *r = &t->ribbon[0];
	b32 below[SLOP_MAX_ROWS / 2 + 4] = {0};
	for (s32 i = 0; i < t->blockCount; i++)
	{
		const struct SlopBlock *road = &t->block[i];
		const s32 edge = road->segment * 2 + 3;
		if ((road->ribbon == 0) && ((road->quadFlags & QUADBLOCK_FLAG_GROUND) != 0) && (road->sort == SLOP_UNDER_FLAT) && (edge + 2 < r->rows) &&
		    r->row[edge].upright)
		{
			below[road->segment + 2] = true;
		}
	}
	for (s32 i = 0; i < t->blockCount; i++)
	{
		struct SlopBlock *b = &t->block[i];
		if ((b->ribbon == 0) && below[b->segment] && ((b->flags & (SLOP_BLOCK_FLAT | SLOP_BLOCK_HIDDEN | SLOP_BLOCK_LANDMARK)) == 0) && (b->sort >= 0) &&
		    (b->sort < SLOP_UNDER_FLAT))
		{
			b->sort = SLOP_UNDER_FLAT;
		}
	}
}

// Something painted on the road: it bends with the road under it.
internal struct SlopBlock *Slop_Decal(float node, float side, float halfWidth, float halfLength, float lift, void *const *tex, u16 quadFlags, u8 terrain,
                                      u16 flags)
{
	u16 v[9];
	node = Slop_PieceMiddle(node);
	for (s32 i = 0; i < 9; i++)
	{
		const float x = (float)(s_slopCorner[i] % 3 - 1), y = (float)(1 - s_slopCorner[i] / 3);
		v[i] = (u16)SlopCup_AddVertex(SlopCup_Drape(node, side, x * halfWidth, y * halfLength, lift), Slop_Rgb(1.0f, 1.0f, 1.0f));
	}
	const struct SlopSpot spot = SlopCup_SpotAt(node, side);
	struct SlopBlock *b = SlopCup_AddBlock(v, tex, quadFlags, terrain, spot.segment, flags);
	b->ribbon = spot.ribbon;
	b->flags |= SLOP_BLOCK_FLAT;
	return b;
}

struct SlopV3 SlopCup_PadPoint(const struct SlopPad *pad, s32 corner)
{
	const float x = (float)(s_slopCorner[corner] % 3 - 1), y = (float)(1 - s_slopCorner[corner] / 3);
	return SlopCup_PadSurface(pad, x * SLOP_PAD_HALF_WIDTH, y * SLOP_PAD_HALF_LENGTH, SLOP_PAD_LIFT);
}

struct SlopV3 SlopCup_PadSurface(const struct SlopPad *pad, float across, float along, float lift)
{
	if (!pad->stands)
	{
		return SlopCup_Drape(pad->node, pad->side, across, along, lift);
	}
	return Slop_Add(Slop_Add(pad->at, Slop_V3(0.0f, lift, 0.0f)), Slop_Add(Slop_Mul(pad->right, across), Slop_Mul(pad->along, along)));
}

// One layer of a pad, on the road or on whatever it stands on.
internal void Slop_PadLayer(const struct SlopPad *pad, float halfWidth, float lift, void *const *tex, u16 quadFlags, u8 terrain, u16 flags)
{
	u16 v[9];
	for (s32 i = 0; i < 9; i++)
	{
		const float x = (float)(s_slopCorner[i] % 3 - 1), y = (float)(1 - s_slopCorner[i] / 3);
		v[i] = (u16)SlopCup_AddVertex(SlopCup_PadSurface(pad, x * halfWidth, y * SLOP_PAD_HALF_LENGTH, lift), Slop_Rgb(1.0f, 1.0f, 1.0f));
	}
	const struct SlopSpot spot = SlopCup_SpotAt(pad->node, pad->side);
	struct SlopBlock *b = SlopCup_AddBlock(v, tex, quadFlags, terrain, spot.segment, flags);
	b->ribbon = spot.ribbon;
	b->flags |= SLOP_BLOCK_FLAT;
}

// Boost pad: hot chevrons, and the trigger above them. (Karts only ever look at ground and at
// what they can bump into, triggers included.)
internal void Slop_LayPad(struct SlopPad pad)
{
	struct SlopTrack *t = SlopCup_Track();
	void *tex[4];
	if (t->padCount >= SLOP_MAX_PADS)
	{
		return;
	}
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_AnimatedTexture(pad.blue ? SLOP_ANIM_BLUE_PAD : SLOP_ANIM_PAD, 2, 2, f & 1, f >> 1);
	}
	pad.firstBlock = t->blockCount;
	t->pad[t->padCount++] = pad;
	for (s32 k = 0; k < SLOP_PAD_PANES; k++)
	{
		Slop_PadLayer(&pad, SLOP_PAD_HALF_WIDTH, SLOP_PAD_LIFT, tex, 0, TERRAIN_NONE, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW);
	}
	// Wide enough to leave no gap to a second one next to it.
	Slop_PadLayer(&pad, SLOP_PAD_HALF_WIDTH + SLOP_PAD_APART, 11.0f, tex,
	              QUADBLOCK_FLAG_SKIP_WATER_LIST | QUADBLOCK_FLAG_TRIGGER | QUADBLOCK_FLAG_COLLISION_SURFACE, pad.blue ? 2 : 1,
	              SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW);
	SlopCup_AddLamp(Slop_Add(SlopCup_PadSurface(&pad, 0.0f, 0.0f, 0.0f), Slop_V3(0.0f, 60.0f, 0.0f)),
	                pad.blue ? Slop_Rgb(0.30f, 0.80f, 1.50f) : Slop_Rgb(1.0f, 0.45f, 0.14f), 520.0f);
}

// kind: 1, or 2 for a super turbo pad, which is blue like the fire it gives.
internal void Slop_BoostPad(float node, float side, u8 kind)
{
	struct SlopPad pad;
	memset(&pad, 0, sizeof(pad));
	pad.node = Slop_PieceMiddle(node);
	pad.side = side;
	pad.blue = kind == 2;
	Slop_LayPad(pad);
}

// Two next to each other, before a hole.
internal void Slop_BoostPads(float node, u8 kind)
{
	const float apart = (SLOP_PAD_HALF_WIDTH + SLOP_PAD_APART) / SlopCup_SpotAt(node, 0.0f).half;
	Slop_BoostPad(node, -apart, kind);
	Slop_BoostPad(node, apart, kind);
}

internal void Slop_Beam(const struct SlopSpot *s, float height, const struct SlopMaterial *m)
{
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	Slop_Box(Slop_At(s, 0.0f, height, 0.0f), s->right, up, Slop_Flatten(s->forward), s->half + 110.0f, 44.0f, 34.0f, m, s->segment, true);
}

// Fallback for the disc's own banner over the start line.
internal void Slop_StartBanner(void)
{
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopSpot s = SlopCup_SpotAt(SLOP_BANNER_NODE, 0.0f);
	struct SlopMaterial cloth = Slop_Material(SLOP_TEX_BANNER, 8, 2, 1.1f);
	struct SlopV3 p[9 * 3];
	cloth.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	for (s32 j = 0; j < 3; j++)
	{
		for (s32 i = 0; i < 9; i++)
		{
			const float f = (float)i / 8.0f;
			p[j * 9 + i] = Slop_At(&s, (f * 2.0f - 1.0f) * (s.half + 24.0f), 760.0f - 70.0f * sinf(f * 3.1416f) - (float)j * (150.0f + 16.0f * sinf(f * 15.0f)),
			                       22.0f * sinf(f * 12.0f));
		}
	}
	t->bannerVertex = t->vertCount;
	Slop_Sheet(p, 9, 3, &cloth, s.segment);
	t->bannerVertices = t->vertCount - t->bannerVertex;
}

#endif
