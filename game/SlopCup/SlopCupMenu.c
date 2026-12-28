#include <common.h>

#include "SlopCup.h"

#include <platform/native_renderer.h>

// How players meet the tracks: their names, their rows in the track menu with a map
// and pictures, the map of the race, and a table of records each. All of this is
// there before a track itself is built.

#if defined(CTR_NATIVE)

// The map is painted finer than it is shown.
#define SLOP_MAP_FINE       2
#define SLOP_MAP_WIDTH      116
#define SLOP_MAP_HEIGHT     72 // both halves
#define SLOP_MAP_TW         (SLOP_MAP_WIDTH * SLOP_MAP_FINE)
#define SLOP_MAP_TH         (SLOP_MAP_HEIGHT * SLOP_MAP_FINE)
// Where the race shows the bottom right corner of its map.
#define SLOP_MAP_RIGHT      500
#define SLOP_MAP_BOTTOM     195
// Dots of the picture are taller than they are wide.
#define SLOP_MAP_SQUEEZE    0.625f
#define SLOP_MAP_PEN        3.1f // half as wide as the road is drawn

// Of each track.
#define SLOP_MENU_CLUT_ROWS (SLOP_PREVIEW_COUNT + 1) // the pictures, then the map
#define SLOP_MENU_PAGES     2

struct SlopMenuTrack
{
	b32 painted;
	struct Icon map[2];
	struct Icon picture[SLOP_PREVIEW_COUNT];
	// The part of the world the map covers.
	float x0, z0, width, depth;
	b32 scoresSet;
	struct HighScoreEntry scores[MEMCARD_HIGH_SCORE_ENTRIES_PER_MODE];
};

global_variable struct SlopMenuTrack s_slopMenus[SLOP_COURSES];

const char *SlopCup_LevelName(s32 levelID)
{
	return SlopCup_IsLevel(levelID) ? SlopCup_CourseOf(levelID)->name : "";
}

// The one that is loaded.
const char *SlopCup_Name(void)
{
	return SlopCup_Course()->name;
}

// The level's number wherever things are kept per level: its lighting, mostly.
// The game itself goes on with the number of the stock level underneath.
s32 SlopCup_LevelID(s32 levelID)
{
	const s32 shown = SlopCup_ShowsDiscTrack();
	return SlopCup_Active() ? SlopCup_BuiltLevel() : ((shown >= 0) ? shown : levelID);
}

struct HighScoreEntry *SlopCup_Scores(void)
{
	struct SlopMenuTrack *menu = &s_slopMenus[SlopCup_BuiltLevel() - SLOP_LEVEL_ID];
	if (!menu->scoresSet)
	{
		memcpy(menu->scores, GAME_PROGRESS.highScoreTracks[SLOP_DONOR_LEVEL].scoreEntry[0], sizeof(menu->scores));
		for (s32 i = 0; i < (s32)len(menu->scores); i++)
		{
			menu->scores[i].time = MEMCARD_HIGH_SCORE_DEFAULT_TIME;
		}
		menu->scoresSet = true;
	}
	return menu->scores;
}

// ------------------------------------------------------------------ the row

#define SLOP_STOCK_ROWS 18

global_variable struct MainMenu_LevelRow s_slopRows[SLOP_STOCK_ROWS + SLOP_COURSES];

internal b32 Slop_IsPlainRace(const struct GameTracker *gGT)
{
	return ((gGT->gameMode1 & (BATTLE_MODE | TIME_TRIAL | RELIC_RACE | CRYSTAL_CHALLENGE | ADVENTURE_MODE | ADVENTURE_ARENA | ADVENTURE_CUP)) == 0) &&
	       ((gGT->gameMode2 & CUP_ANY_KIND) == 0) && (gGT->boolDemoMode == 0);
}

