#include <common.h>

#include "SlopCup.h"

// The Slop Cup's tracks. Their level IDs count up from SLOP_LEVEL_ID in this order.

#if defined(CTR_NATIVE)

global_variable const struct SlopCourse s_slopCourses[SLOP_COURSES] = {
    {
        .name = "DEREK'S GULLET",
        .banner = "DEREK",
        .place = s_slopDerekLap,
        .places = len(s_slopDerekLap),
        .height = s_slopDerekHeights,
        .heights = len(s_slopDerekHeights),
        .pit = s_slopDerekPits,
        .pits = len(s_slopDerekPits),
        .look = s_slopDerekLooks,
        .looks = len(s_slopDerekLooks),
        .branch = s_slopDerekBranches,
        .branches = len(s_slopDerekBranches),
        .poolFrom = SLOP_POOL_FROM,
        .poolTo = SLOP_POOL_TO,
        .shutter = true,
        .beltAt = Slop_DerekBelt,
        .belt = SLOP_ANIM_BELT,
        .laneSide = Slop_DerekLane,
        .scenery = Slop_DerekScenery,
        .light = &s_slopDerekLight,
        .firstTexture = SLOP_TEX_SHARED,
        .lastTexture = SLOP_TEX_DEREK_END - 1,
        .item = s_slopDerekItems,
        .items = len(s_slopDerekItems),
        .cast = s_slopDerekCast,
        .actors = len(s_slopDerekCast),
        .sitter = s_slopDerekSitters,
        .sitters = len(s_slopDerekSitters),
        .dress = Slop_DerekDress,
        .play = Slop_DerekPlay,
        .tick = Slop_DerekTick,
        .stature = Slop_DerekStature,
        .pictureColors = s_slopPreviewColors,
        .pictureRows = s_slopPreviewRows,
        .markFrom = 16.6f,
        .markTo = 24.05f,
        .mark = {1.00f, 0.44f, 0.40f},
        .show = s_slopDerekShow,
        .shows = len(s_slopDerekShow),
    },
    {
        .name = "SLOP FACTORY",
        .banner = "SLOP",
        .place = s_slopFactoryLap,
        .places = len(s_slopFactoryLap),
        .height = s_slopFactoryHeights,
        .heights = len(s_slopFactoryHeights),
        .pit = s_slopFactoryPits,
        .pits = len(s_slopFactoryPits),
        .look = s_slopFactoryLooks,
        .looks = len(s_slopFactoryLooks),
        .branch = s_slopFactoryBranches,
        .branches = len(s_slopFactoryBranches),
        .beltAt = Slop_FactoryBelt,
        .belt = SLOP_ANIM_LINE,
        .laneSide = Slop_FactoryLane,
        .scenery = Slop_FactoryScenery,
        .light = &s_slopFactoryLight,
        .firstTexture = SLOP_TEX_DEREK_END,
        .lastTexture = SLOP_TEX_FACTORY_END - 1,
        .item = s_slopFactoryItems,
        .items = len(s_slopFactoryItems),
        .cast = s_slopFactoryCast,
        .actors = len(s_slopFactoryCast),
        .sitter = s_slopFactorySitters,
        .sitters = len(s_slopFactorySitters),
        .dress = Slop_FactoryDress,
        .play = Slop_FactoryPlay,
        .tick = Slop_FactoryTick,
        .stature = Slop_FactoryStature,
        .pictureColors = s_slopFactoryColors,
        .pictureRows = s_slopFactoryRows,
        .markFrom = SLOP_BACK_FROM,
        .markTo = SLOP_BACK_TO,
        .mark = {1.00f, 0.62f, 0.20f},
        .show = s_slopFactoryShow,
        .shows = len(s_slopFactoryShow),
    },
};

internal const struct SlopCourse *Slop_CourseNumber(s32 number)
{
	return &s_slopCourses[number];
}

#endif
