#include <common.h>

#include <platform/native_crash.h>
#include <platform/native_log.h>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#if defined(_WIN32)
#include <platform/native_win32.h>
#elif defined(__GLIBC__)
#include <execinfo.h>
#endif

// The crash report. Everything is written out line by line, the surest things
// first: the game's memory may be damaged, and a second crash while reading it
// must not cost what is known by then.

#define NATIVE_CRASH_FRAMES 48

global_variable FILE *s_crashFile;
global_variable volatile s32 s_crashed; // one report, whatever else fails on the way

internal void NativeCrash_Line(const char *fmt, ...)
{
	char text[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(text, sizeof(text), fmt, args);
	va_end(args);
	Platform_LogError("[CTR Native] %s\n", text);
	if (s_crashFile != NULL)
	{
		fprintf(s_crashFile, "%s\n", text);
		fflush(s_crashFile);
	}
}

internal void NativeCrash_Open(void)
{
	fflush(stdout);
	Platform_LogTailTo(NULL);
	s_crashFile = fopen(NATIVE_CRASH_FILE, "w");
	const time_t now = time(NULL);
	const struct tm *t = localtime(&now);
	char when[32] = "";
	if (t != NULL)
	{
		strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", t);
	}
	NativeCrash_Line("---- THE GAME CRASHED ---- %s", when);
	NativeCrash_Line("version %s (%s)", CTR_NATIVE_VERSION, CTR_NATIVE_BUILD_ID);
}

internal void NativeCrash_Game(void)
{
	const struct GameTracker *gGT = sdata->gGT;
	NativeCrash_Line("state %d, loading %d, load running %d, pause picture %d, menu %p", (int)sdata->mainGameState, (int)sdata->Loading.stage,
	                 (int)sdata->load_inProgress, (int)sdata->pause_state, (void *)sdata->ptrActiveMenu);
	if (gGT == NULL)
	{
		return;
	}
	NativeCrash_Line("level %d (%d), mode %08x %08x, players %d, next %d, frame %d, lights %d, lap count %d", (int)gGT->levelID,
	                 (int)SlopCup_LevelID(gGT->levelID), (unsigned)gGT->gameMode1, (unsigned)gGT->gameMode2, (int)gGT->numPlyrCurrGame,
	                 (int)gGT->numPlyrNextGame, (int)gGT->timer, (int)gGT->trafficLightsTimer, (int)gGT->numLaps);
	for (s32 i = 0; i < 2; i++)
	{
		const struct PrimMem *m = &gGT->db[i].primMem;
		NativeCrash_Line("draw memory %d: %d of %d", (int)i, (int)((const char *)m->cursor - (const char *)m->start),
		                 (int)((const char *)m->end - (const char *)m->start));
	}
	if (sdata->gGamepads != NULL)
	{
		const struct GamepadBuffer *g = sdata->gGamepads->gamepad;
		NativeCrash_Line("controllers %d %d %d %d, buttons %x", g[0].ptrControllerPacket != NULL, g[1].ptrControllerPacket != NULL,
		                 g[2].ptrControllerPacket != NULL, g[3].ptrControllerPacket != NULL, (unsigned)sdata->AnyPlayerHold);
	}
	for (s32 i = 0; i < 8; i++)
	{
		const struct Driver *d = gGT->drivers[i];
		if (d != NULL)
		{
			NativeCrash_Line("driver %d: character %d, flags %08x, state %d, lap %d, bot seat %d", (int)i, (int)data.characterIDs[i],
			                 (unsigned)d->actionsFlagSet, (int)d->kartState, (int)d->lapIndex, (int)SpecialNights_BotSeat(i));
		}
	}
}

internal void NativeCrash_Close(void)
{
	if (s_crashFile != NULL)
	{
		fprintf(s_crashFile, "\nThe last lines of the log:\n");
		Platform_LogTailTo(s_crashFile);
		fclose(s_crashFile);
		s_crashFile = NULL;
	}
	Platform_LogError("[CTR Native] This is also in %s\n", NATIVE_CRASH_FILE);
	Platform_LogFlush();
}

#if defined(_WIN32)

// The few things needed from dbghelp.dll, which Windows has. (Its header is not
// made to be read next to the game's own names.)
struct NativeCrashAddress
{
	DWORD64 offset;
	WORD segment;
	int mode; // 3: flat
};

struct NativeCrashStackFrame // STACKFRAME64
{
	struct NativeCrashAddress pc, returns, frame, stack, backing;
	char rest[512];
};

struct NativeCrashSymbol // SYMBOL_INFO
{
	ULONG size;
	ULONG typeIndex;
	ULONG64 reserved[2];
	ULONG index, bytes;
	ULONG64 module;
	ULONG flags;
	ULONG64 value, address;
	ULONG reg, scope, tag, nameLength, nameMost;
	char name[256];
};

struct NativeCrashSource // IMAGEHLP_LINE64
{
	DWORD size;
	void *key;
	DWORD line;
	char *file;
	DWORD64 address;
};

typedef DWORD(WINAPI *NativeCrashSetOptions)(DWORD);
typedef BOOL(WINAPI *NativeCrashInit)(HANDLE, const char *, BOOL);
typedef BOOL(WINAPI *NativeCrashWalk)(DWORD, HANDLE, HANDLE, void *, void *, void *, void *, void *, void *);
typedef BOOL(WINAPI *NativeCrashFromAddress)(HANDLE, DWORD64, DWORD64 *, void *);
typedef BOOL(WINAPI *NativeCrashFromLine)(HANDLE, DWORD64, DWORD *, void *);

global_variable struct
{
	EXCEPTION_RECORD record;
	CONTEXT context;
	HANDLE thread;
	b32 known; // there is an exception; else only a place
	NativeCrashFromAddress symbol;
	NativeCrashFromLine line;
} s_crash;

internal const char *NativeCrash_Name(DWORD code)
{
	switch (code)
	{
	case EXCEPTION_ACCESS_VIOLATION:
		return "bad memory access";
	case EXCEPTION_STACK_OVERFLOW:
		return "stack overflow";
	case EXCEPTION_INT_DIVIDE_BY_ZERO:
		return "division by zero";
	case EXCEPTION_INT_OVERFLOW:
		return "division overflow";
	case EXCEPTION_ILLEGAL_INSTRUCTION:
		return "illegal instruction";
	case EXCEPTION_PRIV_INSTRUCTION:
		return "privileged instruction";
	case EXCEPTION_BREAKPOINT:
		return "breakpoint";
	case EXCEPTION_IN_PAGE_ERROR:
		return "page could not be read";
	case EXCEPTION_DATATYPE_MISALIGNMENT:
		return "misaligned access";
	case 0xC0000374:
		return "damaged heap";
	default:
		return "exception";
	}
}

internal void NativeCrash_Place(const char *what, DWORD64 at)
{
	char module[MAX_PATH] = "?";
	HMODULE base = NULL;
	const void *address = (const void *)(uintptr_t)at;
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &base) && (base != NULL))
	{
		GetModuleFileNameA(base, module, sizeof(module));
	}
	const char *slash = strrchr(module, '\\');
	const char *shortName = (slash != NULL) ? slash + 1 : module;

	struct NativeCrashSymbol symbol;
	struct NativeCrashSource source;
	DWORD64 into = 0;
	DWORD column = 0;
	memset(&symbol, 0, sizeof(symbol));
	memset(&source, 0, sizeof(source));
	symbol.size = 88;
	symbol.nameMost = sizeof(symbol.name) - 4;
	source.size = sizeof(source);
	const b32 named = (s_crash.symbol != NULL) && s_crash.symbol(GetCurrentProcess(), at, &into, &symbol);
	const b32 lined = (s_crash.line != NULL) && s_crash.line(GetCurrentProcess(), at, &column, &source) && (source.file != NULL);
	const char *file = "";
	if (lined)
	{
		const char *cut = strrchr(source.file, '\\');
		file = (cut != NULL) ? cut + 1 : source.file;
	}
	const unsigned offset = (unsigned)((uintptr_t)address - (uintptr_t)base);
	if (named && lined)
	{
		NativeCrash_Line("%s %s+0x%x  %s  %s:%u", what, shortName, offset, symbol.name, file, (unsigned)source.line);
	}
	else
	{
		NativeCrash_Line("%s %s+0x%x  %s", what, shortName, offset, named ? symbol.name : "");
	}
}

