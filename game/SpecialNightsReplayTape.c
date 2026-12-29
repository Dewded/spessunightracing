#include <common.h>

// Special Nights replays, part 1: the tape (native builds only).
//
// A replay is not the race driven again. Every frame of a race, what there was to
// see is written down: karts, items, characters, smoke. So a replay can be looked
// at from anywhere, in slow motion and backwards, and it stays right whatever
// changes in the game's physics or its luck.
//
// One frame is a SpecialNightsWorld of a fixed layout. The tape keeps, per frame,
// only what differs from the frame before (exclusive or, zeros left out), plus a
// whole world every SN_TAPE_KEY_FRAMES frames to start from. A minute of racing
// with eight karts takes about 2 MB.
//
// Models and pictures are written down by their numbers. Nothing of the game's own
// data gets onto a tape, nor into the files made of them.

#if defined(CTR_NATIVE)

#include <stdlib.h>
#include <string.h>

#define SN_WORLD_THINGS    176 // as many as a race has (MainInit_JitPoolsNew)
#define SN_WORLD_PARTICLES 128
#define SN_WORLD_KARTS     8
#define SN_TAPE_KEY_FRAMES 128
#define SN_TAPE_MAX_FRAMES (30 * 60 * 20) // twenty minutes
#define SN_TAPE_FIRST      (12 << 20)     // bytes, for some four minutes of four players

// Where a thing's model comes from.
enum SpecialNightsModelKind
{
	SN_MODEL_NONE,
	SN_MODEL_NUMBER,    // the game's table of models
	SN_MODEL_KART,      // the kart of driver n
	SN_MODEL_BLUE,      // a blue exhaust flame
	SN_MODEL_LEVEL,     // the level's own list
	SN_MODEL_SLOP_CAST, // a character of a Slop Cup track
};

struct SpecialNightsWorldKart
{
	u32 actions;
	u32 tireColor;
	s32 pos[3]; // << 8
	s32 ground;
	s32 toFinish;
	s16 rot[4];
	s16 normal[4];
	s16 wheelSize, wheelTurn;
	s16 hazard, invisible;
	s16 invincible, speed;
	u8 there, state, place, lap;
	u8 item, items, wumpa, thing; // thing: of its body, +1
	u8 flame[2];                  // things, +1
	u8 flameSize, pad;
	u32 skidOn, skidAt;
	u32 skid[sizeof(((struct Driver *)0)->skidmarks) / 4];
};

#define SN_OWNER_SHOW 0xff

struct SpecialNightsWorldThing
{
	u8 kind; // SpecialNightsModelKind
	u8 model;
	u8 family; // things that belong together have the same one
	u8 def;    // of the level's list, +1
	s16 scale[3];
	s16 alpha;
	u32 color;
	u32 flags;
	s16 turn[3][3];
	u8 bias[2];
	s32 pos[3];
	u8 anim;
	s8 spec;
	s16 frame;
	s16 split;
	u8 owner; // who fired or dropped it, +1; SN_OWNER_SHOW: it only looks like that
	u8 pad;
	u32 reflection;
	u32 normal;
};

struct SpecialNightsWorldParticle
{
	u8 list;  // 0 none, 1 ordinary, 2 shimmering air
	u8 group; // of pictures, +1
	s8 viewer;
	u8 owner; // thing, +1
	u16 colorFlags, axisFlags;
	s16 life;
	s16 farthest;
	s8 order;
	u8 pad[3];
	u32 lineColor;
	s32 axis[len(((struct Particle *)0)->axis)];
};

struct SpecialNightsWorld
{
	s32 timer;
	s32 clock; // ticks since the lights went out
	s32 lights;
	s16 door;    // of the Slop Cup track
	s16 weather; // and there
	s16 frozen;
	s16 pad;
	struct SpecialNightsWorldKart kart[SN_WORLD_KARTS];
	struct SpecialNightsWorldThing thing[SN_WORLD_THINGS];
	struct SpecialNightsWorldParticle particle[SN_WORLD_PARTICLES];
};

#define SN_WORLD_WORDS ((s32)(sizeof(struct SpecialNightsWorld) / 4))
typedef char SpecialNightsWorldIsWords[((sizeof(struct SpecialNightsWorld) % 4) == 0) ? 1 : -1];

