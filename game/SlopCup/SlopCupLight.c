#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup: light and lines of sight, both worked out once while loading. Rays
// go through a small tree over the track's big faces.

#if defined(CTR_NATIVE)

#define SLOP_RAY_LEAF 4

struct SlopTri
{
	struct SlopV3 a, ab, ac;
};

struct SlopRayNode
{
	struct SlopV3 lo, hi;
	s32 first; // triangles, or the second child
	s32 count; // 0 for a branch; its first child is the next node
};

global_variable struct
{
	struct SlopTri tri[SLOP_MAX_BLOCKS * 2];
	struct SlopRayNode node[SLOP_MAX_BLOCKS * 2];
	s32 order[SLOP_MAX_BLOCKS * 2];
	struct SlopTri unsorted[SLOP_MAX_BLOCKS * 2];
	struct SlopV3 middle[SLOP_MAX_BLOCKS * 2];
	s32 triCount, nodeCount;
	struct SlopV3 normal[SLOP_MAX_VERTS];
	u8 kind[SLOP_MAX_VERTS];
} s_slopRays;

internal struct SlopV3 Slop_Min3(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(SLOP_MIN(a.x, b.x), SLOP_MIN(a.y, b.y), SLOP_MIN(a.z, b.z));
}

internal struct SlopV3 Slop_Max3(struct SlopV3 a, struct SlopV3 b)
{
	return Slop_V3(SLOP_MAX(a.x, b.x), SLOP_MAX(a.y, b.y), SLOP_MAX(a.z, b.z));
}

internal float Slop_Axis(struct SlopV3 v, s32 axis)
{
	return (axis == 0) ? v.x : ((axis == 1) ? v.y : v.z);
}

internal void Slop_BuildRayNode(s32 first, s32 count)
{
	struct SlopRayNode *node = &s_slopRays.node[s_slopRays.nodeCount++];
	s32 *order = &s_slopRays.order[first];
	struct SlopV3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f}, mlo = lo, mhi = hi;
	for (s32 i = 0; i < count; i++)
	{
		const struct SlopTri *t = &s_slopRays.unsorted[order[i]];
		const struct SlopV3 b = Slop_Add(t->a, t->ab), c = Slop_Add(t->a, t->ac);
		lo = Slop_Min3(lo, Slop_Min3(t->a, Slop_Min3(b, c)));
		hi = Slop_Max3(hi, Slop_Max3(t->a, Slop_Max3(b, c)));
		mlo = Slop_Min3(mlo, s_slopRays.middle[order[i]]);
		mhi = Slop_Max3(mhi, s_slopRays.middle[order[i]]);
	}
	node->lo = Slop_Sub(lo, Slop_V3(1.0f, 1.0f, 1.0f));
	node->hi = Slop_Add(hi, Slop_V3(1.0f, 1.0f, 1.0f));
	node->first = first;
	node->count = count;
	if (count <= SLOP_RAY_LEAF)
	{
		return;
	}

	const struct SlopV3 size = Slop_Sub(mhi, mlo);
	const s32 axis = ((size.x >= size.y) && (size.x >= size.z)) ? 0 : ((size.z >= size.y) ? 2 : 1);
	const float cut = 0.5f * (Slop_Axis(mlo, axis) + Slop_Axis(mhi, axis));
	s32 left = 0;
	for (s32 i = 0; i < count; i++)
	{
		if (Slop_Axis(s_slopRays.middle[order[i]], axis) < cut)
		{
			const s32 swap = order[i];
			order[i] = order[left];
			order[left++] = swap;
		}
	}
	left = ((left == 0) || (left == count)) ? count / 2 : left;
	node->count = 0;
	Slop_BuildRayNode(first, left);
	node->first = s_slopRays.nodeCount;
	Slop_BuildRayNode(first + left, count - left);
}

internal void Slop_AddRayTri(struct SlopV3 a, struct SlopV3 b, struct SlopV3 c)
{
	const s32 i = s_slopRays.triCount++;
	s_slopRays.unsorted[i].a = a;
	s_slopRays.unsorted[i].ab = Slop_Sub(b, a);
	s_slopRays.unsorted[i].ac = Slop_Sub(c, a);
	s_slopRays.middle[i] = Slop_Mul(Slop_Add(a, Slop_Add(b, c)), 1.0f / 3.0f);
	s_slopRays.order[i] = i;
}

