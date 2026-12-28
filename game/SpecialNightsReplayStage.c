#include <common.h>

// Special Nights replays, part 2: the stage (native builds only).
//
// To show a moment of a tape, the frame is drawn by the game's own code, with other
// karts, things and smoke in the race's place: SpecialNights_StageSet puts them
// there before a frame, SpecialNights_StageClear puts the race back after it. The
// race itself doesn't notice; its logic doesn't run meanwhile.

#if defined(CTR_NATIVE)

#include <math.h>
#include <string.h>

#define SN_STAGE_JUMP   700 // farther than this in a frame is not a movement
#define SN_STAGE_PUFF   (400 << 8)
#define SN_STAGE_FAMILY 128
#define SN_STAGE_LENS   130.0f // nobody else comes this close to the camera

struct SpecialNightsCamera
{
	float pos[3];
	float yaw, pitch, roll; // radians; yaw 0 looks along -z, as the game has it
	float lens;             // the screen's distance; 450 is what one player races with
};

global_variable struct
{
	b32 set;
	b32 seen;
	struct GameTracker race;                  // the race's, while the stage is set
	const struct SpecialNightsTapeInfo *cast; // who drives, if not those in the race that is loaded
	struct Model *castModel[SN_WORLD_KARTS];
	s32 star; // whose kart may be right in front of the camera
	struct RectMenu *menu;
	u16 finalLap[4];
	struct SpecialNightsSeen lists;
	struct SpecialNightsCamera camera;
	float door;

	union
	{
		struct Instance inst;
		u8 room[sizeof(struct Instance) + sizeof(struct InstDrawPerPlayer)]; // for one screen
	} thing[SN_WORLD_THINGS];
	struct Particle particle[SN_WORLD_PARTICLES];
	struct Driver kart[SN_WORLD_KARTS];
	struct Thread kartThread[SN_WORLD_KARTS];
	struct Thread flameThread[SN_WORLD_KARTS];
	struct Thread family[SN_STAGE_FAMILY];
	struct Turbo turbo[SN_WORLD_KARTS];
	struct Instance *nothing[2];
} s_snStage;

b32 SpecialNights_OnStage(void)
{
	return s_snStage.set;
}

internal struct Instance *SpecialNights_StageThing(s32 number)
{
	return ((number > 0) && (number <= SN_WORLD_THINGS)) ? &s_snStage.thing[number - 1].inst : NULL;
}

internal float SpecialNights_Mix(float a, float b, float f)
{
	return a + (b - a) * f;
}

internal s32 SpecialNights_MixWhole(s32 a, s32 b, float f)
{
	return a + (s32)floorf((float)(b - a) * f + 0.5f);
}

internal s16 SpecialNights_MixAngle(s16 a, s16 b, float f)
{
	const s32 way = ((((s32)b - (s32)a) + 0x800) & 0xfff) - 0x800;
	return (s16)((s32)a + (s32)floorf((float)way * f + 0.5f));
}

internal b32 SpecialNights_Near(const s32 *a, const s32 *b, s32 most)
{
	for (s32 i = 0; i < 3; i++)
	{
		const s32 d = b[i] - a[i];
		if ((d > most) || (d < -most))
		{
			return false;
		}
	}
	return true;
}

// Not the drivers of the race that is loaded, but these. NULL: those of the race.
internal void SpecialNights_StageCast(const struct SpecialNightsTapeInfo *info)
{
	if (s_snStage.cast == info)
	{
		return;
	}
	s_snStage.cast = info;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		const s32 character = (info != NULL) ? info->character[i] : -1;
		s_snStage.castModel[i] = ((character >= 0) && (character <= NITROS_OXIDE)) ? SpecialNights_CachedRacerModel(BI_RACERMODELHI + character) : NULL;
	}
}

