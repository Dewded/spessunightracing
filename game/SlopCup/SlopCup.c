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
	b32 requested; // the next race is on our track
	b32 active;    // the loaded level is our track
	b32 built, failed;
	b32 colorsTraced;
} s_slopCup;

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

void SlopCup_Request(b32 wanted)
{
	s_slopCup.requested = wanted;
}

b32 SlopCup_Requested(void)
{
	return s_slopCup.requested;
}

b32 SlopCup_Active(void)
{
	return s_slopCup.active;
}

internal b32 Slop_IsPlainRace(const struct GameTracker *gGT);

internal b32 SlopCup_Build(void)
{
	if (s_slopCup.built || s_slopCup.failed)
	{
		return s_slopCup.built;
	}
	const f64 start = NativePerf_NowMs();
	s_slopCup.failed = true;
	s_slopCup.arena = calloc(1, SLOP_ARENA_BYTES);
	if (s_slopCup.arena == NULL)
	{
		return false;
	}
	if (!SlopCup_PaintTextures())
	{
		return false;
	}
	const f64 painted = NativePerf_NowMs();
	if (!SlopCup_BuildMesh())
	{
		return false;
	}
	SlopCup_BuildRays();
	const f64 shaped = NativePerf_NowMs();
	SlopCup_BakeLight();
	const f64 lit = NativePerf_NowMs();
	if (!SlopCup_BuildLevelData())
	{
		return false;
	}
	Slop_BuildCast();
	const f64 done = NativePerf_NowMs();
	const struct SlopTrack *t = SlopCup_Track();
	Platform_LogWarn("[Slop Cup] Track built in %.0f ms (textures %.0f, shape %.0f, light %.0f, rest %.0f): %d pieces, %d corners, lap %.0f, %u KB\n",
	                 done - start, painted - start, shaped - painted, lit - shaped, done - lit, t->blockCount, t->vertCount, (f64)t->mainLength,
	                 s_slopCup.used / 1024u);
	s_slopCup.failed = false;
	s_slopCup.built = true;
	return true;
}

// Called once a level's files are in memory and its models are known.
void SlopCup_LevelLoaded(struct GameTracker *gGT)
{
	s_slopCup.active = false;
	if (!s_slopCup.requested || (gGT->level1 == NULL) || (gGT->levelID != SLOP_DONOR_LEVEL) || ((gGT->gameMode1 & (MAIN_MENU | GAME_CUTSCENE)) != 0) ||
	    !Slop_IsPlainRace(gGT))
	{
		return;
	}
	if (!SlopCup_Build())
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
