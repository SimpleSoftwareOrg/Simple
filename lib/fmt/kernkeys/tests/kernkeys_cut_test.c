#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/kernkeys/kernkeys.h"

typedef struct kernkeys_sample {
    const char *text;
    const char *key;
    uint64_t value;
} kernkeys_sample;

static const kernkeys_sample cut_values[] = {
    {"MemTotal:       16000000 kB\nMemFree:         1234567 kB\nHugePages_Total:      12\n", "MemTotal", 16000000},
    {"MemTotal:       16000000 kB\nMemFree:         1234567 kB\nHugePages_Total:      12\n", "MemFree", 1234567},
    {"MemTotal:       16000000 kB\nMemFree:         1234567 kB\nHugePages_Total:      12\n", "HugePages_Total", 12},
    {"usage_usec 987654321\nnr_periods 1200\nnr_throttled 340\n", "usage_usec", 987654321},
    {"usage_usec 987654321\nnr_periods 1200\nnr_throttled 340\n", "nr_throttled", 340},
};

static const char cut_pressure[] =
    "some avg10=1.50 avg60=0.75 avg300=0.10 total=123456789\n"
    "full avg10=0.00 avg60=0.00 avg300=0.00 total=4321\n";

static uint32_t kernkeys_cut_value(ctest_t *test, const kernkeys_sample *sample) {
    uint32_t found = 0;
    for (size_t length = 0; length <= strlen(sample->text); length++) {
        uint64_t value = 77;
        bool read = kernkeys_find((core_str_t){sample->text, length}, core_str_from_cstr(sample->key), &value);
        CHECK_EQ_U64(test, value, read ? sample->value : 77);
        found += read ? 1u : 0u;
    }
    return found;
}

static void kernkeys_cut_names(ctest_t *test) {
    static const uint32_t lines_left[] = {3, 2, 1, 3, 1};
    for (size_t index = 0; index < sizeof cut_values / sizeof cut_values[0]; index++) {
        CHECK_EQ_U64(test, kernkeys_cut_value(test, &cut_values[index]), lines_left[index]);
    }
}

static void kernkeys_cut_pressure(ctest_t *test) {
    size_t whole = sizeof cut_pressure - 1u;
    uint32_t found = 0;
    for (size_t length = 0; length <= whole; length++) {
        core_str_t text = {cut_pressure, length};
        uint64_t some = 77;
        uint64_t full = 77;
        bool some_read = kernkeys_pressure(text, core_str_from_cstr("some"), &some);
        bool full_read = kernkeys_pressure(text, core_str_from_cstr("full"), &full);
        CHECK_EQ_U64(test, some, some_read ? 123456789 : 77);
        CHECK_EQ_U64(test, full, full_read ? 4321 : 77);
        found += (some_read ? 1u : 0u) + (full_read ? 1u : 0u);
    }
    CHECK_EQ_U64(test, found, 3);
}

static void kernkeys_cut_limit(ctest_t *test) {
    static const char *const texts[] = {"400000 100000\n", "max 100000\n", "3221225472\n", "max\n"};
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        size_t whole = strlen(texts[index]);
        for (size_t length = 0; length <= whole; length++) {
            kernlimit limit = {77, 78, false};
            CHECK_EQ_U64(test, kernkeys_limit((core_str_t){texts[index], length}, &limit), length == whole);
            CHECK(test, length == whole || (limit.amount == 77u && limit.period_us == 78u && !limit.none));
        }
    }
}

static void kernkeys_cut_cpus(ctest_t *test) {
    static const char text[] = "0-15,18,20-31\n";
    size_t whole = sizeof text - 1u;
    for (size_t length = 0; length <= whole; length++) {
        kerncpus set = {.count = 77};
        CHECK_EQ_U64(test, kernkeys_cpus((core_str_t){text, length}, &set), length == whole);
        CHECK_EQ_U64(test, set.count, length == whole ? 29 : 77);
    }
}

static void kernkeys_cut_own_group(ctest_t *test) {
    static const char text[] = "1:name=old:/other\n0::/work.slice/box-12.scope\n";
    size_t whole = sizeof text - 1u;
    for (size_t length = 0; length <= whole; length++) {
        core_str_t path = {NULL, 0};
        CHECK_EQ_U64(test, kernkeys_own_group((core_str_t){text, length}, &path), length == whole);
        CHECK_EQ_U64(test, path.len, length == whole ? strlen("/work.slice/box-12.scope") : 0);
    }
}

CTEST_SUITE(
    "kernkeys_cut",
    {"names", kernkeys_cut_names},
    {"pressure", kernkeys_cut_pressure},
    {"limit", kernkeys_cut_limit},
    {"cpus", kernkeys_cut_cpus},
    {"own_group", kernkeys_cut_own_group})
