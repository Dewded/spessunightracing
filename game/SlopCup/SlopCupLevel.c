#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_renderer.h>

// Slop Cup: turns the built track into the game's own level format: corners,
// quadblocks with their collision numbers, a box tree, what can be seen from
// where, checkpoints, AI lanes, a sky and a map.

#if defined(CTR_NATIVE)

#define SLOP_BLOCKS_PER_LEAF 16
#define SLOP_MAX_LEAVES      900
#define SLOP_MAX_NODES       (SLOP_MAX_LEAVES * 2)
#define SLOP_AI_LANES        3
#define SLOP_AI_STEP         125.0f
#define SLOP_AI_MAX_FRAMES   1000
#define SLOP_AI_CHANGE       4 // frames further on, in the next lane

struct SlopCluster
{
	const struct SlopRibbon *ribbon;
	s32 segment;
};

global_variable struct
{
	struct mesh_info mesh;
	struct LevVertex *verts;
	struct SCVert *ripples; // those of them that are water
	int *ripplesSeen;
	struct QuadBlock *quads;
	struct BSP *bsp;
	s32 nodeCount, leafCount;
	struct PVS *pvs; // one for each cluster
	struct SlopCluster cluster[SLOP_MAX_CLUSTERS];
	s32 clusterCount;
	s32 branchCluster[SLOP_MAX_RIBBONS];
	s32 branchNode[SLOP_MAX_RIBBONS];

	struct VisMem visMem;
	struct CheckpointNode checkpoints[256];
	s32 checkpointCount, mainCheckpoints;
	u8 nodeOf[SLOP_MAX_ROWS / 2]; // checkpoint of each piece of the main road
	u8 respawnOf[256];            // where a kart that got no further comes back
	struct NavHeader *nav[SLOP_AI_LANES];
	struct Skybox sky;
	struct UIMapSpawnMetadata map;
	struct
	{
		struct SpawnType1 head;
		void *pointers[8];
	} spawn1;
	struct Instance *noInstances[2];

	s32 order[SLOP_MAX_BLOCKS];
	s32 newIndex[SLOP_MAX_BLOCKS];
	s32 leafFirst[SLOP_MAX_LEAVES], leafCountOf[SLOP_MAX_LEAVES];
	s32 leafOrder[SLOP_MAX_LEAVES];
	s32 leafNode[SLOP_MAX_LEAVES];
} s_slopLevel;

// ------------------------------------------------------------------ corners and quadblocks

internal s16 Slop_ToS16(float v)
{
	return (s16)Slop_Clamp(floorf(v + 0.5f), -32000.0f, 32000.0f);
}

internal void Slop_WriteVertexPos(s32 index)
{
	const struct SlopV3 p = SlopCup_Track()->pos[index];
	s_slopLevel.verts[index].pos.x = Slop_ToS16(p.x);
	s_slopLevel.verts[index].pos.y = Slop_ToS16(p.y);
	s_slopLevel.verts[index].pos.z = Slop_ToS16(p.z);
}

// The collision code rebuilds each triangle's plane from its corners; these
// numbers bring the normal to unit length, towards the side that is seen.
internal void Slop_WriteCollision(struct QuadBlock *q)
{
	local_persist const u8 tris[10][3] = {{0, 4, 5}, {4, 6, 5}, {6, 4, 1}, {5, 6, 2}, {8, 6, 7}, {7, 3, 8}, {1, 7, 6}, {2, 6, 8}, {0, 1, 2}, {1, 3, 2}};
	float want[10];
	float most = 0.0f;
	for (s32 i = 0; i < 10; i++)
	{
		s32 p[3][3];
		for (s32 k = 0; k < 3; k++)
		{
			const SVec3 *v = &s_slopLevel.verts[q->index[tris[i][k]]].pos;
			p[k][0] = v->x;
			p[k][1] = v->y;
			p[k][2] = v->z;
		}
		const float a[3] = {(float)(p[2][0] - p[0][0]), (float)(p[2][1] - p[0][1]), (float)(p[2][2] - p[0][2])};
		const float b[3] = {(float)(p[1][0] - p[0][0]), (float)(p[1][1] - p[0][1]), (float)(p[1][2] - p[0][2])};
		const struct SlopV3 cross = Slop_Cross(Slop_V3(a[0], a[1], a[2]), Slop_V3(b[0], b[1], b[2]));
		const float length = Slop_Length(cross) * ((i >= 8) ? 0.25f : 1.0f);
		// Corners run so that this cross product points to the visible side.
		want[i] = (length > 1.0f) ? 4096.0f / length : 0.0f;
		most = SLOP_MAX(most, want[i]);
	}
	s32 shift = 18;
	while ((shift > 0) && (most * (float)(1 << shift) > 32767.0f))
	{
		shift--;
	}
	q->triNormalVecBitShift = (char)shift;
	for (s32 i = 0; i < 10; i++)
	{
		q->triNormalVecDividend[i] = (s16)Slop_Clamp(want[i] * (float)(1 << shift), -32767.0f, 32767.0f);
	}
}

internal void Slop_WriteBox(struct QuadBlock *q)
{
	q->bbox.min.x = q->bbox.min.y = q->bbox.min.z = 32767;
	q->bbox.max.x = q->bbox.max.y = q->bbox.max.z = -32768;
	for (s32 k = 0; k < 9; k++)
	{
		const SVec3 *v = &s_slopLevel.verts[q->index[k]].pos;
		q->bbox.min.x = SLOP_MIN(q->bbox.min.x, v->x);
		q->bbox.min.y = SLOP_MIN(q->bbox.min.y, v->y);
		q->bbox.min.z = SLOP_MIN(q->bbox.min.z, v->z);
		q->bbox.max.x = SLOP_MAX(q->bbox.max.x, v->x);
		q->bbox.max.y = SLOP_MAX(q->bbox.max.y, v->y);
		q->bbox.max.z = SLOP_MAX(q->bbox.max.z, v->z);
	}
}

internal u8 Slop_BlockNode(const struct SlopBlock *b)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[b->ribbon];
	if (b->ribbon == 0)
	{
		return s_slopLevel.nodeOf[b->segment];
	}
	if (r->ownNodes)
	{
		return (u8)(s_slopLevel.branchNode[b->ribbon] + b->segment);
	}
	// A side road without checkpoints counts as the way past it.
	const float f = ((float)b->segment + 0.5f) / (float)((r->rows - 1) / 2);
	return s_slopLevel.nodeOf[(s32)Slop_Lerp((float)(r->leaves + r->width), (float)r->joins, f)];
}

internal void Slop_WriteQuad(s32 to, s32 from)
{
	const struct SlopBlock *b = &SlopCup_Track()->block[from];
	struct QuadBlock *q = &s_slopLevel.quads[to];
	const b32 hidden = (b->flags & SLOP_BLOCK_HIDDEN) != 0;
	memcpy(q->index, b->v, sizeof(q->index));
	// The camera looks up what it can see from the ground underneath it.
	q->quadFlags = b->quadFlags | (((b->quadFlags & QUADBLOCK_FLAG_GROUND) != 0) ? QUADBLOCK_FLAG_CAMERA_SEARCH : 0);
	// Lies flat on something: sorts in front of it.
	const u32 bias = (u8)b->sort;
	q->draw_order_low = bias | (((b->flags & SLOP_BLOCK_DOUBLE_SIDED) != 0) ? 0x80000000u : 0u);
	q->draw_order_high = bias | (bias << 8) | (bias << 16) | (bias << 24);
	for (s32 f = 0; f < 4; f++)
	{
		q->ptr_texture_mid[f] = hidden ? NULL : b->tex[f];
	}
	q->ptr_texture_low = hidden ? NULL : (void *)SlopCup_StillTexture(b->texLow);
	q->terrain_type = b->terrain;
	// the drawer walks the bits of its list of visible blocks downwards from here
	q->blockID = (s16)(to ^ 31);
	q->checkpointIndex = Slop_BlockNode(b);
	q->pvs = &s_slopLevel.pvs[SLOP_MIN(b->cluster, s_slopLevel.clusterCount - 1)];
	Slop_WriteBox(q);
	Slop_WriteCollision(q);
	s_slopLevel.newIndex[from] = to;
}

// ------------------------------------------------------------------ box tree

