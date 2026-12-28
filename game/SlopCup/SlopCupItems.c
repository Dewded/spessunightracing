#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: what comes from the disc. The stock level loaded underneath lends
// its start banner, its crates and fruit with their hitboxes, and the moving
// picture on its boost pads. Whatever it does not have is left out, or painted
// by us. Nothing of it is kept: all this runs again each time a race loads.

#if defined(CTR_NATIVE)

enum SlopItemKind
{
	SLOP_ITEM_WEAPON,
	SLOP_ITEM_FRUIT_CRATE,
	SLOP_ITEM_FRUIT,
	SLOP_ITEM_BANNER,
	SLOP_ITEM_KINDS,
};

struct SlopItemPlan
{
	u8 kind;
	u8 ribbon; // 0 the main road, by control node; else a side road, by how far along (0 to 1)
	float at, side;
	s16 lift;
};

global_variable const struct SlopItemPlan s_slopItemPlan[] = {
    // Weapons: in the yard, on the bend before the beak, in the stomach, in the cave.
    {SLOP_ITEM_WEAPON, 0, 3.45f, -0.60f, 0},
    {SLOP_ITEM_WEAPON, 0, 3.45f, -0.20f, 0},
    {SLOP_ITEM_WEAPON, 0, 3.45f, 0.20f, 0},
    {SLOP_ITEM_WEAPON, 0, 3.45f, 0.60f, 0},
    {SLOP_ITEM_WEAPON, 0, 13.60f, -0.60f, 0},
    {SLOP_ITEM_WEAPON, 0, 13.60f, -0.20f, 0},
    {SLOP_ITEM_WEAPON, 0, 13.60f, 0.20f, 0},
    {SLOP_ITEM_WEAPON, 0, 13.60f, 0.60f, 0},
    {SLOP_ITEM_WEAPON, 0, 22.75f, -0.60f, 0},
    {SLOP_ITEM_WEAPON, 0, 22.75f, -0.20f, 0},
    {SLOP_ITEM_WEAPON, 0, 22.75f, 0.20f, 0},
    {SLOP_ITEM_WEAPON, 0, 22.75f, 0.60f, 0},
    {SLOP_ITEM_WEAPON, 0, 33.15f, -0.45f, 0},
    {SLOP_ITEM_WEAPON, 0, 33.15f, 0.00f, 0},
    {SLOP_ITEM_WEAPON, 0, 33.15f, 0.45f, 0},
    // Fruit crates reward the back door, the leap and the tall grass.
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.38f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 1, 0.72f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 2, 0.76f, 0.0f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 3, 0.35f, -0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 3, 0.62f, 0.35f, 0},
    {SLOP_ITEM_FRUIT_CRATE, 0, 20.55f, -0.78f, 0},
    // Loose fruit shows the line, and hangs over some of the holes.
    {SLOP_ITEM_FRUIT, 0, 1.25f, 0.50f, 0},
    {SLOP_ITEM_FRUIT, 0, 1.33f, 0.50f, 0},
    {SLOP_ITEM_FRUIT, 0, 1.41f, 0.50f, 0},
    {SLOP_ITEM_FRUIT, 0, 12.70f, 0.45f, 0},
    {SLOP_ITEM_FRUIT, 0, 12.85f, 0.48f, 0},
    {SLOP_ITEM_FRUIT, 0, 13.00f, 0.50f, 0},
    {SLOP_ITEM_FRUIT, 0, 16.62f, -0.30f, 0},
    {SLOP_ITEM_FRUIT, 0, 16.62f, 0.00f, 0},
    {SLOP_ITEM_FRUIT, 0, 16.62f, 0.30f, 0},
    {SLOP_ITEM_FRUIT, 0, 27.35f, -0.55f, 0},
    {SLOP_ITEM_FRUIT, 0, 27.55f, -0.55f, 0},
    {SLOP_ITEM_FRUIT, 0, 27.75f, -0.55f, 0},
    {SLOP_ITEM_FRUIT, 0, 31.05f, 0.40f, 0},
    {SLOP_ITEM_FRUIT, 0, 31.20f, 0.44f, 0},
    {SLOP_ITEM_FRUIT, 0, 31.35f, 0.48f, 0},
    {SLOP_ITEM_BANNER, 0, SLOP_BANNER_NODE, 0.0f, 0},
};

#define SLOP_ITEMS       ((s32)len(s_slopItemPlan))
#define SLOP_ITEM_REACH  150 // room around an item in its leaf of the box tree
#define SLOP_ITEM_HEIGHT 330

