#include <common.h>

// Multiplayer draws distant karts as sprites rendered into VRAM (DecalMP).
// Native draws every kart as a mesh in every view instead (Special Nights:
// detail at any distance, and room for 8 racers in 4P).
#if defined(CTR_NATIVE)
#define MAINFRAME_USE_KART_SPRITES(gGT) (0 && (gGT))
#else
#define MAINFRAME_USE_KART_SPRITES(gGT) ((((gGT)->renderFlags & RENDER_FLAG_MULTIPLAYER_DECALS) != 0) && ((gGT)->numPlyrCurrGame > 1))
#endif

// Special Nights: a replay is drawn in the race's place, which stands still.
#if defined(CTR_NATIVE)
#define MAINFRAME_ON_STAGE() SpecialNights_OnStage()
#else
#define MAINFRAME_ON_STAGE() 0
#endif

// Special Nights: what is part of the HUD stays for the pictures between two of the game's.
#if defined(CTR_NATIVE)
#define MAINFRAME_HUD_OPEN(gGT)  SpecialNights_BetweenHud(gGT, true)
#define MAINFRAME_HUD_CLOSE(gGT) SpecialNights_BetweenHud(gGT, false)
#else
#define MAINFRAME_HUD_OPEN(gGT)  ((void)0)
#define MAINFRAME_HUD_CLOSE(gGT) ((void)0)
#endif

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
#include <platform/native_perf.h>
#define MAINFRAME_PERF_BEGIN(bucket) NativePerf_BeginScope(bucket)
#define MAINFRAME_PERF_END(bucket)   NativePerf_EndScope(bucket)
#else
#define MAINFRAME_PERF_BEGIN(bucket) ((void)0)
#define MAINFRAME_PERF_END(bucket)   ((void)0)
#endif

// What is between these has no business with the sound: the music needn't wait for it.
#if defined(CTR_NATIVE)
#define MAINFRAME_BEAT_OPEN()  NativeBeat_Open()
#define MAINFRAME_BEAT_CLOSE() NativeBeat_Close()
#else
#define MAINFRAME_BEAT_OPEN()  ((void)0)
#define MAINFRAME_BEAT_CLOSE() ((void)0)
#endif

#ifdef CTR_INTERNAL
volatile int gCtrDebugSkipLevelGeometry = 0;
#endif

#if defined(CTR_NATIVE)
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <platform/native_rt.h>
#include <platform/native_subpixel.h>
#include <platform/native_guest.h>

// Boost pads: trigger quads whose terrain byte says turbo (bit 0) or super
// turbo (bit 1), as the collision code reads them.
static void MainFrame_RtUploadPads(const struct mesh_info *mesh)
{
	enum
	{
		RT_PAD_MAX = 512
	};
	static struct NativeRtPad s_pads[RT_PAD_MAX];
	s32 count = 0;
	for (int i = 0; i < mesh->numBspNodes; i++)
	{
		const struct BSP *bsp = &mesh->bspRoot[i];
		if (((bsp->flag & BSP_NODE_FLAG_LEAF) == 0) || (bsp->data.leaf.ptrQuadBlockArray == NULL))
		{
			continue;
		}
		for (int q = 0; (q < bsp->data.leaf.numQuads) && (count < RT_PAD_MAX); q++)
		{
			const struct QuadBlock *quad = &bsp->data.leaf.ptrQuadBlockArray[q];
			if (((quad->quadFlags & QUADBLOCK_FLAG_TRIGGER) == 0) || ((quad->terrain_type & 3) == 0))
			{
				continue;
			}
			struct NativeRtPad *pad = &s_pads[count];
			float p[4][3];
			int valid = 1;
			for (int k = 0; k < 4; k++)
			{
				const u16 vi = quad->index[k];
				if ((int)vi >= mesh->numVertex)
				{
					valid = 0;
					break;
				}
				const SVec3 *pos = &mesh->ptrVertexArray[vi].pos;
				p[k][0] = (float)pos->x;
				p[k][1] = (float)pos->y;
				p[k][2] = (float)pos->z;
			}
			if (!valid)
			{
				continue;
			}
			memcpy(pad->corner, p, sizeof(pad->corner));
			for (int axis = 0; axis < 3; axis++)
			{
				pad->bmin[axis] = pad->bmax[axis] = p[0][axis];
				for (int k = 1; k < 4; k++)
				{
					pad->bmin[axis] = (p[k][axis] < pad->bmin[axis]) ? p[k][axis] : pad->bmin[axis];
					pad->bmax[axis] = (p[k][axis] > pad->bmax[axis]) ? p[k][axis] : pad->bmax[axis];
				}
			}
			const float a[3] = {p[3][0] - p[0][0], p[3][1] - p[0][1], p[3][2] - p[0][2]};
			const float b[3] = {p[2][0] - p[1][0], p[2][1] - p[1][1], p[2][2] - p[1][2]};
			float n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
			// Pads lie on the ground: the side that faces up.
			const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * ((n[1] < 0.0f) ? -1.0f : 1.0f);
			for (int axis = 0; axis < 3; axis++)
			{
				pad->normal[axis] = (length != 0.0f) ? n[axis] / length : 0.0f;
			}
			pad->super = (quad->terrain_type & 2) != 0;
			count++;
		}
	}
	NativeRt_SetPads(s_pads, count);
}

// What a level's own colours say about its light, for the headlights.
static struct
{
	b32 night;         // stars or a dark sky
	float groundLight; // painted on what karts drive on, on average; 1 = neutral
	u32 version;       // counts levels
} s_rtLevel;

static float MainFrame_RtPaintedLight(const struct LevVertex *lv)
{
	const u8 *c = lv->color_hi;
	const u8 most = (c[0] > c[1]) ? c[0] : c[1];
	return (float)((most > c[2]) ? most : c[2]) * (1.0f / 128.0f);
}

static float MainFrame_RtGroundLight(const struct mesh_info *mesh, const struct QuadBlock *quad)
{
	float sum = 0.0f;
	for (int k = 0; k < 4; k++)
	{
		const u16 vi = quad->index[k];
		sum += ((int)vi < mesh->numVertex) ? MainFrame_RtPaintedLight(&mesh->ptrVertexArray[vi]) : 1.0f;
	}
	return sum * 0.25f;
}

static b32 MainFrame_RtNightSky(const struct Level *level, float *outSky)
{
	const struct Skybox *sky = level->ptr_skybox;
	float sum = 0.0f;
	*outSky = -1.0f;
	if ((sky != NULL) && (sky->ptrVertex != NULL) && (sky->numVertex > 0))
	{
		for (int i = 0; i < sky->numVertex; i++)
		{
			const CVECTOR *c = &sky->ptrVertex[i].Color;
			sum += (float)c->r * 0.299f + (float)c->g * 0.587f + (float)c->b * 0.114f;
		}
		*outSky = sum / (255.0f * (float)sky->numVertex);
	}
	return (level->stars.numStars > 0) || ((*outSky >= 0.0f) && (*outSky < 0.16f));
}

// The track's pieces, a quarter of a quad each: corners in the order of the
// texture's (top left, top right, bottom left, bottom right).
static void MainFrame_RtAddFace(const struct mesh_info *mesh, const struct QuadBlock *quad, int f, struct NativeRtFace *face)
{
	static const u8 s_corners[4][4] = {{0, 4, 5, 6}, {4, 1, 6, 7}, {5, 6, 2, 8}, {6, 7, 8, 3}};
	const b32 triangle = quad->index[2] == quad->index[3];
	memset(face, 0, sizeof(*face));
	for (int k = 0; k < 4; k++)
	{
		// Half of a triangular quad's pieces are triangles themselves.
		const int corner = (triangle && (f != 0) && (k == 3)) ? 2 : k;
		const u16 vi = quad->index[s_corners[f][corner]];
		const struct LevVertex *lv = &mesh->ptrVertexArray[((int)vi < mesh->numVertex) ? vi : 0];
		face->pos[k][0] = (float)lv->pos.x;
		face->pos[k][1] = (float)lv->pos.y;
		face->pos[k][2] = (float)lv->pos.z;
		for (int c = 0; c < 3; c++)
		{
			face->light[c] += (float)lv->color_hi[c] * (1.0f / (4.0f * 128.0f));
		}
	}
	face->ground = (quad->quadFlags & QUADBLOCK_FLAG_GROUND) != 0;

	// An animated texture counts by its first frame.
	uintptr_t ptr = (uintptr_t)quad->ptr_texture_mid[f];
	if ((ptr & 1u) != 0)
	{
		const struct AnimTex *anim = (const struct AnimTex *)(ptr - 1u);
		struct IconGroup4 *const *frames = (struct IconGroup4 *const *)(anim + 1);
		ptr = (anim->numFrames > 0) ? (uintptr_t)frames[0] : (uintptr_t)anim->ptrActiveTex;
	}
	if (ptr == 0)
	{
		return;
	}
	const struct TextureLayout *tl = &((const struct TextureLayout *)ptr)[2];
	const u8 uv[8] = {tl->u0, tl->v0, tl->u1, tl->v1, tl->u2, tl->v2, tl->u3, tl->v3};
	u8 lo[2] = {255, 255};
	u8 hi[2] = {0, 0};
	for (int k = 0; k < 8; k++)
	{
		lo[k & 1] = (uv[k] < lo[k & 1]) ? uv[k] : lo[k & 1];
		hi[k & 1] = (uv[k] > hi[k & 1]) ? uv[k] : hi[k & 1];
	}
	memcpy(face->uv, uv, sizeof(face->uv));
	face->texture = ((u32)tl->tpage & 0x1ffu) | NativeGuest_TextureBits(tl) | ((u32)tl->clut << 16);
	// Turned or mirrored it is still the same picture.
	const u32 window = (u32)lo[0] | ((u32)lo[1] << 8) | ((u32)hi[0] << 16) | ((u32)hi[1] << 24);
	face->picture = ((face->texture * 2654435761u) ^ (window * 2246822519u)) | 1u;
}

