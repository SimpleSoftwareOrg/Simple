#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_STAND_NAMES_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_STAND_NAMES_H

#include <stdint.h>

#include "systems/posting/editorial/post_step/post_step.h"

typedef struct stand_names {
    uint32_t row;
    const char *stories;
} stand_names;

static const stand_names STAND_NAMES[] = {
    {POST_STEP_ROW_CALL_OUT,
     "ncdO ncVO nTdO leacO hleacO cweDaH 3yMR 3yMm 3yMH 3yMw 3yMk 3yMz"},
    {POST_STEP_ROW_LEAVES,
     "lweaRT lweaw"},
    {POST_STEP_ROW_ASK_AGAIN,
     "lwfeaHPO lwfeaRO lwfeamO lwfeaHPT"},
    {POST_STEP_ROW_OLD_IN_THE_WAY,
     "leacwDwea leacwVwea leacwdwea nlVwead"},
    {POST_STEP_ROW_NOT_WANTED,
     "lDwek lDk lDz lVk lVz cweDalak ldwUeakx lVweaVkx lwDeaRT lwdeaRT lwDeaT lwfeaR lwfeaRer 3lwfeaR lwferHP lwfeaHP "
     "lwfeaHPHP lwfeaHPS lwfeHP lwfeaHPe lwfeaHPD lwfeaHPV lwfeaHPd lweamx lweamxR lwDeaHPT ldwUe"},
    {POST_STEP_ROW_ANSWER_LOST,
     "nleacx nleacSe leaxR leaxIR"},
    {POST_STEP_ROW_ENDED,
     "leaVO leadO leVarEOV leVarOVE lVmarO"},
    {POST_STEP_ROW_TEXT_WAITS,
     "leaD leVaV leIaA"},
    {POST_STEP_ROW_CHANGE_REFUSED,
     "leafd nleafd leacfd leafdR leafdm"},
    {POST_STEP_ROW_BEGUN,
     "leaVT"},
    {POST_STEP_ROW_PLACE_MOVED,
     "nleV leV nled led lVR lVm nleVa leVa nleda leda nOdlea nTdOlea ncdlea ncdla nOdla nTdla ncVla nleaV leaV nleadO nleaVO "
     "nleaVT"},
    {POST_STEP_ROW_EVENT_HIDDEN,
     "lmH"},
    {POST_STEP_ROW_CANNOT_CHANGE,
     "lCReH leIa lealeCa"},
    {POST_STEP_ROW_NEW_VERSION,
     "leaVTV leafR leayu nleayu"},
    {POST_STEP_ROW_APPROVE_CHANGE,
     "cweDal"},
    {POST_STEP_ROW_STAYS,
     "leCaH"},
    {POST_STEP_ROW_NO_PLACE,
     "nTdOfa d Zd hd Wd WBd WNd QdO 2QdO 2QtdO"},
    {POST_STEP_ROW_PLAN,
     "lweal"},
    {POST_STEP_ROW_NOTHING,
     "ncVl lweawl leVar leCar"},
    {POST_STEP_ROW_PLACE_MOVED_STAYS,
     "leVaR leaVR lVRr lVmr lVRar lVmar leVarH"}};

enum { STAND_ROWS = sizeof STAND_NAMES / sizeof STAND_NAMES[0] };

#endif