global_variable struct
{
	struct
	{
		struct SlopV3 pos;
		float heading; // of the road there, in radians, from +z towards +x
		s32 leaf;
	} place[len(s_slopItemPlan)];
	struct InstDef *def;
	s32 defCount;
	s32 planOf[len(s_slopItemPlan)];
	struct InstDef **all;                      // every one, closed by an empty entry
	struct Instance **seen[SLOP_MAX_CLUSTERS]; // the ones in sight of each stretch of road
	struct BSP *hitbox;
} s_slopItems;

// What the donor lends.
struct SlopLoan
{
	struct InstDef def;
	struct BSP hitbox;
	b32 found, hasHitbox;
	float lift; // how far above the ground it stands there
};

// ------------------------------------------------------------------ places, once the pieces are in leaves

// The leaf of the piece of road at a point; -1 when there is no road.
internal s32 Slop_LeafUnder(s32 ribbon, s32 row, struct SlopV3 p)
{
	const struct SlopTrack *t = SlopCup_Track();
	s32 best = -1;
	float nearest = 1e30f;
	for (s32 k = 0; k < t->blockCount; k++)
	{
		const struct SlopBlock *b = &t->block[k];
		if ((b->ribbon != ribbon) || ((b->quadFlags & QUADBLOCK_FLAG_GROUND) == 0) || (b->segment != row / 2))
		{
			continue;
		}
		const float d = Slop_Length(Slop_Sub(Slop_BlockMiddle(b), p));
		if (d < nearest)
		{
			nearest = d;
			best = s_slopLevel.newIndex[k];
		}
	}
	for (s32 leaf = 0; (leaf < s_slopLevel.leafCount) && (best >= 0); leaf++)
	{
		if ((best >= s_slopLevel.leafFirst[leaf]) && (best < s_slopLevel.leafFirst[leaf] + s_slopLevel.leafCountOf[leaf]))
		{
			return leaf;
		}
	}
	return -1;
}

internal void Slop_PlaceItems(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	for (s32 i = 0; i < SLOP_ITEMS; i++)
	{
		const struct SlopItemPlan *plan = &s_slopItemPlan[i];
		const struct SlopRibbon *r = &t->ribbon[plan->ribbon];
		const float at = (plan->ribbon == 0) ? SlopCup_NodeToRow(plan->at) : plan->at * (float)(r->rows - 1);
		const s32 row = SLOP_MIN((s32)at, r->rows - 2);
		struct SlopV3 p = Slop_LerpV3(SlopCup_RoadPoint(r, row, plan->side), SlopCup_RoadPoint(r, row + 1, plan->side), at - (float)row);
		p.y += (float)plan->lift;
		s_slopItems.place[i].pos = p;
		s_slopItems.place[i].heading = atan2f(r->row[row].forward.x, r->row[row].forward.z);

		const s32 leaf = Slop_LeafUnder(plan->ribbon, row, p);
		s_slopItems.place[i].leaf = leaf;
		if (leaf >= 0)
		{
			struct BoundingBox box;
			box.min.x = Slop_ToS16(p.x - SLOP_ITEM_REACH);
			box.min.y = Slop_ToS16(p.y);
			box.min.z = Slop_ToS16(p.z - SLOP_ITEM_REACH);
			box.max.x = Slop_ToS16(p.x + SLOP_ITEM_REACH);
			box.max.y = Slop_ToS16(p.y + SLOP_ITEM_HEIGHT);
			box.max.z = Slop_ToS16(p.z + SLOP_ITEM_REACH);
			Slop_JoinBox(&s_slopLeafBox[leaf], &box);
		}
	}
	s_slopItems.def = SlopCup_Alloc((u32)SLOP_ITEMS * sizeof(*s_slopItems.def));
	s_slopItems.all = SlopCup_Alloc((u32)(SLOP_ITEMS + 1) * sizeof(*s_slopItems.all));
	// Each leaf's run of hitboxes is closed by an empty one.
	s_slopItems.hitbox = SlopCup_Alloc((u32)(SLOP_ITEMS * 2) * sizeof(*s_slopItems.hitbox));
	for (s32 c = 0; c < s_slopLevel.clusterCount; c++)
	{
		s_slopItems.seen[c] = SlopCup_Alloc((u32)(SLOP_ITEMS + 1) * sizeof(*s_slopItems.seen[c]));
	}
}

// ------------------------------------------------------------------ looking through the donor

typedef void (*SlopQuadVisit)(void *context, const struct mesh_info *mesh, const struct QuadBlock *quad);

internal b32 Slop_GuestQuadFits(const struct mesh_info *mesh, const struct QuadBlock *q)
{
	for (s32 k = 0; k < 9; k++)
	{
		if ((s32)q->index[k] >= mesh->numVertex)
		{
			return false;
		}
	}
	return true;
}

