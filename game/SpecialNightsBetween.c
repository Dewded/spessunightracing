#include <common.h>

// Special Nights: more pictures a second (native builds only).
//
// The game takes 30 steps a second, and that stays. But once a step is taken, the game knows
// where everything will be in the next picture, and that one is only due a thirtieth of a
// second after the last. So a picture (or three) from in between can be shown on the way:
// everything half as far (or a quarter...) from where it was to where it is now. Nothing is
// guessed and no picture of the game comes later than it would.
//
// The world is drawn for it by the game's own code. That code changes things as it goes, so
// all of the game's memory is put back afterwards (platform/native_keep.c): the race can't
// tell that there was another picture. The HUD stays the one of the picture before.

#if defined(CTR_NATIVE)

#include <math.h>
#include <string.h>

#include <platform/native_beat.h>
#include <platform/native_draw.h>
#include <platform/native_guest.h>
#include <platform/native_hitch.h>
#include <platform/native_keep.h>
#include <platform/native_pace.h>
#include <platform/native_perf.h>
#include <platform/native_renderer.h>
#include <platform/native_replay_scheduler.h>
#include <platform/native_rt.h>
#include <platform/native_screenshot.h>
#include <platform/native_subpixel.h>

#define SN_BETWEEN_THINGS     512
#define SN_BETWEEN_PARTICLES  512
#define SN_BETWEEN_KARTS      8
#define SN_BETWEEN_VIEWS      4
#define SN_BETWEEN_HUD_PARTS  8
#define SN_BETWEEN_HUD_SLOTS  4     // of a view's ordering table, from the front
#define SN_BETWEEN_HUD_PRIMS  256   // in one of them
#define SN_BETWEEN_TURN       0x300 // a camera that turns more than this has cut to another place
#define SN_BETWEEN_VIEW_OT    0x400 // entries for each view, after the HUD's
#define SN_BETWEEN_HUD_OT     6
#define SN_BETWEEN_REST_LEAST 2 // seconds without them, when the computer is too slow
#define SN_BETWEEN_REST_MOST  64
#define SN_BETWEEN_MISSING    40 // more than one step in five without all of its pictures gets there

// What moves of a kart, a thing, a particle and a camera, as they were in the last step.
struct SpecialNightsBetweenKart
{
	b32 there;
	struct Instance *body;
	s32 pos[3];
	SVec3Slot rot;
	s16 wheelTurn;
	s32 ground;
};

struct SpecialNightsBetweenView
{
	SVec3 pos;
	SVec3 rot;
	s32 lens[2];
};

struct SpecialNightsBetweenHud
{
	const u8 *start[SN_BETWEEN_HUD_PARTS];
	const u8 *end[SN_BETWEEN_HUD_PARTS];
	s32 count;
};

global_variable struct
{
	// The step before.
	b32 known;
	u32 step;
	struct Level *level;
	s32 players;
	s32 things;
	s32 particles;
	union
	{
		struct Instance inst;
		u8 room[sizeof(struct Instance) + sizeof(struct InstDrawPerPlayer)]; // MSVC has no arrays of what ends in an open list
	} thing[SN_BETWEEN_THINGS];
	struct Particle particle[SN_BETWEEN_PARTICLES];
	struct SpecialNightsBetweenKart kart[SN_BETWEEN_KARTS];
	struct SpecialNightsBetweenView view[SN_BETWEEN_VIEWS];

	// Where the HUD's polygons are, for each of the game's two buffers.
	struct SpecialNightsBetweenHud hud[2];

	// While one is drawn.
	b32 drawing;
	b32 turned[SN_BETWEEN_VIEWS];
	MATRIX turn[SN_BETWEEN_VIEWS];

	// Time, in ticks.
	u64 build; // that one usually takes
	u64 due;   // the VBlank after the last step
	b32 shown; // there was one after the last step
	u64 restUntil;
	s32 rest;    // seconds
	s32 good;    // steps that went well, one after the other
	s32 missing; // goes up when there was no time for a picture, and slowly down
} s_snBetween;

// Two sets, as one may still be drawn while the next is built.
global_variable u32 s_snBetweenPrims[2][0x200000 / sizeof(u32)];
global_variable u32 s_snBetweenSort[2][0x10000 / sizeof(u32)];
global_variable u32 s_snBetweenOT[2][SN_BETWEEN_VIEWS * SN_BETWEEN_VIEW_OT + SN_BETWEEN_HUD_OT];