// What happened, for finding the good parts.
enum SpecialNightsTapeEventKind
{
	SN_EVENT_HIT,    // who, by whom (8: nobody), with what
	SN_EVENT_FALL,   // who; value: how deep
	SN_EVENT_PASS,   // who, whom
	SN_EVENT_LAP,    // who; value: laps done
	SN_EVENT_FINISH, // who; value: ticks into the frame when the line was crossed
	SN_EVENT_CRASH,  // who; spun out or stopped without a hit that was counted
	SN_EVENT_SOUND,  // value: which one, place: where
	SN_EVENT_FIRE,   // who; value: turbos in a row by now, 0: the fire went out; with: which fire; place: SN_FIRE_*
};

// In the place of SN_EVENT_FIRE: what there was a frame before.
#define SN_FIRE_WAS  0 // turbos in a row
#define SN_FIRE_LEFT 1 // ticks it would have burnt on
#define SN_FIRE_HELD 2 // tenths of a second for which it burnt

struct SpecialNightsTapeEvent
{
	s32 frame;
	u8 kind, who, by, with;
	s32 value;
	s16 place[3], pad;
};

struct SpecialNightsTapeInfo
{
	s32 level; // SLOP_LEVEL_ID and up for a Slop Cup track
	s32 humans, karts, laps;
	s32 cup;     // -1: none
	s32 cupRace; // from 0
	s32 fast;    // engine class
	s32 bots;    // a bit for every player's kart that nobody held
	s64 when;    // seconds since 1970
	s16 character[SN_WORLD_KARTS];
	char name[SN_WORLD_KARTS][24];
	u8 finalPlace[SN_WORLD_KARTS];  // from 0
	s32 finishTime[SN_WORLD_KARTS]; // ticks, 0: never got there
};

// Where a kart was in a frame, for the cameras and for finding the good parts.
struct SpecialNightsPathPoint
{
	s16 pos[3];
	s16 yaw;
	u8 place, state;
	u8 flags; // SN_PATH_*
	u8 lap;
};

#define SN_PATH_THERE    1
#define SN_PATH_ON_ROAD  2
#define SN_PATH_FINISHED 4
#define SN_PATH_SHIELD   8  // a bubble around the kart
#define SN_PATH_HUNTED   16 // a rocket is after it
#define SN_PATH_MASK     32 // Aku Aku or Uka Uka is with it

struct SpecialNightsMoment; // SpecialNightsReplayMoments.c
struct SpecialNightsFlight; // SpecialNightsReplayFlights.c

struct SpecialNightsTape
{
	struct SpecialNightsTapeInfo info;
	u8 *bytes;
	u32 used, room;
	u32 *start; // of each frame in bytes
	s32 frames, frameRoom;
	struct SpecialNightsWorld *key;
	s32 keys, keyRoom;
	struct SpecialNightsTapeEvent *event;
	s32 events, eventRoom;
	b32 broken;                          // out of memory
	struct SpecialNightsPathPoint *path; // [frame * SN_WORLD_KARTS + kart], once somebody asked
	struct SpecialNightsFlight *flight;  // what was fired and dropped, looked up with the paths
	s32 flights, flightRoom;
	s16 flying[SN_WORLD_THINGS]; // meanwhile: the flight of each thing, +1
	struct SpecialNightsMoment *moment;
	s32 moments;
	b32 keep; // on disk for good
	char file[32];
	struct SpecialNightsWorld last;
};

// A frame is packed word by word, whatever is in it.
typedef u32 SpecialNightsWord CTR_MAY_ALIAS;

// The memory, or a bigger one with the same in it. NULL: there is none, and the old one stays.
internal void *SpecialNights_Grow(void *memory, s32 *room, s32 wanted, size_t each)
{
	if (wanted <= *room)
	{
		return memory;
	}
	const s32 bigger = (wanted > (*room * 2)) ? wanted : (*room * 2);
	void *moved = realloc(memory, (size_t)bigger * each);
	if (moved != NULL)
	{
		*room = bigger;
	}
	return moved;
}

internal void SpecialNights_TapeForgetFinds(struct SpecialNightsTape *t)
{
	free(t->path);
	free(t->flight);
	free(t->moment);
	t->path = NULL;
	t->flight = NULL;
	t->flights = 0;
	t->flightRoom = 0;
	t->moment = NULL;
	t->moments = 0;
}

