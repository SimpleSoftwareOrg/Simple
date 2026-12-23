#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

static void t_every_zone_field_reaches_the_setting(ctest_t *test) {
    rules_zone_set zone = {3600, 7200, {3, 4, {0}}, {10, 5, {0}}};
    posting_zone_setting setting = rules_zone_setting(&zone);
    CHECK_EQ_I64(test, setting.std_offset_s, 3600);
    CHECK_EQ_I64(test, setting.dst_offset_s, 7200);
    CHECK_EQ_U64(test, setting.dst_start_month, 3);
    CHECK_EQ_U64(test, setting.dst_start_hour_utc, 4);
    CHECK_EQ_U64(test, setting.dst_end_month, 10);
    CHECK_EQ_U64(test, setting.dst_end_hour_utc, 5);
    CHECK_EQ_U64(test, setting.reserved[0], 0);
    CHECK_EQ_U64(test, setting.reserved[1], 0);
    CHECK_EQ_U64(test, setting.reserved[2], 0);
    CHECK_EQ_U64(test, setting.reserved[3], 0);
}

static void t_reserved_switch_bytes_still_refuse_a_zone(ctest_t *test) {
    rules_zone_set zone = {3600, 7200, {3, 4, {0}}, {10, 5, {0}}};
    CHECK(test, rules_zone_valid(&zone));
    zone.dst_start.reserved[1] = 1;
    CHECK(test, !rules_zone_valid(&zone));
    zone.dst_start.reserved[1] = 0;
    zone.dst_end.reserved[0] = 1;
    CHECK(test, !rules_zone_valid(&zone));
}

CTEST_SUITE("rules_zone_setting",
            {"every_zone_field_reaches_the_setting", t_every_zone_field_reaches_the_setting},
            {"reserved_switch_bytes_still_refuse_a_zone", t_reserved_switch_bytes_still_refuse_a_zone})
