#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_display.h>

// The track as a live picture behind the settings screen of the main menu: a
// kart drives lap after lap on it, with the cast going about its business. It
// is the real track, drawn the way a race draws it, so a setting looks and
// costs what it does there. The main menu's own level stays loaded, and the
// track takes its place only while a frame is being drawn.

#if defined(CTR_NATIVE)

#define SLOP_SHOW_LANE   1
#define SLOP_SHOW_SPEED  1.71f // units per millisecond, a computer's kart's
#define SLOP_SHOW_LENS   0x1c2 // a one player race's
#define SLOP_SHOW_BEHIND 330.0f
#define SLOP_SHOW_ABOVE  215.0f

struct SlopShowSwap
{
	struct Level *level;
	struct VisMem *visMem;
	u8 players;
	u32 renderFlags;
	struct CameraDC camera;
};

global_variable struct
{
	b32 open;
	b32 drawing;
	struct Level level;
	struct Thread *thread;
	struct Instance *kart; // NULL: no model for it
	float at;              // on the lane, in its frames
	struct SlopShowSwap menu;
	struct
	{
		struct Model *model;
		SVec3 scale;
		MATRIX matrix;
		u32 flags;
		struct QuadBlock *under;
		u16 wheelSize;
		struct PushBuffer *views[4];
	} parked; // the menu's first kart, as it was
} s_slopShow;

b32 SlopCup_ShowIsOpen(void)
{
	return s_slopShow.open;
}

// ------------------------------------------------------------------ the drive

internal s32 Slop_ShowFrames(void)
{
	return s_slopLevel.nav[SLOP_SHOW_LANE]->numPoints;
}

internal struct SlopV3 Slop_ShowFrame(s32 i)
{
	const s32 count = Slop_ShowFrames();
	const SVec3 *p = &NAVHEADER_GETFRAME(s_slopLevel.nav[SLOP_SHOW_LANE])[((i % count) + count) % count].pos;
	return Slop_V3((float)p->x, (float)p->y, (float)p->z);
}

// A place on the computer's line, on a smooth curve through its points.
internal struct SlopV3 Slop_ShowPath(float at)
{
	const s32 i = (s32)floorf(at);
	const float t = at - (float)i, tt = t * t, ttt = tt * t;
	const struct SlopV3 a = Slop_ShowFrame(i - 1), b = Slop_ShowFrame(i), c = Slop_ShowFrame(i + 1), d = Slop_ShowFrame(i + 2);
	const struct SlopV3 ends = Slop_Add(Slop_Mul(a, -0.5f * ttt + tt - 0.5f * t), Slop_Mul(d, 0.5f * ttt - 0.5f * tt));
	const struct SlopV3 middle = Slop_Add(Slop_Mul(b, 1.5f * ttt - 2.5f * tt + 1.0f), Slop_Mul(c, -1.5f * ttt + 2.0f * tt + 0.5f * t));
	return Slop_Add(ends, middle);
}

internal float Slop_ShowStep(void)
{
	const s32 at = (s32)s_slopShow.at % Slop_ShowFrames();
	return SLOP_MAX((float)NAVHEADER_GETFRAME(s_slopLevel.nav[SLOP_SHOW_LANE])[at].distToNextNavXYZ, 16.0f);
}

internal float Slop_ShowHeading(float at)
{
	const struct SlopV3 way = Slop_Sub(Slop_ShowPath(at + 0.8f), Slop_ShowPath(at - 0.8f));
	return atan2f(way.x, way.z);
}

