#include <common.h>

#include <SDL3/SDL.h>
#include <platform/native_folder.h>
#include <platform/native_screenshot.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#define NATIVE_SCREENSHOT_FOLDER   "screenshots"
#define NATIVE_SCREENSHOT_SHOWN_MS 1500

struct NativeScreenshot
{
	b32 wanted;
	b32 watched; // the frame to be taken was looked at from its start
	u64 until; // when the words on the screen go away
	SDL_Thread *writer;
	char path[128];
	char notes[128]; // what is in the picture
};

global_variable struct NativeScreenshot s_nativeScreenshot;

void NativeScreenshot_Request(void)
{
	s_nativeScreenshot.wanted = true;
}

b32 NativeScreenshot_JustTaken(void)
{
	return !s_nativeScreenshot.wanted && (SDL_GetTicks() < s_nativeScreenshot.until);
}

void NativeScreenshot_Finish(void)
{
	if (s_nativeScreenshot.writer != NULL)
	{
		SDL_WaitThread(s_nativeScreenshot.writer, NULL);
		s_nativeScreenshot.writer = NULL;
	}
}

// Packing the picture takes longer than a frame may, so the game doesn't wait for it.
internal int SDLCALL NativeScreenshot_Write(void *data)
{
	SDL_Surface *picture = (SDL_Surface *)data;
	const bool written = SDL_SavePNG(picture, s_nativeScreenshot.path);
	SDL_DestroySurface(picture);
	if (!written)
	{
		SDL_RemovePath(s_nativeScreenshot.path);
	}
	return written ? 0 : 1;
}

// The day and time, the track and how many play, as a file name.
internal void NativeScreenshot_Name(void)
{
	const time_t now = time(NULL);
	const struct tm *date = localtime(&now);
	char when[32] = "picture";
	char what[48];
	SDL_PathInfo info;

	if (date != NULL)
	{
		strftime(when, sizeof(when), "%Y-%m-%d_%H-%M-%S", date);
	}
	SpecialNights_ScreenshotName(what, sizeof(what));
	for (int i = 1; i < 100; i++)
	{
		char number[8] = "";
		if (i > 1)
		{
			snprintf(number, sizeof(number), "_%d", i);
		}
		snprintf(s_nativeScreenshot.path, sizeof(s_nativeScreenshot.path), "%s/%s%s_%s.png", NATIVE_SCREENSHOT_FOLDER, when, number, what);
		snprintf(s_nativeScreenshot.notes, sizeof(s_nativeScreenshot.notes), "%s/%s%s_%s.txt", NATIVE_SCREENSHOT_FOLDER, when, number, what);
		if (!SDL_GetPathInfo(s_nativeScreenshot.path, &info))
		{
			return;
		}
	}
}

void NativeScreenshot_BeforeSwap(int x, int y, int w, int h)
{
	SDL_Surface *picture;
	u8 *pixels;

	if (!s_nativeScreenshot.wanted)
	{
		return;
	}
	if (!s_nativeScreenshot.watched)
	{
		s_nativeScreenshot.watched = true;
		NativeGpu_CornerWatch(true);
		return;
	}
	s_nativeScreenshot.watched = false;
	NativeGpu_CornerWatch(false);
	s_nativeScreenshot.wanted = false;
	if ((w <= 0) || (h <= 0))
	{
		return;
	}
	NativeScreenshot_Finish();

	pixels = (u8 *)SDL_malloc((size_t)w * (size_t)h * 4);
	picture = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGB24);
	if ((pixels == NULL) || (picture == NULL) || !NativeFolder_Make(NATIVE_SCREENSHOT_FOLDER))
	{
		Platform_LogError("[CTR Native] Can't make a screenshot: %s\n", SDL_GetError());
		SDL_free(pixels);
		SDL_DestroySurface(picture);
		return;
	}

	glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
	glReadBuffer(GL_BACK);
	glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	for (int row = 0; row < h; row++)
	{
		// The graphics card counts rows from the bottom.
		const u8 *from = &pixels[(size_t)(h - 1 - row) * (size_t)w * 4];
		u8 *to = (u8 *)picture->pixels + (size_t)row * (size_t)picture->pitch;
		for (int i = 0; i < w; i++)
		{
			to[i * 3 + 0] = from[i * 4 + 0];
			to[i * 3 + 1] = from[i * 4 + 1];
			to[i * 3 + 2] = from[i * 4 + 2];
		}
	}
	SDL_free(pixels);

	NativeScreenshot_Name();
	Platform_LogWarn("[CTR Native] Screenshot %s, and what is in it: %s\n", s_nativeScreenshot.path, s_nativeScreenshot.notes);
	SpecialNights_ScreenshotNotes(s_nativeScreenshot.notes, s_nativeScreenshot.path, NativeGpu_CornerText());
	s_nativeScreenshot.until = SDL_GetTicks() + NATIVE_SCREENSHOT_SHOWN_MS;
	s_nativeScreenshot.writer = SDL_CreateThread(NativeScreenshot_Write, "screenshot", picture);
	if (s_nativeScreenshot.writer == NULL)
	{
		NativeScreenshot_Write(picture);
	}
}
