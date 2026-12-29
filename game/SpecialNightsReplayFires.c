#include <common.h>

// Special Nights replays, part 15: somebody puts an end to a long row of turbos (native
// builds only).
//
// Twenty turbos or more without the fire going out, and it still burns well: then a rocket
// comes. The tape has every turbo of a row and the frame in which the fire went out. If the
// driver was hit in that very frame, it was that. The clip has the number of turbos going up
// in flames until it is put out.

#if defined(CTR_NATIVE)

#include <math.h>
#include <string.h>

#define SN_FIRES_HOLY   20             // turbos in a row that make a story, with the fire of a turbo pad
#define SN_FIRES_PLAIN  30             // and without
#define SN_FIRES_LEFT   480            // ticks: with less it was about to go out by itself
#define SN_FIRES_COOL   22             // frames from the hit until the places lost take over
#define SN_FIRES_BEFORE 75.0f          // frames of the driver on fire, before anything else
#define SN_FIRES_FOOT   (SN_SHOW_FOOT) // the line the number stands on

// Whose fire it was.
internal s32 SpecialNights_FireVictim(const struct SpecialNightsMoment *m)
{
	return m->link[1];
}

// ------------------------------------------------------------------- finding them

// Who put it out, by the hit in the same frame. NULL: nobody did.
internal const struct SpecialNightsTapeEvent *SpecialNights_FirePutOut(const struct SpecialNightsTape *t, s32 out)
{
	const struct SpecialNightsTapeEvent *fire = &t->event[out];
	for (s32 i = out - 1; (i >= 0) && (t->event[i].frame >= fire->frame - 1); i--)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind == SN_EVENT_HIT) && (e->who == fire->who) && (e->by < SN_WORLD_KARTS) && (e->by != e->who) && (e->with < SN_HIT_WEAPON_COUNT))
		{
			return e;
		}
	}
	return NULL;
}

internal void SpecialNights_FindFires(struct SpecialNightsTape *t)
{
	for (s32 i = 0; i < t->events; i++)
	{
		const struct SpecialNightsTapeEvent *fire = &t->event[i];
		const b32 out = (fire->kind == SN_EVENT_FIRE) && (fire->value == 0);
		const s32 turbos = out ? fire->place[SN_FIRE_WAS] : 0;
		if (!out || !SpecialNights_IsPerson(t, fire->who) || (turbos < ((fire->with >= SN_FIRE_HOLY) ? SN_FIRES_HOLY : SN_FIRES_PLAIN)) ||
		    (fire->place[SN_FIRE_LEFT] < SN_FIRES_LEFT))
		{
			continue;
		}
		const struct SpecialNightsTapeEvent *hit = SpecialNights_FirePutOut(t, i);
		if (hit == NULL)
		{
			continue;
		}
		// It is the moment of whoever did it, unless that was one of the computer's drivers.
		const b32 person = SpecialNights_IsPerson(t, hit->by);
		struct SpecialNightsMoment m = {0};
		m.kind = SN_MOMENT_FIRE;
		m.who = person ? hit->by : hit->who;
		m.whom = person ? hit->who : hit->by;
		m.links = 1;
		m.link[0] = hit->with;
		m.link[1] = hit->who;
		m.link[2] = fire->with;
		m.linkBy[0] = hit->by;
		m.linkAt[0] = m.from = m.to = hit->frame;
		m.linkAt[1] = fire->place[SN_FIRE_HELD];
		m.other = (s16)turbos;
		m.flight = (s16)SpecialNights_FlightOfHit(t, hit);
		m.places = (s16)SpecialNights_PlacesLost(t, hit->who, hit->frame - 5, hit->frame, hit->frame + 3 * SN_SECOND);
		m.onto = (s16)SpecialNights_PlaceAt(t, hit->frame + 2 * SN_SECOND, m.who);
		m.score = (person ? 22.0f : 13.0f) + fminf(0.6f * (float)(turbos - SN_FIRES_HOLY), 18.0f) + ((fire->with >= SN_FIRE_HOLY) ? 0.0f : -6.0f) +
		          ((fire->with == SN_FIRE_BLUE) ? 4.0f : 0.0f) + 3.0f * (float)((m.places > 5) ? 5 : m.places);
		// The crate jumped onto the head some seconds before it went off: that is the same story.
		const b32 crate = (hit->with == SN_HIT_TNT) && (m.flight > 0) && (t->flight[m.flight - 1].caught > 0);
		const s32 began = crate ? (t->flight[m.flight - 1].caught - SN_CRATE_CATCH) : hit->frame;
		m.score = fmaxf(m.score, SpecialNights_Absorb(t, 1u << hit->who, hit->with, began, hit->frame + 2 * SN_SECOND) + 1.0f);
		SpecialNights_AddMoment(t, &m);
	}
}