// Height of the donor's ground under (or a little above) a point; false when there is none.
internal b32 Slop_GuestGround(const struct mesh_info *mesh, struct SlopV3 p, float *height)
{
	b32 found = false;
	for (s32 i = 0; i < mesh->numQuadBlock; i++)
	{
		const struct QuadBlock *q = &mesh->ptrQuadBlockArray[i];
		if (((q->quadFlags & QUADBLOCK_FLAG_GROUND) == 0) || (p.x < (float)q->bbox.min.x) || (p.x > (float)q->bbox.max.x) || (p.z < (float)q->bbox.min.z) ||
		    (p.z > (float)q->bbox.max.z) || !Slop_GuestQuadFits(mesh, q))
		{
			continue;
		}
		for (s32 half = 0; half < 2; half++)
		{
			local_persist const u8 corners[2][3] = {{0, 1, 2}, {1, 3, 2}};
			struct SlopV3 c[3];
			for (s32 k = 0; k < 3; k++)
			{
				const SVec3 *v = &mesh->ptrVertexArray[q->index[corners[half][k]]].pos;
				c[k] = Slop_V3((float)v->x, (float)v->y, (float)v->z);
			}
			const float area = (c[1].x - c[0].x) * (c[2].z - c[0].z) - (c[2].x - c[0].x) * (c[1].z - c[0].z);
			if (fabsf(area) < 1.0f)
			{
				continue;
			}
			const float u = ((p.x - c[0].x) * (c[2].z - c[0].z) - (c[2].x - c[0].x) * (p.z - c[0].z)) / area;
			const float v = ((c[1].x - c[0].x) * (p.z - c[0].z) - (p.x - c[0].x) * (c[1].z - c[0].z)) / area;
			if ((u < -0.01f) || (v < -0.01f) || (u + v > 1.01f))
			{
				continue;
			}
			const float y = c[0].y + u * (c[1].y - c[0].y) + v * (c[2].y - c[0].y);
			if ((y < p.y + 120.0f) && (!found || (y > *height)))
			{
				*height = y;
				found = true;
			}
		}
	}
	return found;
}

internal const struct BSP *Slop_GuestHitbox(const struct mesh_info *mesh, const struct InstDef *def)
{
	for (s32 i = 0; i < mesh->numBspNodes; i++)
	{
		const struct BSP *node = &mesh->bspRoot[i];
		if (((node->flag & BSP_NODE_FLAG_LEAF) == 0) || (node->data.leaf.bspHitboxArray == NULL))
		{
			continue;
		}
		for (const struct BSP *h = node->data.leaf.bspHitboxArray; *(const u32 CTR_MAY_ALIAS *)h != 0; h++)
		{
			if (((h->flag & BSP_HITBOX_COLLIDABLE) != 0) && (h->data.hitbox.instDef == def))
			{
				return h;
			}
		}
	}
	return NULL;
}

internal void Slop_BorrowItems(const struct Level *lev, struct SlopLoan *loans)
{
	local_persist const s16 models[SLOP_ITEM_KINDS] = {PU_RANDOM_CRATE, PU_FRUIT_CRATE, PU_WUMPA_FRUIT, STATIC_STARTBANNERWAVE};
	memset(loans, 0, sizeof(*loans) * SLOP_ITEM_KINDS);
	for (s32 i = 0; (i < (s32)lev->numInstances) && (lev->ptrInstDefs != NULL); i++)
	{
		const struct InstDef *def = &lev->ptrInstDefs[i];
		for (s32 kind = 0; kind < SLOP_ITEM_KINDS; kind++)
		{
			struct SlopLoan *loan = &loans[kind];
			if ((def->model == NULL) || (def->model->id != models[kind]) || loan->hasHitbox)
			{
				continue;
			}
			// One that can be hit is the better example.
			const struct BSP *hitbox = Slop_GuestHitbox(lev->ptr_mesh_info, def);
			if (loan->found && (hitbox == NULL))
			{
				continue;
			}
			loan->def = *def;
			loan->found = true;
			loan->hasHitbox = hitbox != NULL;
			if (hitbox != NULL)
			{
				loan->hitbox = *hitbox;
			}
			float ground = 0.0f;
			loan->lift = Slop_GuestGround(lev->ptr_mesh_info, Slop_V3((float)def->pos.x, (float)def->pos.y, (float)def->pos.z), &ground)
			                 ? Slop_Clamp((float)def->pos.y - ground, -60.0f, 200.0f)
			                 : 0.0f;
		}
	}
}