void *SpecialNights_BetweenBuffer(s32 number, size_t *size)
{
	const s32 set = number & 1;
	switch (number >> 1)
	{
	case 0:
		*size = sizeof(s_snBetweenPrims[set]);
		return s_snBetweenPrims[set];
	case 1:
		*size = sizeof(s_snBetweenSort[set]);
		return s_snBetweenSort[set];
	default:
		*size = sizeof(s_snBetweenOT[set]);
		return s_snBetweenOT[set];
	}
}

void SpecialNights_BetweenHud(const struct GameTracker *gGT, b32 open)
{
	struct SpecialNightsBetweenHud *hud = &s_snBetween.hud[gGT->swapchainIndex & 1];
	const u8 *at = (const u8 *)gGT->backBuffer->primMem.cursor;
	if (open)
	{
		if (hud->count < SN_BETWEEN_HUD_PARTS)
		{
			hud->start[hud->count] = at;
			hud->end[hud->count] = at;
			hud->count++;
		}
		return;
	}
	if (hud->count > 0)
	{
		hud->end[hud->count - 1] = at;
	}
}

b32 SpecialNights_BetweenCamera(const struct PushBuffer *pb, MATRIX *out)
{
	const s32 view = (s32)(pb - &GAME_TRACKER->pushBuffer[0]);
	if (!s_snBetween.drawing || (view < 0) || (view >= SN_BETWEEN_VIEWS) || !s_snBetween.turned[view])
	{
		return false;
	}
	memcpy(out->m, s_snBetween.turn[view].m, sizeof(out->m));
	return true;
}

//--------------------------------------------------------------------------------------------
// The step before

internal struct Instance *SpecialNights_BetweenThing(const struct GameTracker *gGT, s32 i)
{
	return (struct Instance *)((u8 *)gGT->JitPools.instance.ptrPoolData + (u32)i * gGT->JitPools.instance.itemSize);
}

internal struct Particle *SpecialNights_BetweenParticle(const struct GameTracker *gGT, s32 i)
{
	return (struct Particle *)((u8 *)gGT->JitPools.particle.ptrPoolData + (u32)i * gGT->JitPools.particle.itemSize);
}

// Of both pools every place is taken down, also those nobody has right now.
internal void SpecialNights_BetweenRecord(const struct GameTracker *gGT)
{
	s_snBetween.known = true;
	s_snBetween.step = (u32)gGT->frameTimer_MainFrame_ResetDB;
	s_snBetween.level = gGT->level1;
	s_snBetween.players = gGT->numPlyrCurrGame;
	s_snBetween.things = (gGT->JitPools.instance.maxItems < SN_BETWEEN_THINGS) ? gGT->JitPools.instance.maxItems : SN_BETWEEN_THINGS;
	s_snBetween.particles = (gGT->JitPools.particle.maxItems < SN_BETWEEN_PARTICLES) ? gGT->JitPools.particle.maxItems : SN_BETWEEN_PARTICLES;
	for (s32 i = 0; i < s_snBetween.things; i++)
	{
		memcpy(&s_snBetween.thing[i].inst, SpecialNights_BetweenThing(gGT, i), sizeof(struct Instance));
	}
	for (s32 i = 0; i < s_snBetween.particles; i++)
	{
		memcpy(&s_snBetween.particle[i], SpecialNights_BetweenParticle(gGT, i), sizeof(struct Particle));
	}
	for (s32 i = 0; i < SN_BETWEEN_KARTS; i++)
	{
		struct SpecialNightsBetweenKart *kart = &s_snBetween.kart[i];
		const struct Driver *d = gGT->drivers[i];
		kart->there = (d != NULL) && (d->instSelf != NULL);
		if (kart->there)
		{
			kart->body = d->instSelf;
			kart->pos[0] = d->posCurr.x;
			kart->pos[1] = d->posCurr.y;
			kart->pos[2] = d->posCurr.z;
			kart->rot = d->rotCurr;
			kart->wheelTurn = d->wheelRotation;
			kart->ground = d->quadBlockHeight;
		}
	}
	for (s32 i = 0; i < SN_BETWEEN_VIEWS; i++)
	{
		const struct PushBuffer *pb = &gGT->pushBuffer[i];
		s_snBetween.view[i].pos = pb->pos;
		s_snBetween.view[i].rot = pb->rot;
		s_snBetween.view[i].lens[0] = pb->distanceToScreen_PREV;
		s_snBetween.view[i].lens[1] = pb->distanceToScreen_CURR;
	}
}

