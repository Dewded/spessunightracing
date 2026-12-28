#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 1: scenery. Everything is a few big faces: signs, beams,
// crates, chimneys, trees, the lake of slop, and Derek. Mostly Derek.

#if defined(CTR_NATIVE)

struct SlopMaterial
{
	enum SlopTexture texture;
	s32 nu, nv;
	struct SlopRgb tint;
	u16 quadFlags;
	u8 flags;
	s8 sort;
};

internal struct SlopMaterial Slop_Material(enum SlopTexture texture, s32 nu, s32 nv, float shade)
{
	const struct SlopMaterial m = {texture, nu, nv, {shade, shade, shade}, 0, 0, 0};
	return m;
}

// A sheet of quadblocks over a grid of points (odd counts both ways), seen
// with the first point at the top left.
internal void Slop_Sheet(const struct SlopV3 *points, s32 columns, s32 rows, const struct SlopMaterial *m, s32 segment)
{
	u16 index[25 * 25];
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
			SlopCup_AddBlock(v, tex, m->quadFlags, TERRAIN_NONE, segment, m->flags)->sort = m->sort;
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

internal void Slop_Tree(struct SlopV3 foot, float height, float lean, s32 segment, s32 seed)
{
	const struct SlopMaterial bark = Slop_Material(SLOP_TEX_BARK, 2, 1, 1.0f);
	struct SlopMaterial leaf = Slop_Material(SLOP_TEX_LEAF, 2, 2, 1.1f);
	struct SlopV3 line[5];
	float radius[5];
	const float a = Slop_Hash(seed, 1, 9) * 6.283f;
	const struct SlopV3 top = Slop_Add(foot, Slop_V3(cosf(a) * lean, height, sinf(a) * lean));
	Slop_Bend(foot, Slop_Add(foot, Slop_V3(0.0f, height * 0.6f, 0.0f)), top, 46.0f, 32.0f, 26.0f, 5, line, radius);
	Slop_Tube(line, radius, 5, 1.0f, &bark, segment);
	leaf.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	for (s32 i = 0; i < 6; i++)
	{
		const float b = a + ((float)i + Slop_Hash(seed, i, 11) * 0.5f) / 6.0f * 6.283f;
		const struct SlopV3 out = {cosf(b), 0.0f, sinf(b)}, across = {-sinf(b), 0.0f, cosf(b)};
		const float reach = 300.0f + 90.0f * Slop_Hash(seed, i, 13);
		struct SlopV3 p[9];
		for (s32 y = 0; y < 3; y++)
		{
			for (s32 x = 0; x < 3; x++)
			{
				const float t = (float)x * 0.5f;
				p[y * 3 + x] = Slop_Add(top, Slop_Add(Slop_Mul(out, t * reach), Slop_Mul(across, ((float)y - 1.0f) * 88.0f)));
				p[y * 3 + x].y += 90.0f * t - 230.0f * t * t - ((y == 1) ? 0.0f : 26.0f);
			}
		}
		Slop_Sheet(p, 3, 3, &leaf, segment);
	}
}

// Whether something standing here would be in the way on a side road.
internal b32 Slop_OnSideRoad(struct SlopV3 p, float margin)
{
	const struct SlopTrack *t = SlopCup_Track();
	for (s32 i = 1; i < t->ribbonCount; i++)
	{
		const struct SlopRibbon *r = &t->ribbon[i];
		for (s32 k = 0; k < r->rows; k++)
		{
			const struct SlopV3 d = Slop_Sub(p, r->row[k].center);
			if (hypotf(d.x, d.z) < r->row[k].half + margin)
			{
				return true;
			}
		}
	}
	return false;
}

// A clump of blades from one place on the ground to another, folded a little so
// that it is never seen edge on.
internal void Slop_Tuft(struct SlopV3 left, struct SlopV3 right, float height, s32 ribbon, s32 segment, s32 seed)
{
	struct SlopTrack *t = SlopCup_Track();
	if (t->tuftCount >= SLOP_MAX_TUFTS)
	{
		return;
	}
	struct SlopTuft *tuft = &t->tuft[t->tuftCount++];
	struct SlopMaterial blades = Slop_Material(SLOP_TEX_BLADES, ((seed & 1) != 0) ? -2 : 2, 2, 1.0f);
	blades.flags = SLOP_BLOCK_DOUBLE_SIDED | SLOP_BLOCK_NO_SHADOW;
	const struct SlopV3 foot = Slop_LerpV3(left, right, 0.5f), across = Slop_Mul(Slop_Sub(right, left), 0.5f);
	const struct SlopV3 ahead = Slop_Unit(Slop_V3(-across.z, 0.0f, across.x));
	const float fold = 20.0f + 22.0f * Slop_Hash(seed, 1, 541), lean = (Slop_Hash(seed, 2, 541) - 0.5f) * 0.5f * height;
	struct SlopV3 p[9];
	for (s32 y = 0; y < 3; y++)
	{
		const float up = 1.0f - (float)y * 0.5f;
		for (s32 x = 0; x < 3; x++)
		{
			const float side = (float)(x - 1);
			p[y * 3 + x] = Slop_Add(foot, Slop_Add(Slop_Mul(across, side * (0.90f + 0.24f * up)), Slop_Mul(ahead, ((x == 1) ? fold : -fold) + lean * up * up)));
			p[y * 3 + x].y += height * up - 4.0f;
		}
	}
	tuft->foot = foot;
	tuft->height = height;
	tuft->firstVertex = (u16)t->vertCount;
	memcpy(tuft->rest, p, sizeof(tuft->rest));
	const s32 first = t->blockCount;
	Slop_Sheet(p, 3, 3, &blades, segment);
	for (s32 i = 0; i < 9; i++)
	{
		t->tint[tuft->firstVertex + i] = Slop_Scale(t->tint[tuft->firstVertex + i], (i < 3) ? 1.25f : ((i < 6) ? 0.95f : 0.82f));
	}
	for (s32 b = first; b < t->blockCount; b++)
	{
		t->block[b].ribbon = (u8)ribbon;
	}
}

// Grass as high as a kart all over a side road, higher along its sides.
internal void Slop_TallGrass(s32 ribbon)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[ribbon];
	const s32 blocks = t->blockCount;
	s32 seed = 0;
	for (float at = 1.7f; at < (float)r->rows - 2.4f; at += 0.86f)
	{
		const b32 odd = (seed & 1) != 0;
		for (s32 k = 0; k < 4; k++, seed++)
		{
			const float side = -0.76f + 0.46f * ((float)k + (odd ? 0.45f : 0.0f)) + 0.14f * (Slop_Hash(seed, 3, 547) - 0.5f);
			const float turn = (Slop_Hash(seed, 4, 547) - 0.5f) * 0.9f;
			struct SlopV3 end[2];
			for (s32 e = 0; e < 2; e++)
			{
				const float out = (e == 0) ? -132.0f : 132.0f;
				const float row = at + out * sinf(turn) / 205.0f, across = Slop_Clamp(side + out * cosf(turn) / r->row[(s32)at].half, -1.0f, 1.0f);
				end[e] = Slop_LerpV3(SlopCup_RoadPoint(r, (s32)row, across), SlopCup_RoadPoint(r, (s32)row + 1, across), row - (float)(s32)row);
			}
			const float height = ((fabsf(side) > 0.62f) ? 150.0f : 92.0f) + 34.0f * Slop_Hash(seed, 5, 547);
			Slop_Tuft(end[0], end[1], height, ribbon, (s32)at / 2, seed);
		}
		seed++;
	}
	// And here and there on the slopes beside it.
	for (s32 b = 0; b < blocks; b++)
	{
		const struct SlopBlock *block = &t->block[b];
		if ((block->ribbon == ribbon) && (block->terrain == TERRAIN_GRASS) && (Slop_Hash(b, 6, 547) < 0.62f))
		{
			const struct SlopV3 middle = t->pos[block->v[6]], way = Slop_Sub(t->pos[block->v[7]], t->pos[block->v[5]]);
			const struct SlopV3 half = Slop_Mul(way, SLOP_MIN(0.5f, 115.0f / SLOP_MAX(Slop_Length(way), 1.0f)));
			Slop_Tuft(Slop_Sub(middle, half), Slop_Add(middle, half), 100.0f + 50.0f * Slop_Hash(b, 8, 547), ribbon, block->segment, b);
		}
	}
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
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const float row = SlopCup_NodeToRow(node), perRow = SLOP_MAX(r->row[SLOP_MIN((s32)row + 1, r->rows - 1)].along - r->row[(s32)row].along, 50.0f);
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
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	return r->row[SLOP_MIN((s32)(SlopCup_NodeToRow(node) * 0.5f) * 2 + 1, r->rows - 2)].t;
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
			if (((road->quadFlags & QUADBLOCK_FLAG_GROUND) == 0) || (road->ribbon != 0) || (abs(road->segment - flat->segment) > 1) ||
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
}

// Something painted on the road: it bends with the road under it.
internal struct SlopBlock *Slop_Decal(float node, float side, float halfWidth, float halfLength, float lift, void *const *tex, u16 quadFlags, u8 terrain,
                                      u8 flags)
{
	u16 v[9];
	node = Slop_PieceMiddle(node);
	for (s32 i = 0; i < 9; i++)
	{
		const float x = (float)(s_slopCorner[i] % 3 - 1), y = (float)(1 - s_slopCorner[i] / 3);
		v[i] = (u16)SlopCup_AddVertex(SlopCup_Drape(node, side, x * halfWidth, y * halfLength, lift), Slop_Rgb(1.0f, 1.0f, 1.0f));
	}
	struct SlopBlock *b = SlopCup_AddBlock(v, tex, quadFlags, terrain, SlopCup_SpotAt(node, side).segment, flags);
	b->flags |= SLOP_BLOCK_FLAT;
	return b;
}

struct SlopV3 SlopCup_PadPoint(const struct SlopPad *pad, s32 corner)
{
	const float x = (float)(s_slopCorner[corner] % 3 - 1), y = (float)(1 - s_slopCorner[corner] / 3);
	return SlopCup_Drape(pad->node, pad->side, x * SLOP_PAD_HALF_WIDTH, y * SLOP_PAD_HALF_LENGTH, SLOP_PAD_LIFT);
}

// Boost pad: hot chevrons on the road, and the trigger above them. (Karts only
// ever look at ground and at what they can bump into, triggers included.)
internal void Slop_BoostPad(float node, float side, u8 kind)
{
	struct SlopTrack *t = SlopCup_Track();
	void *tex[4];
	if (t->padCount >= SLOP_MAX_PADS)
	{
		return;
	}
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_AnimatedTexture(SLOP_ANIM_PAD, 2, 2, f & 1, f >> 1);
	}
	node = Slop_PieceMiddle(node);
	t->pad[t->padCount].node = node;
	t->pad[t->padCount].side = side;
	t->pad[t->padCount++].firstBlock = t->blockCount;
	for (s32 k = 0; k < SLOP_PAD_PANES; k++)
	{
		Slop_Decal(node, side, SLOP_PAD_HALF_WIDTH, SLOP_PAD_HALF_LENGTH, SLOP_PAD_LIFT, tex, 0, TERRAIN_NONE, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW);
	}
	// Wide enough to leave no gap to a second one next to it.
	Slop_Decal(node, side, SLOP_PAD_HALF_WIDTH + SLOP_PAD_APART, SLOP_PAD_HALF_LENGTH, 11.0f, tex,
	           QUADBLOCK_FLAG_SKIP_WATER_LIST | QUADBLOCK_FLAG_TRIGGER | QUADBLOCK_FLAG_COLLISION_SURFACE, kind, SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW);
	SlopCup_AddLamp(Slop_Add(SlopCup_SpotAt(node, side).pos, Slop_V3(0.0f, 60.0f, 0.0f)), Slop_Rgb(1.0f, 0.45f, 0.14f), 520.0f);
}

