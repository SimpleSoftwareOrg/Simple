#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/disk/disk_pace.h"
#include "ctest/ctest.h"

static uint32_t pace_test_parse(const char *text) {
    if (text == NULL) {
        return disk_pace_parse_pressure(NULL, 0u);
    }
    return disk_pace_parse_pressure(text, strlen(text));
}

static uint64_t pace_test_rest(uint64_t worked, uint32_t pressure, uint64_t limit_ms, bool *stop) {
    disk_pace_t pace;
    uint64_t base_ms = 1000u;
    disk_pace_start(&pace, base_ms, limit_ms);
    disk_pace_set_pressure(&pace, base_ms, pressure);
    return disk_pace_rest(&pace, base_ms + worked, stop);
}

static void t_disk_pace_rests(ctest_t *test) {
    bool stop = true;
    CHECK_EQ_U64(test, pace_test_rest(19u, 0u, 10000u, &stop), 0u);
    CHECK(test, !stop);
    CHECK_EQ_U64(test, pace_test_rest(20u, 0u, 10000u, &stop), 20u);
    CHECK(test, !stop);
    CHECK_EQ_U64(test, pace_test_rest(20u, 20u, 10000u, &stop), 80u);
    CHECK(test, !stop);
    CHECK_EQ_U64(test, pace_test_rest(20u, 19u, 10000u, &stop), 20u);
    CHECK(test, !stop);
    CHECK_EQ_U64(test, pace_test_rest(900u, 50u, 10000u, &stop), 2000u);
    CHECK(test, !stop);
    CHECK_EQ_U64(test, pace_test_rest(900u, 50u, 950u, &stop), 50u);
    CHECK(test, !stop);
    CHECK_EQ_U64(test, pace_test_rest(1000u, 0u, 1000u, &stop), 0u);
    CHECK(test, stop);
}

static void t_disk_pace_pressure_text(ctest_t *test) {
    const char *usual =
        "some avg10=12.34 avg60=5.67 avg300=1.23 total=987654\n"
        "full avg10=0.00 avg60=0.00 avg300=0.00 total=123456\n";
    const char *zero_text =
        "some avg10=0.00 avg60=0.00 avg300=0.00 total=0\n"
        "full avg10=0.00 avg60=0.00 avg300=0.00 total=0\n";
    const char *high_text =
        "some avg10=99.99 avg60=10.00 avg300=1.00 total=99\n"
        "full avg10=1.00 avg60=0.00 avg300=0.00 total=1\n";
    const char *no_some = "full avg10=50.00 avg60=0.00 avg300=0.00 total=10\n";
    const char *over_hundred = "some avg10=100.01 avg60=0.00 avg300=0.00 total=1\n";
    const char *over_more = "some avg10=101.00 avg60=0.00 avg300=0.00 total=1\n";
    CHECK_EQ_U64(test, pace_test_parse(usual), 12u);
    CHECK_EQ_U64(test, pace_test_parse(zero_text), 0u);
    CHECK_EQ_U64(test, pace_test_parse(high_text), 99u);
    CHECK_EQ_U64(test, pace_test_parse(no_some), 0u);
    CHECK_EQ_U64(test, pace_test_parse("some avg10=42"), 0u);
    CHECK_EQ_U64(test, pace_test_parse("some avg10=42."), 0u);
    CHECK_EQ_U64(test, pace_test_parse("some avg10="), 0u);
    CHECK_EQ_U64(test, pace_test_parse(""), 0u);
    CHECK_EQ_U64(test, pace_test_parse(NULL), 0u);
    CHECK_EQ_U64(test, pace_test_parse(over_hundred), 0u);
    CHECK_EQ_U64(test, pace_test_parse(over_more), 0u);
}

static void t_disk_pace_pressure_refresh(ctest_t *test) {
    disk_pace_t pace;
    disk_pace_start(&pace, 500u, 10000u);
    CHECK(test, disk_pace_need_pressure(&pace, 500u));
    disk_pace_set_pressure(&pace, 500u, 25u);
    CHECK(test, !disk_pace_need_pressure(&pace, 1499u));
    CHECK(test, disk_pace_need_pressure(&pace, 1500u));
}

CTEST_SUITE("disk_pace",
            {"rests", t_disk_pace_rests},
            {"pressure_text", t_disk_pace_pressure_text},
            {"pressure_refresh", t_disk_pace_pressure_refresh})