// Special Nights RT lighting: register the players' cameras, hand over the
// level mesh once per level, and log the 3D positions behind the track and
// instance draws (see platform/native_rt.h).
static void MainFrame_RtUploadLevel(struct GameTracker *gGT)
{
	struct Level *level = gGT->level1;
	struct mesh_info *mesh = (level != NULL) ? level->ptr_mesh_info : NULL;
	if ((mesh == NULL) || (mesh->bspRoot == NULL) || (mesh->ptrVertexArray == NULL))
	{
		return;
	}

	const u32 key = (u32)(uintptr_t)mesh ^ ((u32)mesh->numQuadBlock << 16) ^ ((u32)SlopCup_LevelID(gGT->levelID) << 8) ^ 0x5u;
	if (!NativeRt_WantsStaticGeometry(key))
	{
		return;
	}

	// Quad blocks split like the collision code's high LOD: 3x3 vertices,
	// corners 0 1 at the top and 2 3 at the bottom, 4-8 the midpoints. Each
	// triangle lies in one of the four sub-quads (ptr_texture_mid order: top
	// left, top right, bottom left, bottom right), and its corners map to that
	// sub-quad's texture corners (0 top left, 1 top right, 2 bottom left, 3
	// bottom right).
	static const u8 s_hiTris[8][3] = {{0, 4, 5}, {4, 6, 5}, {6, 4, 1}, {5, 6, 2}, {8, 6, 7}, {7, 3, 8}, {1, 7, 6}, {2, 6, 8}};
	static const u8 s_hiTriFace[8] = {0, 0, 1, 2, 3, 3, 1, 2};
	static const u8 s_hiTriCorner[8][3] = {{0, 1, 2}, {1, 3, 2}, {2, 0, 1}, {0, 1, 2}, {2, 0, 1}, {1, 3, 2}, {1, 3, 2}, {2, 1, 3}};
	// Which texture layouts have see-through texels, by address.
	enum
	{
		RT_HOLE_CACHE = 4096
	};
	static const struct TextureLayout *s_holeKeys[RT_HOLE_CACHE];
	static u8 s_holeValues[RT_HOLE_CACHE];
	// And their average colour, which light bounces off with.
	static float s_avgValues[RT_HOLE_CACHE][3];
	memset(s_holeKeys, 0, sizeof(s_holeKeys));
	const u32 exclude = NativeRt_LevelExcludeFlags();
	s32 capacity = 0;
	for (int i = 0; i < mesh->numBspNodes; i++)
	{
		const struct BSP *bsp = &mesh->bspRoot[i];
		if (((bsp->flag & BSP_NODE_FLAG_LEAF) != 0) && (bsp->data.leaf.numQuads > 0))
		{
			capacity += bsp->data.leaf.numQuads * 8;
		}
	}

	float *verts = (capacity > 0) ? (float *)malloc(sizeof(float) * 9 * (size_t)capacity) : NULL;
	u8 *uvs = (capacity > 0) ? (u8 *)malloc(6 * (size_t)capacity) : NULL;
	u32 *textures = (capacity > 0) ? (u32 *)malloc(sizeof(u32) * (size_t)capacity) : NULL;
	float *colors = (capacity > 0) ? (float *)malloc(sizeof(float) * 3 * (size_t)capacity) : NULL;
	struct NativeRtFace *faces = (capacity > 0) ? (struct NativeRtFace *)malloc(sizeof(struct NativeRtFace) * (size_t)(capacity / 2)) : NULL;
	if ((uvs == NULL) || (textures == NULL) || (colors == NULL) || (faces == NULL))
	{
		free(verts);
		verts = NULL;
	}
	MainFrame_RtUploadPads(mesh);

	s32 count = 0;
	s32 faceCount = 0;
	s32 groundCount = 0;
	s_rtLevel.groundLight = 0.0f;
	for (int i = 0; (verts != NULL) && (i < mesh->numBspNodes); i++)
	{
		const struct BSP *bsp = &mesh->bspRoot[i];
		// Water is see-through and moves: it neither blocks the sun nor stays put.
		if (((bsp->flag & BSP_NODE_FLAG_LEAF) == 0) || ((bsp->flag & BSP_LEAF_FLAG_WATER) != 0) || (bsp->data.leaf.ptrQuadBlockArray == NULL))
		{
			continue;
		}
		for (int q = 0; q < bsp->data.leaf.numQuads; q++)
		{
			const struct QuadBlock *quad = &bsp->data.leaf.ptrQuadBlockArray[q];
			if (((quad->quadFlags & exclude) != 0) || (quad->ptr_texture_low == NULL))
			{
				continue;
			}
			// The nearest of each sub-quad's texture levels (far, middle, near);
			// tagged pointers lead to the current frame of an animated texture.
			const struct TextureLayout *faceTex[4];
			u8 faceHoles[4];
			const float *faceAvg[4];
			static const float s_grey[3] = {0.5f, 0.5f, 0.5f};
			for (int f = 0; f < 4; f++)
			{
				uintptr_t ptr = (uintptr_t)quad->ptr_texture_mid[f];
				if ((ptr & 1u) != 0)
				{
					ptr = (uintptr_t) * (void *const *)(ptr - 1u);
				}
				faceTex[f] = (ptr != 0) ? &((const struct TextureLayout *)ptr)[2] : NULL;
				faceHoles[f] = 0;
				faceAvg[f] = s_grey;
				if (faceTex[f] != NULL)
				{
					const u32 slot = ((u32)(uintptr_t)faceTex[f] >> 2) & (RT_HOLE_CACHE - 1);
					if (s_holeKeys[slot] != faceTex[f])
					{
						const struct TextureLayout *tl = faceTex[f];
						const u8 corners[8] = {tl->u0, tl->v0, tl->u1, tl->v1, tl->u2, tl->v2, tl->u3, tl->v3};
						const u32 tpage = (u32)tl->tpage | NativeGuest_TextureBits(tl);
						s_holeKeys[slot] = tl;
						s_holeValues[slot] = (u8)NativeRt_TextureHasHoles(tpage | ((u32)tl->clut << 16), corners, 4);
						NativeRt_TextureAverage(tpage | ((u32)tl->clut << 16), corners, 4, s_avgValues[slot]);
					}
					faceHoles[f] = s_holeValues[slot];
					faceAvg[f] = s_avgValues[slot];
				}
			}

			const int triCount = (quad->index[2] != quad->index[3]) ? 8 : 4;
			for (int f = 0; f < ((triCount == 8) ? 4 : 3); f++)
			{
				MainFrame_RtAddFace(mesh, quad, f, &faces[faceCount++]);
			}
			if ((quad->quadFlags & QUADBLOCK_FLAG_GROUND) != 0)
			{
				s_rtLevel.groundLight += MainFrame_RtGroundLight(mesh, quad);
				groundCount++;
			}
			for (int t = 0; t < triCount; t++)
			{
				const struct TextureLayout *tl = faceTex[s_hiTriFace[t]];
				textures[count] = 0;
				if ((tl != NULL) && faceHoles[s_hiTriFace[t]])
				{
					const u8 corners[4][2] = {{tl->u0, tl->v0}, {tl->u1, tl->v1}, {tl->u2, tl->v2}, {tl->u3, tl->v3}};
					for (int k = 0; k < 3; k++)
					{
						uvs[count * 6 + k * 2 + 0] = corners[s_hiTriCorner[t][k]][0];
						uvs[count * 6 + k * 2 + 1] = corners[s_hiTriCorner[t][k]][1];
					}
					// Bit 15 marks the record as used; the tpage itself is 9 bits and the native texture bank.
					const u32 kept = NATIVE_TPAGE_IS_TINTED(tl->tpage) ? 0x1ffu : (0x1ffu | NATIVE_TPAGE_BANK_MASK);
					textures[count] = (((u32)tl->tpage | NativeGuest_TextureBits(tl)) & kept) | 0x8000u | ((u32)tl->clut << 16);
				}
				int valid = 1;
				u32 vertexColor[3] = {0, 0, 0};
				for (int k = 0; k < 3; k++)
				{
					const u16 vi = quad->index[s_hiTris[t][k]];
					if ((int)vi >= mesh->numVertex)
					{
						valid = 0;
						break;
					}
					const struct LevVertex *lv = &mesh->ptrVertexArray[vi];
					const SVec3 *pos = &lv->pos;
					verts[count * 9 + k * 3 + 0] = (float)pos->x;
					verts[count * 9 + k * 3 + 1] = (float)pos->y;
					verts[count * 9 + k * 3 + 2] = (float)pos->z;
					vertexColor[0] += lv->color_hi[0];
					vertexColor[1] += lv->color_hi[1];
					vertexColor[2] += lv->color_hi[2];
				}
				// Bounce colour: texture average modulated by the vertex colours
				// (128 neutral, as the PS1 draws them).
				const float *avg = faceAvg[s_hiTriFace[t]];
				for (int c = 0; c < 3; c++)
				{
					const float shade = (float)vertexColor[c] * (1.0f / (3.0f * 128.0f));
					colors[count * 3 + c] = avg[c] * shade;
				}
				count += valid;
			}
		}
	}

	float sky;
	s_rtLevel.groundLight = (groundCount > 0) ? s_rtLevel.groundLight / (float)groundCount : 1.0f;
	s_rtLevel.night = MainFrame_RtNightSky(level, &sky);
	s_rtLevel.version++;
	Platform_LogWarn("[Special Nights] RT: level %d: sky %.2f, stars %d, ground %.2f%s\n", (int)SlopCup_LevelID(gGT->levelID), (f64)sky,
	                 (int)level->stars.numStars, (f64)s_rtLevel.groundLight, s_rtLevel.night ? ", night" : "");

	NativeRt_SetFaces(faces, faceCount);
	NativeRt_SetStaticGeometry(key, verts, uvs, textures, colors, count);
	free(faces);
	free(verts);
	free(uvs);
	free(textures);
	free(colors);
}

// Whether it is dark where a kart is: under a roof, or on road painted dark.
static b32 MainFrame_RtIsDark(struct GameTracker *gGT, const struct Driver *driver, b32 wasDark)
{
	const struct mesh_info *mesh = gGT->level1->ptr_mesh_info;
	const MATRIX *m = &driver->instSelf->matrix;
	const float pos[3] = {(float)m->t[0], (float)m->t[1] + 60.0f, (float)m->t[2]};
	const float open = NativeRt_SkyOpen(pos);
	float painted = 1.0f;
	if ((driver->underDriver != NULL) && (mesh != NULL))
	{
		const float usual = (s_rtLevel.groundLight > 0.4f) ? s_rtLevel.groundLight : 0.4f;
		painted = MainFrame_RtGroundLight(mesh, driver->underDriver) / usual;
		painted = (painted > 1.0f) ? 1.0f : painted;
	}
	return (painted * (0.15f + 0.85f * ((open < 0.0f) ? 1.0f : open))) < (wasDark ? 0.55f : 0.4f);
}

