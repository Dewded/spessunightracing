#include <platform/native_keep.h>

#include <common.h>
#include <platform/native_guest.h>
#include <platform/native_log.h>

#include <stdlib.h>
#include <string.h>

#define NATIVE_KEEP_PARTS 24
#define NATIVE_KEEP_PIECE 1024 // bytes that are looked at together

struct NativeKeepPart
{
	u8 *live;
	u8 *kept;
	u32 size;
};

global_variable struct
{
	struct NativeKeepPart part[NATIVE_KEEP_PARTS];
	s32 parts;
	b32 failed;
	b32 taken;
	u32 changed;
	GTERegisters gte;
	s32 gteShift;
	s64 gteSum[2];
	u32 random;
} s_nativeKeep;

internal b32 NativeKeep_Prepare(void)
{
	// What a checkpoint holds, without the pointer map and the platform's own state.
	local_persist const u32 s_kinds[] = {
	    NATIVE_CHECKPOINT_REGION_RDATA, NATIVE_CHECKPOINT_REGION_DATA, NATIVE_CHECKPOINT_REGION_SDATA, NATIVE_CHECKPOINT_REGION_D230,
	    NATIVE_CHECKPOINT_REGION_V230,  NATIVE_CHECKPOINT_REGION_D231, NATIVE_CHECKPOINT_REGION_D232,  NATIVE_CHECKPOINT_REGION_D233,
	    NATIVE_CHECKPOINT_REGION_GAR3,  NATIVE_CHECKPOINT_REGION_CRD3, NATIVE_CHECKPOINT_REGION_MPAK,  NATIVE_CHECKPOINT_REGION_SCRP,
	};
	CTR_STATIC_ASSERT(len(s_kinds) < NATIVE_KEEP_PARTS);

	if ((s_nativeKeep.parts != 0) || s_nativeKeep.failed)
	{
		return !s_nativeKeep.failed;
	}
	u32 bytes = 0;
	for (s32 i = 0; i <= (s32)len(s_kinds); i++)
	{
		struct NativeKeepPart *part = &s_nativeKeep.part[i];
		if (i < (s32)len(s_kinds))
		{
			part->live = (u8 *)NativeCheckpoint_GetRegionPtr(s_kinds[i]);
			part->size = (u32)NativeCheckpoint_GetRegionSize(s_kinds[i]);
		}
		else
		{
			part->live = (u8 *)NativeGuest_Memory(&part->size);
		}
		bytes += (part->size + 15) & ~15u;
	}
	u8 *room = (u8 *)malloc(bytes);
	if (room == NULL)
	{
		Platform_LogWarn("[Keep] No room for %u bytes\n", bytes);
		s_nativeKeep.failed = true;
		return false;
	}
	s_nativeKeep.parts = (s32)len(s_kinds) + 1;
	for (s32 i = 0; i < s_nativeKeep.parts; i++)
	{
		s_nativeKeep.part[i].kept = room;
		room += (s_nativeKeep.part[i].size + 15) & ~15u;
	}
	return true;
}

b32 NativeKeep_Take(void)
{
	if (s_nativeKeep.taken || !NativeKeep_Prepare())
	{
		return false;
	}
	for (s32 i = 0; i < s_nativeKeep.parts; i++)
	{
		const struct NativeKeepPart *part = &s_nativeKeep.part[i];
		memcpy(part->kept, part->live, part->size);
	}
	s_nativeKeep.gte = gteRegs;
	s_nativeKeep.gteShift = m_sf;
	s_nativeKeep.gteSum[0] = m_mac0;
	s_nativeKeep.gteSum[1] = m_mac3;
	s_nativeKeep.random = psxRandSeed;
	s_nativeKeep.taken = true;
	return true;
}

void NativeKeep_PutBack(void)
{
	if (!s_nativeKeep.taken)
	{
		return;
	}
	s_nativeKeep.taken = false;
	s_nativeKeep.changed = 0;
	for (s32 i = 0; i < s_nativeKeep.parts; i++)
	{
		const struct NativeKeepPart *part = &s_nativeKeep.part[i];
		// Little of it has changed, and reading is cheaper than writing.
		for (u32 at = 0; at < part->size; at += NATIVE_KEEP_PIECE)
		{
			const u32 bytes = (part->size - at < NATIVE_KEEP_PIECE) ? (part->size - at) : NATIVE_KEEP_PIECE;
			if (memcmp(part->live + at, part->kept + at, bytes) != 0)
			{
				memcpy(part->live + at, part->kept + at, bytes);
				s_nativeKeep.changed += bytes;
			}
		}
	}
	gteRegs = s_nativeKeep.gte;
	m_sf = s_nativeKeep.gteShift;
	m_mac0 = s_nativeKeep.gteSum[0];
	m_mac3 = s_nativeKeep.gteSum[1];
	psxRandSeed = s_nativeKeep.random;
}

u32 NativeKeep_Changed(void)
{
	return s_nativeKeep.changed;
}
