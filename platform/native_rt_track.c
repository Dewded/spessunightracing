#include "platform/native_rt.h"

// Special Nights RT lighting: what the track itself has to say about light.
//
// The game hands over the pieces of its surface (a quarter of a track quad each)
// once per level. From them come:
// - turbo pads: which pieces show the pad's picture, so that it glows as a whole;
// - lamps: the PS1 painted their glow into the track's corner colours. A lamp is a
//   piece with a bright, rare picture where that painted light is brighter than
//   around it, or, without such a picture, just the middle of a painted pool;
// - how much of the sky can be seen from a place, for headlights that turn on in
//   tunnels.

#define NATIVE_RT_GLOW_CAPACITY 4096 // pieces of pads and lamps
#define NATIVE_RT_GLOW_CELLS    4096
#define NATIVE_RT_GLOW_CELL     512.0f
#define NATIVE_RT_LAMP_CAPACITY 256
#define NATIVE_RT_LAMP_LIGHTS   12 // at once
#define NATIVE_RT_LAMP_SAMPLES  3  // rays per lamp and frame, to see whether it lights anything in the picture
#define NATIVE_RT_FACE_CELL     800.0f
#define NATIVE_RT_FACE_AROUND   1600.0f // how far "around here" reaches when judging painted light
#define NATIVE_RT_PICTURE_LIMIT 1024

enum
{
	NATIVE_RT_GLOW_PAD,
	NATIVE_RT_GLOW_LAMP,
};

struct NativeRtGlowFace
{
	float corner[4][3]; // around the piece
	float normal[3];
	float bmin[3];
	float bmax[3];
	s16 kind;
	s16 source; // which pad light or lamp
};

struct NativeRtLamp
{
	float center[3];
	float normal[3];
	float bmin[3];
	float bmax[3];
	float pos[3]; // of its light, a little off the surface
	float color[3];
	float radius;
	float score; // how sure it is one, 0-1
	float seen;  // fades in while it lights something in the picture
	float unseen; // steps of the game since it last did
};

// A piece while the level is looked through.
struct NativeRtFaceInfo
{
	float center[3];
	float normal[3];
	float size; // across
	float area;
	float light;  // painted light: brightest channel, 1 is neutral
	float bright; // how bright its picture's brightest part is drawn, 0-1
	float contrast;
	float score;
	float brightColor[3];
	s32 picture;
	s32 lamp;
	s32 next; // in its grid cell
	b32 glows;
};

struct NativeRtPicture
{
	u32 key;
	s32 count;  // pieces that show it
	s32 onPads; // of which on turbo pads
	s32 judged; // of which looked at as lamps
	float bright;
	float contrast;
};

struct NativeRtTrack
{
	struct NativeRtGlowFace glow[NATIVE_RT_GLOW_CAPACITY];
	s32 glowCount;
	s32 cellFirst[NATIVE_RT_GLOW_CELLS + 1]; // into cellFaces
	s32 *cellFaces;
	struct NativeRtLamp lamps[NATIVE_RT_LAMP_CAPACITY];
	s32 lampCount;
	float finder; // the setting the level mesh's glow was written for
	u32 random;
};

global_variable struct NativeRtTrack s_nativeRtTrack;

internal float NativeRt_Dot3(const float *a, const float *b)
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

internal float NativeRt_Distance(const float *a, const float *b)
{
	const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
	return sqrtf(NativeRt_Dot3(d, d));
}

