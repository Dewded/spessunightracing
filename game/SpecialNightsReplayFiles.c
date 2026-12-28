#include <common.h>

// Special Nights replays, part 11: on disk (native builds only).
//
// Every race that is driven to its end goes to a file in replays/, next to the game.
// The latest SN_FILE_RECENT stay there by themselves (SN_FILE_RECENT_BOTS of nights with bots), and those somebody chose to
// keep for good. A file holds the tape as it is, without the whole worlds in
// between (they are worked out again when it is read), and nothing of the game's
// own data: models and pictures are only numbers in it. Writing is spread over many
// frames, so that nobody notices.

#if defined(CTR_NATIVE)

#include <platform/native_folder.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SN_FILE_FOLDER      "replays"
#define SN_FILE_PATTERN     "*.snr"
#define SN_FILE_BOTS        "-bots.snr" // how the names of races on a night with bots end
#define SN_FILE_WRITING     SN_FILE_FOLDER "/writing.tmp"
#define SN_FILE_MAGIC       "SPESSU-R"
#define SN_FILE_VERSION     1
#define SN_FILE_PER_FRAME   (256 * 1024) // bytes
#define SN_FILE_RECENT      16
#define SN_FILE_RECENT_BOTS 8 // counted for themselves: they push out nobody's real race
#define SN_FILE_MOST        256
#define SN_FILE_MOST_BYTES  (512u * 1024 * 1024)

struct SpecialNightsFileHead
{
	char magic[8];
	u32 version;
	u32 worldBytes, infoBytes, eventBytes; // of one: made by a different version of the game?
	u32 keep;
	u32 frames, events, used;
};

// The parts of a file after its head, in this order.
struct SpecialNightsFilePart
{
	const void *from;
	u32 bytes;
};
#define SN_FILE_PARTS 5

global_variable struct
{
	FILE *file;
	struct SpecialNightsTape *tape;
	struct SpecialNightsFilePart part[SN_FILE_PARTS];
	s32 at;   // part
	u32 done; // of it
	u32 sum;  // of everything after the head, the last part
	char name[NATIVE_FOLDER_NAME_BYTES];
	struct SpecialNightsFileHead head;
} s_snFileWriting;

struct SpecialNightsFileEntry
{
	char name[NATIVE_FOLDER_NAME_BYTES];
	struct SpecialNightsTapeInfo info;
	b32 keep;
	b32 readable; // by this version
	s32 frames;
};

internal u32 SpecialNights_FileSum(u32 sum, const void *from, u32 bytes)
{
	const u8 *p = (const u8 *)from;
	for (u32 i = 0; i < bytes; i++)
	{
		sum = (sum ^ p[i]) * 16777619u;
	}
	return sum;
}

internal void SpecialNights_FilePath(char *out, u32 bytes, const char *name)
{
	snprintf(out, bytes, SN_FILE_FOLDER "/%s", name);
}

internal b32 SpecialNights_ReadHead(FILE *file, struct SpecialNightsFileHead *head)
{
	return (fread(head, sizeof(*head), 1, file) == 1) && (memcmp(head->magic, SN_FILE_MAGIC, sizeof(head->magic)) == 0);
}

internal b32 SpecialNights_HeadFits(const struct SpecialNightsFileHead *head)
{
	return (head->version == SN_FILE_VERSION) && (head->worldBytes == sizeof(struct SpecialNightsWorld)) &&
	       (head->infoBytes == sizeof(struct SpecialNightsTapeInfo)) && (head->eventBytes == sizeof(struct SpecialNightsTapeEvent)) && (head->frames > 1) &&
	       (head->frames <= SN_TAPE_MAX_FRAMES) && (head->used > 0) && (head->used < SN_FILE_MOST_BYTES) &&
	       (head->events < SN_FILE_MOST_BYTES / sizeof(struct SpecialNightsTapeEvent));
}

// ---------------------------------------------------------------------- writing

