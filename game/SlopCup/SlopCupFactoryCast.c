#include <common.h>

#include "SlopCup.h"

#include <math.h>

// Slop Cup track 2: how the works run. The same thing goes round all day, and every
// step of it has its own place along the lap:
//
//   the ladle      fills a mould (at the bend before the closed hall)
//   the line       carries it with the karts, under three presses that stamp in time
//                  with it: a bowl, a rim, ribs
//   the fitter     puts something on top (at the bend after the first drop)
//   the line back  comes towards the karts; a ram from each side shoves an arm on
//   the bath       makes it gold, the wheel turns it over, the pipe fills it
//   the gate       and there they are
//
// And in HEAD OFFICE workers go by on a rail, lose their heads and get new ones.
// The wrong ones. Whoever drives under that machine gets one as well, by the rules
// for TNT: hop it off, or else.
//
// Everything runs on one clock that starts with the race, so that it can be learned.

#if defined(CTR_NATIVE)

enum SlopFactoryRole
{
	// What is on the line, in the order in which it comes to be. (Swapped as it goes.)
	SLOP_ROLE_LUMP,
	SLOP_ROLE_STRUCK,
	SLOP_ROLE_RIMMED,
	SLOP_ROLE_RIBBED,
	SLOP_ROLE_STEMMED,
	SLOP_ROLE_ONE_ARM,
	SLOP_ROLE_ARMED,
	SLOP_ROLE_GILDED,
	SLOP_ROLE_SLOP_CUP,
	SLOP_ROLE_PRESS,
	SLOP_ROLE_LADLE,
	SLOP_ROLE_FITTER,
	SLOP_ROLE_RAM,
	SLOP_ROLE_HOIST,
	SLOP_ROLE_TURNER,
	SLOP_ROLE_STREAM,
	SLOP_ROLE_COG,
	SLOP_ROLE_HEAD_TAKER,
	SLOP_ROLE_HEAD_GIVER,
	SLOP_ROLE_WORKER,
	SLOP_ROLE_HEADLESS,
	SLOP_ROLE_MISFIT,
	SLOP_ROLE_WORN_HEAD,
	SLOP_ROLE_PATCH, // a shadow
	SLOP_FACTORY_ROLES,
};

enum SlopFactoryJob
{
	SLOP_JOB_NONE, // stands there and moves its limbs
	SLOP_JOB_LINE,
	SLOP_JOB_LINE_BACK,
	SLOP_JOB_PRESS,
	SLOP_JOB_RAM,
	SLOP_JOB_CASTING,
	SLOP_JOB_STEMMING,
	SLOP_JOB_GILDING,
	SLOP_JOB_TURNING,
	SLOP_JOB_FINISHED,
	SLOP_JOB_RAIL,
	SLOP_JOB_TAKER,
	SLOP_JOB_GIVER,
	SLOP_JOB_CLAW, // the one that does not look
	SLOP_JOB_COG,
};

#define SLOP_LINE_PIECES 5
#define SLOP_BACK_PIECES 4
#define SLOP_RAIL_PIECES 3

global_variable const struct SlopActor s_slopFactoryCast[] = {
    // Shadows first: they lie under everything.
    {.role = SLOP_ROLE_PATCH, .node = 10.75f},
    {.role = SLOP_ROLE_PRESS, .job = SLOP_JOB_PRESS, .node = 10.75f, .phase = 0.0f},
    {.role = SLOP_ROLE_PATCH, .node = 11.95f},
    {.role = SLOP_ROLE_PRESS, .job = SLOP_JOB_PRESS, .node = 11.95f, .phase = 1.0f},
    {.role = SLOP_ROLE_PATCH, .node = 13.05f},
    {.role = SLOP_ROLE_PRESS, .job = SLOP_JOB_PRESS, .node = 13.05f, .phase = 2.0f},
    {.role = SLOP_ROLE_PATCH, .node = 19.30f},
    {.role = SLOP_ROLE_HEAD_GIVER, .job = SLOP_JOB_CLAW, .node = 19.30f, .phase = 0.0f},
    {.role = SLOP_ROLE_PATCH, .node = 19.88f},
    {.role = SLOP_ROLE_HEAD_GIVER, .job = SLOP_JOB_CLAW, .node = 19.88f, .phase = 1.0f},
    {.role = SLOP_ROLE_LUMP, .job = SLOP_JOB_LINE, .node = 11.40f, .phase = 0.0f},
    {.role = SLOP_ROLE_LUMP, .job = SLOP_JOB_LINE, .node = 11.40f, .phase = 1.0f},
    {.role = SLOP_ROLE_LUMP, .job = SLOP_JOB_LINE, .node = 11.40f, .phase = 2.0f},
    {.role = SLOP_ROLE_LUMP, .job = SLOP_JOB_LINE, .node = 11.40f, .phase = 3.0f},
    {.role = SLOP_ROLE_LUMP, .job = SLOP_JOB_LINE, .node = 11.40f, .phase = 4.0f},
    {.role = SLOP_ROLE_STEMMED, .job = SLOP_JOB_LINE_BACK, .node = 30.30f, .phase = 0.0f},
    {.role = SLOP_ROLE_STEMMED, .job = SLOP_JOB_LINE_BACK, .node = 30.30f, .phase = 1.0f},
    {.role = SLOP_ROLE_STEMMED, .job = SLOP_JOB_LINE_BACK, .node = 30.30f, .phase = 2.0f},
    {.role = SLOP_ROLE_STEMMED, .job = SLOP_JOB_LINE_BACK, .node = 30.30f, .phase = 3.0f},
    {.role = SLOP_ROLE_RAM, .job = SLOP_JOB_RAM, .node = 30.90f, .side = -1.0f},
    {.role = SLOP_ROLE_RAM, .job = SLOP_JOB_RAM, .node = 29.90f, .side = 1.0f},
    {.role = SLOP_ROLE_LUMP, .job = SLOP_JOB_CASTING, .node = 7.00f, .side = 1.0f},
    {.role = SLOP_ROLE_LADLE, .job = SLOP_JOB_CASTING, .node = 7.00f, .side = 1.0f},
    {.role = SLOP_ROLE_WORKER, .node = 7.00f, .side = 1.0f, .phase = 0.2f},
    {.role = SLOP_ROLE_RIBBED, .job = SLOP_JOB_STEMMING, .node = 16.10f, .side = -1.0f},
    {.role = SLOP_ROLE_FITTER, .job = SLOP_JOB_STEMMING, .node = 16.10f, .side = -1.0f},
    {.role = SLOP_ROLE_WORKER, .job = SLOP_JOB_RAIL, .node = 19.40f, .phase = 0.0f},
    {.role = SLOP_ROLE_WORKER, .job = SLOP_JOB_RAIL, .node = 19.40f, .phase = 1.0f},
    {.role = SLOP_ROLE_WORKER, .job = SLOP_JOB_RAIL, .node = 19.40f, .phase = 2.0f},
    {.role = SLOP_ROLE_HEAD_TAKER, .job = SLOP_JOB_TAKER, .node = 19.08f},
    {.role = SLOP_ROLE_HEAD_GIVER, .job = SLOP_JOB_GIVER, .node = 19.62f},
    {.role = SLOP_ROLE_ARMED, .job = SLOP_JOB_GILDING, .node = 35.05f, .side = 1.0f},
    {.role = SLOP_ROLE_HOIST, .job = SLOP_JOB_GILDING, .node = 35.05f, .side = 1.0f},
    {.role = SLOP_ROLE_TURNER, .job = SLOP_JOB_TURNING, .node = 35.95f, .side = 1.0f},
    {.role = SLOP_ROLE_STREAM, .job = SLOP_JOB_TURNING, .node = 35.95f, .side = 1.0f},
    {.role = SLOP_ROLE_GILDED, .job = SLOP_JOB_TURNING, .node = 35.95f, .side = 1.0f},
    {.role = SLOP_ROLE_SLOP_CUP, .job = SLOP_JOB_FINISHED, .node = 37.50f, .side = 1.0f, .phase = 0.0f},
    {.role = SLOP_ROLE_MISFIT, .node = 37.86f, .side = 1.0f, .phase = 0.5f},
    {.role = SLOP_ROLE_SLOP_CUP, .job = SLOP_JOB_FINISHED, .node = 38.22f, .side = 1.0f, .phase = 0.4f},
    {.role = SLOP_ROLE_COG, .job = SLOP_JOB_COG, .node = 3.40f, .phase = 0.0f, .landmark = true},
    {.role = SLOP_ROLE_COG, .job = SLOP_JOB_COG, .node = 3.40f, .phase = 1.0f, .landmark = true},
    {.role = SLOP_ROLE_COG, .job = SLOP_JOB_COG, .node = 26.60f, .phase = 2.0f, .landmark = true},
};

