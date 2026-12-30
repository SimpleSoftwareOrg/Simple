#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moveover/moveover.h"
#include "lib/ds/moveover/tests/moveover_kit.h"

static const moveover_kit_figures g_three = {3, 0, 0};
static const moveover_part g_no_parts[] = {MOVEOVER_NO_PART, (moveover_part)(MOVEOVER_CODE + 1)};

static void told(ctest_t *test, moveover *book, uint32_t day, moveover_rc wanted) {
    moveover_kit_refused(test, book, moveover_kit_told(MOVEOVER_RUNS, day, g_three), wanted);
}

static void t_a_date_is_told_once(ctest_t *test) {
    moveover book = {0};
    moveover_fact other = moveover_kit_told(MOVEOVER_RUNS, 101, (moveover_kit_figures){9, 1, 0});
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 101, g_three), MOVEOVER_APPLIED);
    told(test, &book, 101, MOVEOVER_DAY_TWICE);
    moveover_kit_refused(test, &book, other, MOVEOVER_DAY_TWICE);
    told(test, &book, 100, MOVEOVER_DAY_PAST);
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_TICKETS, 100, g_three), MOVEOVER_APPLIED);
}

static void t_days_have_borders(ctest_t *test) {
    moveover book = {0};
    told(test, &book, 0, MOVEOVER_NO_SUCH_DAY);
    told(test, &book, 65536, MOVEOVER_NO_SUCH_DAY);
    told(test, &book, UINT32_MAX, MOVEOVER_NO_SUCH_DAY);
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 1, g_three), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 65535, g_three), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_look(&book, MOVEOVER_RUNS, 65536).quiet_days, 1);
}

static void t_counts_must_fit_together(ctest_t *test) {
    moveover book = {0};
    moveover_fact more_differed = moveover_kit_told(MOVEOVER_RUNS, 101, (moveover_kit_figures){3, 4, 0});
    moveover_fact more_explained = moveover_kit_told(MOVEOVER_RUNS, 101, (moveover_kit_figures){3, 2, 3});
    moveover_kit_refused(test, &book, more_differed, MOVEOVER_NO_SUCH_COUNT);
    moveover_kit_refused(test, &book, more_explained, MOVEOVER_NO_SUCH_COUNT);
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 101, (moveover_kit_figures){3, 3, 3}), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_look(&book, MOVEOVER_RUNS, 101).quiet_days, 1);
}

static void t_the_largest_counts_are_added(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 102, UINT32_MAX});
    CHECK_EQ_U64(test, moveover_look(&book, MOVEOVER_RUNS, 102).compared, 8589934590);
}

static void t_unknown_facts_and_parts_are_refused(ctest_t *test) {
    static const moveover_kind kinds[] = {MOVEOVER_NO_FACT, (moveover_kind)(MOVEOVER_WENT_BACK + 1), (moveover_kind)200};
    moveover book = {0};
    for (uint32_t index = 0; index < 3; index++) {
        moveover_kit_refused(test, &book, (moveover_fact){.kind = kinds[index], .part = MOVEOVER_RUNS}, MOVEOVER_UNKNOWN_FACT);
        moveover_kit_refused(test, &book, (moveover_fact){.kind = kinds[index]}, MOVEOVER_UNKNOWN_FACT);
    }
    for (moveover_kind kind = MOVEOVER_DAY; kind <= MOVEOVER_WENT_BACK; kind++) {
        moveover_kit_refused(test, &book, (moveover_fact){.kind = kind, .part = g_no_parts[0]}, MOVEOVER_UNKNOWN_PART);
        moveover_kit_refused(test, &book, (moveover_fact){.kind = kind, .part = g_no_parts[1]}, MOVEOVER_UNKNOWN_PART);
    }
}

static void t_nobody_writes_what_is_no_part(ctest_t *test) {
    moveover book = {0};
    for (uint32_t index = 0; index < 2; index++) {
        moveover_part part = g_no_parts[index];
        CHECK_EQ_U64(test, moveover_look(&book, part, 101).part, MOVEOVER_NO_PART);
        moveover_kit_writes(test, &book, part, (moveover_pen){MOVEOVER_NOBODY, 0});
        CHECK(test, !moveover_may_write(&book, part, &(moveover_pen){MOVEOVER_NOBODY, 0}));
        CHECK(test, !moveover_may_write(&book, part, &(moveover_pen){MOVEOVER_OLD_WAY, 0}));
    }
}

CTEST_SUITE("moveover_refusal",
            {"a_date_is_told_once", t_a_date_is_told_once},
            {"days_have_borders", t_days_have_borders},
            {"counts_must_fit_together", t_counts_must_fit_together},
            {"the_largest_counts_are_added", t_the_largest_counts_are_added},
            {"unknown_facts_and_parts_are_refused", t_unknown_facts_and_parts_are_refused},
            {"nobody_writes_what_is_no_part", t_nobody_writes_what_is_no_part})