internal struct Model *SpecialNights_StageModel(struct GameTracker *gGT, s32 kind, s32 number)
{
	switch (kind)
	{
	case SN_MODEL_NUMBER:
		return (number < (s32)len(gGT->modelPtr)) ? gGT->modelPtr[number] : NULL;
	case SN_MODEL_KART:
	{
		if (number >= SN_WORLD_KARTS)
		{
			return NULL;
		}
		if (s_snStage.cast != NULL)
		{
			if (s_snStage.castModel[number] != NULL)
			{
				return s_snStage.castModel[number];
			}
		}
		const struct Driver *d = s_snStage.race.drivers[number];
		return ((d != NULL) && (d->instSelf != NULL)) ? d->instSelf->model : NULL;
	}
	case SN_MODEL_BLUE:
		return SpecialNights_BlueFlameModel(number);
	case SN_MODEL_LEVEL:
		return (number < (s32)gGT->level1->numModels) ? gGT->level1->ptrModelsPtrArray[number] : NULL;
	case SN_MODEL_SLOP_CAST:
		return SlopCup_CastModel(number);
	default:
		return NULL;
	}
}

// A model that isn't the one it was taken down from may move less.
internal void SpecialNights_StageAnimation(struct Instance *inst)
{
	s32 frames = INSTANCE_GetNumAnimFrames(inst, inst->animIndex);
	if (frames == 0)
	{
		inst->animIndex = 0;
		frames = INSTANCE_GetNumAnimFrames(inst, 0);
	}
	if ((inst->animFrame < 0) || (inst->animFrame >= frames))
	{
		inst->animFrame = (s16)((frames > 0) ? (frames - 1) : 0);
	}
}

// One thing, `f` of the way from its record in one frame to that in the next.
internal b32 SpecialNights_StageOneThing(struct GameTracker *gGT, s32 slot, const struct SpecialNightsWorldThing *a, const struct SpecialNightsWorldThing *b,
                                         float f)
{
	struct Instance *inst = SpecialNights_StageThing(slot + 1);
	struct Model *model = (a->kind != SN_MODEL_NONE) ? SpecialNights_StageModel(gGT, a->kind, a->model) : NULL;
	inst->model = model;
	inst->idpp[0].instFlags = 0;
	if (model == NULL)
	{
		return false;
	}
	const b32 same = (b->kind == a->kind) && (b->model == a->model) && (b->family == a->family) && SpecialNights_Near(a->pos, b->pos, SN_STAGE_JUMP);
	const float g = same ? f : 0.0f;
	const struct SpecialNightsWorldThing *n = same ? b : a;

	inst->scale.x = (s16)SpecialNights_MixWhole(a->scale[0], n->scale[0], g);
	inst->scale.y = (s16)SpecialNights_MixWhole(a->scale[1], n->scale[1], g);
	inst->scale.z = (s16)SpecialNights_MixWhole(a->scale[2], n->scale[2], g);
	inst->alphaScale = (s16)SpecialNights_MixWhole(a->alpha, n->alpha, g);
	inst->colorRGBA = a->color;
	inst->flags = a->flags & ~OWNER_PUSHBUFFER_GATE;
	inst->instDef = NULL;
	for (s32 r = 0; r < 3; r++)
	{
		for (s32 c = 0; c < 3; c++)
		{
			inst->matrix.m[r][c] = (s16)SpecialNights_MixWhole(a->turn[r][c], n->turn[r][c], g);
		}
		inst->matrix.t[r] = SpecialNights_MixWhole(a->pos[r], n->pos[r], g);
	}
	inst->depthBiasNormal = a->bias[0];
	inst->depthBiasSecondary = a->bias[1];
	inst->animIndex = a->anim;
	inst->specLightX = a->spec;
	inst->animFrame = a->frame;
	SpecialNights_StageAnimation(inst);
	inst->vertSplit = (s16)((((a->flags | n->flags) & SPLIT_LINE) != 0) ? SpecialNights_MixWhole(a->split, n->split, g) : a->split);
	inst->reflectionRGBA = a->reflection;
	inst->compressedNormalAndDriverIndex = a->normal;
	inst->idpp[0].mh = NULL;
	inst->idpp[0].pushBuffer = &gGT->pushBuffer[0];

	struct Thread *family = ((a->family > 0) && (a->family < SN_STAGE_FAMILY)) ? &s_snStage.family[a->family] : NULL;
	if ((family != NULL) && (family->inst == NULL))
	{
		family->inst = inst;
	}
	inst->thread = family;
	return true;
}

