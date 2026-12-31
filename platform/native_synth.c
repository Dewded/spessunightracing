#include <macros.h>
#include <platform/native_synth.h>

#include <math.h>
#include <string.h>

// Strings are the old trick of a short loop of noise that is smoothed a little each
// time round. Rain is noise as it comes, thunder noise with only its lowest left.

#define SYNTH_STRINGS    10
#define SYNTH_LOOP       1024
#define SYNTH_THUNDERS   3
#define SYNTH_SPLASHES   5
#define SYNTH_RAIN_LASTS (NATIVE_AUDIO_SAMPLE_RATE / 8) // frames after the last call

struct SynthString
{
	float loop[SYNTH_LOOP];
	int length, at;
	float rest; // the part of a sample the loop is too long for
	float last; // of the filter that tunes it
	float before;
	float loud; // what is left of it, roughly
	float keep; // from one time round to the next
	float left, right;
};

struct SynthThunder
{
	int wait;  // frames
	float age; // seconds, below 0 when there is none
	float loud;
	float low, lower;
	float roll, rollTo;
};

// Something heavy falls into something wet: a slap, a hollow gulp, and what comes down again.
struct SynthSplash
{
	float age; // seconds
	float loud, thick;
	float left, right;
	float low, lower, high; // of the noise
	float turn;             // of the gulp
};

global_variable struct
{
	struct SynthString string[SYNTH_STRINGS];
	int next;
	// What the box of a guitar does to them.
	float body[2][2][2]; // side, which tone, state

	struct SynthThunder thunder[SYNTH_THUNDERS];
	int nextThunder;

	struct SynthSplash splash[SYNTH_SPLASHES];
	int nextSplash;

	float rain, rainTo;
	int rainFor;
	float rainLow[2], rainHigh[2];
	float drop[2], dropAt[2], dropStep[2];
	u32 seed;
} s_synth;

internal float NativeSynth_Noise(void)
{
	// -1 to 1
	s_synth.seed = s_synth.seed * 1664525u + 1013904223u;
	return (float)(s32)s_synth.seed * (1.0f / 2147483648.0f);
}

void NativeSynth_Pluck(float hz, float loud, float pan)
{
	if ((hz < 45.0f) || (hz > 2400.0f) || (loud <= 0.0f))
	{
		return;
	}
	NativeAudio_LockOutput();
	struct SynthString *s = &s_synth.string[s_synth.next];
	s_synth.next = (s_synth.next + 1) % SYNTH_STRINGS;
	const float whole = (float)NATIVE_AUDIO_SAMPLE_RATE / hz - 0.5f; // the smoothing takes half a sample
	s->length = (int)whole;
	s->rest = whole - (float)s->length;
	s->at = 0;
	s->last = 0.0f;
	s->before = 0.0f;
	// Struck near one end: some of the overtones are missing.
	const int comb = s->length * 2 / 11 + 1;
	float raw[SYNTH_LOOP], soft = 0.0f, middle = 0.0f;
	for (int i = 0; i < s->length; i++)
	{
		soft += (NativeSynth_Noise() - soft) * 0.52f;
		raw[i] = soft;
	}
	for (int i = 0; i < s->length; i++)
	{
		s->loop[i] = raw[i] - 0.85f * raw[(i + s->length - comb) % s->length];
		middle += s->loop[i];
	}
	middle /= (float)s->length;
	for (int i = 0; i < s->length; i++)
	{
		s->loop[i] -= middle;
	}
	// High ones do not ring as long.
	s->keep = powf(0.001f, 1.0f / (hz * (5.2f - 2.4f * SDL_min(hz / 700.0f, 1.0f))));
	s->loud = SDL_min(loud, 1.0f);
	pan = SDL_clamp(pan, -1.0f, 1.0f);
	s->left = s->loud * sqrtf(0.5f - 0.42f * pan);
	s->right = s->loud * sqrtf(0.5f + 0.42f * pan);
	NativeAudio_UnlockOutput();
}

void NativeSynth_Thunder(float loud, float delay)
{
	NativeAudio_LockOutput();
	struct SynthThunder *t = &s_synth.thunder[s_synth.nextThunder];
	s_synth.nextThunder = (s_synth.nextThunder + 1) % SYNTH_THUNDERS;
	memset(t, 0, sizeof(*t));
	t->wait = (int)(SDL_clamp(delay, 0.0f, 8.0f) * (float)NATIVE_AUDIO_SAMPLE_RATE);
	t->loud = SDL_clamp(loud, 0.0f, 1.0f);
	t->roll = 1.0f;
	NativeAudio_UnlockOutput();
}

