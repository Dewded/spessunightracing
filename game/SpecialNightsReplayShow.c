#include <common.h>

// Special Nights replays, part 9: the show (native builds only).
//
// A show is a list of shots: a stretch of a tape, a camera, moments at which it slows
// down. There are three of them: the photo finish right after a race, the highlights
// after a cup, and a race watched from the menu, with the camera in the viewer's hands.

#if defined(CTR_NATIVE)

#include <math.h>

#define SN_SHOW_SHOTS 48
#define SN_SHOW_CLIPS 8
#define SN_SHOW_BAR   22  // height of the black bars
#define SN_SHOW_COUNT 448 // middle of the number of places lost
#define SN_SHOW_FOOT  98  // the line it lands on

enum SpecialNightsShowKind
{
	SN_SHOW_FINISH,
	SN_SHOW_REEL,
	SN_SHOW_WATCH,
};

struct SpecialNightsShot
{
	struct SpecialNightsTape *tape;
	struct SpecialNightsMoment moment;
	s32 clip;
	float from, to; // frames of the tape
	float speed;    // of what happened: 1 as it was
	float slow[SN_MOMENT_LINKS + 1];
	s32 slows;
	float slowest, slowWide;
	float stopAt; // the picture freezes there for a while, below 0: nowhere
	s32 stopFor;
	u8 camera;
	u8 who;    // it follows
	u32 group; // or all of these
	float eye[3];
	float look[3]; // of a camera that doesn't turn
	b32 still;
	b32 fromLeft; // they cross the picture from the left
	float lens;
	s16 flight; // what the camera has to do with, +1
	float side; // of the one who takes aim
	b32 counts; // the places that somebody loses
};

global_variable struct
{
	b32 on;
	s32 kind;
	struct SpecialNightsShot shot[SN_SHOW_SHOTS];
	s32 shots, now;
	float at;
	s32 frames; // of the shot, as shown
	s32 stopped;
	b32 stopDone;
	s32 age;
	struct SpecialNightsTapeHead a, b;
	struct SpecialNightsCamera camera;
	float eye[3], look[3];
	b32 placed;  // eye and look are those of the frame before
	s32 card;    // frames for which the title is still up, before the first clip
	b32 ofCup;   // its best moments, not those of one race
	b32 enough;  // somebody wants to go on with the game
	b32 closing; // the last picture, while the flag comes down over it
	b32 engine;  // is running
	RECT text;   // names over karts keep out of there
	RECT count;  // and there
	RECT stamp;  // and there
	s32 lost;    // places that are counted already
	s32 lostAt;  // age when the last one was
	s32 landed;  // age when the stamp came down, 0: not yet
	s32 fuse;    // seconds left of a crate on a head, as shown
	s32 fuseAt;  // age when that number came
	s32 fires;   // turbos in a row, as shown
	s32 firesAt; // age when that number came
	s32 outAt;   // age when they were put out, 0: they burn
} s_snShow;

internal const char *SpecialNights_TapeName(const struct SpecialNightsTape *t, s32 kart)
{
	static const char *s_seats[4] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};
	if ((kart < 0) || (kart >= SN_WORLD_KARTS))
	{
		return "THE TRACK";
	}
	if (t->info.name[kart][0] != 0)
	{
		return t->info.name[kart];
	}
	if ((kart < t->info.humans) && (t->info.humans > 1) && (kart < 4))
	{
		return s_seats[kart];
	}
	const s32 character = t->info.character[kart];
	if ((character < 0) || (character > NITROS_OXIDE))
	{
		return "SOMEBODY";
	}
	return GAME_LANGUAGE_STRINGS[data.MetaDataCharacters[character].name_LNG_long];
}

internal s16 SpecialNights_TapeColor(const struct SpecialNightsTape *t, s32 kart)
{
	return (s16)((kart < t->info.humans) ? (PLAYER_BLUE + kart) : SILVER);
}

// ------------------------------------------------------------------- the shots

internal void SpecialNights_ForgetTrail(void);
internal void SpecialNights_FlightEye(const struct SpecialNightsShot *s, float at, float *eye, float *look, float *lens);
internal float SpecialNights_TrailToGo(const struct SpecialNightsTape *t, float at, s32 flight, s32 who);
internal b32 SpecialNights_StoryShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip, s32 whom,
                                      float end);
internal void SpecialNights_BlockShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip);
internal void SpecialNights_CrateShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip);
internal void SpecialNights_TogetherShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip);
internal void SpecialNights_FireShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip);
internal s32 SpecialNights_FireVictim(const struct SpecialNightsMoment *m);
internal s32 SpecialNights_ShowFireCaption(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at, char *title, u32 titleBytes, char *line,
                                           u32 lineBytes);

internal struct SpecialNightsShot *SpecialNights_NewShot(struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip, float from, float to)
{
	if (s_snShow.shots >= SN_SHOW_SHOTS)
	{
		return NULL;
	}
	struct SpecialNightsShot *s = &s_snShow.shot[s_snShow.shots++];
	memset(s, 0, sizeof(*s));
	s->tape = t;
	s->moment = *m;
	s->clip = clip;
	s->from = (from < 0.0f) ? 0.0f : from;
	s->to = (to > (float)(t->frames - 2)) ? (float)(t->frames - 2) : to;
	s->to = (s->to < s->from) ? s->from : s->to;
	s->speed = 1.0f;
	s->slowest = 0.25f;
	s->slowWide = 14.0f;
	s->stopAt = -1.0f;
	s->who = m->who;
	s->lens = 450.0f;
	return s;
}

// A camera beside the road, or else one on the kart's path.
internal void SpecialNights_AimShot(const struct GameTracker *gGT, struct SpecialNightsShot *s, float from, float to, float ahead, s32 otherwise)
{
	s->camera = SN_CAMERA_FIXED;
	if (!SpecialNights_FindEye(gGT, s->tape, s->who, from, to, ahead, s->clip * 3 + s_snShow.shots, s->eye))
	{
		s->camera = (u8)otherwise;
	}
}

// The front camera needs road before the kart: none where it is about to be stopped.
internal s32 SpecialNights_FrontOr(const struct SpecialNightsShot *s, s32 otherwise)
{
	for (s32 i = 0; i <= 4; i++)
	{
		float place[3];
		const float at = s->from + (s->to - s->from) * (float)i / 4.0f;
		if (SpecialNights_AlongPath(s->tape, at, s->who, 560.0f, 90, place) < 420.0f)
		{
			return otherwise;
		}
	}
	return SN_CAMERA_FRONT;
}

internal void SpecialNights_Slow(struct SpecialNightsShot *s, float at)
{
	if ((s != NULL) && (s->slows < (s32)len(s->slow)) && (at >= s->from) && (at <= s->to))
	{
		s->slow[s->slows++] = at;
	}
}