internal s32 Slop_BlockGroup(const struct SlopBlock *b)
{
	// Hidden things (triggers, floors nobody sees) keep to themselves.
	s32 kind = ((b->quadFlags & QUADBLOCK_FLAG_GROUND) != 0) ? 0 : 1;
	kind = ((b->flags & SLOP_BLOCK_LANDMARK) != 0) ? 3 : kind;
	kind = ((b->flags & SLOP_BLOCK_SMALL) != 0) ? 4 : kind;
	kind = ((b->flags & SLOP_BLOCK_HIDDEN) != 0) ? 2 : kind;
	// The game draws all of a leaf as water or nothing of it.
	kind = ((b->flags & SLOP_BLOCK_SHINE) != 0) ? (((b->flags & SLOP_BLOCK_LANDMARK) != 0) ? 6 : 5) : kind;
	return ((s32)b->cluster << 3) | kind;
}

internal struct SlopV3 Slop_BlockMiddle(const struct SlopBlock *b)
{
	const struct SlopTrack *t = SlopCup_Track();
	return Slop_Mul(Slop_Add(Slop_Add(t->pos[b->v[0]], t->pos[b->v[1]]), Slop_Add(t->pos[b->v[2]], t->pos[b->v[3]])), 0.25f);
}

internal int Slop_CompareGroups(const void *a, const void *b)
{
	const struct SlopTrack *t = SlopCup_Track();
	const s32 x = *(const s32 *)a, y = *(const s32 *)b;
	const s32 d = Slop_BlockGroup(&t->block[x]) - Slop_BlockGroup(&t->block[y]);
	return (d != 0) ? d : (x - y);
}

global_variable s32 s_slopSortAxis;

internal int Slop_CompareMiddles(const void *a, const void *b)
{
	const struct SlopTrack *t = SlopCup_Track();
	const float x = Slop_Axis(Slop_BlockMiddle(&t->block[*(const s32 *)a]), s_slopSortAxis);
	const float y = Slop_Axis(Slop_BlockMiddle(&t->block[*(const s32 *)b]), s_slopSortAxis);
	return (x < y) ? -1 : ((x > y) ? 1 : (*(const s32 *)a - *(const s32 *)b));
}

// Cuts a group in half along its longest side until the pieces are leaf sized.
internal void Slop_SplitLeaf(s32 first, s32 count)
{
	if (count <= SLOP_BLOCKS_PER_LEAF)
	{
		if (s_slopLevel.leafCount < SLOP_MAX_LEAVES)
		{
			s_slopLevel.leafFirst[s_slopLevel.leafCount] = first;
			s_slopLevel.leafCountOf[s_slopLevel.leafCount++] = count;
		}
		return;
	}
	struct SlopV3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
	for (s32 i = 0; i < count; i++)
	{
		const struct SlopV3 m = Slop_BlockMiddle(&SlopCup_Track()->block[s_slopLevel.order[first + i]]);
		lo = Slop_Min3(lo, m);
		hi = Slop_Max3(hi, m);
	}
	const struct SlopV3 size = Slop_Sub(hi, lo);
	s_slopSortAxis = ((size.x >= size.y) && (size.x >= size.z)) ? 0 : ((size.z >= size.y) ? 2 : 1);
	qsort(&s_slopLevel.order[first], (size_t)count, sizeof(s32), Slop_CompareMiddles);
	Slop_SplitLeaf(first, count / 2);
	Slop_SplitLeaf(first + count / 2, count - count / 2);
}

internal void Slop_JoinBox(struct BoundingBox *box, const struct BoundingBox *add)
{
	box->min.x = SLOP_MIN(box->min.x, add->min.x);
	box->min.y = SLOP_MIN(box->min.y, add->min.y);
	box->min.z = SLOP_MIN(box->min.z, add->min.z);
	box->max.x = SLOP_MAX(box->max.x, add->max.x);
	box->max.y = SLOP_MAX(box->max.y, add->max.y);
	box->max.z = SLOP_MAX(box->max.z, add->max.z);
}

internal struct BoundingBox Slop_LeafBox(s32 leaf)
{
	struct BoundingBox box = s_slopLevel.quads[s_slopLevel.leafFirst[leaf]].bbox;
	for (s32 i = 1; i < s_slopLevel.leafCountOf[leaf]; i++)
	{
		Slop_JoinBox(&box, &s_slopLevel.quads[s_slopLevel.leafFirst[leaf] + i].bbox);
	}
	return box;
}

internal s32 Slop_BoxMiddle(const struct BoundingBox *box, s32 axis)
{
	const s16 *lo = &box->min.x, *hi = &box->max.x;
	return (s32)lo[axis] + (s32)hi[axis];
}

global_variable struct BoundingBox s_slopLeafBox[SLOP_MAX_LEAVES];

internal int Slop_CompareLeaves(const void *a, const void *b)
{
	const s32 x = *(const s32 *)a, y = *(const s32 *)b;
	const s32 d = Slop_BoxMiddle(&s_slopLeafBox[x], s_slopSortAxis) - Slop_BoxMiddle(&s_slopLeafBox[y], s_slopSortAxis);
	return (d != 0) ? d : (x - y);
}

internal BspChildId Slop_BuildTree(s32 first, s32 count)
{
	const s32 id = s_slopLevel.nodeCount++;
	struct BSP *node = &s_slopLevel.bsp[id];
	node->id = (s16)id;
	node->box = s_slopLeafBox[s_slopLevel.leafOrder[first]];
	for (s32 i = 1; i < count; i++)
	{
		Slop_JoinBox(&node->box, &s_slopLeafBox[s_slopLevel.leafOrder[first + i]]);
	}
	if (count == 1)
	{
		const s32 leaf = s_slopLevel.leafOrder[first];
		s_slopLevel.leafNode[leaf] = id;
		node->flag = BSP_NODE_FLAG_LEAF; // four faces up close, one far away
		if ((SlopCup_Track()->block[s_slopLevel.order[s_slopLevel.leafFirst[leaf]]].flags & SLOP_BLOCK_SHINE) != 0)
		{
			node->flag |= BSP_LEAF_FLAG_WATER;
		}
		node->data.leaf.bspHitboxArray = NULL;
		node->data.leaf.numQuads = s_slopLevel.leafCountOf[leaf];
		node->data.leaf.ptrQuadBlockArray = &s_slopLevel.quads[s_slopLevel.leafFirst[leaf]];
		return (BspChildId)(id | BSP_CHILD_ID_LEAF_FLAG);
	}
	const s32 size[3] = {node->box.max.x - node->box.min.x, node->box.max.y - node->box.min.y, node->box.max.z - node->box.min.z};
	s_slopSortAxis = ((size[0] >= size[1]) && (size[0] >= size[2])) ? 0 : ((size[2] >= size[1]) ? 2 : 1);
	const s32 axis = s_slopSortAxis;
	qsort(&s_slopLevel.leafOrder[first], (size_t)count, sizeof(s32), Slop_CompareLeaves);
	node->flag = 0;
	node->data.branch.axis[axis] = 0x1000;
	node->data.branch.childID[0] = Slop_BuildTree(first, count / 2);
	node->data.branch.childID[1] = Slop_BuildTree(first + count / 2, count - count / 2);
	node->data.branch.childID[2] = -1;
	node->data.branch.childID[3] = -1;
	return (BspChildId)id;
}

// ------------------------------------------------------------------ what can be seen from where

#define SLOP_EYES 6

internal void Slop_ClusterEyes(const struct SlopCluster *c, struct SlopV3 *eye)
{
	const s32 last = c->ribbon->rows - 1;
	for (s32 i = 0; i < SLOP_EYES; i++)
	{
		const struct SlopRow *row = &c->ribbon->row[SLOP_MIN(c->segment * 2 + 1 + (i % 2) * 2, last)];
		const float side = (float)((i / 2) - 1) * 0.62f;
		eye[i] = Slop_Add(row->center, Slop_Mul(row->right, side * row->half));
		eye[i].y += (i & 1) ? 190.0f : 420.0f;
		// Who falls out of a pipe sees what is below it.
		const struct SlopRow *middle = &c->ribbon->row[SLOP_MIN(c->segment * 2 + 1, last)];
		if (((i & 1) != 0) && (middle->pit != NULL) && (middle->pit->filled == SLOP_PIT_OPEN) && (middle->to.road == SLOP_ROAD_PIPE))
		{
			eye[i].y = middle->center.y - 420.0f;
		}
	}
}