//--------------------------------------------------------------------------------------------
// On the way from there to here

// A quick turn: on the straight way between two directions they get shorter.
internal void SpecialNights_BetweenTurn(MATRIX *to, const MATRIX *from, float f)
{
	float mixed[3][3];
	float grow[3];
	if (memcmp(to->m, from->m, sizeof(to->m)) == 0)
	{
		return;
	}
	for (s32 c = 0; c < 3; c++)
	{
		float is = 0.0f, was = 0.0f, now = 0.0f;
		for (s32 r = 0; r < 3; r++)
		{
			const float a = (float)from->m[r][c];
			const float b = (float)to->m[r][c];
			const float m = SpecialNights_Mix(a, b, f);
			was += a * a;
			now += b * b;
			is += m * m;
			mixed[r][c] = m;
		}
		const float wanted = SpecialNights_Mix(sqrtf(was), sqrtf(now), f);
		const float got = sqrtf(is);
		if (got < wanted * 0.5f)
		{
			return; // more than a third of a turn: anything between would be a guess
		}
		grow[c] = (got > 0.0f) ? (wanted / got) : 1.0f;
	}
	for (s32 r = 0; r < 3; r++)
	{
		for (s32 c = 0; c < 3; c++)
		{
			const float m = floorf(mixed[r][c] * grow[c] + 0.5f);
			to->m[r][c] = (s16)((m > 32767.0f) ? 32767.0f : ((m < -32768.0f) ? -32768.0f : m));
		}
	}
}

// How far kart `d` still has to go, and at `pos` of the way: what came out of it just now
// has to stay with it. false: it doesn't move, or jumps.
internal b32 SpecialNights_BetweenBehind(const struct Driver *d, const struct SpecialNightsBetweenKart *was, float f, s32 *back)
{
	const s32 now[3] = {d->posCurr.x, d->posCurr.y, d->posCurr.z};
	if (!was->there || (was->body != d->instSelf) || !SpecialNights_Near(was->pos, now, SN_STAGE_JUMP << 8))
	{
		return false;
	}
	for (s32 i = 0; i < 3; i++)
	{
		back[i] = SpecialNights_MixWhole(was->pos[i], now[i], f) - now[i];
	}
	return true;
}

// The flames of a turbo have another model in every step.
internal b32 SpecialNights_IsFlame(const struct Model *model)
{
	return ((model->id >= STATIC_TURBO_EFFECT) && (model->id <= STATIC_TURBO_EFFECT7)) || (SpecialNights_BlueFlameNumber(model) >= 0);
}

internal void SpecialNights_BetweenOneThing(struct Instance *inst, const struct Instance *was, float f)
{
	// Another one in the same place, or one that was put somewhere else. (A rocket gets the
	// place and the thread of whatever was there last.)
	if ((inst->model == NULL) || (was->model == NULL) || (inst->thread != was->thread) ||
	    ((inst->model != was->model) && (!SpecialNights_IsFlame(inst->model) || !SpecialNights_IsFlame(was->model))) ||
	    !SpecialNights_Near(was->matrix.t, inst->matrix.t, SN_STAGE_JUMP))
	{
		return;
	}
	inst->scale.x = (s16)SpecialNights_MixWhole(was->scale.x, inst->scale.x, f);
	inst->scale.y = (s16)SpecialNights_MixWhole(was->scale.y, inst->scale.y, f);
	inst->scale.z = (s16)SpecialNights_MixWhole(was->scale.z, inst->scale.z, f);
	inst->alphaScale = (s16)SpecialNights_MixWhole(was->alphaScale, inst->alphaScale, f);
	if (((inst->flags & was->flags) & SPLIT_LINE) != 0)
	{
		inst->vertSplit = (s16)SpecialNights_MixWhole(was->vertSplit, inst->vertSplit, f);
	}
	SpecialNights_BetweenTurn(&inst->matrix, &was->matrix, f);
	for (s32 i = 0; i < 3; i++)
	{
		inst->matrix.t[i] = SpecialNights_MixWhole(was->matrix.t[i], inst->matrix.t[i], f);
	}
}