#define SLOP_IRONED  {0.98f, 0.94f, 0.92f}
#define SLOP_MACHINE {0.94f, 0.90f, 0.88f}

global_variable const struct SlopSitter s_slopFactorySitters[] = {
    {"slop cup", Slop_ShapeSlopCup, SLOP_CUP_FRAMES, true, SLOP_ROLE_SLOP_CUP, {1.0f, 1.0f, 1.0f}},
    {"press", Slop_ShapePress, SLOP_PRESS_FRAMES, false, SLOP_ROLE_PRESS, SLOP_MACHINE},
    {"ladle", Slop_ShapeLadle, SLOP_LADLE_FRAMES, false, SLOP_ROLE_LADLE, SLOP_MACHINE},
    {"gilded", Slop_ShapeGilded, 1, true, SLOP_ROLE_GILDED, {1.0f, 1.0f, 1.0f}},
    {"armed", Slop_ShapeArmed, 1, true, SLOP_ROLE_ARMED, SLOP_IRONED},
    {"one arm", Slop_ShapeOneArm, 1, true, SLOP_ROLE_ONE_ARM, SLOP_IRONED},
    {"stemmed", Slop_ShapeStemmed, 1, true, SLOP_ROLE_STEMMED, SLOP_IRONED},
    {"ribbed", Slop_ShapeRibbed, 1, true, SLOP_ROLE_RIBBED, SLOP_IRONED},
    {"rimmed", Slop_ShapeRimmed, 1, true, SLOP_ROLE_RIMMED, SLOP_IRONED},
    {"struck", Slop_ShapeStruck, 1, true, SLOP_ROLE_STRUCK, {1.0f, 1.0f, 1.0f}},
    {"lump", Slop_ShapeLump, 1, true, SLOP_ROLE_LUMP, {1.0f, 1.0f, 1.0f}},
    {"fitter", Slop_ShapeFitter, SLOP_ARM_FRAMES, true, SLOP_ROLE_FITTER, SLOP_MACHINE},
    {"ram", Slop_ShapeRam, 2, false, SLOP_ROLE_RAM, SLOP_MACHINE},
    {"hoist", Slop_ShapeHoist, 1, false, SLOP_ROLE_HOIST, SLOP_MACHINE},
    {"turner", Slop_ShapeTurner, 1, false, SLOP_ROLE_TURNER, {1.0f, 1.0f, 1.0f}},
    {"stream", Slop_ShapeStream, SLOP_STREAM_FRAMES, false, SLOP_ROLE_STREAM, {1.0f, 1.0f, 1.0f}},
    {"cog", Slop_ShapeCog, 1, false, SLOP_ROLE_COG, {0.80f, 0.70f, 0.72f}},
    {"head taker", Slop_ShapeHeadTaker, SLOP_CLAW_FRAMES, false, SLOP_ROLE_HEAD_TAKER, SLOP_MACHINE},
    {"head giver", Slop_ShapeHeadGiver, SLOP_CLAW_FRAMES, false, SLOP_ROLE_HEAD_GIVER, SLOP_MACHINE},
    {"worker", Slop_ShapeWorker, SLOP_WORKER_FRAMES, true, SLOP_ROLE_WORKER, SLOP_IRONED},
    {"headless", Slop_ShapeHeadless, SLOP_WORKER_FRAMES, true, SLOP_ROLE_HEADLESS, SLOP_IRONED},
    {"misfit", Slop_ShapeMisfit, SLOP_WORKER_FRAMES, true, SLOP_ROLE_MISFIT, SLOP_IRONED},
    {"wrong head", Slop_ShapeWornHead, 1, false, SLOP_ROLE_WORN_HEAD, {1.0f, 1.0f, 1.0f}},
    {"patch", Slop_ShapeShade, 1, false, SLOP_ROLE_PATCH, {1.0f, 1.0f, 1.0f}},
};

