#include "lib/ds/landline/landline.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { STACK = 5, LANDS = 2, CHECK_A = 50, CHECK_B = 51 };

static landline g_line;
static landline g_before;
static uint64_t g_digests[LANDLINE_CHANGES + 1];

static void begin(ctest_t *test, uint32_t count) {
    CHECK(test, landline_kit_begin(&g_line, count));
    for (uint32_t depth = 0; depth <= count; depth++) g_digests[depth] = landline_digest(&g_line, depth);
}

static bool same(uint32_t depth) {
    return landline_digest(&g_line, depth) == g_digests[depth];
}

static void seats_are(ctest_t *test, const uint32_t *seats, uint32_t count) {
    CHECK_EQ_U64(test, g_line.count, count);
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, g_line.changes[index].seat, seats[index]);
}

static void t_a_landing_keeps_the_digests_behind_it(ctest_t *test) {
    begin(test, STACK);
    CHECK_EQ_U64(test, kit_landing(&g_line, g_digests[LANDS]), LANDLINE_APPLIED);
    CHECK(test, same(0) && same(STACK));
    CHECK_EQ_U64(test, kit_landed(&g_line, g_digests[LANDS]), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){3, 4, 5}, STACK - LANDS);
    for (uint32_t depth = LANDS; depth <= STACK; depth++) CHECK_EQ_U64(test, landline_digest(&g_line, depth - LANDS), g_digests[depth]);
}

static void t_a_digest_changes_after_a_change_ahead_left(ctest_t *test) {
    begin(test, STACK);
    CHECK_EQ_U64(test, kit_leave(&g_line, 3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 2, 4, 5}, STACK - 1);
    CHECK(test, same(0) && same(1) && same(2));
    CHECK(test, !same(3) && !same(4));
    CHECK(test, landline_digest(&g_line, 3) != g_digests[4] && landline_digest(&g_line, 4) != g_digests[STACK]);
}

static void t_a_digest_changes_after_a_new_version(ctest_t *test) {
    begin(test, 2);
    CHECK_EQ_U64(test, kit_leave(&g_line, 2), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_join_version(&g_line, 3, KIT_CHANGE + 2), LANDLINE_APPLIED);
    CHECK(test, same(1) && !same(2));
}

static void t_a_digest_changes_after_a_repair_joined(ctest_t *test) {
    begin(test, 2);
    CHECK_EQ_U64(test, kit_join_repair(&g_line, 3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){3, 1, 2}, 3);
    CHECK(test, same(0) && !same(1) && !same(2));
    CHECK(test, landline_digest(&g_line, 2) != g_digests[1] && landline_digest(&g_line, 3) != g_digests[2]);
}

static void t_a_digest_changes_after_main_moved(ctest_t *test) {
    begin(test, 2);
    CHECK_EQ_U64(test, kit_main_moved(&g_line, 2), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 2}, 2);
    CHECK(test, !same(0) && !same(1) && !same(2));
}

static void t_a_digest_knows_the_order(ctest_t *test) {
    uint64_t one_two;
    begin(test, 2);
    one_two = landline_digest(&g_line, 2);
    CHECK(test, landline_kit_begin(&g_line, 0));
    (void)landline_kit_join(&g_line, 1);
    (void)kit_join_repair(&g_line, 2);
    CHECK(test, landline_digest(&g_line, 2) != one_two);
}

static void t_repairs_come_first_then_the_order_of_joining(ctest_t *test) {
    begin(test, 2);
    (void)kit_join_repair(&g_line, 5);
    (void)landline_kit_join(&g_line, 6);
    (void)kit_join_repair(&g_line, 9);
    seats_are(test, (const uint32_t[]){5, 9, 1, 2, 6}, 5);
}

