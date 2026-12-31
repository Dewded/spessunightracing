#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_jobs.h>

// Slop Cup: the stage the characters of a track are on. Who they are and what they
// do comes from the track, see SlopCupCast.c for the first one's.

#if defined(CTR_NATIVE)

// Sounds every race has loaded.
#define SLOP_SOUND_BONK 0x3c // a crate
#define SLOP_SOUND_SNAP 0x3e // a crate landing
#define SLOP_SOUND_SLAM 0x3f // something heavier

global_variable struct SlopActor s_slopActor[SLOP_MAX_ACTORS];

global_variable struct
{
	struct Model *model[SLOP_MAX_ROLES];
	s32 actors;
	float clock;     // milliseconds since the race loaded
	float doorOpen;  // milliseconds the back door stays open
	u32 luck;        // counts who slips through
	float door;      // how far up it is
	float shownDoor; // the same, but for replays
	float weather;   // the race's own, while a replay has another
	b32 quiet;       // nobody gets hurt and nothing is heard (see SlopCupShow.c)
} s_slopStage;

internal void Slop_SitterJob(void *context, s32 index)
{
	// Each twice: the second time for seeing it from afar.
	const struct SlopSitter *who = &SlopCup_Course()->sitter[index / 2];
	Slop_DraftModel(&((struct SlopDraft *)context)[(index / 2) * SLOP_VIEWS + (index & 1)], who->shape, who->frames, who->stands, (index & 1) != 0);
}

// And from further away, made from those.
internal void Slop_SimpleJob(void *context, s32 index)
{
	struct SlopDraft *draft = &((struct SlopDraft *)context)[(index / 2) * SLOP_VIEWS];
	Slop_SimpleDraft(&draft[2 + (index & 1)], &draft[1], ((index & 1) != 0) ? 140 : 320);
}

internal void Slop_BuildCast(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	struct SlopDraft draft[SLOP_MAX_ROLES * SLOP_VIEWS];
	memset(draft, 0, sizeof(draft));
	memset(s_slopStage.model, 0, sizeof(s_slopStage.model));
	Platform_RunJobs(Slop_SitterJob, draft, course->sitters * 2);
	Platform_RunJobs(Slop_SimpleJob, draft, course->sitters * 2);
	for (s32 i = 0; i < course->sitters; i++)
	{
		s_slopStage.model[course->sitter[i].role] = Slop_WriteModel(course->sitter[i].name, &draft[i * SLOP_VIEWS], course->sitter[i].light);
	}
	for (s32 i = 0; i < course->sitters; i++)
	{
		// Who looks like somebody else has no shape of its own.
		const s32 role = course->sitter[i].role;
		if ((course->sitter[i].shape == NULL) && (course->sitter[i].frames < SLOP_MAX_ROLES))
		{
			s_slopStage.model[role] = s_slopStage.model[course->sitter[i].frames];
		}
	}
}

// ------------------------------------------------------------------ helpers

// Puts it at its place, looking along yaw, with a nod and a lean (in radians).
internal void Slop_SetStage(struct SlopActor *a, float pitch, float roll)
{
	struct Instance *inst = a->inst;
	const struct SlopPose p = Slop_Joint(Slop_Ground(), 0.0f, 0.0f, 0.0f, a->yaw * 57.29578f, pitch * 57.29578f, roll * 57.29578f);
	const struct SlopV3 axis[3] = {p.x, p.y, p.z};
	for (s32 i = 0; i < 3; i++)
	{
		inst->matrix.m[0][i] = (s16)(axis[i].x * 4096.0f);
		inst->matrix.m[1][i] = (s16)(axis[i].y * 4096.0f);
		inst->matrix.m[2][i] = (s16)(axis[i].z * 4096.0f);
	}
	inst->matrix.t[0] = (s32)floorf(a->pos.x + 0.5f);
	inst->matrix.t[1] = (s32)floorf(a->pos.y + 0.5f);
	inst->matrix.t[2] = (s32)floorf(a->pos.z + 0.5f);
	inst->scale.x = inst->scale.y = inst->scale.z = Slop_ToS16(a->size * 4096.0f);
}