internal void SpecialNights_StageKart(struct GameTracker *gGT, s32 i, const struct SpecialNightsWorldKart *a, const struct SpecialNightsWorldKart *b, float f)
{
	struct Driver *d = &s_snStage.kart[i];
	struct Instance *body = SpecialNights_StageThing(a->thing);
	gGT->drivers[i] = NULL;
	if (!a->there || (body == NULL) || (body->model == NULL))
	{
		return;
	}
	const b32 same = b->there && SpecialNights_Near(a->pos, b->pos, SN_STAGE_JUMP << 8);
	const float g = same ? f : 0.0f;
	const struct SpecialNightsWorldKart *n = same ? b : a;

	d->driverID = (s8)i;
	d->instSelf = body;
	d->wheelSprites = ICONGROUP_GETICONS(gGT->iconGroup[0]);
	d->wheelSize = (u16)a->wheelSize;
	// Somebody drives through the camera: they can't be seen for that moment.
	const float *eye = s_snStage.camera.pos;
	const float off[3] = {(float)(a->pos[0] >> 8) - eye[0], (float)(a->pos[1] >> 8) + 40.0f - eye[1], (float)(a->pos[2] >> 8) - eye[2]};
	if ((i != s_snStage.star) && (off[0] * off[0] + off[1] * off[1] + off[2] * off[2] < SN_STAGE_LENS * SN_STAGE_LENS))
	{
		body->flags |= HIDE_MODEL;
		d->wheelSize = 0;
	}
	d->wheelRotation = (s16)SpecialNights_MixWhole(a->wheelTurn, n->wheelTurn, g);
	d->tireColor = a->tireColor;
	d->actionsFlagSet = a->actions;
	d->hazardTimer = a->hazard;
	d->invisibleTimer = 0; // whoever hides from the others is a ghost in the replay
	d->invincibleTimer = a->invincible;
	d->kartState = a->state;
	d->speedApprox = a->speed;
	d->driverRank = a->place;
	d->quadBlockHeight = SpecialNights_MixWhole(a->ground, n->ground, g);
	d->posCurr.x = SpecialNights_MixWhole(a->pos[0], n->pos[0], g);
	d->posCurr.y = SpecialNights_MixWhole(a->pos[1], n->pos[1], g);
	d->posCurr.z = SpecialNights_MixWhole(a->pos[2], n->pos[2], g);
	d->rotCurr.x = SpecialNights_MixAngle(a->rot[0], n->rot[0], g);
	d->rotCurr.y = SpecialNights_MixAngle(a->rot[1], n->rot[1], g);
	d->rotCurr.z = SpecialNights_MixAngle(a->rot[2], n->rot[2], g);
	d->rotCurr.w = SpecialNights_MixAngle(a->rot[3], n->rot[3], g);
	d->AxisAngle3_normalVec.x = a->normal[0];
	d->AxisAngle3_normalVec.y = a->normal[1];
	d->AxisAngle3_normalVec.z = a->normal[2];
	d->skidmarkEnableFlags = a->skidOn;
	d->skidmarkFrameIndex = (char)a->skidAt;
	memcpy(d->skidmarks, a->skid, sizeof(d->skidmarks));
	gGT->drivers[i] = d;

	struct Thread *t = &s_snStage.kartThread[i];
	t->object = d;
	t->inst = body;
	t->modelIndex = (i < s_snStage.race.numPlyrCurrGame) ? DYNAMIC_PLAYER : DYNAMIC_ROBOT_CAR;
	t->siblingThread = gGT->threadBuckets[PLAYER].thread;
	gGT->threadBuckets[PLAYER].thread = t;
	body->thread = t;

	struct Instance *flame[2] = {SpecialNights_StageThing(a->flame[0]), SpecialNights_StageThing(a->flame[1])};
	if ((flame[0] != NULL) && (flame[1] != NULL) && (flame[0]->model != NULL) && (flame[1]->model != NULL))
	{
		struct Turbo *turbo = &s_snStage.turbo[i];
		struct Thread *ft = &s_snStage.flameThread[i];
		turbo->inst = flame[1];
		turbo->driver = d;
		turbo->fireSize = a->flameSize;
		ft->object = turbo;
		ft->inst = flame[0];
		ft->siblingThread = gGT->threadBuckets[TURBO].thread;
		gGT->threadBuckets[TURBO].thread = ft;
		flame[0]->thread = ft;
		flame[1]->thread = ft;
	}
}

