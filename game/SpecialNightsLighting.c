#include <common.h>

// Special Nights: the LIGHTING editor (native builds only).
//
// A panel over the live, paused race for setting how the ray-traced renderer
// lights this track: where the sun and the moon stand, how strong they and the
// sky are, how bright the shade is. Day and night have settings of their own.
// While it is open a free camera flies around the whole track.
//
// It opens from the LIGHTING row of the race and battle pause menus, with
// SELECT on the title screen, or anywhere with the Home key. It is no RectMenu
// of its own: the menu below it simply waits until the editor closes. The same
// settings of every track are also in the main menu: SETTINGS, TRACKS (see
// SpecialNightsSettings.c).
//
// Leaving the editor saves. The looks go to track-lighting.txt in the game's
// base folder, a text file meant to be shared; how finely light is traced and how
// often it bounces depend on the PC and go with its settings (see
// platform/native_settings.h).

#if defined(CTR_NATIVE)
#include <math.h>
#include <platform/native_display.h>
#include <platform/native_hitch.h>
#include <platform/native_input.h>
#include <platform/native_rt.h>
#include <platform/native_settings.h>

#define SN_LIGHT_FILE         "track-lighting.txt"
#define SN_LIGHT_FILE_TEMP    "track-lighting.tmp"

#define SN_LIGHT_MAX_LEVELS   (SLOP_LEVEL_ID + SLOP_COURSES)
#define SN_LIGHT_VIS_WORDS    1024 // one bit per track quad or BSP node
#define SN_LIGHT_MAX_HIDDEN   64

// Unused "na" slot in every language file; it becomes the pause row's label.
#define SN_LIGHT_LNG_ROW      LNG_NA_243

#define SN_LIGHT_PANEL_W      250
#define SN_LIGHT_PANEL_Y      4
#define SN_LIGHT_ROW_Y0       24
#define SN_LIGHT_ROW_STEP     9
#define SN_LIGHT_ROWS_SHOWN   19 // the list scrolls
#define SN_LIGHT_TIMINGS_Y    76

#define SN_LIGHT_REPEAT_FIRST 0.35f // seconds a direction is held before it repeats
#define SN_LIGHT_REPEAT_NEXT  0.06f

#define SN_LIGHT_FLY_SPEED    2600.0f // world units per second; a kart is about 60 long
#define SN_LIGHT_FLY_FAST     4.0f
#define SN_LIGHT_TURN_SPEED   1500.0f // per second, 4096 is a full turn
#define SN_LIGHT_PITCH_MAX    1000.0f // just short of straight up or down (1024)
#define SN_LIGHT_WORLD_MAX    32000.0f

enum SpecialNightsLightState
{
	SN_LIGHT_CLOSED,
	SN_LIGHT_OPEN,
	SN_LIGHT_CLEAN,     // closing: frames without the panel, for the pause backdrop
	SN_LIGHT_RECAPTURE, // closing: the backdrop is taken as the next frame starts
};

enum SpecialNightsLightRow
{
	SN_LIGHT_ROW_TIME,
	SN_LIGHT_ROW_ANGLE,
	SN_LIGHT_ROW_HEIGHT,
	SN_LIGHT_ROW_AIM,
	SN_LIGHT_ROW_SHADOWS,
	SN_LIGHT_ROW_DEPTH,
	SN_LIGHT_ROW_SOFT,
	SN_LIGHT_ROW_SUN,
	SN_LIGHT_ROW_SKY,
	SN_LIGHT_ROW_WARMTH,
	SN_LIGHT_ROW_MINIMUM,
	SN_LIGHT_ROW_BOUNCE,
	SN_LIGHT_ROW_GLOW,
	SN_LIGHT_ROW_LAMPS,
	SN_LIGHT_ROW_FINDER,
	SN_LIGHT_ROW_HEADLIGHTS,
	SN_LIGHT_ROW_UNDO,
	SN_LIGHT_ROW_RESET,
	SN_LIGHT_ROW_RT,
	SN_LIGHT_ROW_BOUNCES,
	SN_LIGHT_ROW_VIEW,
	SN_LIGHT_ROW_TIMINGS,
	SN_LIGHT_ROW_COUNT
};

struct SpecialNightsLightRowInfo
{
	const char *day;
	const char *night;
	const char *key; // word in track-lighting.txt, NULL for rows that are not part of a look
	s32 field;       // offset of the float in struct NativeRtLook
	float unit;      // one displayed step of 1 in the field's unit
	s16 low;
	s16 high;
	s16 step;
	s16 gap; // extra pixels above the row
};

#define SN_LIGHT_FIELD(name) ((s32)offsetof(struct NativeRtLook, name))

