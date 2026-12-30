#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { STACK = 5 };

static landline g_line;
static landline g_before;

static void refused(ctest_t *test, landline_rc answer, landline_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void remember(void) {
    memcpy(&g_before, &g_line, sizeof g_before);
}

static void seats_are(ctest_t *test, const uint32_t *seats, uint32_t waiting, uint32_t held) {
    CHECK_EQ_U64(test, landline_waiting(&g_line), waiting);
    CHECK_EQ_U64(test, g_line.held, held);
    CHECK_EQ_U64(test, g_line.count, waiting + held);
    for (uint32_t index = 0; index < waiting + held; index++) CHECK_EQ_U64(test, g_line.changes[index].seat, seats[index]);
}

static void begin_with_held(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_hold(&g_line, 3, 2), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 2, 4, 5, 3}, 4, 1);
}

static void land(ctest_t *test, uint32_t depth) {
    uint64_t digest = landline_digest(&g_line, depth);
    CHECK_EQ_U64(test, kit_landing(&g_line, digest), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_landed(&g_line, digest), LANDLINE_APPLIED);
}

static void t_a_held_change_comes_back_when_its_blocker_landed(ctest_t *test) {
    begin_with_held(test);
    land(test, 1);
    seats_are(test, (const uint32_t[]){2, 4, 5, 3}, 3, 1);
    land(test, 1);
    seats_are(test, (const uint32_t[]){4, 5, 3}, 3, 0);
}

static void t_a_held_change_comes_back_when_its_blocker_left(ctest_t *test) {
    begin_with_held(test);
    CHECK_EQ_U64(test, kit_leave(&g_line, 1), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){2, 4, 5, 3}, 3, 1);
    CHECK_EQ_U64(test, kit_leave(&g_line, 2), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){4, 5, 3}, 3, 0);
    (void)landline_kit_join(&g_line, 6);
    seats_are(test, (const uint32_t[]){4, 5, 3, 6}, 4, 0);
}

static void t_a_held_change_is_in_no_stack(ctest_t *test) {
    uint64_t without;
    CHECK(test, landline_kit_begin(&g_line, 2));
    without = landline_digest(&g_line, 1);
    (void)kit_hold(&g_line, 2, 1);
    CHECK_EQ_U64(test, landline_digest(&g_line, 1), without);
    CHECK_EQ_U64(test, landline_digest(&g_line, 2), 0);
}

static void t_two_held_behind_the_same_one_keep_their_order(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    (void)kit_hold(&g_line, 4, 1);
    (void)kit_hold(&g_line, 2, 1);
    seats_are(test, (const uint32_t[]){1, 3, 5, 2, 4}, 3, 2);
    (void)kit_leave(&g_line, 1);
    seats_are(test, (const uint32_t[]){3, 5, 2, 4}, 4, 0);
}

static void t_only_those_behind_the_one_that_left_come_back(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    (void)kit_hold(&g_line, 3, 2);
    (void)kit_hold(&g_line, 4, 1);
    (void)kit_hold(&g_line, STACK, 2);
    (void)kit_leave(&g_line, 2);
    seats_are(test, (const uint32_t[]){1, 3, 5, 4}, 3, 1);
}

static void t_a_held_change_leaves(ctest_t *test) {
    begin_with_held(test);
    CHECK_EQ_U64(test, kit_leave(&g_line, 3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 2, 4, 5}, 4, 0);
    CHECK_EQ_U64(test, g_line.changes[3].place, STACK);
    CHECK_EQ_U64(test, kit_leave(&g_line, 2), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 4, 5}, 3, 0);
}

static void t_a_blocker_that_is_held_still_blocks(ctest_t *test) {
    begin_with_held(test);
    CHECK_EQ_U64(test, kit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 4, 5, 2, 3}, 3, 2);
    (void)kit_leave(&g_line, 1);
    seats_are(test, (const uint32_t[]){4, 5, 2, 3}, 3, 1);
    (void)kit_leave(&g_line, 2);
    seats_are(test, (const uint32_t[]){4, 5, 3}, 3, 0);
}

static void t_builds_stay_current_when_a_held_change_comes_back(ctest_t *test) {
    begin_with_held(test);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, 2), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 2, 4), LANDLINE_APPLIED);
    land(test, 2);
    seats_are(test, (const uint32_t[]){4, 5, 3}, 3, 0);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), 0);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), 2);
}