internal b32 Slop_DriverAt(s32 i, struct SlopV3 *pos)
{
	const struct Driver *d = GAME_TRACKER->drivers[i];
	if ((d == NULL) || (d->instSelf == NULL) || (d->instSelf->thread == NULL))
	{
		return false;
	}
	*pos = Slop_V3((float)d->posCurr.x / 256.0f, (float)d->posCurr.y / 256.0f, (float)d->posCurr.z / 256.0f);
	return true;
}

#define SLOP_KART_WIDE   52.0f // half of it, a little less than what is seen: grazing is fine
#define SLOP_KART_LONG   72.0f
#define SLOP_GRASS_REACH 190.0f // from a kart's middle: grass that near gives way

// Whether a kart touches something round: its outline, whichever way it is turned, not a ring around its middle.
internal b32 Slop_KartTouches(s32 i, struct SlopV3 middle, float radius, float below, float above)
{
	struct SlopV3 p;
	if (!Slop_DriverAt(i, &p) || (p.y - middle.y < -below) || (p.y - middle.y > above))
	{
		return false;
	}
	const MATRIX *m = &GAME_TRACKER->drivers[i]->instSelf->matrix;
	const struct SlopV3 ahead = Slop_Unit(Slop_V3((float)m->m[0][2], 0.0f, (float)m->m[2][2]));
	const struct SlopV3 d = Slop_Sub(middle, p);
	const float along = SLOP_MAX(fabsf(d.x * ahead.x + d.z * ahead.z) - SLOP_KART_LONG, 0.0f);
	const float across = SLOP_MAX(fabsf(d.x * ahead.z - d.z * ahead.x) - SLOP_KART_WIDE, 0.0f);
	return along * along + across * across < radius * radius;
}

#define SLOP_UNHURT (-1)

// Hurts a driver once for each time they touch something; now has those that do. True
// when it was the first contact.
internal b32 Slop_Slip(u32 *now, s32 driver, b32 touching, s32 damage)
{
	if (s_slopStage.quiet)
	{
		return false;
	}
	const u32 bit = 1u << driver;
	const b32 fresh = touching && ((*now & bit) == 0);
	*now = touching ? (*now | bit) : (*now & ~bit);
	if (fresh)
	{
		struct Driver *d = GAME_TRACKER->drivers[driver];
		// The computer's karts don't look out, so every other time they are lucky.
		const b32 lucky = ((d->actionsFlagSet & ACTION_BOT) != 0) && (damage == 1) && ((++s_slopStage.luck & 1) != 0);
		if (!lucky && (damage >= 0))
		{
			RB_Hazard_HurtDriver(d, damage, 0, 0);
		}
	}
	return fresh;
}

internal b32 Slop_Bump(struct SlopActor *a, s32 driver, b32 touching, s32 damage)
{
	return Slop_Slip(&a->hitNow, driver, touching, damage);
}