internal void SpecialNights_StageParticle(struct GameTracker *gGT, s32 slot, const struct SpecialNightsWorldParticle *a,
                                          const struct SpecialNightsWorldParticle *b, float f)
{
	struct Particle *p = &s_snStage.particle[slot];
	if ((a->list == 0) || (a->group > len(gGT->iconGroup)))
	{
		return;
	}
	// The same one a frame later, not another in its place.
	const b32 same = (b->list == a->list) && (b->group == a->group) && (b->colorFlags == a->colorFlags) && (b->axisFlags == a->axisFlags) &&
	                 (b->owner == a->owner) && ((a->life == 0) || (b->life <= a->life)) && SpecialNights_Near(a->axis, b->axis, SN_STAGE_PUFF);
	const b32 line = (a->colorFlags & PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE) != 0;
	p->ptrIconGroup = (a->group > 0) ? gGT->iconGroup[a->group - 1] : NULL;
	p->ptrIconArray = (p->ptrIconGroup != NULL) ? (ICONGROUP_GETICONS(p->ptrIconGroup))[0] : NULL;
	p->driverID = -1;
	p->flagsSetColor = a->colorFlags;
	p->flagsAxis = a->axisFlags;
	p->framesLeftInLife = a->life;
	p->renderDepthLimit = a->farthest;
	p->otIndexOffset = a->order;
	p->owner.driverInst = SpecialNights_StageThing(a->owner);
	for (s32 i = 0; i < (s32)len(p->axis); i++)
	{
		const b32 number = (i == PARTICLE_AXIS_ICON_FRAME_OR_LINE_COLOR) && line;
		p->axis[i].startVal = (same && !number) ? SpecialNights_MixWhole(a->axis[i], b->axis[i], f) : a->axis[i];
	}
	if (line)
	{
		memcpy(&p->axis[PARTICLE_AXIS_ICON_FRAME_OR_LINE_COLOR].velocity, &a->lineColor, sizeof(a->lineColor));
	}
	if (((a->colorFlags & PARTICLE_SET_COLOR_FLAG_DRIVER_LOCAL) != 0) && ((p->owner.driverInst == NULL) || (p->owner.driverInst->model == NULL)))
	{
		return;
	}
	struct Particle **list = (a->list == 2) ? &gGT->particleList_heatWarp : &gGT->particleList_ordinary;
	p->next = *list;
	*list = p;
	gGT->numParticles++;
}

// The camera's axes as the game's matrices want them, finer than its angles go.
b32 SpecialNights_StageCameraMatrix(const struct PushBuffer *pb, MATRIX *out)
{
	if (!s_snStage.set || (pb != &GAME_TRACKER->pushBuffer[0]))
	{
		return false;
	}
	const struct SpecialNightsCamera *c = &s_snStage.camera;
	const float sy = sinf(c->yaw), cy = cosf(c->yaw), sp = sinf(c->pitch), cp = cosf(c->pitch), sr = sinf(c->roll), cr = cosf(c->roll);
	const float ahead[3] = {-sy * cp, sp, -cy * cp};
	const float right[3] = {cy, 0.0f, -sy};
	// Down the screen: what is left once ahead and right are there.
	const float down[3] = {ahead[1] * right[2] - ahead[2] * right[1], ahead[2] * right[0] - ahead[0] * right[2], ahead[0] * right[1] - ahead[1] * right[0]};
	for (s32 i = 0; i < 3; i++)
	{
		out->m[i][0] = (s16)floorf((right[i] * cr + down[i] * sr) * 4096.0f + 0.5f);
		out->m[i][1] = (s16)floorf((down[i] * cr - right[i] * sr) * 4096.0f + 0.5f);
		out->m[i][2] = (s16)floorf(ahead[i] * 4096.0f + 0.5f);
	}
	return true;
}