// Two next to each other, before a hole.
internal void Slop_BoostPads(float node, u8 kind)
{
	const float apart = (SLOP_PAD_HALF_WIDTH + SLOP_PAD_APART) / SlopCup_SpotAt(node, 0.0f).half;
	Slop_BoostPad(node, -apart, kind);
	Slop_BoostPad(node, apart, kind);
}

// Derek was here.
internal void Slop_Footprint(float node, float side, float size)
{
	void *tex[4];
	for (s32 f = 0; f < 4; f++)
	{
		tex[f] = SlopCup_Texture(SLOP_TEX_FOOTPRINT, 2, 2, f & 1, f >> 1);
	}
	Slop_Decal(node, side, size, size, 3.0f, tex, 0, TERRAIN_NONE, SLOP_BLOCK_NO_SHADOW);
}

internal void Slop_Beam(const struct SlopSpot *s, float height, const struct SlopMaterial *m)
{
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	Slop_Box(Slop_At(s, 0.0f, height, 0.0f), s->right, up, Slop_Flatten(s->forward), s->half + 110.0f, 44.0f, 34.0f, m, s->segment, true);
}

// ------------------------------------------------------------------ Derek

struct SlopRing
{
	float t;
	s16 wide, tall, up;
};

// His skin, wrapped around the road that runs through him: head first.
global_variable const struct SlopRing s_slopDerek[] = {
    {17.05f, 860, 860, 400},   {17.13f, 1200, 1220, 500}, {17.32f, 1420, 1460, 580}, {17.58f, 1330, 1350, 530}, {17.88f, 1040, 1050, 430},
    {18.30f, 940, 950, 410},   {18.80f, 920, 930, 405},   {19.30f, 940, 960, 410},   {19.80f, 1000, 1040, 415}, {20.30f, 1150, 1230, 425},
    {20.75f, 1520, 1640, 500}, {21.20f, 2060, 2120, 660}, {21.65f, 2520, 2480, 820}, {22.15f, 2760, 2700, 920}, {22.60f, 2680, 2600, 900},
    {23.05f, 2300, 2250, 780}, {23.45f, 1780, 1780, 620}, {23.80f, 1260, 1300, 500}, {24.05f, 900, 900, 430},
};