// ------------------------------------------------------------------- the shots

// First the one who is on fire, then how it comes to an end, and then the end from the side.
internal void SpecialNights_FireShots(const struct GameTracker *gGT, struct SpecialNightsTape *t, const struct SpecialNightsMoment *m, s32 clip)
{
	const s32 victim = SpecialNights_FireVictim(m);
	const float hit = (float)m->linkAt[0];
	const s32 loss = SpecialNights_LastLoss(t, victim, m->linkAt[0] - 5, m->linkAt[0], m->linkAt[0] + 3 * SN_SECOND);
	const float end = fmaxf(hit + 60.0f, fminf((float)loss + 26.0f, hit + 90.0f));
	struct SpecialNightsShot *first = SpecialNights_NewShot(t, m, clip, hit - SN_FIRES_BEFORE, hit);
	const s32 told = s_snShow.shots;
	struct SpecialNightsShot *s;
	float story = hit - 50.0f;

	if (first == NULL)
	{
		return;
	}
	SpecialNights_StoryShots(gGT, t, m, clip, victim, hit);
	if (s_snShow.shots > told)
	{
		story = s_snShow.shot[told].from;
		// The hit itself is for the last camera.
		s = &s_snShow.shot[s_snShow.shots - 1];
		s->to = fminf(s->to, hit);
	}
	const float until = (s_snShow.shots > told) ? s_snShow.shot[s_snShow.shots - 1].to : story;
	if (hit - until > 20.0f)
	{
		// Somebody comes from behind, or a crate sits on a head and will go off.
		s = SpecialNights_NewShot(t, m, clip, until, hit);
		if (s != NULL)
		{
			s->who = (u8)victim;
			s->camera = (u8)SpecialNights_FrontOr(s, SN_CAMERA_ORBIT);
			s->slowWide = 10.0f;
			SpecialNights_Slow(s, hit);
		}
	}
	// From behind: that is where the fire is.
	first->who = (u8)victim;
	first->camera = SN_CAMERA_CHASE;
	first->to = fmaxf(story, 1.0f);
	first->from = fmaxf(first->to - SN_FIRES_BEFORE, 0.0f);

	s = SpecialNights_NewShot(t, m, clip, hit - 14.0f, end);
	if (s != NULL)
	{
		s->who = (u8)victim;
		s->counts = true;
		SpecialNights_AimShot(gGT, s, hit - 14.0f, end - 4.0f, 0.4f, SN_CAMERA_ORBIT);
		s->speed = 0.8f;
		s->slowWide = 18.0f;
		SpecialNights_Slow(s, hit);
	}
}

// -------------------------------------------------------------------- on the screen

// How many turbos in a row somebody has at a moment of the tape, and with which fire.
internal s32 SpecialNights_FiresAt(const struct SpecialNightsTape *t, s32 who, float at, s32 *fire)
{
	s32 turbos = 0;
	for (s32 i = 0; (i < t->events) && ((float)t->event[i].frame <= at); i++)
	{
		const struct SpecialNightsTapeEvent *e = &t->event[i];
		if ((e->kind == SN_EVENT_FIRE) && (e->who == who))
		{
			turbos = e->value;
			*fire = e->with;
		}
	}
	return turbos;
}