// Every kart lights the road ahead: at night, on tracks that lie indoors or under
// a night sky, and elsewhere wherever it is dark.
static void MainFrame_RtHeadlights(struct GameTracker *gGT)
{
	static const float s_headlightColor[3] = {2.4f, 2.15f, 1.7f};
	static struct
	{
		u32 version; // the level the rest is about
		b32 on;
		s32 change; // milliseconds that spoke for a change
		float glow;
	} s_lights[8];
	const s32 elapsed = (gGT->elapsedTimeMS < 0) ? 0 : ((gGT->elapsedTimeMS > 100) ? 100 : gGT->elapsedTimeMS);
	struct NativeRtLook look;
	NativeRt_GetLook(SlopCup_LevelID(gGT->levelID), NativeRt_NightActive(), &look);
	const int mode = (int)(look.headlights + 0.5f);
	const b32 always = (mode == NATIVE_RT_HEADLIGHTS_ON) || NativeRt_NightActive() || s_rtLevel.night || !NativeRt_LevelHasSun(SlopCup_LevelID(gGT->levelID));

	for (int i = 0; (i < 8) && (mode != NATIVE_RT_HEADLIGHTS_OFF); i++)
	{
		struct Driver *driver = gGT->drivers[i];
		// (The main menu keeps karts it does not show.)
		if ((driver == NULL) || (driver->instSelf == NULL) || (((gGT->gameMode1 & MAIN_MENU) != 0) && ((driver->instSelf->flags & HIDE_MODEL) != 0)))
		{
			s_lights[i].version = 0;
			continue;
		}

		const b32 known = s_lights[i].version == s_rtLevel.version;
		if (always || !known)
		{
			s_lights[i].version = s_rtLevel.version;
			s_lights[i].on = always || MainFrame_RtIsDark(gGT, driver, false);
			s_lights[i].glow = s_lights[i].on ? 1.0f : 0.0f;
			s_lights[i].change = 0;
		}
		else
		{
			// The shadow of an arch is no reason to turn them on, nor a hole in the
			// roof to turn them off. Two karts are looked at per frame.
			if ((((gGT->timer + i) & 3) == 0) && !SpecialNights_IsBetween())
			{
				const b32 dark = MainFrame_RtIsDark(gGT, driver, s_lights[i].on);
				s_lights[i].change = (dark != s_lights[i].on) ? s_lights[i].change + elapsed * 4 : 0;
				if (s_lights[i].change >= (dark ? 200 : 500))
				{
					s_lights[i].on = dark;
					s_lights[i].change = 0;
				}
			}
			s_lights[i].glow += (float)elapsed * (s_lights[i].on ? (1.0f / 250.0f) : (-1.0f / 500.0f));
			s_lights[i].glow = (s_lights[i].glow < 0.0f) ? 0.0f : ((s_lights[i].glow > 1.0f) ? 1.0f : s_lights[i].glow);
		}
		if (s_lights[i].glow <= 0.0f)
		{
			continue;
		}

		// Inside the kart, a little ahead of its middle: from there the beam's lower
		// edge meets the road right at the front bumper. (The kart model faces along
		// its matrix's third column, with the second column up; the front axle is at
		// 0xc7, see RenderBucket_RtAddWheels.)
		const struct Instance *inst = driver->instSelf;
		const MATRIX *m = &inst->matrix;
		const float unit = 0.25f / (4096.0f * 4096.0f);
		const float ahead = (float)inst->scale.z * 0x78 * unit;
		const float above = (float)inst->scale.y * 0x82 * unit;
		float size = (float)inst->scale.z / (float)0xccc;
		size = (size < 0.4f) ? 0.4f : ((size > 1.5f) ? 1.5f : size);
		float pos[3];
		float dir[3];
		float color[3];
		for (int k = 0; k < 3; k++)
		{
			const float fwd = (float)m->m[k][2];
			const float up = (float)m->m[k][1];
			pos[k] = (float)m->t[k] + fwd * ahead + up * above;
			// Aimed a little down, at the road.
			dir[k] = fwd - up * 0.30f;
			color[k] = s_headlightColor[k] * s_lights[i].glow;
		}
		NativeRt_AddLight(pos, size * 920.0f, color, dir, 0.82f, driver->instSelf, driver->instSelf);
	}
}

// What is projected from here on is seen by this player (NULL: by nobody in
// particular), see native_subpixel.h. cursor: where the next polygon goes, NULL: where
// the frame says. Only does something with three or four players or with vertex
// snapping turned off.
void MainRender_FineCornersAt(const struct PushBuffer *pb, s32 depthShift, const void *cursor)
{
	const struct GameTracker *gGT = GAME_TRACKER;
	const void *at = (cursor != NULL) ? cursor : gGT->backBuffer->primMem.cursor;

	if (pb == NULL)
	{
		NativeSubpixel_End(at);
		return;
	}
	NativeSubpixel_Begin((s32)(pb - &gGT->pushBuffer[0]), depthShift, at);
}

void MainRender_FineCorners(const struct PushBuffer *pb, s32 depthShift)
{
	MainRender_FineCornersAt(pb, depthShift, NULL);
}

// The sky's corners only move finely when all do.
internal void MainRender_Sky(void *skybox, struct PushBuffer *pb, struct PrimMem *primMem)
{
	if (!NativeDisplay_VertexSnapping())
	{
		MainRender_FineCorners(pb, NATIVE_SUBPIXEL_SKY);
	}
	DrawSky_Full(skybox, pb, primMem);
	MainRender_FineCorners(NULL, 0);
}

internal void MainRender_ChooseCorners(const struct GameTracker *gGT)
{
	enum NativeSubpixelMode mode = NATIVE_SUBPIXEL_WHOLE;
	const b32 fullViews = (gGT->numPlyrCurrGame < 2) || !NativeDisplay_RetailTracks();

	if (fullViews && !NativeDisplay_VertexSnapping())
	{
		mode = NATIVE_SUBPIXEL_EXACT;
	}
	else if (fullViews && (gGT->numPlyrCurrGame > 2))
	{
		// A quarter of the screen gets corners twice as fine, like everything else in it.
		mode = NATIVE_SUBPIXEL_HALVES;
	}
	NativeSubpixel_NewFrame(gGT->backBuffer->primMem.start, gGT->backBuffer->primMem.end, mode);
}

static void MainFrame_RtBeginCapture(struct GameTracker *gGT, int kind)
{
	struct PrimMem *primMem = &gGT->backBuffer->primMem;
	const int players = (gGT->numPlyrCurrGame < 1) ? 1 : ((gGT->numPlyrCurrGame > NATIVE_RT_MAX_VIEWPORTS) ? NATIVE_RT_MAX_VIEWPORTS : gGT->numPlyrCurrGame);
	for (int p = 0; p < players; p++)
	{
		struct PushBuffer *pb = &gGT->pushBuffer[p];
		NativeRt_SetViewport(p, &pb->matrix_CameraTranspose.m[0][0], &pb->pos.x, &pb->matrix_ViewProj);
	}
	NativeBeat_Open();
	MainFrame_RtUploadLevel(gGT);
	NativeBeat_Close();

	struct PushBuffer *pb = &gGT->pushBuffer[0];
	struct Driver *driver = gGT->drivers[0];
	s32 cameraToPlayer = 0;
	if ((driver != NULL) && (driver->instSelf != NULL))
	{
		const float dx = (float)(driver->instSelf->matrix.t[0] - pb->pos.x);
		const float dy = (float)(driver->instSelf->matrix.t[1] - pb->pos.y);
		const float dz = (float)(driver->instSelf->matrix.t[2] - pb->pos.z);
		cameraToPlayer = (s32)sqrtf(dx * dx + dy * dy + dz * dz);
	}

	NativeRt_BeginCapture(&primMem->cursor, primMem->start, primMem->end, SlopCup_LevelID(gGT->levelID), cameraToPlayer, kind);

	if ((kind == NATIVE_RT_CAPTURE_INSTANCES) && NativeRt_IsEnabled() && (gGT->level1 != NULL))
	{
		MainFrame_RtHeadlights(gGT);
	}
}
#endif

void MainFrame_RenderFrame(struct GameTracker *gGT, struct GamepadSystem *gGamepads)
{
#if defined(CTR_NATIVE)
	// Special Nights: the settings screen draws a track of its own in the menu level's place.
	SpecialNights_SettingsBeginFrame(gGT);
#endif
	struct Level *lev = gGT->level1;
	struct mesh_info *ptr_mesh_info = 0;

#if defined(CTR_NATIVE)
	MainRender_ChooseCorners(gGT);
	NativeGuest_NewFrame(gGT->backBuffer->primMem.start, gGT->backBuffer->primMem.end);
#endif

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_SETUP);
	MAINFRAME_HUD_OPEN(gGT);
	DrawUnpluggedMsg(gGT, gGamepads);
	DrawFinalLap(gGT);
	MAINFRAME_HUD_CLOSE(gGT);

	ElimBG_HandleState(gGT);

	if (lev != 0)
	{
		ptr_mesh_info = lev->ptr_mesh_info;
	}

	if (((gGT->renderFlags & RENDER_FLAG_VISMEM_REFRESH_MASK) != 0) && !MAINFRAME_ON_STAGE())
	{
		MainFrame_VisMemFullFrame(gGT, gGT->level1);
	}


	if ((gGT->renderFlags & RENDER_FLAG_DRAW_LEVEL) != 0)
	{
		if (gGT->visMem1 != 0)
		{
			if (lev != 0)
			{
				CTR_CycleTex_LEV(lev->ptr_anim_tex, gGT->timer);
			}
		}
	}

	if ((sdata->ptrActiveMenu != 0) || ((gGT->gameMode1 & END_OF_RACE) != 0))
	{
		RECTMENU_CollectInput();
	}

#if defined(CTR_NATIVE)
	// Special Nights: the menus wait while the lighting editor is open.
	const b32 menusWait = SpecialNights_LightingFrame(gGT);
#else
	const b32 menusWait = false;
