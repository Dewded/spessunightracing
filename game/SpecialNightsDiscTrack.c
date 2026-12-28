#include <common.h>

// Special Nights: a track straight from the disc, next to the level the game has
// loaded (native builds only). The settings screen shows it (see
// SlopCup/SlopCupShow.c): only its ground, walls, water and sky, without the crates,
// animals and machines that a race puts on it.
//
// The level file goes to a guest's memory and its pictures to a guest's part of the
// texture bank (see platform/native_guest.h).

#if defined(CTR_NATIVE)
#include <platform/native_guest.h>
#include <platform/native_renderer.h>

#define SN_DISC_VRAM_WIDTH    1024
#define SN_DISC_VRAM_HEIGHT   512
#define SN_DISC_VRAM_FILE_MAX 0x200000u
#define SN_DISC_MAP_FILE_MAX  0x80000u

enum SpecialNightsDiscList
{
	SN_DISC_LEAVES,
	SN_DISC_FACES,
	SN_DISC_WATER,
	SN_DISC_MOVING,
	SN_DISC_CHAIN,
	SN_DISC_LISTS,
};

global_variable struct
{
	s32 level; // the one that is loaded; 0 is one too, so see ready
	b32 ready;
	int *list[SN_DISC_LISTS]; // what of it can be seen
	u32 listBytes[SN_DISC_LISTS];
} s_snDisc;

b32 SpecialNights_IsDiscTrack(s32 levelID)
{
	return (levelID >= 0) && (levelID <= CITADEL_CITY);
}

internal u32 SpecialNights_DiscFileSize(s32 index)
{
	struct BigHeader *bigfile = sdata->ptrBigfile1;
	if ((bigfile == NULL) || (index < 0) || (index >= bigfile->numEntry))
	{
		return 0;
	}
	return (u32)(BIG_GETENTRY((struct BigHeader *)((char *)bigfile + index * sizeof(struct BigEntry))))->size;
}

// Reads a whole file, and waits for it. The disc comes in sectors: room is needed for
// all of the last one.
internal b32 SpecialNights_ReadDiscFile(s32 index, void *to, u32 room)
{
	u32 size = SpecialNights_DiscFileSize(index);
	const u32 sectors = (size + LOAD_CD_DATA_SECTOR_ROUND_MASK) & (u32)LOAD_CD_DATA_SECTOR_ALIGN_MASK;
	if ((size == 0) || (sectors > room))
	{
		return false;
	}
	// The slot the reader scribbles on is restored after.
	const struct LoadQueueSlot savedSlot = data.currSlot;
	const void *read = LOAD_ReadFile_ex(sdata->ptrBigfile1, LT_GETADDR, index, to, &size, NULL);
	data.currSlot = savedSlot;
	return read == to;
}

internal void *SpecialNights_ReadNewDiscFile(s32 index, u32 most, u32 *size)
{
	*size = SpecialNights_DiscFileSize(index);
	const u32 room = (*size + LOAD_CD_DATA_SECTOR_ROUND_MASK) & (u32)LOAD_CD_DATA_SECTOR_ALIGN_MASK;
	void *file = ((*size > 0) && (*size <= most)) ? calloc(1, room) : NULL;
	if ((file != NULL) && !SpecialNights_ReadDiscFile(index, file, room))
	{
		free(file);
		file = NULL;
	}
	return file;
}

// ---------------------------------------------------------------- pictures

internal b32 SpecialNights_PlaceDiscPicture(const u8 *from, u32 size, u16 *vram)
{
	struct VramHeader header;
	if (size < sizeof(header))
	{
		return false;
	}
	memcpy(&header, from, sizeof(header));
	const s32 x = header.rect.x, y = header.rect.y, w = header.rect.w, h = header.rect.h;
	if ((x < 0) || (y < 0) || (w <= 0) || (h <= 0) || (x + w > SN_DISC_VRAM_WIDTH) || (y + h > SN_DISC_VRAM_HEIGHT) ||
	    ((u32)(w * h) * sizeof(u16) > size - sizeof(header)))
	{
		return false;
	}
	for (s32 row = 0; row < h; row++)
	{
		memcpy(&vram[(y + row) * SN_DISC_VRAM_WIDTH + x], from + sizeof(header) + (u32)(row * w) * sizeof(u16), (size_t)w * sizeof(u16));
	}
	return true;
}