// ------------------------------------------------------------------ crates, fruit, banner

// How far a model's first detail level reaches, in its own units. Only for models that stand still.
internal b32 Slop_ModelBounds(const struct Model *model, struct SlopV3 *lo, struct SlopV3 *hi)
{
	const struct ModelHeader *mh = model->headers;
	if ((model->numHeaders < 1) || (mh == NULL) || (mh->ptrFrameData == NULL) || (mh->ptrCommandList == 0))
	{
		return false;
	}
	s32 count = 0;
	for (const u32 *cmd = (const u32 *)mh->ptrCommandList + 1; (*cmd != 0xffffffffu) && (count < 4096); cmd++)
	{
		count += (((*cmd & 0xffff0000u) != 0) && ((*cmd & 0x04000000u) == 0)) ? 1 : 0;
	}
	const struct ModelFrame *frame = (const struct ModelFrame *)mh->ptrFrameData;
	const u8 *v = (const u8 *)frame + frame->vertexOffset;
	*lo = Slop_V3(1e9f, 1e9f, 1e9f);
	*hi = Slop_V3(-1e9f, -1e9f, -1e9f);
	for (s32 i = 0; i < count; i++, v += 3)
	{
		// Stored as x, then depth, then height.
		const struct SlopV3 p = {(float)(((s32)v[0] + frame->pos.x) * mh->scale.x) / 4096.0f, (float)(((s32)v[2] + frame->pos.y) * mh->scale.y) / 4096.0f,
		                         (float)(((s32)v[1] + frame->pos.z) * mh->scale.z) / 4096.0f};
		*lo = Slop_Min3(*lo, p);
		*hi = Slop_Max3(*hi, p);
	}
	return (count > 0) && (hi->x - lo->x > 1.0f) && (hi->y - lo->y > 1.0f);
}

#define SLOP_BANNER_TOP    800.0f
#define SLOP_BANNER_HEIGHT 420.0f

// Hangs the disc's banner between our poles, as wide as our road.
internal b32 Slop_HangBanner(struct InstDef *def, const struct SlopV3 pos, float heading, s32 donorHeading, float half)
{
	struct SlopV3 lo, hi;
	const struct Model *model = GAME_TRACKER->modelPtr[STATIC_STARTBANNERWAVE];
	if (!Slop_ModelBounds((model != NULL) ? model : def->model, &lo, &hi))
	{
		return false;
	}
	const float scale[3] = {(float)def->scale.x / 4096.0f, (float)def->scale.y / 4096.0f, (float)def->scale.z / 4096.0f};
	const float wide = (hi.x - lo.x) * scale[0], tall = (hi.y - lo.y) * scale[1];
	const float grow = (half * 2.0f + 40.0f) / wide;
	const float growUp = SLOP_MIN(grow, SLOP_BANNER_HEIGHT / tall);
	if ((grow < 0.05f) || (grow > 7.0f) || (scale[0] * grow > 7.9f) || (scale[2] * grow > 7.9f))
	{
		return false;
	}
	def->scale.x = Slop_ToS16(scale[0] * grow * 4096.0f);
	def->scale.y = Slop_ToS16(scale[1] * growUp * 4096.0f);
	def->scale.z = Slop_ToS16(scale[2] * SLOP_MIN(grow, 1.5f) * 4096.0f);
	// It faces the grid the same way it does at home, squared up to the line.
	const s32 turn = ((((s32)def->rot.y - donorHeading) + 0x200) & 0xc00);
	def->rot.x = 0;
	def->rot.y = (s16)(((s32)floorf(heading * (4096.0f / 6.2831853f) + 0.5f) + turn) & 0xfff);
	def->rot.z = 0;
	MATRIX m;
	ConvertRotToMatrix(&m, &def->rot);
	const struct SlopV3 c = {(lo.x + hi.x) * 0.5f * scale[0] * grow, 0.0f, (lo.z + hi.z) * 0.5f * (float)def->scale.z / 4096.0f};
	def->pos.x = Slop_ToS16(pos.x - ((float)m.m[0][0] * c.x + (float)m.m[0][2] * c.z) / 4096.0f);
	def->pos.y = Slop_ToS16(pos.y + SLOP_BANNER_TOP - hi.y * scale[1] * growUp);
	def->pos.z = Slop_ToS16(pos.z - ((float)m.m[2][0] * c.x + (float)m.m[2][2] * c.z) / 4096.0f);
	return true;
}