#endif

	if ((sdata->ptrActiveMenu != 0) && !menusWait)
	{
		if (sdata->Loading.stage == LOAD_IDLE)
		{
			RECTMENU_ProcessState();
		}
	}

	RainLogic(gGT);
	DropRain_MakeSound(gGT);
	MenuHighlight();
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_SETUP);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	MAINFRAME_BEAT_OPEN();
	RenderAllWeather(gGT);
	RenderAllConfetti(gGT);
	if (((gGT->renderFlags & RENDER_FLAG_STARS) != 0) && (gGT->stars.numStars != 0))
	{
		RenderStars(&gGT->pushBuffer[0], &gGT->backBuffer->primMem, &gGT->stars, gGT->numPlyrCurrGame);
	}

	if (MAINFRAME_USE_KART_SPRITES(gGT))
	{
		DecalMP_01(gGT);
	}
	MAINFRAME_BEAT_CLOSE();
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_HUD);
	MAINFRAME_HUD_OPEN(gGT);
	RenderAllHUD(gGT);
	MAINFRAME_HUD_CLOSE(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_HUD);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	MAINFRAME_BEAT_OPEN();
	RenderAllBeakerRain(gGT);

	RenderAllBoxSceneSplitLines(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_QUEUE_INSTANCES);
	RenderBucket_QueueAllInstances(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_QUEUE_INSTANCES);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	RenderAllNormalParticles(gGT);

	RenderDispEnv_World(gGT); // == RenderDispEnv_World ==

	if (MAINFRAME_USE_KART_SPRITES(gGT))
	{
		DecalMP_02(gGT);
	}

	RenderAllFlag0x40(gGT); // I need a better name
	RenderAllTitleDPP(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EXECUTE_INSTANCES);
	RenderBucket_ExecuteAllInstances(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EXECUTE_INSTANCES);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	RenderAllTires(gGT);

	RenderAllShadows(gGT);

	RenderAllHeatParticles(gGT);

	PushBuffer_FadeAllWindows();
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	if (((gGT->renderFlags & RENDER_FLAG_DRAW_LEVEL) != 0) && (ptr_mesh_info != 0))
	{
#ifdef CTR_INTERNAL
		if (gCtrDebugSkipLevelGeometry == 0)
#endif
		{
			MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_LEVEL_GEOMETRY);
#if defined(CTR_NATIVE)
			if (NativeGuest_Owns(ptr_mesh_info, sizeof(*ptr_mesh_info)))
			{
				NativeGuest_BeginDrawing(gGT->backBuffer->primMem.cursor);
			}
#endif
			RenderAllLevelGeometry(gGT, lev, ptr_mesh_info);
#if defined(CTR_NATIVE)
			NativeGuest_EndDrawing(gGT->backBuffer->primMem.cursor);
			SlopCup_DrawExtras(gGT);
#endif
			MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_LEVEL_GEOMETRY);
		}
		MAINFRAME_BEAT_CLOSE();

		MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL);
		RenderDispEnv_World(gGT); // == RenderDispEnv_World ==

		if (((gGT->hudFlags & HUD_FLAG_RACE_HUD) != 0) && (gGT->numPlyrCurrGame > 1))
		{
			UI_RenderFrame_Wumpa3D_2P3P4P(gGT);
		}

		if (MAINFRAME_USE_KART_SPRITES(gGT))
		{
			DecalMP_03(gGT);
		}

		int dotLightsLoadReady = sdata->Loading.stage != LOAD_REQUESTED;

		if (
		    // if not cutscene
		    // if not in adventure arena
		    // if not in main menu
		    ((gGT->gameMode1 & (GAME_CUTSCENE | ADVENTURE_ARENA | MAIN_MENU)) == 0) && dotLightsLoadReady && !MAINFRAME_ON_STAGE())
		{
			MAINFRAME_HUD_OPEN(gGT);
			DotLights_AudioAndVideo(gGT);
			MAINFRAME_HUD_CLOSE(gGT);
		}

		if ((gGT->renderFlags & RENDER_FLAG_SPLIT_SCREEN_LINES) != 0)
		{
			WindowBoxLines(gGT);

			WindowDivsionLines(gGT);
		}

#if defined(CTR_NATIVE)
		// Special Nights: nobody races on the settings screen's track.
		const b32 noRace = MAINFRAME_ON_STAGE() || SlopCup_ShowIsOpen();
#else
		const b32 noRace = false;
#endif

		// if game is not loading
		if ((sdata->Loading.stage == LOAD_IDLE) && !noRace)
		{
			// If game is not paused
			if ((gGT->gameMode1 & PAUSE_ALL) == 0)
			{
				PickupBots_Update();
			}

#if defined(CTR_NATIVE)
			// NOTE(aalhendi): Native menu/adventure-hub LEVs may publish no
			// restart table. Retail lap stats assume the table exists whenever
			// this caller reaches them; keep the retail lap path intact.
			if ((gGT->level1 != NULL) && (gGT->level1->ptr_restart_points != NULL) && (gGT->level1->cnt_restart_points != 0))
			{
				PlayLevel_UpdateLapStats();
			}
#else
			PlayLevel_UpdateLapStats();
#endif
		}
		MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL);
	}
	else
	{
		MAINFRAME_BEAT_CLOSE();
	}

	// If in main menu, or in adventure arena,
	// or in End-Of-Race menu
	if ((gGT->gameMode1 & (ADVENTURE_ARENA | END_OF_RACE | MAIN_MENU)) != 0)
	{
		MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_REFRESHCARD);
		RefreshCard_Entry();
		MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_REFRESHCARD);
	}

	// clear swapchain
	if (((gGT->renderFlags & RENDER_FLAG_CLEAR_BACK_BUFFER) != 0) && ((lev->clearColor[0].enable != 0) || (lev->clearColor[1].enable != 0)))
	{
		MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_CLEAR_SCREEN);
#if defined(CTR_NATIVE)
		NativeRt_BeginNightTint(gGT->backBuffer->primMem.cursor, NATIVE_RT_TINT_SKY);
#endif
		CAM_ClearScreen(gGT);
#if defined(CTR_NATIVE)
		NativeRt_EndNightTint(gGT->backBuffer->primMem.cursor);
#endif
		MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_CLEAR_SCREEN);
	}

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_UI);
	if ((gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) != 0)
	{
		RaceFlag_DrawSelf();
	}

	RenderDispEnv_UI(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_UI);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_RENDER_VSYNC);
	RenderVSYNC(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_RENDER_VSYNC);

#ifndef CTR_NATIVE
	RenderFMV();
#endif

	RenderSubmit(gGT);
#if defined(CTR_NATIVE)
	SpecialNights_SettingsEndFrame(gGT);
#endif
}

void DrawUnpluggedMsg(struct GameTracker *gGT, struct GamepadSystem *gGamepads)
{
	int posY;
	int lngArrStart;
	int skipMainMenuTopLevel;
	RECT window;
	int i;

	skipMainMenuTopLevel = 0;

	if (LOAD_IsOpen_MainMenu())
	{
		// if main menu is open, assume 230 loaded,
		// quit if menu is at highest level (no ptrNext to draw)
		// maybe a member of D230.c?
		if (sdata->ptrActiveMenu == (struct RectMenu *)0x800B4540)
		{
			skipMainMenuTopLevel = ((*(int *)0x800b4548 & 0x10) == 0);
		}
	}

	// dont draw error in cutscene, if no controllers are missing currently,
	// in demo mode, or at the highest main-menu level.
	if ((gGT->gameMode1 & GAME_CUTSCENE) != 0)
	{
		return;
	}

	// A replay is run with the first controller alone.
	if (MainFrame_HaveAllPads(MAINFRAME_ON_STAGE() ? 1 : gGT->numPlyrNextGame))
	{
		return;
	}

	if (gGT->boolDemoMode != 0)
	{
		return;
	}

	if (skipMainMenuTopLevel != 0)
	{
		return;
	}

	// position of error
	posY = data.errorPosY[sdata->errorMessagePosIndex];

	// "Controller 1" or "Controller 2"
	lngArrStart = 0;

	window.x = 0xffec;
	window.y = posY - 3;
	window.w = 0x228;
	window.h = 0;

	// if more than 2 players, or if multitap used
	if ((gGT->numPlyrNextGame > 2) || (gGamepads->slotBuffer[0].controller.controllerData == (PAD_ID_MULTITAP << 4)))
	{
		// change to "1A", "1B", "1C", "1D",
		lngArrStart = 2;
	}

	for (i = 0; i < gGT->numPlyrNextGame; i++)
	{
		struct ControllerPacket *ptrControllerPacket = gGamepads->gamepad[i].ptrControllerPacket;

		if (ptrControllerPacket != 0)
		{
			if (ptrControllerPacket->plugged == PLUGGED)
			{
				continue;
			}
		}

		// if controller is unplugged

		DecalFont_DrawLine(sdata->lngStrings[data.lngIndex_gamepadUnplugged[lngArrStart + i]], 0x100, posY + window.h, FONT_SMALL, (JUSTIFY_CENTER | ORANGE));

		// add for each line
		window.h += 8;
	}

	DecalFont_DrawLine(sdata->lngStrings[LNG_PLEASE_INSERT_A_CONTROLLER], 0x100, posY + window.h, FONT_SMALL, (JUSTIFY_CENTER | ORANGE));

	// add for each line
	window.h += 8;

	// add 3 pixels above, 3 pixels bellow
	window.h += 6;

	RECTMENU_DrawInnerRect(&window, 1, gGT->backBuffer->otMem.uiOT);
}