// Too big or too far from its stretch of road to follow what is seen of that.
internal b32 Slop_LeafAlone(const struct BSP *leaf)
{
	return (SlopCup_Track()->block[s_slopLevel.order[leaf->data.leaf.ptrQuadBlockArray - s_slopLevel.quads]].flags & SLOP_BLOCK_LANDMARK) != 0;
}

#define SLOP_BIG_PIECE     1000.0f
#define SLOP_CAMERA_STRAYS 700.0f

// Walls of a cave, cliffs, a lake: from corner to corner this is a long way.
internal b32 Slop_LeafBig(const struct BSP *leaf)
{
	const struct SlopTrack *t = SlopCup_Track();
	for (s32 q = 0; q < leaf->data.leaf.numQuads; q++)
	{
		const u16 *v = leaf->data.leaf.ptrQuadBlockArray[q].index;
		if (Slop_Length(Slop_Sub(t->pos[v[0]], t->pos[v[3]])) > SLOP_BIG_PIECE)
		{
			return true;
		}
	}
	return false;
}

// The back of a wall is not drawn.
internal b32 Slop_QuadTurnedAway(const struct SlopV3 *eye, const struct QuadBlock *quad)
{
	const struct SlopTrack *t = SlopCup_Track();
	if ((t->block[s_slopLevel.order[quad - s_slopLevel.quads]].flags & SLOP_BLOCK_DOUBLE_SIDED) != 0)
	{
		return false;
	}
	const struct SlopV3 corner[4] = {t->pos[quad->index[0]], t->pos[quad->index[1]], t->pos[quad->index[2]], t->pos[quad->index[3]]};
	const struct SlopV3 n[2] = {Slop_Unit(Slop_Cross(Slop_Sub(corner[2], corner[0]), Slop_Sub(corner[1], corner[0]))),
	                            Slop_Unit(Slop_Cross(Slop_Sub(corner[2], corner[1]), Slop_Sub(corner[3], corner[1])))};
	for (s32 e = 0; e < SLOP_EYES; e++)
	{
		const float a = Slop_Dot(n[0], Slop_Sub(eye[e], corner[0])), b = Slop_Dot(n[1], Slop_Sub(eye[e], corner[1]));
		// The camera is not quite where these eyes are.
		if ((a > -SLOP_CAMERA_STRAYS) || (b > -SLOP_CAMERA_STRAYS))
		{
			return false;
		}
	}
	return true;
}

// These are in such big pieces that a glimpse of one, under a bridge or between two
// columns, is easily missed: they are looked at all over.
internal b32 Slop_WideLeafSeen(const struct SlopV3 *eye, const struct BSP *leaf, s32 spots)
{
	const struct SlopTrack *t = SlopCup_Track();
	for (s32 q = 0; q < leaf->data.leaf.numQuads; q++)
	{
		const struct QuadBlock *quad = &leaf->data.leaf.ptrQuadBlockArray[q];
		const u16 *v = quad->index;
		// What stands alone far off is kept when in doubt.
		if (!Slop_LeafAlone(leaf) && Slop_QuadTurnedAway(eye, quad))
		{
			continue;
		}
		for (s32 k = 0; k < spots * spots; k++)
		{
			const float a = ((float)(k % spots) + 0.5f) / (float)spots, b = ((float)(k / spots) + 0.5f) / (float)spots;
			const struct SlopV3 p = Slop_LerpV3(Slop_LerpV3(t->pos[v[0]], t->pos[v[1]], a), Slop_LerpV3(t->pos[v[2]], t->pos[v[3]], a), b);
			for (s32 e = k & 1; e < SLOP_EYES; e += 2)
			{
				if (!SlopCup_RayBlocked(eye[e], Slop_LerpV3(p, eye[e], 0.012f)))
				{
					return true;
				}
			}
		}
	}
	return false;
}

// A lake or a shore down beside the road shows most of itself to whoever drives right at
// the edge, and to a camera high above.
internal b32 Slop_SeenFromTheEdge(const struct SlopCluster *c, const struct BSP *leaf)
{
	enum
	{
		SPOTS = 5
	};
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRow *row = &c->ribbon->row[SLOP_MIN(c->segment * 2 + 1, c->ribbon->rows - 1)];
	for (s32 q = 0; q < leaf->data.leaf.numQuads; q++)
	{
		const u16 *v = leaf->data.leaf.ptrQuadBlockArray[q].index;
		for (s32 k = 0; k < SPOTS * SPOTS * 4; k++)
		{
			const float a = ((float)(k / 4 % SPOTS) + 0.5f) / SPOTS, b = ((float)(k / 4 / SPOTS) + 0.5f) / SPOTS;
			const struct SlopV3 p = Slop_LerpV3(Slop_LerpV3(t->pos[v[0]], t->pos[v[1]], a), Slop_LerpV3(t->pos[v[2]], t->pos[v[3]], a), b);
			struct SlopV3 eye = Slop_Add(row->center, Slop_Mul(row->right, ((k & 1) != 0) ? row->half : -row->half));
			eye.y += ((k & 2) != 0) ? 1000.0f : 460.0f;
			if (!SlopCup_RayBlocked(eye, Slop_LerpV3(p, eye, 0.012f)))
			{
				return true;
			}
		}
	}
	return false;
}

internal b32 Slop_LeafSeen(const struct SlopV3 *eye, const struct BSP *leaf)
{
	const s32 count = leaf->data.leaf.numQuads;
	const s32 step = SLOP_MAX(count / 10, 1);
	for (s32 q = 0; q < count; q += step)
	{
		const struct QuadBlock *quad = &leaf->data.leaf.ptrQuadBlockArray[q];
		const struct SlopTrack *t = SlopCup_Track();
		for (s32 k = 0; k < 3; k++)
		{
			// Its middle, and corners pulled in a little.
			const struct SlopV3 mid = t->pos[quad->index[6]];
			const struct SlopV3 p = (k == 0) ? mid : Slop_LerpV3(mid, t->pos[quad->index[(q / step + k) & 3]], 0.85f);
			for (s32 e = k & 1; e < SLOP_EYES; e += 2)
			{
				// Stop short of the target itself.
				if (!SlopCup_RayBlocked(eye[e], Slop_LerpV3(p, eye[e], 0.012f)))
				{
					return true;
				}
			}
		}
	}
	return false;
}

internal b32 Slop_ClustersTouch(s32 a, s32 b)
{
	const struct SlopCluster *x = &s_slopLevel.cluster[a], *y = &s_slopLevel.cluster[b];
	if (x->ribbon == y->ribbon)
	{
		const s32 segments = (x->ribbon->rows - 1) / 2;
		const s32 apart = SLOP_MAX(x->segment - y->segment, y->segment - x->segment);
		return (apart <= 4) || (x->ribbon->closed && (apart >= segments - 4));
	}
	const struct SlopV3 d = Slop_Sub(x->ribbon->row[x->segment * 2].center, y->ribbon->row[y->segment * 2].center);
	return Slop_Length(d) < 1500.0f;
}

internal s32 Slop_LeafHome(const struct BSP *leaf)
{
	return (s32)(leaf->data.leaf.ptrQuadBlockArray->pvs - s_slopLevel.pvs);
}

#define SLOP_SMALL_REACH 6400.0f

// Something small that lies further off than anybody looks.
internal b32 Slop_LeafLost(const struct SlopV3 *eye, const struct BSP *leaf)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct QuadBlock *quad = leaf->data.leaf.ptrQuadBlockArray;
	if ((t->block[s_slopLevel.order[quad - s_slopLevel.quads]].flags & SLOP_BLOCK_SMALL) == 0)
	{
		return false;
	}
	for (s32 q = 0; q < leaf->data.leaf.numQuads; q++)
	{
		for (s32 e = 0; e < SLOP_EYES; e++)
		{
			if (Slop_Length(Slop_Sub(t->pos[quad[q].index[6]], eye[e])) < SLOP_SMALL_REACH)
			{
				return false;
			}
		}
	}
	return true;
}