internal void SpecialNights_FileFinish(const struct SpecialNightsTape *t);
internal void SpecialNights_FollowFlights(struct SpecialNightsTape *t, s32 frame, const struct SpecialNightsWorld *w);

internal void SpecialNights_TapeEmpty(struct SpecialNightsTape *t)
{
	SpecialNights_FileFinish(t);
	SpecialNights_TapeForgetFinds(t);
	t->keep = false;
	t->file[0] = 0;
	t->used = 0;
	t->frames = 0;
	t->keys = 0;
	t->events = 0;
	t->broken = false;
	memset(&t->info, 0, sizeof(t->info));
	memset(&t->last, 0, sizeof(t->last));
}

// To grow is to copy all there is, which is no work for the middle of a race.
internal void SpecialNights_TapeReserve(struct SpecialNightsTape *t)
{
	const s32 frames = 30 * 60 * 5, keys = frames / SN_TAPE_KEY_FRAMES + 1;
	if (t->room < SN_TAPE_FIRST)
	{
		u8 *bytes = (u8 *)realloc(t->bytes, SN_TAPE_FIRST);
		t->bytes = (bytes != NULL) ? bytes : t->bytes;
		t->room = (bytes != NULL) ? SN_TAPE_FIRST : t->room;
	}
	u32 *start = (u32 *)SpecialNights_Grow(t->start, &t->frameRoom, frames, sizeof(*start));
	t->start = (start != NULL) ? start : t->start;
	struct SpecialNightsWorld *key = (struct SpecialNightsWorld *)SpecialNights_Grow(t->key, &t->keyRoom, keys, sizeof(*key));
	t->key = (key != NULL) ? key : t->key;
}

internal struct SpecialNightsTape *SpecialNights_TapeNew(void)
{
	return (struct SpecialNightsTape *)calloc(1, sizeof(struct SpecialNightsTape));
}

internal void SpecialNights_TapeFree(struct SpecialNightsTape *t)
{
	if (t != NULL)
	{
		SpecialNights_FileFinish(t);
		SpecialNights_TapeForgetFinds(t);
		free(t->bytes);
		free(t->start);
		free(t->key);
		free(t->event);
		free(t);
	}
}

// ------------------------------------------------------------------ packing

// At most this many bytes for a frame: skips and counts, and four bytes a word.
#define SN_FRAME_MOST ((u32)(SN_WORLD_WORDS * 6 + 16))

// Runs of changed words: how many unchanged ones come first, how many changed ones
// follow (1 to 255), which of their bytes changed (four bits each), those bytes.
internal u8 *SpecialNights_PackFrame(u8 *out, const SpecialNightsWord *now, const SpecialNightsWord *before)
{
	s32 at = 0;
	s32 done = 0;
	for (;;)
	{
		while ((at < SN_WORLD_WORDS) && (now[at] == before[at]))
		{
			at++;
		}
		if (at >= SN_WORLD_WORDS)
		{
			break;
		}
		s32 end = at + 1;
		while ((end < SN_WORLD_WORDS) && (end - at < 255) && (now[end] != before[end]))
		{
			end++;
		}
		u32 skip = (u32)(at - done);
		for (; skip >= 0x80; skip >>= 7)
		{
			*out++ = (u8)(skip | 0x80);
		}
		*out++ = (u8)skip;
		*out++ = (u8)(end - at);
		u8 *masks = out;
		out += (end - at + 1) / 2;
		memset(masks, 0, (size_t)(out - masks));
		for (s32 i = at; i < end; i++)
		{
			const u32 change = now[i] ^ before[i];
			for (s32 b = 0; b < 4; b++)
			{
				const u8 part = (u8)(change >> (b * 8));
				if (part != 0)
				{
					masks[(i - at) >> 1] |= (u8)(1 << (b + (((i - at) & 1) * 4)));
					*out++ = part;
				}
			}
		}
		at = done = end;
	}
	*out++ = 0; // skip nothing, change nothing: the end
	*out++ = 0;
	return out;
}