static void t_a_line_has_no_digest_before_main_is_known(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    CHECK_EQ_U64(test, landline_kit_join(&g_line, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_digest(&g_line, 0), 0);
    CHECK_EQ_U64(test, landline_digest(&g_line, 1), 0);
    CHECK_EQ_U64(test, kit_landing(&g_line, 0), LANDLINE_NO_SUCH_STACK);
    CHECK_EQ_U64(test, kit_main_moved(&g_line, 1), LANDLINE_APPLIED);
    CHECK(test, landline_digest(&g_line, 0) != 0 && landline_digest(&g_line, 1) != 0);
    CHECK_EQ_U64(test, landline_digest(&g_line, 2), 0);
}

static void applied_once(ctest_t *test, const landline_fact *fact) {
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK_EQ_U64(test, landline_apply(&g_line, fact), LANDLINE_APPLIED);
    CHECK(test, memcmp(&g_line, &g_before, sizeof g_line) != 0);
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK(test, landline_apply(&g_line, fact) != LANDLINE_APPLIED);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void applied_once_with(ctest_t *test, landline_kind kind, uint64_t digest) {
    landline_fact fact = {.kind = kind, .digest = digest};
    applied_once(test, &fact);
}

static void t_the_same_fact_twice_changes_nothing_the_second_time(ctest_t *test) {
    static const landline_fact facts[] = {
        {.kind = LANDLINE_JOINED, .seat = 6, .change = 6},
        {.kind = LANDLINE_JOINED, .seat = 7, .change = 7, .repair = true},
        {.kind = LANDLINE_LEFT, .seat = 7, .why = LANDLINE_SENT_BACK, .check = CHECK_A},
        {.kind = LANDLINE_MAIN_RED, .check = CHECK_A, .time_s = 10},
        {.kind = LANDLINE_MAIN_GREEN, .check = CHECK_A},
        {.kind = LANDLINE_MAIN_MOVED, .main_number = 2},
    };
    begin(test, STACK);
    applied_once_with(test, LANDLINE_LANDING, g_digests[LANDS]);
    applied_once_with(test, LANDLINE_LANDED, g_digests[LANDS]);
    for (uint32_t index = 0; index < sizeof facts / sizeof facts[0]; index++) applied_once(test, &facts[index]);
}

static void t_landed_twice_moves_main_once(ctest_t *test) {
    begin(test, STACK);
    (void)kit_landing(&g_line, g_digests[LANDS]);
    CHECK_EQ_U64(test, kit_landed(&g_line, g_digests[LANDS]), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_landed(&g_line, g_digests[LANDS]), LANDLINE_NO_LANDING);
    CHECK_EQ_U64(test, kit_landing(&g_line, g_digests[LANDS]), LANDLINE_NO_SUCH_STACK);
    seats_are(test, (const uint32_t[]){3, 4, 5}, STACK - LANDS);
    CHECK_EQ_U64(test, landline_digest(&g_line, 0), g_digests[LANDS]);
}

static void refuses_both(ctest_t *test) {
    CHECK_EQ_U64(test, kit_landing(&g_line, landline_digest(&g_line, 1)), LANDLINE_APPLIED);
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK_EQ_U64(test, landline_kit_join(&g_line, 6), LANDLINE_LANDING_OPEN);
    CHECK_EQ_U64(test, kit_leave(&g_line, 4), LANDLINE_LANDING_OPEN);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void takes_both(ctest_t *test) {
    CHECK_EQ_U64(test, landline_kit_join(&g_line, 6), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_leave(&g_line, 4), LANDLINE_APPLIED);
}

static void t_an_open_landing_refuses_joined_and_left(ctest_t *test) {
    begin(test, STACK);
    refuses_both(test);
    CHECK_EQ_U64(test, kit_landed(&g_line, g_digests[1]), LANDLINE_APPLIED);
    takes_both(test);
    seats_are(test, (const uint32_t[]){2, 3, 5, 6}, 4);
    begin(test, STACK);
    refuses_both(test);
    CHECK_EQ_U64(test, kit_main_moved(&g_line, 2), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_landed(&g_line, g_digests[1]), LANDLINE_NO_LANDING);
    takes_both(test);
    seats_are(test, (const uint32_t[]){1, 2, 3, 5, 6}, STACK);
}

static void t_main_mended_from_outside_opens_the_line(ctest_t *test) {
    begin(test, 1);
    CHECK_EQ_U64(test, kit_main_red(&g_line, CHECK_A), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_main_red(&g_line, CHECK_B), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_main_moved(&g_line, 2), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.mark_count, 0);
    CHECK_EQ_U64(test, kit_main_red(&g_line, CHECK_A), LANDLINE_APPLIED);
}

static void t_a_landing_clears_the_marks(ctest_t *test) {
    begin(test, 1);
    (void)kit_main_red(&g_line, CHECK_A);
    (void)kit_landing(&g_line, g_digests[1]);
    CHECK_EQ_U64(test, kit_main_red(&g_line, CHECK_B), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.mark_count, 2);
    CHECK_EQ_U64(test, kit_landed(&g_line, g_digests[1]), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.mark_count, 0);
}

static void t_a_green_takes_one_mark_away(ctest_t *test) {
    begin(test, 0);
    (void)landline_apply(&g_line, &(landline_fact){.kind = LANDLINE_MAIN_RED, .check = CHECK_A, .time_s = 10});
    (void)landline_apply(&g_line, &(landline_fact){.kind = LANDLINE_MAIN_RED, .check = CHECK_B, .time_s = 20});
    CHECK_EQ_U64(test, kit_main_green(&g_line, CHECK_A), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.mark_count, 1);
    CHECK_EQ_U64(test, g_line.marks[0].check, CHECK_B);
    CHECK_EQ_U64(test, g_line.marks[0].time_s, 20);
}

CTEST_SUITE("landline",
            {"a_landing_keeps_the_digests_behind_it", t_a_landing_keeps_the_digests_behind_it},
            {"a_digest_changes_after_a_change_ahead_left", t_a_digest_changes_after_a_change_ahead_left},
            {"a_digest_changes_after_a_new_version", t_a_digest_changes_after_a_new_version},
            {"a_digest_changes_after_a_repair_joined", t_a_digest_changes_after_a_repair_joined},
            {"a_digest_changes_after_main_moved", t_a_digest_changes_after_main_moved},
            {"a_digest_knows_the_order", t_a_digest_knows_the_order},
            {"repairs_come_first_then_the_order_of_joining", t_repairs_come_first_then_the_order_of_joining},
            {"a_line_has_no_digest_before_main_is_known", t_a_line_has_no_digest_before_main_is_known},
            {"the_same_fact_twice_changes_nothing_the_second_time", t_the_same_fact_twice_changes_nothing_the_second_time},
            {"landed_twice_moves_main_once", t_landed_twice_moves_main_once},
            {"an_open_landing_refuses_joined_and_left", t_an_open_landing_refuses_joined_and_left},
            {"main_mended_from_outside_opens_the_line", t_main_mended_from_outside_opens_the_line},
            {"a_landing_clears_the_marks", t_a_landing_clears_the_marks},
            {"a_green_takes_one_mark_away", t_a_green_takes_one_mark_away})