// A puff that wasn't there in the last step. It comes out of its kart, which isn't there yet.
internal void SpecialNights_BetweenNewParticle(const struct GameTracker *gGT, struct Particle *p, float f)
{
	if ((p->owner.driverInst == NULL) || ((p->flagsSetColor & PARTICLE_SET_COLOR_FLAG_DRIVER_LOCAL) != 0))
	{
		return;
	}
	for (s32 i = 0; i < SN_BETWEEN_KARTS; i++)
	{
		const struct Driver *d = gGT->drivers[i];
		s32 back[3];
		if ((d != NULL) && (d->instSelf == p->owner.driverInst))
		{
			if (SpecialNights_BetweenBehind(d, &s_snBetween.kart[i], f, back))
			{
				p->axis[0].startVal += back[0];
				p->axis[1].startVal += back[1];
				p->axis[2].startVal += back[2];
			}
			return;
		}
	}
}

internal void SpecialNights_BetweenOneParticle(const struct GameTracker *gGT, struct Particle *p, const struct Particle *was, float f)
{
	const s32 here[3] = {p->axis[0].startVal, p->axis[1].startVal, p->axis[2].startVal};
	const s32 there[3] = {was->axis[0].startVal, was->axis[1].startVal, was->axis[2].startVal};
	if ((p->ptrIconGroup != was->ptrIconGroup) || (p->flagsSetColor != was->flagsSetColor) || (p->flagsAxis != was->flagsAxis) ||
	    (p->owner.driverInst != was->owner.driverInst) || (p->framesLeftInLife > was->framesLeftInLife) || !SpecialNights_Near(there, here, SN_STAGE_PUFF))
	{
		SpecialNights_BetweenNewParticle(gGT, p, f);
		return;
	}
	const b32 line = (p->flagsSetColor & PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE) != 0;
	for (s32 i = 0; i < (s32)len(p->axis); i++)
	{
		if ((i != PARTICLE_AXIS_ICON_FRAME_OR_LINE_COLOR) || !line)
		{
			p->axis[i].startVal = SpecialNights_MixWhole(was->axis[i].startVal, p->axis[i].startVal, f);
		}
	}
}

internal void SpecialNights_BetweenOneKart(struct Driver *d, const struct SpecialNightsBetweenKart *was, float f)
{
	s32 now[3] = {d->posCurr.x, d->posCurr.y, d->posCurr.z};
	if (!was->there || (was->body != d->instSelf) || !SpecialNights_Near(was->pos, now, SN_STAGE_JUMP << 8))
	{
		return;
	}
	d->posCurr.x = SpecialNights_MixWhole(was->pos[0], now[0], f);
	d->posCurr.y = SpecialNights_MixWhole(was->pos[1], now[1], f);
	d->posCurr.z = SpecialNights_MixWhole(was->pos[2], now[2], f);
	d->rotCurr.x = SpecialNights_MixAngle(was->rot.x, d->rotCurr.x, f);
	d->rotCurr.y = SpecialNights_MixAngle(was->rot.y, d->rotCurr.y, f);
	d->rotCurr.z = SpecialNights_MixAngle(was->rot.z, d->rotCurr.z, f);
	d->rotCurr.w = SpecialNights_MixAngle(was->rot.w, d->rotCurr.w, f);
	d->wheelRotation = (s16)SpecialNights_MixWhole(was->wheelTurn, d->wheelRotation, f);
	d->quadBlockHeight = SpecialNights_MixWhole(was->ground, d->quadBlockHeight, f);

	// The newest piece of a skid mark ends where the wheels are now.
	const s32 newest = d->skidmarkFrameIndex & DRIVER_SKIDMARK_FRAME_INDEX_MASK;
	const s32 before = (newest + 1) & DRIVER_SKIDMARK_FRAME_INDEX_MASK;
	for (s32 tire = 0; tire < DRIVER_SKIDMARK_TIRE_COUNT; tire++)
	{
		const u32 bit = 1u << tire;
		if (((d->skidmarkEnableFlags & bit) == 0) || (((d->skidmarkEnableFlags >> DRIVER_SKIDMARK_HISTORY_SHIFT) & bit) == 0))
		{
			continue;
		}
		for (s32 side = 0; side < 2; side++)
		{
			SVECTOR *to = &d->skidmarks[newest][tire].edge[side];
			const SVECTOR *from = &d->skidmarks[before][tire].edge[side];
			to->vx = (s16)SpecialNights_MixWhole(from->vx, to->vx, f);
			to->vy = (s16)SpecialNights_MixWhole(from->vy, to->vy, f);
			to->vz = (s16)SpecialNights_MixWhole(from->vz, to->vz, f);
		}
	}
}