internal struct SlopV3 Slop_DerekPoint(float t, float angle, float grow)
{
	s32 i = 0;
	while ((i + 2 < (s32)len(s_slopDerek)) && (s_slopDerek[i + 1].t < t))
	{
		i++;
	}
	const struct SlopRing *a = &s_slopDerek[i], *b = &s_slopDerek[i + 1];
	const float f = Slop_Smooth(Slop_Clamp((t - a->t) / (b->t - a->t), 0.0f, 1.0f));
	// The road's own line, not the bumps and holes in it.
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const float at = SlopCup_NodeToRow(SLOP_MIN(t, 24.045f));
	const struct SlopRow *p = &r->row[(s32)at], *q = &r->row[SLOP_MIN((s32)at + 1, r->rows - 1)];
	const struct SlopV3 right = Slop_Unit(Slop_LerpV3(p->right, q->right, at - floorf(at)));
	struct SlopV3 c = Slop_LerpV3(p->center, q->center, at - floorf(at));
	c.y += Slop_Lerp((float)a->up, (float)b->up, f) + sinf(angle) * Slop_Lerp((float)a->tall, (float)b->tall, f) * grow;
	return Slop_Add(c, Slop_Mul(right, cosf(angle) * Slop_Lerp((float)a->wide, (float)b->wide, f) * grow));
}

// Where one of his eyes sits, and which way it looks: at whoever comes up the ramp.
struct SlopV3 SlopCup_DerekEye(float side, struct SlopV3 *way)
{
	const struct SlopSpot s = SlopCup_SpotAt(17.10f, 0.0f);
	*way = Slop_Unit(Slop_Add(Slop_Mul(Slop_Flatten(s.forward), -1.0f), Slop_Mul(s.right, side * 0.42f)));
	return Slop_DerekPoint(17.20f, (side > 0.0f) ? 0.92f : (3.1415927f - 0.92f), 0.90f);
}

#define SLOP_DEREK_SIDES 12