void SlopCup_BuildRays(void)
{
	const struct SlopTrack *t = SlopCup_Track();
	s_slopRays.triCount = 0;
	s_slopRays.nodeCount = 0;
	for (s32 i = 0; i < t->blockCount; i++)
	{
		const struct SlopBlock *b = &t->block[i];
		if ((b->flags & (SLOP_BLOCK_HIDDEN | SLOP_BLOCK_NO_SHADOW)) == 0)
		{
			Slop_AddRayTri(t->pos[b->v[0]], t->pos[b->v[1]], t->pos[b->v[2]]);
			Slop_AddRayTri(t->pos[b->v[1]], t->pos[b->v[3]], t->pos[b->v[2]]);
		}
	}
	Slop_BuildRayNode(0, s_slopRays.triCount);
	for (s32 i = 0; i < s_slopRays.triCount; i++)
	{
		s_slopRays.tri[i] = s_slopRays.unsorted[s_slopRays.order[i]];
	}
}

b32 SlopCup_RayBlocked(struct SlopV3 from, struct SlopV3 to)
{
	const struct SlopV3 dir = Slop_Sub(to, from);
	const struct SlopV3 inv = {1.0f / ((fabsf(dir.x) > 1e-4f) ? dir.x : 1e-4f), 1.0f / ((fabsf(dir.y) > 1e-4f) ? dir.y : 1e-4f),
	                           1.0f / ((fabsf(dir.z) > 1e-4f) ? dir.z : 1e-4f)};
	s32 stack[64], depth = 0;
	stack[depth++] = 0;
	while (depth > 0)
	{
		const s32 index = stack[--depth];
		const struct SlopRayNode *n = &s_slopRays.node[index];
		const float x0 = (n->lo.x - from.x) * inv.x, x1 = (n->hi.x - from.x) * inv.x;
		const float y0 = (n->lo.y - from.y) * inv.y, y1 = (n->hi.y - from.y) * inv.y;
		const float z0 = (n->lo.z - from.z) * inv.z, z1 = (n->hi.z - from.z) * inv.z;
		const float in = SLOP_MAX(SLOP_MAX(SLOP_MIN(x0, x1), SLOP_MIN(y0, y1)), SLOP_MAX(SLOP_MIN(z0, z1), 0.0f));
		const float out = SLOP_MIN(SLOP_MIN(SLOP_MAX(x0, x1), SLOP_MAX(y0, y1)), SLOP_MIN(SLOP_MAX(z0, z1), 1.0f));
		if (in > out)
		{
			continue;
		}
		if (n->count == 0)
		{
			if (depth <= 62)
			{
				stack[depth++] = n->first;
				stack[depth++] = index + 1;
			}
			continue;
		}
		for (s32 i = 0; i < n->count; i++)
		{
			const struct SlopTri *t = &s_slopRays.tri[n->first + i];
			const struct SlopV3 p = Slop_Cross(dir, t->ac);
			const float det = Slop_Dot(t->ab, p);
			if (fabsf(det) < 1e-3f)
			{
				continue;
			}
			const float f = 1.0f / det;
			const struct SlopV3 s = Slop_Sub(from, t->a);
			const float u = Slop_Dot(s, p) * f;
			if ((u < 0.0f) || (u > 1.0f))
			{
				continue;
			}
			const struct SlopV3 q = Slop_Cross(s, t->ab);
			const float v = Slop_Dot(dir, q) * f;
			const float d = Slop_Dot(t->ac, q) * f;
			if ((v >= 0.0f) && (u + v <= 1.0f) && (d > 0.0f) && (d < 1.0f))
			{
				return true;
			}
		}
	}
	return false;
}

// ------------------------------------------------------------------ baking

#define SLOP_VERT_GLOW 1
#define SLOP_VERT_BOTH 2 // seen from both sides

struct SlopV3 SlopCup_SunDirection(void)
{
	const float az = SLOP_SUN_AZIMUTH * 3.14159265f / 180.0f, el = SLOP_SUN_ELEVATION * 3.14159265f / 180.0f;
	return Slop_V3(cosf(el) * cosf(az), sinf(el), cosf(el) * sinf(az));
}

