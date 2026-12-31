#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_gpu.h>
#include <platform/native_display.h>
#include <platform/native_jobs.h>
#include <platform/native_rt.h>

// Slop Cup: the egg, which mirrors everything around it. Once the track is built
// and lit, rays from the egg's middle bring back what lies in every direction, in
// every kind of weather, as two round pictures: the upper and the lower half of
// the world. While racing each corner of the egg looks up what the camera sees
// there in the mirror. The level drawer knows nothing of it, so it draws itself.

#if defined(CTR_NATIVE)

#define SLOP_MIRROR_SIZE  256
#define SLOP_MIRROR_ANGLE 2.30f // how far from straight up (or down) a picture reaches
#define SLOP_MIRROR_ROWS  24
#define SLOP_MIRROR_SIDES 32
#define SLOP_MIRROR_CRACK 14 // the row it breaks at, from the top

struct SlopMirrorCorner
{
	struct SlopV3 pos, normal;
	float shade;
};

global_variable struct
{
	const struct SlopMirror *own; // NULL: nothing shiny here
	struct SlopMirrorCorner corner[SLOP_MIRROR_ROWS + 1][SLOP_MIRROR_SIDES + 1];
	u16 tpage[SLOP_WEATHERS][2]; // upper half, lower half
	struct SlopV3 middle;
	float radius;
} s_slopMirror;

// ------------------------------------------------------------------ projecting

void SlopCup_LoadCamera(struct PushBuffer *pb)
{
	u32 m[5];
	memcpy(m, &pb->matrix_ViewProj, sizeof(m));
	for (s32 i = 0; i < 5; i++)
	{
		CTC2(m[i], i);
	}
	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);
	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	CTC2((u32)pb->distanceToScreen_PREV, 26);
}

// Where a point lands in the picture; from the camera's place, not the world's.
struct SlopSeen SlopCup_Project(struct SlopV3 fromEye)
{
	const u32 x = (u16)Slop_ToS16(fromEye.x), y = (u16)Slop_ToS16(fromEye.y);
	struct SlopSeen seen;
	MTC2(x | (y << 16), 0);
	MTC2((u32)(s32)Slop_ToS16(fromEye.z), 1);
	gte_rtps_b();
	seen.xy = MFC2(14);
	seen.z = (s32)(MFC2(19) & 0xffffu);
	seen.ok = ((CFC2(31) << 13) >> 29) == 0;
	return seen;
}

// ------------------------------------------------------------------ while loading

struct SlopMirrorBake
{
	const struct SlopMirror *own;
	u16 *bank;
	s32 firstPage;
};

// What is in the mirror for light that comes from there.
internal struct SlopRgb Slop_MirrorColor(struct SlopV3 dir, const struct SlopHit *hit, b32 found, s32 kind)
{
	const struct SlopDaylight *day = SlopCup_DaylightOf(kind);
	const float around = fmodf(atan2f(dir.x, dir.z) / 6.2831853f + 0.75f, 1.0f);
	struct SlopRgb c = Slop_SkyColor(day, around, SLOP_MAX(dir.y, -0.02f));
	if (found)
	{
		const struct SlopRgb own = Slop_BlockColor(hit, kind);
		c = Slop_Mix(own, c, 0.55f * Slop_Clamp((hit->away - 3000.0f) / 26000.0f, 0.0f, 1.0f));
	}
	else
	{
		// The sun, and the haze it lights up.
		const float near = Slop_Dot(dir, SlopCup_SunDirection(day)), strong = Slop_Clamp((day->sun.r - 0.25f) * 1.6f, 0.0f, 1.0f);
		const float disc = Slop_Step(0.9930f, 0.9965f, near), haze = powf(Slop_Clamp(near, 0.0f, 1.0f), 26.0f);
		c = Slop_Mix(c, Slop_Rgb(1.0f, 0.90f + 0.1f * day->sun.g, 0.55f + 0.5f * day->sun.b), strong * SLOP_MAX(disc, 0.62f * haze));
	}
	// A shell is not quite a mirror: a little of its own colour is left, and it is
	// brighter where there is light.
	const float light = (c.r + c.g + c.b) / 3.0f;
	const struct SlopRgb shell = Slop_Scale(Slop_Rgb(1.0f, 0.95f, 0.84f), 0.22f + 0.78f * light);
	c = Slop_Mix(c, shell, 0.17f);
	return Slop_Rgb(Slop_Lerp(0.5f, c.r, 1.10f), Slop_Lerp(0.5f, c.g, 1.10f), Slop_Lerp(0.5f, c.b, 1.10f));
}