internal void Slop_Derek(void)
{
	const s32 belly = SlopCup_SpotAt(22.3f, 0.0f).segment;
	struct SlopMaterial skin = Slop_Material(SLOP_TEX_FEATHER, 2, 2, 1.12f);
	struct SlopMaterial wing = Slop_Material(SLOP_TEX_FEATHER, 2, 2, 1.0f);
	struct SlopV3 p[25 * 25];
	skin.flags = wing.flags = SLOP_BLOCK_LANDMARK;
	wing.flags |= SLOP_BLOCK_DOUBLE_SIDED;

	for (s32 r = 0; r < (s32)len(s_slopDerek); r++)
	{
		for (s32 k = 0; k <= SLOP_DEREK_SIDES; k++)
		{
			p[r * (SLOP_DEREK_SIDES + 1) + k] = Slop_DerekPoint(s_slopDerek[r].t, (float)k / SLOP_DEREK_SIDES * 6.2831853f, 1.0f);
		}
	}
	Slop_Sheet(p, SLOP_DEREK_SIDES + 1, (s32)len(s_slopDerek), &skin, belly);

	for (s32 side = -1; side <= 1; side += 2)
	{
		// Folded wings, a little loose, their tips crossing over his back.
		enum
		{
			ALONG = 7,
			ROUND = 5
		};
		for (s32 i = 0; i < ALONG; i++)
		{
			const float f = (float)i / (ALONG - 1);
			const float t = Slop_Lerp(21.05f, 23.95f, f);
			const float middle = Slop_Lerp(0.62f, 0.86f, f), spread = 0.78f * sinf(Slop_Lerp(0.42f, 2.98f, f));
			for (s32 k = 0; k < ROUND; k++)
			{
				const float a = middle + ((float)k / (ROUND - 1) - 0.5f) * 2.0f * spread;
				const float grow = Slop_Lerp(1.05f, 1.12f, sinf(f * 3.1416f)) + 0.62f * f * f * f;
				p[i * ROUND + ((side > 0) ? k : (ROUND - 1 - k))] = Slop_DerekPoint(t, (side > 0) ? a : (3.1415927f - a), grow);
			}
		}
		Slop_Sheet(p, ROUND, ALONG, &wing, belly);
	}

	// Tail feathers, up over the way out.
	for (s32 i = 0; i < 5; i++)
	{
		const float a = ((float)i - 2.0f) * 0.34f;
		const struct SlopSpot s = SlopCup_SpotAt(23.72f, 0.0f);
		const struct SlopV3 f = Slop_Flatten(s.forward),
		                    root = Slop_Add(Slop_At(&s, sinf(a) * 620.0f, 0.0f, 0.0f), Slop_V3(0.0f, 1500.0f + 160.0f * cosf(a), 0.0f));
		const struct SlopV3 out = Slop_Unit(Slop_Add(Slop_Mul(f, 0.92f), Slop_Add(Slop_Mul(s.right, sinf(a) * 0.95f), Slop_V3(0.0f, 0.95f, 0.0f))));
		const struct SlopV3 across = Slop_Mul(Slop_Unit(Slop_Cross(out, f)), -1.0f);
		const float reach = 1500.0f - 130.0f * fabsf((float)i - 2.0f);
		for (s32 y = 0; y < 3; y++)
		{
			const float t = (float)y * 0.5f, w = (y == 0) ? 120.0f : ((y == 1) ? 300.0f : 210.0f);
			for (s32 x = 0; x < 3; x++)
			{
				struct SlopV3 q = Slop_Add(root, Slop_Add(Slop_Mul(out, t * reach), Slop_Mul(across, ((float)x - 1.0f) * w)));
				q.y += (x == 1) ? 60.0f * t : -240.0f * t * t;
				p[y * 3 + x] = q;
			}
		}
		Slop_Sheet(p, 3, 3, &wing, belly);
	}
}

// ------------------------------------------------------------------ the lake he sits in

#define SLOP_FACTORY_WEST -4620.0f

// Cliffs: the near shore under the yard, then all the way round from his tail.
global_variable const s16 s_slopRim[][2] = {
    {-4650, 4300},   {-4900, 3000},  {-4500, 1200},  {-4300, -600},  {-4000, -2600}, {-6300, -5000},  {-8600, -5000},  {-11000, -4300},
    {-13000, -2800}, {-14300, -400}, {-15400, 2300}, {-16300, 5200}, {-16900, 8200}, {-16600, 11200}, {-15300, 13900}, {-13000, 15900},
    {-10200, 16800}, {-7200, 16500}, {-4500, 15300}, {-2400, 13300}, {-1500, 11200}, {-1500, 8600},
};

// Where the shore is between two corners of the rim: its x at a z (axis 1), or its z at an x (axis 0).
internal float Slop_ShoreAt(s32 first, s32 last, s32 axis, float at)
{
	const float sign = (s_slopRim[last][axis] > s_slopRim[first][axis]) ? 1.0f : -1.0f;
	s32 i = first;
	while ((i < last - 1) && (((float)s_slopRim[i + 1][axis] - at) * sign < 0.0f))
	{
		i++;
	}
	const float a = (float)s_slopRim[i][axis], b = (float)s_slopRim[i + 1][axis];
	return Slop_Lerp((float)s_slopRim[i][1 - axis], (float)s_slopRim[i + 1][1 - axis], Slop_Clamp((at - a) / (b - a), 0.0f, 1.0f));
}