global_variable const struct SpecialNightsLightRowInfo s_snLightRows[SN_LIGHT_ROW_COUNT] = {
    [SN_LIGHT_ROW_TIME] = {"TIME", "TIME", NULL, 0, 0.0f, 0, 0, 0, 0},
    [SN_LIGHT_ROW_ANGLE] = {"SUN ANGLE", "MOON ANGLE", "angle", SN_LIGHT_FIELD(azimuth), 1.0f, 0, 359, 5, 0},
    [SN_LIGHT_ROW_HEIGHT] = {"SUN HEIGHT", "MOON HEIGHT", "height", SN_LIGHT_FIELD(elevation), 1.0f, 2, 90, 2, 0},
    [SN_LIGHT_ROW_AIM] = {"PUT SUN IN VIEW", "PUT MOON IN VIEW", NULL, 0, 0.0f, 0, 0, 0, 0},
    [SN_LIGHT_ROW_SHADOWS] = {"SHADOWS", "SHADOWS", "shadows", SN_LIGHT_FIELD(shadows), 1.0f, 0, 1, 1, 0},
    [SN_LIGHT_ROW_DEPTH] = {"SHADOW DEPTH", "SHADOW DEPTH", "depth", SN_LIGHT_FIELD(depth), 0.01f, 0, 100, 5, 0},
    [SN_LIGHT_ROW_SOFT] = {"SOFT EDGES", "SOFT EDGES", "soft", SN_LIGHT_FIELD(soft), 0.01f, 0, 400, 10, 0},
    [SN_LIGHT_ROW_SUN] = {"SUNLIGHT", "MOONLIGHT", "sun", SN_LIGHT_FIELD(sun), 0.01f, 0, 400, 5, 0},
    [SN_LIGHT_ROW_SKY] = {"SKY LIGHT", "SKY LIGHT", "sky", SN_LIGHT_FIELD(sky), 0.01f, 0, 400, 5, 0},
    [SN_LIGHT_ROW_WARMTH] = {"WARMTH", "WARMTH", "warmth", SN_LIGHT_FIELD(warmth), 0.01f, 0, 200, 5, 0},
    [SN_LIGHT_ROW_MINIMUM] = {"SHADE LIGHT", "SHADE LIGHT", "shade", SN_LIGHT_FIELD(minimum), 0.01f, 0, 200, 5, 0},
    [SN_LIGHT_ROW_BOUNCE] = {"BOUNCE LIGHT", "BOUNCE LIGHT", "bounce", SN_LIGHT_FIELD(bounce), 0.01f, 0, 200, 5, 0},
    [SN_LIGHT_ROW_GLOW] = {"GLOW", "GLOW", "glow", SN_LIGHT_FIELD(glow), 0.01f, 0, 300, 5, 0},
    [SN_LIGHT_ROW_LAMPS] = {"LAMPS", "LAMPS", "lamps", SN_LIGHT_FIELD(lamps), 0.01f, 0, 300, 10, 0},
    [SN_LIGHT_ROW_FINDER] = {"LAMP FINDER", "LAMP FINDER", "finder", SN_LIGHT_FIELD(finder), 0.01f, 0, 100, 5, 0},
    [SN_LIGHT_ROW_HEADLIGHTS] = {"HEADLIGHTS", "HEADLIGHTS", "headlights", SN_LIGHT_FIELD(headlights), 1.0f, NATIVE_RT_HEADLIGHTS_OFF, NATIVE_RT_HEADLIGHTS_ON,
                                 1, 0},
    [SN_LIGHT_ROW_UNDO] = {"UNDO CHANGES", "UNDO CHANGES", NULL, 0, 0.0f, 0, 0, 0, 0},
    [SN_LIGHT_ROW_RESET] = {"BACK TO DEFAULT", "BACK TO DEFAULT", NULL, 0, 0.0f, 0, 0, 0, 0},
    [SN_LIGHT_ROW_RT] = {"RAY TRACING", "RAY TRACING", NULL, 0, 0.0f, 0, 0, 0, 4},
    [SN_LIGHT_ROW_BOUNCES] = {"LIGHT BOUNCES", "LIGHT BOUNCES", NULL, 0, 0.0f, 0, 0, 0, 0},
    [SN_LIGHT_ROW_VIEW] = {"SHOW", "SHOW", NULL, 0, 0.0f, 0, 0, 0, 0},
    [SN_LIGHT_ROW_TIMINGS] = {"TIMINGS", "TIMINGS", NULL, 0, 0.0f, 0, 0, 0, 0},
};

// Looks by level, [0] by day and [1] by night.
struct SpecialNightsLooks
{
	b32 has[2];
	struct NativeRtLook look[2];
};

struct SpecialNightsSeen
{
	struct Instance **instances;
	s32 leafWords;
	s32 faceWords;
	s32 waterWords;
	s32 leaves[SN_LIGHT_VIS_WORDS];
	s32 faces[SN_LIGHT_VIS_WORDS];
	s32 water[SN_LIGHT_VIS_WORDS];
};

struct SpecialNightsLighting
{
	b32 loaded;
	s32 level; // the level the renderer has looks for
	s32 track; // whose looks they are: the level's own, but in SETTINGS any track's
	struct SpecialNightsLooks looks[SN_LIGHT_MAX_LEVELS];
	b32 dirty;
	b32 graphicsDirty;
	b32 timings; // on the screen, also while racing

	s32 state;
	b32 requested; // the Home key
	b32 overPause; // opened over a paused race, not the title screen
	b32 panelHidden;
	b32 saveFailed;
	s32 row;
	s32 topRow;
	struct SpecialNightsLooks before; // for UNDO CHANGES
	u8 hudFlags;
	struct Instance *hidden[SN_LIGHT_MAX_HIDDEN];
	s32 numHidden;

	u32 held;
	u32 tapped;
	float repeat;

	b32 flying;
	float pos[3];
	float yaw;
	float pitch;
	SVec3 gamePos;
	SVec3 gameRot;
	struct SpecialNightsSeen gameSeen;
};

global_variable struct SpecialNightsLighting s_snLight = {.level = -1, .track = -1};

// ---------------------------------------------------------------------------
// Files

// What the player would call the level, plain letters only.
internal void SpecialNights_LightLevelName(s32 level, char *out, s32 outBytes)
{
	const s32 index = (level < (s32)len(data.metaDataLEV)) ? data.metaDataLEV[level].name_LNG : -1;
	const char *name = "";
	s32 length = 0;

	if (level == MAIN_MENU_LEVEL)
	{
		name = "TITLE SCREEN";
	}
	else if (SlopCup_IsLevel(level))
	{
		name = SlopCup_LevelName(level);
	}
	else if ((GAME_LANGUAGE_STRINGS != NULL) && (index > 0) && (index < GAME_LANGUAGE_STRING_COUNT))
	{
		name = GAME_LANGUAGE_STRINGS[index];
	}

	for (; (*name != 0) && (length < outBytes - 1); name++)
	{
		if ((*name >= ' ') && (*name <= '~'))
		{
			out[length++] = *name;
		}
	}
	out[length] = 0;
}

internal float *SpecialNights_LightField(struct NativeRtLook *look, const struct SpecialNightsLightRowInfo *info)
{
	return (float *)((u8 *)look + info->field);
}

internal s32 SpecialNights_LightRound(float value)
{
	return (s32)floorf(value + 0.5f);
}

// One line: level number, day or night, then a word and a number per setting.
// Whatever the line leaves out keeps its default.
internal void SpecialNights_ParseLookLine(char *line)
{
	char time[8];
	char word[16];
	s32 level;
	s32 used = 0;
	float value;
	char *comment = strchr(line, '#');

	if (comment != NULL)
	{
		*comment = 0;
	}

	if ((sscanf(line, "%d %7s%n", &level, time, &used) < 2) || (level < 0) || (level >= SN_LIGHT_MAX_LEVELS))
	{
		return;
	}

	const s32 night = (strcmp(time, "night") == 0);
	struct SpecialNightsLooks *looks = &s_snLight.looks[level];

	NativeRt_DefaultLook(level, night, &looks->look[night]);
	looks->has[night] = true;

	for (line += used; sscanf(line, "%15s %f%n", word, &value, &used) == 2; line += used)
	{
		for (s32 i = 0; i < SN_LIGHT_ROW_COUNT; i++)
		{
			const struct SpecialNightsLightRowInfo *info = &s_snLightRows[i];

			// The comparisons also turn away anything that is not a number.
			if ((info->key != NULL) && (strcmp(info->key, word) == 0) && (value >= (float)info->low) && (value <= (float)info->high))
			{
				*SpecialNights_LightField(&looks->look[night], info) = value * info->unit;
			}
		}
	}
}

