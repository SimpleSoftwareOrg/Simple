#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, CHECK_TWO = GOODLINE_KIT_OTHER, NO_KIND = 200, GOOD = 4, RED = 9, NEWEST = 11 };

static goodline g_line;
static goodline g_before;

static void remember(void) {
    memcpy(&g_before, &g_line, sizeof g_before);
}

static void begin(void) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, GOOD);
    (void)goodline_kit_green(&g_line, GOOD);
    goodline_kit_land_to(&g_line, NEWEST);
    (void)goodline_kit_red(&g_line, RED, CHECK_ONE);
    remember();
}

static void refused(ctest_t *test, goodline_rc answer, goodline_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void t_landings_come_one_by_one(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    remember();
    refused(test, goodline_kit_land(&g_line, 0, 1), GOODLINE_NOT_THE_NEXT);
    begin();
    refused(test, goodline_kit_land(&g_line, NEWEST, 1), GOODLINE_NOT_THE_NEXT);
    refused(test, goodline_kit_land(&g_line, NEWEST + 2, 1), GOODLINE_NOT_THE_NEXT);
    refused(test, goodline_kit_land(&g_line, 0, 1), GOODLINE_NOT_THE_NEXT);
    CHECK_EQ_U64(test, goodline_kit_land(&g_line, NEWEST + 1, 1), GOODLINE_APPLIED);
}

static void t_a_landing_keeps_what_was_told(ctest_t *test) {
    goodline_fact fact = {.kind = GOODLINE_LANDED, .landing = 1, .time_s = 77, .tree = {[31] = 5}, .repair = true};
    memset(&g_line, 0, sizeof g_line);
    CHECK_EQ_U64(test, goodline_apply(&g_line, &fact), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_find(&g_line, 1)->repair, 1);
    CHECK_EQ_U64(test, goodline_find(&g_line, 1)->time_s, 77);
    CHECK_EQ_U64(test, goodline_find(&g_line, 1)->tree[31], 5);
    (void)goodline_kit_land(&g_line, 2, 78);
    CHECK_EQ_U64(test, goodline_find(&g_line, 2)->repair, 0);
}

static void t_one_build_at_a_time(ctest_t *test) {
    begin();
    refused(test, goodline_kit_start(&g_line, RED), GOODLINE_BUILT_ALREADY);
    refused(test, goodline_kit_start(&g_line, NEWEST + 1), GOODLINE_NO_SUCH_LANDING);
    refused(test, goodline_kit_start(&g_line, 0), GOODLINE_NO_SUCH_LANDING);
    refused(test, goodline_kit_end(&g_line, NEWEST, 0, 0), GOODLINE_NOT_BUILDING);
    refused(test, goodline_kit_end(&g_line, 0, 0, 0), GOODLINE_NOT_BUILDING);
    refused(test, goodline_kit_lost(&g_line, 0), GOODLINE_NOT_BUILDING);
    CHECK_EQ_U64(test, goodline_kit_start(&g_line, NEWEST), GOODLINE_APPLIED);
    remember();
    refused(test, goodline_kit_start(&g_line, NEWEST - 1), GOODLINE_BUILD_RUNS);
    refused(test, goodline_kit_end(&g_line, NEWEST - 1, 0, 0), GOODLINE_NOT_BUILDING);
    refused(test, goodline_kit_lost(&g_line, NEWEST - 1), GOODLINE_NOT_BUILDING);
}

static void t_an_answer_for_a_forgotten_landing_is_lost(ctest_t *test) {
    begin();
    (void)goodline_kit_start(&g_line, NEWEST);
    goodline_kit_land_to(&g_line, NEWEST + GOODLINE_LANDINGS);
    remember();
    refused(test, goodline_kit_end(&g_line, NEWEST, 0, 0), GOODLINE_NO_SUCH_LANDING);
    CHECK_EQ_U64(test, goodline_kit_lost(&g_line, NEWEST), GOODLINE_APPLIED);
}

static void t_a_mark_needs_a_question_and_its_span(ctest_t *test) {
    begin();
    refused(test, goodline_kit_mark(&g_line, CHECK_TWO, RED), GOODLINE_NOT_ASKED);
    refused(test, goodline_kit_mark(&g_line, CHECK_ONE, GOOD - 1), GOODLINE_OUTSIDE_SPAN);
    refused(test, goodline_kit_mark(&g_line, CHECK_ONE, RED + 1), GOODLINE_OUTSIDE_SPAN);
    refused(test, goodline_kit_since(&g_line, CHECK_ONE, RED, GOOD), GOODLINE_OUTSIDE_SPAN);
    refused(test, goodline_kit_since(&g_line, CHECK_ONE, RED, RED + 1), GOODLINE_OUTSIDE_SPAN);
    refused(test, goodline_kit_gone(&g_line, CHECK_ONE, NEWEST), GOODLINE_NOT_MARKED);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, RED), GOODLINE_APPLIED);
    remember();
    refused(test, goodline_kit_mark(&g_line, CHECK_ONE, RED), GOODLINE_NOT_ASKED);
    refused(test, goodline_kit_since(&g_line, CHECK_ONE, RED, RED), GOODLINE_NOT_ASKED);
}

