#include <common.h>

#include "SlopCup.h"

#include <math.h>
#include <platform/native_rt.h>
#include <platform/native_synth.h>

// Slop Cup: weather that changes while a race goes on. The light of every kind of
// weather is baked while loading; from one to the next the corners' colours, the
// sky and the split screens' bands are mixed, a slice of them each frame.

#if defined(CTR_NATIVE)

#define SLOP_WEATHER_SLICES 8        // frames for all corners to follow
#define SLOP_WEATHER_CHANGE 13000.0f // milliseconds from one kind to the next
#define SLOP_FLASH_LONG     620.0f   // milliseconds
#define SLOP_BOLT_POINTS    12

global_variable struct
{
	struct SlopRgb *light[SLOP_WEATHERS]; // of every corner
	struct SlopRgb *sky[SLOP_WEATHERS];   // of every corner of the dome
	s32 kinds;                            // 1: the weather stays as it is
	s32 domeCorners;

	float at; // 0 the first kind, 1 the second …
	float written;
	s32 slice;     // the next to be written
	s32 slicesDue; // how many until all are

	float untilFlash; // milliseconds
	float flashFor;   // since the last one
	b32 flashing;
	u32 strikes;
	struct SlopV3 bolt[SLOP_BOLT_POINTS];

	struct SlopDaylight now;
	struct Level *level; // whose bands are ours
	struct RainBuffer rain[4];
} s_slopWeather;

float SlopCup_WeatherAt(void)
{
	return (s_slopWeather.kinds > 1) ? s_slopWeather.at : 0.0f;
}

// How hard it rains, 0 to 1.
float SlopCup_Rain(void)
{
	return Slop_Step(0.35f, 1.0f, SlopCup_WeatherAt());
}

// How bright the sky is from lightning, 0 to 1.
float SlopCup_Flash(void)
{
	if (!s_slopWeather.flashing)
	{
		return 0.0f;
	}
	const float t = s_slopWeather.flashFor;
	// Twice, the second time slower to go.
	const float first = Slop_Step(90.0f, 40.0f, t), second = Slop_Step(130.0f, 160.0f, t) * Slop_Step(SLOP_FLASH_LONG, 200.0f, t);
	return SLOP_MAX(first, 0.85f * second);
}

// A little of everything between two kinds of weather.
internal struct SlopDaylight Slop_MixDaylight(const struct SlopDaylight *a, const struct SlopDaylight *b, float t)
{
	struct SlopDaylight d = *a;
	const struct
	{
		struct SlopRgb *out;
		const struct SlopRgb *from, *to;
	} colors[] = {
	    {&d.below, &a->below, &b->below}, {&d.horizon, &a->horizon, &b->horizon}, {&d.zenith, &a->zenith, &b->zenith}, {&d.sun, &a->sun, &b->sun},
	    {&d.top, &a->top, &b->top},       {&d.middle, &a->middle, &b->middle},    {&d.low, &a->low, &b->low},          {&d.ground, &a->ground, &b->ground}};
	for (s32 i = 0; i < (s32)len(colors); i++)
	{
		*colors[i].out = Slop_Mix(*colors[i].from, *colors[i].to, t);
	}
	return d;
}

internal struct SlopRgb Slop_MixKinds(struct SlopRgb *const kinds[SLOP_WEATHERS], s32 i, float at)
{
	const s32 k = SLOP_MIN((s32)at, SLOP_MAX(s_slopWeather.kinds - 2, 0));
	return (s_slopWeather.kinds > 1) ? Slop_Mix(kinds[k][i], kinds[k + 1][i], at - (float)k) : kinds[0][i];
}

// The colour of one of the track's corners, as it is now.
internal struct SlopRgb Slop_CornerColor(s32 i)
{
	const float flash = 0.95f * SlopCup_Flash();
	const struct SlopRgb c = Slop_MixKinds(s_slopWeather.light, i, SlopCup_WeatherAt());
	return (flash > 0.0f) ? Slop_Rgb(c.r + (c.r * 0.7f + 0.10f) * flash, c.g + (c.g * 0.8f + 0.12f) * flash, c.b + (c.b + 0.16f) * flash) : c;
}