void NativeSynth_Splash(float loud, float pan, float thick)
{
	if (loud <= 0.01f)
	{
		return;
	}
	NativeAudio_LockOutput();
	struct SynthSplash *s = &s_synth.splash[s_synth.nextSplash];
	s_synth.nextSplash = (s_synth.nextSplash + 1) % SYNTH_SPLASHES;
	memset(s, 0, sizeof(*s));
	s->loud = SDL_clamp(loud, 0.0f, 1.0f);
	s->thick = SDL_clamp(thick, 0.0f, 1.0f);
	pan = SDL_clamp(pan, -1.0f, 1.0f);
	s->left = sqrtf(0.5f - 0.42f * pan);
	s->right = sqrtf(0.5f + 0.42f * pan);
	NativeAudio_UnlockOutput();
}

void NativeSynth_Rain(float loud)
{
	NativeAudio_LockOutput();
	s_synth.rainTo = SDL_clamp(loud, 0.0f, 1.0f);
	s_synth.rainFor = SYNTH_RAIN_LASTS;
	NativeAudio_UnlockOutput();
}

void NativeSynth_Silence(void)
{
	NativeAudio_LockOutput();
	memset(&s_synth, 0, sizeof(s_synth));
	NativeAudio_UnlockOutput();
}

internal void NativeSynth_AddStrings(float *left, float *right)
{
	float sum[2] = {0.0f, 0.0f};
	int any = 0;
	for (int i = 0; i < SYNTH_STRINGS; i++)
	{
		struct SynthString *s = &s_synth.string[i];
		if (s->loud < 0.0004f)
		{
			continue;
		}
		any = 1;
		const float now = s->loop[s->at];
		// Smoothed, and a little late where the loop is no whole number long.
		const float even = 0.5f * (now + s->last);
		s->last = now;
		const float late = even + (s->before - even) * s->rest;
		s->before = even;
		s->loop[s->at] = late * s->keep;
		if (++s->at >= s->length)
		{
			s->at = 0;
			s->loud *= s->keep;
		}
		sum[0] += now * s->left;
		sum[1] += now * s->right;
	}
	if (!any && (fabsf(s_synth.body[0][0][0]) + fabsf(s_synth.body[1][0][0]) < 0.0001f))
	{
		return;
	}
	for (int k = 0; k < 2; k++)
	{
		// Two broad tones of the box, at 105 and 215 Hz.
		local_persist const float tone[2][2] = {{0.01496f, 0.985f}, {0.03063f, 0.978f}};
		float box = 0.0f;
		for (int n = 0; n < 2; n++)
		{
			float *q = s_synth.body[k][n];
			q[0] = (q[0] + tone[n][0] * (sum[k] - q[1])) * tone[n][1];
			q[1] += tone[n][0] * q[0];
			box += q[0];
		}
		const float out = sum[k] * 0.62f + box * 0.9f;
		*((k == 0) ? left : right) += out * 7800.0f;
	}
}

internal void NativeSynth_AddThunder(float *left, float *right)
{
	for (int i = 0; i < SYNTH_THUNDERS; i++)
	{
		struct SynthThunder *t = &s_synth.thunder[i];
		if (t->loud <= 0.0f)
		{
			continue;
		}
		if (t->wait > 0)
		{
			t->wait--;
			continue;
		}
		const float noise = NativeSynth_Noise();
		t->age += 1.0f / (float)NATIVE_AUDIO_SAMPLE_RATE;
		// A crack, then it rolls around the hills for a while.
		const float crack = expf(-t->age * 9.0f), rumble = SDL_min(t->age * 9.0f, 1.0f) * expf(-t->age * 0.85f);
		t->rollTo = ((s_synth.seed >> 16) % 5200u == 0u) ? (0.35f + 0.65f * fabsf(NativeSynth_Noise())) : t->rollTo;
		t->rollTo = (t->rollTo <= 0.0f) ? 1.0f : t->rollTo;
		t->roll += (t->rollTo - t->roll) * 0.0004f;
		t->low += (noise - t->low) * (0.010f + 0.16f * crack);
		t->lower += (t->low - t->lower) * (0.016f + 0.30f * crack);
		const float out = t->lower * (crack * 1.5f + rumble * t->roll * 7.5f) * t->loud * 9500.0f;
		*left += out;
		*right += out * 0.86f + t->low * rumble * t->loud * 1400.0f;
		if (t->age > 7.0f)
		{
			t->loud = 0.0f;
		}
	}
}

