#ifndef NATIVE_SCREENSHOT_H
#define NATIVE_SCREENSHOT_H

// Pictures of the game (F12), as PNG files in the folder screenshots/.

// Takes the next frame that is drawn from start to end, exactly as the window shows it but
// without black bars. A text file with the same name says what is in it.
void NativeScreenshot_Request(void);
b32 NativeScreenshot_Wanted(void);

// Right before the window shows a finished frame: x y w h is the game's picture in it.
void NativeScreenshot_BeforeSwap(int x, int y, int w, int h);

// Waits for the last picture to be written.
void NativeScreenshot_Finish(void);

// Whether to say on the screen that a picture was taken. Never while one is asked for:
// the words would be in it.
b32 NativeScreenshot_JustTaken(void);

#endif
