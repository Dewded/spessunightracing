#include "platform/native_log.h"

#include <macros.h>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#ifdef _WIN32
#include "platform/native_win32.h"
#endif

global_variable FILE *s_logStream = NULL;
global_variable char s_logPath[512]; // TODO(aalhendi): yeah this is an issue waiting to happen. w/e

// The last of what was logged, for a crash report.
#define PLATFORM_LOG_TAIL 6144
global_variable char s_logTail[PLATFORM_LOG_TAIL];
global_variable unsigned s_logTailAt;
global_variable int s_logTailClosed;
global_variable SDL_Mutex *s_logLock; // the game and the drawing both have something to say

internal void Platform_LogKeep(const char *text)
{
	if (s_logTailClosed)
	{
		return;
	}
	for (; *text != '\0'; text++)
	{
		s_logTail[s_logTailAt++ % PLATFORM_LOG_TAIL] = *text;
	}
}

void Platform_LogTailTo(FILE *out)
{
	if (out == NULL)
	{
		s_logTailClosed = 1;
		return;
	}
	const unsigned count = (s_logTailAt < PLATFORM_LOG_TAIL) ? s_logTailAt : PLATFORM_LOG_TAIL;
	for (unsigned i = s_logTailAt - count; i != s_logTailAt; i++)
	{
		fputc(s_logTail[i % PLATFORM_LOG_TAIL], out);
	}
}

internal void Platform_LogWrite(FILE *consoleStream, const char *text)
{
	FILE *stream = (consoleStream != NULL) ? consoleStream : stdout;

#ifdef _WIN32
	OutputDebugStringA(text);
#endif

	SDL_LockMutex(s_logLock);
	fputs(text, stream);
	Platform_LogKeep(text);

	if (s_logStream != NULL)
	{
		fputs(text, s_logStream);
		fflush(s_logStream);
	}
	SDL_UnlockMutex(s_logLock);
}

internal void Platform_LogV(FILE *consoleStream, const char *fmt, va_list args)
{
	char text[4096];
	int written = vsnprintf(text, sizeof(text), fmt, args);

	if (written < 0)
	{
		return;
	}

	text[sizeof(text) - 1] = '\0';
	Platform_LogWrite(consoleStream, text);
}

int Platform_LogSetPath(const char *path)
{
	if (s_logStream != NULL)
	{
		return 0;
	}

	if ((path == NULL) || (path[0] == '\0'))
	{
		s_logPath[0] = '\0';
		return 1;
	}

	int written = snprintf(s_logPath, sizeof(s_logPath), "%s", path);
	if ((written < 0) || ((size_t)written >= sizeof(s_logPath)))
	{
		s_logPath[0] = '\0';
		fprintf(stderr, "[CTR Native] Error: log path is too long\n");
		return 0;
	}

	return 1;
}

const char *Platform_LogGetPath(void)
{
	return s_logPath;
}

void Platform_LogInit(const char *appName)
{
	s_logLock = SDL_CreateMutex();
	if (s_logPath[0] == '\0')
	{
		int written = snprintf(s_logPath, sizeof(s_logPath), "%s.log", appName);

		if ((written < 0) || ((size_t)written >= sizeof(s_logPath)))
		{
			fprintf(stderr, "[CTR Native] Error: log filename is too long\n");
			s_logPath[0] = '\0';
			return;
		}
	}

	s_logStream = fopen(s_logPath, "wb");

	if (s_logStream == NULL)
	{
		fprintf(stderr, "[CTR Native] Error: cannot create log file '%s'\n", s_logPath);
	}
}

void Platform_LogShutdown(void)
{
	Platform_LogWarn("---- LOG CLOSED ----\n");

	if (s_logStream != NULL)
	{
		fclose(s_logStream);
	}

	s_logStream = NULL;
	SDL_DestroyMutex(s_logLock);
	s_logLock = NULL;
}

void Platform_LogFlush(void)
{
	SDL_LockMutex(s_logLock);
	if (s_logStream != NULL)
	{
		fflush(s_logStream);
	}
	SDL_UnlockMutex(s_logLock);
}

void Platform_Log(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	Platform_LogV(stdout, fmt, args);
	va_end(args);
}

void Platform_LogWarn(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	Platform_LogV(stdout, fmt, args);
	va_end(args);
}

void Platform_LogError(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	Platform_LogV(stderr, fmt, args);
	va_end(args);
}