internal void Slop_ShowPaintedBanner(b32 show)
{
	struct SlopTrack *t = SlopCup_Track();
	for (s32 i = t->bannerVertex; i < t->bannerVertex + t->bannerVertices; i++)
	{
		Slop_WriteVertexPos(i);
		if (!show)
		{
			s_slopLevel.verts[i].pos = s_slopLevel.verts[t->bannerVertex].pos;
		}
	}
}

internal void Slop_SetOutItems(struct Level *lev, const struct SlopLoan *loans, s32 donorHeading)
{
	const struct SlopTrack *t = SlopCup_Track();
	s_slopItems.defCount = 0;
	Slop_ShowPaintedBanner(true);
	for (s32 i = 0; i < SLOP_ITEMS; i++)
	{
		const struct SlopItemPlan *plan = &s_slopItemPlan[i];
		const struct SlopLoan *loan = &loans[plan->kind];
		struct InstDef *def = &s_slopItems.def[s_slopItems.defCount];
		if (!loan->found || (s_slopItems.place[i].leaf < 0))
		{
			continue;
		}
		*def = loan->def;
		def->ptrInstance = NULL;
		const struct SlopV3 p = s_slopItems.place[i].pos;
		if (plan->kind == SLOP_ITEM_BANNER)
		{
			if (!Slop_HangBanner(def, p, s_slopItems.place[i].heading, donorHeading, SlopCup_SpotAt(plan->at, 0.0f).half))
			{
				Platform_LogWarn("[Slop Cup] The disc's banner has an unknown shape; hanging a painted one\n");
				continue;
			}
			Slop_ShowPaintedBanner(false);
		}
		else
		{
			def->pos.x = Slop_ToS16(p.x);
			def->pos.y = Slop_ToS16(p.y + loan->lift);
			def->pos.z = Slop_ToS16(p.z);
			def->rot.y = (s16)((s32)floorf(s_slopItems.place[i].heading * (4096.0f / 6.2831853f) + 0.5f) & 0xfff);
		}
		s_slopItems.planOf[s_slopItems.defCount++] = i;
	}
	for (s32 i = 0; i < s_slopItems.defCount; i++)
	{
		s_slopItems.all[i] = &s_slopItems.def[i];
	}
	s_slopItems.all[s_slopItems.defCount] = NULL;

	// Hitboxes, a run for each leaf that has some.
	s32 used = 0;
	memset(s_slopItems.hitbox, 0, (size_t)(SLOP_ITEMS * 2) * sizeof(*s_slopItems.hitbox));
	for (s32 leaf = 0; leaf < s_slopLevel.leafCount; leaf++)
	{
		const s32 first = used;
		for (s32 i = 0; i < s_slopItems.defCount; i++)
		{
			const s32 planned = s_slopItems.planOf[i];
			const struct SlopLoan *loan = &loans[s_slopItemPlan[planned].kind];
			if (!loan->hasHitbox || (s_slopItems.place[planned].leaf != leaf) || (s_slopItemPlan[planned].kind == SLOP_ITEM_BANNER))
			{
				continue;
			}
			struct BSP *h = &s_slopItems.hitbox[used++];
			const SVec3 *from = &loan->def.pos, *to = &s_slopItems.def[i].pos;
			const s16 move[3] = {(s16)(to->x - from->x), (s16)(to->y - from->y), (s16)(to->z - from->z)};
			*h = loan->hitbox;
			h->id = (s16)(used - 1);
			h->box.min.x = (s16)(h->box.min.x + move[0]);
			h->box.max.x = (s16)(h->box.max.x + move[0]);
			h->box.min.y = (s16)(h->box.min.y + move[1]);
			h->box.max.y = (s16)(h->box.max.y + move[1]);
			h->box.min.z = (s16)(h->box.min.z + move[2]);
			h->box.max.z = (s16)(h->box.max.z + move[2]);
			h->data.hitbox.center.x = (s16)(h->data.hitbox.center.x + move[0]);
			h->data.hitbox.center.y = (s16)(h->data.hitbox.center.y + move[1]);
			h->data.hitbox.center.z = (s16)(h->data.hitbox.center.z + move[2]);
			h->data.hitbox.instDef = &s_slopItems.def[i];
		}
		s_slopLevel.bsp[s_slopLevel.leafNode[leaf]].data.leaf.bspHitboxArray = (used > first) ? &s_slopItems.hitbox[first] : NULL;
		used += (used > first) ? 1 : 0;
	}

	// What is drawn from where.
	for (s32 c = 0; c < s_slopLevel.clusterCount; c++)
	{
		const u32 *bits = (const u32 *)s_slopLevel.pvs[c].visLeafSrc;
		s32 count = 0;
		for (s32 i = 0; i < s_slopItems.defCount; i++)
		{
			const s32 node = s_slopLevel.leafNode[s_slopItems.place[s_slopItems.planOf[i]].leaf];
			if (((bits[node >> 5] << (node & 31)) & 0x80000000u) != 0)
			{
				s_slopItems.seen[c][count++] = (struct Instance *)(void *)&s_slopItems.def[i];
			}
		}
		s_slopItems.seen[c][count] = NULL;
		s_slopLevel.pvs[c].visInstSrc = s_slopItems.seen[c];
	}
	lev->ptrInstDefs = s_slopItems.def;
	lev->numInstances = (u32)s_slopItems.defCount;
	lev->ptrInstDefPtrArray = s_slopItems.all;
	(void)t;
}