void DrawFinalLap(struct GameTracker *gGT)
{
	int i;
	int textTimer;
	struct PushBuffer *pb;

	int startX;
	int endX;
	int posY;

	SVec2 resultPos;

	// number of players
	for (i = 0; i < 4; i++)
	{
		// time remaining in animation
		textTimer = sdata->finalLapTextTimer[i];

		// skip if not drawing "FINAL LAP"
		if (textTimer == 0)
		{
			continue;
		}

		// turn "time remaining" into "time elapsed",
		// 90 frames total in animation, 1.5 seconds
		textTimer = 90 - textTimer;

		// camera
		pb = &gGT->pushBuffer[i];

		// << 0x10, >> 0x12
		posY = pb->rect.h / 4;

		// fly from right to center
		if (textTimer <= 10)
		{
			startX = pb->rect.w + 100;
			endX = pb->rect.w / 2;

			goto DrawFinalLapString;
		}

		// sit in center
		if (textTimer <= 0x50)
		{
			startX = pb->rect.w / 2;
			endX = startX;

			// for duration
			textTimer -= 10;

			goto DrawFinalLapString;
		}

		// fly from center to left
		startX = pb->rect.w / 2;
		endX = -100;
		textTimer -= 0x50;

	DrawFinalLapString:

		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&(resultPos)), (s16)startX, (s16)posY, (s16)endX, (s16)posY, textTimer, 10);

		// need to specify OT, or else "FINAL LAP" will draw on top of character icons,
		// and by doing this, "FINAL LAP" draws under the character icons instead
		DecalFont_DrawLineOT(sdata->lngStrings[LNG_FINAL_LAP], resultPos.x, resultPos.y, FONT_BIG, (JUSTIFY_CENTER | ORANGE), pb->ptrOT);

		sdata->finalLapTextTimer[i]--;
	}
}

void RainLogic(struct GameTracker *gGT)
{
	int i;
	struct QuadBlock *camQB;
	int numPlyrCurrGame;

	numPlyrCurrGame = gGT->numPlyrCurrGame;

	for (i = 0; i < numPlyrCurrGame; i++)
	{
		PushBuffer_UpdateFrustum(&gGT->pushBuffer[i]);

		camQB = gGT->cameraDC[i].ptrQuadBlock;

		// skip if camera isn't over quadblock
		if (camQB == 0)
		{
			continue;
		}

		// assume numPlayers is never zero,
		// assume weather_intensity is always valid

		gGT->rainBuffer[i].numParticles_max = (camQB->weather_intensity << 2) / numPlyrCurrGame;

		gGT->rainBuffer[i].vanishRate = (camQB->weather_vanishRate << 2) / numPlyrCurrGame;
	}
}

void MenuHighlight()
{
	int fc;
	int trig;

	fc = sdata->frameCounter << 7;
	trig = MATH_Sin(fc);

	trig = (trig << 6) >> 0xc;

	// sine curve of green, plus base color
	ColorCode_SetPacked(&sdata->menuRowHighlight_Normal, ((trig + 0x40) * 0x100) | 0x80);
	ColorCode_SetPacked(&sdata->menuRowHighlight_Green, ((trig + 0xA0) * 0x100) | 0x400040);
}

void RenderAllWeather(struct GameTracker *gGT)
{
	int numPlyrCurrGame = gGT->numPlyrCurrGame;

	// only if rain is enabled
	if ((gGT->renderFlags & RENDER_FLAG_RAIN) == 0)
	{
		return;
	}

	// only for single player,
	// probably Naughty Dog's last-minute hack
	if (numPlyrCurrGame > 1)
	{
		return;
	}

	RenderWeather(&gGT->pushBuffer[0], &gGT->backBuffer->primMem, &gGT->rainBuffer[0], numPlyrCurrGame, gGT->gameMode1 & PAUSE_ALL);
}

void RenderAllConfetti(struct GameTracker *gGT)
{
	int i;
	int numWinners = gGT->numWinners;

	// only if confetti is enabled
	if ((gGT->renderFlags & RENDER_FLAG_CONFETTI) == 0)
	{
		return;
	}

	// only if someone needs confetti
	if (numWinners == 0)
	{
		return;
	}

	for (i = 0; i < numWinners; i++)
	{
		DrawConfetti(&gGT->pushBuffer[gGT->winnerIndex[i]], &gGT->backBuffer->primMem, &gGT->confetti, gGT->frameTimer_Confetti, gGT->gameMode1 & PAUSE_ALL);
	}
}

void RenderAllHUD(struct GameTracker *gGT)
{
	int hudFlags;
	int gameMode1;

	hudFlags = gGT->hudFlags;
	gameMode1 = gGT->gameMode1;

#if defined(CTR_NATIVE)
	SpecialNights_DrawDriverNames(gGT);
	SpecialNights_DrawPodiumNames(gGT);
	SpecialNights_DrawFinishSecret(gGT);
	SpecialNights_DrawShow(gGT);
#endif

	// if drawing intro-race title bars
	if ((gGT->numPlyrCurrGame == 1) && ((hudFlags & HUD_FLAG_INTRO_RACE_TITLE_BARS) != 0) && ((gameMode1 & START_OF_RACE) != 0))
	{
		UI_RaceStart_IntroText1P();
	}

	// if not drawing intro-race title bars
	else
	{
		// if no hud
		if ((hudFlags & HUD_FLAG_RACE_HUD) == 0)
		{
			// if standings
			if ((hudFlags & HUD_FLAG_CUP_STANDINGS) != 0)
			{
				UI_CupStandings_InputAndDraw();
			}
		}

		// if hud
		else
		{
			// if not adv hub
			if ((gameMode1 & ADVENTURE_ARENA) == 0)
			{
				// if not drawing end of race
				if (
				    // end of race is not reached
				    ((gameMode1 & END_OF_RACE) == 0) ||

				    // cooldown after end of race not expired
				    (gGT->timerEndOfRaceVS != 0))
				{
					// not crystal challenge
					if ((gameMode1 & CRYSTAL_CHALLENGE) == 0)
					{
						UI_RenderFrame_Racing();
					}

					// if crystal challenge
					else
					{
						UI_RenderFrame_CrystChall();
					}
				}

				// drawing end of race
				else
				{
					if ((u32)(sdata->Loading.stage + 5) > 1)
					{
						if ((gameMode1 & CRYSTAL_CHALLENGE) == 0)
						{
							if ((gameMode1 & TIME_TRIAL) == 0)
							{
								if ((gameMode1 & ARCADE_MODE) == 0)
								{
									if ((gameMode1 & RELIC_RACE) == 0)
									{
										if ((gameMode1 & ADVENTURE_MODE) != 0)
										{
											AA_EndEvent_DrawMenu();
										}
										else if ((gGT->gameMode2 & CUP_ANY_KIND) == 0)
										{
											VB_EndEvent_DrawMenu();
										}
										else
										{
											gGT->hudFlags = (hudFlags & HUD_FLAG_CLEAR_RACE_HUD_MASK) | HUD_FLAG_CUP_STANDINGS;
										}
									}
									else
									{
										RR_EndEvent_DrawMenu();
									}
								}
								else
								{
									AA_EndEvent_DrawMenu();
								}
							}
							else
							{
								TT_EndEvent_DrawMenu();
							}
						}
						else
						{
							CC_EndEvent_DrawMenu();
						}
					}

					return;
				}
			}

			// if adv hub
			else
			{
				// load on last frame of waiting to load 232,
				// leave transition at 1 (see later in func),
				// and load the 232 overlay
				if (gGT->overlayTransition > 1)
				{
					gGT->overlayTransition--;
					if (gGT->overlayTransition == 1)
					{
						LOAD_OvrThreads(2);
					}
				}

				// if 233 is still loaded
				if (!LOAD_IsOpen_AdvHub())
				{
					// if any transition is over
					if (gGT->pushBuffer_UI.fadeFromBlack_currentValue > 0xfff)
					{
						UI_RenderFrame_AdvHub();
					}
				}

				// if 232 overlay is loaded
				else
				{
					// if any transition is over
					if (gGT->pushBuffer_UI.fadeFromBlack_currentValue > 0xfff)
					{
						AH_Map_Main();

						if (sdata->AkuHint_RequestedHint != -1)
						{
							AH_MaskHint_Start(sdata->AkuHint_RequestedHint, sdata->AkuHint_boolInterruptWarppad);

							// erase submitted request
							sdata->AkuHint_RequestedHint = -1;
							sdata->AkuHint_boolInterruptWarppad = 0;
						}
					}

					// if first frame of transition to 232
					if (gGT->overlayTransition != 0)
					{
						gGT->overlayTransition = 0;

						INSTANCE_LevDelayedLInBs(gGT->level1->ptrInstDefs, gGT->level1->numInstances);

						// allow instances again
						gGT->gameMode2 &= ~(NO_LEV_INSTANCE);

						// fade transition
						gGT->pushBuffer_UI.fadeFromBlack_desiredResult = 0x1000;
						gGT->pushBuffer_UI.fade_step = 0x2aa;
					}
				}
			}
		}
	}
}

void RenderAllBeakerRain(struct GameTracker *gGT)
{
	int numPlyrCurrGame = gGT->numPlyrCurrGame;

	// only if beaker rain is enabled
	if ((gGT->renderFlags & RENDER_FLAG_BEAKER_RAIN) == 0)
	{
		return;
	}

	// only for 1P/2P
	if (numPlyrCurrGame > 2)
	{
		return;
	}

	RedBeaker_RenderRain(&gGT->pushBuffer[0], &gGT->backBuffer->primMem, &gGT->JitPools.rain, numPlyrCurrGame, gGT->gameMode1 & PAUSE_ALL);
}

void RenderAllBoxSceneSplitLines(struct GameTracker *gGT)
{
	// Check 233 overlay, cause levelID is set and MainFrame_RenderFrame runs before 233 loads.
	if (LOAD_IsOpen_Podiums())
	{
		if (gGT->levelID == NAUGHTY_DOG_CRATE)
		{
			CS_BoxScene_InstanceSplitLines();
		}
	}
}

void RenderBucket_QueueAllInstances(struct GameTracker *gGT)
{
	int lod;
	int *RBI;
	int numPlyrCurrGame = gGT->numPlyrCurrGame;

	if ((gGT->renderFlags & RENDER_FLAG_RENDER_BUCKET) == 0)
	{
		return;
	}

	lod = numPlyrCurrGame - 1;
	if ((gGT->gameMode1 & RELIC_RACE) != 0)
	{
		lod |= 4;
	}

	RBI = RenderBucket_QueueLevInstances(&gGT->cameraDC[0], &gGT->backBuffer->otMem, gGT->ptrRenderBucketInstance, (u8)sdata->LOD[lod], numPlyrCurrGame,
	                                     gGT->gameMode1 & PAUSE_ALL);

	RBI = RenderBucket_QueueNonLevInstances(gGT->JitPools.instance.taken.first, &gGT->backBuffer->otMem, (void *)RBI, (u8)sdata->LOD[lod], numPlyrCurrGame,
	                                        gGT->gameMode1 & PAUSE_ALL);

	// null terminator at end of list
	*RBI = 0;
}

