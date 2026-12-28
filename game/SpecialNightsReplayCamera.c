#include <common.h>

// Special Nights replays, part 6: where the cameras stand (native builds only).
//
// Karts drive along corridors, so the safest place to look at one from is where it
// has been or will be itself: a little above its own path nothing is in the way.
// Cameras beside the road are found by trying: a few dozen places round the event,
// of which one is taken that sees the kart all the time.

#if defined(CTR_NATIVE)

#include <math.h>

#define SN_CAMERA_BLIND_JUMP 700.0f // farther in a frame is a new start, not a movement

enum SpecialNightsCameraKind
{
	SN_CAMERA_CHASE, // on the kart's own path, behind it
	SN_CAMERA_FRONT, // on its path before it, looking back
	SN_CAMERA_FIXED, // stands somewhere and turns
	SN_CAMERA_ORBIT, // round the kart, slowly
	// These have to do with something fired or dropped, see SpecialNightsReplayShotCam.c.
	SN_CAMERA_AIM,  // before the one who fires it
	SN_CAMERA_RIDE, // right behind it
	SN_CAMERA_DROP, // behind the one who drops it, and then with it
	SN_CAMERA_TRAP, // behind it on the road, looking at who comes
	SN_CAMERA_KINDS,
};

internal float SpecialNights_Between(const float *a, const float *b)
{
	const float x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2];
	return sqrtf(x * x + y * y + z * z);
}

internal void SpecialNights_MixPlace(float *out, const float *a, const float *b, float f)
{
	for (s32 i = 0; i < 3; i++)
	{
		out[i] = a[i] + (b[i] - a[i]) * f;
	}
}

internal void SpecialNights_PathPlace(const struct SpecialNightsTape *t, s32 frame, s32 kart, float *out)
{
	const struct SpecialNightsPathPoint *p = SpecialNights_PathAt(t, frame, kart);
	for (s32 i = 0; i < 3; i++)
	{
		out[i] = (float)p->pos[i];
	}
}

// Where a kart was at a moment, frames and a part of one.
internal void SpecialNights_KartPlace(const struct SpecialNightsTape *t, float at, s32 kart, float *out)
{
	float b[3];
	const s32 frame = (s32)floorf(at);
	SpecialNights_PathPlace(t, frame, kart, out);
	SpecialNights_PathPlace(t, frame + 1, kart, b);
	if (SpecialNights_Between(out, b) < SN_CAMERA_BLIND_JUMP)
	{
		SpecialNights_MixPlace(out, out, b, at - (float)frame);
	}
}

// `far` units along a kart's path from where it was at `at`, forwards or backwards.
// Returns how far it got: a path ends where the tape does or a mask carries the kart off.
internal float SpecialNights_AlongPath(const struct SpecialNightsTape *t, float at, s32 kart, float far_, s32 most, float *out)
{
	const s32 way = (far_ < 0.0f) ? -1 : 1;
	const float wanted = fabsf(far_);
	float gone = 0.0f;
	s32 frame = (way > 0) ? (s32)floorf(at) + 1 : (s32)ceilf(at) - 1;
	SpecialNights_KartPlace(t, at, kart, out);
	for (s32 n = 0; (n < most) && (frame >= 0) && (frame < t->frames); n++, frame += way)
	{
		float next[3];
		SpecialNights_PathPlace(t, frame, kart, next);
		const float step = SpecialNights_Between(out, next);
		if (step > SN_CAMERA_BLIND_JUMP)
		{
			break;
		}
		if (gone + step >= wanted)
		{
			SpecialNights_MixPlace(out, out, next, (wanted - gone) / step);
			return wanted;
		}
		gone += step;
		out[0] = next[0];
		out[1] = next[1];
		out[2] = next[2];
	}
	return gone;
}

// ----------------------------------------------------------------- what is in the way

