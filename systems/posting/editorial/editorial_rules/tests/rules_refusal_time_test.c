#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_time_local_box {
    uint64_t lead;
    rules_local_time value;
    unsigned char tail[16];
} rules_refusal_time_local_box;

static rules_refusal_time_local_box rules_refusal_time_local_slot;
static rules_refusal_time_local_box rules_refusal_time_local_snapshot;
static const unsigned char rules_refusal_time_local_tail[16] = "rules-time-local";

static rules_zone_set rules_refusal_time_fixed_zone(int32_t offset_s) {
    rules_zone_set zone = {.std_offset_s = offset_s, .dst_offset_s = offset_s};
    return zone;
}

static rules_zone_set rules_refusal_time_switch_zone(void) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 3600,
                           .dst_start = {.month = 3, .hour_utc = 1},
                           .dst_end = {.month = 10, .hour_utc = 1}};
    return zone;
}

static void rules_refusal_time_local_begin(void) {
    memset(&rules_refusal_time_local_slot, 0xA5, sizeof rules_refusal_time_local_slot);
    rules_refusal_time_local_slot.lead = 0x6060707080809090ULL;
    memcpy(rules_refusal_time_local_slot.tail, rules_refusal_time_local_tail,
           sizeof rules_refusal_time_local_slot.tail);
}

static void rules_refusal_time_local_mark(void) {
    memcpy(&rules_refusal_time_local_snapshot, &rules_refusal_time_local_slot,
           sizeof rules_refusal_time_local_slot);
}

static void rules_refusal_time_local_guard(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_time_local_slot.lead, 0x6060707080809090ULL);
    CHECK_EQ_MEM(test, rules_refusal_time_local_slot.tail, sizeof rules_refusal_time_local_slot.tail,
                 rules_refusal_time_local_tail, sizeof rules_refusal_time_local_tail);
    CHECK_EQ_I64(test, memcmp(&rules_refusal_time_local_slot, &rules_refusal_time_local_snapshot,
                              sizeof rules_refusal_time_local_slot), 0);
}

static void t_refuse_zone_valid_null(ctest_t *test) {
    CHECK(test, !rules_zone_valid(NULL));
}

static void t_refuse_zone_valid_bad_offset(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(64801);
    CHECK(test, !rules_zone_valid(&zone));
    zone = rules_refusal_time_fixed_zone(-64801);
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_bad_dst_offset(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 64801};
    CHECK(test, !rules_zone_valid(&zone));
    zone.dst_offset_s = -64801;
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_fixed_offsets_differ(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_fixed_hour_nonzero(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(0);
    zone.dst_start.hour_utc = 1;
    CHECK(test, !rules_zone_valid(&zone));
    zone.dst_start.hour_utc = 0;
    zone.dst_end.hour_utc = 1;
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_fixed_reserved_nonzero(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(0);
    zone.dst_start.reserved[0] = 1;
    CHECK(test, !rules_zone_valid(&zone));
    zone.dst_start.reserved[0] = 0;
    zone.dst_end.reserved[0] = 1;
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_switch_bad_month(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_switch_zone();
    zone.dst_start.month = 0;
    CHECK(test, !rules_zone_valid(&zone));
    zone = rules_refusal_time_switch_zone();
    zone.dst_start.month = 13;
    CHECK(test, !rules_zone_valid(&zone));
    zone = rules_refusal_time_switch_zone();
    zone.dst_end.month = 13;
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_switch_bad_hour(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_switch_zone();
    zone.dst_start.hour_utc = 24;
    CHECK(test, !rules_zone_valid(&zone));
    zone = rules_refusal_time_switch_zone();
    zone.dst_end.hour_utc = 24;
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_zone_valid_switch_end_reserved_nonzero(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_switch_zone();
    zone.dst_end.reserved[0] = 1;
    CHECK(test, !rules_zone_valid(&zone));
}

static void t_refuse_day_from_ymd_null_output(ctest_t *test) {
    CHECK(test, !rules_day_from_ymd(2026, 6, 10, NULL));
}

static void t_refuse_day_from_ymd_year_out_of_range(ctest_t *test) {
    int32_t day_number = 17;
    CHECK(test, !rules_day_from_ymd(1969, 12, 31, &day_number));
    CHECK(test, !rules_day_from_ymd(2200, 1, 1, &day_number));
    CHECK_EQ_I64(test, day_number, 17);
}

static void t_refuse_day_from_ymd_month_out_of_range(ctest_t *test) {
    int32_t day_number = 17;
    CHECK(test, !rules_day_from_ymd(2026, 0, 10, &day_number));
    CHECK(test, !rules_day_from_ymd(2026, 13, 10, &day_number));
    CHECK_EQ_I64(test, day_number, 17);
}

static void t_refuse_day_from_ymd_day_out_of_range(ctest_t *test) {
    int32_t day_number = 17;
    CHECK(test, !rules_day_from_ymd(2026, 1, 0, &day_number));
    CHECK(test, !rules_day_from_ymd(2026, 1, 32, &day_number));
    CHECK_EQ_I64(test, day_number, 17);
}

static void t_refuse_ymd_from_day_null_output(ctest_t *test) {
    int32_t year = 2026;
    uint8_t month = 6;
    uint8_t day = 10;
    CHECK(test, !rules_ymd_from_day(20000, NULL, &month, &day));
    CHECK(test, !rules_ymd_from_day(20000, &year, NULL, &day));
    CHECK(test, !rules_ymd_from_day(20000, &year, &month, NULL));
}

static void t_refuse_ymd_from_day_below_range(ctest_t *test) {
    int32_t year = 2026;
    uint8_t month = 6;
    uint8_t day = 10;
    CHECK(test, !rules_ymd_from_day(-1, &year, &month, &day));
    CHECK_EQ_I64(test, year, 2026);
    CHECK_EQ_U64(test, month, 6);
    CHECK_EQ_U64(test, day, 10);
}

static void t_refuse_ymd_from_day_above_range(ctest_t *test) {
    int32_t year = 2026;
    uint8_t month = 6;
    uint8_t day = 10;
    CHECK(test, !rules_ymd_from_day(84006, &year, &month, &day));
    CHECK_EQ_I64(test, year, 2026);
    CHECK_EQ_U64(test, month, 6);
    CHECK_EQ_U64(test, day, 10);
}

static void t_refuse_utc_to_local_null_zone(ctest_t *test) {
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(NULL, 0, &rules_refusal_time_local_slot.value));
    rules_refusal_time_local_guard(test);
}

static void t_refuse_utc_to_local_null_answer(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(0);
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(&zone, 0, NULL));
    rules_refusal_time_local_guard(test);
}

static void t_refuse_utc_to_local_invalid_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(&zone, 0, &rules_refusal_time_local_slot.value));
    rules_refusal_time_local_guard(test);
}

static void t_refuse_utc_to_local_add_overflow(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(3600);
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(&zone, INT64_MAX, &rules_refusal_time_local_slot.value));
    rules_refusal_time_local_guard(test);
    zone = rules_refusal_time_fixed_zone(-3600);
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(&zone, INT64_MIN, &rules_refusal_time_local_slot.value));
    rules_refusal_time_local_guard(test);
}

