#include <common.h>

#include "SlopCup.h"

#include <stdlib.h>
#include <platform/native_perf.h>

// Slop Cup: Special Nights' own tracks. A track is built by code the first time
// it is raced and kept in ordinary memory. To race it the game loads a stock
// track for its models, sounds and icons, and the ground is swapped under it.

#if defined(CTR_NATIVE)

#define SLOP_ARENA_BYTES (12u * 1024u * 1024u)

global_variable struct
{
	u8 *arena;
	u32 used;
	s32 requested; // the level ID of the track the next race is on, 0 for none of ours
	b32 active;    // the loaded level is our track
	s32 course;    // which one is built, or being built
	b32 built;
	b32 failed[SLOP_COURSES];
} s_slopCup;

internal const struct SlopCourse *Slop_CourseNumber(s32 number);

const struct SlopCourse *SlopCup_Course(void)
{
	return Slop_CourseNumber(s_slopCup.course);
}

// The level ID of the track that is built.
s32 SlopCup_BuiltLevel(void)
{
	return SLOP_LEVEL_ID + s_slopCup.course;
}

b32 SlopCup_IsLevel(s32 levelID)
{
	return (levelID >= SLOP_LEVEL_ID) && (levelID < SLOP_LEVEL_ID + SLOP_COURSES);
}

const struct SlopCourse *SlopCup_CourseOf(s32 levelID)
{
	return SlopCup_IsLevel(levelID) ? Slop_CourseNumber(levelID - SLOP_LEVEL_ID) : NULL;
}

void *SlopCup_Alloc(u32 bytes)
{
	bytes = (bytes + 15u) & ~15u;
	if ((s_slopCup.arena == NULL) || (s_slopCup.used + bytes > SLOP_ARENA_BYTES))
	{
		Platform_LogError("[Slop Cup] Out of room for the track\n");
		exit(1);
	}
	void *p = s_slopCup.arena + s_slopCup.used;
	s_slopCup.used += bytes;
	return p;
}

b32 SlopCup_OwnsSpan(u32 ptr, u32 size)
{
	const u32 start = (u32)s_slopCup.arena;
	return (start != 0) && (ptr >= start) && (size <= SLOP_ARENA_BYTES) && (ptr - start <= SLOP_ARENA_BYTES - size);
}

// What a step of a facet's lift is worth to the sorting of triangles.
s32 SlopCup_ModelLift(const struct ModelHeader *mh, const struct Instance *inst)
{
	if (!SlopCup_OwnsSpan((u32)mh, sizeof(*mh)))
	{
		return 0;
	}
	// Models are drawn four times as large as the world, and a depth of 1 is 4096 in MAC0.
	return (s32)((s64)mh->unk1 * 4 * inst->scale.x);
}

void SlopCup_Request(s32 levelID)
{
	s_slopCup.requested = SlopCup_IsLevel(levelID) ? levelID : 0;
}

s32 SlopCup_Requested(void)
{
	return s_slopCup.requested;
}

b32 SlopCup_Active(void)
{
	return s_slopCup.active;
}

internal b32 Slop_IsPlainRace(const struct GameTracker *gGT);

// One track is built at a time; another one takes its place.
internal b32 SlopCup_Build(s32 levelID)
{
	const s32 course = levelID - SLOP_LEVEL_ID;
	if (!SlopCup_IsLevel(levelID) || s_slopCup.failed[course])
	{
		return false;
	}
	if (s_slopCup.built && (s_slopCup.course == course))
	{
		return true;
	}
	const f64 start = NativePerf_NowMs();
	if (s_slopCup.arena == NULL)
	{
		s_slopCup.arena = calloc(1, SLOP_ARENA_BYTES);
	}
	else
	{
		memset(s_slopCup.arena, 0, s_slopCup.used);
	}
	if (s_slopCup.arena == NULL)
	{
		return false;
	}
	s_slopCup.used = 0;
	s_slopCup.course = course;
	s_slopCup.built = false;
	s_slopCup.failed[course] = true; // until it is done
	SlopCup_ForgetTextures();
	if (!SlopCup_PaintTextures())
	{
		return false;
	}
	const f64 painted = NativePerf_NowMs();
	if (!SlopCup_BuildMesh())
	{
		return false;
	}
	SlopCup_BuildRays(false);
	const f64 shaped = NativePerf_NowMs();
	SlopCup_BakeLight();
	const f64 lit = NativePerf_NowMs();
	if (!SlopCup_BuildLevelData())
	{
		return false;
	}
	Slop_BuildCast();
	SlopCup_BakeMirror();
	const f64 done = NativePerf_NowMs();
	const struct SlopTrack *t = SlopCup_Track();
	Platform_LogWarn("[Slop Cup] %s built in %.0f ms (textures %.0f, shape %.0f, light %.0f, rest %.0f): %d pieces, %d corners, lap %.0f, %u KB\n",
	                 SlopCup_Course()->name, done - start, painted - start, shaped - painted, lit - shaped, done - lit, t->blockCount, t->vertCount,
	                 (f64)t->mainLength, s_slopCup.used / 1024u);
	s_slopCup.failed[course] = false;
	s_slopCup.built = true;
	return true;
}

// Called once a level's files are in memory and its models are known.
void SlopCup_LevelLoaded(struct GameTracker *gGT)
{
	s_slopCup.active = false;
	if ((s_slopCup.requested == 0) || (gGT->level1 == NULL) || (gGT->levelID != SLOP_DONOR_LEVEL) || ((gGT->gameMode1 & (MAIN_MENU | GAME_CUTSCENE)) != 0) ||
	    !Slop_IsPlainRace(gGT))
	{
		return;
	}
	NativeBeat_Open();
	const b32 built = SlopCup_Build(s_slopCup.requested);
	NativeBeat_Close();
	if (!built)
	{
		Platform_LogError("[Slop Cup] The track could not be built; racing on the stock track instead\n");
		return;
	}
	SlopCup_WriteLevel(gGT->level1);
	gGT->visMem1 = gGT->level1->visMem;
	s_slopCup.active = true;
}

// The checkpoint a kart is put back at; the stock tracks keep theirs.
u32 SlopCup_RespawnNodeFor(u32 checkpoint)
{
	return SlopCup_Active() ? (u32)SlopCup_RespawnNode((s32)checkpoint) : checkpoint;
}

#endif