internal b32 SpecialNights_HitsTriangle(const float *from, const float *way, const SVec3 *a, const SVec3 *b, const SVec3 *c)
{
	const float e1[3] = {(float)(b->x - a->x), (float)(b->y - a->y), (float)(b->z - a->z)};
	const float e2[3] = {(float)(c->x - a->x), (float)(c->y - a->y), (float)(c->z - a->z)};
	const float p[3] = {way[1] * e2[2] - way[2] * e2[1], way[2] * e2[0] - way[0] * e2[2], way[0] * e2[1] - way[1] * e2[0]};
	const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
	if (fabsf(det) < 1e-3f)
	{
		return false;
	}
	const float s[3] = {from[0] - (float)a->x, from[1] - (float)a->y, from[2] - (float)a->z};
	const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
	if ((u < 0.0f) || (u > 1.0f))
	{
		return false;
	}
	const float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
	const float v = (way[0] * q[0] + way[1] * q[1] + way[2] * q[2]) / det;
	if ((v < 0.0f) || (u + v > 1.0f))
	{
		return false;
	}
	const float at = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
	return (at > 0.0f) && (at < 1.0f);
}

// Nothing of the level between two places?
internal b32 SpecialNights_LineClear(const struct GameTracker *gGT, const float *a, const float *b)
{
	const struct mesh_info *mesh = gGT->level1->ptr_mesh_info;
	float way[3], low[3], high[3];
	for (s32 i = 0; i < 3; i++)
	{
		way[i] = b[i] - a[i];
		low[i] = fminf(a[i], b[i]);
		high[i] = fmaxf(a[i], b[i]);
	}
	for (s32 i = 0; i < mesh->numQuadBlock; i++)
	{
		const struct QuadBlock *q = &mesh->ptrQuadBlockArray[i];
		if (((float)q->bbox.min.x > high[0]) || ((float)q->bbox.max.x < low[0]) || ((float)q->bbox.min.z > high[2]) || ((float)q->bbox.max.z < low[2]) ||
		    ((float)q->bbox.min.y > high[1]) || ((float)q->bbox.max.y < low[1]) || ((q->quadFlags & (QUADBLOCK_FLAG_TRIGGER | QUADBLOCK_FLAG_KILL_PLANE)) != 0))
		{
			continue;
		}
		const struct LevVertex *v = mesh->ptrVertexArray;
		if (SpecialNights_HitsTriangle(a, way, &v[q->index[0]].pos, &v[q->index[1]].pos, &v[q->index[2]].pos) ||
		    SpecialNights_HitsTriangle(a, way, &v[q->index[1]].pos, &v[q->index[3]].pos, &v[q->index[2]].pos))
		{
			return false;
		}
	}
	return !SlopCup_Active() || !SlopCup_CastBlocks(a, b);
}

// ------------------------------------------------------------------- finding a place

// Somewhere beside the road that sees a kart from `from` to `to`. `ahead`: the kart
// should be coming at it. False: there is no such place.
internal b32 SpecialNights_FindEye(const struct GameTracker *gGT, const struct SpecialNightsTape *t, s32 kart, float from, float to, float ahead, s32 turn,
                                   float *eye)
{
	static const float s_far[] = {620.0f, 900.0f, 420.0f, 1300.0f};
	static const float s_high[] = {150.0f, 330.0f, 560.0f};
	float seen[5][3], begin[3], end[3];
	for (s32 i = 0; i < (s32)len(seen); i++)
	{
		SpecialNights_KartPlace(t, from + (to - from) * (float)i / (float)(len(seen) - 1), kart, seen[i]);
		seen[i][1] += 60.0f;
	}
	const float *mid = seen[len(seen) / 2];
	SpecialNights_KartPlace(t, from, kart, begin);
	SpecialNights_KartPlace(t, to, kart, end);
	const float travel = atan2f(end[0] - begin[0], end[2] - begin[2]);
	float best = 0.0f;
	for (s32 h = 0; h < (s32)len(s_high); h++)
	{
		for (s32 d = 0; d < (s32)len(s_far); d++)
		{
			for (s32 k = 0; k < 10; k++)
			{
				const float angle = travel + ((float)((k + turn) % 10) - 4.5f) * 0.62f;
				float at[3] = {mid[0] + sinf(angle) * s_far[d], mid[1] + s_high[h], mid[2] + cosf(angle) * s_far[d]};
				float nearest = 1e9f;
				float farthest = 0.0f;
				for (s32 i = 0; i < (s32)len(seen); i++)
				{
					const float dist = SpecialNights_Between(at, seen[i]);
					nearest = fminf(nearest, dist);
					farthest = fmaxf(farthest, dist);
				}
				float worth = 3.0f + ahead * cosf(angle - travel) - 0.3f * (float)h - 0.2f * (float)d;
				worth -= (nearest < 260.0f) ? 2.0f : 0.0f;
				worth -= farthest / 2500.0f;
				if (worth <= best)
				{
					continue;
				}
				b32 clear = true;
				for (s32 i = 0; clear && (i < (s32)len(seen)); i++)
				{
					clear = SpecialNights_LineClear(gGT, at, seen[i]);
				}
				// Something solid below: not a place outside of everything.
				float below[3] = {at[0], at[1] - 3000.0f, at[2]};
				if (clear && !SpecialNights_LineClear(gGT, at, below))
				{
					best = worth;
					eye[0] = at[0];
					eye[1] = at[1];
					eye[2] = at[2];
				}
			}
		}
	}
	return best > 0.0f;
}