internal void SpecialNights_ChainShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	// How it began: who fired that rocket, and its way there.
	const b32 story = SpecialNights_StoryShots(gGT, t, m, clip, m->who, (float)m->linkAt[0]);
	const float from = (float)m->linkAt[0] - (story ? 14.0f : 50.0f);
	// Until the last place is gone.
	const s32 last = m->linkAt[m->links - 1];
	const s32 loss = SpecialNights_LastLoss(t, m->who, m->from - 5, m->from, m->to + (5 * SN_SECOND) / 2);
	const float end = fmaxf((float)last + ((m->link[m->links - 1] == SN_LINK_FALL) ? 62.0f : 48.0f), fminf((float)loss + 26.0f, (float)last + 85.0f));
	const s32 fall = (m->link[m->links - 1] == SN_LINK_FALL) ? (m->links - 1) : -1;
	float cut = end;
	if (fall > 0)
	{
		cut = (float)m->linkAt[fall] - 34.0f;
	}
	else if (end - from > 170.0f)
	{
		cut = (float)m->linkAt[m->links / 2] - 24.0f;
	}
	cut = (cut < from + 60.0f) ? end : cut;

	struct SpecialNightsShot *s = SpecialNights_NewShot(t, m, clip, from, cut);
	if (s != NULL)
	{
		if ((m->links > 1) || (fall < 0))
		{
			SpecialNights_AimShot(gGT, s, (float)m->linkAt[0] - 30.0f, (float)m->linkAt[0] + 16.0f, 1.2f, SpecialNights_FrontOr(s, SN_CAMERA_CHASE));
		}
		else
		{
			s->camera = SN_CAMERA_CHASE;
		}
	}
	struct SpecialNightsShot *s2 = (cut < end) ? SpecialNights_NewShot(t, m, clip, cut, end) : NULL;
	if (s2 != NULL)
	{
		if ((fall >= 0) && (m->depth >= 4 * SN_UNITS_PER_METER))
		{
			// From the edge, down.
			float kart[3];
			SpecialNights_AlongPath(t, (float)m->linkAt[fall] - 26.0f, s2->who, -330.0f, 90, s2->eye);
			SpecialNights_KartPlace(t, (float)m->linkAt[fall], s2->who, kart);
			s2->eye[1] += 230.0f;
			b32 clear = SpecialNights_LineClear(gGT, s2->eye, kart);
			SpecialNights_KartPlace(t, (float)m->linkAt[fall] - 14.0f, s2->who, kart);
			kart[1] += 40.0f;
			clear = clear && SpecialNights_LineClear(gGT, s2->eye, kart);
			s2->camera = clear ? SN_CAMERA_FIXED : SN_CAMERA_CHASE;
		}
		else
		{
			SpecialNights_AimShot(gGT, s2, cut, end, 0.0f, SN_CAMERA_ORBIT);
		}
	}
	for (s32 i = 0; i < m->links; i++)
	{
		SpecialNights_Slow(s, (float)m->linkAt[i]);
		SpecialNights_Slow(s2, (float)m->linkAt[i]);
	}
	if (s != NULL)
	{
		s->counts = true;
	}
	if (s2 != NULL)
	{
		s2->counts = true;
	}
}

internal void SpecialNights_StrikeShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const float hit = (float)m->linkAt[0];
	const s32 loss = SpecialNights_LastLoss(t, m->whom, m->linkAt[0] - 5, m->linkAt[0], m->linkAt[0] + 3 * SN_SECOND);
	const float end = fmaxf(hit + 52.0f, fminf((float)loss + 26.0f, hit + 85.0f));
	const b32 story = SpecialNights_StoryShots(gGT, t, m, clip, m->whom, hit);
	struct SpecialNightsShot *s = story ? NULL : SpecialNights_NewShot(t, m, clip, hit - 58.0f, hit + 14.0f);
	if (s != NULL)
	{
		s->who = m->whom;
		s->camera = (u8)SpecialNights_FrontOr(s, SN_CAMERA_CHASE);
		s->slowWide = 10.0f;
		SpecialNights_Slow(s, hit);
	}
	// And once more, from the side.
	s = SpecialNights_NewShot(t, m, clip, hit - 16.0f, end);
	if (s != NULL)
	{
		s->who = m->whom;
		s->counts = true;
		SpecialNights_AimShot(gGT, s, hit - 16.0f, end - 4.0f, 0.4f, SN_CAMERA_ORBIT);
		s->speed = 0.8f;
		s->slowWide = 18.0f;
		SpecialNights_Slow(s, hit);
	}
}

internal void SpecialNights_PassShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const float from = (float)m->from - 45.0f;
	const float end = (float)m->to + 45.0f;
	const float cut = (m->links > 1) ? ((float)m->linkAt[m->links / 2] - 18.0f) : end;
	struct SpecialNightsShot *s = SpecialNights_NewShot(t, m, clip, from, cut);
	struct SpecialNightsShot *s2 = (cut < end) ? SpecialNights_NewShot(t, m, clip, cut, end) : NULL;
	if (s != NULL)
	{
		s->camera = SN_CAMERA_CHASE;
	}
	if (s2 != NULL)
	{
		SpecialNights_AimShot(gGT, s2, cut, end - 15.0f, 1.5f, SpecialNights_FrontOr(s2, SN_CAMERA_CHASE));
	}
	for (s32 i = 0; i < m->links; i++)
	{
		SpecialNights_Slow(s, (float)m->linkAt[i]);
		SpecialNights_Slow(s2, (float)m->linkAt[i]);
	}
	if (s != NULL)
	{
		s->slowest = 0.45f;
	}
	if (s2 != NULL)
	{
		s2->slowest = 0.35f;
	}
}

// Where the next camera takes over from the one that began at `from`: just before a hit if
// there is one in reach, else somewhere where nothing happens.
internal float SpecialNights_StreakCut(const struct SpecialNightsMoment *m, float from, float end)
{
	float cut = from + 110.0f;
	for (s32 i = 0; i < m->links; i++)
	{
		const float before = (float)m->linkAt[i] - 20.0f;
		if ((before >= from + 60.0f) && (before <= from + 130.0f))
		{
			cut = before;
			break;
		}
		if ((cut > before) && (cut < before + 50.0f))
		{
			cut = before + 50.0f;
		}
	}
	return (cut > end - 60.0f) ? end : cut;
}

// Behind the mask, then from the side of the road, and so on.
internal void SpecialNights_StreakShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const float end = fminf((float)m->to + 45.0f, (float)(t->frames - 2));
	float from = fmaxf((float)m->from - 45.0f, 0.0f);
	for (s32 k = 0; from < end; k++)
	{
		const float cut = SpecialNights_StreakCut(m, from, end);
		struct SpecialNightsShot *s = SpecialNights_NewShot(t, m, clip, from, cut);
		if (s == NULL)
		{
			return;
		}
		s->camera = SN_CAMERA_CHASE;
		s->counts = true;
		if ((k & 1) != 0)
		{
			SpecialNights_AimShot(gGT, s, from, cut - 15.0f, 1.2f, SpecialNights_FrontOr(s, SN_CAMERA_ORBIT));
		}
		s->slowest = 0.35f;
		s->slowWide = 9.0f;
		for (s32 i = 0; i < m->links; i++)
		{
			SpecialNights_Slow(s, (float)m->linkAt[i]);
		}
		from = cut;
	}
}

// When somebody crossed the line, in frames of the tape.
internal float SpecialNights_CrossingFrame(const struct SpecialNightsTape *t, s32 who)
{
	for (s32 i = 0; i < t->events; i++)
	{
		if ((t->event[i].kind == SN_EVENT_FINISH) && (t->event[i].who == who))
		{
			return (float)t->event[i].frame - 1.0f + (float)t->event[i].value / 1000.0f;
		}
	}
	return -1.0f;
}

