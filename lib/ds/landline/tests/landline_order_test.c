#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { USUAL = 2, STACK = 4, NO_REPAIR = 3 };

static landline g_line;
static landline g_before;

static landline_rc join(uint32_t seat, uint16_t repair, bool alone) {
    return landline_apply(
        &g_line, &(landline_fact){.kind = LANDLINE_JOINED, .seat = seat, .change = KIT_CHANGE + seat, .repair = repair, .alone = alone});
}

static void joins(ctest_t *test, uint32_t seat, uint16_t repair) {
    CHECK_EQ_U64(test, join(seat, repair, false), LANDLINE_APPLIED);
}

static void seats_are(ctest_t *test, const uint32_t *seats, uint32_t count) {
    CHECK_EQ_U64(test, g_line.count, count);
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, g_line.changes[index].seat, seats[index]);
}

static void t_a_production_repair_passes_the_repairs_of_latest(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, USUAL));
    joins(test, 3, LANDLINE_REPAIR_OF_LATEST);
    joins(test, 4, LANDLINE_REPAIR_OF_LATEST);
    for (uint32_t depth = 0; depth <= STACK; depth++) CHECK_EQ_U64(test, landline_kit_start(&g_line, depth + 1u, depth), LANDLINE_APPLIED);
    for (uint32_t depth = 0; depth <= STACK; depth++) CHECK_EQ_U64(test, kit_depth(&g_line, depth + 1u), depth);
    joins(test, 5, LANDLINE_REPAIR_FOR_PRODUCTION);
    seats_are(test, (const uint32_t[]){5, 3, 4, 1, 2}, 5);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), 0);
    for (uint32_t depth = 1; depth <= STACK; depth++) CHECK_EQ_U64(test, kit_depth(&g_line, depth + 1u), KIT_NOT_CURRENT);
}

static void t_each_kind_of_repair_keeps_the_order_of_joining(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, 1));
    joins(test, 2, LANDLINE_REPAIR_FOR_PRODUCTION);
    joins(test, 3, LANDLINE_REPAIR_OF_LATEST);
    joins(test, 4, LANDLINE_REPAIR_FOR_PRODUCTION);
    joins(test, 5, LANDLINE_USUAL);
    joins(test, 6, LANDLINE_REPAIR_OF_LATEST);
    seats_are(test, (const uint32_t[]){2, 4, 3, 6, 1, 5}, 6);
}

static void t_a_held_production_repair_comes_back_behind_its_own_kind(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, 1));
    joins(test, 2, LANDLINE_REPAIR_OF_LATEST);
    for (uint32_t seat = 3; seat <= 5; seat++) joins(test, seat, LANDLINE_REPAIR_FOR_PRODUCTION);
    CHECK_EQ_U64(test, kit_hold(&g_line, 4, 3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){3, 5, 2, 1, 4}, 5);
    CHECK_EQ_U64(test, kit_leave(&g_line, 3), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){5, 4, 2, 1}, 4);
}

static void t_a_higher_number_is_no_repair(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, USUAL));
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK_EQ_U64(test, join(3, NO_REPAIR, false), LANDLINE_UNKNOWN_FACT);
    CHECK_EQ_U64(test, join(3, UINT16_MAX, true), LANDLINE_UNKNOWN_FACT);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
    joins(test, 3, LANDLINE_REPAIR_FOR_PRODUCTION);
}

static void t_the_line_remembers_who_is_alone(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, 1));
    CHECK_EQ_U64(test, join(2, LANDLINE_USUAL, true), LANDLINE_APPLIED);
    joins(test, 3, LANDLINE_USUAL);
    seats_are(test, (const uint32_t[]){1, 2, 3}, 3);
    CHECK_EQ_U64(test, kit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_leave(&g_line, 1), LANDLINE_APPLIED);
    seats_are(test, (const uint32_t[]){3, 2}, 2);
    CHECK_EQ_U64(test, g_line.changes[0].alone, 0);
    CHECK_EQ_U64(test, g_line.changes[1].alone, 1);
}

CTEST_SUITE("landline_order",
            {"a_production_repair_passes_the_repairs_of_latest", t_a_production_repair_passes_the_repairs_of_latest},
            {"each_kind_of_repair_keeps_the_order_of_joining", t_each_kind_of_repair_keeps_the_order_of_joining},
            {"a_held_production_repair_comes_back_behind_its_own_kind", t_a_held_production_repair_comes_back_behind_its_own_kind},
            {"a_higher_number_is_no_repair", t_a_higher_number_is_no_repair},
            {"the_line_remembers_who_is_alone", t_the_line_remembers_who_is_alone})