internal void SpecialNights_BetweenOneView(struct PushBuffer *pb, s32 i, float f)
{
	const struct SpecialNightsBetweenView *was = &s_snBetween.view[i];
	const s32 here[3] = {pb->pos.x, pb->pos.y, pb->pos.z};
	const s32 there[3] = {was->pos.x, was->pos.y, was->pos.z};
	const s32 turn[3] = {((pb->rot.x - was->rot.x + 0x800) & 0xfff) - 0x800, ((pb->rot.y - was->rot.y + 0x800) & 0xfff) - 0x800,
	                     ((pb->rot.z - was->rot.z + 0x800) & 0xfff) - 0x800};
	const s32 still[3] = {0, 0, 0};
	s_snBetween.turned[i] = false;
	if (!SpecialNights_Near(there, here, SN_STAGE_JUMP) || !SpecialNights_Near(still, turn, SN_BETWEEN_TURN))
	{
		return;
	}

	// The game's angles are coarse: half a step of one is a pixel and more on the screen.
	MATRIX from;
	SVec3 rot = was->rot;
	ConvertRotToMatrix(&from, &rot);
	rot = pb->rot;
	ConvertRotToMatrix(&s_snBetween.turn[i], &rot);
	SpecialNights_BetweenTurn(&s_snBetween.turn[i], &from, f);
	s_snBetween.turned[i] = true;

	pb->pos.x = (s16)SpecialNights_MixWhole(was->pos.x, pb->pos.x, f);
	pb->pos.y = (s16)SpecialNights_MixWhole(was->pos.y, pb->pos.y, f);
	pb->pos.z = (s16)SpecialNights_MixWhole(was->pos.z, pb->pos.z, f);
	pb->rot.x = SpecialNights_MixAngle(was->rot.x, pb->rot.x, f);
	pb->rot.y = SpecialNights_MixAngle(was->rot.y, pb->rot.y, f);
	pb->rot.z = SpecialNights_MixAngle(was->rot.z, pb->rot.z, f);
	pb->distanceToScreen_PREV = SpecialNights_MixWhole(was->lens[0], pb->distanceToScreen_PREV, f);
	pb->distanceToScreen_CURR = SpecialNights_MixWhole(was->lens[1], pb->distanceToScreen_CURR, f);
}

internal void SpecialNights_BetweenMove(struct GameTracker *gGT, float f)
{
	for (s32 i = 0; i < s_snBetween.things; i++)
	{
		SpecialNights_BetweenOneThing(SpecialNights_BetweenThing(gGT, i), &s_snBetween.thing[i].inst, f);
	}
	for (s32 i = 0; i < s_snBetween.particles; i++)
	{
		SpecialNights_BetweenOneParticle(gGT, SpecialNights_BetweenParticle(gGT, i), &s_snBetween.particle[i], f);
	}
	for (s32 i = 0; i < SN_BETWEEN_KARTS; i++)
	{
		if ((gGT->drivers[i] != NULL) && (gGT->drivers[i]->instSelf != NULL))
		{
			SpecialNights_BetweenOneKart(gGT->drivers[i], &s_snBetween.kart[i], f);
		}
	}
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		SpecialNights_BetweenOneView(&gGT->pushBuffer[i], i, f);
	}
	// What the drawing itself moves on with the time stands still.
	gGT->elapsedTimeMS = 0;
}

//--------------------------------------------------------------------------------------------
// The ordering table

internal u32 *SpecialNights_BetweenNext(const u32 *tag)
{
	const u32 link = *tag & 0xffffffu;
	return NativeGpuLinks_IsTerminator(link) ? NULL : (u32 *)NativeGpuLinks_ToHostPointer(link);
}

internal void SpecialNights_BetweenCopy(struct PrimMem *primMem, const u32 *prim, u32 *slot)
{
	const u32 bytes = ((*prim >> 24) + 1) * sizeof(u32);
	u8 *copy = (u8 *)primMem->cursor;
	if ((copy + bytes) > (u8 *)primMem->guardEnd)
	{
		return;
	}
	primMem->cursor = copy + bytes;
	memcpy(copy, prim, bytes);
	*(u32 *)copy = (*prim & 0xff000000u) | (*slot & 0xffffffu);
	*slot = (*slot & 0xff000000u) | CtrGpu_PrimToOTLink24(copy);
}