internal void Slop_VisibilityJob(void *context, s32 c)
{
	struct SlopV3 eye[SLOP_EYES];
	u32 *bits = (u32 *)s_slopLevel.pvs[c].visLeafSrc;
	u8 near[SLOP_MAX_CLUSTERS + 2] = {0}; // stretches of road with something to see, one further
	(void)context;
	Slop_ClusterEyes(&s_slopLevel.cluster[c], eye);
	for (s32 n = 0; n < s_slopLevel.nodeCount; n++)
	{
		const struct BSP *node = &s_slopLevel.bsp[n];
		if (((node->flag & BSP_NODE_FLAG_LEAF) == 0) || (node->data.leaf.ptrQuadBlockArray->ptr_texture_low == NULL))
		{
			continue;
		}
		if (Slop_LeafLost(eye, node))
		{
			continue;
		}
		const s32 home = Slop_LeafHome(node);
		const b32 alone = Slop_LeafAlone(node);
		if ((!alone && ((near[home + 1] & 2) != 0)) || (!alone && Slop_ClustersTouch(c, home)) ||
		    (alone ? (Slop_WideLeafSeen(eye, node, 5) || Slop_SeenFromTheEdge(&s_slopLevel.cluster[c], node))
		           : (Slop_LeafSeen(eye, node) || (Slop_LeafBig(node) && Slop_WideLeafSeen(eye, node, 3)))))
		{
			bits[n >> 5] |= 0x80000000u >> (n & 31);
			if (!alone)
			{
				// What is next to it is too close to call.
				near[home + 1] |= 2;
				near[home] |= (s_slopLevel.cluster[SLOP_MAX(home - 1, 0)].ribbon == s_slopLevel.cluster[home].ribbon) ? 1 : 0;
				near[home + 2] |= (s_slopLevel.cluster[SLOP_MIN(home + 1, s_slopLevel.clusterCount - 1)].ribbon == s_slopLevel.cluster[home].ribbon) ? 1 : 0;
			}
		}
	}
	// Children always follow their parent, so walk back to front.
	for (s32 n = s_slopLevel.nodeCount - 1; n >= 0; n--)
	{
		const struct BSP *node = &s_slopLevel.bsp[n];
		b32 seen = false;
		if ((node->flag & BSP_NODE_FLAG_LEAF) != 0)
		{
			seen = (node->data.leaf.ptrQuadBlockArray->ptr_texture_low != NULL) && !Slop_LeafAlone(node) && (near[Slop_LeafHome(node) + 1] != 0) &&
			       !Slop_LeafLost(eye, node);
		}
		else
		{
			for (s32 k = 0; k < 2; k++)
			{
				const u32 id = (u32)(u16)node->data.branch.childID[k] & BSP_CHILD_ID_INDEX_MASK;
				seen = seen || (((bits[id >> 5] << (id & 31)) & 0x80000000u) != 0);
			}
		}
		bits[n >> 5] |= seen ? (0x80000000u >> (n & 31)) : 0u;
	}
}

// Walls that only collide have nothing to draw, not even for a free camera.
void SlopCup_DropHidden(s32 *leaves)
{
	for (s32 n = 0; n < s_slopLevel.nodeCount; n++)
	{
		const struct BSP *node = &s_slopLevel.bsp[n];
		if (((node->flag & BSP_NODE_FLAG_LEAF) != 0) && (node->data.leaf.ptrQuadBlockArray->ptr_texture_low == NULL))
		{
			leaves[n >> 5] &= (s32) ~(0x80000000u >> (n & 31));
		}
	}
}

// Water moves with the game's own code (AnimateQuad): corners sway, and light runs over it.
internal void Slop_BuildRipples(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	s_slopLevel.ripples = SlopCup_Alloc((u32)(t->rippleCount + 1) * sizeof(struct SCVert));
	s_slopLevel.ripplesSeen = SlopCup_Alloc(SLOP_MAX_RIPPLES / 8 + 16);
	memset(s_slopLevel.ripplesSeen, 0xff, SLOP_MAX_RIPPLES / 8 + 16);
	for (s32 i = 0; i < t->rippleCount; i++)
	{
		struct SCVert *r = &s_slopLevel.ripples[i];
		r->v = &s_slopLevel.verts[t->ripple[i].vertex];
		r->offset_pos_xy = (s32)((u32)(u16)r->v->pos.x | ((u32)(u16)r->v->pos.y << 16));
		r->offset_pos_zw = (s32)((u32)(u16)r->v->pos.z | ((u32)t->ripple[i].flags << 16));
	}
}

internal void Slop_BuildVisibility(void)
{
	const s32 leafWords = (s_slopLevel.nodeCount + 31) / 32 + 1;
	const s32 faceWords = (s_slopLevel.mesh.numQuadBlock + 31) / 32 + 2;
	int *allFaces = SlopCup_Alloc((u32)faceWords * 4);
	memset(allFaces, 0xff, (size_t)faceWords * 4);
	for (s32 c = 0; c < s_slopLevel.clusterCount; c++)
	{
		s_slopLevel.pvs[c].visLeafSrc = SlopCup_Alloc((u32)leafWords * 4);
		s_slopLevel.pvs[c].visFaceSrc = allFaces;
		s_slopLevel.pvs[c].visInstSrc = s_slopLevel.noInstances;
		s_slopLevel.pvs[c].visExtraSrc = NULL;
	}
	Platform_RunJobs(Slop_VisibilityJob, NULL, s_slopLevel.clusterCount);

	for (s32 p = 0; p < 4; p++)
	{
		struct VisMemBspListNode *list = SlopCup_Alloc((u32)s_slopLevel.nodeCount * sizeof(*list));
		s_slopLevel.visMem.visLeafList[p] = SlopCup_Alloc((u32)leafWords * 4);
		s_slopLevel.visMem.visFaceList[p] = SlopCup_Alloc((u32)faceWords * 4);
		s_slopLevel.visMem.visOVertList[p] = SlopCup_Alloc(16);
		s_slopLevel.visMem.visSCVertList[p] = SlopCup_Alloc(SLOP_MAX_RIPPLES / 8 + 16);
		s_slopLevel.visMem.bspList[p] = (void *)list;
		for (s32 n = 0; n < s_slopLevel.nodeCount; n++)
		{
			list[n].bsp = &s_slopLevel.bsp[n];
		}
	}
}

// ------------------------------------------------------------------ checkpoints

internal void Slop_WriteCheckpoint(s32 index, struct SlopV3 pos, float toFinish, s32 next, s32 back)
{
	struct CheckpointNode *n = &s_slopLevel.checkpoints[index];
	n->pos.x = Slop_ToS16(pos.x);
	n->pos.y = Slop_ToS16(pos.y);
	n->pos.z = Slop_ToS16(pos.z);
	n->distToFinish = (u16)(toFinish / 8.0f);
	n->nextIndex_forward = (u8)next;
	n->nextIndex_backward = (u8)back;
	n->nextIndex_left = 0xff;
	n->nextIndex_right = 0xff;
}