internal void SpecialNights_FinishShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	// Progress is measured straight across the way from the first checkpoint to the next:
	// the line that counts, wherever the chequered one is painted.
	const struct CheckpointNode *node = gGT->level1->ptr_restart_points;
	const struct CheckpointNode *next = &node[(node->nextIndex_forward < gGT->level1->cnt_restart_points) ? node->nextIndex_forward : 0];
	float cross[SN_MOMENT_LINKS][3];
	float line[3] = {(float)node->pos.x, (float)node->pos.y, (float)node->pos.z};
	float way[3] = {(float)(next->pos.x - node->pos.x), 0.0f, (float)(next->pos.z - node->pos.z)};
	const float first = SpecialNights_CrossingFrame(t, m->link[0]);
	const float last = SpecialNights_CrossingFrame(t, m->link[m->links - 1]);
	const float size = fmaxf(hypotf(way[0], way[2]), 1.0f);
	u32 group = 0;
	way[0] /= size;
	way[2] /= size;
	for (s32 i = 0; i < m->links; i++)
	{
		SpecialNights_KartPlace(t, SpecialNights_CrossingFrame(t, m->link[i]), m->link[i], cross[i]);
		group |= 1u << m->link[i];
	}

	// They come towards somebody standing a little behind the line, in the middle of the road.
	struct SpecialNightsShot *s = SpecialNights_NewShot(t, m, clip, first - 75.0f, first - 16.0f);
	if (s != NULL)
	{
		float from[3];
		s->group = group;
		s->speed = 0.75f;
		s->camera = SN_CAMERA_FIXED;
		SpecialNights_AlongPath(t, first, s->who, 520.0f, 60, s->eye);
		s->eye[1] += 210.0f;
		SpecialNights_KartPlace(t, first - 45.0f, s->who, from);
		from[1] += 80.0f;
		if (!SpecialNights_LineClear(gGT, s->eye, from))
		{
			SpecialNights_AimShot(gGT, s, first - 60.0f, first - 16.0f, 2.0f, SN_CAMERA_CHASE);
		}
	}
	s = SpecialNights_NewShot(t, m, clip, first - 16.0f, last + 12.0f);
	if (s == NULL)
	{
		return;
	}
	if (!SpecialNights_FindLineEye(gGT, cross, m->links, line, way, s->eye, s->look, &s->lens))
	{
		// From above, then: nothing ever hangs that low over the middle of the road.
		s->eye[0] = line[0] - way[0] * 30.0f;
		s->eye[1] = line[1] + 620.0f;
		s->eye[2] = line[2] - way[2] * 30.0f;
		memcpy(s->look, line, sizeof(line));
	}
	s->camera = SN_CAMERA_FIXED;
	s->still = true;
	// Looking ahead of the eye, what goes along `way` goes to the right if this is so.
	s->fromLeft = ((s->look[2] - s->eye[2]) * way[0] - (s->look[0] - s->eye[0]) * way[2]) < 0.0f;
	s->speed = 0.7f;
	s->slowest = 0.06f;
	s->slowWide = 9.0f;
	s->group = group;
	s->stopAt = first;
	s->stopFor = 48;
	for (s32 i = 0; i < m->links; i++)
	{
		SpecialNights_Slow(s, SpecialNights_CrossingFrame(t, m->link[i]));
	}
}

internal void SpecialNights_ShotsOf(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	struct SpecialNightsShot *s;
	switch (m->kind)
	{
	case SN_MOMENT_CLOSE:
		SpecialNights_FinishShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_CHAIN:
		SpecialNights_ChainShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_STRIKE:
		SpecialNights_StrikeShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_PASSES:
		SpecialNights_PassShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_BLOCK:
		SpecialNights_BlockShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_STREAK:
		SpecialNights_StreakShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_DELIVERY:
	case SN_MOMENT_SHAKEN:
		SpecialNights_CrateShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_TOGETHER:
		SpecialNights_TogetherShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_FIRE:
		SpecialNights_FireShots(gGT, t, m, clip);
		break;
	case SN_MOMENT_LEAD:
		s = SpecialNights_NewShot(t, m, clip, (float)m->from - 60.0f, (float)m->to + 50.0f);
		if (s != NULL)
		{
			s->camera = (u8)SpecialNights_FrontOr(s, SN_CAMERA_CHASE);
			SpecialNights_Slow(s, (float)m->from);
		}
		break;
	default:
		s = SpecialNights_NewShot(t, m, clip, (float)m->from - 40.0f, (float)m->to + 35.0f);
		if (s != NULL)
		{
			SpecialNights_AimShot(gGT, s, (float)m->from, (float)m->to, 1.0f, SN_CAMERA_CHASE);
			s->slowWide = 22.0f;
			SpecialNights_Slow(s, (float)m->linkAt[0]);
		}
		break;
	}
}

// ------------------------------------------------------------------ showing them

internal void SpecialNights_ShowBegin(s32 kind)
{
	memset(&s_snShow, 0, sizeof(s_snShow));
	s_snShow.kind = kind;
	s_snShow.a.frame = s_snShow.b.frame = -1;
	SpecialNights_ForgetTrail();
}

internal void SpecialNights_ShowShot(s32 number)
{
	if ((number == 0) || (number >= s_snShow.shots) || !s_snShow.shot[number - 1].counts || (s_snShow.shot[number].clip != s_snShow.shot[number - 1].clip))
	{
		s_snShow.lost = 0;
		s_snShow.landed = 0;
	}
	if ((number == 0) || (number >= s_snShow.shots) || (s_snShow.shot[number].clip != s_snShow.shot[number - 1].clip))
	{
		s_snShow.fires = 0;
		s_snShow.outAt = 0;
	}
	s_snShow.now = number;
	s_snShow.at = (number < s_snShow.shots) ? s_snShow.shot[number].from : 0.0f;
	s_snShow.frames = 0;
	s_snShow.stopped = 0;
	s_snShow.stopDone = false;
	s_snShow.placed = false;
	s_snShow.fuse = (number > 0) ? s_snShow.fuse : 0;
}

internal void SpecialNights_ShowQuiet(void)
{
	// The engines would hum on at whatever they were doing.
	howl_StopAudio(0, 0, 1);
	s_snShow.engine = false;
}

// Back to the race and its engines.
internal void SpecialNights_ShowLoud(const struct GameTracker *gGT)
{
	howl_StopAudio(0, 0, 1);
	VehBirth_EngineAudio_AllPlayers();
	if (gGT->numBotsNextGame != 0)
	{
		EngineAudio_InitOnce(0x10, HOWL_SFX_CENTER_NO_DISTORTION);
		EngineAudio_InitOnce(0x11, HOWL_SFX_CENTER_NO_DISTORTION);
	}
}

internal b32 SpecialNights_StartFinishShow(struct GameTracker *gGT)
{
	struct SpecialNightsTape *t = s_snReplay.tape;
	const struct SpecialNightsMoment *best = NULL;
	if ((t == NULL) || t->broken || !SpecialNights_FindMoments(t))
	{
		return false;
	}
	for (s32 i = 0; i < t->moments; i++)
	{
		const struct SpecialNightsMoment *m = &t->moment[i];
		if ((m->kind == SN_MOMENT_CLOSE) && ((best == NULL) || (m->score > best->score)))
		{
			best = m;
		}
	}
	if (best == NULL)
	{
		return false;
	}
	SpecialNights_ShowBegin(SN_SHOW_FINISH);
	SpecialNights_FinishShots(gGT, t, best, 0);
	SpecialNights_ShowShot(0);
	s_snShow.on = s_snShow.shots > 0;
	if (s_snShow.on)
	{
		SpecialNights_ShowQuiet();
	}
	return s_snShow.on;
}

internal float SpecialNights_ShotSpeed(const struct SpecialNightsShot *s, float at)
{
	float speed = s->speed;
	for (s32 i = 0; i < s->slows; i++)
	{
		// It is slowest just after the moment itself.
		const float off = at - s->slow[i];
		const float d = fminf(fabsf(off) / ((off > 0.0f) ? (s->slowWide * 1.6f) : s->slowWide), 1.0f);
		speed = fminf(speed, s->slowest + (s->speed - s->slowest) * d * d * (3.0f - 2.0f * d));
	}
	return speed;
}

