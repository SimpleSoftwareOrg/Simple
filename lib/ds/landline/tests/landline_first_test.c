#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { STACK = 5, REPAIRED = 7, TRIED = 4, ALONE = 6 };

static landline g_line;
static landline g_before;

static landline_rc put_first(uint32_t seat) {
    return landline_apply(&g_line, &(landline_fact){.kind = LANDLINE_PUT_FIRST, .seat = seat});
}

static landline_rc join_for_production(uint32_t seat) {
    landline_fact fact = {.kind = LANDLINE_JOINED, .seat = seat, .change = KIT_CHANGE + seat, .repair = LANDLINE_REPAIR_FOR_PRODUCTION};
    return landline_apply(&g_line, &fact);
}

static void remember(void) {
    memcpy(&g_before, &g_line, sizeof g_before);
}

static void refused(ctest_t *test, uint32_t seat, landline_rc wanted) {
    CHECK_EQ_U64(test, put_first(seat), wanted);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void seats_are(ctest_t *test, const uint32_t *seats, uint32_t count) {
    CHECK_EQ_U64(test, g_line.count, count);
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, g_line.changes[index].seat, seats[index]);
}

static void begin_with_repairs(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_join_repair(&g_line, 6), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, join_for_production(REPAIRED), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){7, 6, 1, 2, 3, 4, 5}, REPAIRED);
}

static void t_put_first_stays_behind_repairs_and_behind_what_is_tried(ctest_t *test) {
    begin_with_repairs(test);
    CHECK_EQ_U64(test, put_first(3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){7, 6, 3, 1, 2, 4, 5}, REPAIRED);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, TRIED), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 2, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(5), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){7, 6, 3, 1, 5, 2, 4}, REPAIRED);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), TRIED);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), 1);
}

static void t_the_last_one_put_first_stands_first(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, put_first(3), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(5), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){5, 3, 1, 2, 4}, STACK);
    CHECK_EQ_U64(test, put_first(3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){3, 5, 1, 2, 4}, STACK);
    CHECK_EQ_U64(test, landline_kit_join(&g_line, 6), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_join_repair(&g_line, REPAIRED), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){7, 3, 5, 1, 2, 4, 6}, REPAIRED);
}

static void t_nothing_is_put_first_while_a_landing_is_open(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_landing(&g_line, landline_digest(&g_line, 1)), LANDLINE_APPLIED);
    remember();
    refused(test, STACK, LANDLINE_LANDING_OPEN);
    refused(test, STACK + 1, LANDLINE_LANDING_OPEN);
    CHECK_EQ_U64(test, kit_landed(&g_line, landline_digest(&g_line, 1)), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(STACK), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){5, 2, 3, 4}, STACK - 1);
}

static void t_what_is_tried_is_not_put_first(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, 3), LANDLINE_APPLIED);
    remember();
    refused(test, 3, LANDLINE_IS_TRIED);
    refused(test, 1, LANDLINE_IS_TRIED);
    CHECK_EQ_U64(test, landline_kit_end(&g_line, 1, LANDLINE_DONE, 0), LANDLINE_APPLIED);
    remember();
    refused(test, 3, LANDLINE_IS_TRIED);
    CHECK_EQ_U64(test, put_first(STACK), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){1, 2, 3, 5, 4}, STACK);
}

static void t_a_build_that_told_nothing_tries_nothing(ctest_t *test) {
    static const landline_how ends[] = {LANDLINE_MACHINE_FAILED, LANDLINE_VOID};
    for (uint32_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        CHECK(test, landline_kit_begin(&g_line, STACK));
        (void)landline_kit_start(&g_line, 1, 3);
        CHECK_EQ_U64(test, landline_kit_end(&g_line, 1, ends[index], 0), LANDLINE_APPLIED);
        CHECK_EQ_U64(test, put_first(3), LANDLINE_APPLIED);
        seats_are(test, (const uint32_t[]){3, 1, 2, 4, 5}, STACK);
    }
}

static void t_a_build_that_is_not_current_tries_nothing(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    (void)landline_kit_start(&g_line, 1, 3);
    CHECK_EQ_U64(test, kit_leave(&g_line, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){3, 2, 4, 5}, STACK - 1);
}