internal void SpecialNights_LoadLighting(void)
{
	char line[512];
	FILE *file = fopen(SN_LIGHT_FILE, "rb");

	if (file != NULL)
	{
		while (fgets(line, sizeof(line), file) != NULL)
		{
			SpecialNights_ParseLookLine(line);
		}
		fclose(file);
	}
}

internal b32 SpecialNights_WriteLooks(void)
{
	FILE *file = fopen(SN_LIGHT_FILE_TEMP, "wb");
	b32 ok;

	NativeHitch_Note("the light of the tracks was saved");

	if (file == NULL)
	{
		return false;
	}

	fprintf(file, "# How each track is lit. Written by the game: pause menu, LIGHTING, or main menu, SETTINGS.\n"
	              "# Angle and height are degrees, shadows is 0 or 1, the rest is percent.\n");

	for (s32 level = 0; level < SN_LIGHT_MAX_LEVELS; level++)
	{
		for (s32 night = 0; night < 2; night++)
		{
			struct SpecialNightsLooks *looks = &s_snLight.looks[level];
			char name[40];

			if (!looks->has[night])
			{
				continue;
			}

			fprintf(file, "%d %s", level, night ? "night" : "day");
			for (s32 i = 0; i < SN_LIGHT_ROW_COUNT; i++)
			{
				const struct SpecialNightsLightRowInfo *info = &s_snLightRows[i];

				if (info->key != NULL)
				{
					fprintf(file, " %s %d", info->key, SpecialNights_LightRound(*SpecialNights_LightField(&looks->look[night], info) / info->unit));
				}
			}
			SpecialNights_LightLevelName(level, name, sizeof(name));
			fprintf(file, " # %s\n", name);
		}
	}

	ok = (ferror(file) == 0);
	ok = (fclose(file) == 0) && ok;
	if (!ok)
	{
		remove(SN_LIGHT_FILE_TEMP);
		return false;
	}

	// Only a complete file takes the old one's place. (rename does not
	// overwrite on Windows.)
	remove(SN_LIGHT_FILE);
	return rename(SN_LIGHT_FILE_TEMP, SN_LIGHT_FILE) == 0;
}

internal b32 SpecialNights_SaveLighting(void)
{
	if (s_snLight.dirty && SpecialNights_WriteLooks())
	{
		s_snLight.dirty = false;
	}
	if (s_snLight.graphicsDirty && NativeSettings_Save())
	{
		s_snLight.graphicsDirty = false;
	}
	return !s_snLight.dirty && !s_snLight.graphicsDirty;
}

// Hands the renderer the looks of the track, or its defaults where none are set.
internal void SpecialNights_ApplyLooks(void)
{
	const s32 track = s_snLight.track;

	for (s32 night = 0; night < 2; night++)
	{
		struct NativeRtLook look;

		if ((track >= 0) && (track < SN_LIGHT_MAX_LEVELS) && s_snLight.looks[track].has[night])
		{
			look = s_snLight.looks[track].look[night];
		}
		else
		{
			NativeRt_DefaultLook(track, night, &look);
		}
		NativeRt_SetLook(s_snLight.level, night, &look);
	}
}

// The level on the screen gets the light of this track, which is the one that
// is edited from now on.
internal void SpecialNights_LightAsTrack(s32 track)
{
	if ((track == s_snLight.track) || (track < 0) || (track >= SN_LIGHT_MAX_LEVELS))
	{
		return;
	}
	s_snLight.track = track;
	s_snLight.before = s_snLight.looks[track];
	SpecialNights_ApplyLooks();
}

internal void SpecialNights_ChangeLook(const struct NativeRtLook *look)
{
	const s32 night = NativeRt_GetNightMode() ? 1 : 0;
	struct SpecialNightsLooks *looks = &s_snLight.looks[s_snLight.track];

	looks->look[night] = *look;
	looks->has[night] = true;
	NativeRt_SetLook(s_snLight.level, night, look);
	s_snLight.dirty = true;
}

// ---------------------------------------------------------------------------
// Free camera

// What the game thinks the first camera can see of the level: kept, replaced by all
// of it, put back. Everything counts as visible while flying (and in replays): the
// track's own lists only cover what can be seen from the road.
internal s32 *SpecialNights_SeenWater(struct GameTracker *gGT)
{
	return ((gGT->level1->configFlags & 4) == 0) ? (s32 *)gGT->visMem1->visOVertList[0] : (s32 *)gGT->visMem1->visSCVertList[0];
}

internal b32 SpecialNights_KeepSeen(struct GameTracker *gGT, struct SpecialNightsSeen *seen)
{
	struct VisMem *visMem = gGT->visMem1;
	const struct mesh_info *mesh = (gGT->level1 != NULL) ? gGT->level1->ptr_mesh_info : NULL;

	if ((visMem == NULL) || (mesh == NULL))
	{
		return false;
	}
	seen->instances = gGT->cameraDC[0].visInstSrc;
	seen->leafWords = (mesh->numBspNodes + 0x1f) >> 5;
	seen->faceWords = (mesh->numQuadBlock + 0x1f) >> 5;
	if ((visMem->visLeafList[0] == NULL) || (seen->leafWords > SN_LIGHT_VIS_WORDS))
	{
		seen->leafWords = 0;
	}
	if ((visMem->visFaceList[0] == NULL) || (seen->faceWords > SN_LIGHT_VIS_WORDS))
	{
		seen->faceWords = 0;
	}
	// Water that is seen moves.
	const s32 *water = SpecialNights_SeenWater(gGT);
	seen->waterWords = ((((gGT->level1->configFlags & 4) == 0) ? gGT->level1->numWaterVertices : gGT->level1->numSCVert) + 0x1f) >> 5;
	if ((water == NULL) || (seen->waterWords > SN_LIGHT_VIS_WORDS))
	{
		seen->waterWords = 0;
	}
	memcpy(seen->water, water, (size_t)seen->waterWords * sizeof(s32));
	memcpy(seen->leaves, visMem->visLeafList[0], (size_t)seen->leafWords * sizeof(s32));
	memcpy(seen->faces, visMem->visFaceList[0], (size_t)seen->faceWords * sizeof(s32));
	return true;
}