// The game swaps these lists between definitions and instances, in place: once
// for each list here, where stock levels do it once for each piece of track.
void SlopCup_SwapInstanceLists(void)
{
	for (s32 c = 0; c < s_slopLevel.clusterCount; c++)
	{
		for (struct Instance **link = s_slopItems.seen[c]; *link != NULL; link++)
		{
			// Both kinds of record keep their other half in the same place.
			*link = (struct Instance *)(void *)(*link)->instDef;
		}
	}
}

// ------------------------------------------------------------------ boost pads

struct SlopGuestPad
{
	s32 panes;
	float halfWidth, halfLength;
	struct
	{
		float u[9], v[9]; // across to the right and along, -1 to 1
		struct SlopRgb light[9];
		void *tex[4];
		void *texLow;
		u32 faces;
	} pane[SLOP_PAD_PANES];
};

internal struct SlopV3 Slop_GuestCorner(const struct mesh_info *mesh, const struct QuadBlock *q, s32 corner)
{
	const SVec3 *v = &mesh->ptrVertexArray[q->index[corner]].pos;
	return Slop_V3((float)v->x, (float)v->y, (float)v->z);
}

internal b32 Slop_IsMoving(const void *tex)
{
	return ((u32)tex & 1u) != 0;
}

// Which way karts go near a point of the donor.
internal struct SlopV3 Slop_GuestTravel(const struct Level *lev, struct SlopV3 p)
{
	s32 best = -1;
	float nearest = 1e30f;
	for (s32 i = 0; i < lev->cnt_restart_points; i++)
	{
		const SVec3 *n = &lev->ptr_restart_points[i].pos;
		const struct SlopV3 d = Slop_Sub(Slop_V3((float)n->x, (float)n->y, (float)n->z), p);
		if ((Slop_Dot(d, d) < nearest) && (lev->ptr_restart_points[i].nextIndex_forward < lev->cnt_restart_points))
		{
			nearest = Slop_Dot(d, d);
			best = i;
		}
	}
	if (best < 0)
	{
		return Slop_V3(0.0f, 0.0f, 0.0f);
	}
	const SVec3 *a = &lev->ptr_restart_points[best].pos, *b = &lev->ptr_restart_points[lev->ptr_restart_points[best].nextIndex_forward].pos;
	return Slop_Flatten(Slop_V3((float)(b->x - a->x), 0.0f, (float)(b->z - a->z)));
}

// The donor's pads follow a bend here and there: back onto the grid they were made on.
internal float Slop_Straight(float v)
{
	const float grid = floorf(v * 2.0f + 0.5f) * 0.5f;
	return (fabsf(v - grid) < 0.2f) ? grid : v;
}

