#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static bool local_is(const char *literal, int64_t expected) {
    int64_t utc = 0;
    return icash_parse_receipts_local_utc(text(literal), &utc) && utc == expected;
}

static bool local_refused(const char *literal) {
    int64_t utc = 77;
    return !icash_parse_receipts_local_utc(text(literal), &utc) && utc == 77;
}

static void t_local_time_reads_winter_and_summer_wall_time(ctest_t *test) {
    CHECK(test, local_is("2025-12-05 22:00:00", 1764964800));
    CHECK(test, local_is("2025-07-01 23:00:00", 1751400000));
    CHECK(test, local_is("2025-12-05 00:00:00", 1764885600));
}

static void t_local_time_follows_eutime_on_the_skipped_and_repeated_hour(ctest_t *test) {
    CHECK(test, local_is("2025-03-30 03:00:00", 1743296400));
    CHECK(test, local_is("2025-03-30 03:30:00", 1743298200));
    CHECK(test, local_is("2025-03-30 04:00:00", 1743296400));
    CHECK(test, local_is("2025-10-26 03:30:00", 1761438600));
    CHECK(test, local_is("2025-10-26 04:30:00", 1761445800));
}

static void t_local_time_refuses_no_time_and_bad_text(ctest_t *test) {
    static const char *const bad[] = {
        "0000-00-00 00:00:00", "",
        "2025-12-05 24:00:00", "2025-12-05 22:60:00",
        "2025-12-05 22:00:60", "2025-02-29 10:00:00",
        "2025-12-05T22:00:00", "2025-12-05 22:00",
        "2025-12-05 22:00:000", "2025-12-05 2a:00:00",
    };
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, local_refused(bad[index]));
}

static void t_clamp_keeps_a_value_in_32_bits(ctest_t *test) {
    CHECK_EQ_I64(test, icash_parse_receipts_clamp(INT64_MAX), INT32_MAX);
    CHECK_EQ_I64(test, icash_parse_receipts_clamp(INT64_MIN), INT32_MIN);
    CHECK_EQ_I64(test, icash_parse_receipts_clamp(-5), -5);
}

CTEST_SUITE("icash_parse_receipts_text",
            {"local_time_reads_winter_and_summer_wall_time", t_local_time_reads_winter_and_summer_wall_time},
            {"local_time_follows_eutime_on_the_skipped_and_repeated_hour",
             t_local_time_follows_eutime_on_the_skipped_and_repeated_hour},
            {"local_time_refuses_no_time_and_bad_text", t_local_time_refuses_no_time_and_bad_text},
            {"clamp_keeps_a_value_in_32_bits", t_clamp_keeps_a_value_in_32_bits})