// The stock tracks with ours behind them. Records against the clock and cups
// belong to the stock tracks alone.
struct MainMenu_LevelRow *SlopCup_TrackRows(struct MainMenu_LevelRow *stock, s32 stockCount, s16 *count)
{
	*count = (s16)stockCount;
	if ((stockCount != SLOP_STOCK_ROWS) || !Slop_IsPlainRace(GAME_TRACKER))
	{
		return stock;
	}
	memcpy(s_slopRows, stock, sizeof(*stock) * SLOP_STOCK_ROWS);
	for (s32 k = 0; k < SLOP_COURSES; k++)
	{
		struct MainMenu_LevelRow *own = &s_slopRows[SLOP_STOCK_ROWS + k];
		memset(own, 0, sizeof(*own));
		for (s32 i = 0; i < SLOP_STOCK_ROWS; i++)
		{
			if (stock[i].levID == SLOP_DONOR_LEVEL)
			{
				*own = stock[i];
			}
		}
		own->levID = SLOP_DONOR_LEVEL;
		own->unlock = MM_TRACK_UNLOCK_ALWAYS;
	}
	*count = SLOP_STOCK_ROWS + SLOP_COURSES;
	return s_slopRows;
}

// Which of our tracks a row of the menu is, or 0 for a stock one.
s32 SlopCup_RowLevel(const struct MainMenu_LevelRow *row)
{
	for (s32 k = 0; k < SLOP_COURSES; k++)
	{
		if (row == &s_slopRows[SLOP_STOCK_ROWS + k])
		{
			return SLOP_LEVEL_ID + k;
		}
	}
	return 0;
}

// ------------------------------------------------------------------ painting

internal void Slop_MenuTexel(s32 page, s32 x, s32 y, u8 color)
{
	u16 *cell = &NativeRenderer_LockTextureBank()[(SLOP_PAGE_Y(page) + y) * VRAM_WIDTH + SLOP_PAGE_X(page) + (x >> 1)];
	const u32 shift = (u32)(x & 1) * 8u;
	*cell = (u16)((*cell & ~(0xffu << shift)) | ((u32)color << shift));
}

internal void Slop_MenuIcon(struct Icon *icon, const char *name, s32 page, s32 v0, s32 w, s32 h, s32 clutRow)
{
	struct TextureLayout *l = &icon->texLayout;
	const s32 y = SLOP_PAGE_Y(page);
	for (s32 i = 0; i < (s32)sizeof(icon->name); i++)
	{
		icon->name[i] = (*name != 0) ? *name++ : 0;
	}
	icon->name[sizeof(icon->name) - 1] = 0;
	l->u0 = l->u2 = 0;
	l->v0 = l->v1 = (u8)v0;
	l->u1 = l->u3 = (u8)w;
	l->v2 = l->v3 = (u8)(v0 + h);
	l->clut = (u16)((clutRow << 6) | (SLOP_ART_CLUT_COLUMN >> 4));
	l->tpage = (u16)((SLOP_PAGE_X(page) >> 6) | ((y & 256) >> 4) | (1 << 7) | NATIVE_TPAGE_BANK(y >> 9));
}

internal u16 *Slop_MenuColors(s32 row)
{
	return &NativeRenderer_LockTextureBank()[row * VRAM_WIDTH + SLOP_ART_CLUT_COLUMN];
}

// The map's colours: one ramp for the road, one for a stretch the track is
// known for and one for the line. They are added to the picture, so dark is see-through.
enum
{
	SLOP_MAP_STEPS = 40,
	SLOP_MAP_ROAD = 1,
	SLOP_MAP_MARK = SLOP_MAP_ROAD + SLOP_MAP_STEPS,
	SLOP_MAP_LINE = SLOP_MAP_MARK + SLOP_MAP_STEPS,
};