// Works in both directions: it takes a frame to the next, and the next one back.
internal b32 SpecialNights_UnpackFrame(SpecialNightsWord *world, const u8 *in, const u8 *stop)
{
	s32 at = 0;
	for (;;)
	{
		u32 skip = 0;
		s32 shift = 0;
		do
		{
			if ((in >= stop) || (shift > 21))
			{
				return false;
			}
			skip |= (u32)(*in & 0x7f) << shift;
			shift += 7;
		} while ((*in++ & 0x80) != 0);
		if (in >= stop)
		{
			return false;
		}
		const s32 count = *in++;
		if (count == 0)
		{
			return true;
		}
		at += (s32)skip;
		const u8 *masks = in;
		in += (count + 1) / 2;
		if ((at + count > SN_WORLD_WORDS) || (in > stop))
		{
			return false;
		}
		for (s32 i = 0; i < count; i++)
		{
			const s32 mask = masks[i >> 1] >> ((i & 1) * 4);
			for (s32 b = 0; b < 4; b++)
			{
				if ((mask & (1 << b)) != 0)
				{
					if (in >= stop)
					{
						return false;
					}
					world[at + i] ^= (u32)*in++ << (b * 8);
				}
			}
		}
		at += count;
	}
}

// How long a packed frame is. 0: it doesn't end before `stop`.
internal u32 SpecialNights_FrameBytes(const u8 *in, const u8 *stop)
{
	const u8 *from = in;
	for (;;)
	{
		while ((in < stop) && ((*in & 0x80) != 0))
		{
			in++;
		}
		if (stop - in < 2)
		{
			return 0;
		}
		in++;
		const s32 count = *in++;
		if (count == 0)
		{
			return (u32)(in - from);
		}
		const u8 *masks = in;
		if (stop - in < (count + 1) / 2)
		{
			return 0;
		}
		in += (count + 1) / 2;
		for (s32 i = 0; i < (count + 1) / 2; i++)
		{
			for (s32 bits = masks[i]; bits != 0; bits &= bits - 1)
			{
				in++;
			}
		}
	}
}

// ------------------------------------------------------------------- writing

internal b32 SpecialNights_TapeKey(struct SpecialNightsTape *t, const struct SpecialNightsWorld *world)
{
	struct SpecialNightsWorld *key = (struct SpecialNightsWorld *)SpecialNights_Grow(t->key, &t->keyRoom, t->keys + 1, sizeof(*key));
	if (key == NULL)
	{
		return false;
	}
	t->key = key;
	t->key[t->keys++] = *world;
	return true;
}

internal b32 SpecialNights_TapeWrite(struct SpecialNightsTape *t, const struct SpecialNightsWorld *world)
{
	if (t->broken || (t->frames >= SN_TAPE_MAX_FRAMES))
	{
		return false;
	}
	s32 room = (s32)t->room;
	u8 *bytes = (u8 *)SpecialNights_Grow(t->bytes, &room, (s32)(t->used + SN_FRAME_MOST), 1);
	u32 *start = (u32 *)SpecialNights_Grow(t->start, &t->frameRoom, t->frames + 2, sizeof(*start));
	t->bytes = (bytes != NULL) ? bytes : t->bytes;
	t->start = (start != NULL) ? start : t->start;
	const b32 fits = (bytes != NULL) && (start != NULL) && (((t->frames % SN_TAPE_KEY_FRAMES) != 0) || SpecialNights_TapeKey(t, world));
	t->room = (u32)room;
	if (!fits)
	{
		Platform_LogError("[Special Nights] Out of memory for the replay\n");
		t->broken = true;
		return false;
	}
	t->start[t->frames] = t->used;
	t->used = (u32)(SpecialNights_PackFrame(t->bytes + t->used, (const SpecialNightsWord *)world, (const SpecialNightsWord *)&t->last) - t->bytes);
	t->frames++;
	t->start[t->frames] = t->used;
	t->last = *world;
	return true;
}

internal void SpecialNights_TapeEvent(struct SpecialNightsTape *t, struct SpecialNightsTapeEvent event)
{
	struct SpecialNightsTapeEvent *room =
	    t->broken ? NULL : (struct SpecialNightsTapeEvent *)SpecialNights_Grow(t->event, &t->eventRoom, t->events + 1, sizeof(*room));
	if (room != NULL)
	{
		t->event = room;
		t->event[t->events++] = event;
	}
}