void RenderAllNormalParticles(struct GameTracker *gGT)
{
	int i;

	if ((gGT->renderFlags & RENDER_FLAG_PARTICLES) == 0)
	{
		return;
	}

#if defined(CTR_NATIVE)
	NativeRt_BeginNightTint(gGT->backBuffer->primMem.cursor, NATIVE_RT_TINT_PARTICLES);
#endif
	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		Particle_RenderList(&gGT->pushBuffer[i], gGT->particleList_ordinary);
	}
#if defined(CTR_NATIVE)
	NativeRt_EndNightTint(gGT->backBuffer->primMem.cursor);
#endif
}

void RenderDispEnv_World(struct GameTracker *gGT)
{
	int i;
	struct PushBuffer *pb;
	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		pb = &gGT->pushBuffer[i];
		PushBuffer_SetDrawEnv_Normal(&pb->ptrOT[0x3ff], pb, gGT->backBuffer, 0, 0);
	}
}

// I need a better name
void RenderAllFlag0x40(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_EFFECT_BUCKETS) == 0)
	{
		return;
	}

	if (LOAD_IsOpen_RacingOrBattle())
	{
		RB_Player_ToggleInvisible();
		RB_Player_ToggleFlicker();
		RB_Burst_ProcessBucket(gGT->threadBuckets[BURST].thread);
		RB_Blowup_ProcessBucket(gGT->threadBuckets[BLOWUP].thread);

		RB_Spider_DrawWebs(gGT->threadBuckets[SPIDER].thread, &gGT->pushBuffer[0]);
		RB_Follower_ProcessBucket(gGT->threadBuckets[FOLLOWER].thread);
		RB_StartText_ProcessBucket(gGT->threadBuckets[STARTTEXT].thread);
	}

	if (LOAD_IsOpen_AdvHub())
	{
		if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
		{
			AH_WarpPad_AllWarppadNum();
		}
	}

	VehTurbo_ProcessBucket(gGT->threadBuckets[TURBO].thread);

	int i;
	struct PushBuffer *pb;
	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		pb = &gGT->pushBuffer[i];
#if defined(CTR_NATIVE)
		MainRender_FineCorners(pb, 0);
#endif
		VehGroundSkids_Main(gGT->threadBuckets[PLAYER].thread, pb);
		VehGroundSkids_Main(gGT->threadBuckets[ROBOT].thread, pb);
#if defined(CTR_NATIVE)
		MainRender_FineCorners(NULL, 0);
#endif
	}
}

void RenderAllTitleDPP(struct GameTracker *gGT)
{
	if ((gGT->gameMode1 & MAIN_MENU) == 0)
	{
		return;
	}
	if (!LOAD_IsOpen_MainMenu())
	{
		return;
	}
	MM_Title_SetTrophyDPP();
}

void RenderBucket_ExecuteAllInstances(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_RENDER_BUCKET) == 0)
	{
		return;
	}

#if defined(CTR_NATIVE)
	if (NativeRt_IsEnabled())
	{
		MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_INSTANCES);
		RenderBucket_RtAddModels(gGT, (u8)sdata->LOD[(gGT->numPlyrCurrGame - 1) | (((gGT->gameMode1 & RELIC_RACE) != 0) ? 4 : 0)]);
	}
#endif
	RenderBucket_Execute(gGT->ptrRenderBucketInstance, &gGT->backBuffer->primMem);
#if defined(CTR_NATIVE)
	NativeRt_EndCapture();
#endif
}

void RenderAllTires(struct GameTracker *gGT)
{
	int numPlyrCurrGame;
	struct PrimMem *gGT_primMem;

	if ((gGT->renderFlags & RENDER_FLAG_TIRES) == 0)
	{
		return;
	}

	gGT_primMem = &gGT->backBuffer->primMem;
	numPlyrCurrGame = gGT->numPlyrCurrGame;

#if defined(CTR_NATIVE)
	if (NativeRt_IsEnabled())
	{
		MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_INSTANCES);
	}
#endif

	if (gGT->threadBuckets[PLAYER].thread != 0)
	{
		DrawTires_Solid(gGT->threadBuckets[PLAYER].thread, gGT_primMem, numPlyrCurrGame);
		DrawTires_Reflection(gGT->threadBuckets[PLAYER].thread, gGT_primMem, numPlyrCurrGame);
	}

	if (gGT->numBotsNextGame != 0)
	{
		DrawTires_Solid(gGT->threadBuckets[ROBOT].thread, gGT_primMem, numPlyrCurrGame);
		DrawTires_Reflection(gGT->threadBuckets[ROBOT].thread, gGT_primMem, numPlyrCurrGame);
	}

	if (gGT->threadBuckets[GHOST].thread != 0)
	{
		DrawTires_Solid(gGT->threadBuckets[GHOST].thread, gGT_primMem, numPlyrCurrGame);
		DrawTires_Reflection(gGT->threadBuckets[GHOST].thread, gGT_primMem, numPlyrCurrGame);
	}

#if defined(CTR_NATIVE)
	NativeRt_EndCapture();
#endif
}

void RenderAllShadows(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_SHADOWS) == 0)
	{
		return;
	}
	VehGroundShadow_Main();
}

void RenderAllHeatParticles(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_HEAT_EFFECT) == 0)
	{
		return;
	}

	Torch_Main(gGT->particleList_heatWarp, &gGT->pushBuffer[0], &gGT->backBuffer->primMem, gGT->numPlyrCurrGame, gGT->swapchainIndex * 0x128);
}

static s32 RenderAllLevelGeometry_ScaleDistanceShift8(s32 distToScreen, s32 scale)
{
	s32 product = CTR_MipsMulLo(distToScreen, scale);

	if (product < 0)
	{
		product = CTR_MipsAddLo(product, 0xff);
	}

	return CTR_MipsSra(product, 8);
}

#if defined(CTR_NATIVE)
#define MAIN_RENDER_LEVEL_HAS_SCVERT 4
#define MAIN_RENDER_LEVEL_HAS_GLOW   1

// Special Nights: split screen, drawn as well as a race alone.
//
// Retail draws the track in a way of its own for every number of players. With three
// or four, coarse textures and big polygons begin some 1600 units away, where one
// player has them from 10800 on, and there is no sky but its glow. Here every view is
// drawn as the single player's is, and changes its detail at the same distances.
internal void MainRender_FullViews(struct GameTracker *gGT, struct Level *level1, struct mesh_info *mesh)
{
	struct MainRenderLevelGeometryScratch *scratch = CTR_SCRATCHPAD_PTR(struct MainRenderLevelGeometryScratch, 0);
	struct VisMem *visMem = gGT->visMem1;
	const s32 players = gGT->numPlyrCurrGame;

	if ((level1->configFlags & MAIN_RENDER_LEVEL_HAS_SCVERT) != 0)
	{
		// Each vertex is worked out from what it was at first: it doesn't matter how many see it.
		for (s32 i = 0; i < players; i++)
		{
			AnimateQuad(gGT->timer << 7, level1->numSCVert, level1->ptrSCVert, visMem->visSCVertList[i]);
		}
	}
	else if (players == 2)
	{
		AnimateWater2P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, visMem->visOVertList[0], visMem->visOVertList[1]);
	}
	else if (players == 3)
	{
		AnimateWater3P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, visMem->visOVertList[0], visMem->visOVertList[1],
		               visMem->visOVertList[2]);
	}
	else
	{
		AnimateWater4P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, visMem->visOVertList[0], visMem->visOVertList[1],
		               visMem->visOVertList[2], visMem->visOVertList[3]);
	}

	RenderLists_PreInit();
	gGT->bspLeafsDrawn = 0;
	for (s32 i = 0; i < players; i++)
	{
		struct PushBuffer *pb = &gGT->pushBuffer[i];
		// A quarter of the screen has half the lens for the same angle of view.
		const s32 lens = (players > 2) ? (pb->distanceToScreen_PREV * 2) : pb->distanceToScreen_PREV;

		// One view after the other, all with the first one's lists. The draws before
		// used this scratch memory for something else.
		CTR_ClearRenderLists_1P2P(gGT, 1);
		scratch->depthScale = RenderAllLevelGeometry_ScaleDistanceShift8(lens, 0x2080);
		scratch->bspLodDistanceThreshold = CTR_MipsMulLo(lens, 0x1a);
		scratch->textureLodDepthThreshold0 = CTR_MipsMulLo(lens, 0x18);
		scratch->textureLodDepthThreshold1 = CTR_MipsMulLo(lens, 0xc);
		scratch->topLevelNearDepthThreshold = CTR_MipsMulLo(lens, 7);
		scratch->recursiveNearDepthThreshold = RenderAllLevelGeometry_ScaleDistanceShift8(lens, 0x380);
		scratch->fullDynamicFadeDepthStart = CTR_MipsAddLo(scratch->bspLodDistanceThreshold, MAIN_RENDER_LEVEL_GEOMETRY_FULL_DYNAMIC_FADE_OFFSET);

		gGT->bspLeafsDrawn += RenderLists_Init1P2P(mesh->bspRoot, visMem->visLeafList[i], pb, (u32)&gGT->LevRenderLists[0], visMem->bspList[i], 1);
		if (NativeRt_IsEnabled())
		{
			MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_LEVEL);
		}
		MainRender_FineCorners(pb, 0);
		DrawLevelOvr1P(&gGT->LevRenderLists[0], pb, (struct BSP *)mesh, &gGT->backBuffer->primMem, visMem->visFaceList[i], level1->ptr_tex_waterEnvMap);
		MainRender_FineCorners(NULL, 0);
		NativeRt_EndCapture();

		NativeRt_BeginNightTint(gGT->backBuffer->primMem.cursor, NATIVE_RT_TINT_SKY);
		MainRender_Sky(level1->ptr_skybox, pb, &gGT->backBuffer->primMem);
		if (((level1->configFlags & MAIN_RENDER_LEVEL_HAS_GLOW) != 0) || (level1->ptr_skybox == NULL))
		{
			CAM_SkyboxGlow(&level1->glowGradient[0], pb, &gGT->backBuffer->primMem, &pb->ptrOT[0x3ff]);
		}
		NativeRt_EndNightTint(gGT->backBuffer->primMem.cursor);
	}
}
#endif