// Goes to the next of the places (or the one before) from where the kart is.
void SlopCup_ShowJump(s32 direction)
{
	const s32 count = Slop_ShowFrames(), places = SlopCup_Course()->shows;
	float best = 0.0f, bestAway = 1e30f;
	if (!s_slopShow.open)
	{
		return;
	}
	for (s32 i = 0; i < places; i++)
	{
		const struct SlopV3 want = SlopCup_SpotAt(SlopCup_Course()->show[i], 0.0f).pos;
		float place = 0.0f, closest = 1e30f;
		for (s32 f = 0; f < count; f++)
		{
			const float d = Slop_Length(Slop_Sub(Slop_ShowFrame(f), want));
			if (d < closest)
			{
				closest = d;
				place = (float)f;
			}
		}
		// How far it is to go that way; just passed it does not count.
		const float away = fmodf((float)direction * (place - s_slopShow.at) + (float)count * 2.0f, (float)count);
		const float slack = (direction < 0) ? 14.0f : 3.0f;
		if ((away > slack) && (away < bestAway))
		{
			bestAway = away;
			best = place;
		}
	}
	s_slopShow.at = best;
}

internal void Slop_ShowDrive(struct GameTracker *gGT, float ms)
{
	s_slopShow.at = fmodf(s_slopShow.at + ms * SLOP_SHOW_SPEED / Slop_ShowStep(), (float)Slop_ShowFrames());
	if (s_slopShow.kart == NULL)
	{
		return;
	}
	const float at = s_slopShow.at;
	const struct SlopV3 pos = Slop_ShowPath(at), way = Slop_Sub(Slop_ShowPath(at + 0.5f), Slop_ShowPath(at - 0.5f));
	const float yaw = Slop_ShowHeading(at);
	struct SlopActor kart = {.inst = s_slopShow.kart, .pos = pos, .yaw = yaw, .size = (float)0xccc / 4096.0f};
	Slop_SetStage(&kart, atan2f(way.y, hypotf(way.x, way.z)), 0.0f);

	struct Driver *d = gGT->drivers[0];
	const float turn = Slop_ShowHeading(at + 2.5f) - yaw;
	const float bend = atan2f(sinf(turn), cosf(turn));
	d->wheelRotation = Slop_ToS16(Slop_Clamp(-bend * 260.0f, -110.0f, 110.0f));
	d->posCurr.x = (s32)(pos.x * 256.0f);
	d->posCurr.y = (s32)(pos.y * 256.0f);
	d->posCurr.z = (s32)(pos.z * 256.0f);
	d->quadBlockHeight = d->posCurr.y;
	d->rotCurr.y = (s16)((s32)(yaw * (4096.0f / 6.2831853f)) & 0xfff);
	d->AxisAngle3_normalVec.x = 0;
	d->AxisAngle3_normalVec.y = 0x1000;
	d->AxisAngle3_normalVec.z = 0;
}

// Behind the kart, where it came from, looking a little ahead of it.
internal struct SlopV3 Slop_ShowCamera(struct PushBuffer *pb)
{
	const float at = s_slopShow.at, turn = 4096.0f / 6.2831853f;
	struct SlopV3 eye = Slop_ShowPath(at - SLOP_SHOW_BEHIND / Slop_ShowStep());
	const struct SlopV3 kart = Slop_ShowPath(at), ahead = Slop_ShowPath(at + 1.6f);
	const struct SlopV3 look = Slop_V3(ahead.x, kart.y + (ahead.y - kart.y) * 0.6f + 20.0f, ahead.z);
	eye.y = SLOP_MAX(eye.y, kart.y - 60.0f) + SLOP_SHOW_ABOVE;
	const struct SlopV3 d = Slop_Sub(look, eye);
	pb->pos.x = Slop_ToS16(eye.x);
	pb->pos.y = Slop_ToS16(eye.y);
	pb->pos.z = Slop_ToS16(eye.z);
	pb->rot.x = (s16)(0x800 + (s32)floorf(atan2f(d.y, hypotf(d.x, d.z)) * turn + 0.5f));
	pb->rot.y = (s16)((s32)floorf(atan2f(-d.x, -d.z) * turn + 0.5f) & 0xfff);
	pb->rot.z = 0;
	return eye;
}