// The game leaves out faces that reach behind the camera. Where karts fall in, that
// would be all the lake there is on the screen, so it has small ones there on top.
internal void Slop_FineLake(const u16 *lake, s32 segment)
{
	enum
	{
		PARTS = 3, // of a face, each way
	};
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *planks = &t->ribbon[2];
	const struct SlopRow *gap = &planks->row[(planks->rows - 1) / 2];
	const struct SlopV3 middle = Slop_Add(gap->center, Slop_Mul(Slop_Flatten(gap->forward), 350.0f));
	// The surface's corners from the far left, row by row.
	local_persist const u8 grid[9] = {0, 4, 1, 5, 6, 7, 2, 8, 3};
	for (s32 k = 0; k < PARTS * PARTS; k++)
	{
		u16 v[9];
		struct SlopV3 at = {0.0f, 0.0f, 0.0f};
		for (s32 c = 0; c < 9; c++)
		{
			// In half pieces of this block, two to a face of the lake's.
			const s32 x = (k % PARTS) * 2 + s_slopCorner[c] % 3, y = (k / PARTS) * 2 + s_slopCorner[c] / 3;
			const s32 left = SLOP_MIN(x / PARTS, 1), top = SLOP_MIN(y / PARTS, 1);
			const float fx = (float)(x - left * PARTS) / (float)PARTS, fy = (float)(y - top * PARTS) / (float)PARTS;
			const u16 a = lake[grid[top * 3 + left]], b = lake[grid[top * 3 + left + 1]], d = lake[grid[top * 3 + left + 3]],
			          e = lake[grid[top * 3 + left + 4]];
			struct SlopV3 p = Slop_LerpV3(Slop_LerpV3(t->pos[a], t->pos[b], fx), Slop_LerpV3(t->pos[d], t->pos[e], fx), fy);
			at = Slop_Add(at, Slop_Mul(p, 1.0f / 9.0f));
			p.y += 1.0f;
			v[c] = (u16)SlopCup_AddVertex(p, Slop_Mix(Slop_Mix(t->tint[a], t->tint[b], fx), Slop_Mix(t->tint[d], t->tint[e], fx), fy));
		}
		if ((at.x - middle.x) * (at.x - middle.x) + (at.z - middle.z) * (at.z - middle.z) > 1100.0f * 1100.0f)
		{
			t->vertCount -= 9;
			continue;
		}
		void *tex[4];
		for (s32 f = 0; f < 4; f++)
		{
			tex[f] = SlopCup_AnimatedTexture(SLOP_ANIM_SLOP, PARTS, PARTS, ((k % PARTS) * 2 + (f & 1)) % PARTS, ((k / PARTS) * 2 + (f >> 1)) % PARTS);
		}
		SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, segment, SLOP_BLOCK_GLOW | SLOP_BLOCK_LANDMARK | SLOP_BLOCK_NO_SHADOW)->sort = -1;
	}
}

internal void Slop_Lake(void)
{
	// Thick, glowing, and it keeps karts.
	const s32 home = SlopCup_SpotAt(12.6f, 0.0f).segment;
	// Its outline is the foot of the shores and the factory's wall. Beyond the factory's north end it goes on under
	// the bridge. (Pieces that ran on underneath a shore would be drawn over it here and there.)
	const float step = 1050.0f, z0 = -4900.0f, foot = 20.0f;
	const s32 columns = 16, wall = 12, rows = 20, from = 14, bend = 16; // steps, two to a piece
	u16 index[21][17] = {0};
	for (s32 z = 0; z <= rows; z++)
	{
		const float north = (z > bend) ? (float)(z - bend) / (float)(rows - bend) : 0.0f, straight = z0 + (float)SLOP_MIN(z, bend) * step;
		const float line = Slop_Lerp(straight, 13900.0f, north);
		const float west = Slop_ShoreAt(6, 14, 1, line) - foot, east = (line < 4130.0f) ? (Slop_ShoreAt(0, 5, 1, line) + foot) : SLOP_FACTORY_WEST;
		for (s32 x = 0; x <= ((z >= from) ? columns : wall); x++)
		{
			struct SlopV3 p = {Slop_Lerp(west, east, (float)SLOP_MIN(x, wall) / (float)wall), SLOP_LAKE_Y, straight};
			p.z = Slop_Lerp(straight, Slop_ShoreAt(14, 18, 0, p.x) + foot, north);
			if (x > wall)
			{
				p.x = Slop_Lerp(east, Slop_ShoreAt(18, 21, 1, p.z) + foot, (float)(x - wall) / (float)(columns - wall));
			}
			const float tone = 0.72f + 0.42f * Slop_Noise(p.x / 2600.0f + 40.0f, p.z / 2600.0f + 40.0f, 256, 256, 611);
			index[z][x] = (u16)SlopCup_AddVertex(p, Slop_Rgb(tone, tone, tone));
		}
	}
	for (s32 z = 0; z + 2 <= rows; z += 2)
	{
		for (s32 x = 0; x + 2 <= ((z >= from) ? columns : wall); x += 2)
		{
			// Top left as seen from above, looking along +z (+x is on the left).
			const u16 v[9] = {index[z + 2][x + 2], index[z + 2][x],     index[z][x + 2], index[z][x],    index[z + 2][x + 1],
			                  index[z + 1][x + 2], index[z + 1][x + 1], index[z + 1][x], index[z][x + 1]};
			void *tex[4];
			for (s32 f = 0; f < 4; f++)
			{
				tex[f] = SlopCup_AnimatedTexture(SLOP_ANIM_SLOP, 1, 1, 0, 0);
			}
			SlopCup_AddBlock(v, tex, 0, TERRAIN_NONE, home, SLOP_BLOCK_GLOW | SLOP_BLOCK_LANDMARK);
			SlopCup_AddCatcher(v, home);
			Slop_FineLake(v, home);
		}
	}

	enum
	{
		NEAR_SHORE = 5,
		COLUMNS = len(s_slopRim),
		ROWS = 5
	};
	struct SlopV3 p[COLUMNS * ROWS];
	struct SlopMaterial rock = Slop_Material(SLOP_TEX_STRATA, 4, 2, 1.0f), grass = Slop_Material(SLOP_TEX_GRASS, 2, 2, 0.95f);
	rock.flags = grass.flags = SLOP_BLOCK_LANDMARK;
	for (s32 i = 0; i < COLUMNS; i++)
	{
		const b32 shore = i < NEAR_SHORE;
		const s32 a = SLOP_MAX(i - 1, shore ? 0 : NEAR_SHORE), b = SLOP_MIN(i + 1, shore ? (NEAR_SHORE - 1) : (COLUMNS - 1));
		const struct SlopV3 along = Slop_Unit(Slop_V3((float)(s_slopRim[b][0] - s_slopRim[a][0]), 0.0f, (float)(s_slopRim[b][1] - s_slopRim[a][1])));
		// Outward: the lake is on the other side.
		const struct SlopV3 out = {-along.z, 0.0f, along.x};
		const float height = shore ? 40.0f : 700.0f + 1250.0f * Slop_Hash(i, 1, 621);
		local_persist const float back[ROWS] = {0.0f, 90.0f, 260.0f, 700.0f, 1500.0f};
		local_persist const float up[ROWS] = {-0.10f, 0.45f, 0.86f, 1.0f, 0.82f};
		for (s32 k = 0; k < ROWS; k++)
		{
			const float push = shore ? back[k] * 0.12f : back[k] * 1.4f + 260.0f * (Slop_Hash(i, k, 623) - 0.5f) * ((k > 0) ? 1.0f : 0.0f);
			struct SlopV3 q = Slop_Add(Slop_V3((float)s_slopRim[i][0], SLOP_LAKE_Y, (float)s_slopRim[i][1]), Slop_Mul(out, push));
			q.y += up[k] * (height - SLOP_LAKE_Y);
			// Rows from the top down, seen from the lake: the shores run right to left.
			const s32 first = shore ? 0 : NEAR_SHORE, columns = shore ? NEAR_SHORE : (COLUMNS - NEAR_SHORE);
			p[first * ROWS + (ROWS - 1 - k) * columns + (columns - 1 - (i - first))] = q;
		}
	}
	// Two sheets each: grass on top, bare rock below.
	for (s32 part = 0; part < 2; part++)
	{
		const s32 columns = (part == 0) ? NEAR_SHORE : (COLUMNS - NEAR_SHORE);
		const struct SlopV3 *q = &p[(part == 0) ? 0 : (NEAR_SHORE * ROWS)];
		Slop_Sheet(q, columns, 3, (part == 0) ? &rock : &grass, home);
		Slop_Sheet(&q[2 * columns], columns, 3, &rock, home);
	}
}