// Only the latest stay, and those that are kept.
internal void SpecialNights_FileTidy(void)
{
	local_persist char s_names[SN_FILE_MOST][NATIVE_FOLDER_NAME_BYTES];
	const s32 count = NativeFolder_List(SN_FILE_FOLDER, SN_FILE_PATTERN, s_names, SN_FILE_MOST);
	s32 recent[2] = {0};
	// Their names are dates: the last one is the latest.
	for (s32 i = count - 1; i >= 0; i--)
	{
		char path[96];
		struct SpecialNightsFileHead head;
		SpecialNights_FilePath(path, sizeof(path), s_names[i]);
		FILE *file = fopen(path, "rb");
		if (file == NULL)
		{
			continue;
		}
		const b32 ours = SpecialNights_ReadHead(file, &head);
		fclose(file);
		const b32 bots = strstr(s_names[i], SN_FILE_BOTS) != NULL;
		if (ours && (head.keep == 0) && (++recent[bots ? 1 : 0] > (bots ? SN_FILE_RECENT_BOTS : SN_FILE_RECENT)))
		{
			remove(path);
		}
	}
}

internal void SpecialNights_FileGiveUp(void)
{
	Platform_LogError("[Special Nights] Can't write the replay %s\n", s_snFileWriting.name);
	fclose(s_snFileWriting.file);
	remove(SN_FILE_WRITING);
	memset(&s_snFileWriting, 0, sizeof(s_snFileWriting));
}

// Up to so many bytes more of the file that is being written.
internal void SpecialNights_FileWrite(u32 most)
{
	if (s_snFileWriting.file == NULL)
	{
		return;
	}
	while ((most > 0) && (s_snFileWriting.at < SN_FILE_PARTS))
	{
		const struct SpecialNightsFilePart *p = &s_snFileWriting.part[s_snFileWriting.at];
		const u32 left = p->bytes - s_snFileWriting.done;
		const u32 now = (left < most) ? left : most;
		if ((now > 0) && (fwrite((const u8 *)p->from + s_snFileWriting.done, 1, now, s_snFileWriting.file) != now))
		{
			SpecialNights_FileGiveUp();
			return;
		}
		if ((s_snFileWriting.at > 0) && (s_snFileWriting.at < SN_FILE_PARTS - 1))
		{
			s_snFileWriting.sum = SpecialNights_FileSum(s_snFileWriting.sum, (const u8 *)p->from + s_snFileWriting.done, now);
		}
		s_snFileWriting.done += now;
		most -= now;
		if (s_snFileWriting.done == p->bytes)
		{
			s_snFileWriting.at++;
			s_snFileWriting.done = 0;
		}
	}
	if (s_snFileWriting.at < SN_FILE_PARTS)
	{
		return;
	}
	// Somebody may have chosen to keep it in the meantime.
	char path[96];
	const u32 keep = s_snFileWriting.tape->keep;
	const b32 good = (fseek(s_snFileWriting.file, (long)offsetof(struct SpecialNightsFileHead, keep), SEEK_SET) == 0) &&
	                 (fwrite(&keep, sizeof(keep), 1, s_snFileWriting.file) == 1);
	const b32 closed = fclose(s_snFileWriting.file) == 0;
	SpecialNights_FilePath(path, sizeof(path), s_snFileWriting.name);
	if (good && closed && (rename(SN_FILE_WRITING, path) == 0))
	{
		snprintf(s_snFileWriting.tape->file, sizeof(s_snFileWriting.tape->file), "%s", s_snFileWriting.name);
		memset(&s_snFileWriting, 0, sizeof(s_snFileWriting));
		SpecialNights_FileTidy();
	}
	else
	{
		remove(SN_FILE_WRITING);
		memset(&s_snFileWriting, 0, sizeof(s_snFileWriting));
	}
}

// The tape's memory is about to go or to change (NULL: whichever is being written).
internal void SpecialNights_FileFinish(const struct SpecialNightsTape *t)
{
	if ((s_snFileWriting.file != NULL) && ((t == NULL) || (s_snFileWriting.tape == t)))
	{
		SpecialNights_FileWrite(0xffffffffu);
	}
}