// ------------------------------------------------------------------ the line

// How far along the lap a place is, and the other way round.
internal float Slop_AlongOf(float node)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const float at = SlopCup_NodeToRow(node);
	const s32 i = SLOP_MIN((s32)at, r->rows - 2);
	return Slop_Lerp(r->row[i].along, r->row[i + 1].along, at - (float)i);
}

internal float Slop_NodeAlong(float along)
{
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	s32 lo = 0, hi = r->rows - 1;
	while (hi - lo > 1)
	{
		const s32 mid = (lo + hi) / 2;
		if (r->row[mid].along <= along)
		{
			lo = mid;
		}
		else
		{
			hi = mid;
		}
	}
	const float a = r->row[lo].along, b = r->row[hi].along;
	return Slop_Lerp(r->row[lo].t, r->row[hi].t, (b > a) ? Slop_Clamp((along - a) / (b - a), 0.0f, 1.0f) : 0.0f);
}

// What moves on a line, or on the rail: out of one hatch, along the road, into the next.
struct SlopLine
{
	float enters, leaves; // nodes
	float reach;          // from beside the road to where it goes along
	s32 pieces;
	float speed; // units a millisecond
};

global_variable const struct SlopLine s_slopLineWith = {SLOP_HATCH_IN, SLOP_HATCH_OUT, SLOP_LINE_REACH, SLOP_LINE_PIECES, SLOP_LINE_SPEED},
                                      s_slopLineBack = {SLOP_HATCH_BACK_IN, SLOP_HATCH_BACK_OUT, SLOP_LINE_REACH, SLOP_BACK_PIECES, SLOP_LINE_SPEED},
                                      s_slopRail = {SLOP_RAIL_FROM, SLOP_RAIL_TO, 0.0f, SLOP_RAIL_PIECES, 0.24f};

internal float Slop_LineLength(const struct SlopLine *l)
{
	return fabsf(Slop_AlongOf(l->leaves) - Slop_AlongOf(l->enters)) + l->reach * 2.0f;
}

// Milliseconds from one piece to the next.
internal float Slop_LineBeat(const struct SlopLine *l)
{
	return Slop_LineLength(l) / (float)l->pieces / l->speed;
}

internal float Slop_LineWay(const struct SlopLine *l, float piece)
{
	const float all = Slop_LineLength(l);
	return fmodf(s_slopStage.clock * l->speed + piece * all / (float)l->pieces, all);
}

// How far down the line a place beside the road is.
internal float Slop_WayOf(const struct SlopLine *l, float node)
{
	return l->reach + fabsf(Slop_AlongOf(node) - Slop_AlongOf(l->enters));
}

// Milliseconds since something was right there; less than nothing just before it.
internal float Slop_SincePiece(const struct SlopLine *l, float node, float early)
{
	const float beat = Slop_LineBeat(l);
	return fmodf(s_slopStage.clock - Slop_WayOf(l, node) / l->speed + early + beat * 64.0f, beat) - early;
}

internal struct SlopV3 Slop_OnLine(const struct SlopLine *l, float way, float *node)
{
	const float all = Slop_LineLength(l), from = Slop_AlongOf(l->enters), to = Slop_AlongOf(l->leaves);
	const float in = SLOP_MIN(way - l->reach, 0.0f), out = SLOP_MIN(all - l->reach - way, 0.0f);
	const float along = Slop_Clamp(way - l->reach, 0.0f, fabsf(to - from));
	*node = Slop_NodeAlong(from + ((to > from) ? along : -along));
	return SlopCup_Drape(*node, 0.0f, in + out, 0.0f, 0.0f);
}

internal void Slop_Wear(struct SlopActor *a, s32 role)
{
	a->inst->model = s_slopStage.model[role];
}

internal void Slop_FaceKarts(struct SlopActor *a, float node, float turn)
{
	const struct SlopSpot home = SlopCup_SpotAt(node, 0.0f);
	a->yaw = atan2f(-home.forward.x, -home.forward.z) + turn;
}

// Bumps whoever drives into something round.
internal void Slop_InTheWay(struct SlopActor *a, struct SlopV3 middle, float radius, float below, float above, s32 damage)
{
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p) && Slop_Bump(a, i, Slop_KartTouches(i, middle, radius, below, above), damage))
		{
			Slop_Sound(SLOP_SOUND_BONK, a->inst);
		}
	}
}

internal void Slop_PlayLine(struct SlopActor *a)
{
	const b32 back = a->job == SLOP_JOB_LINE_BACK;
	const struct SlopLine *l = back ? &s_slopLineBack : &s_slopLineWith;
	const float way = Slop_LineWay(l, a->phase), all = Slop_LineLength(l);
	float node;
	a->pos = Slop_OnLine(l, way, &node);
	Slop_FaceKarts(a, node, 0.0f);
	s32 role;
	if (back)
	{
		role = SLOP_ROLE_STEMMED + ((way > Slop_WayOf(l, SLOP_RAM_LEFT)) ? 1 : 0) + ((way > Slop_WayOf(l, SLOP_RAM_RIGHT)) ? 1 : 0);
	}
	else
	{
		role = SLOP_ROLE_LUMP;
		for (s32 i = 0; i < 3; i++)
		{
			role += (way > Slop_WayOf(l, s_slopPresses[i])) ? 1 : 0;
		}
	}
	Slop_Wear(a, role);
	// Out of the dark of a hatch, and back into one.
	a->size = Slop_Clamp(SLOP_MIN(way, all - way) / 190.0f, 0.02f, 1.0f);
	a->leaf = Slop_LeafUnder(0, (s32)SlopCup_NodeToRow(node), a->pos);
	Slop_SetStage(a, 0.0f, 0.0f);
	if (a->size > 0.9f)
	{
		Slop_InTheWay(a, a->pos, 165.0f, 80.0f, 300.0f, 1);
	}
}

#define SLOP_PRESS_HIGH 470.0f