// The factory from outside: a big brick box over the hall.
internal void Slop_Factory(void)
{
	const s32 hall = SlopCup_SpotAt(6.0f, 0.0f).segment, yard = SlopCup_SpotAt(4.4f, 0.0f).segment;
	const float west = SLOP_FACTORY_WEST, east = -2120.0f, south = 4130.0f, north = 10560.0f, top = 2250.0f, low = -1100.0f;
	const float duct = 760.0f; // the back door's duct goes in through the near corner, below this
	struct SlopMaterial brick = Slop_Material(SLOP_TEX_BRICK_A, 4, 2, 0.95f), plate = Slop_Material(SLOP_TEX_PLATE, 4, 2, 0.8f),
	                    window = Slop_Material(SLOP_TEX_WINDOW, 1, 1, 1.1f);
	brick.flags = plate.flags = window.flags = SLOP_BLOCK_LANDMARK;
	window.flags |= SLOP_BLOCK_GLOW;
	struct SlopV3 p[9 * 5];
	for (s32 side = 0; side < 2; side++)
	{
		const float x = side ? east : west;
		for (s32 j = 0; j < 5; j++)
		{
			for (s32 i = 0; i < 9; i++)
			{
				// Seen from outside: looking along +x, south is on the left.
				const float f = (float)i / 8.0f, z = Slop_Lerp(south, north, side ? (1.0f - f) : f);
				p[j * 9 + i] = Slop_V3(x, Slop_Lerp(top, (side && (z < 5800.0f)) ? duct : low, (float)j / 4.0f), z);
			}
		}
		Slop_Sheet(p, 9, 5, &brick, hall);
		for (s32 i = 0; i < 5; i++)
		{
			const float z = Slop_Lerp(south, north, ((float)i + 0.5f) / 5.0f), o = side ? 16.0f : -16.0f, w = side ? -230.0f : 230.0f;
			Slop_Board(Slop_V3(x + o, 1720.0f, z - w), Slop_V3(x + o, 1720.0f, z + w), Slop_V3(x + o, 1150.0f, z - w), Slop_V3(x + o, 1150.0f, z + w), &window,
			           hall);
		}
	}
	// The roof, and the front around the way in.
	Slop_Board(Slop_V3(east, top, north), Slop_V3(west, top, north), Slop_V3(east, top, south), Slop_V3(west, top, south), &plate, hall);
	const struct SlopSpot s = SlopCup_SpotAt(4.84f, 0.0f);
	const float open = s.half + 104.0f, above = s.pos.y + 700.0f;
	Slop_Board(Slop_V3(east, top, south), Slop_V3(west, top, south), Slop_V3(east, above + 420.0f, south), Slop_V3(west, above + 420.0f, south), &brick, yard);
	Slop_Board(Slop_V3(east, above + 420.0f, south), Slop_V3(s.pos.x + open, above + 420.0f, south), Slop_V3(east, duct, south),
	           Slop_V3(s.pos.x + open, duct, south), &brick, yard);
	Slop_Board(Slop_V3(s.pos.x - open, above + 420.0f, south), Slop_V3(west, above + 420.0f, south), Slop_V3(s.pos.x - open, low, south),
	           Slop_V3(west, low, south), &brick, yard);

	Slop_Chimney(Slop_V3(-2700.0f, top - 100.0f, 5300.0f), 1900.0f, 270.0f, hall);
	Slop_Chimney(Slop_V3(-4000.0f, top - 100.0f, 6400.0f), 1500.0f, 230.0f, hall);
	Slop_Chimney(Slop_V3(-2800.0f, top - 100.0f, 7600.0f), 1250.0f, 200.0f, hall);
}

