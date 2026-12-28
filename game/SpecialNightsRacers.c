#include <common.h>

// Special Nights: full 8-racer Arcade grids at any player count, and
// high-detail karts for everyone (native builds only).
//
// Retail Arcade runs 8 racers in 1P, 6 in 2P and has no 3P/4P at all; in
// multiplayer every racer uses a lower-detail model, and distant karts become
// sprites (DecalMP). Here Arcade fills the grid to 8 at 1-4 players, and the
// computer's drivers are drawn from everybody who can be chosen. Their karts
// are read from the disc into host memory (outside the PS1-sized mempack).
// Unless --retail-karts is given, every racer in a race or battle also uses
// its high-detail (1P) model.

#if defined(CTR_NATIVE)

#define SN_RACER_SLOTS      8
#define SN_RACER_CACHE_MAX  48

struct SpecialNightsCachedModel
{
	s32 subfileIndex;
	struct Model *model;
};

global_variable struct SpecialNightsCachedModel s_snModelCache[SN_RACER_CACHE_MAX];
global_variable s32 s_snModelCacheCount;
global_variable struct Model *s_snRaceModels[SN_RACER_SLOTS];

global_variable s16 s_snAiLineUp[SN_RACER_SLOTS]; // who the computer drives as, in the slots after the people's
global_variable s32 s_snAiLineUpPeople;           // how many of those, 0: no line-up yet
global_variable u32 s_snAiRandom;

// Arcade race (not Adventure, Time Trial, Battle, menus or cutscenes).
b32 SpecialNights_ArcadeFullGrid(struct GameTracker *gGT)
{
	return ((gGT->gameMode1 & ARCADE_MODE) != 0) &&
	       ((gGT->gameMode1 & (ADVENTURE_MODE | ADVENTURE_ARENA | ADVENTURE_CUP | TIME_TRIAL | BATTLE_MODE | MAIN_MENU | GAME_CUTSCENE)) == 0) &&
	       ((gGT->gameMode2 & CREDITS) == 0);
}

// Whoever a person drives as is not in the computer's line-up as well.
internal b32 SpecialNights_DrivenByPerson(s32 character, s32 people)
{
	for (s32 i = 0; i < people; i++)
	{
		if (GAME_CHARACTER_IDS[i] == character)
		{
			return true;
		}
	}
	return false;
}

// Draws the computer's drivers from everybody there is, Oxide too, and nobody twice.
internal void SpecialNights_DrawAiLineUp(s32 people)
{
	s16 left[NITROS_OXIDE + 1];
	s32 count = 0;

	for (s32 i = 0; i <= NITROS_OXIDE; i++)
	{
		if (!SpecialNights_DrivenByPerson(i, people))
		{
			left[count++] = (s16)i;
		}
	}
	s_snAiRandom ^= (u32)time(NULL) * 2654435761u ^ (u32)sdata->frameCounter * 40503u;
	for (s32 slot = people; slot < SN_RACER_SLOTS; slot++)
	{
		s_snAiRandom = s_snAiRandom * 1103515245u + 12345u;
		const s32 drawn = (s32)((s_snAiRandom >> 16) % (u32)count);
		s_snAiLineUp[slot] = left[drawn];
		left[drawn] = left[--count];
	}
	s_snAiLineUpPeople = people;
}

// One line-up drives a whole cup: that is who the points belong to.
internal b32 SpecialNights_KeepAiLineUp(const struct GameTracker *gGT, s32 people)
{
	if (((gGT->gameMode2 & CUP_ANY_KIND) == 0) || (gGT->cup.trackIndex <= 0) || (s_snAiLineUpPeople != people))
	{
		return false;
	}
	for (s32 slot = people; slot < SN_RACER_SLOTS; slot++)
	{
		if (SpecialNights_DrivenByPerson(s_snAiLineUp[slot], people))
		{
			return false;
		}
	}
	return true;
}

// LOAD_DriverMPK, before queueing: retail has no AI in 3P/4P. The fourth slot chooses the
// pack to load, so there has to be somebody in it for whom there is one.
void SpecialNights_AssignAiBeforePacks(s32 levelLOD)
{
	if (SpecialNights_ArcadeFullGrid(GAME_TRACKER) && (levelLOD == LOAD_LEVEL_LOD_3P))
	{
		s32 character = CRASH_BANDICOOT;
		while (SpecialNights_DrivenByPerson(character, levelLOD))
		{
			character++;
		}
		GAME_CHARACTER_IDS[levelLOD] = (s16)character;
	}
}