// The middle of several karts.
internal void SpecialNights_GroupPlace(const struct SpecialNightsTape *t, float at, u32 group, float *out)
{
	float sum[3] = {0.0f, 0.0f, 0.0f};
	s32 count = 0;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		if ((group & (1u << i)) != 0)
		{
			float place[3];
			SpecialNights_KartPlace(t, at, i, place);
			sum[0] += place[0];
			sum[1] += place[1];
			sum[2] += place[2];
			count++;
		}
	}
	for (s32 a = 0; (a < 3) && (count > 0); a++)
	{
		out[a] = sum[a] / (float)count;
	}
}

// Where the camera of a shot wants to be.
internal void SpecialNights_ShotEye(const struct GameTracker *gGT, const struct SpecialNightsShot *s, float at, float *eye, float *look, float *lens)
{
	const struct SpecialNightsTape *t = s->tape;
	float kart[3];
	SpecialNights_KartPlace(t, at, s->who, kart);
	look[0] = kart[0];
	look[1] = kart[1] + 60.0f;
	look[2] = kart[2];
	if (s->group != 0)
	{
		SpecialNights_GroupPlace(t, at, s->group, kart);
		look[0] = kart[0];
		look[1] = kart[1] + 60.0f;
		look[2] = kart[2];
	}
	*lens = s->lens;
	switch (s->camera)
	{
	case SN_CAMERA_AIM:
	case SN_CAMERA_RIDE:
	case SN_CAMERA_DROP:
	case SN_CAMERA_TRAP:
		SpecialNights_FlightEye(s, at, eye, look, lens);
		break;
	case SN_CAMERA_FRONT:
		SpecialNights_AlongPath(t, at, s->who, 560.0f, 90, eye);
		eye[1] += 140.0f;
		break;
	case SN_CAMERA_ORBIT:
	{
		const float turn = (float)s_snShow.age * 0.012f + (float)s->clip;
		float far_ = 460.0f;
		for (; far_ > 200.0f; far_ -= 80.0f)
		{
			eye[0] = kart[0] + sinf(turn) * far_;
			eye[1] = kart[1] + 190.0f;
			eye[2] = kart[2] + cosf(turn) * far_;
			if (SpecialNights_LineClear(gGT, look, eye))
			{
				break;
			}
		}
		break;
	}
	case SN_CAMERA_FIXED:
	{
		eye[0] = s->eye[0];
		eye[1] = s->eye[1];
		eye[2] = s->eye[2];
		if (s->still)
		{
			look[0] = s->look[0];
			look[1] = s->look[1];
			look[2] = s->look[2];
			break;
		}
		// Zooms so that the kart keeps its size, more or less.
		*lens = fminf(fmaxf(0.75f * SpecialNights_Between(eye, kart), 340.0f), 900.0f);
		break;
	}
	default:
		SpecialNights_AlongPath(t, at, s->who, -470.0f, 90, eye);
		eye[1] = fmaxf(eye[1], kart[1] - 150.0f) + 185.0f;
		break;
	}
}

internal void SpecialNights_PlaceCamera(const struct GameTracker *gGT, const struct SpecialNightsShot *s, float at)
{
	float eye[3], look[3], lens;
	SpecialNights_ShotEye(gGT, s, at, eye, look, &lens);
	if (!s_snShow.placed)
	{
		memcpy(s_snShow.eye, eye, sizeof(eye));
		memcpy(s_snShow.look, look, sizeof(look));
		s_snShow.camera.lens = lens;
		s_snShow.placed = true;
	}
	SpecialNights_MixPlace(s_snShow.eye, s_snShow.eye, eye, 0.3f);
	SpecialNights_MixPlace(s_snShow.look, s_snShow.look, look, 0.45f);
	s_snShow.camera.lens += (lens - s_snShow.camera.lens) * 0.2f;
	memcpy(s_snShow.camera.pos, s_snShow.eye, sizeof(s_snShow.eye));
	SpecialNights_LookAt(&s_snShow.camera, s_snShow.look);
	if (!s->still && (s_snShow.kind != SN_SHOW_WATCH))
	{
		// Somebody holds it.
		const float t = (float)s_snShow.age * 0.05f;
		s_snShow.camera.yaw += 0.004f * sinf(t * 1.3f);
		s_snShow.camera.pitch += 0.003f * sinf(t * 1.9f + 1.0f);
		s_snShow.camera.roll = 0.012f * sinf(t * 0.7f + 2.0f);
	}
}

// What was heard between two moments of the tape, from where the camera is now.
internal void SpecialNights_ShowSounds(const struct SpecialNightsTape *t, float from, float to)
{
	s32 low = 0, high = t->events;
	while (low < high)
	{
		const s32 mid = (low + high) / 2;
		if ((float)t->event[mid].frame <= from)
		{
			low = mid + 1;
		}
		else
		{
			high = mid;
		}
	}
	for (s32 i = low, played = 0; (i < t->events) && ((float)t->event[i].frame <= to) && (played < 6); i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if (e->kind == SN_EVENT_SOUND)
		{
			struct Instance from3D = {0};
			from3D.matrix.t[0] = e->place[0];
			from3D.matrix.t[1] = e->place[1];
			from3D.matrix.t[2] = e->place[2];
			PlaySound3D((u32)e->value, &from3D);
			played++;
		}
	}
}

// The engine of the kart that is followed. pace: of time, 0 for silence.
internal void SpecialNights_ShowEngine(const struct SpecialNightsShot *s, float at, float pace)
{
	const s32 character = s->tape->info.character[s->who];
	const u32 engine = (u32)GAME_CHARACTER_METADATA[(character < 0) ? 0 : character].engineID * 4;
	if ((pace > 0.0f) && !s_snShow.engine)
	{
		s_snShow.engine = EngineAudio_InitOnce(engine, HOWL_SFX_CENTER_NO_DISTORTION);
	}
	if (!s_snShow.engine)
	{
		return;
	}
	const struct SpecialNightsWorldKart *k = &s_snShow.a.world.kart[s->who];
	float place[3];
	SpecialNights_KartPlace(s->tape, at, s->who, place);
	const float far_ = SpecialNights_Between(place, s_snShow.camera.pos);
	const float speed = fminf(fabsf((float)k->speed) / 18000.0f, 1.0f);
	const float loud = (pace > 0.0f) ? (fmaxf(1.0f - far_ / 3200.0f, 0.0f) * 210.0f) : 0.0f;
	// Slow motion sounds slow, but not as slow as it is.
	const float pitch = (60.0f + 110.0f * speed) * (0.55f + 0.45f * fminf(pace, 1.0f));
	EngineAudio_Recalculate(engine, HowlSfx_Pack(0x80, (u32)pitch, (u32)loud, 0));
}

internal u32 SpecialNights_ShowTaps(void)
{
	u32 taps = 0;
	for (s32 i = 0; i < 4; i++)
	{
		taps |= GAMEPADS->gamepad[i].buttonsTapped;
	}
	return taps;
}

internal b32 SpecialNights_StageShow(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at)
{
	const s32 frame = (s32)floorf(at);
	if (!SpecialNights_TapeSeek(&s_snShow.a, s->tape, frame) || !SpecialNights_TapeSeek(&s_snShow.b, s->tape, frame + 1))
	{
		return false;
	}
	SpecialNights_PlaceCamera(gGT, s, at);
	SpecialNights_StageCast(s_snReplay.watching ? &s->tape->info : NULL);
	s_snStage.star = s->who;
	return SpecialNights_StageSet(gGT, &s_snShow.a.world, &s_snShow.b.world, at - (float)frame, &s_snShow.camera);
}