// The slop that runs down Derek's throat, over the road: four faces across, of
// which the outer ones carry the shore.
internal void Slop_Stream(void)
{
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	void *left[4], *right[4];
	for (s32 f = 0; f < 4; f++)
	{
		// The near half of a picture is its lower half.
		left[f] = ((f & 1) == 0) ? SlopCup_AnimatedTexture(SLOP_ANIM_SHORE, 1, 2, 0, f >> 1) : SlopCup_AnimatedTexture(SLOP_ANIM_SLOP, 2, 1, 0, 0);
		right[f] = ((f & 1) == 1) ? SlopCup_AnimatedTexture(SLOP_ANIM_SHORE, -1, 2, 0, f >> 1) : SlopCup_AnimatedTexture(SLOP_ANIM_SLOP, 2, 1, 1, 0);
	}
	u16 far[5], middle[5], near[5];
	s32 rows = 0;
	for (s32 i = 0; i < r->rows; i++)
	{
		struct SlopV3 p[5];
		if (!SlopCup_StreamPoint(r, i, 0.0f, &p[0]))
		{
			continue;
		}
		u16 *to = (rows == 0) ? near : (((rows & 1) != 0) ? middle : far);
		for (s32 k = 0; k < 5; k++)
		{
			SlopCup_StreamPoint(r, i, (float)k * 0.25f, &p[k]);
			to[k] = (u16)SlopCup_AddVertex(p[k], Slop_Rgb(1.0f, 1.0f, 1.0f));
		}
		if ((rows > 0) && ((rows & 1) == 0))
		{
			const u16 a[9] = {far[0], far[2], near[0], near[2], far[1], middle[0], middle[1], middle[2], near[1]};
			const u16 b[9] = {far[2], far[4], near[2], near[4], far[3], middle[2], middle[3], middle[4], near[3]};
			SlopCup_AddBlock(a, left, 0, TERRAIN_NONE, i / 2 - 1, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW);
			// Far away one picture covers all four faces.
			SlopCup_AddBlock(b, right, 0, TERRAIN_NONE, i / 2 - 1, SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW)->texLow = right[1];
			memcpy(near, far, sizeof(near));
		}
		// The bed lies in its shade, and the shores are wet.
		local_persist const float wet[9] = {0.25f, 0.55f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.55f, 0.25f};
		for (s32 k = 0; k < 9; k++)
		{
			struct SlopRgb *tint = &t->tint[Slop_RowVertex(r, i, SLOP_SIDE_POINTS + k)];
			*tint = Slop_Mix(*tint, Slop_Rgb(tint->r * 0.50f, tint->g * 0.64f, tint->b * 0.52f), wet[k]);
		}
		rows++;
	}
}

// ------------------------------------------------------------------ everything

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

