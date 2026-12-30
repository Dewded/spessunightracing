#include <common.h>

// Special Nights: the pictures on the ground and walls of a disc's track, taken apart
// (native builds only). SpecialNightsDiscTrack.c has loaded that track beforehand; here
// each piece of its ground gives its picture as it looks in the game, with the turns and
// mirrorings of its four faces.
//
// A piece is known by a number made from its pixels. So the same picture is found again
// wherever a disc keeps it.

#if defined(CTR_NATIVE)
#include <platform/native_guest.h>
#include <platform/native_memory.h>

#define SN_PICTURE_FACE_MAX 256 // texels, each way
#define SN_PICTURE_KNOWN    4096

struct SnDiscFace
{
	s32 w, h;
	u16 texel[SN_PICTURE_FACE_MAX * SN_PICTURE_FACE_MAX]; // as in video memory; 0 is see-through
};

global_variable struct
{
	const u16 *vram;
	// Numbers of the faces met so far, by where the track keeps them.
	const void *tex[SN_PICTURE_KNOWN];
	u32 number[SN_PICTURE_KNOWN];
	s32 known;
} s_snPictures;

// A face's list of pictures; the first one of a moving picture.
internal const struct TextureLayout *SpecialNights_DiscTexture(const void *tex)
{
	if (((u32)tex & 1u) != 0)
	{
		const struct AnimTex *anim = (const struct AnimTex *)((u32)tex & ~1u);
		if (!NativeGuest_Owns(anim, sizeof(*anim) + sizeof(void *)) || (anim->numFrames < 1))
		{
			return NULL;
		}
		tex = (ANIMTEX_GETARRAY(anim))[0];
	}
	return ((tex != NULL) && NativeGuest_Owns(tex, sizeof(struct IconGroup4))) ? (const struct TextureLayout *)tex : NULL;
}

internal s32 SpecialNights_DiscSpan(s32 a, s32 b)
{
	return ((a > b) ? a - b : b - a) + 1;
}

internal s32 SpecialNights_DiscWide(const struct TextureLayout *t)
{
	const s32 u = SpecialNights_DiscSpan(t->u0, t->u1), v = SpecialNights_DiscSpan(t->v0, t->v1);
	return (u > v) ? u : v;
}

internal s32 SpecialNights_DiscHigh(const struct TextureLayout *t)
{
	const s32 u = SpecialNights_DiscSpan(t->u0, t->u2), v = SpecialNights_DiscSpan(t->v0, t->v2);
	return (u > v) ? u : v;
}

internal u16 SpecialNights_DiscTexel(const struct TextureLayout *t, s32 u, s32 v)
{
	const s32 pageX = (t->tpage & 0xf) * 64, pageY = ((t->tpage >> 4) & 1) * 256, depth = (t->tpage >> 7) & 3;
	const s32 clutX = (t->clut & 0x3f) * 16, clutY = (t->clut >> 6) & 0x1ff;
	const u16 *row = &s_snPictures.vram[(pageY + (v & 0xff)) * SN_DISC_VRAM_WIDTH];
	u &= 0xff;
	if (depth >= 2)
	{
		return row[(pageX + u) & (SN_DISC_VRAM_WIDTH - 1)];
	}
	const u32 perCell = (depth == 0) ? 4 : 2, bits = 16 / perCell;
	const u32 cell = row[(pageX + (s32)((u32)u / perCell)) & (SN_DISC_VRAM_WIDTH - 1)];
	const u32 index = (cell >> (((u32)u % perCell) * bits)) & ((1u << bits) - 1u);
	return s_snPictures.vram[clutY * SN_DISC_VRAM_WIDTH + ((clutX + (s32)index) & (SN_DISC_VRAM_WIDTH - 1))];
}