// One more frame of the show. False: it is over.
internal b32 SpecialNights_ShowFrame(struct GameTracker *gGT)
{
	const u32 taps = SpecialNights_ShowTaps();
	const float pace = (float)gGT->elapsedTimeMS / 32.0f;
	s_snShow.age++;
	if ((s_snShow.age > 10) && ((taps & (BTN_CROSS | BTN_START | BTN_CIRCLE)) != 0))
	{
		if (s_snShow.kind == SN_SHOW_REEL)
		{
			const s32 clip = s_snShow.shot[s_snShow.now].clip;
			s32 next = s_snShow.now;
			if ((taps & BTN_START) != 0)
			{
				s_snShow.enough = true;
				return false;
			}
			while ((next < s_snShow.shots) && (s_snShow.shot[next].clip == clip))
			{
				next++;
			}
			SpecialNights_ShowShot(next);
		}
		else if (s_snShow.now < s_snShow.shots - 1)
		{
			// To the line, for those who can't wait; from there to the end.
			SpecialNights_ShowShot(s_snShow.shots - 1);
		}
		else if (s_snShow.stopDone)
		{
			SpecialNights_ShowShot(s_snShow.shots);
		}
		else
		{
			s_snShow.at = s_snShow.shot[s_snShow.now].stopAt;
		}
	}
	for (;;)
	{
		if (s_snShow.now >= s_snShow.shots)
		{
			return false;
		}
		const struct SpecialNightsShot *s = &s_snShow.shot[s_snShow.now];
		const float was = s_snShow.at;
		if (s_snShow.stopped > 0)
		{
			s_snShow.stopDone = --s_snShow.stopped == 0;
		}
		else if (s_snShow.card > 0)
		{
			s_snShow.card--;
			s_snShow.frames = 0;
			return SpecialNights_StageShow(gGT, s, s_snShow.at);
		}
		else if (s_snShow.frames > 0)
		{
			s_snShow.at += SpecialNights_ShotSpeed(s, was) * pace;
		}
		if ((s->stopAt >= 0.0f) && !s_snShow.stopDone && (s_snShow.stopped == 0) && (s_snShow.at >= s->stopAt))
		{
			s_snShow.at = s->stopAt;
			s_snShow.stopped = s->stopFor;
			OtherFX_Play(0x5f, 0);
		}
		if (s_snShow.at < s->to)
		{
			s_snShow.frames++;
			if (!SpecialNights_StageShow(gGT, s, s_snShow.at))
			{
				return false;
			}
			SpecialNights_ShowSounds(s->tape, was, s_snShow.at);
			SpecialNights_ShowEngine(s, s_snShow.at, (s_snShow.stopped > 0) ? 0.0f : SpecialNights_ShotSpeed(s, s_snShow.at));
			return true;
		}
		if (s_snShow.now + 1 >= s_snShow.shots)
		{
			s_snShow.at = s->to;
			return false;
		}
		SpecialNights_ShowShot(s_snShow.now + 1);
		SpecialNights_ShowQuiet();
	}
}

// -------------------------------------------------------------------- on the screen

// Where something in the level is on the screen. False: nowhere.
internal b32 SpecialNights_OnScreen(const struct GameTracker *gGT, const float *place, float *x, float *y)
{
	const struct PushBuffer *pb = &gGT->pushBuffer[0];
	const MATRIX *view = &pb->matrix_ViewProj;
	float at[3];
	for (s32 i = 0; i < 3; i++)
	{
		at[i] = (float)view->t[i];
		for (s32 k = 0; k < 3; k++)
		{
			at[i] += (float)view->m[i][k] * place[k] / 4096.0f;
		}
	}
	if (at[2] < 64.0f)
	{
		return false;
	}
	const float scale = (float)pb->distanceToScreen_CURR / at[2];
	*x = (float)(pb->rect.x + pb->rect.w / 2) + at[0] * scale;
	*y = (float)(pb->rect.y + pb->rect.h / 2) + at[1] * scale;
	return (*x > (float)pb->rect.x) && (*x < (float)(pb->rect.x + pb->rect.w)) && (*y > (float)SN_SHOW_BAR) && (*y < (float)(216 - SN_SHOW_BAR));
}

internal void SpecialNights_ShowText(const char *text, s32 x, s32 y, s32 font, s32 look)
{
	DecalFont_DrawLine((char *)text, (s16)x, (s16)y, (s16)font, (s16)look);
}

internal b32 SpecialNights_Overlap(const RECT *a, const RECT *b)
{
	return (a->x < b->x + b->w) && (b->x < a->x + a->w) && (a->y < b->y + b->h) && (b->y < a->y + a->h);
}

// A line at the left that the names stay clear of.
internal void SpecialNights_ShowRow(const char *text, s32 y, s32 look)
{
	const s32 width = DecalFont_GetLineWidth((char *)text, FONT_SMALL);
	SpecialNights_ShowText(text, 24, y, FONT_SMALL, look);
	s_snShow.text.x = 0;
	s_snShow.text.y = 0;
	s_snShow.text.w = (s16)((24 + width > s_snShow.text.w) ? (24 + width) : s_snShow.text.w);
	s_snShow.text.h = (s16)(y + 10);
}

// Names over the karts that matter.
internal void SpecialNights_ShowTags(const struct GameTracker *gGT, const struct SpecialNightsShot *s, float at)
{
	const struct SpecialNightsMoment *m = &s->moment;
	RECT taken[SN_WORLD_KARTS + 1];
	s32 count = 1;
	taken[0] = s_snShow.text;
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		float place[3], x, y;
		if (((SpecialNights_PathAt(s->tape, (s32)at, i)->flags & SN_PATH_THERE) == 0) ||
		    ((i >= s->tape->info.humans) && (i != m->who) && (i != m->whom) && ((s->group & (1u << i)) == 0)))
		{
			continue;
		}
		if ((m->kind == SN_MOMENT_CLOSE) && s->still && ((s->group & (1u << i)) != 0) && (at >= SpecialNights_CrossingFrame(s->tape, i)))
		{
			continue; // it has its line in the list
		}
		SpecialNights_KartPlace(s->tape, at, i, place);
		if (SpecialNights_Between(place, s_snShow.camera.pos) > 2600.0f)
		{
			continue;
		}
		place[1] += 150.0f;
		if (SpecialNights_OnScreen(gGT, place, &x, &y))
		{
			const char *name = SpecialNights_TapeName(s->tape, i);
			const s32 width = DecalFont_GetLineWidth((char *)name, FONT_SMALL);
			RECT tag = {(s16)((s32)x - width / 2), (s16)((s32)y - 8), (s16)width, 10};
			// Over the others, if there is somebody already.
			for (s32 k = 1; k < count; k++)
			{
				if (SpecialNights_Overlap(&tag, &taken[k]))
				{
					tag.y = (s16)(taken[k].y - 10);
					k = 0;
				}
			}
			if (!SpecialNights_Overlap(&tag, &taken[0]) && !SpecialNights_Overlap(&tag, &s_snShow.count) && !SpecialNights_Overlap(&tag, &s_snShow.stamp) &&
			    (tag.y > SN_SHOW_BAR))
			{
				SpecialNights_ShowText(name, (s32)x, tag.y, FONT_SMALL, JUSTIFY_CENTER | SpecialNights_TapeColor(s->tape, i));
				taken[count++] = tag;
			}
		}
	}
}

internal const char *SpecialNights_LinkName(const struct SpecialNightsMoment *m, s32 link, char *out, u32 bytes)
{
	switch (m->link[link])
	{
	case SN_LINK_FALL:
		if (m->depth >= 4 * SN_UNITS_PER_METER)
		{
			snprintf(out, bytes, "FELL %d M", (int)(m->depth / SN_UNITS_PER_METER));
			return out;
		}
		return "OFF THE ROAD";
	case SN_LINK_CRASH:
		return "CRASH";
	case SN_HIT_BY_TRACK:
		return "TROUBLE WITH THE LOCALS";
	default:
		return s_snHitNames[m->link[link]];
	}
}

