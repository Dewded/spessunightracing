#ifndef NATIVE_FOLDER_H
#define NATIVE_FOLDER_H

// Folders next to the game: made when needed, and what is in them.

#define NATIVE_FOLDER_NAME_BYTES 64

b32 NativeFolder_Make(const char *path);

// The names of the files in it that match (* and ?), in the order of the alphabet.
// Names that don't fit are left out. Returns how many there are in `names`.
s32 NativeFolder_List(const char *path, const char *pattern, char (*names)[NATIVE_FOLDER_NAME_BYTES], s32 most);

#endif