internal void SpecialNights_SeeAll(struct GameTracker *gGT, const struct SpecialNightsSeen *seen)
{
	struct Level *level = gGT->level1;
	struct VisMem *visMem = gGT->visMem1;

	for (s32 i = 0; i < seen->leafWords; i++)
	{
		visMem->visLeafList[0][i] = -1;
	}
	for (s32 i = 0; i < seen->faceWords; i++)
	{
		visMem->visFaceList[0][i] = -1;
	}
	for (s32 i = 0; i < seen->waterWords; i++)
	{
		SpecialNights_SeenWater(gGT)[i] = -1;
	}

	if (SlopCup_Active())
	{
		SlopCup_DropHidden(visMem->visLeafList[0]);
	}

	// By now these are instances, not the definitions the file stores.
	if (level->ptrInstDefPtrArray != NULL)
	{
		gGT->cameraDC[0].visInstSrc = (struct Instance **)level->ptrInstDefPtrArray;
	}
}

// again: the game shall fetch its lists anew, in case they changed meanwhile.
internal void SpecialNights_PutSeenBack(struct GameTracker *gGT, const struct SpecialNightsSeen *seen, b32 again)
{
	gGT->cameraDC[0].visInstSrc = seen->instances;
	memcpy(gGT->visMem1->visLeafList[0], seen->leaves, (size_t)seen->leafWords * sizeof(s32));
	memcpy(gGT->visMem1->visFaceList[0], seen->faces, (size_t)seen->faceWords * sizeof(s32));
	memcpy(SpecialNights_SeenWater(gGT), seen->water, (size_t)seen->waterWords * sizeof(s32));
	if (again)
	{
		gGT->visMem1->visLeafSrc[0] = NULL;
		gGT->visMem1->visFaceSrc[0] = NULL;
	}
}

internal void SpecialNights_FlyStart(struct GameTracker *gGT)
{
	struct PushBuffer *pb = &gGT->pushBuffer[0];
	const float angle = 4096.0f / (2.0f * 3.14159265f);

	if (!SpecialNights_KeepSeen(gGT, &s_snLight.gameSeen))
	{
		return;
	}

	// The camera's forward axis, whatever mix of angles made it. The roll goes.
	const float x = pb->matrix_Camera.m[0][2] / 4096.0f;
	const float y = pb->matrix_Camera.m[1][2] / 4096.0f;
	const float z = pb->matrix_Camera.m[2][2] / 4096.0f;

	s_snLight.gamePos = pb->pos;
	s_snLight.gameRot = pb->rot;
	s_snLight.pos[0] = pb->pos.x;
	s_snLight.pos[1] = pb->pos.y;
	s_snLight.pos[2] = pb->pos.z;
	s_snLight.yaw = atan2f(-x, -z) * angle;
	s_snLight.pitch = atan2f(y, sqrtf(x * x + z * z)) * angle;

	s_snLight.flying = true;
}

internal void SpecialNights_FlyStop(struct GameTracker *gGT)
{
	struct PushBuffer *pb = &gGT->pushBuffer[0];

	if (!s_snLight.flying)
	{
		return;
	}
	s_snLight.flying = false;

	pb->pos = s_snLight.gamePos;
	pb->rot = s_snLight.gameRot;
	SpecialNights_PutSeenBack(gGT, &s_snLight.gameSeen, true);
}

// A stick axis, -1 to 1, easing in from a dead zone.
internal float SpecialNights_StickAxis(u8 value)
{
	const float axis = ((float)value - 128.0f) / 127.0f;
	const float size = (fabsf(axis) - 0.2f) / 0.8f;

	if (size <= 0.0f)
	{
		return 0.0f;
	}
	return ((axis < 0.0f) ? -1.0f : 1.0f) * size * size;
}

internal void SpecialNights_Fly(struct GameTracker *gGT, struct PlatformFlyInput *input)
{
	struct PushBuffer *pb = &gGT->pushBuffer[0];
	const float turn = 2.0f * 3.14159265f / 4096.0f;

	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const struct ControllerPacket *packet = GAMEPADS->gamepad[i].ptrControllerPacket;

		if ((packet == NULL) || (packet->plugged != PLUGGED) || ((packet->controllerData >> 4) != 7))
		{
			continue;
		}
		input->right += SpecialNights_StickAxis(packet->payload.analog.leftX);
		input->forward -= SpecialNights_StickAxis(packet->payload.analog.leftY);
		input->yaw += SpecialNights_StickAxis(packet->payload.analog.rightX) * SN_LIGHT_TURN_SPEED * input->seconds;
		input->pitch -= SpecialNights_StickAxis(packet->payload.analog.rightY) * SN_LIGHT_TURN_SPEED * input->seconds;
	}
	input->up += ((s_snLight.held & RAW_BTN_R2) ? 1.0f : 0.0f) - ((s_snLight.held & RAW_BTN_L2) ? 1.0f : 0.0f);

	if (!s_snLight.flying && ((input->forward != 0.0f) || (input->right != 0.0f) || (input->up != 0.0f) || (input->yaw != 0.0f) || (input->pitch != 0.0f)))
	{
		SpecialNights_FlyStart(gGT);
	}
	if (!s_snLight.flying)
	{
		return;
	}

	// Seen from the camera the game's yaw turns left as it grows.
	s_snLight.yaw = fmodf(s_snLight.yaw - input->yaw, 4096.0f);
	s_snLight.pitch += input->pitch;
	if (s_snLight.pitch > SN_LIGHT_PITCH_MAX)
	{
		s_snLight.pitch = SN_LIGHT_PITCH_MAX;
	}
	if (s_snLight.pitch < -SN_LIGHT_PITCH_MAX)
	{
		s_snLight.pitch = -SN_LIGHT_PITCH_MAX;
	}

	const float sinYaw = sinf(s_snLight.yaw * turn);
	const float cosYaw = cosf(s_snLight.yaw * turn);
	const float sinPitch = sinf(s_snLight.pitch * turn);
	const float cosPitch = cosf(s_snLight.pitch * turn);
	const float step = SN_LIGHT_FLY_SPEED * input->seconds * ((s_snLight.held & (RAW_BTN_L1 | RAW_BTN_R1)) ? SN_LIGHT_FLY_FAST : 1.0f);
	const float move[3] = {
	    -sinYaw * cosPitch * input->forward + cosYaw * input->right,
	    sinPitch * input->forward + input->up,
	    -cosYaw * cosPitch * input->forward - sinYaw * input->right,
	};

	for (s32 i = 0; i < 3; i++)
	{
		s_snLight.pos[i] += move[i] * step;
		s_snLight.pos[i] = (s_snLight.pos[i] > SN_LIGHT_WORLD_MAX) ? SN_LIGHT_WORLD_MAX : s_snLight.pos[i];
		s_snLight.pos[i] = (s_snLight.pos[i] < -SN_LIGHT_WORLD_MAX) ? -SN_LIGHT_WORLD_MAX : s_snLight.pos[i];
	}

	pb->pos.x = (s16)SpecialNights_LightRound(s_snLight.pos[0]);
	pb->pos.y = (s16)SpecialNights_LightRound(s_snLight.pos[1]);
	pb->pos.z = (s16)SpecialNights_LightRound(s_snLight.pos[2]);
	pb->rot.x = (s16)(0x800 + SpecialNights_LightRound(s_snLight.pitch));
	pb->rot.y = (s16)SpecialNights_LightRound(s_snLight.yaw);
	pb->rot.z = 0;
	SpecialNights_SeeAll(gGT, &s_snLight.gameSeen);
}