// The colours of some of the track's corners, as they are now.
internal void Slop_WriteColors(s32 first, s32 end)
{
	for (s32 i = first; i < end; i++)
	{
		struct LevVertex *v = &s_slopLevel.verts[i];
		const struct SlopRgb c = Slop_CornerColor(i);
		v->color_hi[0] = (u8)Slop_Clamp(c.r * 128.0f, 6.0f, 255.0f);
		v->color_hi[1] = (u8)Slop_Clamp(c.g * 128.0f, 6.0f, 255.0f);
		v->color_hi[2] = (u8)Slop_Clamp(c.b * 128.0f, 8.0f, 255.0f);
		v->color_hi[3] = 0;
		memcpy(v->color_lo, v->color_hi, sizeof(v->color_lo));
	}
	// Water goes on from these.
	for (s32 i = 0; i < SlopCup_Track()->rippleCount; i++)
	{
		struct SCVert *r = &s_slopLevel.ripples[i];
		const s32 vertex = (s32)(r->v - s_slopLevel.verts);
		if ((vertex >= first) && (vertex < end))
		{
			memcpy(&r->offset_color_rgba, r->v->color_hi, sizeof(r->offset_color_rgba));
		}
	}
}

internal u32 Slop_ClearWord(struct SlopRgb c)
{
	return (u32)(Slop_Clamp(c.r, 0.0f, 1.0f) * 255.0f) | ((u32)(Slop_Clamp(c.g, 0.0f, 1.0f) * 255.0f) << 8) |
	       ((u32)(Slop_Clamp(c.b, 0.0f, 1.0f) * 255.0f) << 16);
}

// Split screens get no dome, only this: the sky in three bands.
internal void Slop_WriteBands(struct Level *lev)
{
	const struct SlopDaylight *light = &s_slopWeather.now;
	const float flash = 0.55f * SlopCup_Flash();
	const struct SlopRgb white = {0.86f, 0.90f, 1.0f};
	const u32 top = Slop_ClearWord(Slop_Mix(light->top, white, flash)), middle = Slop_ClearWord(Slop_Mix(light->middle, white, flash)),
	          low = Slop_ClearWord(Slop_Mix(light->low, white, flash)), ground = Slop_ClearWord(light->ground);
	lev->configFlags = (SlopCup_Track()->rippleCount > 0) ? 5 : 1; // 4: its water is of the kind that sways
	lev->clearColorRGBA = top;
	memset(lev->clearColor, 0, sizeof(lev->clearColor));
	for (s32 i = 0; i < 2; i++)
	{
		const u32 c = (i == 0) ? top : ground;
		lev->clearColor[i].rgb[0] = (char)(c & 0xff);
		lev->clearColor[i].rgb[1] = (char)((c >> 8) & 0xff);
		lev->clearColor[i].rgb[2] = (char)((c >> 16) & 0xff);
		lev->clearColor[i].enable = 1;
	}
	lev->glowGradient[0].pointFrom = 210;
	lev->glowGradient[0].pointTo = 70;
	lev->glowGradient[0].colorFrom = top;
	lev->glowGradient[0].colorTo = middle;
	lev->glowGradient[1].pointFrom = 70;
	lev->glowGradient[1].pointTo = 0;
	lev->glowGradient[1].colorFrom = middle;
	lev->glowGradient[1].colorTo = low;
	lev->glowGradient[2].pointFrom = 0;
	lev->glowGradient[2].pointTo = -60;
	lev->glowGradient[2].colorFrom = low;
	lev->glowGradient[2].colorTo = ground;
}

internal void Slop_WriteDome(void)
{
	const float at = SlopCup_WeatherAt(), flash = 0.55f * SlopCup_Flash();
	const struct SlopRgb white = {0.86f, 0.90f, 1.0f};
	for (s32 i = 0; i < s_slopWeather.domeCorners; i++)
	{
		struct ShortVertex *v = &s_slopLevel.sky.ptrVertex[i];
		const struct SlopRgb c = Slop_Mix(Slop_MixKinds(s_slopWeather.sky, i, at), white, flash);
		v->Color.r = (u8)Slop_Clamp(c.r * 255.0f, 0.0f, 255.0f);
		v->Color.g = (u8)Slop_Clamp(c.g * 255.0f, 0.0f, 255.0f);
		v->Color.b = (u8)Slop_Clamp(c.b * 255.0f, 0.0f, 255.0f);
	}
}