internal void SpecialNights_FileStart(struct SpecialNightsTape *t)
{
	const time_t when = (time_t)t->info.when;
	const struct tm *date = localtime(&when);
	SpecialNights_FileFinish(NULL);
	if (t->broken || (t->frames < 2) || (date == NULL) || !NativeFolder_Make(SN_FILE_FOLDER))
	{
		return;
	}
	s_snFileWriting.file = fopen(SN_FILE_WRITING, "wb");
	if (s_snFileWriting.file == NULL)
	{
		Platform_LogError("[Special Nights] Can't write replays into " SN_FILE_FOLDER "\n");
		return;
	}
	strftime(s_snFileWriting.name, sizeof(s_snFileWriting.name), s_snBotNight ? "%Y-%m-%d_%H-%M-%S" SN_FILE_BOTS : "%Y-%m-%d_%H-%M-%S.snr", date);
	s_snFileWriting.tape = t;
	struct SpecialNightsFileHead *head = &s_snFileWriting.head;
	memcpy(head->magic, SN_FILE_MAGIC, sizeof(head->magic));
	head->version = SN_FILE_VERSION;
	head->worldBytes = sizeof(struct SpecialNightsWorld);
	head->infoBytes = sizeof(struct SpecialNightsTapeInfo);
	head->eventBytes = sizeof(struct SpecialNightsTapeEvent);
	head->frames = (u32)t->frames;
	head->events = (u32)t->events;
	head->used = t->used;
	s_snFileWriting.part[0] = (struct SpecialNightsFilePart){head, sizeof(*head)};
	s_snFileWriting.part[1] = (struct SpecialNightsFilePart){&t->info, sizeof(t->info)};
	s_snFileWriting.part[2] = (struct SpecialNightsFilePart){t->event, (u32)t->events * (u32)sizeof(*t->event)};
	s_snFileWriting.part[3] = (struct SpecialNightsFilePart){t->bytes, t->used};
	s_snFileWriting.part[4] = (struct SpecialNightsFilePart){&s_snFileWriting.sum, sizeof(s_snFileWriting.sum)};
}

// ---------------------------------------------------------------------- reading

internal b32 SpecialNights_InfoFits(const struct SpecialNightsTapeInfo *info)
{
	b32 fits = (SlopCup_IsLevel(info->level) || ((info->level >= 0) && (info->level < NITRO_COURT))) && (info->humans > 0) && (info->humans <= 4) &&
	           (info->cupRace >= 0) && (info->cupRace < SN_WORLD_KARTS);
	for (s32 i = 0; i < SN_WORLD_KARTS; i++)
	{
		fits = fits && (info->character[i] >= 0) && (info->character[i] <= NITROS_OXIDE);
	}
	return fits;
}

// All there are, the latest first.
internal s32 SpecialNights_FileList(struct SpecialNightsFileEntry *out, s32 most)
{
	local_persist char s_names[SN_FILE_MOST][NATIVE_FOLDER_NAME_BYTES];
	SpecialNights_FileFinish(NULL);
	const s32 names = NativeFolder_List(SN_FILE_FOLDER, SN_FILE_PATTERN, s_names, SN_FILE_MOST);
	s32 count = 0;
	for (s32 i = names - 1; (i >= 0) && (count < most); i--)
	{
		char path[96];
		struct SpecialNightsFileHead head;
		struct SpecialNightsFileEntry *e = &out[count];
		SpecialNights_FilePath(path, sizeof(path), s_names[i]);
		FILE *file = fopen(path, "rb");
		if (file == NULL)
		{
			continue;
		}
		if (SpecialNights_ReadHead(file, &head))
		{
			memset(e, 0, sizeof(*e));
			memcpy(e->name, s_names[i], sizeof(e->name));
			e->keep = head.keep != 0;
			e->frames = (s32)head.frames;
			e->readable = SpecialNights_HeadFits(&head) && (fread(&e->info, sizeof(e->info), 1, file) == 1) && SpecialNights_InfoFits(&e->info);
			for (s32 k = 0; k < SN_WORLD_KARTS; k++)
			{
				e->info.name[k][sizeof(e->info.name[k]) - 1] = 0;
			}
			count++;
		}
		fclose(file);
	}
	return count;
}