// While the camera is with what somebody fired or dropped: what goes on. False: nothing of that.
internal b32 SpecialNights_StoryLine(const struct SpecialNightsShot *s, float at, b32 over, char *out, u32 bytes)
{
	const struct SpecialNightsTape *t = s->tape;
	if (over || (s->flight <= 0))
	{
		return false;
	}
	const struct SpecialNightsFlight *fl = &t->flight[s->flight - 1];
	const char *weapon = s_snHitNames[fl->weapon];
	switch (s->camera)
	{
	case SN_CAMERA_AIM:
	case SN_CAMERA_ORBIT:
		snprintf(out, bytes, "%s %s", SpecialNights_TapeName(t, fl->owner), (at < (float)fl->from) ? "TAKES AIM" : "FIRES");
		return true;
	case SN_CAMERA_DROP:
		snprintf(out, bytes, "%s %s A %s", SpecialNights_TapeName(t, fl->owner), (at < (float)fl->from) ? "HAS" : "DROPS", weapon);
		return true;
	case SN_CAMERA_RIDE:
		snprintf(out, bytes, "%d M TO %s", (int)(SpecialNights_TrailToGo(t, at, s->flight - 1, s->who) / SN_UNITS_PER_METER),
		         SpecialNights_TapeName(t, s->who));
		return true;
	case SN_CAMERA_TRAP:
		snprintf(out, bytes, (at < (float)SpecialNights_CaughtAt(t, fl, s->who, s->moment.linkAt[0])) ? "%s COMES ALONG" : "%s WEARS IT NOW",
		         SpecialNights_TapeName(t, s->who));
		return true;
	default:
		return false;
	}
}

// A count at the right: every new number lands with a bounce, its sound `step` higher than
// the one before.
internal void SpecialNights_ShowCount(struct GameTracker *gGT, s32 count, s32 step, const char *one, const char *more)
{
	char number[8];
	if (count > s_snShow.lost)
	{
		OtherFX_Play_LowLevel(0x67, 0, HowlSfx_Pack(0x80, (u32)(0x8c + step * ((count < 7) ? count : 7)), 0xff, 0));
		s_snShow.lostAt = s_snShow.age;
		s_snShow.lost = count;
	}
	if (s_snShow.lost <= 0)
	{
		return;
	}
	const s32 age = s_snShow.age - s_snShow.lostAt;
	const struct SpecialNightsJuice j = SpecialNights_JuiceAt(age, 1.0f);
	const s32 look = (s_snShow.lost >= 3) ? RED : ORANGE;
	RECT place = {SN_SHOW_COUNT - 46, SN_SHOW_BAR, 110, SN_SHOW_FOOT + 14 - SN_SHOW_BAR};
	snprintf(number, sizeof(number), "%d", (int)s_snShow.lost);
	// The more, the bigger.
	SpecialNights_DrawJuicy(gGT, number, SN_SHOW_COUNT, SN_SHOW_FOOT, FONT_BIG, 2.6f + 0.2f * (float)s_snShow.lost, look, &j);
	// What it is shakes when the number lands on it.
	const s32 shake = ((age >= SN_JUICE_FALL) && (age < SN_JUICE_FALL + 8)) ? ((((age & 1) != 0) ? 3 : -2) * (SN_JUICE_FALL + 8 - age) / 8) : 0;
	SpecialNights_ShowText((s_snShow.lost == 1) ? one : more, SN_SHOW_COUNT, SN_SHOW_FOOT + 4 + shake, FONT_SMALL, JUSTIFY_CENTER | WHITE);
	s_snShow.count = place;
}

// How many places it has cost by now.
internal void SpecialNights_ShowPlacesLost(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at)
{
	const struct SpecialNightsMoment *m = &s->moment;
	const b32 other = (m->kind == SN_MOMENT_STRIKE) ||
	                  (((m->kind == SN_MOMENT_DELIVERY) || (m->kind == SN_MOMENT_SHAKEN)) && (s->tape->flight[m->flight - 1].carrier == m->who));
	const s32 victim = (m->kind == SN_MOMENT_FIRE) ? SpecialNights_FireVictim(m) : (other ? m->whom : m->who);
	const s32 hit = m->linkAt[0];
	const s32 lost = (s->counts && (at >= (float)hit)) ? SpecialNights_PlacesLost(s->tape, victim, hit - 5, hit, (s32)at) : 0;
	SpecialNights_ShowCount(gGT, lost, -0xc, "PLACE LOST", "PLACES LOST");
}

// Whose mask it is.
internal const char *SpecialNights_MaskName(const struct SpecialNightsTape *t, s32 who)
{
	const s32 character = t->info.character[who];
	const b32 good = (character == CRASH_BANDICOOT) || (character == COCO_BANDICOOT) || (character == POLAR) || (character == PURA);
	return good ? "AKU AKU" : "UKA UKA";
}

// What is worth a stamp: big letters at the top.
internal void SpecialNights_ShowStamp(struct GameTracker *gGT, const char *text, s32 look)
{
	if (s_snShow.landed == 0)
	{
		s_snShow.landed = s_snShow.age;
		OtherFX_Play_LowLevel(0x67, 0, HowlSfx_Pack(0x80, 0x98, 0xff, 0));
	}
	const s32 age = s_snShow.age - s_snShow.landed;
	const struct SpecialNightsJuice j = SpecialNights_JuiceAt(age, 0.8f);
	const s32 wide = SpecialNights_JuiceWidth(text, FONT_BIG, 1.9f);
	RECT place = {(s16)(256 - wide / 2), 30, (s16)wide, 48};
	SpecialNights_DrawJuicy(gGT, text, 256, 72, FONT_BIG, 1.9f, look, &j);
	s_snShow.stamp = place;
}

// A crate on a head: the seconds until it goes off.
internal void SpecialNights_ShowFuse(struct GameTracker *gGT, float left)
{
	char number[8];
	RECT place = {226, 24, 60, 54};
	const s32 seconds = (s32)ceilf(left / 30.0f);
	if ((seconds < 1) || (seconds > 3))
	{
		return;
	}
	if (seconds != s_snShow.fuse)
	{
		s_snShow.fuse = seconds;
		s_snShow.fuseAt = s_snShow.age;
	}
	const struct SpecialNightsJuice j = SpecialNights_JuiceAt(s_snShow.age - s_snShow.fuseAt, 0.9f);
	snprintf(number, sizeof(number), "%d", (int)seconds);
	SpecialNights_DrawJuicy(gGT, number, 256, 76, FONT_BIG, 3.4f - 0.4f * (float)seconds, (seconds == 1) ? RED : ORANGE, &j);
	s_snShow.count = place;
}

// How many one thing got.
internal void SpecialNights_ShowAtOnce(struct GameTracker *gGT, s32 count)
{
	static const char *s_stamp[] = {"DOUBLE HIT", "TRIPLE HIT", "FOUR AT ONCE", "FIVE AT ONCE", "SIX AT ONCE", "SEVEN AT ONCE"};
	if (count > 1)
	{
		SpecialNights_ShowStamp(gGT, s_stamp[(count - 2 < (s32)len(s_stamp)) ? (count - 2) : ((s32)len(s_stamp) - 1)], ORANGE);
	}
}

