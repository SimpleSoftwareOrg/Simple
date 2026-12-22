#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static void t_every_field_of_the_entry_reaches_the_setting(ctest_t *test) {
    editorial_rule_zone_set zone = {3600, 7200, 3, 4, 10, 5, {6, 7, 8, 9}};
    posting_zone_setting setting = pc_zone_setting(&zone);
    CHECK_EQ_I64(test, setting.std_offset_s, 3600);
    CHECK_EQ_I64(test, setting.dst_offset_s, 7200);
    CHECK_EQ_U64(test, setting.dst_start_month, 3);
    CHECK_EQ_U64(test, setting.dst_start_hour_utc, 4);
    CHECK_EQ_U64(test, setting.dst_end_month, 10);
    CHECK_EQ_U64(test, setting.dst_end_hour_utc, 5);
    CHECK_EQ_U64(test, setting.reserved[0], 6);
    CHECK_EQ_U64(test, setting.reserved[1], 7);
    CHECK_EQ_U64(test, setting.reserved[2], 8);
    CHECK_EQ_U64(test, setting.reserved[3], 9);
}

static void t_no_entry_is_the_setting_of_utc(ctest_t *test) {
    posting_zone_setting setting = pc_zone_setting(NULL);
    CHECK(test, posting_zone_valid(&setting));
    CHECK_EQ_I64(test, posting_zone_offset_s(&setting, 1774746000), 0);
}

CTEST_SUITE("posting_content_zone",
            {"every_field_of_the_entry_reaches_the_setting", t_every_field_of_the_entry_reaches_the_setting},
            {"no_entry_is_the_setting_of_utc", t_no_entry_is_the_setting_of_utc})