void RenderAllLevelGeometry(struct GameTracker *gGT, struct Level *level1, struct mesh_info *ptr_mesh_info)
{
	int i;
	s32 distToScreen;
	int numPlyrCurrGame;
	struct MainRenderLevelGeometryScratch *scratch;
	struct PushBuffer *pushBuffer;

	if (level1 == 0)
	{
		return;
	}

	if (ptr_mesh_info == 0)
	{
		return;
	}

	numPlyrCurrGame = gGT->numPlyrCurrGame;

#if defined(CTR_NATIVE)
	if ((numPlyrCurrGame > 1) && !NativeDisplay_RetailTracks())
	{
		MainRender_FullViews(gGT, level1, ptr_mesh_info);
		return;
	}
#endif

	if (numPlyrCurrGame == 1)
	{
		CTR_ClearRenderLists_1P2P(gGT, 1);

		// === Temporary 60FPS macros ===
		// Emulate 30fps on 60fps for SCVert and OVert

		// if no SCVert
		if ((level1->configFlags & 4) == 0)
		{
			// assume OVert (no primitives generated here)
			AnimateWater1P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, gGT->visMem1->visOVertList[0]);
		}

		// if SCVert
		else
		{
			// draw SCVert (no primitives generated here
			AnimateQuad(gGT->timer << 7, level1->numSCVert, level1->ptrSCVert, gGT->visMem1->visSCVertList[0]);
		}

		// camera of player 1
		pushBuffer = &gGT->pushBuffer[0];
		scratch = CTR_SCRATCHPAD_PTR(struct MainRenderLevelGeometryScratch, 0);

		if (
		    // adv character selection screen
		    (gGT->levelID == ADVENTURE_GARAGE) ||

		    // cutscene that's not Crash Bandicoot intro
		    // where he's sleeping and snoring on a hill
		    (((gGT->gameMode1 & GAME_CUTSCENE) != 0) && (gGT->levelID != INTRO_CRASH)))
		{
			// relationship between near-clip and far-clip,
			// for each RenderList LOD set in the level
			scratch->depthScale = 0x1e00;
			scratch->bspLodDistanceThreshold = 0x640;
			scratch->textureLodDepthThreshold0 = 0x640;
			scratch->textureLodDepthThreshold1 = 0x500;
			scratch->topLevelNearDepthThreshold = 0x280;
			scratch->recursiveNearDepthThreshold = 0x140;
			scratch->fullDynamicFadeDepthStart = scratch->bspLodDistanceThreshold + MAIN_RENDER_LEVEL_GEOMETRY_FULL_DYNAMIC_FADE_OFFSET;
		}

		// every non-cutscene,
		// except for Crash Bandicoot intro
		else
		{
			// 0x1c2 in 1P mode
			distToScreen = pushBuffer->distanceToScreen_PREV;

			scratch->depthScale = RenderAllLevelGeometry_ScaleDistanceShift8(distToScreen, 0x2080);
			scratch->bspLodDistanceThreshold = CTR_MipsMulLo(distToScreen, 0x1a);
			scratch->textureLodDepthThreshold0 = CTR_MipsMulLo(distToScreen, 0x18);
			scratch->textureLodDepthThreshold1 = CTR_MipsMulLo(distToScreen, 0xc);
			scratch->topLevelNearDepthThreshold = CTR_MipsMulLo(distToScreen, 7);
			scratch->recursiveNearDepthThreshold = RenderAllLevelGeometry_ScaleDistanceShift8(distToScreen, 0x380);
			scratch->fullDynamicFadeDepthStart = CTR_MipsAddLo(scratch->bspLodDistanceThreshold, MAIN_RENDER_LEVEL_GEOMETRY_FULL_DYNAMIC_FADE_OFFSET);
		}

		RenderLists_PreInit();
		gGT->bspLeafsDrawn = 0;

		gGT->bspLeafsDrawn += RenderLists_Init1P2P(ptr_mesh_info->bspRoot, gGT->visMem1->visLeafList[0], pushBuffer, (u32)&gGT->LevRenderLists[0],
		                                           gGT->visMem1->bspList[0], numPlyrCurrGame);

		// 226-229
#if defined(CTR_NATIVE)
		if (NativeRt_IsEnabled())
		{
			MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_LEVEL);
		}
		MainRender_FineCorners(pushBuffer, 0);
#endif
		DrawLevelOvr1P(&gGT->LevRenderLists[0], pushBuffer, (struct BSP *)ptr_mesh_info, &gGT->backBuffer->primMem, gGT->visMem1->visFaceList[0],
		               level1->ptr_tex_waterEnvMap); // waterEnvMap?
#if defined(CTR_NATIVE)
		MainRender_FineCorners(NULL, 0);
		NativeRt_EndCapture();
#endif

#if defined(CTR_NATIVE)
		NativeRt_BeginNightTint(gGT->backBuffer->primMem.cursor, NATIVE_RT_TINT_SKY);
		MainRender_Sky(level1->ptr_skybox, pushBuffer, &gGT->backBuffer->primMem);
#else
		DrawSky_Full(level1->ptr_skybox, pushBuffer, &gGT->backBuffer->primMem);
#endif
#if defined(CTR_NATIVE)
		NativeRt_EndNightTint(gGT->backBuffer->primMem.cursor);
#endif

		// skybox gradient
		if ((level1->configFlags & 1) != 0)
		{
			goto SkyboxGlow;
		}

		return;
	}

	if (numPlyrCurrGame == 2)
	{
		CTR_ClearRenderLists_1P2P(gGT, 2);

		// if no SCVert
		if ((level1->configFlags & 4) == 0)
		{
			// assume OVert (no primitives generated here)
			AnimateWater2P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, gGT->visMem1->visOVertList[0],
			               gGT->visMem1->visOVertList[1]);
		}

		RenderLists_PreInit();
		gGT->bspLeafsDrawn = 0;

		for (i = 0; i < numPlyrCurrGame; i++)
		{
			gGT->bspLeafsDrawn += RenderLists_Init1P2P(ptr_mesh_info->bspRoot, gGT->visMem1->visLeafList[i], &gGT->pushBuffer[i], (u32)&gGT->LevRenderLists[i],
			                                           gGT->visMem1->bspList[i], numPlyrCurrGame);
		}

		// 226-229
#if defined(CTR_NATIVE)
		if (NativeRt_IsEnabled())
		{
			MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_LEVEL);
		}
#endif
		DrawLevelOvr2P(&gGT->LevRenderLists[0], &gGT->pushBuffer[0], (struct BSP *)ptr_mesh_info, &gGT->backBuffer->primMem, gGT->visMem1->visFaceList[0],
		               gGT->visMem1->visFaceList[1],
		               level1->ptr_tex_waterEnvMap); // waterEnvMap?
#if defined(CTR_NATIVE)
		NativeRt_EndCapture();
#endif

		goto SkyboxGlow;
	}

	// 3P or 4P
	CTR_ClearRenderLists_3P4P(gGT, numPlyrCurrGame);

	// if no SCVert
	if ((level1->configFlags & 4) == 0)
	{
		if (numPlyrCurrGame == 3)
		{
			// assume OVert (no primitives generated here)
			AnimateWater3P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, gGT->visMem1->visOVertList[0],
			               gGT->visMem1->visOVertList[1], gGT->visMem1->visOVertList[2]);
		}

		else // 4P mode
		{
			// assume OVert (no primitives generated here)
			AnimateWater4P(gGT->timer, level1->numWaterVertices, level1->ptr_water, level1->ptr_tex_waterEnvMap, gGT->visMem1->visOVertList[0],
			               gGT->visMem1->visOVertList[1], gGT->visMem1->visOVertList[2], gGT->visMem1->visOVertList[3]);
		}
	}

	RenderLists_PreInit();
	gGT->bspLeafsDrawn = 0;

	for (i = 0; i < numPlyrCurrGame; i++)
	{
		gGT->bspLeafsDrawn += RenderLists_Init3P4P(ptr_mesh_info->bspRoot, gGT->visMem1->visLeafList[i], &gGT->pushBuffer[i], (u32)&gGT->LevRenderLists[i],
		                                           gGT->visMem1->bspList[i]);
	}

	if (numPlyrCurrGame == 3)
	{
		// 226-229
#if defined(CTR_NATIVE)
		if (NativeRt_IsEnabled())
		{
			MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_LEVEL);
		}
#endif
		DrawLevelOvr3P(&gGT->LevRenderLists[0], &gGT->pushBuffer[0], (struct BSP *)ptr_mesh_info, &gGT->backBuffer->primMem, gGT->visMem1->visFaceList[0],
		               gGT->visMem1->visFaceList[1], gGT->visMem1->visFaceList[2],
		               level1->ptr_tex_waterEnvMap); // waterEnvMap?
#if defined(CTR_NATIVE)
		NativeRt_EndCapture();
#endif
	}

	else // 4P mode
	{
		// 226-229
#if defined(CTR_NATIVE)
		if (NativeRt_IsEnabled())
		{
			MainFrame_RtBeginCapture(gGT, NATIVE_RT_CAPTURE_LEVEL);
		}
#endif
		DrawLevelOvr4P(&gGT->LevRenderLists[0], &gGT->pushBuffer[0], (struct BSP *)ptr_mesh_info, &gGT->backBuffer->primMem, gGT->visMem1->visFaceList[0],
		               gGT->visMem1->visFaceList[1], gGT->visMem1->visFaceList[2], gGT->visMem1->visFaceList[3],
		               level1->ptr_tex_waterEnvMap); // waterEnvMap?
#if defined(CTR_NATIVE)
		NativeRt_EndCapture();
#endif
	}

SkyboxGlow:

	// skybox gradient
	for (i = 0; i < numPlyrCurrGame; i++)
	{
		pushBuffer = &gGT->pushBuffer[i];
#if defined(CTR_NATIVE)
		NativeRt_BeginNightTint(gGT->backBuffer->primMem.cursor, NATIVE_RT_TINT_SKY);
#endif
		CAM_SkyboxGlow(&level1->glowGradient[0], pushBuffer, &gGT->backBuffer->primMem, &pushBuffer->ptrOT[0x3ff]);
#if defined(CTR_NATIVE)
		NativeRt_EndNightTint(gGT->backBuffer->primMem.cursor);
#endif
	}

	return;
}