static void t_a_mark_goes_only_with_a_newer_green(ctest_t *test) {
    begin();
    (void)goodline_kit_mark(&g_line, CHECK_ONE, RED);
    remember();
    refused(test, goodline_kit_gone(&g_line, CHECK_TWO, NEWEST), GOODLINE_NOT_MARKED);
    refused(test, goodline_kit_gone(&g_line, CHECK_ONE, NEWEST + 1), GOODLINE_NO_SUCH_LANDING);
    refused(test, goodline_kit_gone(&g_line, CHECK_ONE, RED), GOODLINE_OLD_GREEN);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, RED + 1), GOODLINE_APPLIED);
    remember();
    refused(test, goodline_kit_gone(&g_line, CHECK_ONE, RED + 1), GOODLINE_NOT_MARKED);
}

static void t_a_red_is_cleared_only_with_a_green_of_its_own(ctest_t *test) {
    goodline_fact fact = {.kind = GOODLINE_RED_CLEARED, .check = CHECK_ONE, .landing = RED};
    begin();
    refused(test, goodline_apply(&g_line, &fact), GOODLINE_NOT_GREEN_ALONE);
    refused(test, goodline_kit_clear(&g_line, CHECK_TWO, RED), GOODLINE_NOT_RED);
    refused(test, goodline_kit_clear(&g_line, CHECK_ONE, NEWEST), GOODLINE_NOT_RED);
    refused(test, goodline_kit_clear(&g_line, CHECK_ONE, RED + GOODLINE_LANDINGS), GOODLINE_NOT_RED);
}

static void t_a_marked_red_is_not_cleared(ctest_t *test) {
    begin();
    (void)goodline_kit_mark(&g_line, CHECK_ONE, RED - 1);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, RED - 1, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, RED - 2, CHECK_ONE), GOODLINE_APPLIED);
    remember();
    refused(test, goodline_kit_clear(&g_line, CHECK_ONE, RED), GOODLINE_MARKED_ALREADY);
    refused(test, goodline_kit_clear(&g_line, CHECK_ONE, RED - 1), GOODLINE_MARKED_ALREADY);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, RED - 2), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, RED - 2);
    begin();
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 0);
    remember();
    refused(test, goodline_kit_clear(&g_line, CHECK_ONE, RED), GOODLINE_MARKED_ALREADY);
}

static void t_only_an_answer_can_be_withdrawn(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    remember();
    refused(test, goodline_kit_withdraw(&g_line, 0), GOODLINE_NO_SUCH_LANDING);
    begin();
    refused(test, goodline_kit_withdraw(&g_line, 0), GOODLINE_NO_SUCH_LANDING);
    refused(test, goodline_kit_withdraw(&g_line, NEWEST + 1), GOODLINE_NO_SUCH_LANDING);
    refused(test, goodline_kit_withdraw(&g_line, NEWEST), GOODLINE_NO_ANSWER);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, GOOD), GOODLINE_APPLIED);
    remember();
    refused(test, goodline_kit_withdraw(&g_line, GOOD), GOODLINE_NO_ANSWER);
}

static void t_a_fact_without_a_kind(ctest_t *test) {
    begin();
    refused(test, goodline_apply(&g_line, &(goodline_fact){.kind = GOODLINE_NO_FACT}), GOODLINE_UNKNOWN_FACT);
    refused(test, goodline_apply(&g_line, &(goodline_fact){.kind = (goodline_kind)(GOODLINE_GOOD_MOVED + 1)}), GOODLINE_UNKNOWN_FACT);
    refused(test, goodline_apply(&g_line, &(goodline_fact){.kind = (goodline_kind)NO_KIND}), GOODLINE_UNKNOWN_FACT);
}

CTEST_SUITE("goodline_refusal",
            {"landings_come_one_by_one", t_landings_come_one_by_one},
            {"a_landing_keeps_what_was_told", t_a_landing_keeps_what_was_told},
            {"one_build_at_a_time", t_one_build_at_a_time},
            {"an_answer_for_a_forgotten_landing_is_lost", t_an_answer_for_a_forgotten_landing_is_lost},
            {"a_mark_needs_a_question_and_its_span", t_a_mark_needs_a_question_and_its_span},
            {"a_mark_goes_only_with_a_newer_green", t_a_mark_goes_only_with_a_newer_green},
            {"a_red_is_cleared_only_with_a_green_of_its_own", t_a_red_is_cleared_only_with_a_green_of_its_own},
            {"a_marked_red_is_not_cleared", t_a_marked_red_is_not_cleared},
            {"only_an_answer_can_be_withdrawn", t_only_an_answer_can_be_withdrawn},
            {"a_fact_without_a_kind", t_a_fact_without_a_kind})