internal void Slop_VertexNormals(void)
{
	struct SlopTrack *t = SlopCup_Track();
	memset(s_slopRays.normal, 0, sizeof(s_slopRays.normal));
	memset(s_slopRays.kind, 0, sizeof(s_slopRays.kind));
	local_persist const u8 faces[4][4] = {{0, 4, 5, 6}, {4, 1, 6, 7}, {5, 6, 2, 8}, {6, 7, 8, 3}};
	for (s32 i = 0; i < t->blockCount; i++)
	{
		const struct SlopBlock *b = &t->block[i];
		for (s32 f = 0; f < 4; f++)
		{
			const struct SlopV3 p0 = t->pos[b->v[faces[f][0]]], p1 = t->pos[b->v[faces[f][1]]], p2 = t->pos[b->v[faces[f][2]]], p3 = t->pos[b->v[faces[f][3]]];
			// Both diagonals: right for bent faces too.
			const struct SlopV3 n = Slop_Unit(Slop_Cross(Slop_Sub(p2, p1), Slop_Sub(p3, p0)));
			for (s32 k = 0; k < 4; k++)
			{
				const u16 v = b->v[faces[f][k]];
				s_slopRays.normal[v] = Slop_Add(s_slopRays.normal[v], n);
				s_slopRays.kind[v] |= ((b->flags & SLOP_BLOCK_GLOW) != 0) ? SLOP_VERT_GLOW : 0;
				s_slopRays.kind[v] |= ((b->flags & SLOP_BLOCK_DOUBLE_SIDED) != 0) ? SLOP_VERT_BOTH : 0;
			}
		}
	}
	for (s32 i = 0; i < t->vertCount; i++)
	{
		s_slopRays.normal[i] = Slop_Unit(s_slopRays.normal[i]);
	}
}

// Directions spread over the half sphere, more of them near the pole.
internal struct SlopV3 Slop_SkyRay(struct SlopV3 n, s32 i, s32 count, float turn)
{
	const float u = ((float)i + 0.5f) / (float)count;
	const float r = sqrtf(u), a = (float)i * 2.39996f + turn;
	const struct SlopV3 pick = (fabsf(n.y) > 0.7f) ? Slop_V3(1.0f, 0.0f, 0.0f) : Slop_V3(0.0f, 1.0f, 0.0f);
	const struct SlopV3 x = Slop_Unit(Slop_Cross(pick, n)), y = Slop_Cross(n, x);
	return Slop_Add(Slop_Mul(n, sqrtf(SLOP_MAX(1.0f - u, 0.0f))), Slop_Add(Slop_Mul(x, r * cosf(a)), Slop_Mul(y, r * sinf(a))));
}