// ------------------------------------------------------------------- reading

struct SpecialNightsTapeHead
{
	const struct SpecialNightsTape *tape;
	s32 frame; // that `world` shows, -1: none yet
	struct SpecialNightsWorld world;
};

internal b32 SpecialNights_TapeStep(struct SpecialNightsTapeHead *h, s32 frame)
{
	const struct SpecialNightsTape *t = h->tape;
	return SpecialNights_UnpackFrame((SpecialNightsWord *)&h->world, t->bytes + t->start[frame], t->bytes + t->start[frame + 1]);
}

internal b32 SpecialNights_TapeSeek(struct SpecialNightsTapeHead *h, const struct SpecialNightsTape *t, s32 frame)
{
	if ((t == NULL) || (t->frames <= 0))
	{
		return false;
	}
	frame = (frame < 0) ? 0 : ((frame >= t->frames) ? (t->frames - 1) : frame);
	const s32 way = frame - h->frame;
	const s32 key = frame / SN_TAPE_KEY_FRAMES;
	if ((h->tape != t) || (h->frame < 0) || (way > SN_TAPE_KEY_FRAMES / 2) || (way < -SN_TAPE_KEY_FRAMES / 2))
	{
		h->tape = t;
		h->world = t->key[key];
		h->frame = key * SN_TAPE_KEY_FRAMES;
	}
	while (h->frame < frame)
	{
		if (!SpecialNights_TapeStep(h, h->frame + 1))
		{
			h->frame = -1;
			return false;
		}
		h->frame++;
	}
	while (h->frame > frame)
	{
		if (!SpecialNights_TapeStep(h, h->frame))
		{
			h->frame = -1;
			return false;
		}
		h->frame--;
	}
	return true;
}

internal const struct SpecialNightsPathPoint *SpecialNights_PathAt(const struct SpecialNightsTape *t, s32 frame, s32 kart)
{
	frame = (frame < 0) ? 0 : ((frame >= t->frames) ? (t->frames - 1) : frame);
	return &t->path[frame * SN_WORLD_KARTS + kart];
}

// Takes the whole tape once; a few hundredths of a second for a long race.
internal b32 SpecialNights_TapePaths(struct SpecialNightsTape *t)
{
	if (t->path != NULL)
	{
		return true;
	}
	if (t->frames <= 0)
	{
		return false;
	}
	struct SpecialNightsTapeHead *head = (struct SpecialNightsTapeHead *)calloc(1, sizeof(*head));
	t->path = (struct SpecialNightsPathPoint *)calloc((size_t)t->frames * SN_WORLD_KARTS, sizeof(*t->path));
	b32 fine = (head != NULL) && (t->path != NULL);
	memset(t->flying, 0, sizeof(t->flying));
	if (head != NULL)
	{
		head->frame = -1;
	}
	for (s32 f = 0; fine && (f < t->frames); f++)
	{
		fine = SpecialNights_TapeSeek(head, t, f);
		for (s32 i = 0; fine && (i < SN_WORLD_KARTS); i++)
		{
			const struct SpecialNightsWorldKart *k = &head->world.kart[i];
			struct SpecialNightsPathPoint *p = &t->path[f * SN_WORLD_KARTS + i];
			if (!k->there)
			{
				continue;
			}
			for (s32 a = 0; a < 3; a++)
			{
				p->pos[a] = (s16)(k->pos[a] >> 8);
			}
			p->yaw = k->rot[1];
			p->place = (k->place < SN_WORLD_KARTS) ? k->place : (SN_WORLD_KARTS - 1);
			p->state = k->state;
			p->lap = k->lap;
			p->flags = SN_PATH_THERE;
			p->flags |= ((k->actions & ACTION_TOUCH_GROUND) != 0) ? SN_PATH_ON_ROAD : 0;
			p->flags |= ((k->actions & ACTION_RACE_FINISHED) != 0) ? SN_PATH_FINISHED : 0;
			p->flags |= ((k->actions & ACTION_TRACKER_TARGETED) != 0) ? SN_PATH_HUNTED : 0;
			p->flags |= ((k->actions & ACTION_MASK_WEAPON) != 0) ? SN_PATH_MASK : 0;
		}
		if (fine)
		{
			SpecialNights_FollowFlights(t, f, &head->world);
		}
	}
	free(head);
	if (!fine)
	{
		SpecialNights_TapeForgetFinds(t);
	}
	return fine;
}