// Where each frame begins, and the whole worlds in between. False: the file is damaged.
internal b32 SpecialNights_TapeRebuild(struct SpecialNightsTape *t, s32 frames)
{
	u32 at = 0;
	memset(&t->last, 0, sizeof(t->last));
	t->frames = 0;
	t->keys = 0;
	u32 *start = (u32 *)SpecialNights_Grow(t->start, &t->frameRoom, frames + 1, sizeof(*start));
	if (start == NULL)
	{
		return false;
	}
	t->start = start;
	t->start[0] = 0;
	for (s32 f = 0; f < frames; f++)
	{
		const u32 size = SpecialNights_FrameBytes(t->bytes + at, t->bytes + t->used);
		if ((size == 0) || !SpecialNights_UnpackFrame((SpecialNightsWord *)&t->last, t->bytes + at, t->bytes + at + size) ||
		    (((f % SN_TAPE_KEY_FRAMES) == 0) && !SpecialNights_TapeKey(t, &t->last)))
		{
			return false;
		}
		at += size;
		t->start[f + 1] = at;
	}
	t->frames = frames;
	return at == t->used;
}

internal struct SpecialNightsTape *SpecialNights_FileRead(const char *name)
{
	char path[96];
	struct SpecialNightsFileHead head;
	u32 sum = 0;
	SpecialNights_FileFinish(NULL);
	SpecialNights_FilePath(path, sizeof(path), name);
	FILE *file = fopen(path, "rb");
	if (file == NULL)
	{
		return NULL;
	}
	struct SpecialNightsTape *t = SpecialNights_TapeNew();
	b32 good = (t != NULL) && SpecialNights_ReadHead(file, &head) && SpecialNights_HeadFits(&head);
	if (good)
	{
		// Not more memory than there is file, whatever its head says.
		const long here = ftell(file);
		good = (fseek(file, 0, SEEK_END) == 0) &&
		       ((s64)(ftell(file) - here) == (s64)sizeof(t->info) + (s64)head.events * (s64)sizeof(*t->event) + (s64)head.used + (s64)sizeof(sum)) &&
		       (fseek(file, here, SEEK_SET) == 0);
	}
	if (good)
	{
		t->event = (struct SpecialNightsTapeEvent *)malloc((size_t)head.events * sizeof(*t->event) + 1);
		t->bytes = (u8 *)malloc(head.used);
		t->eventRoom = (s32)head.events;
		t->room = head.used;
		good = (t->event != NULL) && (t->bytes != NULL) && (fread(&t->info, sizeof(t->info), 1, file) == 1) &&
		       (fread(t->event, sizeof(*t->event), head.events, file) == head.events) && (fread(t->bytes, 1, head.used, file) == head.used) &&
		       (fread(&sum, sizeof(sum), 1, file) == 1) &&
		       (sum == SpecialNights_FileSum(
		                   SpecialNights_FileSum(SpecialNights_FileSum(0, &t->info, sizeof(t->info)), t->event, head.events * (u32)sizeof(*t->event)), t->bytes,
		                   head.used));
	}
	fclose(file);
	if (good)
	{
		t->events = (s32)head.events;
		t->used = head.used;
		t->keep = head.keep != 0;
		snprintf(t->file, sizeof(t->file), "%s", name);
		good = SpecialNights_InfoFits(&t->info) && SpecialNights_TapeRebuild(t, (s32)head.frames);
	}
	if (!good)
	{
		Platform_LogError("[Special Nights] The replay %s is damaged or of another version\n", name);
		SpecialNights_TapeFree(t);
		return NULL;
	}
	return t;
}

internal void SpecialNights_FileKeep(const char *name, b32 keep)
{
	char path[96];
	const u32 value = keep ? 1u : 0u;
	if (name[0] == 0)
	{
		return;
	}
	SpecialNights_FilePath(path, sizeof(path), name);
	FILE *file = fopen(path, "r+b");
	if (file != NULL)
	{
		if (fseek(file, (long)offsetof(struct SpecialNightsFileHead, keep), SEEK_SET) == 0)
		{
			fwrite(&value, sizeof(value), 1, file);
		}
		fclose(file);
	}
}

internal void SpecialNights_TapeKeep(struct SpecialNightsTape *t, b32 keep)
{
	t->keep = keep;
	SpecialNights_FileKeep(t->file, keep); // or the writer sees to it
}

#endif
