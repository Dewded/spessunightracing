#ifndef NATIVE_CRASH_H
#define NATIVE_CRASH_H

// When the game crashes: what it died of, where in the code, and what was going
// on in the game, to the console, the log and NATIVE_CRASH_FILE.
#define NATIVE_CRASH_FILE "crash-report.txt"

void NativeCrash_Install(void);
// Crashes on purpose, to see that a report comes out of it.
void NativeCrash_Test(void);

#endif