// What is left of a fire: its smoke, and the last sparks.
internal void SpecialNights_DrawFireSmoke(const struct SpecialNightsTmPen *pen, s32 since, s32 fire)
{
	const float t = (float)since / 26.0f;
	const float foot = (float)(pen->foot - SN_TM_BAR);
	SpecialNights_TmSparks(pen, (float)pen->wide * 0.5f, foot - 16.0f, since, 26, 52.0f, SpecialNights_TmFire((enum SpecialNightsFire)fire)->core);
	for (s32 i = 0; (i < 10) && (t < 1.0f); i++)
	{
		const float part = ((float)i + 0.5f) / 10.0f;
		const float x = (float)pen->wide * (0.5f + (part - 0.5f) * (1.0f + 0.5f * t)) + 10.0f * t * (SpecialNights_TmNoise((u32)i, 31) - 0.5f);
		const float y = foot - 8.0f - (26.0f + 30.0f * SpecialNights_TmNoise((u32)i, 33)) * sqrtf(t);
		const float light = 88.0f * (1.0f - t) * (1.0f - t);
		SpecialNights_TmPuff(pen, x, y, 26.0f + 22.0f * t, (s32)(t * 4.0f), SpecialNights_TmColor(light, light, light), SN_TM_ADD);
	}
}

// The number of turbos in a row, in flames. at the hit it is put out and falls down.
// Returns the frames since then, -1: it burns.
internal s32 SpecialNights_ShowFires(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at)
{
	static const s16 s_look[] = {SILVER, ORANGE, PAPU_YELLOW, BLUE};
	static const char *s_name[] = {"", "ON FIRE", "HOLY FIRE", "BLUE FIRE"};
	const struct SpecialNightsMoment *m = &s->moment;
	const b32 out = at >= (float)m->linkAt[0];
	s32 fire = m->link[2];
	s32 turbos = out ? m->other : SpecialNights_FiresAt(s->tape, SpecialNights_FireVictim(m), at, &fire);
	// The last camera begins a little before the one before it stopped.
	turbos = (turbos < s_snShow.fires) ? s_snShow.fires : turbos;
	fire = ((fire > SN_FIRE_NONE) && (fire <= SN_FIRE_BLUE)) ? fire : SN_FIRE_TURBO;
	if (turbos < 2)
	{
		return -1;
	}
	if (turbos != s_snShow.fires)
	{
		if (s_snShow.fires > 0)
		{
			OtherFX_Play_LowLevel(0x67, 0, HowlSfx_Pack(0x80, (u32)(0x88 + 4 * (turbos % 10)), 0xa0, 0));
		}
		s_snShow.fires = turbos;
		s_snShow.firesAt = s_snShow.age;
	}
	if (out && (s_snShow.outAt == 0))
	{
		s_snShow.outAt = s_snShow.age;
	}
	const s32 since = out ? (s_snShow.age - s_snShow.outAt) : -1;

	char number[8];
	snprintf(number, sizeof(number), "%d", (int)turbos);
	const float size = (turbos < 100) ? 2.6f : 2.0f;
	const s32 wide = SpecialNights_JuiceWidth(number, FONT_BIG, size);
	const s32 middle = SN_SHOW_COUNT + 6;
	struct SpecialNightsTmPen pen = {0};
	pen.gGT = gGT;
	pen.edge = middle + wide / 2 + 6;
	pen.end = 512 + NativeDisplay_GetSideExtension(512);
	pen.wide = wide + 12;
	pen.foot = SN_FIRES_FOOT + SN_TM_BAR - 4;
	pen.time = (u32)s_snShow.age;
	pen.grow = 1.7f;

	struct SpecialNightsJuice j = SpecialNights_JuiceAt(SN_JUICE_FALL + (out ? since : (s_snShow.age - s_snShow.firesAt)), out ? 1.0f : 0.6f);
	s32 x = middle, foot = SN_FIRES_FOOT;
	s32 look = s_look[fire];
	if (out)
	{
		// Up a little, and then down it goes.
		x += 2 * since;
		foot += (s32)(0.42f * (float)(since * since) - 3.2f * (float)since);
		look = SILVER;
	}
	if (foot < 216 + 50)
	{
		SpecialNights_DrawJuicy(gGT, number, x, foot, FONT_BIG, size, look, &j);
		SpecialNights_DrawJuicy(gGT, "x", x - wide / 2 - 10, foot - 6, FONT_SMALL, 1.7f, look, &j);
	}
	if (out)
	{
		SpecialNights_DrawFireSmoke(&pen, since, fire);
	}
	else
	{
		static const float s_heat[] = {0.0f, 0.5f, 0.75f, 1.0f};
		struct SpecialNightsTurboMeter meter = {0};
		RECT place = {(s16)(middle - wide / 2 - 24), SN_SHOW_BAR, (s16)(wide + 40), SN_FIRES_FOOT + 14 - SN_SHOW_BAR};
		meter.fire = (enum SpecialNightsFire)fire;
		meter.reserves = 4 * 960;
		meter.shown = 4.0f;
		meter.heat = s_heat[fire];
		meter.turbos = turbos;
		meter.gainAge = s_snShow.age - s_snShow.firesAt;
		SpecialNights_ShowText(s_name[fire], middle, SN_FIRES_FOOT + 4, FONT_SMALL, JUSTIFY_CENTER | look);
		SpecialNights_DrawFlame(&pen, &meter);
		s_snShow.count = place;
	}
	return since;
}