void SlopCup_BuildProps(void)
{
	const struct SlopV3 up = {0.0f, 1.0f, 0.0f};
	const struct SlopMaterial wood = Slop_Material(SLOP_TEX_PLANK, 4, 4, 0.95f);
	const struct SlopMaterial steel = Slop_Material(SLOP_TEX_PLATE, 4, 2, 0.95f);
	struct SlopSpot s;

	Slop_Derek();
	Slop_Lake();
	Slop_Stream();
	Slop_Factory();

	// ---- start: two poles for the banner
	s = SlopCup_SpotAt(SLOP_BANNER_NODE, 0.0f);
	for (s32 side = -1; side <= 1; side += 2)
	{
		Slop_Box(Slop_At(&s, (float)side * (s.half + 34.0f), 360.0f, 0.0f), s.right, up, Slop_Flatten(s.forward), 22.0f, 460.0f, 22.0f, &wood, s.segment, true);
	}
	Slop_StartBanner();

	// ---- first straight: he has been here
	Slop_Footprint(1.42f, -0.34f, 210.0f);
	Slop_Footprint(1.60f, 0.30f, 210.0f);
	Slop_Footprint(1.78f, -0.30f, 210.0f);
	s = SlopCup_SpotAt(1.55f, 0.0f);
	Slop_SignPost(&s, s.half + 70.0f, s.half - 30.0f, 430.0f, 210.0f, 0.45f, SLOP_TEX_SIGN_BEWARE);

	// ---- yard
	s = SlopCup_SpotAt(3.30f, 0.0f);
	Slop_SignPost(&s, s.half - 14.0f, s.half - 170.0f, 470.0f, 210.0f, 0.40f, SLOP_TEX_SIGN_FINGERS);
	s = SlopCup_SpotAt(3.75f, 0.0f);
	Slop_CrateStack(&s, -s.half + 30.0f, 0.0f, 2);
	Slop_Footprint(2.95f, 0.36f, 210.0f);
	Slop_Footprint(3.12f, -0.10f, 210.0f);
	s = SlopCup_SpotAt(4.35f, 0.0f);
	Slop_SignOver(&s, 0.0f, 620.0f, 330.0f, 18.0f, SLOP_TEX_SIGN_SLOP, true);
	for (s32 i = 0; i < 5; i++)
	{
		s = SlopCup_SpotAt((i < 2) ? 35.6f + (float)i * 0.7f : 0.55f + (float)i * 0.42f, 0.0f);
		const float side = (i & 1) ? 1.0f : -1.0f;
		Slop_Tree(Slop_At(&s, side * (s.half + 430.0f), 940.0f, 0.0f), 520.0f, 150.0f, s.segment, 30 + i);
	}

	// ---- hall: beams, a sign, and somebody at the window
	for (s32 i = 0; i < 6; i++)
	{
		s = SlopCup_SpotAt(5.15f + (float)i * 0.50f, 0.0f);
		Slop_Beam(&s, 850.0f, &steel);
	}
	s = SlopCup_SpotAt(5.80f, 0.0f);
	Slop_SignOver(&s, -140.0f, 640.0f, 330.0f, -14.0f, SLOP_TEX_SIGN_STARS, false);
	s = SlopCup_SpotAt(7.02f, 0.0f);
	{
		// Portholes in the right wall, towards the lake.
		struct SlopMaterial peek = Slop_Material(SLOP_TEX_PEEK, 2, 2, 1.15f);
		const struct SlopV3 c = Slop_At(&s, s.half + 88.0f, 430.0f, 0.0f), f = Slop_Mul(Slop_Flatten(s.forward), 250.0f), h = {0.0f, 250.0f, 0.0f};
		peek.flags = SLOP_BLOCK_GLOW | SLOP_BLOCK_NO_SHADOW;
		// Seen from the road, ahead is on its left.
		Slop_Board(Slop_Add(Slop_Add(c, f), h), Slop_Add(Slop_Sub(c, f), h), Slop_Sub(Slop_Add(c, f), h), Slop_Sub(Slop_Sub(c, f), h), &peek, s.segment);
		SlopCup_AddLamp(Slop_At(&s, s.half - 120.0f, 430.0f, 0.0f), Slop_Rgb(1.3f, 0.8f, 0.25f), 900.0f);
	}
	s = SlopCup_SpotAt(7.42f, 0.0f);
	Slop_SignOver(&s, 0.0f, 660.0f, 340.0f, 12.0f, SLOP_TEX_SIGN_FEED, false);

	// ---- cliff road and bridge
	s = SlopCup_SpotAt(8.32f, 0.0f);
	Slop_SignPost(&s, -s.half - 70.0f, -s.half + 30.0f, 430.0f, 200.0f, -0.45f, SLOP_TEX_SIGN_ARROW);
	s = SlopCup_SpotAt(9.45f, 0.0f);
	Slop_SignPost(&s, -s.half - 40.0f, -s.half + 60.0f, 440.0f, 210.0f, -0.40f, SLOP_TEX_SIGN_DUCK);
	for (s32 i = 0; i < 6; i++)
	{
		// Legs of the bridge, down into the slop.
		s = SlopCup_SpotAt(9.98f + (float)i * 0.34f, 0.0f);
		const float reach = (s.pos.y - SLOP_LAKE_Y) * 0.5f;
		for (s32 side = -1; side <= 1; side += 2)
		{
			Slop_Box(Slop_At(&s, (float)side * (s.half * 0.70f), -reach - 60.0f, 0.0f), s.right, up, Slop_Flatten(s.forward), 40.0f, reach, 40.0f, &wood,
			         s.segment, false);
		}
	}
	s = SlopCup_SpotAt(13.35f, 0.0f);
	Slop_SignPost(&s, -s.half - 40.0f, -s.half + 60.0f, 430.0f, 210.0f, -0.40f, SLOP_TEX_SIGN_ARROW);
	s = SlopCup_SpotAt(14.55f, 0.0f);
	Slop_SignPost(&s, s.half + 40.0f, s.half - 60.0f, 440.0f, 210.0f, 0.40f, SLOP_TEX_SIGN_WANTED);
	Slop_Footprint(13.95f, 0.30f, 230.0f);
	Slop_Footprint(14.15f, -0.32f, 230.0f);
	Slop_Footprint(14.35f, 0.28f, 230.0f);
	s = SlopCup_SpotAt(15.55f, 0.0f);
	Slop_SignOver(&s, 0.0f, 640.0f, 340.0f, 16.0f, SLOP_TEX_SIGN_LATE, true);

	// ---- out the back
	s = SlopCup_SpotAt(23.62f, 0.0f);
	Slop_SignOver(&s, 0.0f, 620.0f, 330.0f, -12.0f, SLOP_TEX_SIGN_EXIT, false);
	s = SlopCup_SpotAt(25.35f, 0.0f);
	Slop_SignPost(&s, s.half + 110.0f, s.half + 10.0f, 430.0f, 210.0f, 0.45f, SLOP_TEX_SIGN_KIDS);
	for (s32 i = 0; i < 9; i++)
	{
		s = SlopCup_SpotAt(25.1f + (float)i * 0.52f, 0.0f);
		const float side = (i & 1) ? 1.0f : -1.0f;
		const struct SlopV3 foot = Slop_At(&s, side * (s.half + 330.0f), 50.0f, 0.0f);
		if (!Slop_OnSideRoad(foot, 90.0f))
		{
			Slop_Tree(foot, 640.0f, 200.0f, s.segment, 50 + i);
		}
	}
	Slop_TallGrass(3);
	s = SlopCup_SpotAt(27.95f, 0.0f);
	Slop_SignPost(&s, -s.half - 110.0f, -s.half - 10.0f, 430.0f, 210.0f, -0.45f, SLOP_TEX_SIGN_ARROW);
	s = SlopCup_SpotAt(34.55f, 0.0f);
	Slop_SignPost(&s, s.half + 70.0f, s.half - 30.0f, 430.0f, 210.0f, 0.45f, SLOP_TEX_SIGN_BEWARE);

	// ---- boosts: before every hole, and where a good line deserves one
	Slop_BoostPad(1.90f, 0.0f, 1);
	Slop_BoostPads(6.08f, 1);
	Slop_BoostPad(9.55f, 0.52f, 1);
	Slop_BoostPad(11.70f, 0.0f, 1);
	Slop_BoostPads(15.95f, 1);
	Slop_BoostPad(18.95f, SLOP_POOL_DRY, 1);
	Slop_BoostPads(21.52f, 1);
	Slop_BoostPad(23.85f, 0.0f, 1);
	Slop_BoostPad(29.45f, -0.45f, 1);
	Slop_BoostPad(32.60f, 0.50f, 1);
	Slop_BoostPad(35.05f, 0.0f, 1);
	Slop_SortFlat();
}

#endif