internal void Slop_MapStamp(float *near, u8 *kind, float x, float y, u8 what)
{
	const s32 reach = 8;
	for (s32 j = SLOP_MAX((s32)y - reach, 0); j <= SLOP_MIN((s32)y + reach, SLOP_MAP_TH - 1); j++)
	{
		for (s32 i = SLOP_MAX((s32)x - reach * 2, 0); i <= SLOP_MIN((s32)x + reach * 2, SLOP_MAP_TW - 1); i++)
		{
			const float dx = ((float)i + 0.5f - x) * SLOP_MAP_SQUEEZE, dy = (float)j + 0.5f - y;
			const float d = sqrtf(dx * dx + dy * dy);
			// The line lies on top of the road.
			if ((d < near[j * SLOP_MAP_TW + i]) || ((what == SLOP_MAP_LINE) && (d < SLOP_MAP_PEN)))
			{
				near[j * SLOP_MAP_TW + i] = d;
				kind[j * SLOP_MAP_TW + i] = what;
			}
		}
	}
}

internal b32 Slop_PaintMap(struct SlopMenuTrack *menu, const struct SlopCourse *course, s32 page, s32 clutRow)
{
	float *near = malloc(SLOP_MAP_TW * SLOP_MAP_TH * sizeof(*near));
	u8 *kind = calloc(SLOP_MAP_TW * SLOP_MAP_TH, 1);
	if ((near == NULL) || (kind == NULL))
	{
		free(near);
		free(kind);
		return false;
	}
	struct SlopV3 way;
	float half;
	float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
	const s32 steps = course->places * 40;
	for (s32 i = 0; i < steps; i++)
	{
		const struct SlopV3 p = Slop_CourseAt(course, (float)i / 40.0f, &way, &half);
		lo[0] = SLOP_MIN(lo[0], p.x), hi[0] = SLOP_MAX(hi[0], p.x);
		lo[1] = SLOP_MIN(lo[1], p.z), hi[1] = SLOP_MAX(hi[1], p.z);
	}
	// The same scale both ways, with room for the line's own width.
	const float scale = SLOP_MIN((float)(SLOP_MAP_TW - 14) * SLOP_MAP_SQUEEZE / (hi[0] - lo[0]), (float)(SLOP_MAP_TH - 10) / (hi[1] - lo[1]));
	const float sx = scale / SLOP_MAP_SQUEEZE;
	menu->width = (float)SLOP_MAP_TW / sx;
	menu->depth = (float)SLOP_MAP_TH / scale;
	menu->x0 = (lo[0] + hi[0] - menu->width) * 0.5f;
	menu->z0 = (lo[1] + hi[1] - menu->depth) * 0.5f;

	for (s32 i = 0; i < SLOP_MAP_TW * SLOP_MAP_TH; i++)
	{
		near[i] = 1e9f;
	}
	for (s32 i = 0; i < steps; i++)
	{
		const float t = (float)i / 40.0f;
		const struct SlopV3 p = Slop_CourseAt(course, t, &way, &half);
		Slop_MapStamp(near, kind, (p.x - menu->x0) * sx, (p.z - menu->z0) * scale,
		              ((t > course->markFrom) && (t < course->markTo)) ? SLOP_MAP_MARK : SLOP_MAP_ROAD);
	}
	const struct SlopV3 start = Slop_CourseAt(course, SLOP_LAP_START, &way, &half);
	const struct SlopV3 across = Slop_Unit(Slop_V3(-way.z, 0.0f, way.x));
	for (s32 i = -12; i <= 12; i++)
	{
		const struct SlopV3 p = Slop_Add(start, Slop_Mul(across, (float)i / 12.0f * 5.4f / scale));
		Slop_MapStamp(near, kind, (p.x - menu->x0) * sx, (p.z - menu->z0) * scale, SLOP_MAP_LINE);
	}

	u16 *colors = Slop_MenuColors(clutRow);
	const struct SlopRgb full[3] = {{0.74f, 0.74f, 0.78f}, course->mark, {1.0f, 0.95f, 0.45f}};
	colors[0] = 0;
	for (s32 i = 0; i < 3 * SLOP_MAP_STEPS; i++)
	{
		const float bright = (float)(i % SLOP_MAP_STEPS + 1) / SLOP_MAP_STEPS;
		const struct SlopRgb c = full[i / SLOP_MAP_STEPS];
		const float rgb[3] = {c.r * bright, c.g * bright, c.b * bright};
		colors[1 + i] = (u16)(Slop_Pack15(rgb) | 0x8000);
	}
	for (s32 y = 0; y < SLOP_MAP_TH; y++)
	{
		for (s32 x = 0; x < SLOP_MAP_TW; x++)
		{
			const s32 at = y * SLOP_MAP_TW + x;
			const float ink = Slop_Clamp(SLOP_MAP_PEN + 0.5f - near[at], 0.0f, 1.0f);
			const s32 step = (s32)(ink * SLOP_MAP_STEPS + 0.5f);
			Slop_MenuTexel(page, x, y, (step > 0) ? (u8)(kind[at] + step - 1) : 0);
		}
	}
	free(near);
	free(kind);
	Slop_MenuIcon(&menu->map[0], "slop map top", page, 0, SLOP_MAP_TW, SLOP_MAP_TH / 2, clutRow);
	Slop_MenuIcon(&menu->map[1], "slop map bottom", page, SLOP_MAP_TH / 2, SLOP_MAP_TW, SLOP_MAP_TH / 2, clutRow);
	return true;
}