// What LOAD_VramFileCallback does, into the guest's part instead of video memory.
internal b32 SpecialNights_LoadDiscPictures(s32 levelID)
{
	u32 size, at = 4;
	u8 *file = (u8 *)SpecialNights_ReadNewDiscFile(LOAD_GetBigfileIndex((u32)levelID, LOAD_LEVEL_LOD_1P, LVI_VRAM), SN_DISC_VRAM_FILE_MAX, &size);
	if ((file == NULL) || (size < 8))
	{
		free(file);
		return false;
	}

	// Under them what every level shares, which is there already. Reading video
	// memory sends waiting textures to the card, so ask for the room once more.
	NativeRenderer_ReadVRAM(NativeGuest_LockTextures(), 0, 0, SN_DISC_VRAM_WIDTH, SN_DISC_VRAM_HEIGHT);
	u16 *vram = NativeGuest_LockTextures();

	b32 good;
	u32 tag;
	memcpy(&tag, file, sizeof(tag));
	if (tag != 0x20)
	{
		good = SpecialNights_PlaceDiscPicture(file, size, vram);
	}
	else
	{
		u32 bytes = 0;
		good = true;
		while (good && (at + 4 <= size))
		{
			memcpy(&bytes, file + at, sizeof(bytes));
			at += 4;
			if (bytes == 0)
			{
				break;
			}
			good = (bytes <= size - at) && SpecialNights_PlaceDiscPicture(file + at, bytes, vram);
			at += bytes & ~3u;
		}
	}
	free(file);
	return good;
}

// ------------------------------------------------------------------- level

// Offsets within the file become addresses.
internal b32 SpecialNights_PatchDiscLevel(u8 *level, u32 bytes, const struct DramPointerMap *map, u32 mapRoom)
{
	const int *offsets = DRAM_GETOFFSETS(map);
	if ((map->numBytes < 0) || ((u32)map->numBytes > mapRoom - sizeof(*map)))
	{
		return false;
	}
	const s32 count = map->numBytes >> 2;
	for (s32 i = 0; i < count; i++)
	{
		if (((u32)offsets[i] & ~3u) > bytes - sizeof(u32))
		{
			return false;
		}
	}
	Platform_ClearPointerSlots(level, bytes);
	for (s32 i = 0; i < count; i++)
	{
		u32 *slot = (u32 *)(level + ((u32)offsets[i] & ~3u));
		*slot += (u32)level;
		Platform_MarkPointerSlot(slot);
	}
	return true;
}

internal const char *SpecialNights_CheckDiscLevel(const struct Level *lev)
{
	const struct mesh_info *mesh = lev->ptr_mesh_info;
	if (!NativeGuest_Owns(mesh, sizeof(*mesh)))
	{
		return "it has no ground";
	}
	if ((mesh->numQuadBlock <= 0) || (mesh->numVertex <= 0) || (mesh->numBspNodes <= 0) || (mesh->numQuadBlock > 0x8000) || (mesh->numVertex > 0x10000) ||
	    (mesh->numBspNodes > 0x8000) || !NativeGuest_Owns(mesh->ptrQuadBlockArray, (u32)mesh->numQuadBlock * sizeof(struct QuadBlock)) ||
	    !NativeGuest_Owns(mesh->ptrVertexArray, (u32)mesh->numVertex * sizeof(struct LevVertex)) ||
	    !NativeGuest_Owns(mesh->bspRoot, (u32)mesh->numBspNodes * sizeof(struct BSP)))
	{
		return "its ground is not where it should be";
	}
	if (!NativeGuest_Owns(lev->visMem, sizeof(*lev->visMem)) || ((lev->ptr_anim_tex != NULL) && !NativeGuest_Owns(lev->ptr_anim_tex, sizeof(struct AnimTex))))
	{
		return "a list is missing";
	}
	if ((lev->numWaterVertices < 0) || (lev->numWaterVertices > 0x10000) || (lev->numSCVert < 0) || (lev->numSCVert > 0x10000))
	{
		return "its water is odd";
	}
	return NULL;
}