// The story of a crate that somebody had on their head.
internal void SpecialNights_ShowCrate(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at, char *title, u32 titleBytes, char *line,
                                      u32 lineBytes)
{
	const struct SpecialNightsMoment *m = &s->moment;
	const struct SpecialNightsTape *t = s->tape;
	const struct SpecialNightsFlight *fl = &t->flight[m->flight - 1];
	const b32 shaken = m->kind == SN_MOMENT_SHAKEN;
	const b32 over = at >= (float)m->linkAt[0];
	const s32 victim = (m->who == fl->carrier) ? m->whom : m->who;
	const char *carrier = SpecialNights_TapeName(t, fl->carrier);
	const char *name = SpecialNights_TapeName(t, victim);
	b32 own = false; // it comes back to the one who left it on the road
	for (s32 i = 0; i < m->links; i++)
	{
		own |= m->link[i] == m->linkBy[i];
	}
	snprintf(title, titleBytes, "%s",
	         own ? "RETURN TO SENDER" : (shaken ? "HOT POTATO" : ((m->who == fl->carrier) ? "SHARING IS CARING" : "SPECIAL DELIVERY")));
	if (over)
	{
		snprintf(line, lineBytes, shaken ? "%s SHOOK IT OFF ONTO %s" : "%s TOOK %s ALONG", carrier, name);
		s32 people = (!shaken && SpecialNights_IsPerson(t, fl->carrier)) ? 1 : 0;
		for (s32 i = 0; i < m->links; i++)
		{
			people += SpecialNights_IsPerson(t, m->link[i]) ? 1 : 0;
		}
		SpecialNights_ShowPlacesLost(gGT, s, at);
		if (s_snShow.lost <= 0)
		{
			// The count takes over from the stamp.
			SpecialNights_ShowAtOnce(gGT, people);
		}
	}
	else if ((s->camera == SN_CAMERA_DROP) || (s->camera == SN_CAMERA_TRAP))
	{
		SpecialNights_StoryLine(s, at, false, line, lineBytes);
	}
	else if (shaken)
	{
		snprintf(line, lineBytes, (at < (float)fl->off) ? "%s WANTS TO GET RID OF IT" : "%s SHAKES IT OFF", carrier);
	}
	else
	{
		float a[3], b[3];
		SpecialNights_KartPlace(t, at, fl->carrier, a);
		SpecialNights_KartPlace(t, at, victim, b);
		snprintf(line, lineBytes, "%s: %d M TO %s", carrier, (int)(SpecialNights_Between(a, b) / SN_UNITS_PER_METER), name);
	}
	if (!over && !shaken && !s->counts && (at >= (float)fl->caught))
	{
		SpecialNights_ShowFuse(gGT, (float)m->linkAt[0] - at);
	}
}