// Puts something on a driver's head: it comes flying from there, or up out of the kart.
// From here on it is a TNT in all but its looks.
internal b32 Slop_PutOnHead(struct Driver *d, s32 role, const struct SlopV3 *from)
{
	if (s_slopStage.quiet || (d->instTntRecv != NULL) || (s_slopStage.model[role] == NULL))
	{
		return false;
	}
	// Shields and masks keep it off.
	if (RB_Hazard_HurtDriver(d, 0, 0, 2) == 0)
	{
		return false;
	}
	struct Instance *inst = INSTANCE_BirthWithThread(STATIC_CRATE_TNT, "slop head", SMALL, MINE, RB_TNT_ThTick_ThrowOnHead, sizeof(struct MineWeapon), 0);
	if (inst == NULL)
	{
		return false;
	}
	struct MineWeapon *mw = inst->thread->object;
	memset(mw, 0, sizeof(*mw));
	inst->model = s_slopStage.model[role];
	inst->model->id = STATIC_CRATE_TNT; // blows up like one, too
	inst->matrix = d->instSelf->matrix;
	inst->thread->funcThDestroy = PROC_DestroyInstance;
	inst->thread->funcThCollide = (void *)RB_Hazard_ThCollide_Generic;
	inst->compressedNormalAndDriverIndex = 0;
	inst->flags |= PIXEL_LOD;
	mw->instParent = d->instSelf;
	mw->driverTarget = d;
	mw->parentSafetyFrames = 10;
	mw->velocity.y = 0x30;
	mw->stopFallAtY = 0x3fff;
	if (from != NULL)
	{
		// As the kart sees it.
		const MATRIX *m = &d->instSelf->matrix;
		const struct SlopV3 off = Slop_Sub(*from, Slop_V3((float)m->t[0], (float)m->t[1], (float)m->t[2]));
		float local[3];
		for (s32 i = 0; i < 3; i++)
		{
			local[i] = ((float)m->m[0][i] * off.x + (float)m->m[1][i] * off.y + (float)m->m[2][i] * off.z) / 4096.0f;
		}
		mw->deltaPos.x = Slop_ToS16(local[0]);
		mw->deltaPos.y = Slop_ToS16(local[1]);
		mw->deltaPos.z = Slop_ToS16(local[2]);
		mw->velocity.y = 0x18;
	}
	d->instTntRecv = inst;
	d->damageColorTimer = 0x1e;
	return true;
}

// What came from somewhere else gets to the middle of the head. Returns it if that is what
// this driver wears.
internal struct MineWeapon *Slop_SettleOnHead(s32 driver, s32 role, float ms)
{
	const struct Driver *d = GAME_TRACKER->drivers[driver];
	struct Instance *inst = (d != NULL) ? d->instTntRecv : NULL;
	if ((inst == NULL) || (inst->model != s_slopStage.model[role]) || (inst->thread == NULL))
	{
		return NULL;
	}
	struct MineWeapon *mw = inst->thread->object;
	const float stays = (inst->thread->funcThTick == RB_TNT_ThTick_ThrowOnHead) ? powf(0.80f, ms / 32.0f) : 0.0f;
	mw->deltaPos.x = Slop_ToS16((float)mw->deltaPos.x * stays);
	mw->deltaPos.z = Slop_ToS16((float)mw->deltaPos.z * stays);
	return mw;
}

internal void Slop_Sound(s32 sound, struct Instance *inst)
{
	if (!s_slopStage.quiet)
	{
		PlaySound3D((u32)sound, inst);
	}
}

internal float Slop_Ease(float f)
{
	f = Slop_Clamp(f, 0.0f, 1.0f);
	return f * f * (3.0f - 2.0f * f);
}

internal struct SlopV3 Slop_OnRoad(float node, float side)
{
	return SlopCup_Drape(node, side, 0.0f, 0.0f, 0.0f);
}

// ------------------------------------------------------------------ the show

// Only drawn where its piece of road is in sight.
internal void Slop_ShowActor(const struct SlopActor *a)
{
	struct GameTracker *gGT = GAME_TRACKER;
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const u32 *bits = (const u32 *)gGT->cameraDC[i].visLeafSrc;
		b32 seen = !a->away;
		if (seen && !a->landmark && (a->leaf >= 0) && (bits != NULL))
		{
			const s32 node = s_slopLevel.leafNode[a->leaf];
			seen = ((bits[node >> 5] << (node & 31)) & 0x80000000u) != 0;
		}
		INST_GETIDPP(a->inst)[i].pushBuffer = seen ? &gGT->pushBuffer[i] : NULL;
	}
}

