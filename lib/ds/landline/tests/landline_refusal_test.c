#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { STACK = 3, LANDINGS = 2, NOBODY = 99, NO_KIND = 200 };

static landline g_line;
static landline g_before;

static void refused(ctest_t *test, landline_rc answer, landline_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void remember(void) {
    memcpy(&g_before, &g_line, sizeof g_before);
}

static void t_a_fact_without_a_kind(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    remember();
    refused(test, landline_apply(&g_line, &(landline_fact){.kind = LANDLINE_NO_FACT}), LANDLINE_UNKNOWN_FACT);
    refused(test, landline_apply(&g_line, &(landline_fact){.kind = (landline_kind)NO_KIND}), LANDLINE_UNKNOWN_FACT);
}

static void t_a_seat_is_never_used_again(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    (void)kit_leave(&g_line, STACK);
    remember();
    refused(test, landline_kit_join(&g_line, STACK), LANDLINE_SEAT_USED);
    refused(test, landline_kit_join(&g_line, 1), LANDLINE_SEAT_USED);
    refused(test, landline_kit_join(&g_line, 0), LANDLINE_SEAT_USED);
    CHECK_EQ_U64(test, landline_kit_join(&g_line, STACK + 1), LANDLINE_APPLIED);
}

static void t_a_change_waits_once(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    remember();
    refused(test, kit_join_version(&g_line, STACK + 1, KIT_CHANGE + STACK), LANDLINE_CHANGE_WAITS);
    (void)kit_leave(&g_line, STACK);
    CHECK_EQ_U64(test, kit_join_version(&g_line, STACK + 1, KIT_CHANGE + STACK), LANDLINE_APPLIED);
}

static void t_a_full_line_refuses_joined(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, LANDLINE_CHANGES - 1));
    CHECK_EQ_U64(test, landline_kit_join(&g_line, LANDLINE_CHANGES), LANDLINE_APPLIED);
    remember();
    refused(test, landline_kit_join(&g_line, LANDLINE_CHANGES + 1), LANDLINE_FULL);
    refused(test, kit_join_repair(&g_line, LANDLINE_CHANGES + 1), LANDLINE_FULL);
    (void)kit_leave(&g_line, 1);
    CHECK_EQ_U64(test, kit_join_repair(&g_line, LANDLINE_CHANGES + 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.count, LANDLINE_CHANGES);
}

static void t_an_unknown_seat_cannot_leave(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    remember();
    refused(test, kit_leave(&g_line, STACK + 1), LANDLINE_NO_SUCH_SEAT);
    refused(test, kit_leave(&g_line, 0), LANDLINE_NO_SUCH_SEAT);
}

static void t_only_a_present_stack_with_a_change_can_land(ctest_t *test) {
    uint64_t old;
    CHECK(test, landline_kit_begin(&g_line, STACK));
    old = landline_digest(&g_line, STACK);
    (void)kit_leave(&g_line, 1);
    remember();
    refused(test, kit_landing(&g_line, old), LANDLINE_NO_SUCH_STACK);
    refused(test, kit_landing(&g_line, landline_digest(&g_line, 0)), LANDLINE_NO_SUCH_STACK);
    CHECK_EQ_U64(test, kit_landing(&g_line, landline_digest(&g_line, STACK - 1)), LANDLINE_APPLIED);
}

static void t_one_landing_at_a_time(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    (void)kit_landing(&g_line, landline_digest(&g_line, LANDINGS));
    remember();
    refused(test, kit_landing(&g_line, landline_digest(&g_line, 1)), LANDLINE_LANDING_OPEN);
}

static void t_only_the_meant_digest_lands(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    remember();
    refused(test, kit_landed(&g_line, landline_digest(&g_line, LANDINGS)), LANDLINE_NO_LANDING);
    (void)kit_landing(&g_line, landline_digest(&g_line, LANDINGS));
    remember();
    refused(test, kit_landed(&g_line, landline_digest(&g_line, 1)), LANDLINE_OTHER_DIGEST);
    CHECK_EQ_U64(test, kit_landed(&g_line, landline_digest(&g_line, LANDINGS)), LANDLINE_APPLIED);
}

static void t_the_numbers_of_main_only_rise(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_main_moved(&g_line, 7), LANDLINE_APPLIED);
    remember();
    refused(test, kit_main_moved(&g_line, 7), LANDLINE_OLD_MAIN);
    refused(test, kit_main_moved(&g_line, 6), LANDLINE_OLD_MAIN);
}

static void t_a_seventeenth_mark_is_refused(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    for (uint32_t check = 0; check < LANDLINE_MARKS; check++) CHECK_EQ_U64(test, kit_main_red(&g_line, check), LANDLINE_APPLIED);
    remember();
    refused(test, kit_main_red(&g_line, LANDLINE_MARKS), LANDLINE_MARKS_FULL);
    refused(test, kit_main_red(&g_line, LANDLINE_MARKS - 1), LANDLINE_ALREADY_MARKED);
    (void)kit_main_green(&g_line, 0);
    CHECK_EQ_U64(test, kit_main_red(&g_line, LANDLINE_MARKS), LANDLINE_APPLIED);
}

static void t_a_green_needs_a_mark(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    remember();
    refused(test, kit_main_green(&g_line, 0), LANDLINE_NOT_MARKED);
    (void)kit_main_red(&g_line, 1);
    remember();
    refused(test, kit_main_green(&g_line, NOBODY), LANDLINE_NOT_MARKED);
}

CTEST_SUITE("landline_refusal",
            {"a_fact_without_a_kind", t_a_fact_without_a_kind},
            {"a_seat_is_never_used_again", t_a_seat_is_never_used_again},
            {"a_change_waits_once", t_a_change_waits_once},
            {"a_full_line_refuses_joined", t_a_full_line_refuses_joined},
            {"an_unknown_seat_cannot_leave", t_an_unknown_seat_cannot_leave},
            {"only_a_present_stack_with_a_change_can_land", t_only_a_present_stack_with_a_change_can_land},
            {"one_landing_at_a_time", t_one_landing_at_a_time},
            {"only_the_meant_digest_lands", t_only_the_meant_digest_lands},
            {"the_numbers_of_main_only_rise", t_the_numbers_of_main_only_rise},
            {"a_seventeenth_mark_is_refused", t_a_seventeenth_mark_is_refused},
            {"a_green_needs_a_mark", t_a_green_needs_a_mark})