// Copies one picture into a bigger one.
internal void SpecialNights_DiscPiece(struct SnDiscFace *face, const struct TextureLayout *t, s32 atX, s32 atY, s32 w, s32 h)
{
	for (s32 y = 0; y < h; y++)
	{
		for (s32 x = 0; x < w; x++)
		{
			const s32 across = (w > 1) ? w - 1 : 1, down = (h > 1) ? h - 1 : 1;
			const s32 u = t->u0 + ((t->u1 - t->u0) * x) / across + ((t->u2 - t->u0) * y) / down;
			const s32 v = t->v0 + ((t->v1 - t->v0) * x) / across + ((t->v2 - t->v0) * y) / down;
			face->texel[(atY + y) * SN_PICTURE_FACE_MAX + atX + x] = SpecialNights_DiscTexel(t, u, v);
		}
	}
}

// Whether two pictures can be parts of the same one.
internal b32 SpecialNights_DiscAlike(const struct TextureLayout *a, const struct TextureLayout *b)
{
	return (a->clut == b->clut) && (((a->tpage ^ b->tpage) & 0x180) == 0) && (SpecialNights_DiscWide(a) == SpecialNights_DiscWide(b)) &&
	       (SpecialNights_DiscHigh(a) == SpecialNights_DiscHigh(b));
}

// The sharpest picture there is of a face. Up close it is made of 4, 8 or 16 pieces.
internal b32 SpecialNights_DiscFace(const void *tex, struct SnDiscFace *face)
{
	const struct TextureLayout *list = SpecialNights_DiscTexture(tex);
	if (list == NULL)
	{
		return false;
	}
	const void *slot = &list[3];
	const struct TextureLayout *piece;
	memcpy(&piece, slot, sizeof(piece));
	if (!Platform_IsPlainWord(slot) && NativeGuest_Owns(piece, 4 * sizeof(*piece)))
	{
		s32 count = 1;
		while ((count < 16) && NativeGuest_Owns(&piece[count], sizeof(*piece)) && SpecialNights_DiscAlike(&piece[0], &piece[count]))
		{
			count++;
		}
		const s32 columns = (count >= 16) ? 4 : ((count >= 4) ? 2 : 1), rows = (count >= 8) ? 4 : ((count >= 4) ? 2 : 1);
		const s32 w = SpecialNights_DiscWide(piece), h = SpecialNights_DiscHigh(piece);
		if ((columns * w <= SN_PICTURE_FACE_MAX) && (rows * h <= SN_PICTURE_FACE_MAX))
		{
			for (s32 i = 0; i < columns * rows; i++)
			{
				SpecialNights_DiscPiece(face, &piece[i], (i % columns) * w, (i / columns) * h, w, h);
			}
			face->w = columns * w;
			face->h = rows * h;
			return true;
		}
	}
	const struct TextureLayout *best = &list[2];
	if (Platform_IsPlainWord(slot) && (SpecialNights_DiscWide(&list[3]) > SpecialNights_DiscWide(best)) && (list[3].clut != 0))
	{
		best = &list[3];
	}
	face->w = SpecialNights_DiscWide(best);
	face->h = SpecialNights_DiscHigh(best);
	SpecialNights_DiscPiece(face, best, 0, 0, face->w, face->h);
	return true;
}

internal u32 SpecialNights_DiscMix(u32 sum, u32 value)
{
	return (sum ^ value) * 16777619u;
}

// 0 for no picture.
internal u32 SpecialNights_DiscFaceNumber(const void *tex, struct SnDiscFace *room)
{
	u32 sum = 2166136261u;
	for (s32 i = 0; i < s_snPictures.known; i++)
	{
		if (s_snPictures.tex[i] == tex)
		{
			return s_snPictures.number[i];
		}
	}
	if ((tex == NULL) || !SpecialNights_DiscFace(tex, room))
	{
		return 0;
	}
	sum = SpecialNights_DiscMix(SpecialNights_DiscMix(sum, (u32)room->w), (u32)room->h);
	for (s32 y = 0; y < room->h; y++)
	{
		for (s32 x = 0; x < room->w; x++)
		{
			sum = SpecialNights_DiscMix(sum, room->texel[y * SN_PICTURE_FACE_MAX + x]);
		}
	}
	sum = (sum != 0) ? sum : 1;
	if (s_snPictures.known < SN_PICTURE_KNOWN)
	{
		s_snPictures.tex[s_snPictures.known] = tex;
		s_snPictures.number[s_snPictures.known++] = sum;
	}
	return sum;
}