internal float NativeRt_Ramp(float from, float to, float x)
{
	const float t = SDL_clamp((x - from) / (to - from), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

//--------------------------------------------------------------------------------------------
// Rays against the level mesh

// How far a ray gets, at most reach.
internal float NativeRt_LevelRay(const float *from, const float *dir, float reach)
{
	const struct NativeRtStatic *st = &s_nativeRtDraw.levelMesh;
	s32 stack[64];
	s32 depth = 0;
	float inv[3];
	if (!st->loaded || (st->nodeCount == 0))
	{
		return reach;
	}
	for (int i = 0; i < 3; i++)
	{
		inv[i] = 1.0f / ((fabsf(dir[i]) > 1e-8f) ? dir[i] : 1e-8f);
	}
	stack[depth++] = 0;
	while (depth > 0)
	{
		const struct NativeRtNode *node = &st->nodes[stack[--depth]];
		float enter = 0.0f;
		float leave = reach;
		for (int i = 0; i < 3; i++)
		{
			const float a = (node->bmin[i] - from[i]) * inv[i];
			const float b = (node->bmax[i] - from[i]) * inv[i];
			enter = SDL_max(enter, SDL_min(a, b));
			leave = SDL_min(leave, SDL_max(a, b));
		}
		if (enter > leave)
		{
			continue;
		}
		if (node->b <= 0.0f)
		{
			if (depth + 2 <= (s32)SDL_arraysize(stack))
			{
				stack[depth++] = (s32)node->a;
				stack[depth++] = (s32)node->a + 1;
			}
			continue;
		}
		for (s32 k = (s32)node->a; k < (s32)node->a + (s32)node->b; k++)
		{
			const struct NativeRtTri *tri = &st->tris[st->index[k]];
			const float p[3] = {dir[1] * tri->e2[2] - dir[2] * tri->e2[1], dir[2] * tri->e2[0] - dir[0] * tri->e2[2],
			                    dir[0] * tri->e2[1] - dir[1] * tri->e2[0]};
			const float det = NativeRt_Dot3(tri->e1, p);
			if (fabsf(det) < 1e-6f)
			{
				continue;
			}
			const float s[3] = {from[0] - tri->v0[0], from[1] - tri->v0[1], from[2] - tri->v0[2]};
			const float u = NativeRt_Dot3(s, p) / det;
			if ((u < 0.0f) || (u > 1.0f))
			{
				continue;
			}
			const float q[3] = {s[1] * tri->e1[2] - s[2] * tri->e1[1], s[2] * tri->e1[0] - s[0] * tri->e1[2], s[0] * tri->e1[1] - s[1] * tri->e1[0]};
			const float v = NativeRt_Dot3(dir, q) / det;
			const float t = NativeRt_Dot3(tri->e2, q) / det;
			if ((v >= 0.0f) && (u + v <= 1.0f) && (t > 1e-3f) && (t < reach))
			{
				reach = t;
			}
		}
	}
	return reach;
}

float NativeRt_SkyOpen(const float *pos)
{
	const float far = 1.0e5f;
	float open = 0.0f;
	float all = 0.0f;
	if (!s_nativeRt.enabled || !s_nativeRtDraw.levelMesh.loaded)
	{
		return -1.0f;
	}
	// Straight up, then around it at 30 and 55 degrees.
	for (int i = 0; i < 13; i++)
	{
		const float tilt = (i == 0) ? 0.0f : ((i < 7) ? 0.5236f : 0.9599f);
		const float turn = (float)i * (6.2831853f / 6.0f) + ((i < 7) ? 0.0f : 0.5236f);
		const float dir[3] = {sinf(tilt) * cosf(turn), s_nativeRt.next.upSign * cosf(tilt), sinf(tilt) * sinf(turn)};
		const float weight = cosf(tilt);
		open += (NativeRt_LevelRay(pos, dir, far) >= far) ? weight : 0.0f;
		all += weight;
	}
	return open / all;
}

//--------------------------------------------------------------------------------------------
// Pieces that glow

internal u32 NativeRt_GlowCell(s32 x, s32 y, s32 z)
{
	return (((u32)x * 73856093u) ^ ((u32)y * 19349663u) ^ ((u32)z * 83492791u)) & (NATIVE_RT_GLOW_CELLS - 1);
}

internal struct NativeRtGlowFace *NativeRt_AddGlowFace(const struct NativeRtFace *face, const struct NativeRtFaceInfo *info, s32 kind, s32 source)
{
	static const int s_around[4] = {0, 1, 3, 2};
	const float off = 24.0f; // how far off the piece what is drawn there may lie
	if (s_nativeRtTrack.glowCount >= NATIVE_RT_GLOW_CAPACITY)
	{
		return NULL;
	}
	struct NativeRtGlowFace *glow = &s_nativeRtTrack.glow[s_nativeRtTrack.glowCount++];
	memcpy(glow->normal, info->normal, sizeof(glow->normal));
	glow->kind = (s16)kind;
	glow->source = (s16)source;
	for (int i = 0; i < 3; i++)
	{
		glow->bmin[i] = 1e30f;
		glow->bmax[i] = -1e30f;
		for (int k = 0; k < 4; k++)
		{
			glow->corner[k][i] = face->pos[s_around[k]][i];
			glow->bmin[i] = SDL_min(glow->bmin[i], glow->corner[k][i]);
			glow->bmax[i] = SDL_max(glow->bmax[i], glow->corner[k][i]);
		}
		glow->bmin[i] -= off;
		glow->bmax[i] += off;
	}
	return glow;
}

// Sorts the glowing pieces into cells.
internal void NativeRt_IndexGlow(void)
{
	struct NativeRtTrack *track = &s_nativeRtTrack;
	free(track->cellFaces);
	track->cellFaces = NULL;
	memset(track->cellFirst, 0, sizeof(track->cellFirst));
	// Counted first, then filled in.
	for (int pass = 0; pass < 2; pass++)
	{
		for (s32 f = track->glowCount - 1; f >= 0; f--)
		{
			const struct NativeRtGlowFace *glow = &track->glow[f];
			s32 lo[3];
			s32 hi[3];
			for (int i = 0; i < 3; i++)
			{
				lo[i] = NativeRt_Floor(glow->bmin[i] / NATIVE_RT_GLOW_CELL);
				hi[i] = SDL_min(NativeRt_Floor(glow->bmax[i] / NATIVE_RT_GLOW_CELL), lo[i] + 7);
			}
			for (s32 z = lo[2]; z <= hi[2]; z++)
			{
				for (s32 y = lo[1]; y <= hi[1]; y++)
				{
					for (s32 x = lo[0]; x <= hi[0]; x++)
					{
						const u32 cell = NativeRt_GlowCell(x, y, z);
						if (pass == 0)
						{
							track->cellFirst[cell]++;
						}
						else
						{
							track->cellFaces[--track->cellFirst[cell]] = f;
						}
					}
				}
			}
		}
		if (pass == 0)
		{
			for (s32 i = 1; i <= NATIVE_RT_GLOW_CELLS; i++)
			{
				track->cellFirst[i] += track->cellFirst[i - 1];
			}
			const s32 total = track->cellFirst[NATIVE_RT_GLOW_CELLS];
			track->cellFaces = (total > 0) ? (s32 *)malloc(sizeof(s32) * (size_t)total) : NULL;
			if (track->cellFaces == NULL)
			{
				memset(track->cellFirst, 0, sizeof(track->cellFirst));
				return;
			}
		}
	}
}

internal b32 NativeRt_LampIsOn(const struct NativeRtLamp *lamp)
{
	return lamp->score > 1.0f - s_nativeRtDraw.now.lampFinder;
}

internal b32 NativeRt_GlowContains(const struct NativeRtGlowFace *glow, const float *p)
{
	const float slack = 4.0f;
	for (int i = 0; i < 3; i++)
	{
		if ((p[i] < glow->bmin[i]) || (p[i] > glow->bmax[i]))
		{
			return false;
		}
	}
	const float d[3] = {p[0] - glow->corner[0][0], p[1] - glow->corner[0][1], p[2] - glow->corner[0][2]};
	if (fabsf(NativeRt_Dot3(d, glow->normal)) > 24.0f)
	{
		return false;
	}
	// Inside every edge, seen along the normal. Which way round is not known.
	int left = 0;
	int right = 0;
	for (int k = 0; k < 4; k++)
	{
		const float *a = glow->corner[k];
		const float *b = glow->corner[(k + 1) & 3];
		const float e[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
		const float length = sqrtf(NativeRt_Dot3(e, e));
		if (length < 1e-3f)
		{
			continue;
		}
		const float *n = glow->normal;
		const float out[3] = {(e[1] * n[2] - e[2] * n[1]) / length, (e[2] * n[0] - e[0] * n[2]) / length, (e[0] * n[1] - e[1] * n[0]) / length};
		const float q[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
		const float side = NativeRt_Dot3(q, out);
		left |= side > slack;
		right |= side < -slack;
	}
	return !(left && right);
}

// The glowing piece a point of the track lies on, or NULL.
internal const struct NativeRtGlowFace *NativeRt_FindGlowAt(const float *p)
{
	const struct NativeRtTrack *track = &s_nativeRtTrack;
	const u32 cell =
	    NativeRt_GlowCell(NativeRt_Floor(p[0] / NATIVE_RT_GLOW_CELL), NativeRt_Floor(p[1] / NATIVE_RT_GLOW_CELL), NativeRt_Floor(p[2] / NATIVE_RT_GLOW_CELL));
	for (s32 i = track->cellFirst[cell]; i < track->cellFirst[cell + 1]; i++)
	{
		const struct NativeRtGlowFace *glow = &track->glow[track->cellFaces[i]];
		if (((glow->kind == NATIVE_RT_GLOW_PAD) || NativeRt_LampIsOn(&track->lamps[glow->source])) && NativeRt_GlowContains(glow, p))
		{
			return glow;
		}
	}
	return NULL;
}

// The same for a triangle. Far away one may cover more than the glowing piece in
// its middle: it glows if most of it lies on such pieces.
internal const struct NativeRtGlowFace *NativeRt_FindGlow(const struct NativeRtTri *tri)
{
	const struct NativeRtGlowFace *glow = (s_nativeRtTrack.glowCount > 0) ? NativeRt_FindGlowAt(tri->centroid) : NULL;
	if (glow == NULL)
	{
		return NULL;
	}
	int inside = 0;
	for (int k = 0; k < 3; k++)
	{
		float p[3];
		for (int i = 0; i < 3; i++)
		{
			const float corner = tri->v0[i] + ((k == 1) ? tri->e1[i] : 0.0f) + ((k == 2) ? tri->e2[i] : 0.0f);
			p[i] = corner + (tri->centroid[i] - corner) * 0.15f;
		}
		inside += (NativeRt_GlowContains(glow, p) || (NativeRt_FindGlowAt(p) != NULL)) ? 1 : 0;
	}
	return (inside >= 2) ? glow : NULL;
}

internal struct NativeRtPadLight *NativeRt_GlowPad(const struct NativeRtGlowFace *glow)
{
	return ((glow != NULL) && (glow->kind == NATIVE_RT_GLOW_PAD)) ? &s_nativeRtDraw.padLights[glow->source] : NULL;
}

//--------------------------------------------------------------------------------------------
// Looking through the level

struct NativeRtFaceGrid
{
	s32 first[NATIVE_RT_GLOW_CELLS];
	struct NativeRtFaceInfo *info;
	const struct NativeRtFace *faces;
	s32 count;
};

// Walks the pieces whose centre may lie within reach of a point. Start with
// *at = -1; cells can share a list, so a piece may come by twice.
struct NativeRtFaceWalk
{
	s32 lo[3];
	s32 hi[3];
	s32 cell[3];
	s32 at;
};

internal void NativeRt_WalkStart(struct NativeRtFaceWalk *walk, const float *p, float reach)
{
	for (int i = 0; i < 3; i++)
	{
		walk->lo[i] = NativeRt_Floor((p[i] - reach) / NATIVE_RT_FACE_CELL);
		walk->hi[i] = NativeRt_Floor((p[i] + reach) / NATIVE_RT_FACE_CELL);
		walk->cell[i] = walk->lo[i];
	}
	walk->cell[0]--;
	walk->at = -1;
}

internal struct NativeRtFaceInfo *NativeRt_WalkNext(struct NativeRtFaceWalk *walk, const struct NativeRtFaceGrid *grid)
{
	for (;;)
	{
		while (walk->at >= 0)
		{
			struct NativeRtFaceInfo *info = &grid->info[walk->at];
			walk->at = info->next;
			// Only from its own cell, not from another with the same list.
			if ((NativeRt_Floor(info->center[0] / NATIVE_RT_FACE_CELL) == walk->cell[0]) &&
			    (NativeRt_Floor(info->center[1] / NATIVE_RT_FACE_CELL) == walk->cell[1]) &&
			    (NativeRt_Floor(info->center[2] / NATIVE_RT_FACE_CELL) == walk->cell[2]))
			{
				return info;
			}
		}
		if (++walk->cell[0] > walk->hi[0])
		{
			walk->cell[0] = walk->lo[0];
			if (++walk->cell[1] > walk->hi[1])
			{
				walk->cell[1] = walk->lo[1];
				if (++walk->cell[2] > walk->hi[2])
				{
					return NULL;
				}
			}
		}
		walk->at = grid->first[NativeRt_GlowCell(walk->cell[0], walk->cell[1], walk->cell[2])];
	}
}

internal s32 NativeRt_PictureIndex(struct NativeRtPicture *pictures, u32 key)
{
	u32 slot = (key * 2654435761u) >> 20;
	for (s32 tries = 0; tries < NATIVE_RT_PICTURE_LIMIT; tries++, slot++)
	{
		struct NativeRtPicture *picture = &pictures[slot % NATIVE_RT_PICTURE_LIMIT];
		if ((picture->key == key) || (picture->key == 0))
		{
			picture->key = key;
			return (s32)(slot % NATIVE_RT_PICTURE_LIMIT);
		}
	}
	return -1;
}

internal void NativeRt_StudyFaces(struct NativeRtFaceGrid *grid, struct NativeRtPicture *pictures)
{
	s32 up = 0;
	for (s32 f = 0; f < grid->count; f++)
	{
		const struct NativeRtFace *face = &grid->faces[f];
		struct NativeRtFaceInfo *info = &grid->info[f];
		const float a[3] = {face->pos[3][0] - face->pos[0][0], face->pos[3][1] - face->pos[0][1], face->pos[3][2] - face->pos[0][2]};
		const float b[3] = {face->pos[2][0] - face->pos[1][0], face->pos[2][1] - face->pos[1][1], face->pos[2][2] - face->pos[1][2]};
		const float n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
		const float length = sqrtf(NativeRt_Dot3(n, n));
		memset(info, 0, sizeof(*info));
		for (int i = 0; i < 3; i++)
		{
			info->center[i] = (face->pos[0][i] + face->pos[1][i] + face->pos[2][i] + face->pos[3][i]) * 0.25f;
			info->normal[i] = (length > 0.0f) ? n[i] / length : 0.0f;
		}
		info->area = length * 0.5f;
		info->size = sqrtf(SDL_max(NativeRt_Dot3(a, a), NativeRt_Dot3(b, b)));
		info->light = SDL_max(face->light[0], SDL_max(face->light[1], face->light[2]));
		info->contrast = 1.0f;
		info->lamp = -1;
		info->picture = (face->picture != 0) ? NativeRt_PictureIndex(pictures, face->picture) : -1;
		if (info->picture >= 0)
		{
			pictures[info->picture].count++;
		}
		if (face->ground)
		{
			up += (info->normal[1] * s_nativeRt.next.upSign > 0.0f) ? 1 : -1;
		}
	}

	memset(grid->first, 0xff, sizeof(grid->first));
	for (s32 f = 0; f < grid->count; f++)
	{
		struct NativeRtFaceInfo *info = &grid->info[f];
		// The game winds all its quads alike; what is driven on faces up.
		for (int i = 0; (up < 0) && (i < 3); i++)
		{
			info->normal[i] = -info->normal[i];
		}
		const u32 cell = NativeRt_GlowCell(NativeRt_Floor(info->center[0] / NATIVE_RT_FACE_CELL), NativeRt_Floor(info->center[1] / NATIVE_RT_FACE_CELL),
		                                   NativeRt_Floor(info->center[2] / NATIVE_RT_FACE_CELL));
		info->next = grid->first[cell];
		grid->first[cell] = f;
	}
}

// Whether a piece lies on a pad's trigger quad, or the quad's middle on the piece.
internal b32 NativeRt_FaceOnPad(const struct NativeRtFace *face, const struct NativeRtFaceInfo *info, const struct NativeRtPad *pad)
{
	const float height = 32.0f;
	float middle[3];
	for (int i = 0; i < 3; i++)
	{
		if ((info->center[i] < pad->bmin[i] - info->size - height) || (info->center[i] > pad->bmax[i] + info->size + height))
		{
			return false;
		}
		middle[i] = (pad->corner[0][i] + pad->corner[1][i] + pad->corner[2][i] + pad->corner[3][i]) * 0.25f;
	}
	if (fabsf(NativeRt_Dot3(info->normal, pad->normal)) < 0.8f)
	{
		return false;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		static const int s_around[4] = {0, 1, 3, 2};
		const float *p = (pass == 0) ? info->center : middle;
		const float *n = (pass == 0) ? pad->normal : info->normal;
		const float *other = (pass == 0) ? middle : info->center;
		const float d[3] = {p[0] - other[0], p[1] - other[1], p[2] - other[2]};
		if (fabsf(NativeRt_Dot3(d, n)) > height)
		{
			continue;
		}
		int left = 0;
		int right = 0;
		for (int k = 0; k < 4; k++)
		{
			const float *a = (pass == 0) ? pad->corner[s_around[k]] : face->pos[s_around[k]];
			const float *b = (pass == 0) ? pad->corner[s_around[(k + 1) & 3]] : face->pos[s_around[(k + 1) & 3]];
			const float e[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
			const float q[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
			const float c[3] = {e[1] * q[2] - e[2] * q[1], e[2] * q[0] - e[0] * q[2], e[0] * q[1] - e[1] * q[0]};
			const float side = NativeRt_Dot3(c, n);
			left |= side > 0.0f;
			right |= side < 0.0f;
		}
		if (!(left && right))
		{
			return true;
		}
	}
	return false;
}

internal s32 NativeRt_PadLightOf(const struct NativeRtPad *pad)
{
	for (s32 l = 0; l < s_nativeRtDraw.padLightCount; l++)
	{
		const struct NativeRtPadLight *light = &s_nativeRtDraw.padLights[l];
		b32 inside = true;
		for (int i = 0; i < 3; i++)
		{
			inside = inside && (pad->bmin[i] >= light->bmin[i] - 1.0f) && (pad->bmax[i] <= light->bmax[i] + 1.0f);
		}
		if (inside)
		{
			return l;
		}
	}
	return -1;
}

// The game only marks where a pad works, with quads of its own that need not match
// what is drawn there. The pad's picture is one that (nearly) only shows up there:
// every piece with it on the pad or right next to it belongs to the pad. The road
// around it shows up everywhere.
internal void NativeRt_FindPadFaces(struct NativeRtFaceGrid *grid, struct NativeRtPicture *pictures)
{
	s32 *onPad = (s32 *)malloc(sizeof(s32) * (size_t)grid->count); // the pad light, or -1
	if (onPad == NULL)
	{
		return;
	}
	memset(onPad, 0xff, sizeof(s32) * (size_t)grid->count);
	b32 hasPicture[NATIVE_RT_PAD_LIGHTS] = {0};
	for (s32 i = 0; i < s_nativeRtDraw.padCount; i++)
	{
		const struct NativeRtPad *pad = &s_nativeRtDraw.pads[i];
		const s32 light = NativeRt_PadLightOf(pad);
		float middle[3];
		for (int k = 0; k < 3; k++)
		{
			middle[k] = (pad->bmin[k] + pad->bmax[k]) * 0.5f;
		}
		struct NativeRtFaceWalk walk;
		struct NativeRtFaceInfo *info;
		NativeRt_WalkStart(&walk, middle, NativeRt_Distance(pad->bmin, pad->bmax) * 0.5f + 400.0f);
		while ((light >= 0) && ((info = NativeRt_WalkNext(&walk, grid)) != NULL))
		{
			const s32 f = (s32)(info - grid->info);
			if ((onPad[f] < 0) && NativeRt_FaceOnPad(&grid->faces[f], info, pad))
			{
				onPad[f] = light;
				if (info->picture >= 0)
				{
					pictures[info->picture].onPads++;
				}
			}
		}
	}

	for (s32 f = 0; f < grid->count; f++)
	{
		struct NativeRtFaceInfo *info = &grid->info[f];
		if ((onPad[f] >= 0) && (info->picture >= 0) && (pictures[info->picture].onPads * 6 >= pictures[info->picture].count))
		{
			hasPicture[onPad[f]] = true;
			info->glows = true;
		}
	}
	// Pieces with the pad's picture that stick out of the marked quads.
	for (b32 more = true; more;)
	{
		more = false;
		for (s32 f = 0; f < grid->count; f++)
		{
			struct NativeRtFaceInfo *info = &grid->info[f];
			struct NativeRtFaceWalk walk;
			struct NativeRtFaceInfo *other;
			if (info->glows || (info->picture < 0) || (pictures[info->picture].onPads * 6 < SDL_max(pictures[info->picture].count, 1)))
			{
				continue;
			}
			NativeRt_WalkStart(&walk, info->center, info->size * 1.5f);
			while ((other = NativeRt_WalkNext(&walk, grid)) != NULL)
			{
				const float reach = (info->size + other->size) * 0.5f;
				if (other->glows && (other->picture == info->picture) && (NativeRt_Distance(info->center, other->center) < reach) &&
				    (fabsf(NativeRt_Dot3(info->normal, other->normal)) > 0.7f))
				{
					onPad[f] = onPad[other - grid->info];
					info->glows = more = true;
					break;
				}
			}
		}
	}

	// The light of a pad comes from the middle of what glows.
	float bmin[NATIVE_RT_PAD_LIGHTS][3];
	float bmax[NATIVE_RT_PAD_LIGHTS][3];
	for (s32 l = 0; l < NATIVE_RT_PAD_LIGHTS; l++)
	{
		NativeRt_BoundsReset(bmin[l], bmax[l]);
	}
	for (s32 f = 0; f < grid->count; f++)
	{
		struct NativeRtFaceInfo *info = &grid->info[f];
		const s32 light = onPad[f];
		// A picture of its own was not found: all that lies on the marked quads.
		info->glows = info->glows || ((light >= 0) && !hasPicture[light]);
		if (!info->glows)
		{
			continue;
		}
		NativeRt_AddGlowFace(&grid->faces[f], info, NATIVE_RT_GLOW_PAD, light);
		for (int k = 0; k < 4; k++)
		{
			NativeRt_BoundsGrow(bmin[light], bmax[light], grid->faces[f].pos[k], grid->faces[f].pos[k]);
		}
	}
	for (s32 l = 0; l < s_nativeRtDraw.padLightCount; l++)
	{
		if (bmin[l][0] <= bmax[l][0])
		{
			memcpy(s_nativeRtDraw.padLights[l].bmin, bmin[l], sizeof(bmin[l]));
			memcpy(s_nativeRtDraw.padLights[l].bmax, bmax[l], sizeof(bmax[l]));
		}
	}
	free(onPad);
}

// How much brighter the track is painted right here than around here.
internal float NativeRt_PaintedContrast(const struct NativeRtFaceGrid *grid, const struct NativeRtFaceInfo *info)
{
	struct NativeRtFaceWalk walk;
	const struct NativeRtFaceInfo *other;
	const float near = SDL_max(info->size * 1.5f, 300.0f);
	float around[2] = {0.0f, 0.0f};
	float close[2] = {0.0f, 0.0f};
	NativeRt_WalkStart(&walk, info->center, NATIVE_RT_FACE_AROUND);
	while ((other = NativeRt_WalkNext(&walk, grid)) != NULL)
	{
		const float d = NativeRt_Distance(info->center, other->center);
		float *sum = (d < near) ? close : around;
		if (d < NATIVE_RT_FACE_AROUND)
		{
			sum[0] += other->light * other->area;
			sum[1] += other->area;
		}
	}
	if ((around[1] <= 0.0f) || (close[1] <= 0.0f))
	{
		return 1.0f;
	}
	return SDL_max(info->light, close[0] / close[1]) / SDL_max(around[0] / around[1], 0.1f);
}

internal float NativeRt_LampScore(float bright, float contrast)
{
	return NativeRt_Ramp(0.55f, 0.90f, bright) * (0.3f + 0.7f * NativeRt_Ramp(1.08f, 1.5f, contrast));
}

// Peak 1, and never without a little of every colour.
internal void NativeRt_LampColor(const float *color, float *out)
{
	const float luma = color[0] * 0.299f + color[1] * 0.587f + color[2] * 0.114f;
	float peak = 1e-3f;
	for (int i = 0; i < 3; i++)
	{
		out[i] = SDL_max(color[i], luma * 0.25f);
		peak = SDL_max(peak, out[i]);
	}
	for (int i = 0; i < 3; i++)
	{
		out[i] /= peak;
	}
}

// How far the painted glow around a lamp reaches, as the radius of a light.
internal float NativeRt_LampRadius(const struct NativeRtFaceGrid *grid, const float *center, float across)
{
	enum
	{
		RINGS = 10
	};
	const float ring = 300.0f;
	float sum[RINGS][2] = {{0.0f}};
	struct NativeRtFaceWalk walk;
	const struct NativeRtFaceInfo *info;
	NativeRt_WalkStart(&walk, center, ring * RINGS);
	while ((info = NativeRt_WalkNext(&walk, grid)) != NULL)
	{
		const s32 r = (s32)(NativeRt_Distance(info->center, center) / ring);
		if (r < RINGS)
		{
			sum[r][0] += info->light * info->area;
			sum[r][1] += info->area;
		}
	}
	float level[RINGS];
	float peak = 0.0f;
	float base = 1e30f;
	for (s32 r = 0; r < RINGS; r++)
	{
		level[r] = (sum[r][1] > 0.0f) ? sum[r][0] / sum[r][1] : ((r > 0) ? level[r - 1] : 0.0f);
		peak = SDL_max(peak, level[r]);
		base = (r >= RINGS / 2) ? SDL_min(base, level[r]) : base;
	}
	if (peak > base * 1.1f)
	{
		for (s32 r = 0; r < RINGS; r++)
		{
			if (level[r] < base + (peak - base) * 0.35f)
			{
				return SDL_clamp((float)(r + 1) * ring * 2.0f, 1000.0f, 2600.0f);
			}
		}
	}
	return SDL_clamp(across * 6.0f, 1000.0f, 2000.0f);
}

internal struct NativeRtLamp *NativeRt_NewLamp(void)
{
	if (s_nativeRtTrack.lampCount >= NATIVE_RT_LAMP_CAPACITY)
	{
		return NULL;
	}
	struct NativeRtLamp *lamp = &s_nativeRtTrack.lamps[s_nativeRtTrack.lampCount++];
	memset(lamp, 0, sizeof(*lamp));
	NativeRt_BoundsReset(lamp->bmin, lamp->bmax);
	return lamp;
}

// Bright, rare pictures where the painted light has its peak.
internal void NativeRt_FindLampFaces(struct NativeRtFaceGrid *grid, struct NativeRtPicture *pictures)
{
	const s32 usual = SDL_max(grid->count / 33, 24); // more pieces than this with one picture: hardly lamps
	for (s32 f = 0; f < grid->count; f++)
	{
		struct NativeRtFaceInfo *info = &grid->info[f];
		if (info->glows || (info->picture < 0) || (pictures[info->picture].count > usual * 4))
		{
			continue;
		}
		const struct NativeRtFace *face = &grid->faces[f];
		float drawn = 0.0f;
		float luma = 0.0f;
		NativeRt_TextureBright(face->texture, face->uv, 4, info->brightColor);
		for (int i = 0; i < 3; i++)
		{
			// As bright as the screen can show; the colour itself keeps its hue.
			info->brightColor[i] *= face->light[i];
			const float shown = SDL_min(info->brightColor[i], 1.0f);
			drawn = SDL_max(drawn, shown);
			luma += shown * ((i == 0) ? 0.299f : ((i == 1) ? 0.587f : 0.114f));
		}
		info->bright = drawn * 0.6f + luma * 0.4f;
		if (info->bright < 0.5f)
		{
			continue;
		}
		info->contrast = NativeRt_PaintedContrast(grid, info);
		struct NativeRtPicture *picture = &pictures[info->picture];
		picture->judged++;
		picture->bright += info->bright;
		picture->contrast += info->contrast;
	}

	// One bright spot can be chance. A picture that sits in the middle of painted
	// light wherever it is used is a lamp.
	for (s32 f = 0; f < grid->count; f++)
	{
		struct NativeRtFaceInfo *info = &grid->info[f];
		if (info->glows || (info->bright < 0.5f))
		{
			continue;
		}
		const struct NativeRtPicture *picture = &pictures[info->picture];
		const float k = 1.0f / (float)picture->judged;
		const float all = NativeRt_LampScore(picture->bright * k, picture->contrast * k);
		const float rare = 1.0f - NativeRt_Ramp((float)usual, (float)usual * 4.0f, (float)picture->count);
		const float floor = (info->normal[1] * s_nativeRt.next.upSign > 0.8f) ? 0.6f : 1.0f;
		info->score = rare * floor * (0.5f * all + 0.5f * NativeRt_LampScore(info->bright, info->contrast));
	}

	// Pieces that touch are one lamp.
	for (s32 f = 0; f < grid->count; f++)
	{
		struct NativeRtFaceInfo *seed = &grid->info[f];
		if ((seed->score < 0.05f) || (seed->lamp >= 0))
		{
			continue;
		}
		struct NativeRtLamp *lamp = NativeRt_NewLamp();
		if (lamp == NULL)
		{
			return;
		}
		const s32 index = (s32)(lamp - s_nativeRtTrack.lamps);
		const float largest = 900.0f;
		float weight = 0.0f;
		float color[3] = {0.0f, 0.0f, 0.0f};
		s32 list[64];
		s32 count = 1;
		list[0] = f;
		seed->lamp = index;
		for (s32 at = 0; at < count; at++)
		{
			struct NativeRtFaceInfo *info = &grid->info[list[at]];
			const struct NativeRtFace *face = &grid->faces[list[at]];
			for (int k = 0; k < 4; k++)
			{
				NativeRt_BoundsGrow(lamp->bmin, lamp->bmax, face->pos[k], face->pos[k]);
			}
			const float w = SDL_max(info->area, 1.0f);
			weight += w;
			for (int i = 0; i < 3; i++)
			{
				lamp->center[i] += info->center[i] * w;
				lamp->normal[i] += info->normal[i] * w;
				color[i] += info->brightColor[i] * w;
			}
			lamp->score += info->score * w;

			struct NativeRtFaceWalk walk;
			struct NativeRtFaceInfo *other;
			NativeRt_WalkStart(&walk, info->center, 900.0f);
			while ((count < (s32)SDL_arraysize(list)) && ((other = NativeRt_WalkNext(&walk, grid)) != NULL))
			{
				if ((other->score < 0.05f) || (other->lamp >= 0) ||
				    (NativeRt_Distance(info->center, other->center) > (info->size + other->size) * 0.5f + 16.0f))
				{
					continue;
				}
				b32 fits = true;
				for (int i = 0; i < 3; i++)
				{
					fits = fits && (fabsf(other->center[i] - seed->center[i]) < largest * 0.5f);
				}
				if (fits)
				{
					other->lamp = index;
					list[count++] = (s32)(other - grid->info);
				}
			}
		}
		for (int i = 0; i < 3; i++)
		{
			lamp->center[i] /= weight;
			lamp->normal[i] /= weight;
		}
		lamp->score /= weight;
		NativeRt_LampColor(color, lamp->color);
		lamp->radius = NativeRt_LampRadius(grid, lamp->center, NativeRt_Distance(lamp->bmin, lamp->bmax));
	}
	for (s32 f = 0; f < grid->count; f++)
	{
		if (grid->info[f].lamp >= 0)
		{
			NativeRt_AddGlowFace(&grid->faces[f], &grid->info[f], NATIVE_RT_GLOW_LAMP, grid->info[f].lamp);
		}
	}
}

// Painted pools of light without a lamp in sight: the PS1 had no room for the lamp,
// or it is a model.
internal void NativeRt_FindPools(struct NativeRtFaceGrid *grid)
{
	const s32 lamps = s_nativeRtTrack.lampCount;
	for (s32 f = 0; f < grid->count; f++)
	{
		const struct NativeRtFaceInfo *info = &grid->info[f];
		struct NativeRtFaceWalk walk;
		const struct NativeRtFaceInfo *other;
		if (info->glows || (info->light < 0.6f))
		{
			continue;
		}
		// The brightest piece near here, darker all around.
		float sector[8][2] = {{0.0f}};
		float side[3];
		float ahead[3];
		const float *n = info->normal;
		const float axis[3] = {(fabsf(n[0]) < 0.8f) ? 1.0f : 0.0f, 0.0f, (fabsf(n[0]) < 0.8f) ? 0.0f : 1.0f};
		side[0] = n[1] * axis[2] - n[2] * axis[1];
		side[1] = n[2] * axis[0] - n[0] * axis[2];
		side[2] = n[0] * axis[1] - n[1] * axis[0];
		ahead[0] = n[1] * side[2] - n[2] * side[1];
		ahead[1] = n[2] * side[0] - n[0] * side[2];
		ahead[2] = n[0] * side[1] - n[1] * side[0];
		b32 peak = true;
		NativeRt_WalkStart(&walk, info->center, NATIVE_RT_FACE_AROUND);
		while (peak && ((other = NativeRt_WalkNext(&walk, grid)) != NULL))
		{
			const float d[3] = {other->center[0] - info->center[0], other->center[1] - info->center[1], other->center[2] - info->center[2]};
			const float distance = sqrtf(NativeRt_Dot3(d, d));
			if ((other == info) || (distance > NATIVE_RT_FACE_AROUND))
			{
				continue;
			}
			if (distance < 700.0f)
			{
				peak = (other->light < info->light) || ((other->light == info->light) && (other > info));
				continue;
			}
			const float x = NativeRt_Dot3(d, side);
			const float y = NativeRt_Dot3(d, ahead);
			float *s = sector[(s32)((atan2f(y, x) + 3.1415927f) * (7.999f / 6.2831853f)) & 7];
			s[0] += other->light * other->area;
			s[1] += other->area;
		}
		if (!peak)
		{
			continue;
		}
		s32 there = 0;
		s32 darker = 0;
		float around = 0.0f;
		for (int i = 0; i < 8; i++)
		{
			if (sector[i][1] > 0.0f)
			{
				const float light = sector[i][0] / sector[i][1];
				there++;
				darker += (light < info->light * 0.8f) ? 1 : 0;
				around += light;
			}
		}
		if ((there < 3) || (darker * 8 < there * 7))
		{
			continue;
		}
		const float score = 0.62f * NativeRt_Ramp(1.25f, 1.9f, info->light / SDL_max(around / (float)there, 0.1f));
		b32 lit = score < 0.05f;
		for (s32 l = 0; (l < s_nativeRtTrack.lampCount) && !lit; l++)
		{
			const struct NativeRtLamp *lamp = &s_nativeRtTrack.lamps[l];
			lit = (NativeRt_Distance(lamp->center, info->center) < ((l < lamps) ? SDL_max(lamp->radius * 0.6f, 900.0f) : 900.0f)) &&
			      (lamp->score >= score * 0.8f);
		}
		struct NativeRtLamp *lamp = lit ? NULL : NativeRt_NewLamp();
		if (lamp == NULL)
		{
			continue;
		}
		memcpy(lamp->center, info->center, sizeof(lamp->center));
		memcpy(lamp->normal, info->normal, sizeof(lamp->normal));
		lamp->score = score;
		NativeRt_LampColor(grid->faces[f].light, lamp->color);
		lamp->radius = SDL_min(NativeRt_LampRadius(grid, lamp->center, info->size), 1600.0f);
	}
}

void NativeRt_SetFaces(const struct NativeRtFace *faces, s32 count)
{
	NativeDraw_Wait();
	struct NativeRtTrack *track = &s_nativeRtTrack;
	const u64 start = SDL_GetPerformanceCounter();
	track->glowCount = 0;
	track->lampCount = 0;
	NativeRt_IndexGlow();
	if ((faces == NULL) || (count <= 0))
	{
		return;
	}

	struct NativeRtFaceGrid *grid = (struct NativeRtFaceGrid *)calloc(1, sizeof(*grid));
	struct NativeRtPicture *pictures = (struct NativeRtPicture *)calloc(NATIVE_RT_PICTURE_LIMIT, sizeof(*pictures));
	struct NativeRtFaceInfo *info = (struct NativeRtFaceInfo *)malloc(sizeof(*info) * (size_t)count);
	if ((grid != NULL) && (pictures != NULL) && (info != NULL))
	{
		grid->faces = faces;
		grid->info = info;
		grid->count = count;
		NativeRt_StudyFaces(grid, pictures);
		NativeRt_FindPadFaces(grid, pictures);
		NativeRt_FindLampFaces(grid, pictures);
		NativeRt_FindPools(grid);
		NativeRt_IndexGlow();

		s32 sure = 0;
		for (s32 i = 0; i < track->lampCount; i++)
		{
			sure += (track->lamps[i].score > 0.5f) ? 1 : 0;
		}
		Platform_LogWarn("[Special Nights] RT: %d track pieces, %d glow, %d lamps (%d more unlikely), %.1f ms\n", (int)count, (int)track->glowCount, (int)sure,
		                 (int)(track->lampCount - sure), (f64)(SDL_GetPerformanceCounter() - start) * 1000.0 / (f64)SDL_GetPerformanceFrequency());
	}
	free(grid);
	free(pictures);
	free(info);
}

//--------------------------------------------------------------------------------------------
// Lamps as lights

// With the level mesh there: puts the lights where nothing is in their way.
internal void NativeRt_PlaceLamps(void)
{
	struct NativeRtTrack *track = &s_nativeRtTrack;
	for (s32 l = 0; l < track->lampCount; l++)
	{
		struct NativeRtLamp *lamp = &track->lamps[l];
		const b32 pool = lamp->bmin[0] > lamp->bmax[0]; // no lamp to be seen: its light hangs well off the surface
		const float length = sqrtf(NativeRt_Dot3(lamp->normal, lamp->normal));
		float half = 0.0f;
		float dir[3];
		if (length > 0.3f)
		{
			for (int i = 0; i < 3; i++)
			{
				dir[i] = lamp->normal[i] / length;
			}
		}
		else
		{
			// Lit on all sides: to where the most room is, best below it.
			float most = -1.0f;
			for (int k = 0; k < 6; k++)
			{
				float d[3] = {0.0f, 0.0f, 0.0f};
				float from[3];
				d[k / 2] = (k & 1) ? 1.0f : -1.0f;
				for (int i = 0; i < 3; i++)
				{
					from[i] = lamp->center[i] + d[i] * ((lamp->bmax[i] - lamp->bmin[i]) * 0.5f + 1.0f);
				}
				const float room = NativeRt_LevelRay(from, d, 1000.0f) * ((d[1] * s_nativeRt.next.upSign < -0.5f) ? 2.0f : 1.0f);
				if (room > most)
				{
					most = room;
					memcpy(dir, d, sizeof(dir));
				}
			}
		}
		for (int i = 0; (i < 3) && !pool; i++)
		{
			half += (lamp->bmax[i] - lamp->bmin[i]) * 0.5f * fabsf(dir[i]);
		}
		float from[3];
		for (int i = 0; i < 3; i++)
		{
			from[i] = lamp->center[i] + dir[i] * (half + 1.0f);
		}
		const float room = NativeRt_LevelRay(from, dir, 2000.0f);
		const float across = pool ? 0.0f : NativeRt_Distance(lamp->bmin, lamp->bmax);
		const float off = SDL_min(pool ? 300.0f : SDL_clamp(across * 0.35f, 40.0f, 140.0f), room * 0.4f);
		for (int i = 0; i < 3; i++)
		{
			lamp->pos[i] = from[i] + dir[i] * off;
		}
		lamp->seen = 0.0f;
		lamp->unseen = 1000.0f;
	}
}

// Whether a lamp lights anything in the picture: rays from it to a few triangles
// of the track drawn this frame. One behind a wall would shine through on the
// lower qualities, which only shadow the strongest lights, and take up room.
internal void NativeRt_LookFromLamp(struct NativeRtLamp *lamp)
{
	if (!s_nativeRtDraw.levelMesh.loaded || (s_nativeRtDraw.triCount == 0))
	{
		lamp->seen = 1.0f;
		return;
	}
	int rays = 0;
	for (int k = 0; (k < NATIVE_RT_LAMP_SAMPLES * 8) && (rays < NATIVE_RT_LAMP_SAMPLES); k++)
	{
		// Many of the picks lie out of reach; those cost next to nothing.
		s_nativeRtTrack.random = s_nativeRtTrack.random * 1664525u + 1013904223u;
		const struct NativeRtTri *tri = &s_nativeRtDraw.tris[(s_nativeRtTrack.random >> 8) % (u32)s_nativeRtDraw.triCount];
		const float d[3] = {tri->centroid[0] - lamp->pos[0], tri->centroid[1] - lamp->pos[1], tri->centroid[2] - lamp->pos[2]};
		const float distance = sqrtf(NativeRt_Dot3(d, d));
		if (((tri->flags & NATIVE_RT_TRI_LEVEL) == 0) || (distance > lamp->radius) || (distance < 1.0f) || (NativeRt_Dot3(d, tri->n) > 0.0f))
		{
			continue;
		}
		const float dir[3] = {d[0] / distance, d[1] / distance, d[2] / distance};
		const float slack = 4.0f + distance * 0.02f;
		rays++;
		if (NativeRt_LevelRay(lamp->pos, dir, distance) >= distance - slack)
		{
			lamp->unseen = 0.0f;
			break;
		}
	}
	lamp->seen = SDL_clamp(lamp->seen + ((lamp->unseen < 30.0f) ? 0.12f : -0.05f) * s_nativeRtDraw.now.share, 0.0f, 1.0f);
	lamp->unseen += s_nativeRtDraw.now.share;
}

// The level mesh passes on what its glowing pieces shine: they change with the
// LAMP FINDER.
internal void NativeRt_UpdateLevelGlow(void)
{
	struct NativeRtStatic *st = &s_nativeRtDraw.levelMesh;
	if (!st->loaded || (s_nativeRtTrack.finder == s_nativeRtDraw.now.lampFinder))
	{
		return;
	}
	s_nativeRtTrack.finder = s_nativeRtDraw.now.lampFinder;
	b32 changed = false;
	for (s32 i = 0; i < st->triCount; i++)
	{
		struct NativeRtTri *tri = &st->tris[i];
		const float emissive = (NativeRt_FindGlow(tri) != NULL) ? 1.0f : 0.0f;
		changed = changed || (emissive != tri->emissive);
		tri->emissive = emissive;
	}
	if (changed)
	{
		NativeRt_WriteTriTexels(st->tris, st->index, st->triCount, st->triTexels, false);
		st->version++;
	}
}

// Frame end, before the lights are picked: the nearest lamps that light something.
internal void NativeRt_AddLamps(void)
{
	struct NativeRtTrack *track = &s_nativeRtTrack;
	struct NativeRtLamp *nearest[NATIVE_RT_LAMP_LIGHTS + 1];
	float away[NATIVE_RT_LAMP_LIGHTS + 1];
	s32 count = 0;
	NativeRt_UpdateLevelGlow();
	for (s32 l = 0; l < track->lampCount; l++)
	{
		struct NativeRtLamp *lamp = &track->lamps[l];
		float best = 1e30f;
		if (!NativeRt_LampIsOn(lamp) || (s_nativeRtDraw.now.lampStrength <= 0.0f))
		{
			lamp->seen = 0.0f;
			continue;
		}
		for (int v = 0; v < NATIVE_RT_MAX_VIEWPORTS; v++)
		{
			if (NativeRt_DrawsView(v))
			{
				best = SDL_min(best, NativeRt_Distance(lamp->pos, s_nativeRtDraw.now.viewports[v].pos) / lamp->radius);
			}
		}
		if ((best > 7.0f) || !NativeRt_FrameShows(&s_nativeRtDraw.now, lamp->pos, lamp->radius))
		{
			lamp->seen = SDL_max(lamp->seen - 0.05f * s_nativeRtDraw.now.share, 0.0f);
			continue;
		}
		NativeRt_LookFromLamp(lamp);
		if (lamp->seen <= 0.0f)
		{
			continue;
		}
		// Nearest first; the one that no longer fits says where the rest fade out.
		s32 at = count;
		while ((at > 0) && (away[at - 1] > best))
		{
			at--;
		}
		if (at > NATIVE_RT_LAMP_LIGHTS)
		{
			continue;
		}
		count = SDL_min(count + 1, NATIVE_RT_LAMP_LIGHTS + 1);
		for (s32 i = count - 1; i > at; i--)
		{
			nearest[i] = nearest[i - 1];
			away[i] = away[i - 1];
		}
		nearest[at] = lamp;
		away[at] = best;
	}

	const float edge = (count > NATIVE_RT_LAMP_LIGHTS) ? away[NATIVE_RT_LAMP_LIGHTS] : 7.0f;
	const float strength = s_nativeRtDraw.now.lampStrength * (s_nativeRtDraw.now.night ? 1.3f : ((s_nativeRtDraw.now.sunEnabled > 0.0f) ? 0.8f : 1.2f));
	for (s32 i = 0; i < SDL_min(count, NATIVE_RT_LAMP_LIGHTS); i++)
	{
		const struct NativeRtLamp *lamp = nearest[i];
		const float fade = lamp->seen * SDL_clamp((edge - away[i]) / (edge * 0.2f), 0.0f, 1.0f) * strength;
		const float color[3] = {lamp->color[0] * fade, lamp->color[1] * fade, lamp->color[2] * fade};
		if (fade > 0.0f)
		{
			NativeRt_FrameAddLight(&s_nativeRtDraw.now, lamp->pos, lamp->radius, color, NULL, 0.0f, NULL, lamp);
		}
	}
}

s32 NativeRt_LampCount(void)
{
	NativeDraw_Wait();
	s32 count = 0;
	for (s32 l = 0; l < s_nativeRtTrack.lampCount; l++)
	{
		count += NativeRt_LampIsOn(&s_nativeRtTrack.lamps[l]) ? 1 : 0;
	}
	return count;
}