// LOAD_DriverMPK, after queueing: the packs are chosen as retail does it, by its own AI
// drivers. Who really races comes from here, with their karts from
// SpecialNights_PrepareRaceModels.
void SpecialNights_AssignAiAfterPacks(s32 levelLOD)
{
	struct GameTracker *gGT = GAME_TRACKER;

	if (!SpecialNights_ArcadeFullGrid(gGT) || (gGT->boolDemoMode != 0) || (levelLOD < LOAD_LEVEL_LOD_1P) || (levelLOD > LOAD_LEVEL_LOD_4P))
	{
		return;
	}
	if (!SpecialNights_KeepAiLineUp(gGT, levelLOD))
	{
		SpecialNights_DrawAiLineUp(levelLOD);
	}
	for (s32 slot = levelLOD; slot < SN_RACER_SLOTS; slot++)
	{
		GAME_CHARACTER_IDS[slot] = s_snAiLineUp[slot];
	}
	char names[SN_RACER_SLOTS * 16];
	s32 used = 0;
	names[0] = 0;
	for (s32 slot = levelLOD; (slot < SN_RACER_SLOTS) && (used < (s32)sizeof(names)); slot++)
	{
		used += snprintf(&names[used], sizeof(names) - (u32)used, " %.14s", GAME_CHARACTER_METADATA[GAME_CHARACTER_IDS[slot]].name_Debug);
	}
	Platform_Log("[Special Nights] the computer drives as%s\n", names);
}

// From the loading of the sounds, after those of the people's characters. The first eight
// have theirs in every race, the others need a bank of their own. Returns the first slot
// from `slot` on that needs one, SN_RACER_SLOTS: none.
s32 SpecialNights_AiVoiceSlot(s32 slot)
{
	if (!SpecialNights_ArcadeFullGrid(GAME_TRACKER))
	{
		return SN_RACER_SLOTS;
	}
	while ((slot < SN_RACER_SLOTS) && (GAME_CHARACTER_IDS[slot] < PINSTRIPE))
	{
		slot++;
	}
	return slot;
}

internal struct Model *SpecialNights_CachedRacerModel(s32 subfileIndex)
{
	u8 *buffer;
	struct Model *model;

	for (s32 i = 0; i < s_snModelCacheCount; i++)
	{
		if (s_snModelCache[i].subfileIndex == subfileIndex)
		{
			return s_snModelCache[i].model;
		}
	}

	model = SpecialNights_LoadRacerModel(subfileIndex, &buffer);
	if ((model != NULL) && (s_snModelCacheCount < SN_RACER_CACHE_MAX))
	{
		// Kept for the session: the next race with this kart reuses it.
		s_snModelCache[s_snModelCacheCount].subfileIndex = subfileIndex;
		s_snModelCache[s_snModelCacheCount].model = model;
		s_snModelCacheCount++;
	}
	return model;
}

internal b32 SpecialNights_HasFace(const struct GameTracker *gGT, s32 character)
{
	const u32 icon = (u32)GAME_CHARACTER_METADATA[character].iconID;
	return (icon < len(gGT->ptrIcons)) && (gGT->ptrIcons[icon] != NULL);
}

// The faces on the screen come with the pack of karts, and one player's pack may not have
// those of drivers who never raced there. The one for four players has to have them all:
// it says nothing about who the first three are. The pictures themselves are the same for
// all packs. Read once and kept.
internal void SpecialNights_BorrowFaces(struct GameTracker *gGT)
{
	local_persist const struct LevTexLookup *s_faces;
	local_persist b32 s_tried;

	if (!s_tried && (sdata->ptrBigfile1 != NULL))
	{
		u8 *buffer;
		u32 bytes;
		const u8 *file = SpecialNights_LoadDramFile(BI_4PARCADEPACK, &buffer, &bytes);
		s_tried = true;
		if (file != NULL)
		{
			const struct LevTexLookup *lookup = *(const struct LevTexLookup *const *)file;
			if (SpecialNights_InFile(lookup, file, bytes, sizeof(*lookup)) && (lookup->numIcon > 0) && (lookup->numIcon < 0x1000) &&
			    SpecialNights_InFile(lookup->firstIcon, file, bytes, (u32)lookup->numIcon * sizeof(struct Icon)))
			{
				s_faces = lookup;
			}
			else
			{
				Platform_LogWarn("[Special Nights] no faces in the pack for four players\n");
				free(buffer);
			}
		}
	}
	for (s32 i = 0; (s_faces != NULL) && (i <= NITROS_OXIDE); i++)
	{
		const s32 wanted = GAME_CHARACTER_METADATA[i].iconID;
		for (s32 k = 0; !SpecialNights_HasFace(gGT, i) && (k < s_faces->numIcon); k++)
		{
			if ((s_faces->firstIcon[k].global_IconArray_Index == wanted) && ((u32)wanted < len(gGT->ptrIcons)))
			{
				gGT->ptrIcons[wanted] = &s_faces->firstIcon[k];
			}
		}
	}
}