// Comes down on every piece, and goes along with it while it is down. Its shadow is
// the actor before it.
internal void Slop_PlayPress(struct SlopActor *a)
{
	const struct SlopLine *l = &s_slopLineWith;
	const float beat = Slop_LineBeat(l), at = Slop_SincePiece(l, a->node, beat * 0.5f);
	struct SlopActor *shade = a - 1;
	float high = SLOP_PRESS_HIGH, along = 0.0f, shake = 0.0f;
	s32 frame = 0;
	if (at > 200.0f)
	{
		high = SLOP_PRESS_HIGH * Slop_Ease((at - 200.0f) / 800.0f);
		along = 200.0f * l->speed * (1.0f - Slop_Ease((at - 200.0f) / 500.0f));
		frame = (at < 700.0f) ? 4 : 0;
	}
	else if (at > -20.0f)
	{
		high = 0.0f;
		along = at * l->speed;
		frame = 3;
	}
	else if (at > -160.0f)
	{
		const float f = (at + 160.0f) / 140.0f;
		high = (SLOP_PRESS_HIGH + 60.0f) * (1.0f - f * f);
		along = at * l->speed;
		frame = 2;
	}
	else if (at > -950.0f)
	{
		// Draws itself up and trembles first: time to get out from under it.
		high = SLOP_PRESS_HIGH + 60.0f * Slop_Ease((at + 950.0f) / 350.0f);
		shake = 0.028f * sinf(s_slopStage.clock * 0.06f);
		along = -160.0f * l->speed * Slop_Ease((at + 950.0f) / 350.0f);
		frame = 1;
	}
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 floor = SlopCup_Drape(a->node, 0.0f, 0.0f, along, 0.0f);
	// What is under it is this high by now.
	local_persist const float thick[3] = {196.0f, 200.0f, 226.0f};
	const float rest = thick[(s32)a->phase];
	a->pos = Slop_Add(floor, Slop_V3(0.0f, high + rest, 0.0f));
	Slop_FaceKarts(a, a->node, 0.0f);
	a->inst->animFrame = (u16)frame;
	Slop_SetStage(a, 0.0f, shake);
	shade->pos = floor;
	shade->yaw = a->yaw;
	shade->size = 1.10f - 0.45f * Slop_Clamp(high / SLOP_PRESS_HIGH, 0.0f, 1.0f);
	if (shade->inst != NULL)
	{
		Slop_SetStage(shade, 0.0f, 0.0f);
	}
	const b32 down = (at > -20.0f) && (at < 200.0f), falling = (at > -160.0f) && (at < 60.0f);
	if (down && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SLAM, a->inst);
	}
	a->state = down ? 1 : 0;
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			// Beside the piece there is room for a kart between the teeth and the floor.
			// Not for long.
			const struct SlopV3 d = Slop_Sub(p, floor);
			const b32 under =
			    (fabsf(Slop_Dot(d, home.right)) < 250.0f) && (fabsf(Slop_Dot(d, home.forward)) < 235.0f) && (d.y > -60.0f) && (d.y < high + rest + 60.0f);
			Slop_Bump(a, i, under && (falling || down) && (high < 200.0f), falling ? 3 : 1);
		}
	}
}

// Shoves an arm on from beside the road.
internal void Slop_PlayRam(struct SlopActor *a)
{
	const struct SlopLine *l = &s_slopLineBack;
	const float at = Slop_SincePiece(l, a->node, Slop_LineBeat(l) * 0.5f);
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float rest = home.half + 40.0f, touch = 172.0f;
	float out = rest, along = 0.0f, shake = 0.0f;
	b32 full = true;
	if (at > 150.0f)
	{
		out = Slop_Lerp(touch, rest, Slop_Ease((at - 150.0f) / 700.0f));
		along = -150.0f * l->speed * (1.0f - Slop_Ease((at - 150.0f) / 500.0f));
		full = at > 1300.0f;
	}
	else if (at > 0.0f)
	{
		out = touch;
		along = -at * l->speed;
		full = false;
	}
	else if (at > -340.0f)
	{
		const float f = (at + 340.0f) / 340.0f;
		out = Slop_Lerp(rest + 50.0f, touch, f * f);
		along = -at * l->speed;
	}
	else if (at > -1000.0f)
	{
		out = rest + 50.0f * Slop_Ease((at + 1000.0f) / 400.0f);
		along = 340.0f * l->speed * Slop_Ease((at + 1000.0f) / 400.0f);
		shake = 14.0f * sinf(s_slopStage.clock * 0.055f);
	}
	a->pos = SlopCup_Drape(a->node, 0.0f, a->side * out, along, 0.0f);
	a->pos.y = home.pos.y + shake * 0.4f;
	a->yaw = atan2f(-a->side * home.right.x, -a->side * home.right.z);
	a->inst->animFrame = full ? 0 : 1;
	Slop_SetStage(a, 0.0f, 0.0f);
	const b32 hits = (at > 0.0f) && (a->state == 0);
	if (hits)
	{
		Slop_Sound(SLOP_SOUND_SLAM, a->inst);
	}
	a->state = (at > 0.0f) ? 1 : 0;
	const b32 fast = (at > -340.0f) && (at < 60.0f);
	for (s32 i = 0; i < 8; i++)
	{
		struct SlopV3 p;
		if (Slop_DriverAt(i, &p))
		{
			const struct SlopV3 d = Slop_Sub(p, home.pos);
			const float across = Slop_Dot(d, home.right) * a->side, way = Slop_Dot(d, home.forward) - along;
			const b32 touches = (across > out - 20.0f) && (across < home.half + 260.0f) && (fabsf(way) < 185.0f) && (d.y > -60.0f) && (d.y < 240.0f) &&
			                    (out < home.half - 60.0f);
			if (Slop_Bump(a, i, touches, fast ? 2 : 1))
			{
				Slop_Sound(SLOP_SOUND_BONK, a->inst);
			}
		}
	}
}

// ------------------------------------------------------------------ beside the road

// In the middle of the platform, or off it: towards the road, and along it.
internal struct SlopV3 Slop_OnStand(const struct SlopActor *a, float nearer, float along, float up)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 c = Slop_StandAt(a->node), f = Slop_Flatten(home.forward);
	return Slop_Add(c, Slop_Add(Slop_Mul(home.right, -a->side * nearer), Slop_Add(Slop_Mul(f, along), Slop_V3(0.0f, up, 0.0f))));
}

// Half towards the karts that come, half towards the road.
internal void Slop_FaceRoad(struct SlopActor *a, float share)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const struct SlopV3 to = Slop_Add(Slop_Mul(home.right, -a->side * share), Slop_Mul(home.forward, -(1.0f - share)));
	a->yaw = atan2f(to.x, to.z);
}