// Returns whose colour the line has.
internal s32 SpecialNights_ShowFireCaption(struct GameTracker *gGT, const struct SpecialNightsShot *s, float at, char *title, u32 titleBytes, char *line,
                                           u32 lineBytes)
{
	const struct SpecialNightsMoment *m = &s->moment;
	const struct SpecialNightsTape *t = s->tape;
	const char *victim = SpecialNights_TapeName(t, SpecialNights_FireVictim(m));
	const s32 since = SpecialNights_ShowFires(gGT, s, at);
	if (since >= 0)
	{
		snprintf(title, titleBytes, "STREAK ENDED AT X%d", (int)m->other);
		snprintf(line, lineBytes, "%s GOT %s", SpecialNights_TapeName(t, m->linkBy[0]), victim);
		SpecialNights_ShowStamp(gGT, "PUT OUT", RED);
		if (since >= SN_FIRES_COOL)
		{
			SpecialNights_ShowPlacesLost(gGT, s, at);
		}
		return m->linkBy[0];
	}
	snprintf(title, titleBytes, "UNSTOPPABLE");
	const b32 story = SpecialNights_StoryLine(s, at, false, line, lineBytes);
	if (!story)
	{
		// For how long it has been burning.
		const s32 tenths = m->linkAt[1] - (s32)(((float)m->linkAt[0] - at) / 3.0f);
		if (tenths > 0)
		{
			snprintf(line, lineBytes, "%s: %d.%d SEC ON FIRE", victim, (int)(tenths / 10), (int)(tenths % 10));
		}
		else
		{
			snprintf(line, lineBytes, "%s", victim);
		}
	}
	if ((m->link[0] == SN_HIT_TNT) && (m->flight > 0) && (at >= (float)t->flight[m->flight - 1].caught) && (t->flight[m->flight - 1].caught > 0))
	{
		SpecialNights_ShowFuse(gGT, (float)m->linkAt[0] - at);
	}
	return story ? m->linkBy[0] : SpecialNights_FireVictim(m);
}

#endif