// What the ray tracer is told: less sun and more sky under clouds, and where the sun is.
internal void Slop_TellRayTracer(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	if (s_slopWeather.kinds < 2)
	{
		NativeRt_SetWeather(NULL);
		return;
	}
	const float at = SlopCup_WeatherAt();
	const s32 k = SLOP_MIN((s32)at, s_slopWeather.kinds - 2);
	const struct SlopDaylight *a = course->weather[k], *b = course->weather[k + 1];
	const float t = at - (float)k;
	// The sun changes its place while clouds hide it.
	const struct SlopDaylight *first = course->weather[0], *near = (at < 1.0f) ? first : b;
	const struct SlopRgb sun = Slop_Mix(a->sun, b->sun, t);
	const float all = sun.r + sun.g + sun.b, before = first->sun.r + first->sun.g + first->sun.b, strength = all / before;
	const struct NativeRtWeather w = {
	    .azimuth = near->azimuth,
	    .elevation = near->elevation,
	    .turned = near != first,
	    .sun = Slop_Clamp(strength, 0.0f, 1.0f),
	    .sky = 1.0f + 0.75f * Slop_Clamp(1.0f - strength, 0.0f, 1.0f),
	    .color = {sun.r / first->sun.r / strength, sun.g / first->sun.g / strength, sun.b / first->sun.b / strength},
	    .flash = SlopCup_Flash(),
	};
	NativeRt_SetWeather(&w);
}

// Everything at once.
internal void Slop_WriteWeather(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	const float at = SlopCup_WeatherAt();
	const s32 k = SLOP_MIN((s32)at, SLOP_MAX(s_slopWeather.kinds - 2, 0));
	s_slopWeather.now = (s_slopWeather.kinds > 1) ? Slop_MixDaylight(course->weather[k], course->weather[k + 1], at - (float)k) : *course->light;
	if (s_slopWeather.level != NULL)
	{
		Slop_WriteBands(s_slopWeather.level);
	}
	if (s_slopWeather.kinds > 1)
	{
		Slop_WriteDome();
	}
	Slop_TellRayTracer();
	s_slopWeather.written = at;
}

// The level whose sky it is.
void SlopCup_WeatherFor(struct Level *lev)
{
	s_slopWeather.level = lev;
	Slop_WriteWeather();
}

void SlopCup_SetWeather(float at)
{
	s_slopWeather.at = Slop_Clamp(at, 0.0f, (float)(s_slopWeather.kinds - 1));
	s_slopWeather.flashing = false;
	s_slopWeather.untilFlash = 1500.0f;
	s_slopWeather.strikes = 0;
	s_slopWeather.slicesDue = 0;
	Slop_WriteColors(0, SlopCup_Track()->vertCount);
	Slop_WriteWeather();
	memset(s_slopWeather.rain, 0, sizeof(s_slopWeather.rain));
}

// A corner that is lit by nothing but itself.
void SlopCup_SetCornerLight(s32 corner, struct SlopRgb c)
{
	for (s32 k = 0; k < s_slopWeather.kinds; k++)
	{
		s_slopWeather.light[k][corner] = c;
	}
	Slop_WriteColors(corner, corner + 1);
}

// ------------------------------------------------------------------ what is heard

// How near the nearest camera is, and on which side of it.
internal float Slop_Ears(struct SlopV3 p, float *pan)
{
	const struct GameTracker *gGT = GAME_TRACKER;
	float nearest = 1e9f;
	*pan = 0.0f;
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const struct PushBuffer *pb = &gGT->pushBuffer[i];
		const struct SlopV3 off = Slop_Sub(p, Slop_V3((float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z));
		const float far = Slop_Length(off), turn = (float)pb->rot.y * (6.2831853f / 4096.0f);
		if (far < nearest)
		{
			nearest = far;
			*pan = (gGT->numPlyrCurrGame == 1) ? 0.8f * (off.x * cosf(turn) - off.z * sinf(turn)) / SLOP_MAX(far, 400.0f) : 0.0f;
		}
	}
	return nearest;
}

internal float Slop_Volume(void)
{
	return (float)(howl_VolumeGet(HOWL_VOLUME_TYPE_FX) & 0xff) / 255.0f;
}