struct SlopRgb SlopCup_LightAt(struct SlopV3 pos, struct SlopV3 n, u8 kind, b32 castSun, float *sunShare)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopV3 sun = SlopCup_SunDirection();
	const struct SlopV3 from = Slop_Add(pos, Slop_Mul(n, 14.0f));
	const float turn = Slop_Hash((s32)pos.x, (s32)pos.z, (s32)pos.y) * 6.283f;
	struct SlopRgb light = Slop_Rgb(0.0f, 0.0f, 0.0f);

	// The sky: blue-violet from above, warm along the horizon. Rays that end on
	// rock bring back a little of its colour.
	enum
	{
		SKY_RAYS = 14
	};
	float open = 0.0f;
	for (s32 i = 0; i < SKY_RAYS; i++)
	{
		const struct SlopV3 d = Slop_SkyRay(n, i, SKY_RAYS, turn);
		struct SlopRgb c;
		if (SlopCup_RayBlocked(from, Slop_Add(from, Slop_Mul(d, 4200.0f))))
		{
			const b32 near = SlopCup_RayBlocked(from, Slop_Add(from, Slop_Mul(d, 420.0f)));
			c = near ? Slop_Rgb(0.26f, 0.22f, 0.25f) : Slop_Rgb(0.37f, 0.31f, 0.31f);
		}
		else
		{
			open += 1.0f / SKY_RAYS;
			c = (d.y < -0.05f) ? Slop_Rgb(0.42f, 0.33f, 0.44f)
			                   : Slop_Mix(Slop_Rgb(0.98f, 0.68f, 0.62f), Slop_Rgb(0.55f, 0.62f, 1.02f), Slop_Clamp(d.y * 1.6f, 0.0f, 1.0f));
		}
		light.r += c.r / SKY_RAYS;
		light.g += c.g / SKY_RAYS;
		light.b += c.b / SKY_RAYS;
	}

	// The sun, with an edge a few rays soft.
	float facing = Slop_Dot(n, sun);
	facing = ((kind & SLOP_VERT_BOTH) != 0) ? fabsf(facing) : facing;
	float reach = 0.0f;
	*sunShare = 0.0f;
	if (facing > 0.0f)
	{
		enum
		{
			SUN_RAYS = 4
		};
		for (s32 i = 0; i < SUN_RAYS; i++)
		{
			const float a = turn + (float)i * 1.5708f;
			const struct SlopV3 wide = Slop_Add(sun, Slop_V3(cosf(a) * 0.045f, 0.0f, sinf(a) * 0.045f));
			reach += SlopCup_RayBlocked(from, Slop_Add(from, Slop_Mul(wide, 9000.0f))) ? 0.0f : 1.0f / SUN_RAYS;
		}
		// A roof overhead is not something ray tracing should light through.
		*sunShare = facing * Slop_Step(0.02f, 0.25f, SLOP_MAX(open, reach));
		reach = castSun ? reach : 1.0f;
		light = Slop_Rgb(light.r + SLOP_SUN_RED * facing * reach, light.g + SLOP_SUN_GREEN * facing * reach, light.b + SLOP_SUN_BLUE * facing * reach);
	}

	for (s32 i = 0; i < t->lampCount; i++)
	{
		const struct SlopLamp *lamp = &t->lamp[i];
		const struct SlopV3 to = Slop_Sub(lamp->pos, from);
		const float d2 = Slop_Dot(to, to);
		if (d2 >= lamp->radius * lamp->radius)
		{
			continue;
		}
		const float d = sqrtf(d2);
		const float wrap = Slop_Clamp((Slop_Dot(n, to) / SLOP_MAX(d, 1.0f) + 0.35f) / 1.35f, 0.0f, 1.0f);
		const float fade = 1.0f - d / lamp->radius;
		const float amount = wrap * fade * fade * 1.25f;
		if ((amount > 0.01f) && !SlopCup_RayBlocked(from, lamp->pos))
		{
			light = Slop_Rgb(light.r + lamp->color.r * amount, light.g + lamp->color.g * amount, light.b + lamp->color.b * amount);
		}
	}
	return light;
}

#define SLOP_BAKE_BATCH 256

internal void Slop_BakeJob(void *context, s32 batch)
{
	struct SlopTrack *t = (struct SlopTrack *)context;
	const s32 end = SLOP_MIN((batch + 1) * SLOP_BAKE_BATCH, t->vertCount);
	for (s32 i = batch * SLOP_BAKE_BATCH; i < end; i++)
	{
		const u8 kind = s_slopRays.kind[i];
		const struct SlopV3 n = s_slopRays.normal[i];
		float share = 0.0f;
		struct SlopRgb light = SlopCup_LightAt(t->pos[i], n, kind, true, &share);
		const struct SlopRgb tint = t->tint[i];
		light = Slop_Rgb(light.r * tint.r, light.g * tint.g, light.b * tint.b);
		if ((kind & SLOP_VERT_GLOW) != 0)
		{
			light = Slop_Rgb(SLOP_MAX(light.r, 1.05f), SLOP_MAX(light.g, 1.05f), SLOP_MAX(light.b, 1.05f));
		}
		t->light[i] = light;
		t->sunShare[i] = share;
	}
}

void SlopCup_BakeLight(void)
{
	struct SlopTrack *t = SlopCup_Track();
	Slop_VertexNormals();
	Platform_RunJobs(Slop_BakeJob, t, (t->vertCount + SLOP_BAKE_BATCH - 1) / SLOP_BAKE_BATCH);
}

#endif