internal void Slop_BuildCheckpoints(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *main = &t->ribbon[0];
	s32 count = 0;
	for (s32 i = 0; i < t->mainSegments; i++)
	{
		// Upright pieces have no length, and go with the road before them.
		if (!main->row[i * 2 + 1].upright)
		{
			count++;
		}
		s_slopLevel.nodeOf[i] = (u8)(count - 1);
	}
	for (s32 i = 0; i < t->mainSegments; i++)
	{
		const struct SlopRow *row = &main->row[i * 2];
		const s32 n = s_slopLevel.nodeOf[i];
		if (!main->row[i * 2 + 1].upright)
		{
			Slop_WriteCheckpoint(n, row->center, t->mainLength - row->along, (n + 1) % count, (n + count - 1) % count);
			// Come back with room for a run-up when a hole is near.
			float back = row->along;
			for (s32 k = i; (k < t->mainSegments) && (main->row[k * 2].along - row->along < 2900.0f); k++)
			{
				if ((main->row[k * 2 + 1].pit != NULL) || Slop_HoleSegment(k))
				{
					back = SLOP_MIN(back, main->row[k * 2].along - 3300.0f);
				}
			}
			s32 k = i;
			// Not on the other side of the hole before that one, though.
			while ((k > 0) && ((main->row[k * 2].along > back) || main->row[k * 2 + 1].upright) &&
			       ((k < 3) || ((main->row[k * 2 - 5].pit == NULL) && (main->row[k * 2 - 3].pit == NULL))))
			{
				k--;
			}
			k = (back < row->along) ? k : i;
			// Nor in the round hole itself, which may be long: before it.
			if ((back < row->along) && Slop_HoleSegment(k))
			{
				while ((k > 0) && (main->row[k * 2].along > main->row[s_slopHole - SLOP_HOLE_ROWS].along - 1900.0f) && !main->row[k * 2 - 1].upright)
				{
					k--;
				}
			}
			// Nor right on the edge behind a hole: a kart that touches it gets no further.
			if ((k > 0) && main->row[k * 2 - 1].upright && (k + 1 < t->mainSegments) && !main->row[k * 2 + 3].upright && (main->row[k * 2 + 3].pit == NULL) &&
			    !Slop_HoleSegment(k + 1))
			{
				k++;
			}
			s_slopLevel.respawnOf[n] = s_slopLevel.nodeOf[k];
		}
	}
	s_slopLevel.mainCheckpoints = count;
	s32 next = count;
	for (s32 r = 1; r < t->ribbonCount; r++)
	{
		const struct SlopRibbon *b = &t->ribbon[r];
		if (!b->ownNodes)
		{
			continue;
		}
		const s32 segments = (b->rows - 1) / 2;
		const s32 out = b->leaves + b->width / 2, in = b->joins + b->width / 2;
		const s32 leaves = s_slopLevel.nodeOf[out], joins = s_slopLevel.nodeOf[in];
		const float from = t->mainLength - main->row[out * 2].along;
		const float to = t->mainLength - main->row[in * 2].along;
		s_slopLevel.branchNode[r] = next;
		for (s32 i = 0; i < segments; i++)
		{
			const float at = ((float)i + 0.5f) / (float)segments;
			Slop_WriteCheckpoint(next + i, b->row[i * 2 + 1].center, Slop_Lerp(from, to, at), (i + 1 < segments) ? next + i + 1 : joins,
			                     (i > 0) ? next + i - 1 : leaves);
			s_slopLevel.respawnOf[next + i] = (u8)(next + i);
		}
		s_slopLevel.checkpoints[leaves].nextIndex_left = (u8)next;
		s_slopLevel.checkpoints[joins].nextIndex_right = (u8)(next + segments - 1);
		next += segments;
	}
	s_slopLevel.checkpointCount = next;
}

// Where the mask puts down a kart whose last piece of road was this one.
s32 SlopCup_RespawnNode(s32 node)
{
	return ((node >= 0) && (node < s_slopLevel.checkpointCount)) ? s_slopLevel.respawnOf[node] : node;
}

// ------------------------------------------------------------------ AI lanes

#define SLOP_AI_SPEED   57.0f // units a frame
#define SLOP_AI_GRAVITY 3.5f

// How far along the lap each of a lane's frames is, in rows.
global_variable float s_slopLaneRow[SLOP_AI_LANES][SLOP_AI_MAX_FRAMES + 1];

internal void Slop_BuildLane(s32 lane)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopRibbon *r = &t->ribbon[0];
	local_persist struct SlopV3 at[SLOP_MAX_ROWS], smooth[SLOP_MAX_ROWS];
	local_persist b32 air[SLOP_MAX_ROWS];
	local_persist struct SlopV3 out[SLOP_AI_MAX_FRAMES + 1];
	float *row = s_slopLaneRow[lane];
	const s32 rows = r->rows;

	for (s32 i = 0; i < rows; i++)
	{
		at[i] = SlopCup_RoadPoint(r, i, SlopCup_Course()->laneSide(&r->row[i], lane));
		air[i] = false;
	}
	// Off every lip the lane flies as a kart would, down to the road again.
	for (s32 i = 1; i + 2 < rows; i += 2)
	{
		if (!r->row[i].upright || (at[i + 1].y > at[i - 1].y - 40.0f) || air[i - 1])
		{
			continue;
		}
		const struct SlopV3 lip = at[i - 1];
		const float start = r->row[i - 1].along;
		const float grade = (lip.y - at[i - 2].y) / SLOP_MAX(start - r->row[i - 2].along, 1.0f);
		for (s32 k = i; k < rows; k++)
		{
			const float frames = (r->row[k].along - start) / SLOP_AI_SPEED;
			const float y = lip.y + grade * (r->row[k].along - start) - 0.5f * SLOP_AI_GRAVITY * frames * frames;
			if ((y <= at[k].y) && (k > i + 1))
			{
				break;
			}
			at[k].y = SLOP_MAX(y, at[k].y);
			air[k] = true;
		}
	}
	for (s32 pass = 0; pass < 3; pass++)
	{
		for (s32 i = 0; i < rows; i++)
		{
			const s32 p = (i == 0) ? rows - 2 : i - 1, n = (i == rows - 1) ? 1 : i + 1;
			smooth[i] = Slop_Add(Slop_Mul(at[i], 0.5f), Slop_Mul(Slop_Add(at[p], at[n]), 0.25f));
			smooth[i].y = at[i].y;
		}
		memcpy(at, smooth, sizeof(struct SlopV3) * (size_t)rows);
	}

	float total = 0.0f;
	for (s32 i = 0; i + 1 < rows; i++)
	{
		total += Slop_Length(Slop_Sub(at[i + 1], at[i]));
	}
	const s32 frames = SLOP_MIN((s32)(total / SLOP_AI_STEP), SLOP_AI_MAX_FRAMES);
	const float step = total / (float)frames;
	s32 i = 0;
	float behind = 0.0f;
	for (s32 f = 0; f < frames; f++)
	{
		const float want = step * (float)f;
		float piece = Slop_Length(Slop_Sub(at[i + 1], at[i]));
		while ((behind + piece < want) && (i + 2 < rows))
		{
			behind += piece;
			i++;
			piece = Slop_Length(Slop_Sub(at[i + 1], at[i]));
		}
		const float part = Slop_Clamp((want - behind) / SLOP_MAX(piece, 1e-3f), 0.0f, 1.0f);
		out[f] = Slop_LerpV3(at[i], at[i + 1], part);
		row[f] = (float)i + part;
	}

	struct NavHeader *header = SlopCup_Alloc((u32)(sizeof(struct NavHeader) + sizeof(struct NavFrame) * (size_t)(frames + 1)));
	struct NavFrame *frame = NAVHEADER_GETFRAME(header);
	header->magicNumber = (s16)-0x1303;
	header->numPoints = (s16)frames;
	header->posY_firstNode = Slop_ToS16(out[0].y);
	for (s32 f = 0; f < frames; f++)
	{
		const struct SlopV3 next = out[(f + 1) % frames];
		const struct SlopV3 d = Slop_Sub(next, out[f]);
		const float flat = sqrtf(d.x * d.x + d.z * d.z);
		const s32 yaw = (s32)floorf(atan2f(d.x, d.z) * (4096.0f / 6.2831853f) + 0.5f) & 0xfff;
		const s32 slope = (s32)floorf(atan2f(d.y, flat) * (4096.0f / 6.2831853f) + 0.5f) & 0xfff;
		const s32 segment = SLOP_MIN((s32)row[f] / 2, t->mainSegments - 1);
		const enum SlopSide walls = (enum SlopSide)r->row[SLOP_MIN(segment * 2 + 1, rows - 1)].to.left;
		const b32 echo =
		    (walls == SLOP_SIDE_CAVE) || (walls == SLOP_SIDE_GULLET) || (walls == SLOP_SIDE_STOMACH) || (walls == SLOP_SIDE_HALL) || (walls == SLOP_SIDE_WORKS);
		const b32 flying = air[SLOP_MIN((s32)row[f] + 1, rows - 1)];
		const struct SlopRow *place = &r->row[SLOP_MIN(segment * 2 + 1, rows - 1)];
		frame[f].pos.x = Slop_ToS16(out[f].x);
		frame[f].pos.y = Slop_ToS16(out[f].y);
		frame[f].pos.z = Slop_ToS16(out[f].z);
		frame[f].rot[0] = 0;
		frame[f].rot[1] = (u8)(yaw >> 4);
		frame[f].rot[2] = 0;
		frame[f].rot[3] = (u8)(slope >> 4);
		frame[f].distToNextNavXYZ = Slop_ToS16(Slop_Length(d));
		frame[f].distToNextNavXZ = Slop_ToS16(flat);
		frame[f].flags = (s16)((flying ? TERRAIN_ASPHALT : SlopCup_LaneTerrain(place)) << 3);
		frame[f].flags |= (s16)(echo ? 0x2000 : 0);
		frame[f].flags |= (s16)(flying ? 0x4000 : 0);
		frame[f].pathChangeOpcode = 0;
		frame[f].goBackCount = s_slopLevel.nodeOf[segment];
		frame[f].specialBits = 0;
		// With a wheel on a boost pad they get what everybody gets.
		for (s32 k = 0; k < t->padCount; k++)
		{
			const struct SlopSpot pad = SlopCup_SpotAt(t->pad[k].node, t->pad[k].side);
			const struct SlopV3 away = Slop_Sub(out[f], pad.pos);
			if (!flying && (fabsf(Slop_Dot(away, pad.right)) < SLOP_PAD_HALF_WIDTH + SLOP_KART_HALF_WIDTH) &&
			    (fabsf(Slop_Dot(away, pad.forward)) < SLOP_PAD_HALF_LENGTH))
			{
				frame[f].flags |= 0x1;
			}
		}
	}
	// The frame past the end is read as "the next one" now and then.
	frame[frames] = frame[0];
	s_slopLevel.nav[lane] = header;
}