// The polygons of one slot, all or only those of the HUD, to the same slot of another table.
internal void SpecialNights_BetweenCopySlot(struct PrimMem *primMem, const u32 *from, u32 *to, const struct SpecialNightsBetweenHud *hud)
{
	const u32 *found[SN_BETWEEN_HUD_PRIMS];
	s32 count = 0;
	for (const u32 *prim = SpecialNights_BetweenNext(from); (prim != NULL) && (prim != from - 1); prim = SpecialNights_BetweenNext(prim))
	{
		b32 wanted = hud == NULL;
		for (s32 i = 0; !wanted && (i < hud->count); i++)
		{
			wanted = ((const u8 *)prim >= hud->start[i]) && ((const u8 *)prim < hud->end[i]);
		}
		if (wanted)
		{
			if (count == SN_BETWEEN_HUD_PRIMS)
			{
				break;
			}
			found[count++] = prim;
		}
	}
	// The last one that was added is drawn first.
	while (count > 0)
	{
		SpecialNights_BetweenCopy(primMem, found[--count], to);
	}
}

// Makes the game draw into this set. What the step has drawn already goes along, and the HUD
// of the picture before.
internal u32 *SpecialNights_BetweenTables(struct GameTracker *gGT, s32 set)
{
	const s32 last = 1 - gGT->swapchainIndex;
	const s32 players = gGT->numPlyrCurrGame;
	const s32 entries = players * SN_BETWEEN_VIEW_OT + SN_BETWEEN_HUD_OT;
	const u32 *step = gGT->otSwapchainDB[gGT->swapchainIndex];
	const u32 *before = gGT->otSwapchainDB[last];
	u32 *ot = s_snBetweenOT[set];
	struct DB *db = &gGT->db[last];

	gGT->swapchainIndex = last;
	gGT->backBuffer = db;
	gGT->otSwapchainDB[last] = ot;
	MainInit_NativePrimMem(&db->primMem, (u8 *)s_snBetweenPrims[set]);
	db->primMem.primitiveCount = 0;
	MainInit_NativeOTMem(&db->otMem, s_snBetweenSort[set]);
	db->otMem.uiOT = ot + 1;
	ClearOTagR(ot, entries);
	for (s32 i = 0; i < SN_BETWEEN_VIEWS; i++)
	{
		gGT->pushBuffer[i].ptrOT = ot + SN_BETWEEN_HUD_OT + ((i < players) ? (players - 1 - i) * SN_BETWEEN_VIEW_OT : 0);
	}
	gGT->pushBuffer_UI.ptrOT = ot + 1;
	if (sdata->ptrPushBufferUI != 0)
	{
		struct PushBuffer *fruit = (struct PushBuffer *)(u32)sdata->ptrPushBufferUI;
		fruit->ptrOT = gGT->pushBuffer_UI.ptrOT;
		fruit->renderBucketOTRangeEnd = NULL;
		fruit->renderBucketOTByteOffset = 0;
	}

	// After the views comes the HUD as it was drawn for the picture before. (The table's own
	// entries for one are left out, with whatever is drawn into them.)
	ot[SN_BETWEEN_HUD_OT] = CtrGpu_PrimToOTLink24(&before[SN_BETWEEN_HUD_OT - 1]);
	for (s32 view = 0; view < players; view++)
	{
		const s32 first = SN_BETWEEN_HUD_OT + view * SN_BETWEEN_VIEW_OT;
		for (s32 i = first; i < first + SN_BETWEEN_HUD_SLOTS; i++)
		{
			SpecialNights_BetweenCopySlot(&db->primMem, &before[i], &ot[i], &s_snBetween.hud[last]);
		}
	}
	const u32 token = CtrGpu_PrimToOTLink24(&step[0]);
	for (s32 i = SN_BETWEEN_HUD_OT; i < entries; i++)
	{
		if ((step[i] & 0xffffffu) != token + (u32)(i - 1) * sizeof(u32))
		{
			SpecialNights_BetweenCopySlot(&db->primMem, &step[i], &ot[i], NULL);
		}
	}
	return &ot[entries - 1];
}

//--------------------------------------------------------------------------------------------
// The picture

