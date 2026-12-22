#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/steps/steps.h"
#include "systems/factory_work/run/steps/steps_source.h"

enum { RANGES_MOST = 63, LINE_BYTES = 80 };

typedef struct steps_range {
    uint32_t first;
    uint32_t last;
} steps_range;

static steps_range ranges[RANGES_MOST];
static uint32_t range_count;

static bool name_ends(const char *line, const char *suffix) {
    const char *equals = strstr(line, " = ");
    size_t len = strlen(suffix);
    return equals != NULL && (size_t)(equals - line) >= len && memcmp(equals - len, suffix, len) == 0;
}

static uint32_t value_of(const char *line) {
    const char *digit = strstr(line, " = ");
    uint32_t value = 0;
    for (digit = digit == NULL ? "" : digit + 3; *digit >= '0' && *digit <= '9'; digit++) {
        value = value * 10u + (uint32_t)(*digit - '0');
    }
    return value;
}

static void take_line(const char *line) {
    if (strncmp(line, "    STEPS_", 10u) != 0 || range_count >= RANGES_MOST) return;
    if (name_ends(line, "_LAST") && range_count > 0u) {
        ranges[range_count - 1u].last = value_of(line);
        return;
    }
    ranges[range_count] = (steps_range){.first = value_of(line), .last = value_of(line)};
    range_count++;
}

static void read_ranges(void) {
    static char line[LINE_BYTES];
    size_t used = 0;
    range_count = 0;
    for (size_t index = 0; index < steps_source_len; index++) {
        if (steps_source[index] != '\n') {
            if (used + 1u < sizeof line) line[used++] = (char)steps_source[index];
            continue;
        }
        line[used] = 0;
        take_line(line);
        used = 0;
    }
}

static bool apart(const steps_range *one, const steps_range *other) {
    return one->last < other->first || other->last < one->first;
}

static void t_the_source_is_read_whole(ctest_t *test) {
    read_ranges();
    CHECK_EQ_U64(test, ranges[0].first, STEPS_CLONE_FIRST);
    CHECK_EQ_U64(test, ranges[0].last, STEPS_CLONE_LAST);
    CHECK_EQ_U64(test, ranges[range_count - 1u].last, STEPS_DISCARD_LAST);
    CHECK(test, range_count >= 10u);
}

static void t_no_two_ranges_overlap(ctest_t *test) {
    read_ranges();
    for (uint32_t one = 0; one < range_count; one++) {
        CHECK(test, ranges[one].first >= 1u && ranges[one].first <= ranges[one].last);
        CHECK(test, ranges[one].last <= STEPS_FIELD_MAX);
        for (uint32_t other = one + 1u; other < range_count; other++) CHECK(test, apart(&ranges[one], &ranges[other]));
    }
}

CTEST_SUITE("steps_ranges",
            {"the_source_is_read_whole", t_the_source_is_read_whole},
            {"no_two_ranges_overlap", t_no_two_ranges_overlap})
