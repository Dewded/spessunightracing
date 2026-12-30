#include <common.h>

#include "SlopCup.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <platform/native_folder.h>
#include <platform/native_quickstart.h>

// Slop Cup, for whoever builds a track: --texture-sheets writes what the disc's tracks have
// on their ground and walls to numbered pictures, the most used first, and quits. A track
// of ours can then ask for one by its number (see SpecialNightsDiscPictures.c). They come
// from the player's own disc and are only for looking at: never commit them.

#if defined(CTR_NATIVE)

#define SLOP_SHEET_FOLDER  "screenshots"
#define SLOP_SHEET_FACE    96 // pixels
#define SLOP_SHEET_LABEL   20
#define SLOP_SHEET_GAP     4
#define SLOP_SHEET_COLUMNS 8
#define SLOP_SHEET_ROWS    8
#define SLOP_SHEET_PAGES   2
#define SLOP_SHEET_MOST    4096

struct SlopSheetEntry
{
	u32 number;
	s32 block; // the first one
	s32 count, moving;
	float area, up;
	struct SlopRgb light;
	u8 terrain;
	s32 w, h;
};

struct SlopSheets
{
	struct SnDiscFace room;
	struct SlopSheetEntry entry[SLOP_SHEET_MOST];
	s32 entries;
	u16 picture[SLOP_SHEET_FACE * 2 * SLOP_SHEET_FACE * 2];
};

internal int Slop_SheetOrder(const void *a, const void *b)
{
	const float left = ((const struct SlopSheetEntry *)a)->area, right = ((const struct SlopSheetEntry *)b)->area;
	return (left < right) - (left > right);
}

internal void Slop_SheetGather(struct SlopSheets *s, const struct Level *lev)
{
	const struct mesh_info *mesh = lev->ptr_mesh_info;
	s->entries = 0;
	for (s32 i = 0; i < mesh->numQuadBlock; i++)
	{
		const struct QuadBlock *q = &mesh->ptrQuadBlockArray[i];
		const u32 number = Slop_GuestQuadFits(mesh, q) ? SpecialNights_DiscBlockNumber(q, &s->room) : 0;
		s32 k = 0;
		if (number == 0)
		{
			continue;
		}
		while ((k < s->entries) && (s->entry[k].number != number))
		{
			k++;
		}
		if (k >= SLOP_SHEET_MOST)
		{
			continue;
		}
		struct SlopSheetEntry *e = &s->entry[k];
		if (k == s->entries)
		{
			s->entries++;
			memset(e, 0, sizeof(*e));
			e->number = number;
			e->block = i;
			e->terrain = q->terrain_type;
			SpecialNights_DiscFace(q->ptr_texture_mid[0], &s->room);
			e->w = s->room.w;
			e->h = s->room.h;
		}
		const struct SlopV3 a = Slop_GuestCorner(mesh, q, 0), b = Slop_GuestCorner(mesh, q, 1), c = Slop_GuestCorner(mesh, q, 2),
		                    d = Slop_GuestCorner(mesh, q, 3);
		const struct SlopV3 n = Slop_Cross(Slop_Sub(d, a), Slop_Sub(c, b));
		const float size = Slop_Length(n) * 0.5f;
		e->count++;
		e->moving += Slop_IsMoving(q->ptr_texture_mid[0]) ? 1 : 0;
		e->area += size;
		e->up += fabsf(n.y) * 0.5f;
		for (s32 v = 0; v < 9; v++)
		{
			const u8 *color = mesh->ptrVertexArray[q->index[v]].color_hi;
			e->light.r += (float)color[0] / 9.0f;
			e->light.g += (float)color[1] / 9.0f;
			e->light.b += (float)color[2] / 9.0f;
		}
	}
	qsort(s->entry, (size_t)s->entries, sizeof(s->entry[0]), Slop_SheetOrder);
}

internal void Slop_SheetDot(SDL_Surface *page, s32 x, s32 y, s32 r, s32 g, s32 b)
{
	if ((x >= 0) && (y >= 0) && (x < page->w) && (y < page->h))
	{
		u8 *to = (u8 *)page->pixels + (size_t)y * (size_t)page->pitch + (size_t)x * 3;
		to[0] = (u8)Slop_Clamp((float)r, 0.0f, 255.0f);
		to[1] = (u8)Slop_Clamp((float)g, 0.0f, 255.0f);
		to[2] = (u8)Slop_Clamp((float)b, 0.0f, 255.0f);
	}
}

internal void Slop_SheetText(SDL_Surface *page, s32 x, s32 y, s32 size, const char *text)
{
	for (; *text != '\0'; text++, x += 6 * size)
	{
		const u8 *glyph = Slop_Glyph(*text);
		for (s32 i = 0; (glyph != NULL) && (i < 5 * size * 7 * size); i++)
		{
			const s32 px = i % (5 * size), py = i / (5 * size);
			if (Slop_GlyphCell(glyph, px / size, py / size))
			{
				Slop_SheetDot(page, x + px, y + py, 255, 255, 255);
			}
		}
	}
}

