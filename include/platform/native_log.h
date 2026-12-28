#ifndef NATIVE_LOG_H
#define NATIVE_LOG_H

#include <macros.h>

#include <stdio.h>

int Platform_LogSetPath(const char *path);
const char *Platform_LogGetPath(void);
void Platform_LogInit(const char *appName);
void Platform_LogShutdown(void);
void Platform_LogFlush(void);
// What was logged last; NULL: from now on what comes is not kept.
void Platform_LogTailTo(FILE *out);
void Platform_Log(const char *fmt, ...) CTR_PRINTF_FORMAT(1, 2);
void Platform_LogWarn(const char *fmt, ...) CTR_PRINTF_FORMAT(1, 2);
void Platform_LogError(const char *fmt, ...) CTR_PRINTF_FORMAT(1, 2);

#endif