// The first view's lists of what to draw, all of it to begin with.
internal b32 SpecialNights_DiscLists(struct Level *lev)
{
	const struct mesh_info *mesh = lev->ptr_mesh_info;
	struct VisMem *vis = lev->visMem;
	const u32 bytes[SN_DISC_LISTS] = {
	    [SN_DISC_LEAVES] = MainInit_VisBytes(mesh->numBspNodes),
	    [SN_DISC_FACES] = MainInit_VisBytes(mesh->numQuadBlock),
	    [SN_DISC_WATER] = MainInit_VisBytes(lev->numWaterVertices),
	    [SN_DISC_MOVING] = MainInit_VisBytes(lev->numSCVert),
	    [SN_DISC_CHAIN] = (u32)mesh->numBspNodes * sizeof(struct VisMemBspListNode),
	};
	for (s32 i = 0; i < SN_DISC_LISTS; i++)
	{
		if ((s_snDisc.list[i] == NULL) || (s_snDisc.listBytes[i] < bytes[i]))
		{
			free(s_snDisc.list[i]);
			s_snDisc.listBytes[i] = bytes[i] + 64;
			s_snDisc.list[i] = (int *)calloc(1, s_snDisc.listBytes[i]);
		}
		if (s_snDisc.list[i] == NULL)
		{
			s_snDisc.listBytes[i] = 0;
			return false;
		}
		memset(s_snDisc.list[i], (i < SN_DISC_CHAIN) ? 0xff : 0, s_snDisc.listBytes[i]);
	}
	memset(vis, 0, sizeof(*vis));
	vis->visLeafList[0] = s_snDisc.list[SN_DISC_LEAVES];
	vis->visFaceList[0] = s_snDisc.list[SN_DISC_FACES];
	vis->visOVertList[0] = s_snDisc.list[SN_DISC_WATER];
	vis->visSCVertList[0] = s_snDisc.list[SN_DISC_MOVING];
	vis->bspList[0] = (void *)s_snDisc.list[SN_DISC_CHAIN];
	MainInit_InitVisMemBspListNodes(vis, lev->ptr_mesh_info);
	return true;
}

internal const char *SpecialNights_ReadDiscLevel(s32 levelID)
{
	u32 room;
	u8 *file = (u8 *)NativeGuest_Memory(&room);
	const s32 index = LOAD_GetBigfileIndex((u32)levelID, LOAD_LEVEL_LOD_1P, LVI_LEV);
	const u32 size = SpecialNights_DiscFileSize(index);
	s32 mapAt;
	b32 patched = false;

	s_snDisc.ready = false;
	if ((size < sizeof(struct Level) + 8) || !SpecialNights_ReadDiscFile(index, file, room))
	{
		return "could not read the level";
	}
	// A word that says where the list of pointers is, then the level. Hubs have
	// their list in a file of its own.
	memcpy(&mapAt, file, sizeof(mapAt));
	if (mapAt >= 0)
	{
		if (((u32)mapAt >= sizeof(struct Level)) && ((mapAt & 3) == 0) && ((u32)mapAt <= size - 4 - sizeof(struct DramPointerMap)))
		{
			patched = SpecialNights_PatchDiscLevel(file + 4, (u32)mapAt, (struct DramPointerMap *)(file + 4 + mapAt), size - 4 - (u32)mapAt);
		}
	}
	else if (levelID >= GEM_STONE_VALLEY)
	{
		u32 mapSize;
		void *map = SpecialNights_ReadNewDiscFile(LOAD_GetBigfileIndex((u32)levelID, LOAD_LEVEL_LOD_1P, LVI_PTR), SN_DISC_MAP_FILE_MAX, &mapSize);
		if ((map != NULL) && (mapSize >= sizeof(struct DramPointerMap)))
		{
			patched = SpecialNights_PatchDiscLevel(file + 4, size - 4, (struct DramPointerMap *)map, mapSize);
		}
		free(map);
	}
	if (!patched)
	{
		return "could not make sense of its pointers";
	}
	struct Level *lev = (struct Level *)(file + 4);
	const char *problem = SpecialNights_CheckDiscLevel(lev);
	if (problem != NULL)
	{
		return problem;
	}
	if (!SpecialNights_DiscLists(lev))
	{
		return "out of memory";
	}
	return SpecialNights_LoadDiscPictures(levelID) ? NULL : "could not read its pictures";
}

// NULL when it can't be had, with a note in the log.
internal struct Level *SpecialNights_LoadDiscTrack(s32 levelID)
{
	u32 room;
	struct Level *lev = (struct Level *)((u8 *)NativeGuest_Memory(&room) + 4);
	if (s_snDisc.ready && (s_snDisc.level == levelID))
	{
		return lev;
	}
	const f64 start = NativePerf_NowMs();
	const char *problem = SpecialNights_IsDiscTrack(levelID) ? SpecialNights_ReadDiscLevel(levelID) : "not a track of the disc";
	if (problem != NULL)
	{
		Platform_LogWarn("[Special Nights] SETTINGS: level %d can't be shown, %s\n", levelID, problem);
		return NULL;
	}
	s_snDisc.level = levelID;
	s_snDisc.ready = true;
	Platform_Log("[Special Nights] SETTINGS: level %d loaded in %.0f ms, %d pieces of ground\n", levelID, NativePerf_NowMs() - start,
	             lev->ptr_mesh_info->numQuadBlock);
	return lev;
}

#endif