// The number of a piece of ground: the same however its faces are arranged. 0 when a
// face has no picture.
internal u32 SpecialNights_DiscBlockNumber(const struct QuadBlock *q, struct SnDiscFace *room)
{
	u32 face[4], sum = 2166136261u;
	for (s32 i = 0; i < 4; i++)
	{
		const u32 number = SpecialNights_DiscFaceNumber(q->ptr_texture_mid[i], room);
		s32 at = i;
		if (number == 0)
		{
			return 0;
		}
		for (; (at > 0) && (face[at - 1] > number); at--)
		{
			face[at] = face[at - 1];
		}
		face[at] = number;
	}
	for (s32 i = 0; i < 4; i++)
	{
		sum = SpecialNights_DiscMix(sum, face[i]);
	}
	return sum;
}

// Which part of its picture each corner of a face shows, in the order upper left, upper
// right, lower left, lower right. The level drawer has it in this table.
internal void SpecialNights_DiscTurn(const struct QuadBlock *q, s32 face, float corner[4][2])
{
	const u32 way = (q->draw_order_low >> (8 + face * 5)) & 0x1f;
	const u32 word = R226.scratchInitTable[(way < OVR226_SCRATCH_INIT_WORD_COUNT) ? way : 0];
	const u32 mirrored = (word >> 23) & 1u;
	for (u32 i = 0; i < 4; i++)
	{
		const u32 at = 3u - (((word >> ((3u - i) * 8u)) & 0x1fu) >> 3), part = i ^ mirrored;
		corner[at][0] = (float)(part & 1u);
		corner[at][1] = (float)(part >> 1);
	}
	if ((word & 0x80u) != 0)
	{
		// Half a face: its last corner is where the other three put it.
		const u32 last = 3u - ((word & 0x1fu) >> 3);
		for (s32 k = 0; k < 2; k++)
		{
			corner[last][k] = corner[last ^ 1u][k] + corner[last ^ 2u][k] - corner[last ^ 3u][k];
		}
	}
}

// A piece of ground as it looks in the game: its four faces, each size texels wide and high,
// pixels in a row of two faces. See-through ones are 0.
internal b32 SpecialNights_DiscBlockPicture(const struct QuadBlock *q, struct SnDiscFace *room, u16 *out, s32 size)
{
	for (s32 f = 0; f < 4; f++)
	{
		float corner[4][2];
		if (!SpecialNights_DiscFace(q->ptr_texture_mid[f], room))
		{
			return false;
		}
		SpecialNights_DiscTurn(q, f, corner);
		for (s32 y = 0; y < size; y++)
		{
			for (s32 x = 0; x < size; x++)
			{
				const float a = ((float)x + 0.5f) / (float)size, b = ((float)y + 0.5f) / (float)size;
				float at[2];
				for (s32 k = 0; k < 2; k++)
				{
					const float top = corner[0][k] + (corner[1][k] - corner[0][k]) * a, bottom = corner[2][k] + (corner[3][k] - corner[2][k]) * a;
					at[k] = top + (bottom - top) * b;
				}
				const s32 u = (s32)(at[0] * (float)room->w), v = (s32)(at[1] * (float)room->h);
				const s32 row = (f >> 1) * size + y, column = (f & 1) * size + x;
				out[row * size * 2 + column] =
				    room->texel[((v < 0) ? 0 : ((v >= room->h) ? room->h - 1 : v)) * SN_PICTURE_FACE_MAX + ((u < 0) ? 0 : ((u >= room->w) ? room->w - 1 : u))];
			}
		}
	}
	return true;
}

// Before the pictures of the track that is loaded are asked for.
internal void SpecialNights_OpenDiscPictures(void)
{
	s_snPictures.vram = NativeGuest_LockTextures();
	s_snPictures.known = 0;
}

#endif