// Whether the way straight from one place to the other goes over the hole in the road, or
// through what stands in front of it.
internal b32 Slop_OverHole(struct SlopV3 from, struct SlopV3 to)
{
	enum
	{
		STEPS = 16
	};
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	if (s_slopHole < 0)
	{
		return false;
	}
	const struct SlopHole *hole = SlopCup_Course()->hole;
	const s32 first = s_slopHole - SLOP_HOLE_ROWS - ((hole->brink > 0) ? 4 : 0), last = s_slopHole + SLOP_HOLE_ROWS;
	const float reach = r->row[last].along - r->row[first].along + Slop_Length(Slop_Sub(to, from));
	if (Slop_Length(Slop_Sub(from, r->row[s_slopHole].center)) > reach)
	{
		return false;
	}
	for (s32 i = 0; i <= STEPS; i++)
	{
		const struct SlopV3 at = Slop_LerpV3(from, to, (float)i / STEPS);
		float nearest = 1e12f, off = 0.0f, open = 0.0f;
		for (s32 k = first - 2; k <= last + 2; k++)
		{
			const struct SlopRow *row = &r->row[k];
			const struct SlopV3 away = Slop_Sub(at, row->center);
			const float far = away.x * away.x + away.z * away.z;
			if (far < nearest)
			{
				const struct SlopV3 edge = SlopCup_Track()->pos[Slop_RowVertex(r, k, SLOP_SIDE_POINTS + 6)];
				nearest = far;
				off = fabsf(Slop_Dot(away, row->right));
				open = ((k >= first) && (k <= last)) ? (Slop_Dot(Slop_Sub(edge, row->center), row->right) + 2.0f * SLOP_KART_HALF_WIDTH) : 0.0f;
			}
		}
		if (off < open)
		{
			return true;
		}
	}
	return false;
}

// Where a computer driver stuck behind another one may go over to the next lane, and where
// in it that ends: a little further on, as nobody drives sideways. The lanes are not
// equally long, so what counts is the place on the road.
internal void Slop_BuildLaneChanges(void)
{
	const s32 none = SLOP_AI_LANES << 10; // no such lane: stay
	for (s32 lane = 0; lane < SLOP_AI_LANES; lane++)
	{
		const s32 other = (lane + 1) % SLOP_AI_LANES;
		struct NavFrame *frame = NAVHEADER_GETFRAME(s_slopLevel.nav[lane]);
		const struct NavFrame *there = NAVHEADER_GETFRAME(s_slopLevel.nav[other]);
		const s32 count = s_slopLevel.nav[lane]->numPoints, last = s_slopLevel.nav[other]->numPoints - 1;
		s32 beside = 0;
		for (s32 f = 0; f < count; f++)
		{
			while ((beside <= last) && (s_slopLaneRow[other][beside] < s_slopLaneRow[lane][f]))
			{
				beside++;
			}
			const s32 to = beside + SLOP_AI_CHANGE;
			b32 free = to <= last;
			for (s32 k = 0; free && (k <= SLOP_AI_CHANGE + 1); k++)
			{
				// Not before a jump, not in the air.
				free = ((frame[SLOP_MIN(f + k, count - 1)].flags & 0x4000) == 0) && ((there[SLOP_MIN(beside + k, last)].flags & 0x4000) == 0);
			}
			if (free)
			{
				const SVec3 *a = &frame[f].pos, *b = &there[to].pos;
				free = !Slop_OverHole(Slop_V3(a->x, a->y, a->z), Slop_V3(b->x, b->y, b->z));
			}
			frame[f].pathChangeOpcode = (s16)(free ? ((other << 10) | to) : none);
		}
	}
}

// ------------------------------------------------------------------ the sky

#define SLOP_SKY_COLUMNS 40
#define SLOP_SKY_ROWS    9
#define SLOP_SKY_RADIUS  12000.0f
#define SLOP_HILL_FOOT   -0.10f
#define SLOP_SKY_EARTH   -0.06f

internal struct SlopRgb Slop_SkyColor(const struct SlopDaylight *light, float around, float up)
{
	// Below the horizon it soon turns to earth. That is what shows through the
	// hairlines between two pieces of ground, where a bright sky would sparkle.
	struct SlopRgb c = Slop_Ramp(light->sky, SLOP_SKY_STEPS, Slop_Clamp((up + 0.16f) / 1.10f, 0.0f, 1.0f));
	c = Slop_Mix(c, light->sky[0], Slop_Clamp(up / SLOP_SKY_EARTH, 0.0f, 1.0f));
	// Streaks of cloud, lying flat.
	const float streak = Slop_Cloud(around, up * 0.9f + 0.2f, 5, 9, 3, 77);
	const float cloud = Slop_Step(0.50f, 0.74f, streak) * Slop_Step(0.02f, 0.16f, up) * (1.0f - Slop_Step(0.55f, 0.95f, up));
	return Slop_Mix(c, light->cloud, cloud * light->clouds);
}

internal void Slop_SkyVertex(struct ShortVertex *v, float angle, float up, struct SlopRgb c)
{
	const float flat = sqrtf(SLOP_MAX(1.0f - up * up, 0.0f));
	// The game's first eighth of the sky starts a quarter turn round.
	angle += 1.5707963f;
	v->Position.vx = Slop_ToS16(sinf(angle) * flat * SLOP_SKY_RADIUS);
	v->Position.vy = Slop_ToS16(up * SLOP_SKY_RADIUS);
	v->Position.vz = Slop_ToS16(cosf(angle) * flat * SLOP_SKY_RADIUS);
	v->Color.r = (u8)Slop_Clamp(c.r * 255.0f, 0.0f, 255.0f);
	v->Color.g = (u8)Slop_Clamp(c.g * 255.0f, 0.0f, 255.0f);
	v->Color.b = (u8)Slop_Clamp(c.b * 255.0f, 0.0f, 255.0f);
	v->Color.cd = 0x30;
}