static void t_only_a_change_of_the_order_is_put_first(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_hold(&g_line, 4, 2), LANDLINE_APPLIED);
    remember();
    refused(test, STACK + 1, LANDLINE_NO_SUCH_SEAT);
    refused(test, 0, LANDLINE_NO_SUCH_SEAT);
    refused(test, 4, LANDLINE_HELD_ALREADY);
}

static void t_the_first_one_is_first_already(ctest_t *test) {
    begin_with_repairs(test);
    remember();
    refused(test, 1, LANDLINE_FIRST_ALREADY);
    refused(test, 6, LANDLINE_FIRST_ALREADY);
    refused(test, REPAIRED, LANDLINE_FIRST_ALREADY);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, TRIED), LANDLINE_APPLIED);
    remember();
    refused(test, 3, LANDLINE_FIRST_ALREADY);
}

static void t_a_repair_is_put_first_among_its_own_kind(ctest_t *test) {
    begin_with_repairs(test);
    CHECK_EQ_U64(test, kit_join_repair(&g_line, 8), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, join_for_production(9), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(8), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){7, 9, 8, 6, 1, 2, 3, 4, 5}, 9);
    CHECK_EQ_U64(test, put_first(9), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){9, 7, 8, 6, 1, 2, 3, 4, 5}, 9);
}

static void t_put_first_changes_no_build(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    (void)landline_kit_start(&g_line, 1, 2);
    (void)landline_kit_start(&g_line, 2, TRIED);
    (void)landline_kit_end(&g_line, 2, LANDLINE_MACHINE_FAILED, 0);
    remember();
    CHECK_EQ_U64(test, put_first(STACK), LANDLINE_APPLIED);
    CHECK_EQ_MEM(test, g_line.builds, sizeof g_line.builds, g_before.builds, sizeof g_before.builds);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), 2);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), KIT_NOT_CURRENT);
}

static void t_the_others_keep_their_order_also_when_held(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_hold(&g_line, 3, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(STACK), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){5, 1, 4, 2, 3}, STACK);
    CHECK_EQ_U64(test, kit_leave(&g_line, 1), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){5, 4, 2, 3}, STACK - 1);
}

static void t_a_change_put_first_stays_the_same_change(ctest_t *test) {
    landline_fact fact = {.kind = LANDLINE_JOINED, .seat = ALONE, .change = KIT_CHANGE, .alone = true};
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, landline_apply(&g_line, &fact), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, put_first(ALONE), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.changes[0].seat, ALONE);
    CHECK_EQ_U64(test, g_line.changes[0].change, KIT_CHANGE);
    CHECK_EQ_U64(test, g_line.changes[0].alone, 1);
    CHECK_EQ_U64(test, g_line.newest_seat, ALONE);
}

CTEST_SUITE("landline_first",
            {"put_first_stays_behind_repairs_and_behind_what_is_tried", t_put_first_stays_behind_repairs_and_behind_what_is_tried},
            {"the_last_one_put_first_stands_first", t_the_last_one_put_first_stands_first},
            {"nothing_is_put_first_while_a_landing_is_open", t_nothing_is_put_first_while_a_landing_is_open},
            {"what_is_tried_is_not_put_first", t_what_is_tried_is_not_put_first},
            {"a_build_that_told_nothing_tries_nothing", t_a_build_that_told_nothing_tries_nothing},
            {"a_build_that_is_not_current_tries_nothing", t_a_build_that_is_not_current_tries_nothing},
            {"only_a_change_of_the_order_is_put_first", t_only_a_change_of_the_order_is_put_first},
            {"the_first_one_is_first_already", t_the_first_one_is_first_already},
            {"a_repair_is_put_first_among_its_own_kind", t_a_repair_is_put_first_among_its_own_kind},
            {"put_first_changes_no_build", t_put_first_changes_no_build},
            {"the_others_keep_their_order_also_when_held", t_the_others_keep_their_order_also_when_held},
            {"a_change_put_first_stays_the_same_change", t_a_change_put_first_stays_the_same_change})
