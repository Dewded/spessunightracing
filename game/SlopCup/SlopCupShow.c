#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_display.h>
#include <platform/native_guest.h>

// The track as a live picture behind the settings screen of the main menu: a
// kart drives lap after lap on it, with the cast going about its business. It
// is the real track, drawn the way a race draws it, so a setting looks and
// costs what it does there. The main menu's own level stays loaded, and the
// track takes its place only while a frame is being drawn.
//
// The disc's own tracks can be shown too (see SpecialNightsDiscTrack.c), as they
// are without crates and animals. Where there is no line to drive, in an arena or a
// hub, the kart stands somewhere and the camera walks around it.

#if defined(CTR_NATIVE)

#define SLOP_SHOW_LANE   1
#define SLOP_SHOW_SPEED  1.71f // units per millisecond, a computer's kart's
#define SLOP_SHOW_LENS   0x1c2 // a one player race's
#define SLOP_SHOW_BEHIND 330.0f
#define SLOP_SHOW_ABOVE  215.0f
#define SLOP_SHOW_PLACES 8        // where there are no places of note, this many
#define SLOP_SHOW_WALK   0.00025f // radians per millisecond around a kart that stands
#define SLOP_SHOW_FAR    1e6f     // as far as there is room

struct SlopShowSwap
{
	struct Level *level;
	struct VisMem *visMem;
	u8 players;
	u32 renderFlags;
	struct CameraDC camera;
	struct Stars stars;
	struct RainBuffer rain;
};

struct SlopShowPlace
{
	struct SlopV3 pos;
	float yaw;
};

global_variable struct
{
	b32 open;
	b32 drawing;
	struct Level level;
	struct Thread *thread;
	struct Instance *kart;        // NULL: no model for it
	const struct NavHeader *lane; // NULL: the kart stands
	float at;                     // on the lane, in its frames; or how far around the kart
	s32 disc;                     // the track of the disc that is shown, or -1
	struct SlopShowPlace place[SLOP_SHOW_PLACES];
	s32 places;
	s32 stands;             // at which of them
	float reach;            // how far away the camera is then
	struct QuadBlock *seen; // the ground the camera was over last
	struct RainBuffer rain;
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
} s_slopShow = {.disc = -1};

b32 SlopCup_ShowIsOpen(void)
{
	return s_slopShow.open;
}

// The track of the disc whose picture is being drawn, or -1.
s32 SlopCup_ShowsDiscTrack(void)
{
	return s_slopShow.drawing ? s_slopShow.disc : -1;
}

// ------------------------------------------------------------------ the drive

internal s32 Slop_ShowFrames(void)
{
	return s_slopShow.lane->numPoints;
}

internal struct SlopV3 Slop_ShowFrame(s32 i)
{
	const s32 count = Slop_ShowFrames();
	const SVec3 *p = &NAVHEADER_GETFRAME(s_slopShow.lane)[((i % count) + count) % count].pos;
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
	const s32 at = (s32)s_slopShow.at;
	return SLOP_MAX(Slop_Length(Slop_Sub(Slop_ShowFrame(at + 1), Slop_ShowFrame(at))), 16.0f);
}

internal float Slop_ShowHeading(float at)
{
	const struct SlopV3 way = Slop_Sub(Slop_ShowPath(at + 0.8f), Slop_ShowPath(at - 0.8f));
	return atan2f(way.x, way.z);
}

