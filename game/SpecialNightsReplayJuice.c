#include <common.h>

// Special Nights replays, part 8: big letters that land with a bounce (native builds only).
//
// How many places somebody lost is counted on the screen while it happens. Each new
// number drops in, stretched by the fall, is squashed flat when it lands and wobbles
// until it stands still.

#if defined(CTR_NATIVE)

#include <math.h>

#define SN_JUICE_FALL 3  // frames
#define SN_PLACE_WAIT 12 // frames, more than SN_CLOSE_TICKS
#define SN_PLACE_TALL 35 // of the screen's 216 lines

struct SpecialNightsJuice
{
	float wide, tall; // times its size
	float up;         // over the place where it lands
	b32 flash;
};

// age: frames since it began to fall. force: 1 for something that falls hard.
internal struct SpecialNightsJuice SpecialNights_JuiceAt(s32 age, float force)
{
	struct SpecialNightsJuice j = {1.0f, 1.0f, 0.0f, false};
	if (age < SN_JUICE_FALL)
	{
		j.wide = 1.0f - 0.35f * force;
		j.tall = 1.0f + 0.7f * force;
		j.up = (float)(SN_JUICE_FALL - age) * 16.0f * force;
		return j;
	}
	const float since = (float)(age - SN_JUICE_FALL);
	const float swing = expf(-since * 0.17f) * cosf(since * 0.85f) * force;
	j.wide = 1.0f + 0.65f * swing;
	j.tall = 1.0f - 0.5f * swing;
	j.flash = since < 3.0f;
	return j;
}

internal s32 SpecialNights_JuiceWidth(const char *text, s32 font, float wide)
{
	return (s32)((float)DecalFont_GetLineWidth((char *)text, (s16)font) * wide);
}

// One layer of the letters. x: their middle; foot: the line they stand on.
internal void SpecialNights_JuiceLayer(struct GameTracker *gGT, const char *text, s32 x, s32 foot, s32 font, float wide, float tall, const Color *colors)
{
	struct IconGroup *group = gGT->iconGroup[data.font_IconGroupID[font]];
	struct PrimMem *mem = &gGT->backBuffer->primMem;
	float left = (float)x - (float)DecalFont_GetLineWidth((char *)text, (s16)font) * wide * 0.5f;
	for (const char *c = text; (group != NULL) && (*c != 0); c++)
	{
		const s32 letter = (u8)*c;
		const s32 number = ((letter > 0x20) && (letter < 0x80)) ? (u8)data.font_characterIconID[letter - 0x21] : 0xff;
		const float room = (float)((letter == '.') || (letter == ':') ? data.font_puncPixWidth[font] : data.font_charPixWidth[font]) * wide;
		if ((number < 0x80) && (number < group->numIcons))
		{
			struct Icon **icons = ICONGROUP_GETICONS(group);
			POLY_GT4 *p = (POLY_GT4 *)mem->cursor;
			DecalHUD_DrawPolyGT4(icons[number], 0, 0, mem, gGT->pushBuffer_UI.ptrOT, colors[0], colors[1], colors[2], colors[3], 0, FP(1.0));
			if ((void *)p != (void *)mem->cursor)
			{
				const float w = (float)p->x1 * wide;
				const float h = (float)p->y2 * tall;
				p->x0 = p->x2 = (s16)floorf(left + 0.5f);
				p->x1 = p->x3 = (s16)floorf(left + w + 0.5f);
				p->y0 = p->y1 = (s16)floorf((float)foot - h + 0.5f);
				p->y2 = p->y3 = (s16)foot;
			}
		}
		left += room;
	}
}

// Text `size` times as large as its font, with a shadow on the ground it lands on.
internal void SpecialNights_DrawJuicy(struct GameTracker *gGT, const char *text, s32 x, s32 foot, s32 font, float size, s32 look,
                                      const struct SpecialNightsJuice *j)
{
	static const Color s_white[4] = {
	    {.r = 160, .g = 160, .b = 160}, {.r = 160, .g = 160, .b = 160}, {.r = 160, .g = 160, .b = 160}, {.r = 160, .g = 160, .b = 160}};
	static const Color s_dark[4] = {{0}, {0}, {0}, {0}};
	const Color *colors = j->flash ? s_white : (const Color *)data.ptrColor[look];
	const s32 off = (size > 1.5f) ? 3 : ((size < 0.9f) ? 1 : 2);
	// What is drawn first is on top.
	SpecialNights_JuiceLayer(gGT, text, x, foot - (s32)j->up, font, size * j->wide, size * j->tall, colors);
	SpecialNights_JuiceLayer(gGT, text, x + off, foot + off - (s32)(j->up * 0.4f), font, size * j->wide, size * j->tall, s_dark);
}

internal const char *SpecialNights_Nth(s32 place)
{
	static const char *s_places[SN_WORLD_KARTS] = {"1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH"};
	return s_places[(place < 0) ? 0 : ((place >= SN_WORLD_KARTS) ? (SN_WORLD_KARTS - 1) : place)];
}

// Does the view of somebody who is over the line say in big letters where they came? age:
// frames since it says FINISHED. Not before it is certain that no photo finish follows.
b32 SpecialNights_FinalPlaceShown(const struct Driver *d, s32 age)
{
	return (age > SN_PLACE_WAIT) && !SpecialNights_PlaceHidden(d);
}

// It lands between FINISHED and the time, and knocks the time down to where it stays.
// x: the middle of the view; top: under FINISHED. Returns where the time goes.
s32 SpecialNights_DrawFinalPlace(struct GameTracker *gGT, const struct Driver *d, s32 age, s32 x, s32 top)
{
	if (!SpecialNights_FinalPlaceShown(d, age))
	{
		return top;
	}
	const s32 since = age - SN_PLACE_WAIT - 1;
	const s32 place = d->driverRank;
	const s32 foot = top + SN_PLACE_TALL;
	const s32 look = (place == 0) ? PAPU_YELLOW : ((place == 1) ? SILVER : ((place == 2) ? ROO_ORANGE : PERIWINKLE));
	struct SpecialNightsJuice j = SpecialNights_JuiceAt(since, (place == 0) ? 1.0f : 0.7f);
	// It stays inside its view.
	j.up *= 0.2f;
	j.tall = fminf(j.tall, 1.2f);
	SpecialNights_DrawJuicy(gGT, SpecialNights_Nth(place), x, foot, FONT_BIG, (place == 0) ? 2.2f : 1.9f, look, &j);
	if (since < SN_JUICE_FALL)
	{
		return top;
	}
	return foot + 5 + ((since < SN_JUICE_FALL + 8) ? (SN_JUICE_FALL + 8 - since) / 2 : 0);
}

#endif