// Finds one of the donor's boost pads and takes down its shape and pictures.
internal b32 Slop_BorrowPad(const struct Level *lev, struct SlopGuestPad *pad)
{
	const struct mesh_info *mesh = lev->ptr_mesh_info;
	for (s32 i = 0; i < mesh->numQuadBlock; i++)
	{
		const struct QuadBlock *trigger = &mesh->ptrQuadBlockArray[i];
		if (((trigger->quadFlags & QUADBLOCK_FLAG_TRIGGER) == 0) || ((trigger->terrain_type & 3) == 0) || !Slop_GuestQuadFits(mesh, trigger))
		{
			continue;
		}
		// All the triggers that make up this pad.
		struct BoundingBox box = trigger->bbox;
		for (s32 pass = 0; pass < 3; pass++)
		{
			for (s32 k = 0; k < mesh->numQuadBlock; k++)
			{
				const struct QuadBlock *q = &mesh->ptrQuadBlockArray[k];
				if (((q->quadFlags & QUADBLOCK_FLAG_TRIGGER) != 0) && ((q->terrain_type & 3) != 0) && (q->bbox.min.x <= box.max.x + 8) &&
				    (q->bbox.max.x >= box.min.x - 8) && (q->bbox.min.z <= box.max.z + 8) && (q->bbox.max.z >= box.min.z - 8) &&
				    (q->bbox.min.y <= box.max.y + 60) && (q->bbox.max.y >= box.min.y - 60))
				{
					Slop_JoinBox(&box, &q->bbox);
				}
			}
		}
		// The moving pictures underneath.
		const struct QuadBlock *found[SLOP_PAD_PANES];
		s32 panes = 0;
		b32 usable = true;
		for (s32 k = 0; k < mesh->numQuadBlock; k++)
		{
			const struct QuadBlock *q = &mesh->ptrQuadBlockArray[k];
			if (!Slop_IsMoving(q->ptr_texture_mid[0]) || !Slop_GuestQuadFits(mesh, q))
			{
				continue;
			}
			const struct SlopV3 m = Slop_GuestCorner(mesh, q, 6);
			if ((m.x < (float)box.min.x) || (m.x > (float)box.max.x) || (m.z < (float)box.min.z) || (m.z > (float)box.max.z) ||
			    (m.y < (float)box.min.y - 120.0f) || (m.y > (float)box.max.y + 60.0f))
			{
				continue;
			}
			usable = usable && (panes < SLOP_PAD_PANES) && Slop_IsMoving(q->ptr_texture_mid[1]) && Slop_IsMoving(q->ptr_texture_mid[2]) &&
			         Slop_IsMoving(q->ptr_texture_mid[3]) && (q->index[2] != q->index[3]);
			if (!usable)
			{
				break;
			}
			found[panes++] = q;
		}
		if (!usable || (panes == 0))
		{
			continue;
		}

		// Along: the side of the first piece that runs most nearly the way karts do.
		const struct SlopV3 tl = Slop_GuestCorner(mesh, found[0], 0), tr = Slop_GuestCorner(mesh, found[0], 1), bl = Slop_GuestCorner(mesh, found[0], 2);
		const struct SlopV3 travel = Slop_GuestTravel(lev, tl);
		struct SlopV3 along = Slop_Flatten(Slop_Sub(tl, bl));
		const struct SlopV3 across = Slop_Flatten(Slop_Sub(tr, tl));
		if (fabsf(Slop_Dot(across, travel)) > fabsf(Slop_Dot(along, travel)))
		{
			along = across;
		}
		along = Slop_Mul(along, (Slop_Dot(along, travel) < 0.0f) ? -1.0f : 1.0f);
		const struct SlopV3 right = {-along.z, 0.0f, along.x};
		float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
		memset(pad, 0, sizeof(*pad));
		pad->panes = panes;
		for (s32 k = 0; k < panes; k++)
		{
			for (s32 c = 0; c < 9; c++)
			{
				const struct SlopV3 p = Slop_GuestCorner(mesh, found[k], c);
				const u8 *color = mesh->ptrVertexArray[found[k]->index[c]].color_hi;
				pad->pane[k].u[c] = Slop_Dot(p, right);
				pad->pane[k].v[c] = Slop_Dot(p, along);
				pad->pane[k].light[c] = Slop_Rgb((float)color[0] / 128.0f, (float)color[1] / 128.0f, (float)color[2] / 128.0f);
				lo[0] = SLOP_MIN(lo[0], pad->pane[k].u[c]);
				hi[0] = SLOP_MAX(hi[0], pad->pane[k].u[c]);
				lo[1] = SLOP_MIN(lo[1], pad->pane[k].v[c]);
				hi[1] = SLOP_MAX(hi[1], pad->pane[k].v[c]);
			}
			for (s32 f = 0; f < 4; f++)
			{
				pad->pane[k].tex[f] = found[k]->ptr_texture_mid[f];
			}
			pad->pane[k].texLow = found[k]->ptr_texture_low;
			// How each face's picture is turned and mirrored, and whether it has a back.
			pad->pane[k].faces = found[k]->draw_order_low & 0xffffff00u;
		}
		pad->halfWidth = (hi[0] - lo[0]) * 0.5f;
		pad->halfLength = (hi[1] - lo[1]) * 0.5f;
		if ((pad->halfWidth < 20.0f) || (pad->halfLength < 20.0f))
		{
			continue;
		}
		for (s32 k = 0; k < panes; k++)
		{
			for (s32 c = 0; c < 9; c++)
			{
				pad->pane[k].u[c] = Slop_Straight((pad->pane[k].u[c] - (lo[0] + hi[0]) * 0.5f) / pad->halfWidth);
				pad->pane[k].v[c] = Slop_Straight((pad->pane[k].v[c] - (lo[1] + hi[1]) * 0.5f) / pad->halfLength);
			}
		}
		return true;
	}
	return false;
}