// Tall grass sways, and gives way to karts.
internal void Slop_PlayGrass(float ms)
{
	struct SlopTrack *t = SlopCup_Track();
	const float quick = Slop_Clamp(ms * 0.016f, 0.0f, 1.0f), slow = Slop_Clamp(ms * 0.0035f, 0.0f, 1.0f);
	struct SlopV3 kart[8], ahead[8];
	s32 karts = 0;
	for (s32 i = 0; i < 8; i++)
	{
		if (Slop_DriverAt(i, &kart[karts]))
		{
			const MATRIX *m = &GAME_TRACKER->drivers[i]->instSelf->matrix;
			ahead[karts++] = Slop_Unit(Slop_V3((float)m->m[0][2], 0.0f, (float)m->m[2][2]));
		}
	}
	for (s32 i = 0; i < t->tuftCount; i++)
	{
		struct SlopTuft *tuft = &t->tuft[i];
		const float wind = s_slopStage.clock * 0.0017f + tuft->foot.x * 0.0031f + tuft->foot.z * 0.0023f;
		float want[2] = {9.0f * sinf(wind), 6.0f * cosf(wind * 0.83f)};
		b32 pushed = false;
		for (s32 k = 0; k < karts; k++)
		{
			const float dx = tuft->foot.x - kart[k].x, dz = tuft->foot.z - kart[k].z, d = hypotf(dx, dz);
			if ((d < SLOP_GRASS_REACH) && (fabsf(tuft->foot.y - kart[k].y) < 150.0f))
			{
				const float push = tuft->height * 0.95f * Slop_Clamp(1.6f * (1.0f - d / SLOP_GRASS_REACH), 0.0f, 1.0f);
				want[0] += push * (dx / SLOP_MAX(d, 1.0f) * 0.6f + ahead[k].x * 0.7f);
				want[1] += push * (dz / SLOP_MAX(d, 1.0f) * 0.6f + ahead[k].z * 0.7f);
				pushed = true;
			}
		}
		for (s32 c = 0; c < 2; c++)
		{
			tuft->bend[c] += (want[c] - tuft->bend[c]) * (pushed ? quick : slow);
		}
		SlopCup_BendTuft(tuft);
	}
}

internal void Slop_Stir(float ms)
{
	SlopCup_StirLiquids(ms);
	if (SlopCup_Course()->stir != NULL)
	{
		SlopCup_Course()->stir(ms);
	}
}

internal void Slop_StageTick(struct Thread *t)
{
	const struct SlopCourse *course = SlopCup_Course();
	const float ms = Slop_Clamp((float)GAME_TRACKER->elapsedTimeMS, 0.0f, 100.0f);
	(void)t;
	s_slopStage.clock += ms;
	for (s32 i = 0; i < s_slopStage.actors; i++)
	{
		if (s_slopActor[i].inst != NULL)
		{
			course->play(&s_slopActor[i], ms);
			Slop_ShowActor(&s_slopActor[i]);
		}
	}
	Slop_PlayGrass(ms);
	if (!s_slopStage.quiet)
	{
		Slop_DriveWeather(ms);
	}
	course->tick(ms);
	Slop_Stir(ms);
	s_slopStage.weather = SlopCup_WeatherAt();
}

// For replays: the cast's models by number, how far the back door is open, and the
// door and the grass as a replay has them (open < 0: as in the race again).
s32 SlopCup_CastModelNumber(const struct Model *model)
{
	for (s32 i = 0; i < SLOP_MAX_ROLES; i++)
	{
		if ((model != NULL) && (s_slopStage.model[i] == model))
		{
			return i;
		}
	}
	return -1;
}

struct Model *SlopCup_CastModel(s32 number)
{
	return ((number >= 0) && (number < SLOP_MAX_ROLES)) ? s_slopStage.model[number] : NULL;
}

// Would one of the big ones stand in the picture, between a camera at `eye` and `seen`?
b32 SlopCup_CastBlocks(const float *eye, const float *seen)
{
	const struct SlopV3 a = Slop_V3(eye[0], eye[1], eye[2]);
	const struct SlopV3 way = Slop_Sub(Slop_V3(seen[0], seen[1], seen[2]), a);
	const float size = Slop_Dot(way, way);
	for (s32 i = 0; i < s_slopStage.actors; i++)
	{
		const struct SlopActor *who = &s_slopActor[i];
		const float wide = SlopCup_Course()->stature(who);
		if ((who->inst == NULL) || (wide == 0.0f) || (size < 1.0f))
		{
			continue;
		}
		// Whoever is right behind what is looked at may be seen with it.
		const struct SlopV3 to = Slop_Sub(Slop_Add(who->pos, Slop_V3(0.0f, wide * 0.4f, 0.0f)), a);
		const struct SlopV3 off = Slop_Sub(to, Slop_Mul(way, Slop_Clamp(Slop_Dot(to, way) / size, 0.0f, 0.7f)));
		if (Slop_Dot(off, off) < wide * wide)
		{
			return true;
		}
	}
	return false;
}