// The stretch of road the camera is over: what can be seen from it is known.
internal s32 Slop_ShowCluster(struct SlopV3 eye)
{
	float best = 1e30f;
	s32 found = 0;
	for (s32 i = 0; i < s_slopLevel.clusterCount; i++)
	{
		const struct SlopCluster *c = &s_slopLevel.cluster[i];
		const struct SlopV3 d = Slop_Sub(c->ribbon->row[SLOP_MIN(c->segment * 2 + 1, c->ribbon->rows - 1)].center, eye);
		const float down = d.y + SLOP_SHOW_ABOVE;
		const float away = d.x * d.x + d.z * d.z + 4.0f * down * down;
		if (away < best)
		{
			best = away;
			found = i;
		}
	}
	return found;
}

// ------------------------------------------------------------------ opening and closing

internal void Slop_ShowTick(struct Thread *t)
{
	(void)t; // the cast moves with the picture
}

b32 SlopCup_ShowOpen(struct GameTracker *gGT, s32 levelID, struct Model *kart, b32 wheels)
{
	static const struct SlopLoan s_noLoans[SLOP_ITEM_KINDS];
	struct Driver *d = gGT->drivers[0];
	if (s_slopShow.open || (gGT->level1 == NULL) || !SlopCup_Build(levelID))
	{
		return s_slopShow.open;
	}

	// Without a level to borrow from: our own pads and banner, and no crates.
	s_slopShow.level = *gGT->level1;
	s_slopShow.level.ptr_mesh_info = NULL;
	SlopCup_WriteLevel(&s_slopShow.level);
	Slop_LayPads(NULL);
	Slop_SetOutItems(&s_slopShow.level, s_noLoans, 0);
	s_slopShow.level.cnt_restart_points = 0;
	s_slopShow.level.ptr_restart_points = NULL;

	s_slopShow.kart = NULL;
	if ((d != NULL) && (d->instSelf != NULL) && (kart != NULL))
	{
		struct Instance *inst = d->instSelf;
		s_slopShow.parked.model = inst->model;
		s_slopShow.parked.scale.x = inst->scale.x;
		s_slopShow.parked.scale.y = inst->scale.y;
		s_slopShow.parked.scale.z = inst->scale.z;
		s_slopShow.parked.matrix = inst->matrix;
		s_slopShow.parked.flags = inst->flags;
		s_slopShow.parked.under = d->underDriver;
		s_slopShow.parked.wheelSize = d->wheelSize;
		s_slopShow.kart = inst;
		inst->model = kart;
		inst->flags &= ~HIDE_MODEL;
		inst->animFrame = 0;
		inst->animIndex = 0;
		d->underDriver = NULL;
		d->wheelSize = wheels ? 0xccc : 0;
		for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
		{
			s_slopShow.parked.views[i] = INST_GETIDPP(inst)[i].pushBuffer;
			INST_GETIDPP(inst)[i].pushBuffer = (i == 0) ? &gGT->pushBuffer[0] : NULL;
		}
	}

	s_slopStage.quiet = true;
	s_slopShow.thread = Slop_SetTheStage(Slop_ShowTick);
	s_slopShow.at = 0.0f;
	s_slopShow.open = true;
	SlopCup_ShowJump(1);
	return true;
}

void SlopCup_ShowClose(struct GameTracker *gGT)
{
	if (!s_slopShow.open)
	{
		return;
	}
	SlopCup_ShowEnd(gGT);
	for (s32 i = 0; i < s_slopStage.actors; i++)
	{
		if (s_slopActor[i].inst != NULL)
		{
			INSTANCE_Death(s_slopActor[i].inst);
			s_slopActor[i].inst = NULL;
		}
	}
	if (s_slopShow.thread != NULL)
	{
		s_slopShow.thread->flags |= THREAD_FLAG_DEAD;
		s_slopShow.thread = NULL;
	}
	if (s_slopShow.kart != NULL)
	{
		struct Instance *inst = s_slopShow.kart;
		inst->model = s_slopShow.parked.model;
		inst->scale.x = s_slopShow.parked.scale.x;
		inst->scale.y = s_slopShow.parked.scale.y;
		inst->scale.z = s_slopShow.parked.scale.z;
		inst->matrix = s_slopShow.parked.matrix;
		inst->flags = s_slopShow.parked.flags | HIDE_MODEL;
		for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
		{
			// A hidden model is skipped as it is, and the wheels go by what it says here.
			INST_GETIDPP(inst)[i].pushBuffer = s_slopShow.parked.views[i];
			INST_GETIDPP(inst)[i].instFlags &= ~DRAW_SUCCESSFUL;
		}
		gGT->drivers[0]->underDriver = s_slopShow.parked.under;
		gGT->drivers[0]->wheelSize = s_slopShow.parked.wheelSize;
		gGT->drivers[0]->wheelRotation = 0;
		s_slopShow.kart = NULL;
	}
	for (s32 i = 0; i < 4; i++)
	{
		struct PushBuffer *pb = &gGT->pushBuffer[i];
		PushBuffer_Init(pb, i, 1);
		NativeDisplay_WidenViewport(&pb->rect.x, &pb->rect.w, 512);
	}
	s_slopStage.quiet = false;
	s_slopShow.open = false;
}