// A new one drops in; and off it goes, to where it is needed next.
internal float Slop_DropIn(float at)
{
	const float f = Slop_Clamp(at / 380.0f, 0.0f, 1.0f), hop = Slop_Clamp((at - 380.0f) / 260.0f, 0.0f, 1.0f);
	return 1100.0f * (1.0f - f * f) + 46.0f * sinf(hop * 3.1415927f);
}

internal struct SlopV3 Slop_FlyOff(struct SlopActor *a, struct SlopV3 from, float at, float time)
{
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	const float f = Slop_Clamp(at / time, 0.0f, 1.0f);
	a->size = Slop_Clamp((1.0f - f) * 3.0f, 0.02f, 1.0f);
	return Slop_Add(from, Slop_Add(Slop_Mul(Slop_Flatten(home.forward), 1500.0f * f), Slop_V3(0.0f, 1500.0f * f - 700.0f * f * f, 0.0f)));
}

#define SLOP_CASTING_TIME 4600.0f

internal void Slop_PlayCasting(struct SlopActor *a)
{
	const float at = fmodf(s_slopStage.clock, SLOP_CASTING_TIME);
	a->size = 1.0f;
	if (a->role == SLOP_ROLE_LADLE)
	{
		// Leans over, lets it out, and shuts its mouth again.
		s32 frame = 5;
		if ((at > 700.0f) && (at < 3200.0f))
		{
			const float f = SLOP_MIN(at - 700.0f, 3200.0f - at) / 90.0f;
			frame = (f < 4.0f) ? (5 - (s32)f) : ((s32)(at / 110.0f) & 1);
		}
		a->pos = Slop_OnStand(a, -140.0f, 0.0f, 0.0f);
		Slop_FaceRoad(a, 0.62f);
		a->inst->animFrame = (u16)frame;
		Slop_SetStage(a, 0.0f, ((at > 100.0f) && (at < 700.0f)) ? 0.05f * sinf(at * 0.05f) : 0.0f);
		return;
	}
	const struct SlopActor *ladle = a + 1;
	struct SlopV3 pos = Slop_Add(Slop_OnStand(a, -140.0f, 0.0f, 0.0f), Slop_V3(sinf(ladle->yaw) * 188.0f, 0.0f, cosf(ladle->yaw) * 188.0f));
	Slop_FaceRoad(a, 0.62f);
	if (at < 640.0f)
	{
		pos.y += Slop_DropIn(at);
	}
	else if (at > 3900.0f)
	{
		pos = Slop_FlyOff(a, pos, at - 3900.0f, 700.0f);
	}
	a->pos = pos;
	Slop_SetStage(a, 0.0f, 0.0f);
}

#define SLOP_STEMMING_TIME 4300.0f

internal void Slop_PlayStemming(struct SlopActor *a)
{
	const float at = fmodf(s_slopStage.clock + 900.0f, SLOP_STEMMING_TIME);
	a->size = 1.0f;
	Slop_FaceRoad(a, 0.60f);
	if (a->role == SLOP_ROLE_FITTER)
	{
		const s32 top = SLOP_ARM_LIFTS - 1;
		s32 lift = top;
		b32 full = true;
		if ((at > 1200.0f) && (at < 1700.0f))
		{
			lift = top - (s32)((at - 1200.0f) / 500.0f * (float)SLOP_ARM_LIFTS);
		}
		else if ((at >= 1700.0f) && (at < 2900.0f))
		{
			full = false;
			lift = SLOP_MIN((s32)(SLOP_MAX(at - 1850.0f, 0.0f) / 110.0f), top);
		}
		a->pos = Slop_OnStand(a, -40.0f, 0.0f, 0.0f);
		a->inst->animFrame = (u16)(SLOP_MAX(lift, 0) + (full ? 0 : SLOP_ARM_LIFTS));
		Slop_SetStage(a, 0.0f, 0.0f);
		return;
	}
	struct SlopV3 pos = Slop_Add(Slop_OnStand(a, -40.0f, 0.0f, 0.0f), Slop_V3(sinf(a->yaw) * SLOP_ARM_REACH, 0.0f, cosf(a->yaw) * SLOP_ARM_REACH));
	Slop_Wear(a, (at < 1700.0f) ? SLOP_ROLE_RIBBED : SLOP_ROLE_STEMMED);
	const b32 fits = (at >= 1700.0f) && (at < 3500.0f);
	if (fits && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SNAP, a->inst);
	}
	a->state = fits ? 1 : 0;
	if (at < 640.0f)
	{
		pos.y += Slop_DropIn(at);
	}
	else if (at > 3500.0f)
	{
		pos = Slop_FlyOff(a, pos, at - 3500.0f, 800.0f);
	}
	a->pos = pos;
	Slop_SetStage(a, 0.0f, 0.0f);
}

#define SLOP_GILDING_TIME 4800.0f

internal void Slop_PlayGilding(struct SlopActor *a)
{
	const float at = fmodf(s_slopStage.clock + 400.0f, SLOP_GILDING_TIME);
	const float high = 1250.0f, over = SLOP_BATH_HIGH + 60.0f, under = -(SLOP_CUP_HIGH - SLOP_BATH_HIGH + 60.0f);
	float lift;
	if (at < 900.0f)
	{
		lift = Slop_Lerp(high, over, Slop_Ease(at / 900.0f));
	}
	else if (at < 1500.0f)
	{
		lift = over + 14.0f * sinf((at - 900.0f) * 0.02f);
	}
	else if (at < 2000.0f)
	{
		lift = Slop_Lerp(over, under, Slop_Ease((at - 1500.0f) / 500.0f));
	}
	else if (at < 2300.0f)
	{
		lift = under;
	}
	else if (at < 2800.0f)
	{
		lift = Slop_Lerp(under, over, Slop_Ease((at - 2300.0f) / 500.0f));
	}
	else if (at < 3900.0f)
	{
		// Drips, and lets itself be seen.
		lift = over + 14.0f * sinf((at - 2800.0f) * 0.014f);
	}
	else
	{
		lift = Slop_Lerp(over, high, Slop_Ease((at - 3900.0f) / 900.0f));
	}
	a->size = 1.0f;
	Slop_FaceRoad(a, 0.55f);
	if (a->role == SLOP_ROLE_HOIST)
	{
		a->pos = Slop_OnStand(a, 0.0f, 0.0f, lift + SLOP_CUP_HIGH);
		Slop_SetStage(a, 0.0f, 0.0f);
		return;
	}
	Slop_Wear(a, ((at > 2150.0f) && (at < SLOP_GILDING_TIME - 60.0f)) ? SLOP_ROLE_GILDED : SLOP_ROLE_ARMED);
	a->pos = Slop_OnStand(a, 0.0f, 0.0f, lift);
	const b32 in = (at > 1900.0f) && (at < 2500.0f);
	if (in && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SNAP, a->inst);
	}
	a->state = in ? 1 : 0;
	Slop_SetStage(a, 0.0f, 0.0f);
}