static void t_a_held_repair_comes_back_behind_the_repairs(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, 1));
    (void)kit_join_repair(&g_line, 2);
    (void)kit_join_repair(&g_line, 3);
    (void)kit_join_repair(&g_line, 4);
    (void)kit_hold(&g_line, 3, 2);
    seats_are(test, (const uint32_t[]){2, 4, 1, 3}, 3, 1);
    (void)kit_leave(&g_line, 2);
    seats_are(test, (const uint32_t[]){4, 3, 1}, 3, 0);
}

static void t_the_line_remembers_who_was_held(ctest_t *test) {
    begin_with_held(test);
    (void)kit_leave(&g_line, 2);
    CHECK_EQ_U64(test, g_line.changes[3].seat, 3);
    CHECK_EQ_U64(test, g_line.changes[3].blocker, 2);
    CHECK_EQ_U64(test, g_line.changes[0].blocker, 0);
}

static void t_a_held_change_counts_in_a_full_line(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, LANDLINE_CHANGES));
    CHECK_EQ_U64(test, kit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    remember();
    refused(test, landline_kit_join(&g_line, LANDLINE_CHANGES + 1), LANDLINE_FULL);
    (void)kit_leave(&g_line, 1);
    CHECK_EQ_U64(test, landline_waiting(&g_line), LANDLINE_CHANGES - 1);
    CHECK_EQ_U64(test, landline_kit_join(&g_line, LANDLINE_CHANGES + 1), LANDLINE_APPLIED);
}

static void t_the_blocker_must_be_ahead(ctest_t *test) {
    begin_with_held(test);
    remember();
    refused(test, kit_hold(&g_line, 2, 4), LANDLINE_NOT_AHEAD);
    refused(test, kit_hold(&g_line, 2, 2), LANDLINE_NOT_AHEAD);
    refused(test, kit_hold(&g_line, 4, 3), LANDLINE_NOT_AHEAD);
    refused(test, kit_hold(&g_line, 4, STACK + 1), LANDLINE_NOT_AHEAD);
    refused(test, kit_hold(&g_line, STACK + 1, 1), LANDLINE_NO_SUCH_SEAT);
    refused(test, kit_hold(&g_line, 3, 1), LANDLINE_HELD_ALREADY);
}

static void t_an_open_landing_refuses_what_changes_the_order(ctest_t *test) {
    begin_with_held(test);
    (void)kit_landing(&g_line, landline_digest(&g_line, 1));
    remember();
    refused(test, kit_hold(&g_line, 4, 2), LANDLINE_LANDING_OPEN);
    refused(test, landline_kit_join(&g_line, STACK + 1), LANDLINE_LANDING_OPEN);
    refused(test, kit_leave(&g_line, 3), LANDLINE_LANDING_OPEN);
    (void)kit_landed(&g_line, landline_digest(&g_line, 1));
    CHECK_EQ_U64(test, kit_hold(&g_line, 4, 2), LANDLINE_APPLIED);
}

CTEST_SUITE("landline_held",
            {"a_held_change_comes_back_when_its_blocker_landed", t_a_held_change_comes_back_when_its_blocker_landed},
            {"a_held_change_comes_back_when_its_blocker_left", t_a_held_change_comes_back_when_its_blocker_left},
            {"a_held_change_is_in_no_stack", t_a_held_change_is_in_no_stack},
            {"two_held_behind_the_same_one_keep_their_order", t_two_held_behind_the_same_one_keep_their_order},
            {"only_those_behind_the_one_that_left_come_back", t_only_those_behind_the_one_that_left_come_back},
            {"a_held_change_leaves", t_a_held_change_leaves},
            {"a_blocker_that_is_held_still_blocks", t_a_blocker_that_is_held_still_blocks},
            {"builds_stay_current_when_a_held_change_comes_back", t_builds_stay_current_when_a_held_change_comes_back},
            {"a_held_repair_comes_back_behind_the_repairs", t_a_held_repair_comes_back_behind_the_repairs},
            {"the_line_remembers_who_was_held", t_the_line_remembers_who_was_held},
            {"a_held_change_counts_in_a_full_line", t_a_held_change_counts_in_a_full_line},
            {"the_blocker_must_be_ahead", t_the_blocker_must_be_ahead},
            {"an_open_landing_refuses_what_changes_the_order", t_an_open_landing_refuses_what_changes_the_order})