// Goes to the next of the places (or the one before) from where the kart is.
void SlopCup_ShowJump(s32 direction)
{
	if (!s_slopShow.open)
	{
		return;
	}
	if (s_slopShow.lane == NULL)
	{
		s_slopShow.stands = (s_slopShow.stands + direction + s_slopShow.places) % s_slopShow.places;
		s_slopShow.reach = SLOP_SHOW_FAR;
		return;
	}
	const s32 count = Slop_ShowFrames(), places = SlopCup_Course()->shows;
	float best = 0.0f, bestAway = 1e30f;
	if (s_slopShow.disc >= 0)
	{
		// Nobody chose places on these: every so far around the lap.
		const float part = (float)count / (float)SLOP_SHOW_PLACES;
		const float now = floorf(s_slopShow.at / part + ((direction < 0) ? -0.3f : 0.0f));
		s_slopShow.at = fmodf((now + ((direction > 0) ? 1.0f : 0.0f)) * part + (float)count, (float)count);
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
	struct SlopV3 pos;
	float yaw, pitch = 0.0f, bend = 0.0f;
	if (s_slopShow.lane != NULL)
	{
		s_slopShow.at = fmodf(s_slopShow.at + ms * SLOP_SHOW_SPEED / Slop_ShowStep(), (float)Slop_ShowFrames());
		const float at = s_slopShow.at;
		const struct SlopV3 way = Slop_Sub(Slop_ShowPath(at + 0.5f), Slop_ShowPath(at - 0.5f));
		pos = Slop_ShowPath(at);
		yaw = Slop_ShowHeading(at);
		pitch = atan2f(way.y, hypotf(way.x, way.z));
		const float turn = Slop_ShowHeading(at + 2.5f) - yaw;
		bend = atan2f(sinf(turn), cosf(turn));
	}
	else
	{
		s_slopShow.at = fmodf(s_slopShow.at + ms * SLOP_SHOW_WALK, 6.2831853f);
		pos = s_slopShow.place[s_slopShow.stands].pos;
		yaw = s_slopShow.place[s_slopShow.stands].yaw;
	}
	if (s_slopShow.kart == NULL)
	{
		return;
	}
	struct SlopActor kart = {.inst = s_slopShow.kart, .pos = pos, .yaw = yaw, .size = (float)0xccc / 4096.0f};
	Slop_SetStage(&kart, pitch, 0.0f);

	struct Driver *d = gGT->drivers[0];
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

internal struct SlopV3 Slop_ShowBeside(float reach)
{
	const struct SlopShowPlace *place = &s_slopShow.place[s_slopShow.stands];
	const float angle = place->yaw + 3.1415927f + s_slopShow.at;
	return Slop_Add(place->pos, Slop_V3(sinf(angle) * reach, SLOP_SHOW_ABOVE + reach * 0.12f, cosf(angle) * reach));
}

// Around a kart that stands, closer where there is a wall. It moves away again slowly.
internal struct SlopV3 Slop_ShowWalk(const struct GameTracker *gGT, float ms)
{
	static const float s_reach[] = {760.0f, 620.0f, 480.0f, 360.0f, 260.0f, 170.0f};
	const struct SlopV3 kart = Slop_Add(s_slopShow.place[s_slopShow.stands].pos, Slop_V3(0.0f, 90.0f, 0.0f));
	const float from[3] = {kart.x, kart.y, kart.z};
	float want = s_reach[len(s_reach) - 1];
	for (s32 i = (s32)len(s_reach) - 1; i >= 0; i--)
	{
		// A little further than the camera goes: it doesn't touch the wall.
		const struct SlopV3 eye = Slop_ShowBeside(s_reach[i] + 90.0f);
		const float to[3] = {eye.x, eye.y, eye.z};
		if (!SpecialNights_LineClear(gGT, from, to))
		{
			break;
		}
		want = s_reach[i];
	}
	s_slopShow.reach = (want < s_slopShow.reach) ? want : SLOP_MIN(want, s_slopShow.reach + ms * 0.12f);
	return Slop_ShowBeside(s_slopShow.reach);
}

// Behind the kart, where it came from, looking a little ahead of it.
internal struct SlopV3 Slop_ShowCamera(const struct GameTracker *gGT, struct PushBuffer *pb, float ms)
{
	const float at = s_slopShow.at, turn = 4096.0f / 6.2831853f;
	struct SlopV3 eye, look;
	if (s_slopShow.lane != NULL)
	{
		const struct SlopV3 kart = Slop_ShowPath(at), ahead = Slop_ShowPath(at + 1.6f);
		eye = Slop_ShowPath(at - SLOP_SHOW_BEHIND / Slop_ShowStep());
		look = Slop_V3(ahead.x, kart.y + (ahead.y - kart.y) * 0.6f + 20.0f, ahead.z);
		eye.y = SLOP_MAX(eye.y, kart.y - 60.0f) + SLOP_SHOW_ABOVE;
	}
	else
	{
		eye = Slop_ShowWalk(gGT, ms);
		look = Slop_Add(s_slopShow.place[s_slopShow.stands].pos, Slop_V3(0.0f, 70.0f, 0.0f));
	}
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

internal b32 Slop_ShowOurs(const struct GameTracker *gGT, s32 levelID)
{
	static const struct SlopLoan s_noLoans[SLOP_ITEM_KINDS];
	if (!SlopCup_Build(levelID))
	{
		return false;
	}
	// Without a level to borrow from: our own pads and banner, and no crates.
	s_slopShow.level = *gGT->level1;
	s_slopShow.level.ptr_mesh_info = NULL;
	SlopCup_WriteLevel(&s_slopShow.level);
	Slop_LayPads(NULL);
	Slop_SetOutItems(&s_slopShow.level, s_noLoans, 0);
	s_slopShow.level.cnt_restart_points = 0;
	s_slopShow.level.ptr_restart_points = NULL;
	s_slopShow.disc = -1;
	s_slopShow.lane = s_slopLevel.nav[SLOP_SHOW_LANE];
	return true;
}

// The middle one of the lines the computer drives, or another one of them.
internal const struct NavHeader *Slop_ShowDiscLane(const struct Level *lev)
{
	if (!NativeGuest_Owns(lev->LevNavTable, 3 * sizeof(*lev->LevNavTable)))
	{
		return NULL;
	}
	for (s32 i = 0; i < 3; i++)
	{
		const struct NavHeader *lane = lev->LevNavTable[(SLOP_SHOW_LANE + i) % 3];
		if (NativeGuest_Owns(lane, sizeof(*lane)) && ((u16)lane->magicNumber == (u16)-0x1303) && (lane->numPoints >= 16) &&
		    NativeGuest_Owns(lane, sizeof(*lane) + (u32)lane->numPoints * sizeof(struct NavFrame)))
		{
			return lane;
		}
	}
	return NULL;
}

// Somewhere to stand, unless there is no ground or another place is right there.
internal void Slop_ShowAddPlace(const SVec3 *pos, float yaw)
{
	struct ScratchpadStruct *sps = &GAME_COLLISION_WORK;
	SVec3 top = *pos, bottom = *pos;
	if (s_slopShow.places >= SLOP_SHOW_PLACES)
	{
		return;
	}
	top.y = Slop_ToS16((float)pos->y + 256.0f);
	bottom.y = Slop_ToS16((float)pos->y - 1024.0f);
	sps->Union.QuadBlockColl.searchFlags = 0;
	sps->Union.QuadBlockColl.quadFlagsWanted = QUADBLOCK_FLAG_GROUND;
	sps->Union.QuadBlockColl.quadFlagsIgnored = 0;
	sps->ptr_mesh_info = s_slopShow.level.ptr_mesh_info;
	COLL_SearchBSP_CallbackQUADBLK(&bottom, &top, sps, 0);
	if (sps->boolDidTouchQuadblock == 0)
	{
		return;
	}
	const struct SlopV3 at = Slop_V3((float)pos->x, (float)sps->Union.QuadBlockColl.hitPos.y, (float)pos->z);
	for (s32 i = 0; i < s_slopShow.places; i++)
	{
		if (Slop_Length(Slop_Sub(s_slopShow.place[i].pos, at)) < 900.0f)
		{
			return;
		}
	}
	s_slopShow.place[s_slopShow.places].pos = at;
	s_slopShow.place[s_slopShow.places].yaw = yaw;
	s_slopShow.places++;
}

internal b32 Slop_ShowDiscs(s32 levelID)
{
	static struct AnimTex s_nothingMoves;
	const struct Level *lev = SpecialNights_LoadDiscTrack(levelID);
	if (lev == NULL)
	{
		return false;
	}
	s_slopShow.level = *lev;
	s_slopShow.disc = levelID;
	s_slopShow.seen = NULL;
	s_slopShow.rain = lev->rainBuffer;
	if (lev->ptr_anim_tex == NULL)
	{
		s_nothingMoves.ptrActiveTex = (int *)&s_nothingMoves;
		s_slopShow.level.ptr_anim_tex = &s_nothingMoves;
	}
	// The screen is wiped with the main menu's color where a level has no sky of its own.
	for (s32 i = 0; i < 2; i++)
	{
		if (s_slopShow.level.clearColor[i].enable == 0)
		{
			s_slopShow.level.clearColor[i].rgb[0] = (char)(lev->clearColorRGBA & 0xff);
			s_slopShow.level.clearColor[i].rgb[1] = (char)((lev->clearColorRGBA >> 8) & 0xff);
			s_slopShow.level.clearColor[i].rgb[2] = (char)((lev->clearColorRGBA >> 16) & 0xff);
			s_slopShow.level.clearColor[i].enable = 1;
		}
	}

	s_slopShow.places = 0;
	s_slopShow.stands = 0;
	s_slopShow.reach = SLOP_SHOW_FAR;
	s_slopShow.lane = Slop_ShowDiscLane(lev);
	if (s_slopShow.lane != NULL)
	{
		return true;
	}
	for (s32 i = 0; i < (s32)len(lev->DriverSpawn); i++)
	{
		Slop_ShowAddPlace(&lev->DriverSpawn[i].pos, (float)((s32)lev->DriverSpawn[i].rot.y + 0x400) * (6.2831853f / 4096.0f));
	}
	const s32 nodes = lev->cnt_restart_points;
	if ((nodes > 0) && (nodes <= 0x100) && NativeGuest_Owns(lev->ptr_restart_points, (u32)nodes * sizeof(struct CheckpointNode)))
	{
		for (s32 i = 0; i < SLOP_SHOW_PLACES; i++)
		{
			const struct CheckpointNode *node = &lev->ptr_restart_points[i * nodes / SLOP_SHOW_PLACES];
			const struct CheckpointNode *next = (node->nextIndex_forward < nodes) ? &lev->ptr_restart_points[node->nextIndex_forward] : node;
			Slop_ShowAddPlace(&node->pos, atan2f((float)(next->pos.x - node->pos.x), (float)(next->pos.z - node->pos.z)));
		}
	}
	if (s_slopShow.places == 0)
	{
		Platform_LogWarn("[Special Nights] SETTINGS: level %d can't be shown, there is nowhere to stand\n", levelID);
		return false;
	}
	return true;
}

b32 SlopCup_ShowOpen(struct GameTracker *gGT, s32 levelID, struct Model *kart, b32 wheels)
{
	struct Driver *d = gGT->drivers[0];
	if (s_slopShow.open || (gGT->level1 == NULL) || !(SlopCup_IsLevel(levelID) ? Slop_ShowOurs(gGT, levelID) : Slop_ShowDiscs(levelID)))
	{
		return s_slopShow.open;
	}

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

	s_slopShow.at = 0.0f;
	s_slopShow.open = true;
	if (s_slopShow.disc < 0)
	{
		s_slopStage.quiet = true;
		s_slopShow.thread = Slop_SetTheStage(Slop_ShowTick);
		SlopCup_ShowJump(1);
	}
	return true;
}

void SlopCup_ShowClose(struct GameTracker *gGT)
{
	if (!s_slopShow.open)
	{
		return;
	}
	SlopCup_ShowEnd(gGT);
	for (s32 i = 0; (s_slopShow.disc < 0) && (i < s_slopStage.actors); i++)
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

// What can be seen from where the camera is, as a race finds it: the ground below it
// knows. Over none, or none that knows, things stay as they were.
internal void Slop_ShowDiscSight(struct CameraDC *camera, struct SlopV3 eye)
{
	const Vec3 at = {(s32)eye.x, (s32)eye.y, (s32)eye.z};
	camera->ptrQuadBlock = s_slopShow.seen;
	CAM_FindClosestQuadblock(&GAME_COLLISION_WORK, camera, NULL, &at);
	s_slopShow.seen = camera->ptrQuadBlock;
	const struct PVS *sight = (camera->ptrQuadBlock != NULL) ? camera->ptrQuadBlock->pvs : NULL;
	if (sight == NULL)
	{
		return;
	}
	camera->visLeafSrc = sight->visLeafSrc;
	camera->visFaceSrc = sight->visFaceSrc;
	if ((s_slopShow.level.configFlags & 4) == 0)
	{
		camera->visOVertSrc = sight->visExtraSrc;
	}
	else
	{
		camera->visSCVertSrc = sight->visExtraSrc;
	}
}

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

	const b32 disc = (s_slopShow.disc >= 0);
	struct CameraDC *camera = &gGT->cameraDC[0];
	s_slopShow.menu.level = gGT->level1;
	s_slopShow.menu.visMem = gGT->visMem1;
	s_slopShow.menu.players = gGT->numPlyrCurrGame;
	s_slopShow.menu.renderFlags = gGT->renderFlags;
	s_slopShow.menu.camera = *camera;
	s_slopShow.menu.stars = gGT->stars;
	s_slopShow.menu.rain = gGT->rainBuffer[0];
	gGT->level1 = &s_slopShow.level;
	gGT->visMem1 = disc ? s_slopShow.level.visMem : &s_slopLevel.visMem;
	gGT->numPlyrCurrGame = 1;
	// The main menu draws no level at all, only its models in front of the checkered
	// flag. A track wants everything a race draws, and no flag.
	gGT->renderFlags = RENDER_FLAG_DRAW_LEVEL | RENDER_FLAG_RENDER_BUCKET | RENDER_FLAG_EFFECT_BUCKETS | RENDER_FLAG_TIRES | RENDER_FLAG_PARTICLES |
	                   RENDER_FLAG_SHADOWS | RENDER_FLAG_HEAT_EFFECT | RENDER_FLAG_CLEAR_BACK_BUFFER;
	camera->visLeafSrc = NULL;
	camera->visFaceSrc = NULL;
	camera->visInstSrc = s_slopLevel.noInstances;
	camera->visOVertSrc = NULL;
	camera->visSCVertSrc = NULL;
	camera->ptrQuadBlock = NULL;
	s_slopShow.drawing = true;

	Slop_ShowDrive(gGT, ms);
	const struct SlopV3 eye = Slop_ShowCamera(gGT, pb, ms);
	if (disc)
	{
		gGT->renderFlags |= RENDER_FLAG_STARS | RENDER_FLAG_RAIN;
		gGT->stars = s_slopShow.level.stars;
		gGT->rainBuffer[0] = s_slopShow.rain;
		gGT->rainBuffer[0].cameraPos = pb->pos;
		Slop_ShowDiscSight(camera, eye);
		return;
	}
	const struct PVS *seen = &s_slopLevel.pvs[Slop_ShowCluster(eye)];
	camera->visLeafSrc = seen->visLeafSrc;
	camera->visFaceSrc = seen->visFaceSrc;
	s_slopCup.active = true;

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
	gGT->stars = s_slopShow.menu.stars;
	s_slopShow.rain = gGT->rainBuffer[0];
	gGT->rainBuffer[0] = s_slopShow.menu.rain;
	s_slopCup.active = false;
	s_slopShow.drawing = false;
}

#endif
