#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/screen_rules/screen_rules.h"

static work_screen_check screen_rules_order_records[6];

static work_screen_check screen_rules_order_record(uint16_t step_index, uint8_t kind) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.kind = kind;
    record.width = 1u;
    record.height = 1u;
    return record;
}

static void screen_rules_order_setup(void) {
    memset(screen_rules_order_records, 0, sizeof screen_rules_order_records);
    screen_rules_order_records[0] = screen_rules_order_record(0u, WORK_SCREEN_KIND_HASH);
    screen_rules_order_records[1] = screen_rules_order_record(0u, WORK_SCREEN_KIND_CROP);
    screen_rules_order_records[2] = screen_rules_order_record(1u, WORK_SCREEN_KIND_HASH);
    screen_rules_order_records[3] = screen_rules_order_record(2u, WORK_SCREEN_KIND_CROP);
    screen_rules_order_records[4] = screen_rules_order_record(4u, WORK_SCREEN_KIND_HASH);
    screen_rules_order_records[5] = screen_rules_order_record(4u, WORK_SCREEN_KIND_CROP);
}

static void t_screen_rules_first_takes_hash_then_crop(ctest_t *test) {
    uint16_t position = 99u;
    uint16_t next_position = 99u;
    screen_rules_order_setup();
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 0u, &position), 0);
    CHECK_EQ_U64(test, position, 0);
    CHECK_EQ_U64(test, screen_rules_order_records[position].kind, 1);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, position, &next_position), 0);
    CHECK_EQ_U64(test, next_position, 1);
    CHECK_EQ_U64(test, screen_rules_order_records[next_position].kind, 2);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, next_position, &next_position), 1);
}

static void t_screen_rules_first_takes_hash_only(ctest_t *test) {
    uint16_t position = 99u;
    uint16_t next_position = 99u;
    screen_rules_order_setup();
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 1u, &position), 0);
    CHECK_EQ_U64(test, position, 2);
    CHECK_EQ_U64(test, screen_rules_order_records[position].kind, 1);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, position, &next_position), 1);
}

static void t_screen_rules_first_takes_crop_only(ctest_t *test) {
    uint16_t position = 99u;
    uint16_t next_position = 99u;
    screen_rules_order_setup();
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 2u, &position), 0);
    CHECK_EQ_U64(test, position, 3);
    CHECK_EQ_U64(test, screen_rules_order_records[position].kind, 2);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, position, &next_position), 1);
}

static void t_screen_rules_first_returns_false_for_none(ctest_t *test) {
    uint16_t position = 99u;
    screen_rules_order_setup();
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 3u, &position), 1);
    CHECK_EQ_U64(test, position, 99);
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 5u, &position), 1);
    CHECK_EQ_U64(test, position, 99);
}

static void t_screen_rules_first_and_next_cover_last_step(ctest_t *test) {
    uint16_t position = 99u;
    uint16_t next_position = 99u;
    screen_rules_order_setup();
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 4u, &position), 0);
    CHECK_EQ_U64(test, position, 4);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, position, &next_position), 0);
    CHECK_EQ_U64(test, next_position, 5);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, next_position, &next_position), 1);
}

static void t_screen_rules_first_and_next_refuse_bad_arguments(ctest_t *test) {
    uint16_t position = 77u;
    uint16_t next_position = 77u;
    screen_rules_order_setup();
    CHECK_EQ_U64(test, !screen_rules_first(NULL, 6u, 0u, &position), 1);
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 6u, 0u, NULL), 1);
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 0u, 0u, &position), 1);
    CHECK_EQ_U64(test, !screen_rules_first(screen_rules_order_records, 129u, 0u, &position), 1);
    CHECK_EQ_U64(test, !screen_rules_next(NULL, 6u, 0u, &next_position), 1);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, 0u, NULL), 1);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 0u, 0u, &next_position), 1);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 6u, 6u, &next_position), 1);
    CHECK_EQ_U64(test, !screen_rules_next(screen_rules_order_records, 129u, 0u, &next_position), 1);
}

CTEST_SUITE("screen_rules_order",
    {"screen_rules_first_takes_hash_then_crop", t_screen_rules_first_takes_hash_then_crop},
    {"screen_rules_first_takes_hash_only", t_screen_rules_first_takes_hash_only},
    {"screen_rules_first_takes_crop_only", t_screen_rules_first_takes_crop_only},
    {"screen_rules_first_returns_false_for_none", t_screen_rules_first_returns_false_for_none},
    {"screen_rules_first_and_next_cover_last_step", t_screen_rules_first_and_next_cover_last_step},
    {"screen_rules_first_and_next_refuse_bad_arguments", t_screen_rules_first_and_next_refuse_bad_arguments})
