#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_display.h>
#include <platform/native_jobs.h>

// Slop Cup: light and lines of sight, both worked out once while loading. Rays
// go through a small tree over the track's big faces.

#if defined(CTR_NATIVE)

#define SLOP_RAY_LEAF 4

struct SlopTri
{
	struct SlopV3 a, ab, ac;
	s32 owner; // twice the block's number, plus one for its second half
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

internal void Slop_AddRayTri(struct SlopV3 a, struct SlopV3 b, struct SlopV3 c, s32 owner)
{
	const s32 i = s_slopRays.triCount++;
	s_slopRays.unsorted[i].a = a;
	s_slopRays.unsorted[i].ab = Slop_Sub(b, a);
	s_slopRays.unsorted[i].ac = Slop_Sub(c, a);
	s_slopRays.middle[i] = Slop_Mul(Slop_Add(a, Slop_Add(b, c)), 1.0f / 3.0f);
	s_slopRays.order[i] = i;
	s_slopRays.unsorted[i].owner = owner;
}

// all: with what throws no shadow too, such as leaves and water.
void SlopCup_BuildRays(b32 all)
{
	const struct SlopTrack *t = SlopCup_Track();
	s_slopRays.triCount = 0;
	s_slopRays.nodeCount = 0;
	for (s32 i = 0; i < t->blockCount; i++)
	{
		const struct SlopBlock *b = &t->block[i];
		if ((b->flags & (SLOP_BLOCK_HIDDEN | SLOP_BLOCK_SHINE | (all ? 0 : SLOP_BLOCK_NO_SHADOW))) == 0)
		{
			Slop_AddRayTri(t->pos[b->v[0]], t->pos[b->v[1]], t->pos[b->v[2]], i * 2);
			Slop_AddRayTri(t->pos[b->v[1]], t->pos[b->v[3]], t->pos[b->v[2]], i * 2 + 1);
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

// The colour of a block's picture there (0 to 1 across and down); false where it has a hole.
internal b32 Slop_BlockTexel(const struct SlopBlock *b, float s, float t, struct SlopRgb *out)
{
	const s32 face = ((s >= 0.5f) ? 1 : 0) + ((t >= 0.5f) ? 2 : 0);
	const void *tex = b->tex[face];
	if (((u32)tex & 1u) != 0)
	{
		tex = *(const void *const *)((u32)tex & ~1u);
	}
	const struct TextureLayout *l = &((const struct IconGroup4 *)tex)->middle;
	const float x = Slop_Clamp(s * 2.0f - ((s >= 0.5f) ? 1.0f : 0.0f), 0.0f, 1.0f), y = Slop_Clamp(t * 2.0f - ((t >= 0.5f) ? 1.0f : 0.0f), 0.0f, 1.0f);
	const s32 u = (s32)(Slop_Lerp(Slop_Lerp((float)l->u0, (float)l->u1, x), Slop_Lerp((float)l->u2, (float)l->u3, x), y) + 0.5f);
	const s32 v = (s32)(Slop_Lerp(Slop_Lerp((float)l->v0, (float)l->v1, x), Slop_Lerp((float)l->v2, (float)l->v3, x), y) + 0.5f);
	const u16 *bank = NativeRenderer_LockTextureBank();
	const s32 px = (l->tpage & 0xf) * 64, py = ((l->tpage >> 4) & 1) * 256 + (NATIVE_TPAGE_BANK_OF(l->tpage) - 1) * 512;
	const u32 index = (bank[(py + v) * VRAM_WIDTH + px + (u >> 1)] >> ((u & 1) * 8)) & 0xffu;
	const u32 c = bank[(l->clut >> 6) * VRAM_WIDTH + (l->clut & 0x3f) * 16 + (s32)index];
	*out = Slop_Rgb((float)(c & 31u) / 31.0f, (float)((c >> 5) & 31u) / 31.0f, (float)((c >> 10) & 31u) / 31.0f);
	return c != 0;
}

// The first thing in the way, and where on it.
b32 SlopCup_RayHit(struct SlopV3 from, struct SlopV3 dir, float reach, struct SlopHit *hit)
{
	const struct SlopTrack *track = SlopCup_Track();
	const struct SlopV3 inv = {1.0f / ((fabsf(dir.x) > 1e-6f) ? dir.x : 1e-6f), 1.0f / ((fabsf(dir.y) > 1e-6f) ? dir.y : 1e-6f),
	                           1.0f / ((fabsf(dir.z) > 1e-6f) ? dir.z : 1e-6f)};
	s32 stack[64], depth = 0;
	b32 found = false;
	stack[depth++] = 0;
	hit->away = reach;
	while (depth > 0)
	{
		const s32 index = stack[--depth];
		const struct SlopRayNode *n = &s_slopRays.node[index];
		const float x0 = (n->lo.x - from.x) * inv.x, x1 = (n->hi.x - from.x) * inv.x;
		const float y0 = (n->lo.y - from.y) * inv.y, y1 = (n->hi.y - from.y) * inv.y;
		const float z0 = (n->lo.z - from.z) * inv.z, z1 = (n->hi.z - from.z) * inv.z;
		const float in = SLOP_MAX(SLOP_MAX(SLOP_MIN(x0, x1), SLOP_MIN(y0, y1)), SLOP_MAX(SLOP_MIN(z0, z1), 0.0f));
		const float out = SLOP_MIN(SLOP_MIN(SLOP_MAX(x0, x1), SLOP_MAX(y0, y1)), SLOP_MIN(SLOP_MAX(z0, z1), hit->away));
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
			if (fabsf(det) < 1e-6f)
			{
				continue;
			}
			const float f = 1.0f / det;
			const struct SlopV3 s = Slop_Sub(from, t->a), q = Slop_Cross(s, t->ab);
			const float u = Slop_Dot(s, p) * f, v = Slop_Dot(dir, q) * f, d = Slop_Dot(t->ac, q) * f;
			if ((u < 0.0f) || (v < 0.0f) || (u + v > 1.0f) || (d <= 0.0f) || (d >= hit->away))
			{
				continue;
			}
			const b32 second = (t->owner & 1) != 0;
			const float across = second ? 1.0f - v : u, down = second ? u + v : v;
			struct SlopRgb c;
			if (Slop_BlockTexel(&track->block[t->owner >> 1], across, down, &c))
			{
				hit->block = t->owner >> 1;
				hit->across = across;
				hit->down = down;
				hit->away = d;
				hit->color = c;
				found = true;
			}
		}
	}
	return found;
}

// What it looks like there in one kind of weather.
internal struct SlopRgb Slop_BlockColor(const struct SlopHit *hit, s32 kind)
{
	local_persist const u8 faces[4][4] = {{0, 4, 5, 6}, {4, 1, 6, 7}, {5, 6, 2, 8}, {6, 7, 8, 3}};
	const struct SlopBlock *b = &SlopCup_Track()->block[hit->block];
	const struct SlopRgb *light = SlopCup_LightOf(kind);
	const s32 right = (hit->across >= 0.5f) ? 1 : 0, low = (hit->down >= 0.5f) ? 1 : 0;
	const float x = hit->across * 2.0f - (float)right, y = hit->down * 2.0f - (float)low;
	const u8 *f = faces[right + low * 2];
	const struct SlopRgb c = Slop_Mix(Slop_Mix(light[b->v[f[0]]], light[b->v[f[1]]], x), Slop_Mix(light[b->v[f[2]]], light[b->v[f[3]]], x), y);
	return Slop_Rgb(c.r * hit->color.r, c.g * hit->color.g, c.b * hit->color.b);
}

// ------------------------------------------------------------------ baking

#define SLOP_VERT_GLOW 1
#define SLOP_VERT_BOTH 2 // seen from both sides

struct SlopV3 SlopCup_SunDirection(const struct SlopDaylight *day)
{
	const float az = day->azimuth * 3.14159265f / 180.0f, el = day->elevation * 3.14159265f / 180.0f;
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

internal struct SlopRgb Slop_LightAt(const struct SlopDaylight *day, struct SlopV3 pos, struct SlopV3 n, u8 kind)
{
	const struct SlopTrack *t = SlopCup_Track();
	const struct SlopV3 sun = SlopCup_SunDirection(day);
	const struct SlopV3 from = Slop_Add(pos, Slop_Mul(n, 14.0f));
	const float turn = Slop_Hash((s32)pos.x, (s32)pos.z, (s32)pos.y) * 6.283f;
	struct SlopRgb light = Slop_Rgb(0.0f, 0.0f, 0.0f);

	// The sky: one colour from above, another along the horizon. Rays that end on
	// something bring back a little of its colour.
	enum
	{
		SKY_RAYS = 14
	};
	for (s32 i = 0; i < SKY_RAYS; i++)
	{
		const struct SlopV3 d = Slop_SkyRay(n, i, SKY_RAYS, turn);
		struct SlopRgb c;
		if (SlopCup_RayBlocked(from, Slop_Add(from, Slop_Mul(d, 4200.0f))))
		{
			const b32 near = SlopCup_RayBlocked(from, Slop_Add(from, Slop_Mul(d, 420.0f)));
			c = near ? day->close : day->away;
		}
		else
		{
			c = (d.y < -0.05f) ? day->below : Slop_Mix(day->horizon, day->zenith, Slop_Clamp(d.y * 1.6f, 0.0f, 1.0f));
		}
		light.r += c.r / SKY_RAYS;
		light.g += c.g / SKY_RAYS;
		light.b += c.b / SKY_RAYS;
	}

	// The sun, with an edge a few rays soft.
	float facing = Slop_Dot(n, sun);
	facing = ((kind & SLOP_VERT_BOTH) != 0) ? fabsf(facing) : facing;
	float reach = 0.0f;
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
		light = Slop_Rgb(light.r + day->sun.r * facing * reach, light.g + day->sun.g * facing * reach, light.b + day->sun.b * facing * reach);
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
	const struct SlopRgb glow = SlopCup_LiquidGlow(pos, n);
	return Slop_Rgb(light.r + glow.r, light.g + glow.g, light.b + glow.b);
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
		const struct SlopRgb tint = t->tint[i];
		for (s32 k = 0; k < SlopCup_Weathers(); k++)
		{
			struct SlopRgb light = Slop_LightAt(SlopCup_DaylightOf(k), t->pos[i], n, kind);
			light = Slop_Rgb(light.r * tint.r, light.g * tint.g, light.b * tint.b);
			if ((kind & SLOP_VERT_GLOW) != 0)
			{
				// Some of it shines more than the rest.
				const float own = (tint.r > 1.2f) ? tint.r : 1.05f;
				const struct SlopRgb hue = Slop_Scale(tint, own / SLOP_MAX(tint.r, 0.01f));
				light = Slop_Rgb(SLOP_MAX(light.r, hue.r), SLOP_MAX(light.g, hue.g), SLOP_MAX(light.b, hue.b));
			}
			SlopCup_LightOf(k)[i] = light;
		}
	}
}

void SlopCup_BakeLight(void)
{
	struct SlopTrack *t = SlopCup_Track();
	SlopCup_WeatherRoom();
	Slop_VertexNormals();
	Platform_RunJobs(Slop_BakeJob, t, (t->vertCount + SLOP_BAKE_BATCH - 1) / SLOP_BAKE_BATCH);
}

#endif