// Far-off works: a long roof, and a tower with a chimney. Returns how many faces.
internal s32 Slop_SkyWorks(struct SkyboxFace *face, struct ShortVertex *verts, s32 base, float middle, float width, float height, float haze, s32 seed)
{
	const struct SlopDaylight *light = SlopCup_Course()->light;
	const struct SlopRgb air = Slop_SkyColor(light, 0.0f, 0.0f);
	const float roof = height * (0.34f + 0.25f * Slop_Hash(seed, 6, 96)), turned = (Slop_Hash(seed, 7, 97) < 0.5f) ? -1.0f : 1.0f;
	s32 count = 0;
	for (s32 half = 0; half < 2; half++)
	{
		local_persist const float wide[2][3] = {{1.0f, 1.0f, 0.93f}, {0.30f, 0.27f, 0.10f}};
		const float up[2][3] = {{SLOP_HILL_FOOT, roof * 0.8f, roof}, {SLOP_HILL_FOOT, height * 0.62f, height}};
		const float at = middle + ((half == 1) ? turned * width * (0.2f + 0.4f * Slop_Hash(seed, 8, 98)) : 0.0f);
		for (s32 k = 0; k < 3; k++)
		{
			const float w = width * wide[half][k];
			const struct SlopRgb own = Slop_Mix((half == 0) ? light->hillLit : light->hillDark, air, haze * 0.6f + ((k == 0) ? 0.45f : 0.0f));
			Slop_SkyVertex(&verts[base + half * 6 + k * 2 + 0], at - w, up[half][k], own);
			Slop_SkyVertex(&verts[base + half * 6 + k * 2 + 1], at + w, up[half][k], own);
		}
	}
	for (s32 k = 0; k < 4; k++)
	{
		// The tower first: what comes first ends up in front.
		const s32 a = base + ((k < 2) ? 6 : 0) + (k & 1) * 2, b = a + 2;
		face[count++] = (struct SkyboxFace){(u16)(b * 12), (u16)((b + 1) * 12), (u16)(a * 12), 0};
		face[count++] = (struct SkyboxFace){(u16)((b + 1) * 12), (u16)((a + 1) * 12), (u16)(a * 12), 0};
	}
	return count;
}

internal void Slop_BuildSky(void)
{
	local_persist const float ring[SLOP_SKY_ROWS] = {-0.75f, SLOP_SKY_EARTH, 0.0f, 0.12f, 0.25f, 0.40f, 0.58f, 0.80f, 1.0f};
	enum
	{
		PER = SLOP_SKY_COLUMNS / NUM_SKYBOX_SEGMENTS,
		HILLS = 4, // far-off shapes per segment, the last two further away
	};
	const struct SlopDaylight *light = SlopCup_Course()->light;
	const s32 domeVerts = (SLOP_SKY_COLUMNS + 1) * SLOP_SKY_ROWS;
	struct ShortVertex *verts = SlopCup_Alloc((u32)(domeVerts + NUM_SKYBOX_SEGMENTS * HILLS * 12) * sizeof(*verts));
	struct SlopRgb *kinds[SLOP_WEATHERS];
	for (s32 k = 0; k < SlopCup_Weathers(); k++)
	{
		kinds[k] = SlopCup_SkyRoom(k, domeVerts);
	}
	for (s32 y = 0; y < SLOP_SKY_ROWS; y++)
	{
		for (s32 x = 0; x <= SLOP_SKY_COLUMNS; x++)
		{
			const float around = (float)(x % SLOP_SKY_COLUMNS) / SLOP_SKY_COLUMNS;
			const s32 corner = y * (SLOP_SKY_COLUMNS + 1) + x;
			for (s32 k = 0; k < SlopCup_Weathers(); k++)
			{
				kinds[k][corner] = Slop_SkyColor(SlopCup_DaylightOf(k), around, ring[y]);
			}
			Slop_SkyVertex(&verts[corner], (float)x / SLOP_SKY_COLUMNS * 6.2831853f, ring[y], kinds[0][corner]);
		}
	}

	for (s32 s = 0; s < NUM_SKYBOX_SEGMENTS; s++)
	{
		struct SkyboxFace *face = SlopCup_Alloc((PER * (SLOP_SKY_ROWS - 1) * 2 + HILLS * 8) * sizeof(*face));
		s32 count = 0;
		s_slopLevel.sky.ptrFaces[s] = face;
		// What comes first ends up in front: mesas, the near ones over the far.
		for (s32 h = 0; (h < HILLS) && (light->hills > 0.0f); h++)
		{
			const b32 far = h >= HILLS - 2;
			const s32 seed = s * HILLS + h;
			const float place = far ? ((float)(h - (HILLS - 2)) + 0.25f) * 0.5f : ((float)h + 0.1f + 0.7f * Slop_Hash(seed, 1, 91)) / (HILLS - 2);
			const float middle = ((float)s + place) / NUM_SKYBOX_SEGMENTS * 6.2831853f;
			const float width = far ? 0.16f + 0.08f * Slop_Hash(seed, 2, 92) : 0.08f + 0.09f * Slop_Hash(seed, 2, 92);
			const float height = light->hills * (far ? 0.035f + 0.03f * Slop_Hash(seed, 3, 93) : 0.05f + 0.085f * Slop_Hash(seed, 3, 93));
			const float haze = far ? 0.55f : 0.0f, crest = (Slop_Hash(seed, 4, 94) - 0.5f) * 0.5f;
			const b32 sunRight = sinf(light->azimuth * 0.0174533f - middle) > 0.0f;
			if (light->works)
			{
				count += Slop_SkyWorks(&face[count], verts, domeVerts + seed * 12, middle, width * 0.72f, height * 1.25f, haze, seed);
				continue;
			}
			// Two faces, one of them in the light; scree up to a shoulder, then cliff.
			for (s32 half = 0; half < 2; half++)
			{
				local_persist const float reach[3] = {1.0f, 0.60f, 0.46f}, rise[3] = {0.0f, 0.50f, 1.0f};
				const s32 base = domeVerts + (seed * 2 + half) * 6;
				const float outer = (half == 0) ? -1.0f : 1.0f;
				const struct SlopRgb air = Slop_SkyColor(light, 0.0f, -0.02f);
				struct SlopRgb rock = ((half == 1) == sunRight) ? light->hillLit : light->hillDark;
				rock = Slop_Mix(rock, air, haze);
				for (s32 k = 0; k < 3; k++)
				{
					const float up = Slop_Lerp(SLOP_HILL_FOOT, height * ((k == 2) ? (1.0f + 0.10f * outer * crest) : 1.0f), rise[k]);
					const struct SlopRgb c = (k == 0) ? Slop_SkyColor(light, 0.0f, SLOP_HILL_FOOT) : ((k == 1) ? Slop_Mix(rock, air, 0.25f) : rock);
					const float edge = middle + outer * width * (reach[k] + 0.10f * (Slop_Hash(seed, k * 2 + half, 95) - 0.5f)),
					            ridge = middle + width * crest * (1.0f - 0.35f * (float)k);
					Slop_SkyVertex(&verts[base + k * 2 + 0], (half == 0) ? edge : ridge, up, c);
					Slop_SkyVertex(&verts[base + k * 2 + 1], (half == 0) ? ridge : edge, up, c);
				}
				for (s32 k = 0; k < 2; k++)
				{
					const s32 a = base + k * 2, b = a + 2;
					face[count++] = (struct SkyboxFace){(u16)(b * 12), (u16)((b + 1) * 12), (u16)(a * 12), 0};
					face[count++] = (struct SkyboxFace){(u16)((b + 1) * 12), (u16)((a + 1) * 12), (u16)(a * 12), 0};
				}
			}
		}
		for (s32 x = s * PER; x < (s + 1) * PER; x++)
		{
			for (s32 y = 0; y + 1 < SLOP_SKY_ROWS; y++)
			{
				const s32 a = y * (SLOP_SKY_COLUMNS + 1) + x, b = a + SLOP_SKY_COLUMNS + 1;
				face[count++] = (struct SkyboxFace){(u16)(b * 12), (u16)((b + 1) * 12), (u16)(a * 12), 0};
				face[count++] = (struct SkyboxFace){(u16)((b + 1) * 12), (u16)((a + 1) * 12), (u16)(a * 12), 0};
			}
		}
		s_slopLevel.sky.numFaces[s] = (s16)count;
	}
	s_slopLevel.sky.ptrVertex = verts;
	s_slopLevel.sky.numVertex = domeVerts + NUM_SKYBOX_SEGMENTS * HILLS * 12;
}

internal void Slop_PlaceItems(void);

// ------------------------------------------------------------------ all of it