#define SLOP_TURNING_TIME 5600.0f

internal void Slop_PlayTurning(struct SlopActor *a)
{
	const float at = fmodf(s_slopStage.clock + 2100.0f, SLOP_TURNING_TIME), half = SLOP_CUP_HIGH * 0.5f;
	const float turn = 3.1415927f * Slop_Ease((at - 1000.0f) / 900.0f), back = 3.1415927f * Slop_Ease((at - 4900.0f) / 700.0f);
	const b32 full = at > 2900.0f;
	Slop_FaceRoad(a, 0.45f);
	if (a->role == SLOP_ROLE_TURNER)
	{
		a->pos = Slop_OnStand(a, 0.0f, 0.0f, SLOP_WHEEL_UP);
		Slop_SetStage(a, 0.0f, turn + back);
		return;
	}
	if (a->role == SLOP_ROLE_STREAM)
	{
		const b32 runs = (at > 2000.0f) && (at < 3050.0f);
		a->size = runs ? 1.0f : 0.02f;
		a->pos = Slop_OnStand(a, 0.0f, 0.0f, runs ? (SLOP_WHEEL_UP + half - 14.0f) : (SLOP_WHEEL_UP + half + SLOP_STREAM_HIGH));
		a->inst->animFrame = (u16)((s32)(at / 90.0f) % SLOP_STREAM_FRAMES);
		Slop_SetStage(a, 0.0f, 0.0f);
		return;
	}
	a->size = 1.0f;
	const struct SlopV3 middle = Slop_OnStand(a, 0.0f, 0.0f, SLOP_WHEEL_UP);
	if (full)
	{
		// It is awake.
		struct SlopV3 foot = Slop_Sub(middle, Slop_V3(0.0f, half, 0.0f));
		Slop_Wear(a, SLOP_ROLE_SLOP_CUP);
		a->inst->animFrame = (u16)((s32)(at / 95.0f) % SLOP_CUP_FRAMES);
		if (at > 4700.0f)
		{
			foot = Slop_FlyOff(a, foot, at - 4700.0f, 850.0f);
		}
		a->pos = foot;
		Slop_SetStage(a, 0.0f, 0.0f);
	}
	else
	{
		// Goes round with the wheel, about its middle.
		Slop_Wear(a, SLOP_ROLE_GILDED);
		a->inst->animFrame = 0;
		const float drop = (at < 640.0f) ? Slop_DropIn(at) : 0.0f;
		Slop_SetStage(a, 0.0f, turn);
		const struct SlopV3 up = {(float)a->inst->matrix.m[0][1] / 4096.0f, (float)a->inst->matrix.m[1][1] / 4096.0f, (float)a->inst->matrix.m[2][1] / 4096.0f};
		a->pos = Slop_Add(Slop_Sub(middle, Slop_Mul(up, half)), Slop_V3(0.0f, drop, 0.0f));
		Slop_SetStage(a, 0.0f, turn);
	}
	if (full && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_BONK, a->inst);
	}
	a->state = full ? 1 : 0;
}

internal void Slop_PlayFinished(struct SlopActor *a)
{
	const float at = s_slopStage.clock + a->phase * 1000.0f, hop = SLOP_MAX(sinf(at * 0.0075f), 0.0f);
	a->inst->animFrame = (u16)((s32)(at / 95.0f) % SLOP_CUP_FRAMES);
	a->pos = Slop_OnStand(a, 0.0f, 0.0f, 70.0f * hop);
	Slop_FaceRoad(a, 0.40f);
	Slop_SetStage(a, 0.0f, 0.0f);
}

internal void Slop_PlayWorker(struct SlopActor *a)
{
	const float at = s_slopStage.clock + a->phase * 1000.0f;
	a->inst->animFrame = (u16)((s32)(at / 105.0f) % SLOP_WORKER_FRAMES);
	Slop_SetStage(a, 0.0f, 0.0f);
}

// ------------------------------------------------------------------ head office

internal void Slop_PlayRail(struct SlopActor *a)
{
	const struct SlopLine *l = &s_slopRail;
	const float way = Slop_LineWay(l, a->phase), all = Slop_LineLength(l);
	const s32 role = SLOP_ROLE_WORKER + ((way > Slop_WayOf(l, SLOP_TAKER_NODE)) ? 1 : 0) + ((way > Slop_WayOf(l, SLOP_GIVER_NODE)) ? 1 : 0);
	float node;
	Slop_OnLine(l, way, &node);
	const struct SlopSpot home = SlopCup_SpotAt(node, 0.0f);
	a->pos = SlopCup_Drape(node, 0.0f, -(home.half - SLOP_RAIL_IN), 0.0f, SLOP_RAIL_HIGH);
	// Swinging a little, towards who comes.
	Slop_FaceKarts(a, node, 0.95f);
	Slop_Wear(a, role);
	a->size = Slop_Clamp(SLOP_MIN(way, all - way) / 120.0f, 0.02f, 1.0f);
	a->leaf = Slop_LeafUnder(0, (s32)SlopCup_NodeToRow(node), home.pos);
	a->inst->animFrame = (u16)((s32)((s_slopStage.clock + a->phase * 700.0f) / ((role == SLOP_ROLE_HEADLESS) ? 70.0f : 120.0f)) % SLOP_WORKER_FRAMES);
	Slop_SetStage(a, 0.0f, 0.07f * sinf(s_slopStage.clock * 0.004f + a->phase * 2.0f));
}