// One of the guitar's strings, with this much of it cut off.
internal void Slop_Pluck(s32 string, float part, struct SlopV3 p, b32 played)
{
	float pan;
	const float far = Slop_Ears(p, &pan), loud = (played ? 1.0f : 0.5f) * Slop_Clamp(1.15f - far / 5200.0f, 0.0f, 1.0f);
	// A chord that is pleasant wherever it is touched: E minor with a seventh.
	local_persist const float open[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
	local_persist const float step[5] = {1.0f, 1.189207f, 1.334840f, 1.498307f, 1.781797f};
	const s32 fret = (s32)Slop_Clamp(part * 10.0f, 0.0f, 9.0f);
	NativeSynth_Pluck(open[string] * step[fret % 5] * ((fret > 4) ? 2.0f : 1.0f), loud * Slop_Volume(), pan);
}

// ------------------------------------------------------------------ lightning

internal void Slop_Strike(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	const struct SlopV3 to = (course->strike != NULL) ? course->strike(s_slopWeather.strikes) : Slop_V3(0.0f, 0.0f, 0.0f);
	const s32 seed = (s32)s_slopWeather.strikes * 17;
	const struct SlopV3 from = {to.x + 2600.0f * (Slop_Hash(seed, 1, 71) - 0.5f), 7400.0f, to.z + 2600.0f * (Slop_Hash(seed, 2, 71) - 0.5f)};
	for (s32 i = 0; i < SLOP_BOLT_POINTS; i++)
	{
		const float t = (float)i / (SLOP_BOLT_POINTS - 1), loose = ((i == 0) || (i == SLOP_BOLT_POINTS - 1)) ? 0.0f : 620.0f * (1.1f - t);
		s_slopWeather.bolt[i] =
		    Slop_Add(Slop_LerpV3(from, to, t), Slop_V3(loose * (Slop_Hash(seed, i, 73) - 0.5f), 0.0f, loose * (Slop_Hash(seed, i, 75) - 0.5f)));
	}
	s_slopWeather.flashing = true;
	s_slopWeather.flashFor = 0.0f;
	s_slopWeather.strikes++;
	float pan;
	const float far = Slop_Ears(to, &pan);
	NativeSynth_Thunder(Slop_Volume() * Slop_Clamp(1.1f - far / 26000.0f, 0.45f, 1.0f), far / 15000.0f);
}

// ------------------------------------------------------------------ frame by frame

internal void Slop_ShowWeather(float ms)
{
	if (s_slopWeather.kinds < 2)
	{
		return;
	}
	if (ms > 0.0f)
	{
		NativeSynth_Rain(Slop_Volume() * SlopCup_Rain() * (0.6f + 0.4f * Slop_Clamp(s_slopWeather.at - 1.0f, 0.0f, 1.0f)));
	}
	const s32 corners = SlopCup_Track()->vertCount;
	const b32 flashed = s_slopWeather.flashing;
	if (s_slopWeather.flashing)
	{
		s_slopWeather.flashFor += ms;
		s_slopWeather.flashing = s_slopWeather.flashFor < SLOP_FLASH_LONG;
	}
	if ((s_slopWeather.at > 1.55f) && (ms > 0.0f))
	{
		s_slopWeather.untilFlash -= ms;
		if (s_slopWeather.untilFlash <= 0.0f)
		{
			Slop_Strike();
			s_slopWeather.untilFlash = 3800.0f + 5200.0f * Slop_Hash((s32)s_slopWeather.strikes, 3, 77);
		}
	}
	if (flashed || s_slopWeather.flashing)
	{
		Slop_WriteColors(0, corners);
		Slop_WriteWeather();
		s_slopWeather.slicesDue = 0;
		return;
	}
	if (s_slopWeather.at != s_slopWeather.written)
	{
		Slop_WriteWeather();
		s_slopWeather.slicesDue = SLOP_WEATHER_SLICES;
	}
	if (s_slopWeather.slicesDue > 0)
	{
		const s32 k = s_slopWeather.slice++ % SLOP_WEATHER_SLICES;
		Slop_WriteColors(corners * k / SLOP_WEATHER_SLICES, corners * (k + 1) / SLOP_WEATHER_SLICES);
		s_slopWeather.slicesDue--;
	}
}

// In a race it goes by the lap of the player in front; the last lap has the last kind.
internal void Slop_DriveWeather(float ms)
{
	const struct GameTracker *gGT = GAME_TRACKER;
	s32 lap = 0;
	for (s32 i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		const struct Driver *d = gGT->drivers[i];
		lap = (d != NULL) ? SLOP_MAX(lap, (s32)d->lapIndex) : lap;
	}
	const float kinds = (float)(s_slopWeather.kinds - 1);
	const float want = Slop_Clamp(kinds * (float)lap / (float)SLOP_MAX((s32)gGT->numLaps - 1, 1), 0.0f, kinds);
	s_slopWeather.at = SLOP_MIN(s_slopWeather.at + ms / SLOP_WEATHER_CHANGE, SLOP_MAX(want, s_slopWeather.at));
	Slop_ShowWeather(ms);
}

// A replay knows how the weather was.
void SlopCup_ReplayWeather(float at, float ms)
{
	if (fabsf(at - s_slopWeather.at) > 0.1f)
	{
		SlopCup_SetWeather(at);
		return;
	}
	s_slopWeather.at = Slop_Clamp(at, 0.0f, (float)(s_slopWeather.kinds - 1));
	Slop_ShowWeather(ms);
}

// ------------------------------------------------------------------ in the picture

internal void Slop_DrawAdded(struct PushBuffer *pb, struct PrimMem *primMem, const struct SlopSeen *seen, const u32 *color)
{
	POLY_G4 *poly = (POLY_G4 *)primMem->cursor;
	CtrGpu_WriteColorCode(&poly->r0, 0x3a000000u | color[0]);
	CtrGpu_WriteColorCode(&poly->r1, color[1]);
	CtrGpu_WriteColorCode(&poly->r2, color[2]);
	CtrGpu_WriteColorCode(&poly->r3, color[3]);
	CtrGpu_WritePackedXY(&poly->x0, seen[0].xy);
	CtrGpu_WritePackedXY(&poly->x1, seen[1].xy);
	CtrGpu_WritePackedXY(&poly->x2, seen[2].xy);
	CtrGpu_WritePackedXY(&poly->x3, seen[3].xy);
	u32 *ot = &pb->ptrOT[SLOP_MIN(SLOP_MAX((SLOP_MIN(seen[0].z, seen[2].z) >> 6) - 2, 1), 0x3fe)];
	CtrGpu_LinkPacket24(ot, &poly->tag, poly, 0x08000000);
	struct CtrGpuDrawModePacket *mode = (struct CtrGpuDrawModePacket *)(poly + 1);
	mode->drawMode = 0xe1000220u; // adds
	mode->terminator = 0;
	CtrGpu_LinkPacket24(ot, &mode->tag, mode, 0x02000000);
	primMem->cursor = mode + 1;
}

// A line as wide as it says, facing the camera, that adds its light to the picture.
// thin: how much of its width is gone at the end. soft: it fades towards its sides.
internal void Slop_DrawRibbon(struct PushBuffer *pb, struct PrimMem *primMem, const struct SlopV3 *line, const struct SlopRgb *c, s32 points, float wide,
                              float thin, b32 soft)
{
	const struct SlopV3 eye = {(float)pb->pos.x, (float)pb->pos.y, (float)pb->pos.z};
	struct SlopSeen seen[2][3];
	SlopCup_LoadCamera(pb);
	for (s32 i = 0; i < points; i++)
	{
		const struct SlopV3 way = Slop_Sub(line[SLOP_MIN(i + 1, points - 1)], line[SLOP_MAX(i - 1, 0)]), off = Slop_Sub(line[i], eye);
		const struct SlopV3 side = Slop_Mul(Slop_Unit(Slop_Cross(way, off)), wide * (1.0f - thin * (float)i / (float)points));
		seen[1][0] = SlopCup_Project(Slop_Sub(off, side));
		seen[1][1] = SlopCup_Project(off);
		seen[1][2] = SlopCup_Project(Slop_Add(off, side));
		const u32 near = Slop_ClearWord(c[SLOP_MAX(i - 1, 0)]) & 0xffffffu, far = Slop_ClearWord(c[i]) & 0xffffffu;
		for (s32 k = 0; (k < (soft ? 2 : 1)) && (i > 0); k++)
		{
			const s32 last = soft ? (k + 1) : 2;
			const struct SlopSeen quad[4] = {seen[0][k], seen[0][last], seen[1][k], seen[1][last]};
			const u32 color[4] = {(soft && (k == 0)) ? 0u : near, (soft && (k == 1)) ? 0u : near, (soft && (k == 0)) ? 0u : far, (soft && (k == 1)) ? 0u : far};
			if (quad[0].ok && quad[1].ok && quad[2].ok && quad[3].ok)
			{
				Slop_DrawAdded(pb, primMem, quad, color);
			}
		}
		memcpy(seen[0], seen[1], sizeof(seen[0]));
	}
}

internal void Slop_DrawBolt(struct PushBuffer *pb, struct PrimMem *primMem)
{
	const float flash = SlopCup_Flash();
	if (flash < 0.12f)
	{
		return;
	}
	struct SlopRgb halo[SLOP_BOLT_POINTS], core[SLOP_BOLT_POINTS];
	for (s32 i = 0; i < SLOP_BOLT_POINTS; i++)
	{
		halo[i] = Slop_Scale(Slop_Rgb(0.26f, 0.30f, 0.62f), flash);
		core[i] = Slop_Scale(Slop_Rgb(1.0f, 1.0f, 1.0f), flash);
	}
	Slop_DrawRibbon(pb, primMem, s_slopWeather.bolt, halo, SLOP_BOLT_POINTS, 190.0f, 0.6f, true);
	Slop_DrawRibbon(pb, primMem, s_slopWeather.bolt, core, SLOP_BOLT_POINTS, 34.0f, 0.6f, false);
}

internal void Slop_DrawRain(struct GameTracker *gGT, s32 view)
{
	struct RainBuffer *rain = &s_slopWeather.rain[view];
	const float hard = SlopCup_Rain();
	if ((hard <= 0.0f) && (rain->numParticles_curr == 0))
	{
		return;
	}
	const s32 paused = (s32)(gGT->gameMode1 & PAUSE_ALL);
	const s32 most = (gGT->numPlyrCurrGame > 2) ? 150 : ((gGT->numPlyrCurrGame == 2) ? 260 : 520);
	const float storm = Slop_Clamp(SlopCup_WeatherAt() - 1.0f, 0.0f, 1.0f);
	const s32 fall = -(s32)(104.0f + 46.0f * storm), wind = (s32)(10.0f + 40.0f * storm);
	u32 *words = (u32 *)(void *)rain;
	rain->numParticles_max = (s16)((float)most * hard);
	rain->vanishRate = 4;
	words[4] = ((u32)wind & 0xffffu) | ((u32)fall << 16);
	words[5] = (u32)(wind / 2);
	rain->colorRGBA_top = 0x00181410u;
	rain->colorRGBA_bottom = (storm > 0.5f) ? 0x00605048u : 0x00584c40u;
	rain->fillMode = (int)0xe1000220u;
	rain->offsetOT = 6;
	RenderWeather(&gGT->pushBuffer[view], &gGT->backBuffer->primMem, rain, (u8)gGT->numPlyrCurrGame, paused);
}

// ------------------------------------------------------------------ while loading

void SlopCup_WeatherRoom(void)
{
	const struct SlopCourse *course = SlopCup_Course();
	memset(&s_slopWeather, 0, sizeof(s_slopWeather));
	s_slopWeather.kinds = SLOP_MAX(SLOP_MIN(course->weathers, SLOP_WEATHERS), 1);
	for (s32 k = 0; k < s_slopWeather.kinds; k++)
	{
		s_slopWeather.light[k] = SlopCup_Alloc((u32)SlopCup_Track()->vertCount * sizeof(struct SlopRgb));
	}
}

// For the colours of the dome's corners.
struct SlopRgb *SlopCup_SkyRoom(s32 kind, s32 corners)
{
	s_slopWeather.domeCorners = corners;
	s_slopWeather.sky[kind] = SlopCup_Alloc((u32)corners * sizeof(struct SlopRgb));
	return s_slopWeather.sky[kind];
}

const struct SlopDaylight *SlopCup_DaylightOf(s32 kind)
{
	const struct SlopCourse *course = SlopCup_Course();
	return (course->weathers > kind) ? course->weather[kind] : course->light;
}

s32 SlopCup_Weathers(void)
{
	return s_slopWeather.kinds;
}

struct SlopRgb *SlopCup_LightOf(s32 kind)
{
	return s_slopWeather.light[kind];
}

#endif