float SlopCup_ShutterAt(void)
{
	return s_slopStage.door;
}

void SlopCup_StageScenery(float open, float weather, float ms)
{
	const float want = (open < 0.0f) ? s_slopStage.door : open;
	if (want != s_slopStage.shownDoor)
	{
		s_slopStage.shownDoor = want;
		SlopCup_MoveShutter(want);
	}
	SlopCup_ReplayWeather((weather < 0.0f) ? s_slopStage.weather : weather, ms);
	if (ms > 0.0f)
	{
		Slop_PlayGrass(Slop_Clamp(ms, 0.0f, 100.0f));
		Slop_Stir(Slop_Clamp(ms, 0.0f, 100.0f));
	}
}

// Everyone to their marks. tick: what their thread does each frame.
internal struct Thread *Slop_SetTheStage(void (*tick)(struct Thread *t))
{
	const struct SlopCourse *course = SlopCup_Course();
	struct Thread *t = PROC_BirthWithObject(SIZE_RELATIVE_POOL_BUCKET(4, NONE, SMALL, STATIC), tick, "slopcup", 0);
	s_slopStage.clock = 0.0f;
	s_slopStage.doorOpen = 0.0f;
	s_slopStage.door = 0.0f;
	s_slopStage.shownDoor = 0.0f;
	s_slopStage.luck = 0;
	SlopCup_MoveShutter(0.0f);
	SlopCup_SetWeather(0.0f);
	SlopCup_StillLiquids();
	for (s32 i = 0; i < SLOP_MAX_ROLES; i++)
	{
		Slop_SetModelReach(s_slopStage.model[i], GAME_TRACKER->numPlyrCurrGame);
	}
	s_slopStage.actors = SLOP_MIN(course->actors, SLOP_MAX_ACTORS);
	memcpy(s_slopActor, course->cast, sizeof(*s_slopActor) * (size_t)s_slopStage.actors);
	for (s32 i = 0; i < s_slopStage.actors; i++)
	{
		struct SlopActor *a = &s_slopActor[i];
		const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
		a->state = 0;
		a->aloft = false;
		a->away = false;
		a->clock = 0.0f;
		a->hitNow = 0;
		a->size = 1.0f;
		a->inst = ((t != NULL) && (s_slopStage.model[a->role] != NULL)) ? INSTANCE_Birth3D(s_slopStage.model[a->role], "slopcup", t) : NULL;
		a->leaf = Slop_LeafUnder(0, (s32)SlopCup_NodeToRow(a->node), home.pos);
		a->yaw = atan2f(-home.forward.x, -home.forward.z) + a->turn;
		a->pos = Slop_OnRoad(a->node, Slop_Clamp(a->side, -1.0f, 1.0f));
		if (a->inst != NULL)
		{
			// Sorted a little nearer than it is, so that the ground before its feet stays under them.
			a->inst->depthBiasNormal = 0xfd;
			course->dress(a);
			Slop_SetStage(a, 0.0f, 0.0f);
			Slop_ShowActor(a);
		}
	}
	// Threads own one thing at most; this one looks after many.
	if (t != NULL)
	{
		t->inst = NULL;
	}
	return t;
}

// Once the race's karts are about to be placed.
void SlopCup_RaceStart(void)
{
	if (SlopCup_Active())
	{
		s_slopStage.quiet = false;
		Slop_SetTheStage(Slop_StageTick);
	}
}

#endif