void WindowBoxLines(struct GameTracker *gGT)
{
	int i;

	// only battle and 3P4P mode allowed
	if ((gGT->gameMode1 & BATTLE_MODE) == 0)
	{
		return;
	}
	if (gGT->numPlyrCurrGame < 3)
	{
		return;
	}

	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		Color color;
		ColorCode_SetPacked(&color, *data.ptrColor[gGT->drivers[i]->BattleHUD.teamID + PLAYER_BLUE]);
		RECTMENU_DrawOuterRect_LowLevel(

		    // dimensions, thickness
		    &gGT->pushBuffer[i].rect, 4, 2,

		    // color data
		    &color,

		    0,

		    // pushBuffer_UI = 0x1388
		    &gGT->pushBuffer_UI.ptrOT[3]);
	}
}

void WindowDivsionLines(struct GameTracker *gGT)
{
	POLY_F4 *p;
	int numPlyrCurrGame;

	numPlyrCurrGame = gGT->numPlyrCurrGame;

	// horizontal bar
	if (numPlyrCurrGame > 1)
	{
		p = gGT->backBuffer->primMem.cursor;

		// set R, G, B, CODE, all to zero,
		// this makes black color, and invalid CODE
		CtrGpu_WriteColorCode(&p->r0, 0);

		// this sets CODE to the proper value
		setPolyF4(p);

		// Make four (x,y) coordinates
		p->y0 = 0x6a;
		p->y1 = 0x6a;
		p->x0 = 0;
		p->x1 = 0x200;

		p->x2 = 0;
		p->y2 = 0x6e;
		p->x3 = 0x200;
		p->y3 = 0x6e;
#if defined(CTR_NATIVE)
		// Special Nights: exactly what the views leave free, as far as a widescreen picture goes.
		const RECT *above = &gGT->pushBuffer[0].rect;
		const RECT *below = &gGT->pushBuffer[(numPlyrCurrGame > 2) ? 2 : 1].rect;
		const s16 side = (s16)NativeDisplay_GetSideExtension(SCREEN_WIDTH);
		p->x0 = p->x2 = (s16)-side;
		p->x1 = p->x3 = (s16)(SCREEN_WIDTH + side);
		p->y0 = p->y1 = (s16)(above->y + above->h);
		p->y2 = p->y3 = below->y;
#endif

		// Draw a bar from left to right,
		// dividing the screen in half on top and bottom
		AddPrim(&gGT->pushBuffer_UI.ptrOT[3], p);

		gGT->backBuffer->primMem.cursor = (void *)(p + 1);
	}

	// vertical bar
	if (numPlyrCurrGame > 2)
	{
#if 0
		gGT->drivers[0]->numWumpas = DRIVER_WUMPA_JUICED_COUNT;
		gGT->drivers[0]->heldItemID = HELD_ITEM_TNT;
		gGT->drivers[1]->numWumpas = DRIVER_WUMPA_JUICED_COUNT;
		gGT->drivers[1]->heldItemID = HELD_ITEM_TNT;
#endif

		p = gGT->backBuffer->primMem.cursor;

		// set R, G, B, CODE, all to zero,
		// this makes black color, and invalid CODE
		CtrGpu_WriteColorCode(&p->r0, 0);

		// this sets CODE to the proper value
		setPolyF4(p);

		// Make four (x,y) coordinates
		p->x0 = 0xfd;
		p->x2 = 0xfd;
		p->y0 = 0;
		p->x1 = 0x103;

		p->y1 = 0;
		p->y2 = 0xd8;
		p->x3 = 0x103;
		p->y3 = 0xd8;
#if defined(CTR_NATIVE)
		p->x0 = p->x2 = (s16)(gGT->pushBuffer[0].rect.x + gGT->pushBuffer[0].rect.w);
		p->x1 = p->x3 = gGT->pushBuffer[1].rect.x;
#endif

		// Draw a bar from left to right,
		// dividing the screen in half on top and bottom
		AddPrim(&gGT->pushBuffer_UI.ptrOT[3], p);

		// backBuffer->primMem.cursor
		gGT->backBuffer->primMem.cursor = (void *)(p + 1);
	}

	// if numPlyrCurrGame is 3
	if (numPlyrCurrGame == '\x03')
	{
		// This is useless, cause it gets cleared
		// to black anyway, even without this block,
		// at least it does it Crash Cove, does it always?

		p = gGT->backBuffer->primMem.cursor;

		// set R, G, B, CODE, all to zero,
		// this makes black color, and invalid CODE
		CtrGpu_WriteColorCode(&p->r0, 0);

		// this sets CODE to the proper value
		setPolyF4(p);

		// xy0
		p->x0 = 0x100;
		p->x2 = 0x100;
		p->y0 = 0x6c;
		p->y1 = 0x6c;
		p->x1 = 0x200;
		p->y2 = 0xd8;
		p->x3 = 0x200;
		p->y3 = 0xd8;
#if defined(CTR_NATIVE)
		p->x1 = p->x3 = (s16)(SCREEN_WIDTH + NativeDisplay_GetSideExtension(SCREEN_WIDTH));
#endif

		// Draw a bar from left to right,
		// dividing the screen in half on top and bottom
		AddPrim(&gGT->pushBuffer_UI.ptrOT[3], p);

		// backBuffer->primMem.cursor
		gGT->backBuffer->primMem.cursor = (void *)(p + 1);
	}
}

void RenderDispEnv_UI(struct GameTracker *gGT)
{
	struct PushBuffer *pb = &gGT->pushBuffer_UI;

	PushBuffer_SetDrawEnv_Normal(&pb->ptrOT[4], pb, gGT->backBuffer, 0, 0);
}

int ReadyToFlip(struct GameTracker *gGT)
{
	return
	    // two VSYNCs passed, 30fps lock
	    (sdata->vsyncTillFlip < 1) &&

	    // if DrawOTag finished
	    (gGT->bool_DrawOTag_InProgress == 0);
}

int ReadyToBreak(struct GameTracker *gGT)
{
	return

	    // if more than 6 VSYNCs passed since
	    // the last successful draw, FPS < 10fps
	    gGT->vSync_between_drawSync > 6;
}

void RenderVSYNC(struct GameTracker *gGT)
{
	gGT->clockDurationStall = Timer_GetTime_Total();

	// render checkered flag
	if ((gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) != 0)
	{
		// Wait until "next" vsync,
		// Main Menu at 45fps will cap to 30fps
		// Levels+RaceFlag at 25fps will cap to 20fps
		VSync(0);
	}


	while (1)
	{
#ifdef CTR_NATIVE
		// NOTE(aalhendi): Native host sync needs DrawSync polling here; retail
		// falls through to the BreakDraw guard below instead.
		// must be called in the loop,
		// or else it wont properly sync
		DrawSync(0);

		// A frame that took a little over two VBlanks goes out right away. The
		// VSync below would first sit out a whole third one.
		Platform_EmitDueVBlanks();
#endif

		if (ReadyToFlip(gGT))
		{
			// quit, end of stall
			return;
		}

#ifdef CTR_NATIVE
		// NOTE(aalhendi): Retail waits on GPU/vblank hardware here. Native
		// owns that wait in VSync(), which also emits the VBlank callback.
		VSync(0);
#endif

#ifndef CTR_NATIVE
		if (ReadyToBreak(gGT))
		{
			// just quit and try the next frame
			BreakDraw();
			return;
		}
#endif
	}
}

#ifndef CTR_NATIVE
void RenderFMV()
{
	if (sdata->boolPlayVideoSTR == 1)
	{
		MM_Video_CheckIfFinished(1);

		MoveImage(&sdata->videoSTR_src_vramRect, sdata->videoSTR_dst_vramX, sdata->videoSTR_dst_vramY);

		DrawSync(0);
	}
}
#endif

#if defined(CTR_NATIVE)
// Whether the game may go on while its picture is drawn, as on the PS1. Only while people
// drive: menus, loading and cutscenes have other business with the graphics card, and
// nothing to gain.
b32 MainFrame_DrawsBeside(const struct GameTracker *gGT)
{
	const u32 other = LOADING | MAIN_MENU | GAME_CUTSCENE | ADVENTURE_ARENA | PAUSE_ALL;
	return (sdata->mainGameState == 3) && (sdata->Loading.stage == LOAD_IDLE) && (gGT->level1 != NULL) && ((gGT->gameMode1 & other) == 0);
}
#endif

void RenderSubmit(struct GameTracker *gGT)
{
	// 1 VSYNC = 60fps
	// 2 VSYNCs = 30fps

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDER_SUBMIT);
#endif

	gGT->clockDurationStall = Timer_GetTime_Elapsed(gGT->clockDurationStall, 0);

#if defined(CTR_NATIVE)

	sdata->vsyncTillFlip = 2;

	// Native still renders immediately through PsyCross, so keep the host GPU's
	// active draw/display envs in step with the retail DB selected this frame.
	PutDrawEnv(&gGT->backBuffer->drawEnv);
	gGT->frontBuffer = &gGT->db[1 - gGT->swapchainIndex];
	PutDispEnv(&gGT->frontBuffer->dispEnv);

#else

	// do I need the "if"? will it ever be nullptr?
	if (gGT->frontBuffer != 0)
	{
		sdata->vsyncTillFlip = 2;
		gGT->unk1cc4[5] = gGT->unk1cc4[0];

		if ((sdata->boolDebugDispEnv & 1) != 0)
			PutDispEnv(&sdata->blank_debug_DispEnv);
		else
			PutDispEnv(&gGT->frontBuffer->dispEnv);
		PutDrawEnv(&gGT->frontBuffer->drawEnv);
		gGT->frontBuffer = 0;
	}

	// swap=0, get db[1]
	// swap=1, get db[0]
	gGT->frontBuffer = &gGT->db[1 - gGT->swapchainIndex];
#endif

	gGT->bool_DrawOTag_InProgress = 1;

	void *ot = &gGT->pushBuffer[0].ptrOT[0x3ff];

#if defined(CTR_NATIVE)
	if (MainFrame_DrawsBeside(gGT))
	{
		Platform_SubmitPicture(ot);
	}
	else
#endif
	{
		DrawOTag(ot);
	}

	gGT->frameTimer_notPaused = gGT->frameTimer_VsyncCallback;

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDER_SUBMIT);
#endif
}