// ------------------------------------------------------------------ a frame

// Before anything of a frame is drawn. middle: where on the screen the road is
// to run; to its left there may be a panel. ms: 0 holds the picture still.
void SlopCup_ShowBegin(struct GameTracker *gGT, s32 middle, float ms)
{
	if (!s_slopShow.open || s_slopShow.drawing)
	{
		return;
	}
	struct PushBuffer *pb = &gGT->pushBuffer[0];
	const s32 left = -NativeDisplay_GetSideExtension(512);
	pb->rect.x = (s16)left;
	pb->rect.y = 0;
	pb->rect.w = (s16)((middle - left) * 2);
	pb->rect.h = 216;
	pb->distanceToScreen_PREV = pb->distanceToScreen_CURR = SLOP_SHOW_LENS;

	Slop_ShowDrive(gGT, ms);
	const struct PVS *seen = &s_slopLevel.pvs[Slop_ShowCluster(Slop_ShowCamera(pb))];

	struct CameraDC *camera = &gGT->cameraDC[0];
	s_slopShow.menu.level = gGT->level1;
	s_slopShow.menu.visMem = gGT->visMem1;
	s_slopShow.menu.players = gGT->numPlyrCurrGame;
	s_slopShow.menu.renderFlags = gGT->renderFlags;
	s_slopShow.menu.camera = *camera;
	gGT->level1 = &s_slopShow.level;
	gGT->visMem1 = &s_slopLevel.visMem;
	gGT->numPlyrCurrGame = 1;
	// The main menu draws no level at all, only its models in front of the checkered
	// flag. A track wants everything a race draws, and no flag.
	gGT->renderFlags = RENDER_FLAG_DRAW_LEVEL | RENDER_FLAG_RENDER_BUCKET | RENDER_FLAG_EFFECT_BUCKETS | RENDER_FLAG_TIRES | RENDER_FLAG_PARTICLES |
	                   RENDER_FLAG_SHADOWS | RENDER_FLAG_HEAT_EFFECT | RENDER_FLAG_CLEAR_BACK_BUFFER;
	camera->visLeafSrc = seen->visLeafSrc;
	camera->visFaceSrc = seen->visFaceSrc;
	camera->visInstSrc = s_slopLevel.noInstances;
	camera->visOVertSrc = NULL;
	camera->visSCVertSrc = NULL;
	camera->ptrQuadBlock = NULL;
	s_slopCup.active = true;
	s_slopShow.drawing = true;

	const s32 elapsed = gGT->elapsedTimeMS;
	gGT->elapsedTimeMS = (s32)ms;
	Slop_StageTick(NULL);
	gGT->elapsedTimeMS = elapsed;
}

void SlopCup_ShowEnd(struct GameTracker *gGT)
{
	if (!s_slopShow.drawing)
	{
		return;
	}
	gGT->level1 = s_slopShow.menu.level;
	gGT->visMem1 = s_slopShow.menu.visMem;
	gGT->numPlyrCurrGame = s_slopShow.menu.players;
	gGT->renderFlags = s_slopShow.menu.renderFlags;
	gGT->cameraDC[0] = s_slopShow.menu.camera;
	s_slopCup.active = false;
	s_slopShow.drawing = false;
}

#endif