internal void SpecialNights_StageCamera(struct GameTracker *gGT, const struct SpecialNightsCamera *c)
{
	const float turn = 4096.0f / (2.0f * 3.14159265f);
	struct PushBuffer *pb = &gGT->pushBuffer[0];
	u32 *ot = pb->ptrOT;
	s_snStage.camera = *c;
	PushBuffer_Init(pb, 0, 1);
	pb->ptrOT = ot;
	NativeDisplay_WidenViewport(&pb->rect.x, &pb->rect.w, 512);
	pb->pos.x = (s16)floorf(c->pos[0] + 0.5f);
	pb->pos.y = (s16)floorf(c->pos[1] + 0.5f);
	pb->pos.z = (s16)floorf(c->pos[2] + 0.5f);
	pb->rot.x = (s16)(0x800 + (s32)floorf(c->pitch * turn + 0.5f));
	pb->rot.y = (s16)((s32)floorf(c->yaw * turn + 0.5f) & 0xfff);
	pb->rot.z = (s16)floorf(c->roll * turn + 0.5f);
	pb->distanceToScreen_CURR = (s32)c->lens;
	pb->distanceToScreen_PREV = (s32)c->lens;
}

// a and b: a frame of a tape and the one after it; f: how far between them.
internal b32 SpecialNights_StageSet(struct GameTracker *gGT, const struct SpecialNightsWorld *a, const struct SpecialNightsWorld *b, float f,
                                    const struct SpecialNightsCamera *camera)
{
	// The game counts on the first driver being there.
	if (s_snStage.set || (gGT->level1 == NULL) || !a->kart[0].there || (a->kart[0].thing == 0) || (a->kart[0].thing > SN_WORLD_THINGS) ||
	    (a->thing[a->kart[0].thing - 1].kind == SN_MODEL_NONE) || !SpecialNights_KeepSeen(gGT, &s_snStage.lists))
	{
		return false;
	}
	s_snStage.set = true;
	s_snStage.race = *gGT;
	s_snStage.menu = sdata->ptrActiveMenu;
	sdata->ptrActiveMenu = NULL;
	for (s32 i = 0; i < 4; i++)
	{
		s_snStage.finalLap[i] = sdata->finalLapTextTimer[i];
		sdata->finalLapTextTimer[i] = 0;
	}

	// One player's screen, nothing on it, everything of the level in sight.
	gGT->numPlyrCurrGame = 1;
	gGT->numBotsNextGame = 0;
	gGT->numWinners = 0;
	gGT->gameMode1 &= ~(END_OF_RACE | START_OF_RACE | PAUSE_ALL);
	gGT->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK & (u8)~HUD_FLAG_CUP_STANDINGS;
	gGT->renderFlags &= ~(RENDER_FLAG_CONFETTI | RENDER_FLAG_SPLIT_SCREEN_LINES | RENDER_FLAG_BEAKER_RAIN);
	gGT->renderFlags |= RENDER_FLAG_RENDER_BUCKET | RENDER_FLAG_PARTICLES | RENDER_FLAG_EFFECT_BUCKETS | RENDER_FLAG_TIRES | RENDER_FLAG_SHADOWS |
	                    RENDER_FLAG_HEAT_EFFECT | RENDER_FLAG_DRAW_LEVEL;
	gGT->timer = a->timer;
	gGT->elapsedEventTime = a->clock;
	gGT->cameraDC[0].ptrQuadBlock = NULL;
	SpecialNights_SeeAll(gGT, &s_snStage.lists);
	s_snStage.nothing[0] = NULL;
	gGT->cameraDC[0].visInstSrc = s_snStage.nothing;
	SpecialNights_StageCamera(gGT, camera);
	for (s32 i = 0; i < NUM_BUCKETS; i++)
	{
		gGT->threadBuckets[i].thread = NULL;
	}

	memset(s_snStage.family, 0, sizeof(s_snStage.family));
	struct Item *list = NULL;
	for (s32 pass = 0; pass < 2; pass++)
	{
		// What belongs to the level is drawn first, as in the race.
		for (s32 i = SN_WORLD_THINGS - 1; i >= 0; i--)
		{
			if ((a->thing[i].def != 0) == (pass != 0))
			{
				if (SpecialNights_StageOneThing(gGT, i, &a->thing[i], &b->thing[i], f))
				{
					struct Item *item = (struct Item *)&s_snStage.thing[i];
					item->next = list;
					item->prev = NULL;
					list = item;
				}
			}
		}
	}
	gGT->JitPools.instance.taken.first = list;

	for (s32 i = SN_WORLD_KARTS - 1; i >= 0; i--)
	{
		SpecialNights_StageKart(gGT, i, &a->kart[i], &b->kart[i], f);
	}

	gGT->particleList_ordinary = NULL;
	gGT->particleList_heatWarp = NULL;
	gGT->numParticles = 0;
	for (s32 i = 0; i < SN_WORLD_PARTICLES; i++)
	{
		SpecialNights_StageParticle(gGT, i, &a->particle[i], &b->particle[i], f);
	}

	if (SlopCup_Active())
	{
		SlopCup_StageScenery(SpecialNights_Mix((float)a->door, (float)b->door, f) / 4096.0f,
		                     SpecialNights_Mix((float)a->weather, (float)b->weather, f) / 4096.0f, (float)gGT->elapsedTimeMS);
	}
	return true;
}