internal void NativeSynth_AddSplashes(float *left, float *right)
{
	for (int i = 0; i < SYNTH_SPLASHES; i++)
	{
		struct SynthSplash *s = &s_synth.splash[i];
		if (s->loud <= 0.0f)
		{
			continue;
		}
		const float noise = NativeSynth_Noise();
		s->age += 1.0f / (float)NATIVE_AUDIO_SAMPLE_RATE;
		// Thick things sound lower, and nothing of them sprays.
		const float slap = expf(-s->age * 26.0f), spray = SDL_min(s->age * 14.0f, 1.0f) * expf(-s->age * 4.6f) * (1.0f - 0.72f * s->thick);
		const float bright = (0.10f + 0.34f * slap + 0.22f * spray) * (1.0f - 0.55f * s->thick);
		s->low += (noise - s->low) * bright;
		s->lower += (s->low - s->lower) * 0.05f;
		s->high += (s->low - s->lower - s->high) * 0.8f;
		// The hole it makes closes: a tone that rises.
		const float gulp = SDL_min(SDL_max(s->age - 0.045f, 0.0f) * 60.0f, 1.0f) * expf(-SDL_max(s->age - 0.045f, 0.0f) * (9.0f + 3.0f * s->thick));
		s->turn += (62.0f + 190.0f * SDL_min(s->age, 0.5f) * (1.0f - 0.45f * s->thick)) / (float)NATIVE_AUDIO_SAMPLE_RATE;
		const float out = (s->lower * slap * 3.2f + s->high * (slap * 1.1f + spray * 0.95f) + sinf(s->turn * 6.2831853f) * gulp * 0.62f) * s->loud * 7600.0f;
		*left += out * s->left;
		*right += out * s->right;
		if (s->age > 1.6f)
		{
			s->loud = 0.0f;
		}
	}
}

internal void NativeSynth_AddRain(float *left, float *right)
{
	if (s_synth.rainFor > 0)
	{
		s_synth.rainFor--;
	}
	else
	{
		s_synth.rainTo = 0.0f;
	}
	s_synth.rain += (s_synth.rainTo - s_synth.rain) * 0.00012f;
	if (s_synth.rain < 0.0008f)
	{
		return;
	}
	for (int k = 0; k < 2; k++)
	{
		const float noise = NativeSynth_Noise();
		s_synth.rainLow[k] += (noise - s_synth.rainLow[k]) * 0.30f;
		s_synth.rainHigh[k] += (s_synth.rainLow[k] - s_synth.rainHigh[k]) * 0.045f;
		float out = (s_synth.rainLow[k] - s_synth.rainHigh[k]) * 1500.0f + s_synth.rainHigh[k] * 1500.0f;
		// A few drops close by.
		if ((s_synth.drop[k] < 0.01f) && ((s_synth.seed >> 12) % 3400u == 0u))
		{
			s_synth.drop[k] = 0.3f + 0.7f * fabsf(NativeSynth_Noise());
			s_synth.dropAt[k] = 0.0f;
			s_synth.dropStep[k] = 0.16f + 0.24f * fabsf(NativeSynth_Noise());
		}
		if (s_synth.drop[k] >= 0.01f)
		{
			s_synth.dropAt[k] += s_synth.dropStep[k];
			s_synth.dropStep[k] *= 1.0006f;
			s_synth.drop[k] *= 0.993f;
			out += sinf(s_synth.dropAt[k]) * s_synth.drop[k] * 900.0f;
		}
		*((k == 0) ? left : right) += out * s_synth.rain;
	}
}

void NativeSynth_MixNoLock(int *left, int *right)
{
	float mix[2] = {0.0f, 0.0f};
	NativeSynth_AddStrings(&mix[0], &mix[1]);
	NativeSynth_AddThunder(&mix[0], &mix[1]);
	NativeSynth_AddRain(&mix[0], &mix[1]);
	NativeSynth_AddSplashes(&mix[0], &mix[1]);
	*left += (int)mix[0];
	*right += (int)mix[1];
}
