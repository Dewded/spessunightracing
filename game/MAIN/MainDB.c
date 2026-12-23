#include <common.h>

int MainDB_GetClipSize(u32 levelID, int numPlyrCurrGame)
{
	// NOTE(aalhendi): Keep the shared result in v0 so GCC retains the retail return join.
	register s32 clipSize CTR_PSX_REGISTER("$2");

	switch (levelID)
	{
	case ADVENTURE_GARAGE:
		return 24000;
	case MAIN_MENU_LEVEL:
		return 16;
	case SEWER_SPEEDWAY:
		return 6000;
	case MYSTERY_CAVES:
		return 2500;
	case PAPU_PYRAMID:
	case POLAR_PASS:
		clipSize = 2500;
		if (numPlyrCurrGame < 3)
		{
			clipSize = 3000;
		}
		break;
	default:
		clipSize = 3000;
		break;
	}
	CTR_PSX_KEEP_VALUE_RELAXED(clipSize);
	return clipSize;
}

void MainDB_PrimMem(struct PrimMem *primMem, u32 sizeInput)
{
	// NOTE(aalhendi): Retail keeps the requested and aligned size in s0 across allocation.
	register u32 size CTR_PSX_REGISTER("$16") = sizeInput;
	u8 *allocation;
	u8 *end;

	allocation = MEMPACK_AllocMem(size, sdata_static.s_PrimMem);
	primMem->capacityBytes = size;
	// Capacity keeps the request; the usable end is rounded down to a word.
	size = (size >> 2) << 2;
	primMem->allocationStart = allocation;
	primMem->cursor = allocation;
	primMem->start = allocation;
	end = allocation + size;
	primMem->end = end;
	primMem->guardEnd = end - 0x100;
}

void MainDB_OTMem(struct OTMem *otMem, u32 sizeInput)
{
	// NOTE(aalhendi): Retail keeps the requested and aligned size in s0 across allocation.
	register u32 size CTR_PSX_REGISTER("$16") = sizeInput;
	u8 *allocation;
	u8 *end;

	allocation = MEMPACK_AllocMem(size, sdata_static.s_OTMem);
	otMem->capacityBytes = size;
	// Capacity keeps the request; the usable end is rounded down to a word.
	size = (size >> 2) << 2;
	otMem->cursor = (u32 *)allocation;
	otMem->start = (u32 *)allocation;
	end = allocation + size;
	otMem->end = (u32 *)end;
}

#if defined(CTR_NATIVE)
// Special Nights: the lists the track renderer fills every frame. Retail sizes
// them for a 4:3 picture and never checks whether they are full, and the game's
// own state lies right behind them. Widescreen, the free camera and the intro's
// wide lenses see more track than that, so these live in host memory.
global_variable u32 s_nativeClipBuffer[4][MAIN_DB_NATIVE_CLIP_BYTES / sizeof(u32)];
global_variable struct QuadBlock *s_nativeRenderedQuads[4][MAIN_DB_NATIVE_RENDERED_QUADS];
global_variable u32 s_nativeRenderBucket[MAIN_DB_NATIVE_BUCKET_WORDS];

void MainDB_NativeDrawLists(struct GameTracker *gGT)
{
	for (int i = 0; i < 4; i++)
	{
		data.PtrClipBuffer[i] = s_nativeClipBuffer[i];
		data.ptrRenderedQuadblockDestination_forEachPlayer[i] = s_nativeRenderedQuads[i];
		data.ptrRenderedQuadblockDestination_again[i] = s_nativeRenderedQuads[i];
	}
	gGT->ptrRenderBucketInstance = s_nativeRenderBucket;
}

// Whether the list takes another quad and still has room for its NULL.
b32 MainDB_NativeRenderedQuadFits(struct QuadBlock **entry)
{
	const uintptr_t offset = (uintptr_t)entry - (uintptr_t)&s_nativeRenderedQuads[0][0];
	if (offset >= sizeof(s_nativeRenderedQuads))
	{
		return true; // not one of ours
	}
	return (offset / sizeof(*entry)) % MAIN_DB_NATIVE_RENDERED_QUADS < MAIN_DB_NATIVE_RENDERED_QUADS - 1;
}
#endif