// --------------------------------------------------------------- taking it down

// A model's number. Looking it up takes a while, and a race has only so many.
internal u16 SpecialNights_ModelNumber(struct GameTracker *gGT, const struct Model *model)
{
	for (s32 i = 0; i < (s32)len(gGT->modelPtr); i++)
	{
		if (gGT->modelPtr[i] == model)
		{
			return (u16)(SN_MODEL_NUMBER | (i << 8));
		}
	}
	const s32 blue = SpecialNights_BlueFlameNumber(model);
	if (blue >= 0)
	{
		return (u16)(SN_MODEL_BLUE | (blue << 8));
	}
	const s32 cast = SlopCup_CastModelNumber(model);
	if (cast >= 0)
	{
		return (u16)(SN_MODEL_SLOP_CAST | (cast << 8));
	}
	if ((gGT->level1 != NULL) && (gGT->level1->ptrModelsPtrArray != NULL))
	{
		for (s32 i = 0; (i < (s32)gGT->level1->numModels) && (i < 256); i++)
		{
			if (gGT->level1->ptrModelsPtrArray[i] == model)
			{
				return (u16)(SN_MODEL_LEVEL | (i << 8));
			}
		}
	}
	return SN_MODEL_NONE;
}

#define SN_MODEL_MEMORY 256

global_variable struct
{
	const struct Model *model[SN_MODEL_MEMORY];
	u16 number[SN_MODEL_MEMORY];
} s_snModelMemory;

internal void SpecialNights_ForgetModels(void)
{
	memset(&s_snModelMemory, 0, sizeof(s_snModelMemory));
}

internal u16 SpecialNights_FastModelNumber(struct GameTracker *gGT, const struct Model *model)
{
	const u32 slot = ((u32)(size_t)model >> 3) % SN_MODEL_MEMORY;
	if (s_snModelMemory.model[slot] != model)
	{
		s_snModelMemory.model[slot] = model;
		s_snModelMemory.number[slot] = SpecialNights_ModelNumber(gGT, model);
	}
	return s_snModelMemory.number[slot];
}

internal u8 SpecialNights_ThingSlot(struct GameTracker *gGT, const struct Instance *inst)
{
	const struct JitPool *pool = &gGT->JitPools.instance;
	const u32 off = (u32)((const u8 *)inst - (const u8 *)pool->ptrPoolData);
	const u32 slot = off / pool->itemSize;
	return ((inst != NULL) && (off < (u32)pool->poolSize) && (slot < SN_WORLD_THINGS)) ? (u8)(slot + 1) : 0;
}

// Whose rocket or crate it is, +1. 0: nobody's, or something else altogether. What is
// dropped has a twin that hangs on behind the kart for a moment; that one hits nobody.
internal u8 SpecialNights_WeaponOwner(const struct GameTracker *gGT, const struct Instance *inst)
{
	const void *object = (inst->thread != NULL) ? inst->thread->object : NULL;
	const struct Instance *from = NULL;
	if ((object == NULL) || (inst->instDef != NULL) || (inst->thread->inst != inst))
	{
		return 0;
	}
	if (inst->thread->funcThTick == RB_Follower_ThTick)
	{
		return SN_OWNER_SHOW;
	}
	switch (inst->model->id)
	{
	case DYNAMIC_ROCKET:
	case DYNAMIC_BOMB:
	case DYNAMIC_WARPBALL:
		from = ((const struct TrackerWeapon *)object)->instParent;
		break;
	case STATIC_BEAKER_RED:
	case STATIC_BEAKER_GREEN:
	case STATIC_CRATE_TNT:
	case PU_EXPLOSIVE_CRATE:
		from = ((const struct MineWeapon *)object)->instParent;
		break;
	default:
		break;
	}
	for (s32 i = 0; (from != NULL) && (i < SN_WORLD_KARTS); i++)
	{
		if ((gGT->drivers[i] != NULL) && (gGT->drivers[i]->instSelf == from))
		{
			return (u8)(i + 1);
		}
	}
	return 0;
}