// One piece of ground, its number and, beside that, the light it stands in.
internal void Slop_SheetCell(struct SlopSheets *s, SDL_Surface *page, const struct mesh_info *mesh, s32 index, s32 x, s32 y)
{
	const struct SlopSheetEntry *e = &s->entry[index];
	const s32 side = SLOP_SHEET_FACE * 2;
	char label[32];
	if (!SpecialNights_DiscBlockPicture(&mesh->ptrQuadBlockArray[e->block], &s->room, s->picture, SLOP_SHEET_FACE))
	{
		return;
	}
	for (s32 i = 0; i < side * side; i++)
	{
		const u16 c = s->picture[i];
		const s32 r = (c & 31) * 255 / 31, g = ((c >> 5) & 31) * 255 / 31, b = ((c >> 10) & 31) * 255 / 31;
		Slop_SheetDot(page, x + i % side, y + i / side, (c != 0) ? r : 110, g, (c != 0) ? b : 110);
	}
	snprintf(label, sizeof(label), "%d", index);
	Slop_SheetText(page, x + 2, y + side + 3, 2, label);
	snprintf(label, sizeof(label), "%s%s", (e->up > e->area * 0.7f) ? "FLAT" : ((e->up < e->area * 0.3f) ? "WALL" : ""), (e->moving != 0) ? " MOVES" : "");
	Slop_SheetText(page, x + 56, y + side + 6, 1, label);
	for (s32 i = 0; i < 48 * 14; i++)
	{
		const float many = 1.0f / (float)e->count;
		Slop_SheetDot(page, x + side - 48 + i % 48, y + side + 3 + i / 48, (s32)(e->light.r * many), (s32)(e->light.g * many), (s32)(e->light.b * many));
	}
}

internal void Slop_SheetNotes(const struct SlopSheets *s, const char *name)
{
	char path[128];
	snprintf(path, sizeof(path), "%s/textures_%s.txt", SLOP_SHEET_FOLDER, name);
	FILE *file = fopen(path, "w");
	if (file == NULL)
	{
		return;
	}
	fprintf(file, "%s: %d different pieces of ground and wall\n", name, s->entries);
	fprintf(file, "place, number, texels of a face, pieces, area, flat 0-100, moving, terrain, light\n");
	for (s32 i = 0; i < s->entries; i++)
	{
		const struct SlopSheetEntry *e = &s->entry[i];
		const float many = 1.0f / (float)e->count;
		fprintf(file, "%d 0x%08x %dx%d %d %.0f %.0f %d %d %.0f/%.0f/%.0f\n", i, e->number, e->w, e->h, e->count, e->area / 10000.0f,
		        (e->area > 0.0f) ? e->up / e->area * 100.0f : 0.0f, e->moving, e->terrain, e->light.r * many, e->light.g * many, e->light.b * many);
	}
	fclose(file);
}

internal s32 Slop_SheetPages(struct SlopSheets *s, const struct Level *lev, const char *name)
{
	const s32 wide = SLOP_SHEET_FACE * 2 + SLOP_SHEET_GAP, high = SLOP_SHEET_FACE * 2 + SLOP_SHEET_LABEL + SLOP_SHEET_GAP;
	const s32 each = SLOP_SHEET_COLUMNS * SLOP_SHEET_ROWS;
	s32 written = 0;
	Slop_SheetGather(s, lev);
	for (s32 p = 0; (p < SLOP_SHEET_PAGES) && (p * each < s->entries); p++)
	{
		const s32 count = SLOP_MIN(s->entries - p * each, each), rows = (count + SLOP_SHEET_COLUMNS - 1) / SLOP_SHEET_COLUMNS;
		SDL_Surface *page = SDL_CreateSurface(SLOP_SHEET_COLUMNS * wide, rows * high, SDL_PIXELFORMAT_RGB24);
		char path[128];
		if (page == NULL)
		{
			break;
		}
		memset(page->pixels, 24, (size_t)page->pitch * (size_t)page->h);
		for (s32 i = 0; i < count; i++)
		{
			Slop_SheetCell(s, page, lev->ptr_mesh_info, p * each + i, (i % SLOP_SHEET_COLUMNS) * wide, (i / SLOP_SHEET_COLUMNS) * high);
		}
		snprintf(path, sizeof(path), "%s/textures_%s_%d.png", SLOP_SHEET_FOLDER, name, p + 1);
		written += SDL_SavePNG(page, path) ? 1 : 0;
		SDL_DestroySurface(page);
	}
	Slop_SheetNotes(s, name);
	return written;
}

void SlopCup_TextureSheets(void)
{
	local_persist const struct
	{
		s32 level;
		const char *name;
	} tracks[] = {{ROO_TUBES, "roostubes"}, {SEWER_SPEEDWAY, "sewerspeedway"}, {N_GIN_LABS, "nginlabs"}};
	s32 written = 0;
	if (!NativeQuickStart_WantsSheets())
	{
		return;
	}
	struct SlopSheets *s = (struct SlopSheets *)calloc(1, sizeof(*s));
	for (s32 i = 0; (s != NULL) && NativeFolder_Make(SLOP_SHEET_FOLDER) && (i < (s32)len(tracks)); i++)
	{
		const struct Level *lev = SpecialNights_LoadDiscTrack(tracks[i].level);
		if (lev != NULL)
		{
			SpecialNights_OpenDiscPictures();
			written += Slop_SheetPages(s, lev, tracks[i].name);
		}
	}
	free(s);
	char *folder = SDL_GetCurrentDirectory();
	Platform_LogWarn("[Slop Cup] %d pictures of textures written to %s%s\n", written, (folder != NULL) ? folder : "", SLOP_SHEET_FOLDER);
	Platform_LogFlush();
	exit(0);
}

#endif
