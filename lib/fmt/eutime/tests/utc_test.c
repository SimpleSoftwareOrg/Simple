#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

static const int64_t untouched = 777;

static int64_t utc_of(const char *text) {
    int64_t utc = untouched;
    return eutime_utc_read(core_str_from_cstr(text), &utc) ? utc : -untouched;
}

static void t_a_text_gives_its_second(ctest_t *t) {
    CHECK_EQ_I64(t, utc_of("1970-01-01T00:00:00Z"), 0);
    CHECK_EQ_I64(t, utc_of("2024-02-29T23:59:59Z"), 1709251199);
    CHECK_EQ_I64(t, utc_of("2199-12-31T23:59:59Z"), 7258118399);
    CHECK_EQ_I64(t, utc_of("1970-01-01T00:00:00+01:00"), -3600);
}

static void t_the_zone_may_have_a_colon(ctest_t *t) {
    CHECK_EQ_I64(t, utc_of("2024-01-01T00:00:00-05:30"), 1704087000);
    CHECK_EQ_I64(t, utc_of("2024-01-01T00:00:00-0530"), 1704087000);
    CHECK_EQ_I64(t, utc_of("2024-01-01T00:00:00+23:59"), 1703980860);
    CHECK_EQ_I64(t, utc_of("2024-01-01T00:00:00+2359"), 1703980860);
}

static void t_every_other_text_is_refused(ctest_t *t) {
    static const char *const others[] = {
        "", "2024-01-01T00:00:00", "2024-01-01 00:00:00Z", "2024-01-01t00:00:00Z", "2024-01-01T00:00:00z", "2024-01-01T00:00:00Z ",
        "1969-12-31T23:59:59Z", "2200-01-01T00:00:00Z", "2023-02-29T00:00:00Z", "2024-00-10T00:00:00Z", "2024-13-01T00:00:00Z",
        "2024-01-01T24:00:00Z", "2024-01-01T23:60:00Z", "2024-01-01T23:59:60Z", "2024-01-01T00:00:00+24:00", "2024-01-01T00:00:00+05:60",
        "2024-01-01T00:00:00+050", "2024-01-01T00:00:00+05:0", "2024-01-01T00:00:00+05.30", "2024-01-01T00:00:00 0530",
        "2024-01-01T00:00:00+05:300", "2024-01-01T00:00:00+x530", "2024-01-01T00:00:00+05:3x"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        int64_t utc = untouched;
        bool taken = eutime_utc_read(core_str_from_cstr(others[index]), &utc);
        CHECK_EQ_STR(t, taken || utc != untouched ? others[index] : "", "");
    }
}

static void t_nothing_to_read_or_write_is_refused(ctest_t *t) {
    int64_t utc = untouched;
    CHECK(t, !eutime_utc_read(core_str_from_cstr("1970-01-01T00:00:00Z"), NULL));
    CHECK(t, !eutime_utc_read((core_str_t){NULL, 20}, &utc));
    CHECK_EQ_I64(t, utc, untouched);
}

static void t_a_month_has_its_days(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_days_in_month(2026, 2), 28);
    CHECK_EQ_I64(t, eutime_days_in_month(2000, 2) + eutime_days_in_month(2024, 2), 58);
    CHECK_EQ_I64(t, eutime_days_in_month(2100, 2), 28);
    CHECK_EQ_I64(t, eutime_days_in_month(2026, 0) + eutime_days_in_month(2026, 13), 0);
}

CTEST_SUITE("eutime_utc",
    {"a_text_gives_its_second", t_a_text_gives_its_second},
    {"the_zone_may_have_a_colon", t_the_zone_may_have_a_colon},
    {"every_other_text_is_refused", t_every_other_text_is_refused},
    {"nothing_to_read_or_write_is_refused", t_nothing_to_read_or_write_is_refused},
    {"a_month_has_its_days", t_a_month_has_its_days})