// What drawing a frame moves on, whoever is on stage.
internal void SpecialNights_StageKeepDrawing(struct GameTracker *race, const struct GameTracker *now)
{
	static const struct
	{
		u32 from, size;
	} s_kept[] = {
	    {offsetof(struct GameTracker, swapchainIndex), offsetof(struct GameTracker, level1) - offsetof(struct GameTracker, swapchainIndex)},
	    {offsetof(struct GameTracker, vSync_between_drawSync), sizeof(int)},
	    {offsetof(struct GameTracker, frameTimer_VsyncCallback), sizeof(int)},
	    {offsetof(struct GameTracker, frameTimer_Confetti), sizeof(int)},
	    {offsetof(struct GameTracker, frameTimer_MainFrame_ResetDB), sizeof(int)},
	    {offsetof(struct GameTracker, clockDurationStall), sizeof(int)},
	    {offsetof(struct GameTracker, clockFrameStart), sizeof(int)},
	    {offsetof(struct GameTracker, elapsedTimeMS), sizeof(int)},
	    {offsetof(struct GameTracker, bool_DrawOTag_InProgress), sizeof(char)},
	};
	for (s32 i = 0; i < (s32)len(s_kept); i++)
	{
		memcpy((u8 *)race + s_kept[i].from, (const u8 *)now + s_kept[i].from, s_kept[i].size);
	}
	// The flag may have come or gone. If it went and this put it back, it would come down again, for good.
	race->renderFlags = (race->renderFlags & ~RENDER_FLAG_CHECKERED_FLAG) | (now->renderFlags & RENDER_FLAG_CHECKERED_FLAG);
}

internal void SpecialNights_StageClear(struct GameTracker *gGT)
{
	if (!s_snStage.set)
	{
		return;
	}
	s_snStage.set = false;
	SpecialNights_StageKeepDrawing(&s_snStage.race, gGT);
	*gGT = s_snStage.race;
	SpecialNights_PutSeenBack(gGT, &s_snStage.lists, false);
	sdata->ptrActiveMenu = s_snStage.menu;
	for (s32 i = 0; i < 4; i++)
	{
		sdata->finalLapTextTimer[i] = s_snStage.finalLap[i];
	}
	if (SlopCup_Active())
	{
		SlopCup_StageScenery(-1.0f, -1.0f, 0.0f);
	}
}

#endif