// ---------------------------------------------------------------------------
// Opening and closing

// The HUD's 3D models (wumpa, crystals) are instances; its text goes with hudFlags.
internal void SpecialNights_HideHudModels(struct GameTracker *gGT)
{
	struct Instance *inst = (struct Instance *)LIST_GetFirstItem(&gGT->JitPools.instance.taken);

	for (; inst != NULL; inst = (struct Instance *)LIST_GetNextItem((struct Item *)inst))
	{
		const struct PushBuffer *pb = INST_GETIDPP(inst)[0].pushBuffer;

		if ((pb != NULL) && ((pb == &gGT->pushBuffer_UI) || (pb == (struct PushBuffer *)(u32)sdata->ptrPushBufferUI)) && ((inst->flags & HIDE_MODEL) == 0) &&
		    (s_snLight.numHidden < SN_LIGHT_MAX_HIDDEN))
		{
			inst->flags |= HIDE_MODEL;
			s_snLight.hidden[s_snLight.numHidden++] = inst;
		}
	}
}

internal void SpecialNights_ShowHud(struct GameTracker *gGT)
{
	for (s32 i = 0; i < s_snLight.numHidden; i++)
	{
		s_snLight.hidden[i]->flags &= ~HIDE_MODEL;
	}
	s_snLight.numHidden = 0;
	gGT->hudFlags = s_snLight.hudFlags;
}

internal b32 SpecialNights_OnTitleMenu(struct GameTracker *gGT)
{
	return (gGT->levelID == MAIN_MENU_LEVEL) && (sdata->ptrActiveMenu == &D230.menuMainMenu) && ((D230.menuMainMenu.state & DRAW_NEXT_MENU_IN_HIERARCHY) == 0);
}

internal void SpecialNights_OpenLighting(struct GameTracker *gGT)
{
	if ((s_snLight.state != SN_LIGHT_CLOSED) || (s_snLight.level < 0) || (s_snLight.level >= SN_LIGHT_MAX_LEVELS))
	{
		return;
	}

	s_snLight.overPause = (gGT->gameMode1 & PAUSE_1) != 0;
	if (s_snLight.overPause)
	{
		// The live picture takes the backdrop's place; the race stays paused.
		ElimBG_ShowLive(gGT);
		s_snLight.hudFlags = gGT->hudFlags;
		gGT->hudFlags &= HUD_FLAG_PAUSE_SCREENSHOT_MASK;
	}

	s_snLight.state = SN_LIGHT_OPEN;
	s_snLight.before = s_snLight.looks[s_snLight.track];
	s_snLight.panelHidden = false;
	s_snLight.saveFailed = false;
	s_snLight.held = ~0u; // buttons still down from the menu do nothing
	s_snLight.repeat = 0.0f;
	OtherFX_Play(1, 1);
}

internal void SpecialNights_CloseLighting(struct GameTracker *gGT)
{
	if (!SpecialNights_SaveLighting() && !s_snLight.saveFailed)
	{
		// Say so once and stay; a second try leaves without the file.
		s_snLight.saveFailed = true;
		s_snLight.panelHidden = false;
		OtherFX_Play(5, 1);
		return;
	}

	SpecialNights_FlyStop(gGT);
	NativeRt_SetView(NATIVE_RT_VIEW_LIT);
	OtherFX_Play(2, 1);
	RECTMENU_ClearInput();
	if (s_snLight.overPause)
	{
		SpecialNights_ShowHud(gGT);
		s_snLight.state = SN_LIGHT_CLEAN;
		return;
	}
	s_snLight.state = SN_LIGHT_CLOSED;
}

// The Home key: also pauses a running race.
internal void SpecialNights_OpenAnywhere(struct GameTracker *gGT)
{
	if (SpecialNights_OnTitleMenu(gGT))
	{
		SpecialNights_OpenLighting(gGT);
		return;
	}

	if ((gGT->gameMode1 & PAUSE_ALL) == 0)
	{
		if ((gGT->overlayIndex_Threads == OVERLAY_INDEX_NONE) || (gGT->cooldownFromUnpauseUntilPause != 0) || ((gGT->gameMode1 & MAIN_MENU) != 0))
		{
			return;
		}
		gGT->gameModeEnd = (gGT->gameMode1 & GAME_MODE_END_RETAINED_MODE_MASK) | PAUSE_1;
		MainFreeze_IfPressStart();
		gGT->cooldownfromPauseUntilUnpause = 5;
	}
	else if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
	{
		// The hub's pause pages bring 3D models of their own.
		return;
	}

	if ((gGT->gameMode1 & PAUSE_1) != 0)
	{
		SpecialNights_OpenLighting(gGT);
	}
}

// ---------------------------------------------------------------------------
// Panel

internal b32 SpecialNights_IsLightAction(s32 row)
{
	return (row == SN_LIGHT_ROW_AIM) || (row == SN_LIGHT_ROW_UNDO) || (row == SN_LIGHT_ROW_RESET);
}

internal void SpecialNights_LightAction(struct GameTracker *gGT, s32 row)
{
	const s32 night = NativeRt_GetNightMode() ? 1 : 0;
	struct NativeRtLook look;

	NativeRt_GetLook(s_snLight.level, night, &look);
	switch (row)
	{
	case SN_LIGHT_ROW_AIM:
	{
		// The sun goes where the camera looks.
		const MATRIX *camera = &gGT->pushBuffer[0].matrix_Camera;
		const float degrees = 180.0f / 3.14159265f;
		const float x = camera->m[0][2];
		const float y = camera->m[1][2];
		const float z = camera->m[2][2];

		look.azimuth = (float)((SpecialNights_LightRound(atan2f(z, x) * degrees) + 360) % 360);
		look.elevation = (float)SpecialNights_LightRound(atan2f(y, sqrtf(x * x + z * z)) * degrees);
		if (look.elevation < (float)s_snLightRows[SN_LIGHT_ROW_HEIGHT].low)
		{
			look.elevation = (float)s_snLightRows[SN_LIGHT_ROW_HEIGHT].low;
		}
		SpecialNights_ChangeLook(&look);
		break;
	}
	case SN_LIGHT_ROW_UNDO:
	case SN_LIGHT_ROW_RESET:
	{
		struct SpecialNightsLooks *looks = &s_snLight.looks[s_snLight.track];

		looks->has[night] = (row == SN_LIGHT_ROW_UNDO) && s_snLight.before.has[night];
		looks->look[night] = s_snLight.before.look[night];
		SpecialNights_ApplyLooks();
		s_snLight.dirty = true;
		break;
	}
	default:
	{
		return;
	}
	}
	OtherFX_Play(1, 1);
}

