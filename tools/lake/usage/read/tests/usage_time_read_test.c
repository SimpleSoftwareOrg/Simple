#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/read/usage_read.h"

typedef struct time_row {
    const char *text;
    int64_t time_ms;
} time_row;

static bool reads(const char *text, int64_t *time_ms) {
    return usage_time_read(core_str_from_cstr(text), time_ms);
}

static void t_known_times_are_exact(ctest_t *test) {
    static const time_row rows[] = {
        {"1970-01-01T00:00:00.000Z", 0},
        {"2023-11-14T22:13:20.000Z", 1700000000000},
        {"2024-02-29T12:00:00.001Z", 1709208000001},
        {"2024-03-01T00:00:00.000Z", 1709251200000},
        {"2025-12-31T23:59:59.999Z", 1767225599999},
        {"2026-01-01T00:00:00.000Z", 1767225600000},
        {"2026-01-02T03:04:05.678Z", 1767323045678},
    };
    uint32_t index;
    for (index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        int64_t time_ms = -1;
        CHECK(test, reads(rows[index].text, &time_ms));
        CHECK_EQ_I64(test, time_ms, rows[index].time_ms);
    }
}

static void t_a_wrong_time_is_refused(ctest_t *test) {
    static const char *const wrong[] = {
        "",
        "2026-01-02T03:04:05.678",
        "2026-01-02T03:04:05.6789",
        "2026-01-02T03:04:05.67Z",
        "2026-01-02T03:04:05.6789Z",
        "2026-13-02T03:04:05.678Z",
        "2026-00-02T03:04:05.678Z",
        "2026-02-30T03:04:05.678Z",
        "2026-02-29T03:04:05.678Z",
        "2026-01-02T24:04:05.678Z",
        "2026-01-02T03:60:05.678Z",
        "2026-01-02T03:04:60.678Z",
        "2026-01-02 03:04:05.678Z",
        "2026-01-02T03-04:05.678Z",
        "2026-01-02T03:04-05.678Z",
        "2026-01-02T03:04:05,678Z",
        "2026-01-02T+3:04:05.678Z",
        "2026-01-02T03:04:05.-78Z",
        "2026-01-02T03:04:05.678z",
    };
    uint32_t index;
    for (index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        int64_t time_ms = -1;
        CHECK(test, !reads(wrong[index], &time_ms));
        CHECK_EQ_I64(test, time_ms, -1);
    }
}

CTEST_SUITE("usage_time_read", {"known_times_are_exact", t_known_times_are_exact},
            {"a_wrong_time_is_refused", t_a_wrong_time_is_refused})