// Beside the finish line, level with it. The karts cross it at the places in `seen`; `way`
// is where they are going, `line` a place on the line. The best is where they look large
// and don't hide one another. lens: what fits all of them.
internal b32 SpecialNights_FindLineEye(const struct GameTracker *gGT, float (*seen)[3], s32 count, const float *line, const float *way, float *eye, float *look,
                                       float *lens)
{
	static const float s_far[] = {330.0f, 470.0f, 640.0f, 860.0f};
	static const float s_high[] = {150.0f, 230.0f, 330.0f, 460.0f, 640.0f};
	const float across[2] = {way[2], -way[0]};
	float reach[2] = {1e9f, -1e9f}; // of the karts, along the line
	float high = 0.0f;
	float best = 0.0f;
	for (s32 i = 0; i < count; i++)
	{
		const float s = (seen[i][0] - line[0]) * across[0] + (seen[i][2] - line[2]) * across[1];
		reach[0] = fminf(reach[0], s);
		reach[1] = fmaxf(reach[1], s);
		high += seen[i][1] / (float)count;
	}
	for (s32 n = 0; n < (s32)(len(s_far) * len(s_high) * 2); n++)
	{
		const s32 side = n % 2;
		const float far_ = s_far[(n / 2) % (s32)len(s_far)];
		const float up = s_high[n / 2 / (s32)len(s_far)];
		const float s = reach[side] + ((side == 0) ? -far_ : far_);
		const float mid = (reach[0] + reach[1]) * 0.5f;
		const float at[3] = {line[0] + across[0] * s, high + up, line[2] + across[1] * s};
		const float aim[3] = {line[0] + across[0] * mid, high + 40.0f, line[2] + across[1] * mid};
		const float down = atan2f(at[1] - aim[1], fabsf(s - mid));
		// How far up and down the picture they are, and how far from one another.
		float tall = 0.05f, farthest = 0.0f, apart = 1.0f;
		b32 clear = true;
		for (s32 i = 0; clear && (i < count); i++)
		{
			const float top[3] = {seen[i][0], seen[i][1] + 110.0f, seen[i][2]};
			const float flat = hypotf(seen[i][0] - at[0], seen[i][2] - at[2]);
			const float angle = atan2f(at[1] - seen[i][1] - 50.0f, flat);
			tall = fmaxf(tall, fmaxf(fabsf(atan2f(at[1] - seen[i][1], flat) - down), fabsf(atan2f(at[1] - top[1], flat) - down)));
			farthest = fmaxf(farthest, flat);
			for (s32 k = 0; k < i; k++)
			{
				const float other = atan2f(at[1] - seen[k][1] - 50.0f, hypotf(seen[k][0] - at[0], seen[k][2] - at[2]));
				apart = fminf(apart, fabsf(other - angle));
			}
			clear = SpecialNights_LineClear(gGT, at, top);
		}
		const float fits = fminf(fmaxf(72.0f / tanf(tall), 256.0f), 1000.0f);
		// Size of the one farthest away; half of it is enough to be seen past the next.
		const float size = fits / farthest;
		const float worth = size * (0.35f + fminf(apart * farthest / 60.0f, 1.0f));
		if (clear && (worth > best))
		{
			best = worth;
			memcpy(eye, at, sizeof(at));
			memcpy(look, aim, sizeof(aim));
			*lens = fits;
		}
	}
	return best > 0.0f;
}

internal void SpecialNights_LookAt(struct SpecialNightsCamera *c, const float *look)
{
	const float x = look[0] - c->pos[0], y = look[1] - c->pos[1], z = look[2] - c->pos[2];
	c->yaw = atan2f(-x, -z);
	c->pitch = atan2f(y, sqrtf(x * x + z * z));
	c->roll = 0.0f;
}

#endif