internal void SpecialNights_StepLightRow(s32 row, s32 direction)
{
	const struct SpecialNightsLightRowInfo *info = &s_snLightRows[row];

	switch (row)
	{
	case SN_LIGHT_ROW_TIME:
	{
		SpecialNights_ToggleNight();
		return;
	}
	case SN_LIGHT_ROW_RT:
	{
		SpecialNights_StepRayTracing(direction);
		s_snLight.graphicsDirty = true;
		return;
	}
	case SN_LIGHT_ROW_BOUNCES:
	{
		const s32 level = NativeRt_GetBounceLevel() + direction;

		if ((level >= 0) && (level < NATIVE_RT_BOUNCE_LEVELS))
		{
			NativeSettings_Set(NATIVE_SETTING_BOUNCES, NativeRt_BounceCount(level));
			s_snLight.graphicsDirty = true;
		}
		return;
	}
	case SN_LIGHT_ROW_VIEW:
	{
		NativeRt_SetView((NativeRt_GetView() + direction + NATIVE_RT_VIEW_COUNT) % NATIVE_RT_VIEW_COUNT);
		return;
	}
	case SN_LIGHT_ROW_TIMINGS:
	{
		s_snLight.timings = !s_snLight.timings;
		return;
	}
	default:
	{
		break;
	}
	}

	if (info->key == NULL)
	{
		return;
	}

	struct NativeRtLook look;
	NativeRt_GetLook(s_snLight.level, NativeRt_GetNightMode(), &look);

	float *field = SpecialNights_LightField(&look, info);
	const s32 value = SpecialNights_LightRound(*field / info->unit);
	s32 next = value + direction * info->step;

	if (row == SN_LIGHT_ROW_ANGLE)
	{
		next = (next + 360) % 360;
	}
	else if (row == SN_LIGHT_ROW_SHADOWS)
	{
		next = (value == 0) ? 1 : 0;
	}
	else if (row == SN_LIGHT_ROW_HEADLIGHTS)
	{
		next = (value + direction + info->high + 1) % (info->high + 1);
	}
	next = (next < info->low) ? info->low : next;
	next = ((next > info->high) && (row != SN_LIGHT_ROW_ANGLE)) ? info->high : next;

	if (next != value)
	{
		*field = (float)next * info->unit;
		SpecialNights_ChangeLook(&look);
	}
}

internal void SpecialNights_LightRowValue(s32 row, const struct NativeRtLook *look, char *out, s32 outBytes)
{
	static const char *const s_views[NATIVE_RT_VIEW_COUNT] = {"PICTURE", "LIGHT", "COVERAGE", "NORMALS", "BOUNCES"};
	const struct SpecialNightsLightRowInfo *info = &s_snLightRows[row];

	out[0] = 0;
	switch (row)
	{
	case SN_LIGHT_ROW_TIME:
	{
		snprintf(out, (size_t)outBytes, "%s", NativeRt_GetNightMode() ? "NIGHT" : "DAY");
		return;
	}
	case SN_LIGHT_ROW_RT:
	{
		snprintf(out, (size_t)outBytes, "%s", SpecialNights_RayTracingName());
		return;
	}
	case SN_LIGHT_ROW_BOUNCES:
	{
		snprintf(out, (size_t)outBytes, "%d", NativeRt_BounceCount(NativeRt_GetBounceLevel()));
		return;
	}
	case SN_LIGHT_ROW_VIEW:
	{
		snprintf(out, (size_t)outBytes, "%s", s_views[NativeRt_GetView()]);
		return;
	}
	case SN_LIGHT_ROW_TIMINGS:
	{
		snprintf(out, (size_t)outBytes, "%s", s_snLight.timings ? "ON" : "OFF");
		return;
	}
	default:
	{
		break;
	}
	}

	if (info->key == NULL)
	{
		return;
	}

	struct NativeRtLook copy = *look;
	const s32 value = SpecialNights_LightRound(*SpecialNights_LightField(&copy, info) / info->unit);

	if (row == SN_LIGHT_ROW_SHADOWS)
	{
		snprintf(out, (size_t)outBytes, "%s", value ? "ON" : "OFF");
		return;
	}
	if (row == SN_LIGHT_ROW_HEADLIGHTS)
	{
		snprintf(out, (size_t)outBytes, "%s", (value == NATIVE_RT_HEADLIGHTS_OFF) ? "OFF" : ((value == NATIVE_RT_HEADLIGHTS_ON) ? "ON" : "AUTO"));
		return;
	}
	if ((row == SN_LIGHT_ROW_LAMPS) && NativeRt_IsEnabled() && (s_snLight.track == s_snLight.level))
	{
		// How many the finder below has found on this track.
		snprintf(out, (size_t)outBytes, "%d AT %d%%", NativeRt_LampCount(), value);
		return;
	}
	snprintf(out, (size_t)outBytes, (info->unit < 1.0f) ? "%d%%" : "%d", value);
}