internal void NativeCrash_Stack(void)
{
	HMODULE help = LoadLibraryA("dbghelp.dll");
	NativeCrashWalk walk = NULL;
	void *table = NULL, *module = NULL;
	if (help != NULL)
	{
		const NativeCrashSetOptions options = (NativeCrashSetOptions)(void *)GetProcAddress(help, "SymSetOptions");
		const NativeCrashInit init = (NativeCrashInit)(void *)GetProcAddress(help, "SymInitialize");
		walk = (NativeCrashWalk)(void *)GetProcAddress(help, "StackWalk64");
		table = (void *)GetProcAddress(help, "SymFunctionTableAccess64");
		module = (void *)GetProcAddress(help, "SymGetModuleBase64");
		if (options != NULL)
		{
			options(0x2 | 0x4 | 0x10); // plain names, when needed, with lines
		}
		if ((init != NULL) && init(GetCurrentProcess(), NULL, TRUE))
		{
			s_crash.symbol = (NativeCrashFromAddress)(void *)GetProcAddress(help, "SymFromAddr");
			s_crash.line = (NativeCrashFromLine)(void *)GetProcAddress(help, "SymGetLineFromAddr64");
		}
	}
#if defined(_M_IX86) || defined(__i386__)
	CONTEXT c = s_crash.context;
	NativeCrash_Place("at", c.Eip);
	NativeCrash_Line("eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx", c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
	if (walk != NULL)
	{
		struct NativeCrashStackFrame frame;
		memset(&frame, 0, sizeof(frame));
		frame.pc.offset = c.Eip;
		frame.frame.offset = c.Ebp;
		frame.stack.offset = c.Esp;
		frame.pc.mode = frame.frame.mode = frame.stack.mode = 3;
		for (s32 i = 0; i < NATIVE_CRASH_FRAMES; i++)
		{
			if (!walk(IMAGE_FILE_MACHINE_I386, GetCurrentProcess(), s_crash.thread, &frame, &c, NULL, table, module, NULL) || (frame.pc.offset == 0))
			{
				break;
			}
			if (i > 0)
			{
				NativeCrash_Place("  from", frame.pc.offset);
			}
		}
	}
#else
	(void)walk;
	(void)table;
	(void)module;
#endif
}

// On a thread of its own: the one that crashed may have no stack left.
internal DWORD WINAPI NativeCrash_Report(void *unused)
{
	(void)unused;
	NativeCrash_Open();
	if (s_crash.known)
	{
		const EXCEPTION_RECORD *r = &s_crash.record;
		NativeCrash_Line("%s (%08lx)", NativeCrash_Name(r->ExceptionCode), r->ExceptionCode);
		if ((r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) && (r->NumberParameters >= 2))
		{
			NativeCrash_Line("%s address %08lx", (r->ExceptionInformation[0] == 0) ? "reading" : ((r->ExceptionInformation[0] == 1) ? "writing" : "running"),
			                 (unsigned long)r->ExceptionInformation[1]);
		}
	}
	else
	{
		NativeCrash_Line("the game stopped itself (see the line before this)");
	}
	NativeCrash_Stack();
	NativeCrash_Game();
	NativeCrash_Close();
	return 0;
}

internal void NativeCrash_Run(const EXCEPTION_RECORD *record, const CONTEXT *context)
{
	if (InterlockedExchange((volatile LONG *)&s_crashed, 1) != 0)
	{
		return;
	}
	s_crash.known = (record != NULL);
	if (record != NULL)
	{
		s_crash.record = *record;
	}
	s_crash.context = *context;
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_crash.thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
	HANDLE thread = CreateThread(NULL, 1 << 20, NativeCrash_Report, NULL, 0, NULL);
	if (thread != NULL)
	{
		WaitForSingleObject(thread, 30000);
	}
}

internal LONG WINAPI NativeCrash_Filter(EXCEPTION_POINTERS *e)
{
	NativeCrash_Run(e->ExceptionRecord, e->ContextRecord);
	return EXCEPTION_EXECUTE_HANDLER;
}

// Windows ends the game without asking the filter when the heap is damaged.
internal LONG WINAPI NativeCrash_First(EXCEPTION_POINTERS *e)
{
	if (e->ExceptionRecord->ExceptionCode == 0xC0000374)
	{
		NativeCrash_Run(e->ExceptionRecord, e->ContextRecord);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

internal void NativeCrash_Here(void)
{
	CONTEXT context;
	memset(&context, 0, sizeof(context));
	context.ContextFlags = CONTEXT_FULL;
	RtlCaptureContext(&context);
	NativeCrash_Run(NULL, &context);
}

internal void __cdecl NativeCrash_Abort(int signal)
{
	(void)signal;
	NativeCrash_Here();
}

#if defined(_MSC_VER)
internal void __cdecl NativeCrash_Parameter(const wchar_t *expression, const wchar_t *function, const wchar_t *file, unsigned line, uintptr_t reserved)
{
	(void)expression;
	(void)function;
	(void)file;
	(void)line;
	(void)reserved;
	NativeCrash_Here();
	TerminateProcess(GetCurrentProcess(), 3);
}
#endif

void NativeCrash_Install(void)
{
	ULONG guarantee = 32 * 1024;
	SetThreadStackGuarantee(&guarantee);
	SetUnhandledExceptionFilter(NativeCrash_Filter);
	AddVectoredExceptionHandler(0, NativeCrash_First);
	signal(SIGABRT, NativeCrash_Abort);
#if defined(_MSC_VER)
	_set_invalid_parameter_handler(NativeCrash_Parameter);
#endif
}

#elif defined(__GLIBC__)

internal void NativeCrash_Signal(int number)
{
	signal(number, SIG_DFL);
	if (s_crashed == 0)
	{
		void *frames[NATIVE_CRASH_FRAMES];
		s_crashed = 1;
		NativeCrash_Open();
		NativeCrash_Line("signal %d", number);
		const int count = backtrace(frames, NATIVE_CRASH_FRAMES);
		char **names = backtrace_symbols(frames, count);
		for (int i = 0; (names != NULL) && (i < count); i++)
		{
			NativeCrash_Line("  from %s", names[i]);
		}
		NativeCrash_Game();
		NativeCrash_Close();
	}
	raise(number);
}

void NativeCrash_Install(void)
{
	signal(SIGSEGV, NativeCrash_Signal);
	signal(SIGFPE, NativeCrash_Signal);
	signal(SIGILL, NativeCrash_Signal);
	signal(SIGABRT, NativeCrash_Signal);
}

#else

void NativeCrash_Install(void)
{
}

#endif

void NativeCrash_Test(void)
{
	volatile s32 *volatile nowhere = NULL;
	*nowhere = 1;
}