// The two that work on them: down, along with them, and up.
internal void Slop_PlayBarber(struct SlopActor *a)
{
	const struct SlopLine *l = &s_slopRail;
	const b32 takes = a->job == SLOP_JOB_TAKER;
	const float beat = Slop_LineBeat(l), at = Slop_SincePiece(l, a->node, beat * 0.4f), high = 330.0f;
	const struct SlopSpot home = SlopCup_SpotAt(a->node, 0.0f);
	float up = high, along = 0.0f;
	if (at > 160.0f)
	{
		up = high * Slop_Ease((at - 160.0f) / 600.0f);
		along = 160.0f * l->speed * (1.0f - Slop_Ease((at - 160.0f) / 500.0f));
	}
	else if (at > -100.0f)
	{
		up = 0.0f;
		along = at * l->speed;
	}
	else if (at > -600.0f)
	{
		up = high * (1.0f - Slop_Ease((at + 600.0f) / 500.0f));
		along = -100.0f * l->speed * Slop_Ease((at + 600.0f) / 500.0f);
	}
	const b32 done = (at > 0.0f) && (at < beat * 0.45f);
	// Its way out of sight and back with a new one is not worth watching.
	a->inst->animFrame = (done == takes) ? 0 : 1;
	a->pos = SlopCup_Drape(a->node, 0.0f, -(home.half - SLOP_RAIL_IN), along, SLOP_RAIL_HIGH + 190.0f + up);
	Slop_FaceKarts(a, a->node, 0.95f);
	Slop_SetStage(a, 0.0f, 0.0f);
	if (done && (a->state == 0))
	{
		Slop_Sound(SLOP_SOUND_SNAP, a->inst);
	}
	a->state = done ? 1 : 0;
}

// Puts a goose's head on a driver. From here on it is a TNT in all but its looks.
internal b32 Slop_PutHead(struct Driver *d)
{
	if (s_slopStage.quiet || (d->instTntRecv != NULL) || (s_slopStage.model[SLOP_ROLE_WORN_HEAD] == NULL))
	{
		return false;
	}
	// Shields and masks keep it off.
	if (RB_Hazard_HurtDriver(d, 0, 0, 2) == 0)
	{
		return false;
	}
	struct Instance *inst = INSTANCE_BirthWithThread(STATIC_CRATE_TNT, "slop head", SMALL, MINE, RB_TNT_ThTick_ThrowOnHead, sizeof(struct MineWeapon), 0);
	if (inst == NULL)
	{
		return false;
	}
	struct MineWeapon *mw = inst->thread->object;
	memset(mw, 0, sizeof(*mw));
	inst->model = s_slopStage.model[SLOP_ROLE_WORN_HEAD];
	inst->model->id = STATIC_CRATE_TNT; // blows up like one, too
	inst->matrix = d->instSelf->matrix;
	inst->thread->funcThDestroy = PROC_DestroyInstance;
	inst->thread->funcThCollide = (void *)RB_Hazard_ThCollide_Generic;
	inst->compressedNormalAndDriverIndex = 0;
	inst->flags |= PIXEL_LOD;
	mw->instParent = d->instSelf;
	mw->driverTarget = d;
	mw->parentSafetyFrames = 10;
	mw->velocity.y = 0x30;
	mw->stopFallAtY = 0x3fff;
	d->instTntRecv = inst;
	d->damageColorTimer = 0x1e;
	return true;
}

#define SLOP_CLAW_TIME 2300.0f
#define SLOP_CLAW_HIGH 420.0f

// The machine for those who are late: to the left, the middle, the right, the middle.
internal void Slop_PlayClaw(struct SlopActor *a)
{
	local_persist const float aim[4] = {-0.50f, 0.02f, 0.54f, 0.02f};
	const float clock = s_slopStage.clock + a->phase * SLOP_CLAW_TIME * 1.5f;
	const s32 beat = (s32)(clock / SLOP_CLAW_TIME) + ((a->phase > 0.5f) ? 1 : 0);
	const float at = fmodf(clock, SLOP_CLAW_TIME), side = Slop_Lerp(aim[(beat + 3) & 3], aim[beat & 3], Slop_Ease(at / 850.0f));
	const struct SlopV3 floor = Slop_OnRoad(a->node, side);
	struct SlopActor *shade = a - 1;
	const float low = 84.0f;
	float high = SLOP_CLAW_HIGH, shake = 0.0f;
	if (at > 1750.0f)
	{
		high = Slop_Lerp(low, SLOP_CLAW_HIGH, Slop_Ease((at - 1750.0f) / 500.0f));
	}
	else if (at > 1480.0f)
	{
		high = low;
	}
	else if (at > 1280.0f)
	{
		const float f = (at - 1280.0f) / 200.0f;
		high = Slop_Lerp(SLOP_CLAW_HIGH, low, f * f);
	}
	else if (at > 850.0f)
	{
		shake = 0.06f * sinf(s_slopStage.clock * 0.05f);
	}
	if (at < 200.0f)
	{
		a->state = 0; // with a new one
	}
	a->pos = Slop_Add(floor, Slop_V3(0.0f, high, 0.0f));
	Slop_FaceKarts(a, a->node, 0.0f);
	shade->pos = floor;
	shade->yaw = a->yaw;
	shade->size = 0.56f - 0.22f * Slop_Clamp(high / SLOP_CLAW_HIGH, 0.0f, 1.0f);
	if (shade->inst != NULL)
	{
		Slop_SetStage(shade, 0.0f, 0.0f);
	}
	const b32 lands = (at > 1400.0f) && (at < 1760.0f);
	if (lands && (a->clock <= 1400.0f))
	{
		Slop_Sound(SLOP_SOUND_SNAP, a->inst);
	}
	a->clock = at;
	for (s32 i = 0; (i < 8) && lands && (a->state == 0); i++)
	{
		if (Slop_KartTouches(i, floor, 58.0f, 60.0f, 100.0f) && Slop_PutHead(GAME_TRACKER->drivers[i]))
		{
			a->state = 1;
		}
	}
	a->inst->animFrame = (u16)a->state;
	Slop_SetStage(a, 0.0f, shake);
}

// ------------------------------------------------------------------ on their marks

internal void Slop_PlayCog(struct SlopActor *a)
{
	// Two that mesh, and one by itself.
	const struct SlopCogPlace *c = &s_slopCogs[(s32)a->phase];
	a->pos = Slop_CogAt(c);
	const struct SlopSpot home = SlopCup_SpotAt(c->node, 0.0f);
	a->yaw = atan2f(-c->side * home.right.x, -c->side * home.right.z);
	a->size = c->size;
	Slop_SetStage(a, 0.0f, c->turn + s_slopStage.clock * 0.00035f * c->way);
}