// Everybody on the grid needs a face; who has none stays at home.
internal void SpecialNights_CheckFaces(struct GameTracker *gGT, s32 people)
{
	b32 missing = false;
	for (s32 slot = 0; slot < SN_RACER_SLOTS; slot++)
	{
		missing |= !SpecialNights_HasFace(gGT, GAME_CHARACTER_IDS[slot]);
	}
	if (!missing)
	{
		return;
	}
	SpecialNights_BorrowFaces(gGT);
	for (s32 slot = people; slot < SN_RACER_SLOTS; slot++)
	{
		for (s32 other = 0; !SpecialNights_HasFace(gGT, GAME_CHARACTER_IDS[slot]) && (other <= NITROS_OXIDE); other++)
		{
			if (SpecialNights_HasFace(gGT, other) && !SpecialNights_DrivenByPerson(other, SN_RACER_SLOTS))
			{
				Platform_Log("[Special Nights] no face for %s, %s drives instead\n", GAME_CHARACTER_METADATA[GAME_CHARACTER_IDS[slot]].name_Debug,
				             GAME_CHARACTER_METADATA[other].name_Debug);
				GAME_CHARACTER_IDS[slot] = (s16)other;
				s_snAiLineUp[slot] = (s16)other;
			}
		}
	}
}

// MainInit, before racers spawn (loading is finished, the queue is idle).
// Decides which karts come from here instead of the retail packs.
void SpecialNights_PrepareRaceModels(struct GameTracker *gGT)
{
	const b32 raceOrBattle = (gGT->levelID < GEM_STONE_VALLEY) && ((gGT->gameMode1 & (ADVENTURE_MODE | TIME_TRIAL | MAIN_MENU | GAME_CUTSCENE)) == 0) &&
	                         ((gGT->gameMode2 & CREDITS) == 0);
	const s32 numPlyr = gGT->numPlyrCurrGame;
	s32 firstExtraAi = SN_RACER_SLOTS;

	s32 numDrivers;

	memset(s_snRaceModels, 0, sizeof(s_snRaceModels));
	if (!raceOrBattle)
	{
		return;
	}

	// Arcade fills the grid with AI; VS and Battle are humans only.
	numDrivers = SpecialNights_ArcadeFullGrid(gGT) ? SN_RACER_SLOTS : numPlyr;

	// The retail packs have the karts of retail's AI drivers, not of these.
	if (SpecialNights_ArcadeFullGrid(gGT))
	{
		firstExtraAi = numPlyr;
		SpecialNights_CheckFaces(gGT, numPlyr);
	}

	for (s32 slot = 0; (slot < numDrivers) && (slot < SN_RACER_SLOTS); slot++)
	{
		const s32 characterID = GAME_CHARACTER_IDS[slot];
		s32 subfile;

		if ((characterID < 0) || (characterID > NITROS_OXIDE))
		{
			continue;
		}
		if (!NativeDisplay_RetailKarts())
		{
			subfile = BI_RACERMODELHI + characterID;
		}
		else if (slot >= firstExtraAi)
		{
			subfile = ((numPlyr == 1) ? BI_RACERMODELHI : ((numPlyr == 2) ? BI_RACERMODELMED : BI_RACERMODELLOW)) + characterID;
		}
		else
		{
			continue;
		}
		s_snRaceModels[slot] = SpecialNights_CachedRacerModel(subfile);
	}
}

// Track files (geometry, textures, pointer map) for a level LOD: 2P-4P races and
// battles use the full 1P track unless --retail-tracks. The kart pack keeps the
// player count's LOD.
global_variable b32 s_snFullTrack;

s32 SpecialNights_LevelFileLod(s32 lod)
{
	struct GameTracker *gGT = GAME_TRACKER;

	s_snFullTrack = false;
	if (!NativeDisplay_RetailTracks() && (lod >= LOAD_LEVEL_LOD_2P) && (lod <= LOAD_LEVEL_LOD_4P) && (gGT->levelID < GEM_STONE_VALLEY) &&
	    ((gGT->gameMode1 & (ADVENTURE_MODE | MAIN_MENU | GAME_CUTSCENE)) == 0))
	{
		s_snFullTrack = true;
		return LOAD_LEVEL_LOD_1P;
	}
	return lod;
}

// Whether two or more players race on a single player's track: they get all of it.
b32 SpecialNights_FullTrack(void)
{
	return s_snFullTrack;
}

// Each thing that stands on a track says for how many players it is there, and the
// single player's tracks have some that are only for one, like a mushroom at the end
// of Roo's Tubes. On such a track everybody sees what one player would.
void SpecialNights_FullTrackThings(struct InstDef *things, s32 count)
{
	const u32 one = 1, more = 2 | 4;
	s32 changed = 0;

	if (!s_snFullTrack)
	{
		return;
	}
	for (s32 i = 0; i < count; i++)
	{
		const u32 flags = ((things[i].flags & one) != 0) ? (things[i].flags | more) : (things[i].flags & ~more);
		changed += (flags != things[i].flags) ? 1 : 0;
		things[i].flags = flags;
	}
	Platform_Log("[Track] %d of its %d things were not the same for one player and for more; now they are\n", (int)changed, (int)count);
}

// VehBirth_GetModelByName: karts prepared for this race win over the packs.
struct Model *SpecialNights_FindRaceModel(const char *name)
{
	for (s32 slot = 0; slot < SN_RACER_SLOTS; slot++)
	{
		const struct Model *m = s_snRaceModels[slot];

		if ((m != NULL) && (memcmp(m->name, name, MODEL_NAME_BYTE_COUNT) == 0))
		{
			return s_snRaceModels[slot];
		}
	}
	return NULL;
}

#endif
