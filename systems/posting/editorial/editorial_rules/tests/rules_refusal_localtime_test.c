#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_localtime_box {
    uint64_t lead;
    rules_utc_match value;
    unsigned char tail[16];
} rules_refusal_localtime_box;

static rules_refusal_localtime_box rules_refusal_localtime_slot;
static const unsigned char rules_refusal_localtime_tail[16] = "rules-ltime-tail";

static void rules_refusal_localtime_begin(void) {
    memset(&rules_refusal_localtime_slot, 0xA5, sizeof rules_refusal_localtime_slot);
    rules_refusal_localtime_slot.lead = 0x707080809090A0A0ULL;
    memcpy(rules_refusal_localtime_slot.tail, rules_refusal_localtime_tail,
           sizeof rules_refusal_localtime_slot.tail);
}

static void rules_refusal_localtime_edges(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_localtime_slot.lead, 0x707080809090A0A0ULL);
    CHECK_EQ_MEM(test, rules_refusal_localtime_slot.tail, sizeof rules_refusal_localtime_slot.tail,
                 rules_refusal_localtime_tail, sizeof rules_refusal_localtime_tail);
}

static rules_zone_set rules_refusal_localtime_fixed_zone(int32_t offset_s) {
    rules_zone_set zone = {.std_offset_s = offset_s, .dst_offset_s = offset_s};
    return zone;
}

static void rules_refusal_localtime_expect_invalid(ctest_t *test, const rules_zone_set *zone,
                                                   const rules_local_time *local) {
    rules_refusal_localtime_begin();
    CHECK_EQ_U64(test, rules_local_to_utc(zone, local, &rules_refusal_localtime_slot.value),
                 RULES_TIME_INVALID);
    CHECK_EQ_U64(test, rules_refusal_localtime_slot.value.kind, RULES_TIME_INVALID);
    CHECK_EQ_I64(test, rules_refusal_localtime_slot.value.utc, 0);
    CHECK_EQ_I64(test, rules_refusal_localtime_slot.value.alt_utc, 0);
    CHECK_EQ_I64(test, rules_refusal_localtime_slot.value.offset_s, 0);
    rules_refusal_localtime_edges(test);
}

static void t_refuse_local_to_utc_null_answer(ctest_t *test) {
    rules_zone_set zone = rules_refusal_localtime_fixed_zone(0);
    rules_local_time local = {.year = 2026, .month = 6, .day = 10, .hour = 12};
    CHECK_EQ_U64(test, rules_local_to_utc(&zone, &local, NULL), RULES_TIME_INVALID);
}

static void t_refuse_local_to_utc_null_zone(ctest_t *test) {
    rules_local_time local = {.year = 2026, .month = 6, .day = 10, .hour = 12};
    rules_refusal_localtime_expect_invalid(test, NULL, &local);
}

static void t_refuse_local_to_utc_invalid_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    rules_local_time local = {.year = 2026, .month = 6, .day = 10, .hour = 12};
    rules_refusal_localtime_expect_invalid(test, &zone, &local);
}

static void t_refuse_local_to_utc_null_local(ctest_t *test) {
    rules_zone_set zone = rules_refusal_localtime_fixed_zone(0);
    rules_refusal_localtime_expect_invalid(test, &zone, NULL);
}

static void t_refuse_local_to_utc_bad_hour(ctest_t *test) {
    rules_zone_set zone = rules_refusal_localtime_fixed_zone(0);
    rules_local_time local = {.year = 2026, .month = 6, .day = 10, .hour = 24};
    rules_refusal_localtime_expect_invalid(test, &zone, &local);
}

static void t_refuse_local_to_utc_bad_minute(ctest_t *test) {
    rules_zone_set zone = rules_refusal_localtime_fixed_zone(0);
    rules_local_time local = {.year = 2026, .month = 6, .day = 10, .hour = 12, .minute = 60};
    rules_refusal_localtime_expect_invalid(test, &zone, &local);
}

static void t_refuse_local_to_utc_bad_second(ctest_t *test) {
    rules_zone_set zone = rules_refusal_localtime_fixed_zone(0);
    rules_local_time local = {.year = 2026, .month = 6, .day = 10, .hour = 12, .second = 60};
    rules_refusal_localtime_expect_invalid(test, &zone, &local);
}

static void t_refuse_local_to_utc_bad_date(ctest_t *test) {
    rules_zone_set zone = rules_refusal_localtime_fixed_zone(0);
    rules_local_time local = {.year = 2026, .month = 6, .day = 32, .hour = 12};
    rules_refusal_localtime_expect_invalid(test, &zone, &local);
}

CTEST_SUITE("rules_refusal_localtime",
            {"refuse_local_to_utc_null_answer", t_refuse_local_to_utc_null_answer},
            {"refuse_local_to_utc_null_zone", t_refuse_local_to_utc_null_zone},
            {"refuse_local_to_utc_invalid_zone", t_refuse_local_to_utc_invalid_zone},
            {"refuse_local_to_utc_null_local", t_refuse_local_to_utc_null_local},
            {"refuse_local_to_utc_bad_hour", t_refuse_local_to_utc_bad_hour},
            {"refuse_local_to_utc_bad_minute", t_refuse_local_to_utc_bad_minute},
            {"refuse_local_to_utc_bad_second", t_refuse_local_to_utc_bad_second},
            {"refuse_local_to_utc_bad_date", t_refuse_local_to_utc_bad_date})