internal void SpecialNights_DrawLightPanel(struct GameTracker *gGT)
{
	const s32 side = NativeDisplay_GetSideExtension(512);
	const s32 left = 10 - side;
	const s32 night = NativeRt_GetNightMode();
	u32 *ot = gGT->backBuffer->otMem.uiOT;
	struct NativeRtLook look;
	char text[40];
	RECT rect;
	s32 y = SN_LIGHT_ROW_Y0;
	s32 selectedY = y;

	NativeRt_GetLook(s_snLight.level, night, &look);

	// Text first: within one OT slot, later primitives are drawn underneath.
	SpecialNights_LightLevelName(s_snLight.level, text, sizeof(text));
	text[17] = 0;
	DecalFont_DrawLine((text[0] != 0) ? text : "LIGHTING", (s16)(left + SN_LIGHT_PANEL_W / 2), SN_LIGHT_PANEL_Y + 7, FONT_SMALL, JUSTIFY_CENTER | WHITE);

	// One more row than the selected one stays in view.
	s32 top = s_snLight.topRow;
	top = (s_snLight.row - 1 < top) ? s_snLight.row - 1 : top;
	top = (s_snLight.row + 2 > top + SN_LIGHT_ROWS_SHOWN) ? s_snLight.row + 2 - SN_LIGHT_ROWS_SHOWN : top;
	top = (top > SN_LIGHT_ROW_COUNT - SN_LIGHT_ROWS_SHOWN) ? SN_LIGHT_ROW_COUNT - SN_LIGHT_ROWS_SHOWN : top;
	top = (top < 0) ? 0 : top;
	s_snLight.topRow = top;

	for (s32 row = top; (row < SN_LIGHT_ROW_COUNT) && (row < top + SN_LIGHT_ROWS_SHOWN); row++)
	{
		const struct SpecialNightsLightRowInfo *info = &s_snLightRows[row];

		y += (row > top) ? info->gap : 0;
		if (row == s_snLight.row)
		{
			selectedY = y;
		}
		SpecialNights_LightRowValue(row, &look, text, sizeof(text));
		DecalFont_DrawLine((char *)(night ? info->night : info->day), (s16)(left + 9), (s16)y, FONT_SMALL,
		                   SpecialNights_IsLightAction(row) ? PERIWINKLE : ORANGE);
		DecalFont_DrawLine(text, (s16)(left + SN_LIGHT_PANEL_W - 9), (s16)y, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
		y += SN_LIGHT_ROW_STEP;
	}

	y += 4;
	if (s_snLight.saveFailed)
	{
		DecalFont_DrawLine("COULD NOT SAVE", (s16)(left + 9), (s16)y, FONT_SMALL, RED);
	}
	else if (!NativeRt_IsEnabled())
	{
		DecalFont_DrawLine("NEEDS RAY TRACING", (s16)(left + 9), (s16)y, FONT_SMALL, RED);
	}
	else
	{
		DecalFont_DrawLine("^ SAVE", (s16)(left + 9), (s16)y, FONT_SMALL, WHITE);
		DecalFont_DrawLine("[ HIDE", (s16)(left + SN_LIGHT_PANEL_W - 9), (s16)y, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
	}
	y += SN_LIGHT_ROW_STEP + 5;

	// Where the shown part of the list is.
	rect.w = 2;
	rect.x = (s16)(left + SN_LIGHT_PANEL_W - 6);
	rect.y = (s16)(SN_LIGHT_ROW_Y0 + (top * SN_LIGHT_ROWS_SHOWN * SN_LIGHT_ROW_STEP) / SN_LIGHT_ROW_COUNT);
	rect.h = (SN_LIGHT_ROWS_SHOWN * SN_LIGHT_ROWS_SHOWN * SN_LIGHT_ROW_STEP) / SN_LIGHT_ROW_COUNT;
	CTR_Box_DrawSolidBox(&rect, &GAME_MENU_HIGHLIGHT, ot, &gGT->backBuffer->primMem);

	DecalFont_DrawLine((side > 0) ? "FLY: STICKS OR WASD" : "STICKS FLY", (s16)(502 + side), 200, FONT_SMALL, JUSTIFY_RIGHT | WHITE);

	rect.x = (s16)(left + 5);
	rect.y = (s16)(selectedY - 1);
	rect.w = SN_LIGHT_PANEL_W - 10;
	rect.h = SN_LIGHT_ROW_STEP;
	CTR_Box_DrawClearBox(&rect, &GAME_MENU_HIGHLIGHT, TRANS_50_DECAL, ot, &gGT->backBuffer->primMem);

	rect.x = (s16)left;
	rect.y = SN_LIGHT_PANEL_Y;
	rect.w = SN_LIGHT_PANEL_W;
	rect.h = (s16)(y - SN_LIGHT_PANEL_Y);
	RECTMENU_DrawInnerRect(&rect, 4, ot);
}

// Milliseconds: how long frames take and the longest of late, what the game and
// the graphics card need for one, and the card's part of it by pass.
internal void SpecialNights_DrawTimings(void)
{
	const s16 x = (s16)(502 + NativeDisplay_GetSideExtension(512));
	struct NativeRtTimings t;
	char lines[5][32];
	s32 count = 2;

	NativeRt_GetTimings(&t);
	snprintf(lines[0], sizeof(lines[0]), "FRAME %.1f WORST %.0f", (f64)t.frame, (f64)t.worst);
	snprintf(lines[1], sizeof(lines[1]), "GAME %.1f LATE %d", (f64)t.work, t.late);
	if (NativeRt_IsEnabled())
	{
		snprintf(lines[2], sizeof(lines[2]), "CARD ? DETAIL %d/%d", t.step, t.steps);
		count = 3;
		if (t.haveGpu)
		{
			snprintf(lines[2], sizeof(lines[2]), "CARD %.1f DETAIL %d/%d", (f64)t.gpu, t.step, t.steps);
			snprintf(lines[3], sizeof(lines[3]), "SHADOW %.1f BOUNCE %.1f", (f64)t.direct, (f64)t.bounce);
			snprintf(lines[4], sizeof(lines[4]), "PICTURE %.1f MIX %.1f", (f64)t.picture, (f64)(t.filter + t.composite));
			count = 5;
		}
	}
	for (s32 i = 0; i < count; i++)
	{
		DecalFont_DrawLine(lines[i], x, (s16)(SN_LIGHT_TIMINGS_Y + i * SN_LIGHT_ROW_STEP), FONT_SMALL, JUSTIFY_RIGHT | ((i < 3) ? WHITE : ORANGE));
	}
}

b32 SpecialNights_TimingsShown(void)
{
	return s_snLight.timings;
}

void SpecialNights_ShowTimings(b32 on)
{
	s_snLight.timings = on;
}

// The buttons as they are. The game's own state turns the left stick into
// directions, and here that stick flies.
internal u32 SpecialNights_RawButtons(struct GameTracker *gGT)
{
	u32 buttons = 0;

	for (s32 i = 0; (i < gGT->numPlyrCurrGame) && (i < 4); i++)
	{
		const struct ControllerPacket *packet = GAMEPADS->gamepad[i].ptrControllerPacket;

		if ((packet != NULL) && (packet->plugged == PLUGGED))
		{
			buttons |= (u32)((packet->input.low << 8) | packet->input.high) ^ 0xffffu;
		}
	}
	return buttons;
}

internal void SpecialNights_LightPanelInput(struct GameTracker *gGT, float seconds)
{
	const u32 directions = RAW_BTN_UP | RAW_BTN_DOWN | RAW_BTN_LEFT | RAW_BTN_RIGHT;
	u32 pressed = s_snLight.tapped;

	if ((s_snLight.held & directions) == 0)
	{
		s_snLight.repeat = 0.0f;
	}
	else if ((s_snLight.tapped & directions) != 0)
	{
		s_snLight.repeat = SN_LIGHT_REPEAT_FIRST;
	}
	else
	{
		s_snLight.repeat -= seconds;
		// On and off rows only change per press.
		if ((s_snLight.repeat <= 0.0f) && (s_snLight.row != SN_LIGHT_ROW_TIME) && (s_snLight.row != SN_LIGHT_ROW_RT) &&
		    (s_snLight.row != SN_LIGHT_ROW_SHADOWS) && (s_snLight.row != SN_LIGHT_ROW_HEADLIGHTS) && (s_snLight.row != SN_LIGHT_ROW_TIMINGS))
		{
			pressed |= s_snLight.held & directions;
			s_snLight.repeat = SN_LIGHT_REPEAT_NEXT;
		}
	}

	if ((s_snLight.tapped & RAW_BTN_SQUARE) != 0)
	{
		s_snLight.panelHidden = !s_snLight.panelHidden;
		return;
	}
	if ((s_snLight.tapped & RAW_BTN_SELECT) != 0)
	{
		SpecialNights_FlyStop(gGT);
	}
	if (s_snLight.panelHidden)
	{
		// The first press brings the panel back.
		s_snLight.panelHidden = (s_snLight.tapped & (directions | RAW_BTN_CROSS | RAW_BTN_CIRCLE)) == 0;
		return;
	}

	if ((pressed & (RAW_BTN_UP | RAW_BTN_DOWN)) != 0)
	{
		const s32 move = (pressed & RAW_BTN_UP) ? -1 : 1;

		s_snLight.row = (s_snLight.row + move + SN_LIGHT_ROW_COUNT) % SN_LIGHT_ROW_COUNT;
		OtherFX_Play(0, 1);
	}
	else if ((pressed & (RAW_BTN_LEFT | RAW_BTN_RIGHT)) != 0)
	{
		SpecialNights_StepLightRow(s_snLight.row, (pressed & RAW_BTN_LEFT) ? -1 : 1);
	}
	else if ((pressed & (RAW_BTN_CROSS | RAW_BTN_CIRCLE)) != 0)
	{
		if (SpecialNights_IsLightAction(s_snLight.row))
		{
			SpecialNights_LightAction(gGT, s_snLight.row);
		}
		else
		{
			SpecialNights_StepLightRow(s_snLight.row, 1);
		}
	}
}

// ---------------------------------------------------------------------------
// Hooks

void SpecialNights_RequestLighting(void)
{
	s_snLight.requested = true;
}

b32 SpecialNights_LightingIsOpen(void)
{
	return s_snLight.state != SN_LIGHT_CLOSED;
}

s32 SpecialNights_LightingRowString(void)
{
	if ((GAME_LANGUAGE_STRINGS != NULL) && (GAME_LANGUAGE_STRING_COUNT > SN_LIGHT_LNG_ROW))
	{
		GAME_LANGUAGE_STRINGS[SN_LIGHT_LNG_ROW] = "LIGHTING";
	}
	return SN_LIGHT_LNG_ROW;
}

b32 SpecialNights_IsLightingRow(s32 stringIndex)
{
	return stringIndex == SN_LIGHT_LNG_ROW;
}

void SpecialNights_OpenLightingFromMenu(void)
{
	SpecialNights_OpenLighting(GAME_TRACKER);
}

// Once per frame, between reading the menus' input and drawing them; the
// frame's cameras are not in use yet. True: the menus wait this frame.
b32 SpecialNights_LightingFrame(struct GameTracker *gGT)
{
	const b32 requested = s_snLight.requested;
	const u32 buttons = SpecialNights_RawButtons(gGT);
	struct PlatformFlyInput input;

	s_snLight.requested = false;
	s_snLight.tapped = buttons & ~s_snLight.held;
	s_snLight.held = buttons;

	if (!s_snLight.loaded)
	{
		s_snLight.loaded = true;
		SpecialNights_LoadLighting();
	}

	if ((s_snLight.state != SN_LIGHT_CLOSED) && ((s_snLight.level != SlopCup_LevelID(gGT->levelID)) || (sdata->Loading.stage != LOAD_IDLE)))
	{
		// The level went away under the editor.
		SpecialNights_SaveLighting();
		s_snLight.state = SN_LIGHT_CLOSED;
		s_snLight.flying = false;
		s_snLight.numHidden = 0;
		Platform_ReadFlyInput(&input, false);
	}
	if (s_snLight.level != SlopCup_LevelID(gGT->levelID))
	{
		s_snLight.level = SlopCup_LevelID(gGT->levelID);
		s_snLight.track = s_snLight.level;
		SpecialNights_ApplyLooks();
	}
	if (sdata->Loading.stage == LOAD_IDLE)
	{
		SpecialNights_DrawScreenshotNote();
	}
	// Not over a pause menu: its backdrop has them already.
	if (s_snLight.timings && (sdata->Loading.stage == LOAD_IDLE) && ((s_snLight.state == SN_LIGHT_OPEN) || ((gGT->gameMode1 & PAUSE_ALL) == 0)))
	{
		SpecialNights_DrawTimings();
	}

	switch (s_snLight.state)
	{
	case SN_LIGHT_CLOSED:
	{
		if ((sdata->Loading.stage == LOAD_IDLE) && (gGT->level1 != NULL) && !SpecialNights_OnStage())
		{
			if (requested)
			{
				SpecialNights_OpenAnywhere(gGT);
			}
			else if (((s_snLight.tapped & RAW_BTN_SELECT) != 0) && SpecialNights_OnTitleMenu(gGT))
			{
				SpecialNights_OpenLighting(gGT);
			}
		}
		return s_snLight.state != SN_LIGHT_CLOSED;
	}
	case SN_LIGHT_CLEAN:
	{
		ElimBG_Activate(gGT);
		s_snLight.state = SN_LIGHT_RECAPTURE;
		return true;
	}
	case SN_LIGHT_RECAPTURE:
	{
		RECTMENU_ClearInput();
		s_snLight.state = SN_LIGHT_CLOSED;
		return false;
	}
	default:
	{
		break;
	}
	}

	if (requested || ((s_snLight.tapped & (RAW_BTN_TRIANGLE | RAW_BTN_START)) != 0))
	{
		SpecialNights_CloseLighting(gGT);
		if (s_snLight.state != SN_LIGHT_OPEN)
		{
			Platform_ReadFlyInput(&input, false);
			return true;
		}
	}

	Platform_ReadFlyInput(&input, true);
	if (s_snLight.overPause)
	{
		SpecialNights_HideHudModels(gGT);
	}
	SpecialNights_LightPanelInput(gGT, input.seconds);
	SpecialNights_Fly(gGT, &input);
	if (!s_snLight.panelHidden)
	{
		SpecialNights_DrawLightPanel(gGT);
	}
	return true;
}

#endif