// The headline at the bottom and what builds up over it.
internal void SpecialNights_ShowCaption(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at)
{
	const struct SpecialNightsMoment *m = &s->moment;
	const struct SpecialNightsTape *t = s->tape;
	char title[80] = "", line[80] = "", part[32];
	s32 y = 216 - SN_SHOW_BAR - 14;
	s32 seen = 0;
	s32 star = m->who;
	for (s32 i = 0; i < m->links; i++)
	{
		seen += at >= (float)m->linkAt[i];
	}
	switch (m->kind)
	{
	case SN_MOMENT_CLOSE:
	{
		snprintf(title, sizeof(title), "PHOTO FINISH");
		// Everybody gets a line the moment they are across.
		const float first = SpecialNights_CrossingFrame(t, m->link[0]);
		for (s32 i = 0; i < m->links; i++)
		{
			const float when = SpecialNights_CrossingFrame(t, m->link[i]);
			if (at + 0.0001f < when)
			{
				continue;
			}
			// On the side to which they go: the names over the others don't get there.
			const s32 row = 34 + i * 16;
			const s32 x = (s->still && s->fromLeft) ? 212 : 24;
			SpecialNights_ShowText(SpecialNights_Nth(SpecialNights_FinishPlace(t, m->link[i])), x, row, FONT_SMALL, (i == 0) ? ORANGE : WHITE);
			SpecialNights_ShowText(SpecialNights_TapeName(t, m->link[i]), x + 50, row, FONT_SMALL, SpecialNights_TapeColor(t, m->link[i]));
			if (i > 0)
			{
				const s32 thousandths = (s32)((when - first) * 1000.0f / 30.0f + 0.5f);
				snprintf(part, sizeof(part), "+0.%03d", (int)((thousandths > 999) ? 999 : thousandths));
				SpecialNights_ShowText(part, x + 276, row, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
			}
		}
		break;
	}
	case SN_MOMENT_CHAIN:
		if (m->links > 1)
		{
			if (seen > 1)
			{
				snprintf(title, sizeof(title), "DISASTER CHAIN X%d", (int)seen);
			}
			else
			{
				snprintf(title, sizeof(title), "DISASTER");
			}
		}
		else
		{
			snprintf(title, sizeof(title), "%s", (m->link[0] == SN_LINK_FALL) ? "GRAVITY WINS" : "OUCH");
		}
		for (s32 i = 0; i < seen; i++)
		{
			const char *name = SpecialNights_LinkName(m, i, part, sizeof(part));
			char row[64];
			if ((m->linkBy[i] < SN_WORLD_KARTS) && (m->linkBy[i] != m->who))
			{
				snprintf(row, sizeof(row), "%s FROM %s", name, SpecialNights_TapeName(t, m->linkBy[i]));
			}
			else
			{
				snprintf(row, sizeof(row), "%s", name);
			}
			SpecialNights_ShowRow(row, 34 + i * 12, (i == seen - 1) ? ORANGE : WHITE);
		}
		if (!SpecialNights_StoryLine(s, at, seen > 0, line, sizeof(line)))
		{
			snprintf(line, sizeof(line), "%s", SpecialNights_TapeName(t, m->who));
		}
		SpecialNights_ShowPlacesLost(gGT, s, at);
		break;
	case SN_MOMENT_STRIKE:
	{
		const b32 fired = (m->link[0] == SN_HIT_BOMB) || (m->link[0] == SN_HIT_ROCKET) || (m->link[0] == SN_HIT_ORB);
		snprintf(title, sizeof(title), "%s %s", s_snHitNames[m->link[0]], fired ? "SHOT" : (SpecialNights_LiesInWait(m->link[0]) ? "TRAP" : "ATTACK"));
		if (!SpecialNights_StoryLine(s, at, seen > 0, line, sizeof(line)))
		{
			snprintf(line, sizeof(line), "%s GOT %s", SpecialNights_TapeName(t, m->who), SpecialNights_TapeName(t, m->whom));
		}
		SpecialNights_ShowPlacesLost(gGT, s, at);
		break;
	}
	case SN_MOMENT_BLOCK:
		// The second time everybody knows how it ends.
		snprintf(title, sizeof(title), "%s", ((seen == 0) && (s->flight > 0)) ? "INCOMING" : ((m->link[1] == SN_HIT_BOMB) ? "SHOT DOWN" : "NICE TRY"));
		if (!SpecialNights_StoryLine(s, at, seen > 0, line, sizeof(line)))
		{
			snprintf(line, sizeof(line), "%s STOPPED BY THE %s OF %s", s_snHitNames[m->link[0]], s_snHitNames[m->link[1]], SpecialNights_TapeName(t, m->who));
		}
		if (seen > 0)
		{
			SpecialNights_ShowStamp(gGT, "BLOCKED", LIME_GREEN);
		}
		break;
	case SN_MOMENT_STREAK:
		if (seen > 1)
		{
			snprintf(title, sizeof(title), "%s STREAK X%d", SpecialNights_MaskName(t, m->who), (int)seen);
		}
		else
		{
			snprintf(title, sizeof(title), "%s STREAK", SpecialNights_MaskName(t, m->who));
		}
		for (s32 i = 0; i < seen; i++)
		{
			SpecialNights_ShowRow(SpecialNights_TapeName(t, m->link[i]), 34 + i * 12, SpecialNights_TapeColor(t, m->link[i]));
		}
		snprintf(line, sizeof(line), "%s", SpecialNights_TapeName(t, m->who));
		SpecialNights_ShowCount(gGT, seen, 0xc, "RUN OVER", "RUN OVER");
		break;
	case SN_MOMENT_DELIVERY:
	case SN_MOMENT_SHAKEN:
		SpecialNights_ShowCrate(gGT, s, at, title, sizeof(title), line, sizeof(line));
		break;
	case SN_MOMENT_TOGETHER:
	{
		const char *weapon = s_snHitNames[m->other];
		if (!SpecialNights_StoryLine(s, at, seen > 0, line, sizeof(line)))
		{
			// One of the track's own crates has nobody to thank.
			snprintf(line, sizeof(line), "%s", (m->linkBy[0] < SN_WORLD_KARTS) ? SpecialNights_TapeName(t, m->linkBy[0]) : "WRONG PLACE, WRONG TIME");
		}
		if (seen > 1)
		{
			snprintf(title, sizeof(title), "%d WITH ONE %s", (int)seen, weapon);
			SpecialNights_ShowAtOnce(gGT, seen);
		}
		else
		{
			snprintf(title, sizeof(title), "ONE %s", weapon);
		}
		for (s32 i = 0; i < seen; i++)
		{
			// Under the stamp.
			SpecialNights_ShowRow(SpecialNights_TapeName(t, m->link[i]), 86 + i * 12, SpecialNights_TapeColor(t, m->link[i]));
		}
		break;
	}
	case SN_MOMENT_FIRE:
		star = SpecialNights_ShowFireCaption(gGT, s, at, title, sizeof(title), line, sizeof(line));
		break;
	case SN_MOMENT_PASSES:
		if (seen > 1)
		{
			snprintf(title, sizeof(title), "%d OVERTAKES", (int)seen);
		}
		else
		{
			snprintf(title, sizeof(title), "OVERTAKE");
		}
		if ((seen > 0) && (SpecialNights_PlaceAt(t, (s32)at, m->who) < m->onto + m->places))
		{
			snprintf(line, sizeof(line), "%s: %s TO %s", SpecialNights_TapeName(t, m->who), SpecialNights_Nth(m->onto + m->places),
			         SpecialNights_Nth(SpecialNights_PlaceAt(t, (s32)at, m->who)));
		}
		else
		{
			snprintf(line, sizeof(line), "%s: %s", SpecialNights_TapeName(t, m->who), SpecialNights_Nth(m->onto + m->places));
		}
		break;
	case SN_MOMENT_LEAD:
		snprintf(title, sizeof(title), "INTO THE LEAD");
		snprintf(line, sizeof(line), "%s PAST %s", SpecialNights_TapeName(t, m->who), SpecialNights_TapeName(t, m->whom));
		break;
	default:
		snprintf(title, sizeof(title), "FLYING HIGH");
		snprintf(line, sizeof(line), "%s: %d.%d SECONDS IN THE AIR", SpecialNights_TapeName(t, m->who), (int)((m->to - m->from) / 30),
		         (int)((m->to - m->from) % 30 / 3));
		break;
	}
	if (line[0] != 0)
	{
		SpecialNights_ShowText(line, 256, y, FONT_SMALL, JUSTIFY_CENTER | SpecialNights_TapeColor(t, star));
	}
	SpecialNights_ShowText(title, 256, 216 - SN_SHOW_BAR + 3, FONT_BIG, JUSTIFY_CENTER | ORANGE);
}

internal const char *SpecialNights_TrackName(s32 level)
{
	if (SlopCup_IsLevel(level))
	{
		return SlopCup_LevelName(level);
	}
	return ((level >= 0) && (level < NITRO_COURT)) ? sdata->lngStrings[data.metaDataLEV[level].name_LNG] : "";
}

internal void SpecialNights_DrawWatch(struct GameTracker *gGT, u32 *ot);

// What it is about and how to get out of it, before the first clip.
internal void SpecialNights_DrawCard(const struct SpecialNightsShot *s)
{
	const struct SpecialNightsTapeInfo *info = &s->tape->info;
	const char *cup =
	    (s_snShow.ofCup && (info->cup >= 0) && (info->cup < (s32)len(data.ArcadeCups))) ? sdata->lngStrings[data.ArcadeCups[info->cup].lngIndex_CupName] : NULL;
	SpecialNights_ShowText((cup != NULL) ? cup : SpecialNights_TrackName(info->level), 256, 66, FONT_SMALL, JUSTIFY_CENTER | WHITE);
	SpecialNights_ShowText((cup != NULL) ? "BEST OF THE CUP" : "BEST BITS", 256, 86, FONT_BIG, JUSTIFY_CENTER | ORANGE);
	SpecialNights_ShowText("* NEXT ONE   START: THAT'S ENOUGH", 256, 124, FONT_SMALL, JUSTIFY_CENTER | PERIWINKLE);
}

// While the stage is set.
internal void SpecialNights_DrawShowOver(struct GameTracker *gGT)
{
	const struct SpecialNightsShot *s = &s_snShow.shot[s_snShow.now];
	u32 *ot = gGT->backBuffer->otMem.uiOT;
	const s16 more = (s16)NativeDisplay_GetSideExtension(512);
	const Color black = {0};
	s32 bar = SN_SHOW_BAR;
	memset(&s_snShow.text, 0, sizeof(s_snShow.text));
	memset(&s_snShow.count, 0, sizeof(s_snShow.count));
	memset(&s_snShow.stamp, 0, sizeof(s_snShow.stamp));
	if (s_snShow.kind == SN_SHOW_WATCH)
	{
		SpecialNights_DrawWatch(gGT, ot);
	}
	else if (s_snShow.card > 0)
	{
		SpecialNights_DrawCard(s);
		bar = 108;
	}
	else
	{
		if (((s_snShow.age & 16) == 0) || (s_snShow.stopped > 0))
		{
			SpecialNights_ShowText("REPLAY", 24, 7, FONT_SMALL, RED);
		}
		if (s_snShow.kind == SN_SHOW_REEL)
		{
			char where[64];
			if (s->tape->info.cup >= 0)
			{
				snprintf(where, sizeof(where), "RACE %d: %s", (int)(s->tape->info.cupRace + 1), SpecialNights_TrackName(s->tape->info.level));
			}
			else
			{
				snprintf(where, sizeof(where), "%s", SpecialNights_TrackName(s->tape->info.level));
			}
			SpecialNights_ShowText(where, 488, 7, FONT_SMALL, JUSTIFY_RIGHT | WHITE);
			// A new clip opens like an eye.
			if (((s_snShow.now == 0) || (s_snShow.shot[s_snShow.now - 1].clip != s->clip)) && (s_snShow.frames < 12))
			{
				bar += (108 - SN_SHOW_BAR) * (12 - s_snShow.frames) * (12 - s_snShow.frames) / 144;
			}
		}
		SpecialNights_ShowCaption(gGT, s, s_snShow.at);
	}
	if (bar == SN_SHOW_BAR)
	{
		SpecialNights_ShowTags(gGT, s, s_snShow.at);
	}
	if ((s->moment.kind == SN_MOMENT_CLOSE) && s->still)
	{
		// The line that counts: the camera stands right on it.
		const Color thin = {.r = 230, .g = 40, .b = 30};
		RECT mark = {256, SN_SHOW_BAR, 1, 216 - 2 * SN_SHOW_BAR};
		CTR_Box_DrawClearBox(&mark, &thin, TRANS_50_DECAL, ot, &gGT->backBuffer->primMem);
	}
	RECT top = {(s16)-more, 0, (s16)(512 + 2 * more), (s16)bar};
	RECT bottom = {(s16)-more, (s16)(216 - bar), (s16)(512 + 2 * more), (s16)bar};
	CTR_Box_DrawSolidBox(&top, &black, ot, &gGT->backBuffer->primMem);
	CTR_Box_DrawSolidBox(&bottom, &black, ot, &gGT->backBuffer->primMem);
}

#endif
