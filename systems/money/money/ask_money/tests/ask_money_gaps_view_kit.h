#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_GAPS_VIEW_KIT_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_GAPS_VIEW_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"

typedef struct gaps_view_scene {
    const costs_book *book;
    const money_venue_venue *venue;
    const costs_month *month;
    const costs_gaps *gaps;
    int32_t first;
} gaps_view_scene;

typedef struct gaps_view_answer {
    char key[COSTS_GAP_KEY_BYTES];
    char body[1024];
    bool has_question;
    bool suggested;
} gaps_view_answer;

__attribute__((warn_unused_result)) bool gaps_view_build_answer(const gaps_view_scene *scene, bool use_usual,
                                                                gaps_view_answer *out);

#endif