// Lays the pads: the donor's moving picture if it could be had, else ours.
internal void Slop_LayPads(struct SlopGuestPad *guest)
{
	struct SlopTrack *t = SlopCup_Track();
	b32 borrowed = guest != NULL;
	SlopCup_ForgetGuestAnimations();
	for (s32 k = 0; borrowed && (k < guest->panes); k++)
	{
		for (s32 f = 0; f < 4; f++)
		{
			guest->pane[k].tex[f] = SlopCup_GuestAnimation(guest->pane[k].tex[f]);
			borrowed = borrowed && (guest->pane[k].tex[f] != NULL);
		}
		if (Slop_IsMoving(guest->pane[k].texLow))
		{
			guest->pane[k].texLow = SlopCup_GuestAnimation(guest->pane[k].texLow);
		}
		guest->pane[k].texLow = (guest->pane[k].texLow != NULL) ? guest->pane[k].texLow : guest->pane[k].tex[0];
	}
	if (!borrowed)
	{
		SlopCup_ForgetGuestAnimations();
	}
	for (s32 i = 0; i < t->padCount; i++)
	{
		const struct SlopPad *pad = &t->pad[i];
		for (s32 k = 0; k < SLOP_PAD_PANES; k++)
		{
			const struct SlopBlock *b = &t->block[pad->firstBlock + k];
			struct QuadBlock *q = &s_slopLevel.quads[s_slopLevel.newIndex[pad->firstBlock + k]];
			const b32 used = k < (borrowed ? guest->panes : 1);
			for (s32 c = 0; c < 9; c++)
			{
				struct SlopV3 p = SlopCup_Drape(pad->node, pad->side, 0.0f, 0.0f, -40.0f);
				if (used)
				{
					p = borrowed ? SlopCup_Drape(pad->node, pad->side, guest->pane[k].u[c] * SLOP_PAD_HALF_WIDTH, guest->pane[k].v[c] * SLOP_PAD_HALF_LENGTH,
					                             SLOP_PAD_LIFT)
					             : SlopCup_PadPoint(pad, c);
				}
				t->pos[b->v[c]] = p;
				t->light[b->v[c]] = borrowed ? guest->pane[k].light[c] : Slop_Rgb(1.0f, 1.0f, 1.0f);
				Slop_WriteVertexPos(b->v[c]);
			}
			for (s32 f = 0; f < 4; f++)
			{
				q->ptr_texture_mid[f] = (borrowed && used) ? guest->pane[k].tex[f] : b->tex[f];
			}
			q->ptr_texture_low = (borrowed && used) ? guest->pane[k].texLow : b->texLow;
			q->draw_order_low = (q->draw_order_low & 0xffu) | ((borrowed && used) ? guest->pane[k].faces : 0u);
			Slop_WriteBox(q);
		}
	}
	Platform_LogWarn("[Slop Cup] Boost pads: %s\n", borrowed ? "the disc's own" : "painted ones");
}

// ------------------------------------------------------------------ all of it

// Looks through the loaded level before ours takes its place.
void SlopCup_Borrow(struct Level *lev)
{
	local_persist struct SlopLoan loans[SLOP_ITEM_KINDS];
	local_persist struct SlopGuestPad pad;
	const b32 usable = (lev->ptr_mesh_info != NULL) && (lev->ptr_mesh_info != &s_slopLevel.mesh) && (lev->ptr_mesh_info->ptrQuadBlockArray != NULL) &&
	                   (lev->ptr_mesh_info->ptrVertexArray != NULL) && (lev->ptr_mesh_info->bspRoot != NULL);
	if (!usable)
	{
		// Ours already: everything is still in place.
		return;
	}
	Slop_BorrowItems(lev, loans);
	const b32 havePad = (lev->ptr_restart_points != NULL) && Slop_BorrowPad(lev, &pad);
	const s32 donorHeading = (s32)lev->DriverSpawn[0].rot.y + 0x400;
	Platform_LogWarn("[Slop Cup] From the disc: weapon crates %s, fruit crates %s, fruit %s, banner %s\n", loans[SLOP_ITEM_WEAPON].hasHitbox ? "yes" : "no",
	                 loans[SLOP_ITEM_FRUIT_CRATE].hasHitbox ? "yes" : "no", loans[SLOP_ITEM_FRUIT].hasHitbox ? "yes" : "no",
	                 loans[SLOP_ITEM_BANNER].found ? "yes" : "no");
	Slop_LayPads(havePad ? &pad : NULL);
	Slop_SetOutItems(lev, loans, donorHeading);
}

#endif