b32 SlopCup_BuildLevelData(void)
{
	struct SlopTrack *t = SlopCup_Track();
	memset(&s_slopLevel, 0, sizeof(s_slopLevel));

	// Stretches of two segments: what you see changes at their borders.
	for (s32 r = 0; r < t->ribbonCount; r++)
	{
		const s32 segments = (t->ribbon[r].rows - 1) / 2;
		s_slopLevel.branchCluster[r] = s_slopLevel.clusterCount;
		for (s32 s = 0; s < segments; s += 2)
		{
			if (s_slopLevel.clusterCount >= SLOP_MAX_CLUSTERS)
			{
				Platform_LogError("[Slop Cup] Too many stretches of road\n");
				return false;
			}
			s_slopLevel.cluster[s_slopLevel.clusterCount++] = (struct SlopCluster){&t->ribbon[r], s};
		}
	}
	Slop_BuildCheckpoints();
	if (s_slopLevel.checkpointCount > 254)
	{
		Platform_LogError("[Slop Cup] %d checkpoints, 254 is the most\n", s_slopLevel.checkpointCount);
		return false;
	}
	for (s32 i = 0; i < t->blockCount; i++)
	{
		struct SlopBlock *b = &t->block[i];
		if (b->ribbon > 0)
		{
			b->cluster = (u8)(s_slopLevel.branchCluster[b->ribbon] + b->segment / 2);
		}
		else
		{
			b->cluster = (u8)(b->segment / 2);
		}
		s_slopLevel.order[i] = i;
	}

	s_slopLevel.verts = SlopCup_Alloc((u32)t->vertCount * sizeof(struct LevVertex));
	s_slopLevel.quads = SlopCup_Alloc((u32)t->blockCount * sizeof(struct QuadBlock));
	s_slopLevel.bsp = SlopCup_Alloc(SLOP_MAX_NODES * sizeof(struct BSP));
	s_slopLevel.pvs = SlopCup_Alloc((u32)s_slopLevel.clusterCount * sizeof(struct PVS));
	for (s32 i = 0; i < t->vertCount; i++)
	{
		Slop_WriteVertexPos(i);
	}

	qsort(s_slopLevel.order, (size_t)t->blockCount, sizeof(s32), Slop_CompareGroups);
	for (s32 first = 0; first < t->blockCount;)
	{
		s32 end = first + 1;
		while ((end < t->blockCount) && (Slop_BlockGroup(&t->block[s_slopLevel.order[end]]) == Slop_BlockGroup(&t->block[s_slopLevel.order[first]])))
		{
			end++;
		}
		Slop_SplitLeaf(first, end - first);
		first = end;
	}
	if (s_slopLevel.leafCount >= SLOP_MAX_LEAVES)
	{
		Platform_LogError("[Slop Cup] The track is in too many pieces\n");
		return false;
	}
	for (s32 i = 0; i < t->blockCount; i++)
	{
		Slop_WriteQuad(i, s_slopLevel.order[i]);
	}
	for (s32 i = 0; i < s_slopLevel.leafCount; i++)
	{
		s_slopLeafBox[i] = Slop_LeafBox(i);
		s_slopLevel.leafOrder[i] = i;
	}
	Slop_PlaceItems();
	Slop_BuildTree(0, s_slopLevel.leafCount);

	s_slopLevel.mesh.numQuadBlock = t->blockCount;
	s_slopLevel.mesh.numVertex = t->vertCount;
	s_slopLevel.mesh.ptrQuadBlockArray = s_slopLevel.quads;
	s_slopLevel.mesh.ptrVertexArray = s_slopLevel.verts;
	s_slopLevel.mesh.bspRoot = s_slopLevel.bsp;
	s_slopLevel.mesh.numBspNodes = s_slopLevel.nodeCount;

	Slop_BuildVisibility();
	for (s32 lane = 0; lane < SLOP_AI_LANES; lane++)
	{
		Slop_BuildLane(lane);
	}
	Slop_BuildLaneChanges();
	Slop_BuildSky();
	Slop_BuildRipples();
	SlopCup_SetWeather(0.0f);
	SlopCup_CalmLiquids();
	return true;
}

// Puts the track in the loaded level's place. Models, icons and sounds stay the donor's.
void SlopCup_WriteLevel(struct Level *lev)
{
	const struct SlopTrack *t = SlopCup_Track();
	SlopCup_Borrow(lev);
	lev->ptr_mesh_info = &s_slopLevel.mesh;
	lev->ptr_skybox = &s_slopLevel.sky;
	lev->ptr_anim_tex = SlopCup_AnimationList();
	lev->numWaterVertices = 0; // what it would do to them, Slop_RollLiquids does
	lev->ptr_tex_waterEnvMap = SlopCup_ShinePicture();
	lev->numSCVert = t->rippleCount;
	lev->ptrSCVert = s_slopLevel.ripples;
	lev->visSCVertSrc = s_slopLevel.ripplesSeen;
	lev->visMem = &s_slopLevel.visMem;
	lev->numSpawnType2 = 0;
	lev->ptrSpawnType2 = NULL;
	lev->numSpawnType2_PosRot = 0;
	lev->ptrSpawnType2_PosRot = NULL;
	lev->cnt_restart_points = s_slopLevel.checkpointCount;
	lev->ptr_restart_points = s_slopLevel.checkpoints;
	lev->LevNavTable = s_slopLevel.nav;
	lev->stars.numStars = 0;
	lev->rainBuffer.numParticles_max = 0;

	SlopCup_WriteMap(&s_slopLevel.map);
	s_slopLevel.spawn1.head.count = 1;
	s_slopLevel.spawn1.pointers[0] = &s_slopLevel.map;
	lev->ptrSpawnType1 = &s_slopLevel.spawn1.head;

	// Two rows of four behind the line, the front row a little staggered.
	const struct SlopRibbon *r = &t->ribbon[0];
	for (s32 i = 0; i < 8; i++)
	{
		const float side = ((float)(i % 4) - 1.5f) * 0.42f;
		const float back = 300.0f + (float)(i / 4) * 330.0f + (float)(i % 4) * 46.0f;
		const float rowsBack = back / (t->mainLength / (float)(r->rows - 1));
		const float at = (float)(r->rows - 1) - rowsBack;
		const struct SlopRow *row = &r->row[(s32)at];
		const struct SlopV3 a = SlopCup_RoadPoint(r, (s32)at, side), b = SlopCup_RoadPoint(r, (s32)at + 1, side);
		const struct SlopV3 p = Slop_LerpV3(a, b, at - floorf(at));
		lev->DriverSpawn[i].pos.x = Slop_ToS16(p.x);
		lev->DriverSpawn[i].pos.y = Slop_ToS16(p.y);
		lev->DriverSpawn[i].pos.z = Slop_ToS16(p.z);
		lev->DriverSpawn[i].rot.x = 0;
		lev->DriverSpawn[i].rot.y = (s16)((s32)floorf(atan2f(row->forward.x, row->forward.z) * (4096.0f / 6.2831853f) + 0.5f) - 0x400);
		lev->DriverSpawn[i].rot.z = 0;
	}

	SlopCup_WeatherFor(lev);
}

// ------------------------------------------------------------------ the shutter

// How far up it is, 0 shut to 1 open.
// Tips go over as far as told, middles a third of it.
void SlopCup_BendTuft(struct SlopTuft *tuft)
{
	struct SlopTrack *t = SlopCup_Track();
	const float drop = SLOP_MIN((tuft->bend[0] * tuft->bend[0] + tuft->bend[1] * tuft->bend[1]) / (tuft->height * 1.6f), tuft->height * 0.6f);
	for (s32 i = 0; i < 6; i++)
	{
		const float share = (i < 3) ? 1.0f : 0.34f;
		t->pos[tuft->firstVertex + i] = Slop_Add(tuft->rest[i], Slop_V3(tuft->bend[0] * share, -drop * share, tuft->bend[1] * share));
		Slop_WriteVertexPos(tuft->firstVertex + i);
	}
}

void SlopCup_MoveShutter(float open)
{
	struct SlopTrack *t = SlopCup_Track();
	const struct SlopShutter *s = &t->shutter;
	const float top = s->baseY[0];
	for (s32 i = 0; i < s->vertCount; i++)
	{
		const u16 v = s->verts[i];
		t->pos[v].y = Slop_Lerp(s->baseY[i], top - 24.0f * (float)(i / (s->vertCount / 3)), open);
		Slop_WriteVertexPos(v);
	}
	for (s32 i = 0; i < s->blocks; i++)
	{
		struct QuadBlock *q = &s_slopLevel.quads[s_slopLevel.newIndex[s->firstBlock + i]];
		q->quadFlags = (open > 0.45f) ? 0 : t->block[s->firstBlock + i].quadFlags;
		Slop_WriteCollision(q);
	}
}

#endif