// The world's part of MainFrame_RenderFrame, in the same order.
internal void SpecialNights_BetweenDraw(struct GameTracker *gGT)
{
	struct Level *lev = gGT->level1;
	struct PrimMem *primMem = &gGT->backBuffer->primMem;

	MainRender_ChooseCorners(gGT);
	NativeGuest_NewFrame(primMem->start, primMem->end);
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		PushBuffer_UpdateFrustum(&gGT->pushBuffer[i]);
	}
	RenderAllWeather(gGT);
	RenderAllConfetti(gGT);
	if (((gGT->renderFlags & RENDER_FLAG_STARS) != 0) && (gGT->stars.numStars != 0))
	{
		RenderStars(&gGT->pushBuffer[0], primMem, &gGT->stars, gGT->numPlyrCurrGame);
	}
	RenderAllBeakerRain(gGT);
	RenderBucket_QueueAllInstances(gGT);
	RenderAllNormalParticles(gGT);
	RenderDispEnv_World(gGT);
	RenderAllFlag0x40(gGT);
	RenderBucket_ExecuteAllInstances(gGT);
	RenderAllTires(gGT);
	RenderAllShadows(gGT);
	RenderAllHeatParticles(gGT);
	PushBuffer_FadeAllWindows();
	if (((gGT->renderFlags & RENDER_FLAG_DRAW_LEVEL) != 0) && (lev->ptr_mesh_info != NULL))
	{
		if (NativeGuest_Owns(lev->ptr_mesh_info, sizeof(*lev->ptr_mesh_info)))
		{
			NativeGuest_BeginDrawing(primMem->cursor);
		}
		RenderAllLevelGeometry(gGT, lev, lev->ptr_mesh_info);
		NativeGuest_EndDrawing(primMem->cursor);
		SlopCup_DrawExtras(gGT);
		RenderDispEnv_World(gGT);
	}
	if (((gGT->renderFlags & RENDER_FLAG_CLEAR_BACK_BUFFER) != 0) && ((lev->clearColor[0].enable != 0) || (lev->clearColor[1].enable != 0)))
	{
		NativeRt_BeginNightTint(primMem->cursor, NATIVE_RT_TINT_SKY);
		CAM_ClearScreen(gGT);
		NativeRt_EndNightTint(primMem->cursor);
	}
}

// The one that is `f` of the way. NULL: it can't be done.
internal u32 *SpecialNights_BetweenBuild(struct GameTracker *gGT, s32 set, float f)
{
	// The music mustn't go on now: that would be put back, too.
	NativeBeat_CloseAll();
	NativeBeat_Hold(true);
	if (!NativeKeep_Take())
	{
		NativeBeat_Hold(false);
		return NULL;
	}
	// Registers that one picture of the game leaves for the next.
	const s32 cameraZ = s_pushBufferFrustumSavedCameraZ;
	const s32 otIndex = sDrawLevelOvr1P_FullDynamicInheritedOtIndex;
	const void *hudPrims = gGT->db[1 - gGT->swapchainIndex].primMem.start;
	u32 *ot = SpecialNights_BetweenTables(gGT, set);
	s_snBetween.drawing = true;
	SpecialNights_BetweenMove(gGT, f);
	SpecialNights_BetweenDraw(gGT);
	s_snBetween.drawing = false;
	s_pushBufferFrustumSavedCameraZ = cameraZ;
	sDrawLevelOvr1P_FullDynamicInheritedOtIndex = otIndex;
	NativeKeep_PutBack();
	NativeBeat_Hold(false);
	NativeSubpixel_AlsoDraws(hudPrims);
	return ot;
}

b32 SpecialNights_IsBetween(void)
{
	return s_snBetween.drawing;
}

//--------------------------------------------------------------------------------------------
// When

internal b32 SpecialNights_BetweenCan(const struct GameTracker *gGT)
{
	return MainFrame_DrawsBeside(gGT) && !SpecialNights_OnStage() && ((gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) == 0) && !NativeScreenshot_Wanted() &&
#if defined(CTR_INTERNAL)
	       !NativeReplayScheduler_IsPlaying() &&
#endif
	       (sdata->vsyncTillFlip == 2) && s_snBetween.known && (s_snBetween.step + 1 == (u32)gGT->frameTimer_MainFrame_ResetDB) &&
	       (s_snBetween.level == gGT->level1) && (s_snBetween.players == gGT->numPlyrCurrGame);
}

