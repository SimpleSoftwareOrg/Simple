#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/screen_rules/screen_rules.h"

static work_screen_check screen_rules_valid_records[129];

static work_screen_check screen_rules_valid_record(uint16_t step_index, uint8_t kind) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.kind = kind;
    record.width = 1u;
    record.height = 1u;
    return record;
}

static work_screen_checks_loaded screen_rules_valid_header(uint16_t count) {
    work_screen_checks_loaded fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.record_count = count;
    return fixed;
}

static void t_screen_rules_valid_accepts_edge_records(ctest_t *test) {
    work_screen_check records[2];
    work_screen_checks_loaded fixed;
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[1] = records[0];
    records[0].left = 0u;
    records[0].top = 0u;
    records[0].width = 1280u;
    records[0].height = 800u;
    fixed = screen_rules_valid_header(1u);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 0);
    records[0] = screen_rules_valid_record(3u, WORK_SCREEN_KIND_CROP);
    records[0].tol_pct = 100u;
    records[0].delta = 255u;
    records[0].left = 1000u;
    records[0].top = 700u;
    records[0].width = 280u;
    records[0].height = 100u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 4u), 0);
    records[0].left = 1279u;
    records[0].top = 799u;
    records[0].width = 1u;
    records[0].height = 1u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 4u), 0);
}

static void t_screen_rules_valid_accepts_both_kinds(ctest_t *test) {
    work_screen_check records[2];
    work_screen_checks_loaded fixed = screen_rules_valid_header(2u);
    records[0] = screen_rules_valid_record(5u, WORK_SCREEN_KIND_HASH);
    records[1] = screen_rules_valid_record(5u, WORK_SCREEN_KIND_CROP);
    records[1].tol_pct = 5u;
    records[1].delta = 9u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 2u, 6u), 0);
}

static void t_screen_rules_valid_accepts_128_records(ctest_t *test) {
    work_screen_checks_loaded fixed = screen_rules_valid_header(128u);
    uint16_t cursor = 0u;
    for (uint16_t step_index = 0u; step_index < 64u; step_index++) {
        screen_rules_valid_records[cursor] = screen_rules_valid_record(step_index, WORK_SCREEN_KIND_HASH);
        screen_rules_valid_records[cursor + 1u] = screen_rules_valid_record(step_index, WORK_SCREEN_KIND_CROP);
        screen_rules_valid_records[cursor + 1u].tol_pct = 100u;
        screen_rules_valid_records[cursor + 1u].delta = 255u;
        screen_rules_valid_records[cursor + 1u].left = 1279u;
        screen_rules_valid_records[cursor + 1u].top = 799u;
        cursor += 2u;
    }
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, screen_rules_valid_records, 128u, 64u), 0);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, screen_rules_valid_records, 128u, 63u), 1);
}

static void t_screen_rules_valid_refuses_null_and_count(ctest_t *test) {
    work_screen_check records[1];
    work_screen_checks_loaded fixed = screen_rules_valid_header(1u);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    CHECK_EQ_U64(test, !screen_rules_valid(NULL, records, 1u, 1u), 1);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, NULL, 1u, 1u), 1);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 0u, 1u), 1);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 129u, 1u), 1);
}

static void t_screen_rules_valid_refuses_fixed_mismatch_and_reserved(ctest_t *test) {
    work_screen_check records[1];
    work_screen_checks_loaded fixed = screen_rules_valid_header(2u);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    fixed = screen_rules_valid_header(1u);
    fixed.reserved[0] = 1u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    fixed = screen_rules_valid_header(1u);
    fixed.reserved[5] = 1u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
}

static void t_screen_rules_valid_refuses_record_values(ctest_t *test) {
    work_screen_check records[1];
    work_screen_checks_loaded fixed = screen_rules_valid_header(1u);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].kind = 0u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0].kind = 3u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_CROP);
    records[0].tol_pct = 101u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].tol_pct = 1u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].delta = 1u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].reserved[1] = 1u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
}

static void t_screen_rules_valid_refuses_bad_rectangles(ctest_t *test) {
    work_screen_check records[1];
    work_screen_checks_loaded fixed = screen_rules_valid_header(1u);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].width = 0u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].height = 0u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].left = 1280u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].top = 800u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].width = 1281u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].height = 801u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].left = 1200u;
    records[0].width = 81u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
    records[0] = screen_rules_valid_record(0u, WORK_SCREEN_KIND_HASH);
    records[0].top = 700u;
    records[0].height = 101u;
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 1u), 1);
}

static void t_screen_rules_valid_refuses_order_and_step_bounds(ctest_t *test) {
    work_screen_check records[2];
    work_screen_checks_loaded fixed = screen_rules_valid_header(1u);
    records[0] = screen_rules_valid_record(3u, WORK_SCREEN_KIND_HASH);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 3u), 1);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 4u), 0);
    records[0].step_index = 0u;
    fixed = screen_rules_valid_header(1u);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 1u, 0u), 1);
    records[0] = screen_rules_valid_record(1u, WORK_SCREEN_KIND_HASH);
    records[1] = screen_rules_valid_record(1u, WORK_SCREEN_KIND_HASH);
    fixed = screen_rules_valid_header(2u);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 2u, 2u), 1);
    records[0] = screen_rules_valid_record(1u, WORK_SCREEN_KIND_CROP);
    records[1] = screen_rules_valid_record(1u, WORK_SCREEN_KIND_HASH);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 2u, 2u), 1);
    records[0] = screen_rules_valid_record(2u, WORK_SCREEN_KIND_HASH);
    records[1] = screen_rules_valid_record(1u, WORK_SCREEN_KIND_HASH);
    CHECK_EQ_U64(test, !screen_rules_valid(&fixed, records, 2u, 3u), 1);
}

CTEST_SUITE("screen_rules_valid",
    {"screen_rules_valid_accepts_edge_records", t_screen_rules_valid_accepts_edge_records},
    {"screen_rules_valid_accepts_both_kinds", t_screen_rules_valid_accepts_both_kinds},
    {"screen_rules_valid_accepts_128_records", t_screen_rules_valid_accepts_128_records},
    {"screen_rules_valid_refuses_null_and_count", t_screen_rules_valid_refuses_null_and_count},
    {"screen_rules_valid_refuses_fixed_mismatch_and_reserved",
     t_screen_rules_valid_refuses_fixed_mismatch_and_reserved},
    {"screen_rules_valid_refuses_record_values", t_screen_rules_valid_refuses_record_values},
    {"screen_rules_valid_refuses_bad_rectangles", t_screen_rules_valid_refuses_bad_rectangles},
    {"screen_rules_valid_refuses_order_and_step_bounds",
     t_screen_rules_valid_refuses_order_and_step_bounds})