internal void Slop_MirrorJob(void *context, s32 job)
{
	local_persist const u8 grid[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	const struct SlopMirrorBake *bake = (const struct SlopMirrorBake *)context;
	const s32 y = job % SLOP_MIRROR_SIZE, half = job / SLOP_MIRROR_SIZE;
	for (s32 x = 0; x < SLOP_MIRROR_SIZE; x++)
	{
		const float dx = ((float)x + 0.5f) / (SLOP_MIRROR_SIZE * 0.5f) - 1.0f, dy = ((float)y + 0.5f) / (SLOP_MIRROR_SIZE * 0.5f) - 1.0f;
		const float r = SLOP_MAX(sqrtf(dx * dx + dy * dy), 1e-4f), angle = SLOP_MIN(r, 1.0f) * SLOP_MIRROR_ANGLE;
		const struct SlopV3 dir = {sinf(angle) * dx / r, (half == 0) ? cosf(angle) : -cosf(angle), sinf(angle) * dy / r};
		struct SlopHit hit;
		const b32 found = SlopCup_RayHit(s_slopMirror.middle, dir, 40000.0f, &hit);
		for (s32 k = 0; k < SlopCup_Weathers(); k++)
		{
			const struct SlopRgb c = Slop_MirrorColor(dir, &hit, found, k);
			const float loose = ((float)grid[y & 3][x & 3] - 7.5f) / 16.0f;
			const s32 page = bake->firstPage + (k * 2 + half) * 2;
			const u32 cr = (u32)Slop_Clamp(c.r * 31.0f + 0.5f + loose, 0.0f, 31.0f), cg = (u32)Slop_Clamp(c.g * 31.0f + 0.5f + loose, 0.0f, 31.0f),
			          cb = (u32)Slop_Clamp(c.b * 31.0f + 0.5f + loose, 0.0f, 31.0f);
			bake->bank[(Slop_ArtPageY(page) + y) * VRAM_WIDTH + Slop_ArtPageX(page) + x] = (u16)(0x8000u | cr | (cg << 5) | (cb << 10));
		}
	}
}

// After everything else: it is what there is to see.
void SlopCup_BakeMirror(void)
{
	const struct SlopMirror *own = SlopCup_Course()->mirror;
	s_slopMirror.own = own;
	if (own == NULL)
	{
		return;
	}
	s_slopMirror.middle = Slop_Add(own->foot, Slop_V3(0.0f, own->high * 0.42f, 0.0f));
	s_slopMirror.radius = 0.0f;
	for (s32 row = 0; row <= SLOP_MIRROR_ROWS; row++)
	{
		// Closer together at the ends, where it is most curved.
		const float part = (float)row / SLOP_MIRROR_ROWS, up = 0.5f + 0.5f * cosf(part * 3.14159265f);
		const float r = own->girth(up), slope = (own->girth(SLOP_MIN(up + 0.004f, 1.0f)) - own->girth(SLOP_MAX(up - 0.004f, 0.0f))) /
		                                        ((SLOP_MIN(up + 0.004f, 1.0f) - SLOP_MAX(up - 0.004f, 0.0f)) * own->high);
		for (s32 side = 0; side <= SLOP_MIRROR_SIDES; side++)
		{
			struct SlopMirrorCorner *c = &s_slopMirror.corner[row][side];
			const float a = (float)(side % SLOP_MIRROR_SIDES) / SLOP_MIRROR_SIDES * 6.2831853f;
			c->pos = Slop_Add(own->foot, Slop_V3(cosf(a) * r, up * own->high, sinf(a) * r));
			c->normal = (row == 0) ? Slop_V3(0.0f, 1.0f, 0.0f)
			                       : ((row == SLOP_MIRROR_ROWS) ? Slop_V3(0.0f, -1.0f, 0.0f) : Slop_Unit(Slop_V3(cosf(a), -slope, sinf(a))));
			// Down where it sits it is dim.
			c->shade = Slop_Lerp(0.42f, 1.0f, Slop_Step(0.06f, 0.30f, up));
			s_slopMirror.radius = SLOP_MAX(s_slopMirror.radius, Slop_Length(Slop_Sub(c->pos, s_slopMirror.middle)));
		}
	}

	struct SlopMirrorBake bake = {own, NativeRenderer_LockTextureBank(), SLOP_ART_PAGES - SLOP_MIRROR_PAGES};
	SlopCup_BuildRays(true);
	Platform_RunJobs(Slop_MirrorJob, &bake, SLOP_MIRROR_SIZE * 2);
	SlopCup_BuildRays(false);
	for (s32 k = 0; k < SlopCup_Weathers(); k++)
	{
		for (s32 half = 0; half < 2; half++)
		{
			const s32 page = bake.firstPage + (k * 2 + half) * 2, y = Slop_ArtPageY(page);
			s_slopMirror.tpage[k][half] = (u16)((Slop_ArtPageX(page) >> 6) | ((y & 256) >> 4) | (1 << 5) | (2 << 7) | NATIVE_TPAGE_BANK(y >> 9));
		}
	}
}

// ------------------------------------------------------------------ in the picture

// How far open it is, 0 to 1, and how much of the crack has run around it.
internal float Slop_MirrorOpen(void)
{
	return Slop_Step(1.82f, 2.0f, SlopCup_WeatherAt());
}

internal float Slop_MirrorCrack(void)
{
	return Slop_Step(1.35f, 1.80f, SlopCup_WeatherAt());
}

struct SlopMirrorSeen
{
	struct SlopSeen at;
	struct SlopV3 seen; // the direction in the mirror
	struct SlopV3 pos;  // from the camera
	float facing;       // above 0 on the near side
	float shade;
};

// The part above the crack lifts and leans back, away from where the race starts.
internal struct SlopV3 Slop_MirrorLid(struct SlopV3 p, b32 direction, float open)
{
	const struct SlopMirror *own = s_slopMirror.own;
	const float lean = -0.42f * open, ca = cosf(lean), sa = sinf(lean);
	const struct SlopV3 hinge = Slop_Add(own->foot, Slop_V3(0.0f, own->high * own->crack, 0.0f));
	const struct SlopV3 way = own->lean;
	const struct SlopV3 d = direction ? p : Slop_Sub(p, hinge);
	const float along = Slop_Dot(d, way);
	const struct SlopV3 turned = Slop_Add(Slop_Add(d, Slop_Mul(way, along * (ca - 1.0f) - d.y * sa)), Slop_V3(0.0f, along * sa + d.y * (ca - 1.0f), 0.0f));
	return direction ? turned : Slop_Add(Slop_Add(turned, hinge), Slop_V3(0.0f, own->lift * open, 0.0f));
}

internal struct SlopMirrorSeen Slop_MirrorCornerAt(s32 row, s32 side, b32 lid, float open, struct SlopV3 eye)
{
	const struct SlopMirrorCorner *c = &s_slopMirror.corner[row][side];
	struct SlopMirrorSeen s;
	struct SlopV3 pos = c->pos, n = c->normal;
	if (row == SLOP_MIRROR_CRACK)
	{
		// It breaks in teeth.
		const float tooth = ((side & 1) != 0) ? 0.045f : -0.035f;
		const struct SlopV3 to = s_slopMirror.corner[(tooth > 0.0f) ? row - 1 : row + 1][side].pos;
		pos = Slop_LerpV3(pos, to, fabsf(tooth) * (12.0f + 5.0f * Slop_Hash(side % SLOP_MIRROR_SIDES, 5, 311)));
	}
	if (lid && (open > 0.0f))
	{
		pos = Slop_MirrorLid(pos, false, open);
		n = Slop_MirrorLid(n, true, open);
	}
	s.pos = Slop_Sub(pos, eye);
	const struct SlopV3 way = Slop_Unit(s.pos);
	const float along = Slop_Dot(way, n);
	s.facing = -along;
	s.seen = Slop_Sub(way, Slop_Mul(n, 2.0f * along));
	// Silver at the rim.
	const float rim = 1.0f - Slop_Clamp(s.facing, 0.0f, 1.0f);
	s.shade = c->shade * (0.96f + 0.22f * rim * rim * rim);
	s.at = SlopCup_Project(s.pos);
	return s;
}

internal void Slop_MirrorPlace(struct SlopV3 dir, s32 half, u8 *u, u8 *v)
{
	const float up = Slop_Clamp((half == 0) ? dir.y : -dir.y, -1.0f, 1.0f);
	const float flat = SLOP_MAX(sqrtf(dir.x * dir.x + dir.z * dir.z), 1e-5f), r = SLOP_MIN(acosf(up) / SLOP_MIRROR_ANGLE, 0.99f) * (SLOP_MIRROR_SIZE * 0.5f);
	*u = (u8)Slop_Clamp(SLOP_MIRROR_SIZE * 0.5f + dir.x / flat * r, 0.0f, 255.0f);
	*v = (u8)Slop_Clamp(SLOP_MIRROR_SIZE * 0.5f + dir.z / flat * r, 0.0f, 255.0f);
}

internal b32 Slop_AllOutside(const struct SlopSeen *p, s32 count, const struct PushBuffer *pb)
{
	u32 out = 0xf;
	for (s32 i = 0; i < count; i++)
	{
		const s32 x = (s16)(p[i].xy & 0xffff), y = (s16)(p[i].xy >> 16);
		out &= ((x < 0) ? 1u : 0u) | ((x > pb->rect.w) ? 2u : 0u) | ((y < 0) ? 4u : 0u) | ((y > pb->rect.h) ? 8u : 0u);
	}
	return out != 0;
}

internal u32 *Slop_MirrorDepth(struct PushBuffer *pb, const struct SlopSeen *p)
{
	const s32 deep = SLOP_MAX(SLOP_MAX(p[0].z, p[1].z), SLOP_MAX(p[2].z, p[3].z)) >> 6;
	return &pb->ptrOT[SLOP_MIN(deep, 1020)];
}

internal void Slop_MirrorFace(struct PushBuffer *pb, struct PrimMem *primMem, const struct SlopMirrorSeen *const c[4], s32 kind, float share, float flash)
{
	const struct SlopSeen at[4] = {c[0]->at, c[1]->at, c[2]->at, c[3]->at};
	if (((c[0]->facing <= 0.0f) && (c[1]->facing <= 0.0f) && (c[2]->facing <= 0.0f) && (c[3]->facing <= 0.0f)) || !at[0].ok || !at[1].ok || !at[2].ok ||
	    !at[3].ok || Slop_AllOutside(at, 4, pb))
	{
		return;
	}
	const s32 half = (c[0]->seen.y + c[1]->seen.y + c[2]->seen.y + c[3]->seen.y > 0.0f) ? 0 : 1;
	u32 *ot = Slop_MirrorDepth(pb, at);
	// The second kind of weather adds to the first. What is linked last is drawn first.
	for (s32 layer = 1; layer >= 0; layer--)
	{
		const float part = (layer == 1) ? share : 1.0f - share;
		if (part <= 0.004f)
		{
			continue;
		}
		const b32 adds = (layer == 1) && (share < 0.996f);
		POLY_GT4 *poly = (POLY_GT4 *)primMem->cursor;
		u32 color[4];
		u8 uv[4][2];
		for (s32 k = 0; k < 4; k++)
		{
			const u32 tone = (u32)Slop_Clamp(c[k]->shade * part * (1.0f + 0.7f * flash) * 128.0f, 0.0f, 255.0f);
			color[k] = tone | (tone << 8) | (tone << 16);
			Slop_MirrorPlace(c[k]->seen, half, &uv[k][0], &uv[k][1]);
		}
		CtrGpu_WriteColorCode(&poly->r0, color[0] | (adds ? 0x3e000000u : 0x3c000000u));
		CtrGpu_WriteColorCode(&poly->r1, color[1]);
		CtrGpu_WriteColorCode(&poly->r2, color[2]);
		CtrGpu_WriteColorCode(&poly->r3, color[3]);
		CtrGpu_WritePackedXY(&poly->x0, at[0].xy);
		CtrGpu_WritePackedXY(&poly->x1, at[1].xy);
		CtrGpu_WritePackedXY(&poly->x2, at[2].xy);
		CtrGpu_WritePackedXY(&poly->x3, at[3].xy);
		poly->u0 = uv[0][0];
		poly->v0 = uv[0][1];
		poly->u1 = uv[1][0];
		poly->v1 = uv[1][1];
		poly->u2 = uv[2][0];
		poly->v2 = uv[2][1];
		poly->u3 = uv[3][0];
		poly->v3 = uv[3][1];
		poly->clut = 0;
		poly->tpage = s_slopMirror.tpage[kind + layer][half];
		CtrGpu_LinkPacket24(ot, &poly->tag, poly, 0x0c000000);
		primMem->cursor = poly + 1;
	}
}

internal void Slop_PlainFace(struct PushBuffer *pb, struct PrimMem *primMem, const struct SlopSeen p[4], const struct SlopRgb color[4], s32 nearer)
{
	if (!p[0].ok || !p[1].ok || !p[2].ok || !p[3].ok || Slop_AllOutside(p, 4, pb))
	{
		return;
	}
	POLY_G4 *poly = (POLY_G4 *)primMem->cursor;
	CtrGpu_WriteColorCode(&poly->r0, Slop_ClearWord(color[0]) | 0x38000000u);
	CtrGpu_WriteColorCode(&poly->r1, Slop_ClearWord(color[1]));
	CtrGpu_WriteColorCode(&poly->r2, Slop_ClearWord(color[2]));
	CtrGpu_WriteColorCode(&poly->r3, Slop_ClearWord(color[3]));
	CtrGpu_WritePackedXY(&poly->x0, p[0].xy);
	CtrGpu_WritePackedXY(&poly->x1, p[1].xy);
	CtrGpu_WritePackedXY(&poly->x2, p[2].xy);
	CtrGpu_WritePackedXY(&poly->x3, p[3].xy);
	u32 *ot = Slop_MirrorDepth(pb, p);
	ot = (ot - pb->ptrOT >= nearer) ? ot - nearer : ot;
	CtrGpu_LinkPacket24(ot, &poly->tag, poly, 0x08000000);
	primMem->cursor = poly + 1;
}

// The broken edge, and the inside behind it.
internal void Slop_MirrorInside(struct PushBuffer *pb, struct PrimMem *primMem, struct SlopV3 eye, s32 step, float open, struct SlopRgb light)
{
	const struct SlopV3 axis = Slop_Add(s_slopMirror.own->foot, Slop_V3(0.0f, 0.0f, 0.0f));
	for (s32 lid = 0; lid < 2; lid++)
	{
		for (s32 side = 0; side < SLOP_MIRROR_SIDES; side += step)
		{
			struct SlopSeen p[3][2];
			struct SlopRgb color[3];
			b32 inner = false;
			for (s32 k = 0; k < 2; k++)
			{
				const struct SlopMirrorSeen edge = Slop_MirrorCornerAt(SLOP_MIRROR_CRACK, side + k * step, lid != 0, open, eye);
				// Two steps in from the outside: the edge's thickness, then down (or up) the wall.
				const s32 other = (lid != 0) ? SLOP_MIRROR_CRACK - 5 : SLOP_MIRROR_CRACK + 5;
				const struct SlopMirrorSeen deep = Slop_MirrorCornerAt(other, side + k * step, lid != 0, open, eye);
				const struct SlopV3 world = Slop_Add(edge.pos, eye);
				const struct SlopV3 in = Slop_Mul(Slop_Unit(Slop_V3(axis.x - world.x, 0.0f, axis.z - world.z)), 46.0f);
				p[0][k] = edge.at;
				p[1][k] = SlopCup_Project(Slop_Add(edge.pos, in));
				p[2][k] = SlopCup_Project(Slop_Add(deep.pos, in));
				inner = inner || (Slop_Dot(Slop_Unit(edge.pos), Slop_Unit(in)) < 0.12f);
			}
			color[0] = Slop_Rgb(0.98f * light.r, 0.95f * light.g, 0.86f * light.b);
			color[1] = Slop_Scale(color[0], 0.86f);
			color[2] = Slop_Scale(color[0], (lid != 0) ? 0.60f : 0.16f);
			for (s32 k = 0; k < 2; k++)
			{
				if ((k == 1) && !inner)
				{
					continue;
				}
				const struct SlopSeen face[4] = {p[k][0], p[k][1], p[k + 1][0], p[k + 1][1]};
				const struct SlopRgb own[4] = {color[k], color[k], color[k + 1], color[k + 1]};
				Slop_PlainFace(pb, primMem, face, own, 0);
			}
		}
	}
}

// The crack while it is still closed: a dark line that runs around it.
internal void Slop_MirrorLine(struct PushBuffer *pb, struct PrimMem *primMem, struct SlopV3 eye, float run)
{
	const float front = atan2f(-s_slopMirror.own->lean.z, -s_slopMirror.own->lean.x) / 6.2831853f * SLOP_MIRROR_SIDES;
	const struct SlopRgb dark[4] = {{0.05f, 0.04f, 0.05f}, {0.05f, 0.04f, 0.05f}, {0.05f, 0.04f, 0.05f}, {0.05f, 0.04f, 0.05f}};
	for (s32 k = 0; k < SLOP_MIRROR_SIDES; k++)
	{
		const s32 side = Slop_Mod((s32)front + (((k & 1) != 0) ? (k + 1) / 2 : -(k / 2)), SLOP_MIRROR_SIDES);
		if ((float)k > run * SLOP_MIRROR_SIDES)
		{
			break;
		}
		const struct SlopMirrorSeen a = Slop_MirrorCornerAt(SLOP_MIRROR_CRACK, side, false, 0.0f, eye),
		                            b = Slop_MirrorCornerAt(SLOP_MIRROR_CRACK, side + 1, false, 0.0f, eye);
		if ((a.facing <= 0.0f) && (b.facing <= 0.0f))
		{
			continue;
		}
		const float thick = 11.0f + 13.0f * run;
		const struct SlopV3 up = {0.0f, thick, 0.0f};
		const struct SlopSeen face[4] = {SlopCup_Project(Slop_Add(a.pos, up)), SlopCup_Project(Slop_Add(b.pos, up)), SlopCup_Project(Slop_Sub(a.pos, up)),
		                                 SlopCup_Project(Slop_Sub(b.pos, up))};
		Slop_PlainFace(pb, primMem, face, dark, 3);
	}
}

internal void Slop_DrawMirror(struct GameTracker *gGT, s32 view)
{
	struct PushBuffer *pb = &gGT->pushBuffer[view];
	struct PrimMem *primMem = &gGT->backBuffer->primMem;
	const struct SlopV3 eye = {(float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z};
	const float away = Slop_Length(Slop_Sub(s_slopMirror.middle, eye));
	const float at = SlopCup_WeatherAt(), open = Slop_MirrorOpen(), crack = Slop_MirrorCrack(), flash = SlopCup_Flash();
	const s32 kind = SLOP_MIN((s32)at, SLOP_MAX(SlopCup_Weathers() - 2, 0));
	const s32 step = ((away > 8500.0f) || (gGT->numPlyrCurrGame > 2)) ? 2 : 1;
	local_persist struct SlopMirrorSeen grid[2][SLOP_MIRROR_ROWS + 1][SLOP_MIRROR_SIDES + 1];

	SlopCup_LoadCamera(pb);
	for (s32 lid = 0; lid < 2; lid++)
	{
		const s32 first = (lid != 0) ? 0 : SLOP_MIRROR_CRACK, last = (lid != 0) ? SLOP_MIRROR_CRACK : SLOP_MIRROR_ROWS;
		for (s32 row = first; row <= last; row += step)
		{
			for (s32 side = 0; side <= SLOP_MIRROR_SIDES; side += step)
			{
				grid[lid][row][side] = Slop_MirrorCornerAt(row, side, lid != 0, open, eye);
			}
		}
		for (s32 row = first; row < last; row += step)
		{
			for (s32 side = 0; side < SLOP_MIRROR_SIDES; side += step)
			{
				const struct SlopMirrorSeen *const c[4] = {&grid[lid][row][side], &grid[lid][row][side + step], &grid[lid][row + step][side],
				                                           &grid[lid][row + step][side + step]};
				Slop_MirrorFace(pb, primMem, c, kind, Slop_Clamp(at - (float)kind, 0.0f, 1.0f), flash);
			}
		}
	}
	if (open > 0.0f)
	{
		const struct SlopDaylight *day = &s_slopWeather.now;
		const struct SlopRgb light = {day->horizon.r + 0.5f * day->sun.r + flash, day->horizon.g + 0.5f * day->sun.g + flash,
		                              day->horizon.b + 0.5f * day->sun.b + flash};
		Slop_MirrorInside(pb, primMem, eye, step, open, light);
	}
	else if (crack > 0.0f)
	{
		Slop_MirrorLine(pb, primMem, eye, crack);
	}
}

// Whether any of it may be in the picture.
internal b32 Slop_SphereSeen(struct PushBuffer *pb, struct SlopV3 middle, float radius)
{
	const struct SlopV3 d = Slop_Sub(middle, Slop_V3((float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z));
	const s16 *m = &pb->matrix_ViewProj.m[2][0];
	const float ahead = (d.x * (float)m[0] + d.y * (float)m[1] + d.z * (float)m[2]) / 4096.0f;
	// Half the picture's diagonal, as an angle.
	const float half = atan2f(hypotf((float)pb->rect.w, (float)pb->rect.h * 1.4f) * 0.5f, (float)pb->distanceToScreen_PREV);
	const float away = Slop_Length(d);
	return (away < radius) || (acosf(Slop_Clamp(ahead / away, -1.0f, 1.0f)) < half + asinf(radius / away));
}

// Everything the level drawer does not know of, after it and before the sky.
void SlopCup_DrawExtras(struct GameTracker *gGT)
{
	NativeGpu_SetLightPicture(SlopCup_Active() ? SlopCup_ShinePicture()->clut : 0);
	if (!SlopCup_Active())
	{
		return;
	}
	NativeRt_BeginNightTint(gGT->backBuffer->primMem.cursor, NATIVE_RT_TINT_SKY);
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		if ((s_slopMirror.own != NULL) && Slop_SphereSeen(&gGT->pushBuffer[i], s_slopMirror.middle, s_slopMirror.radius * 1.3f))
		{
			Slop_DrawMirror(gGT, i);
		}
	}
	NativeRt_EndNightTint(gGT->backBuffer->primMem.cursor);
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		SlopCup_DrawLiquids(&gGT->pushBuffer[i], &gGT->backBuffer->primMem);
	}
	for (s32 i = 0; (i < gGT->numPlyrCurrGame) && (SlopCup_Weathers() > 1); i++)
	{
		Slop_DrawBolt(&gGT->pushBuffer[i], &gGT->backBuffer->primMem);
		Slop_DrawRain(gGT, i);
		if (SlopCup_Course()->glow != NULL)
		{
			SlopCup_Course()->glow(&gGT->pushBuffer[i], &gGT->backBuffer->primMem);
		}
	}
}

#endif
