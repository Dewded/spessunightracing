#ifndef NATIVE_PREFETCH_H
#define NATIVE_PREFETCH_H

// Asks the processor to fetch what lies at an address while it goes on with something
// else. A hint only: any address will do, and nothing changes but the time it takes.
#if defined(_MSC_VER)
#include <intrin.h>
#define NATIVE_PREFETCH(address) _mm_prefetch((const char *)(address), _MM_HINT_T0)
#else
#define NATIVE_PREFETCH(address) __builtin_prefetch((const void *)(address))
#endif

#endif
