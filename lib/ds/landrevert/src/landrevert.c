#include "lib/ds/landrevert/landrevert.h"

#include <stdbool.h>
#include <stdint.h>

static bool is_today(uint32_t now_s, uint32_t time_s) {
    return time_s > now_s || now_s - time_s < LANDREVERT_DAY_S;
}

static bool has_room(const landrevert_facts *facts) {
    uint32_t today = 0;
    if (facts->taken_back > LANDREVERT_A_DAY) return false;
    for (uint32_t index = 0; index < facts->taken_back; index++) {
        if (is_today(facts->now_s, facts->taken_back_s[index])) today++;
    }
    return today < LANDREVERT_A_DAY;
}

static bool is_red_with(const landrevert_counts *counts) {
    return counts->reds >= LANDREVERT_RUNS && counts->greens == 0;
}

static bool is_green_without(const landrevert_counts *counts) {
    return counts->greens >= LANDREVERT_RUNS && counts->reds == 0;
}

static uint32_t unless(bool holds, uint32_t reason) {
    return holds ? 0 : reason;
}

landrevert_answer landrevert_may(const landrevert_facts *facts) {
    uint32_t reasons = unless(is_red_with(&facts->with_it), LANDREVERT_NOT_RED_WITH_IT);
    reasons |= unless(is_green_without(&facts->without_it), LANDREVERT_NOT_GREEN_WITHOUT_IT);
    reasons |= unless(facts->always_steady, LANDREVERT_UNSTEADY);
    reasons |= unless(facts->fits, LANDREVERT_DOES_NOT_FIT);
    reasons |= unless(facts->nothing_built_on_it, LANDREVERT_BUILT_ON);
    reasons |= unless(facts->keeps_layouts, LANDREVERT_CHANGES_LAYOUT);
    reasons |= unless(facts->is_no_taking_back, LANDREVERT_TAKES_BACK);
    reasons |= unless(has_room(facts), LANDREVERT_TWO_A_DAY);
    reasons |= unless(facts->never_came_back, LANDREVERT_CAME_BACK);
    reasons |= unless(facts->leaves_protected_files, LANDREVERT_PROTECTED_FILE);
    return (landrevert_answer){.who = reasons == 0 ? LANDREVERT_MACHINE : LANDREVERT_READER, .reasons = reasons};
}