internal s32 Slop_PreviewDigit(char c)
{
	if ((c >= 'A') && (c <= 'Z'))
	{
		return c - 'A';
	}
	if ((c >= 'a') && (c <= 'z'))
	{
		return c - 'a' + 26;
	}
	if ((c >= '0') && (c <= '9'))
	{
		return c - '0' + 52;
	}
	return (c == '+') ? 62 : 63;
}

internal void Slop_PaintPreview(struct SlopMenuTrack *menu, const struct SlopCourse *course, s32 picture, s32 page, s32 v0, s32 clutRow)
{
	u16 *colors = Slop_MenuColors(clutRow);
	for (s32 i = 0; i < SLOP_PREVIEW_COLORS; i++)
	{
		// Black would be see-through.
		colors[i] = (course->pictureColors[picture][i] == 0) ? 0x0421 : course->pictureColors[picture][i];
	}
	for (s32 y = 0; y < SLOP_PREVIEW_HEIGHT; y++)
	{
		const char *row = course->pictureRows[picture][y];
		for (s32 x = 0; x < SLOP_PREVIEW_WIDTH; x++)
		{
			Slop_MenuTexel(page, x, v0 + y, (u8)Slop_PreviewDigit(row[x]));
		}
	}
	Slop_MenuIcon(&menu->picture[picture], "slop picture", page, v0, SLOP_PREVIEW_WIDTH - 1, SLOP_PREVIEW_HEIGHT - 1, clutRow);
}

// What the menu shows of a track, painted when it is first asked for.
internal struct SlopMenuTrack *Slop_MenuOf(s32 levelID)
{
	const struct SlopCourse *course = SlopCup_CourseOf(levelID);
	if (course == NULL)
	{
		return NULL;
	}
	const s32 number = levelID - SLOP_LEVEL_ID, page = SLOP_ART_PAGES + number * SLOP_MENU_PAGES, clutRow = SLOP_ART_CLUT_ROWS + number * SLOP_MENU_CLUT_ROWS;
	struct SlopMenuTrack *menu = &s_slopMenus[number];
	if (!menu->painted)
	{
		// The first picture lies under the map, the others share a page.
		if (!Slop_PaintMap(menu, course, page, clutRow + SLOP_PREVIEW_COUNT))
		{
			return NULL;
		}
		for (s32 i = 0; i < SLOP_PREVIEW_COUNT; i++)
		{
			Slop_PaintPreview(menu, course, i, page + ((i > 0) ? 1 : 0), (i == 0) ? SLOP_MAP_TH : (i - 1) * SLOP_PREVIEW_HEIGHT, clutRow + i);
		}
		menu->painted = true;
	}
	return menu;
}

// ------------------------------------------------------------------ the map

struct Icon *SlopCup_MapIcon(s32 levelID, s32 half)
{
	struct SlopMenuTrack *menu = Slop_MenuOf(levelID);
	return (menu != NULL) ? &menu->map[half] : NULL;
}