static void t_refuse_utc_to_local_below_range(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(0);
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(&zone, -1, &rules_refusal_time_local_slot.value));
    rules_refusal_time_local_guard(test);
}

static void t_refuse_utc_to_local_above_range(ctest_t *test) {
    rules_zone_set zone = rules_refusal_time_fixed_zone(0);
    int64_t beyond_utc = 84006;
    beyond_utc *= 86400;
    rules_refusal_time_local_begin();
    rules_refusal_time_local_mark();
    CHECK(test, !rules_utc_to_local(&zone, beyond_utc, &rules_refusal_time_local_slot.value));
    rules_refusal_time_local_guard(test);
}

CTEST_SUITE("rules_refusal_time",
            {"refuse_zone_valid_null", t_refuse_zone_valid_null},
            {"refuse_zone_valid_bad_offset", t_refuse_zone_valid_bad_offset},
            {"refuse_zone_valid_bad_dst_offset", t_refuse_zone_valid_bad_dst_offset},
            {"refuse_zone_valid_fixed_offsets_differ", t_refuse_zone_valid_fixed_offsets_differ},
            {"refuse_zone_valid_fixed_hour_nonzero", t_refuse_zone_valid_fixed_hour_nonzero},
            {"refuse_zone_valid_fixed_reserved_nonzero", t_refuse_zone_valid_fixed_reserved_nonzero},
            {"refuse_zone_valid_switch_bad_month", t_refuse_zone_valid_switch_bad_month},
            {"refuse_zone_valid_switch_bad_hour", t_refuse_zone_valid_switch_bad_hour},
            {"refuse_zone_valid_switch_end_reserved_nonzero",
             t_refuse_zone_valid_switch_end_reserved_nonzero},
            {"refuse_day_from_ymd_null_output", t_refuse_day_from_ymd_null_output},
            {"refuse_day_from_ymd_year_out_of_range", t_refuse_day_from_ymd_year_out_of_range},
            {"refuse_day_from_ymd_month_out_of_range", t_refuse_day_from_ymd_month_out_of_range},
            {"refuse_day_from_ymd_day_out_of_range", t_refuse_day_from_ymd_day_out_of_range},
            {"refuse_ymd_from_day_null_output", t_refuse_ymd_from_day_null_output},
            {"refuse_ymd_from_day_below_range", t_refuse_ymd_from_day_below_range},
            {"refuse_ymd_from_day_above_range", t_refuse_ymd_from_day_above_range},
            {"refuse_utc_to_local_null_zone", t_refuse_utc_to_local_null_zone},
            {"refuse_utc_to_local_null_answer", t_refuse_utc_to_local_null_answer},
            {"refuse_utc_to_local_invalid_zone", t_refuse_utc_to_local_invalid_zone},
            {"refuse_utc_to_local_add_overflow", t_refuse_utc_to_local_add_overflow},
            {"refuse_utc_to_local_below_range", t_refuse_utc_to_local_below_range},
            {"refuse_utc_to_local_above_range", t_refuse_utc_to_local_above_range})