internal void Slop_FactoryDress(struct SlopActor *a)
{
	switch (a->role)
	{
	case SLOP_ROLE_PATCH:
		a->inst->depthBiasNormal = 0xfe;
		break;
	case SLOP_ROLE_PRESS:
	case SLOP_ROLE_HEAD_GIVER:
	case SLOP_ROLE_RAM:
		a->inst->depthBiasNormal = 0xfb;
		break;
	default:
		break;
	}
	if (a->job == SLOP_JOB_NONE)
	{
		if (a->role == SLOP_ROLE_WORKER)
		{
			a->pos = Slop_OnStand(a, 270.0f, 250.0f, 0.0f);
			Slop_FaceRoad(a, 0.45f);
		}
		else if (a->role == SLOP_ROLE_MISFIT)
		{
			a->pos = Slop_OnStand(a, 60.0f, 0.0f, 0.0f);
			Slop_FaceRoad(a, 0.40f);
			a->size = 1.25f;
		}
	}
}

internal void Slop_FactoryPlay(struct SlopActor *a, float ms)
{
	(void)ms;
	switch (a->job)
	{
	case SLOP_JOB_LINE:
	case SLOP_JOB_LINE_BACK:
		Slop_PlayLine(a);
		break;
	case SLOP_JOB_PRESS:
		Slop_PlayPress(a);
		break;
	case SLOP_JOB_RAM:
		Slop_PlayRam(a);
		break;
	case SLOP_JOB_CASTING:
		Slop_PlayCasting(a);
		break;
	case SLOP_JOB_STEMMING:
		Slop_PlayStemming(a);
		break;
	case SLOP_JOB_GILDING:
		Slop_PlayGilding(a);
		break;
	case SLOP_JOB_TURNING:
		Slop_PlayTurning(a);
		break;
	case SLOP_JOB_FINISHED:
		Slop_PlayFinished(a);
		break;
	case SLOP_JOB_RAIL:
		Slop_PlayRail(a);
		break;
	case SLOP_JOB_TAKER:
	case SLOP_JOB_GIVER:
		Slop_PlayBarber(a);
		break;
	case SLOP_JOB_CLAW:
		Slop_PlayClaw(a);
		break;
	case SLOP_JOB_COG:
		Slop_PlayCog(a);
		break;
	default:
		if ((a->role == SLOP_ROLE_WORKER) || (a->role == SLOP_ROLE_MISFIT))
		{
			Slop_PlayWorker(a);
		}
		break;
	}
}

// The belt takes along what stands on it, and whoever drives through what was
// spilled goes round.
internal void Slop_FactoryTick(float ms)
{
	local_persist u32 inStain[len(s_slopStains)];
	const struct SlopRibbon *r = &SlopCup_Track()->ribbon[0];
	const float with[2] = {Slop_AlongOf(SLOP_LINE_FROM), Slop_AlongOf(SLOP_LINE_TO)}, back[2] = {Slop_AlongOf(SLOP_BACK_FROM), Slop_AlongOf(SLOP_BACK_TO)};
	if (s_slopStage.clock <= ms)
	{
		memset(inStain, 0, sizeof(inStain));
	}
	for (s32 i = 0; (i < 8) && !s_slopStage.quiet; i++)
	{
		struct SlopV3 p;
		struct Driver *d = GAME_TRACKER->drivers[i];
		if (!Slop_DriverAt(i, &p))
		{
			continue;
		}
		const b32 rolls = (d->actionsFlagSet & ACTION_TOUCH_GROUND) != 0;
		for (s32 k = 0; k < (s32)len(s_slopStains); k++)
		{
			const struct SlopSpot at = SlopCup_SpotAt(s_slopStains[k].node, s_slopStains[k].side);
			const struct SlopV3 off = Slop_Sub(p, at.pos);
			const float wide = s_slopStains[k].size * 0.80f + 18.0f;
			// Whoever hops over it stays clean.
			const b32 in = rolls && (off.x * off.x + off.z * off.z < wide * wide) && (fabsf(off.y) < 40.0f);
			if (Slop_Slip(&inStain[k], i, in, 1))
			{
				Slop_Sound(SLOP_SOUND_BONK, d->instSelf);
			}
		}
		if (!rolls || ((d->actionsFlagSet & ACTION_BOT) != 0) || (d->kartState == KS_MASK_GRABBED))
		{
			continue;
		}
		// Which row of the road is it on?
		for (s32 k = 0; k < 2; k++)
		{
			const float *part = (k == 0) ? with : back;
			const s32 first = (s32)SlopCup_NodeToRow((k == 0) ? SLOP_LINE_FROM : SLOP_BACK_FROM),
			          last = (s32)SlopCup_NodeToRow((k == 0) ? SLOP_LINE_TO : SLOP_BACK_TO);
			float nearest = 1e12f;
			s32 row = first;
			for (s32 q = first; q <= last; q++)
			{
				const struct SlopV3 off = Slop_Sub(p, r->row[q].center);
				const float far = Slop_Dot(off, off);
				if (far < nearest)
				{
					nearest = far;
					row = q;
				}
			}
			const struct SlopRow *on = &r->row[row];
			const struct SlopV3 off = Slop_Sub(p, on->center);
			const float along = on->along + Slop_Dot(off, on->forward);
			if ((fabsf(off.y) < 160.0f) && (fabsf(Slop_Dot(off, on->right)) < on->half * 0.5f) && (along > part[0]) && (along < part[1]))
			{
				const float push = SLOP_LINE_SPEED * ms * ((k == 0) ? 256.0f : -256.0f);
				d->posCurr.x += (s32)(on->forward.x * push);
				d->posCurr.y += (s32)(on->forward.y * push);
				d->posCurr.z += (s32)(on->forward.z * push);
			}
		}
	}
}

internal float Slop_FactoryStature(const struct SlopActor *a)
{
	return (a->role == SLOP_ROLE_PRESS) ? 260.0f : (((a->job == SLOP_JOB_LINE) || (a->job == SLOP_JOB_LINE_BACK)) ? 200.0f : 0.0f);
}

#endif
