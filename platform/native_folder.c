#include <common.h>

#include <SDL3/SDL.h>
#include <platform/native_folder.h>

#include <stdlib.h>
#include <string.h>

b32 NativeFolder_Make(const char *path)
{
	return SDL_CreateDirectory(path);
}

internal int NativeFolder_Compare(const void *a, const void *b)
{
	return strcmp((const char *)a, (const char *)b);
}

s32 NativeFolder_List(const char *path, const char *pattern, char (*names)[NATIVE_FOLDER_NAME_BYTES], s32 most)
{
	int found = 0;
	s32 count = 0;
	char **list = SDL_GlobDirectory(path, pattern, 0, &found);
	if (list == NULL)
	{
		return 0;
	}
	for (int i = 0; (i < found) && (count < most); i++)
	{
		if (strlen(list[i]) < NATIVE_FOLDER_NAME_BYTES)
		{
			memcpy(names[count++], list[i], strlen(list[i]) + 1);
		}
	}
	SDL_free(list);
	qsort(names, (size_t)count, sizeof(names[0]), NativeFolder_Compare);
	return count;
}