// How much smaller than its texels a map is shown.
s32 SlopCup_MapShrink(const struct Icon *icon)
{
	for (s32 k = 0; k < SLOP_COURSES; k++)
	{
		if ((icon == &s_slopMenus[k].map[0]) || (icon == &s_slopMenus[k].map[1]))
		{
			return SLOP_MAP_FINE;
		}
	}
	return 1;
}

// Tells the race where on its map everyone is.
void SlopCup_WriteMap(struct UIMapSpawnMetadata *out)
{
	const struct SlopMenuTrack *menu = Slop_MenuOf(SlopCup_BuiltLevel());
	memset(out, 0, sizeof(*out));
	if (menu == NULL)
	{
		return;
	}
	// Dots are drawn from their top left corner.
	s32 dotW = 0, dotH = 0;
	const struct IconGroup *group = GAME_TRACKER->iconGroup[5];
	struct Icon **icons = (group != NULL) ? ICONGROUP_GETICONS(group) : NULL;
	if ((icons != NULL) && (group->numIcons > 0x32) && (icons[0x32] != NULL))
	{
		const struct TextureLayout *l = &icons[0x32]->texLayout;
		dotW = l->u1 - l->u0;
		dotH = l->v2 - l->v0;
	}
	struct UIMap *m = &out->map;
	m->worldStartX = Slop_ToS16(menu->x0);
	m->worldEndX = Slop_ToS16(menu->x0 + menu->width);
	m->worldStartY = Slop_ToS16(menu->z0);
	m->worldEndY = Slop_ToS16(menu->z0 + menu->depth);
	m->iconSizeX = SLOP_MAP_WIDTH;
	m->iconSizeY = SLOP_MAP_HEIGHT / 2;
	m->iconStartX = Slop_ToS16((float)(SLOP_MAP_RIGHT - SLOP_MAP_WIDTH) - menu->x0 * SLOP_MAP_WIDTH / menu->width - (float)dotW * 0.5f);
	m->iconStartY = Slop_ToS16((float)(SLOP_MAP_BOTTOM - SLOP_MAP_HEIGHT) - menu->z0 * SLOP_MAP_HEIGHT / menu->depth + 16.0f - (float)dotH * 0.5f);
	m->mode = 0;
	out->topHalfMode = 0;
}

// ------------------------------------------------------------------ the pictures

#define SLOP_PREVIEW_FRAMES 96 // each
#define SLOP_PREVIEW_PAN    20 // texels that it drifts by

// The menu's window on a track: a few pictures, each drifting by.
void SlopCup_DrawPreview(s32 levelID, s32 x, s32 y, s32 w, s32 h, s32 frame)
{
	struct GameTracker *gGT = GAME_TRACKER;
	struct PrimMem *mem = &gGT->backBuffer->primMem;
	POLY_FT4 *p = (POLY_FT4 *)mem->cursor;
	const struct SlopMenuTrack *menu = Slop_MenuOf(levelID);
	if ((menu == NULL) || ((u32)p > (u32)mem->guardEnd))
	{
		return;
	}
	const s32 which = (frame / SLOP_PREVIEW_FRAMES) % SLOP_PREVIEW_COUNT;
	const struct TextureLayout *l = &menu->picture[which].texLayout;
	s32 drift = (frame % SLOP_PREVIEW_FRAMES) * SLOP_PREVIEW_PAN / SLOP_PREVIEW_FRAMES;
	drift = ((which & 1) != 0) ? (SLOP_PREVIEW_PAN - drift) : drift;
	const s32 u0 = l->u0 + drift, u1 = l->u1 - SLOP_PREVIEW_PAN + drift;
	CtrGpu_WriteColorCode(&p->r0, 0x808080);
	setPolyFT4(p);
	setUV4(p, u0, l->v0, u1, l->v0, u0, l->v2, u1, l->v2);
	setXY4(p, x, y, x + w, y, x, y + h, x + w, y + h);
	p->tpage = l->tpage;
	p->clut = l->clut;
	AddPrim(gGT->pushBuffer_UI.ptrOT, p);
	mem->cursor = p + 1;
}

#endif