internal void SpecialNights_TakeThing(struct GameTracker *gGT, struct SpecialNightsWorld *w, const struct Instance *inst, s32 def)
{
	const s32 slot = SpecialNights_ThingSlot(gGT, inst) - 1;
	if ((slot < 0) || (inst->model == NULL) || ((inst->flags & SCREENSPACE_INSTANCE) != 0) || (inst->idpp[0].pushBuffer == &gGT->pushBuffer_UI))
	{
		return;
	}
	struct SpecialNightsWorldThing *o = &w->thing[slot];
	u16 number = SpecialNights_FastModelNumber(gGT, inst->model);
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if ((gGT->drivers[i] != NULL) && (gGT->drivers[i]->instSelf == inst))
		{
			number = (u16)(SN_MODEL_KART | (i << 8));
		}
	}
	if ((number & 0xff) == SN_MODEL_NONE)
	{
		return;
	}
	o->kind = (u8)number;
	o->model = (u8)(number >> 8);
	o->def = (u8)def;
	const struct JitPool *threads = &gGT->JitPools.thread;
	const u32 off = (u32)((const u8 *)inst->thread - (const u8 *)threads->ptrPoolData);
	o->family = ((inst->thread != NULL) && (off < (u32)threads->poolSize)) ? (u8)(off / threads->itemSize + 1) : 0;
	o->scale[0] = inst->scale.x;
	o->scale[1] = inst->scale.y;
	o->scale[2] = inst->scale.z;
	o->alpha = inst->alphaScale;
	o->color = inst->colorRGBA;
	o->flags = inst->flags;
	memcpy(o->turn, inst->matrix.m, sizeof(o->turn));
	o->bias[0] = inst->depthBiasNormal;
	o->bias[1] = inst->depthBiasSecondary;
	o->pos[0] = inst->matrix.t[0];
	o->pos[1] = inst->matrix.t[1];
	o->pos[2] = inst->matrix.t[2];
	o->anim = inst->animIndex;
	o->spec = inst->specLightX;
	o->frame = inst->animFrame;
	o->split = inst->vertSplit;
	o->owner = SpecialNights_WeaponOwner(gGT, inst);
	o->reflection = inst->reflectionRGBA;
	o->normal = inst->compressedNormalAndDriverIndex;
}

internal void SpecialNights_TakeKart(struct GameTracker *gGT, struct SpecialNightsWorldKart *k, const struct Driver *d)
{
	k->there = 1;
	k->actions = d->actionsFlagSet;
	k->tireColor = d->tireColor;
	k->pos[0] = d->posCurr.x;
	k->pos[1] = d->posCurr.y;
	k->pos[2] = d->posCurr.z;
	k->ground = d->quadBlockHeight;
	k->toFinish = (s32)d->distanceToFinish_curr;
	memcpy(k->rot, &d->rotCurr, sizeof(k->rot));
	memcpy(k->normal, &d->AxisAngle3_normalVec, sizeof(d->AxisAngle3_normalVec) < sizeof(k->normal) ? sizeof(d->AxisAngle3_normalVec) : sizeof(k->normal));
	k->wheelSize = (s16)d->wheelSize;
	k->wheelTurn = (s16)d->wheelRotation;
	k->hazard = (s16)d->hazardTimer;
	k->invisible = (d->invisibleTimer != 0) ? 1 : 0;
	k->invincible = (s16)((d->invincibleTimer > 0x7fff) ? 0x7fff : d->invincibleTimer);
	k->speed = (s16)d->speedApprox;
	k->state = (u8)d->kartState;
	k->place = (u8)d->driverRank;
	k->lap = (u8)d->lapIndex;
	k->item = (u8)d->heldItemID;
	k->items = (u8)d->numHeldItems;
	k->wumpa = (u8)d->numWumpas;
	k->thing = SpecialNights_ThingSlot(gGT, d->instSelf);
	k->skidOn = (u32)d->skidmarkEnableFlags;
	k->skidAt = (u32)d->skidmarkFrameIndex;
	memcpy(k->skid, d->skidmarks, sizeof(k->skid));
}