// Leaves them out for a while, longer each time.
internal void SpecialNights_BetweenRest(u64 now)
{
	s_snBetween.rest = (s_snBetween.rest == 0) ? SN_BETWEEN_REST_LEAST : s_snBetween.rest * 2;
	s_snBetween.rest = (s_snBetween.rest > SN_BETWEEN_REST_MOST) ? SN_BETWEEN_REST_MOST : s_snBetween.rest;
	s_snBetween.restUntil = now + (u64)s_snBetween.rest * SDL_GetPerformanceFrequency();
	s_snBetween.good = 0;
	s_snBetween.missing = 0;
}

// Whether the game's own picture came late last time because of them: then they rest.
internal b32 SpecialNights_BetweenRests(u64 now, u64 due, u64 step)
{
	const u64 second = SDL_GetPerformanceFrequency();
	const u64 took = due - s_snBetween.due;
	if (s_snBetween.shown && (took > step * 5 / 2) && (took < second))
	{
		SpecialNights_BetweenRest(now);
	}
	else if (s_snBetween.shown && (++s_snBetween.good >= 300))
	{
		s_snBetween.rest = 0;
	}
	s_snBetween.due = due;
	return now < s_snBetween.restUntil;
}

// Between a step of the game and its picture.
void SpecialNights_BetweenFrame(struct GameTracker *gGT)
{
	s32 pictures = NativeDisplay_GetFrameRate() / 30;
	const float hz = NativePace_ScreenHz();
	while ((pictures > 1) && (hz > 0.0f) && (hz < (float)pictures * 28.0f))
	{
		pictures /= 2; // the screen wouldn't show them
	}
	const b32 can = (pictures > 1) && SpecialNights_BetweenCan(gGT);
	s32 shown = 0;

	NativeRt_SetPictures(can ? pictures : 1);
	if (can)
	{
		u64 step;
		const u64 due = Platform_NextVBlank(&step);
		const u64 flip = due + step;
		const u64 apart = step * 2 / (u64)pictures;
		const b32 rests = SpecialNights_BetweenRests(SDL_GetPerformanceCounter(), due, step);
		for (s32 k = 1; !rests && (k < pictures); k++)
		{
			const u64 when = flip - (u64)(pictures - k) * apart;
			const u64 start = SDL_GetPerformanceCounter();
			const u64 ready = start + s_snBetween.build;
			const u64 next = (ready > when) ? ready : when;
			// Not one that would be late itself, or make the game's own picture late.
			if ((ready > when + apart / 4) || (next + s_snBetween.build + step / 16 > flip))
			{
				// The slow one may have been an exception: before long it is tried again.
				s_snBetween.build -= s_snBetween.build / 32;
				continue;
			}
			NativePerf_BeginScope(NATIVE_PERF_BUCKET_BETWEEN);
			u32 *ot = SpecialNights_BetweenBuild(gGT, k & 1, (float)k / (float)pictures);
			NativePerf_EndScope(NATIVE_PERF_BUCKET_BETWEEN);
			if (ot == NULL)
			{
				break;
			}
			const u64 built = SDL_GetPerformanceCounter() - start;
			s_snBetween.build = (s_snBetween.build == 0) ? built : (s_snBetween.build * 7 + built) / 8;
			Platform_WaitUntil(when);
			NativeBeat_PlayDue();
			shown++;
			NativeRenderer_SetPictures(pictures);
			NativePace_SetPictures(pictures);
			PutDrawEnv(&gGT->db[1 - gGT->swapchainIndex].drawEnv);
			PutDispEnv(&gGT->db[gGT->swapchainIndex].dispEnv);
			Platform_SubmitBetween(ot);
		}
		NativeHitch_Between(shown, pictures - 1 - shown);
		if (!rests)
		{
			// Now one and now none looks worse than none at all.
			s_snBetween.missing += (shown < pictures - 1) ? 4 : ((s_snBetween.missing > 0) ? -1 : 0);
			if (s_snBetween.missing >= SN_BETWEEN_MISSING)
			{
				SpecialNights_BetweenRest(SDL_GetPerformanceCounter());
			}
		}
	}
	if (shown == 0)
	{
		NativeRenderer_SetPictures(1);
		NativePace_SetPictures(1);
		s_snBetween.known = false;
	}
	s_snBetween.shown = shown > 0;
	if (pictures > 1)
	{
		SpecialNights_BetweenRecord(gGT);
	}
	s_snBetween.hud[gGT->swapchainIndex & 1].count = 0;
}

#endif