internal void SpecialNights_TakeParticles(struct GameTracker *gGT, struct SpecialNightsWorld *w, const struct Particle *p, s32 list)
{
	const struct JitPool *pool = &gGT->JitPools.particle;
	s32 seen = 0;
	for (; (p != NULL) && (seen < SN_WORLD_PARTICLES); p = p->next, seen++)
	{
		const u32 slot = (u32)((const u8 *)p - (const u8 *)pool->ptrPoolData) / pool->itemSize;
		s32 group = -1;
		for (s32 i = 0; i < (s32)len(gGT->iconGroup); i++)
		{
			if (gGT->iconGroup[i] == p->ptrIconGroup)
			{
				group = i;
				break;
			}
		}
		if ((slot >= SN_WORLD_PARTICLES) || ((p->ptrIconGroup != NULL) && (group < 0)))
		{
			continue;
		}
		struct SpecialNightsWorldParticle *o = &w->particle[slot];
		o->list = (u8)list;
		o->group = (u8)(group + 1);
		o->viewer = p->driverID;
		o->colorFlags = p->flagsSetColor;
		o->axisFlags = p->flagsAxis;
		o->owner = ((p->flagsSetColor & PARTICLE_SET_COLOR_FLAG_DRIVER_LOCAL) != 0) ? SpecialNights_ThingSlot(gGT, p->owner.driverInst) : 0;
		o->life = p->framesLeftInLife;
		o->farthest = p->renderDepthLimit;
		o->order = p->otIndexOffset;
		if ((p->flagsSetColor & PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE) != 0)
		{
			memcpy(&o->lineColor, &p->axis[PARTICLE_AXIS_ICON_FRAME_OR_LINE_COLOR].velocity, sizeof(o->lineColor));
		}
		for (s32 i = 0; i < (s32)len(o->axis); i++)
		{
			o->axis[i] = p->axis[i].startVal;
		}
	}
}

// Everything there is to see now.
internal void SpecialNights_TakeWorld(struct GameTracker *gGT, struct SpecialNightsWorld *w)
{
	memset(w, 0, sizeof(*w));
	w->timer = gGT->timer;
	w->clock = gGT->elapsedEventTime;
	w->lights = gGT->trafficLightsTimer;
	w->frozen = (s16)((gGT->frozenTimeRemaining > 0x7fff) ? 0x7fff : gGT->frozenTimeRemaining);
	w->door = SlopCup_Active() ? (s16)(SlopCup_ShutterAt() * 4096.0f) : 0;
	w->weather = SlopCup_Active() ? (s16)(SlopCup_WeatherAt() * 4096.0f) : 0;

	if ((gGT->level1 != NULL) && (gGT->level1->ptrInstDefs != NULL))
	{
		for (s32 i = 0; (i < (s32)gGT->level1->numInstances) && (i < 255); i++)
		{
			const struct Instance *inst = gGT->level1->ptrInstDefs[i].ptrInstance;
			if (SpecialNights_ThingSlot(gGT, inst) != 0)
			{
				SpecialNights_TakeThing(gGT, w, inst, i + 1);
			}
		}
	}
	for (const struct Item *item = gGT->JitPools.instance.taken.first; item != NULL; item = item->next)
	{
		SpecialNights_TakeThing(gGT, w, (const struct Instance *)item, 0);
	}
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if ((gGT->drivers[i] != NULL) && (gGT->drivers[i]->instSelf != NULL))
		{
			SpecialNights_TakeKart(gGT, &w->kart[i], gGT->drivers[i]);
		}
	}
	for (const struct Thread *t = gGT->threadBuckets[TURBO].thread; t != NULL; t = t->siblingThread)
	{
		const struct Turbo *turbo = (const struct Turbo *)t->object;
		for (s32 i = 0; (turbo != NULL) && (i < SN_WORLD_KARTS); i++)
		{
			if ((gGT->drivers[i] != NULL) && (turbo->driver == gGT->drivers[i]))
			{
				w->kart[i].flame[0] = SpecialNights_ThingSlot(gGT, t->inst);
				w->kart[i].flame[1] = SpecialNights_ThingSlot(gGT, turbo->inst);
				w->kart[i].flameSize = (u8)turbo->fireSize;
			}
		}
	}
	SpecialNights_TakeParticles(gGT, w, gGT->particleList_ordinary, 1);
	SpecialNights_TakeParticles(gGT, w, gGT->particleList_heatWarp, 2);
}

#endif
