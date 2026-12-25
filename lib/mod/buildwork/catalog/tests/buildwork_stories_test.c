#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/mod/buildwork/catalog/buildwork_stories.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

enum { STORIES = 18, SHOWN = 80 };

static buildwork_kit_record record;
static char shown[SHOWN];

static bool is_record(core_str_t line) {
    return line.len > 0 && line.ptr[0] >= '0' && line.ptr[0] <= '9';
}

static void expect(ctest_t *test, core_str_t line, bool holds) {
    size_t length = line.len < SHOWN - 1 ? line.len : SHOWN - 1;
    memset(shown, 0, sizeof shown);
    if (!holds) memcpy(shown, line.ptr, length);
    CHECK_EQ_STR(test, shown, "");
}

static void t_every_record_of_the_stories_passes_layout_values_and_rules(ctest_t *test) {
    static const uint32_t wanted[BUILDWORK_KIT_ENTRIES] = {113, 4, 6, 96, 9, 34, 7, 3, 9, 11, 84, 34};
    uint32_t counts[BUILDWORK_KIT_ENTRIES] = {0};
    uint32_t stories = 0;
    uint64_t before = 0;
    core_str_t line;
    core_str_t rest = {(const char *)buildwork_stories, buildwork_stories_len};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_starts_with(line, core_str_from_cstr("## "))) stories++;
        if (!is_record(line)) continue;
        bool read = buildwork_kit_read(line, &record);
        expect(test, line, read && buildwork_kit_is_valid(&record) && buildwork_kit_is_sound(&record) && record.number > before);
        before = record.number;
        if (read) counts[record.entry]++;
    }
    CHECK_EQ_U64(test, rest.len, 0);
    CHECK_EQ_U64(test, stories, STORIES);
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) CHECK_EQ_U64(test, counts[index], wanted[index]);
}

static void t_a_line_becomes_these_bytes(ctest_t *test) {
    static const unsigned char want[BUILDWORK_TOLD_BYTES] = {0xF2, 3, 0, 0, 0, 0, 0, 0, 0x4C, 4, 0, 0, 0, 0, 0, 0, 0x14, 5, 0, 0,
                                                             0,    0, 0, 0, 1, 0, 0, 0, 0,    0, 0, 0, 1, 2};
    CHECK(test, buildwork_kit_read(core_str_from_cstr("1310 told workspace=1010 call=1100 about=1300 edit=1 what=1 said=2"), &record));
    CHECK_EQ_U64(test, record.number, 1310);
    CHECK_EQ_MEM(test, record.bytes, record.length, want, sizeof want);
}

static void t_a_wrong_line_is_no_record(ctest_t *test) {
    static const char *const lines[] = {
        "told workspace=1010",         "1310 telled workspace=1010",         "1310 told workplace=1010", "1310 told workspace",
        "1310 told workspace=10x",     "1310 returned answer=5",             "1310 told what=green",     "1310 told workspace=1010 | x_test/1",
        "1310 answered reds=1",        "1310 answered reds=1 | a/1 , b/1",   "1310 answered reds=2 | <257>",
        "1310 answered reds=1 | a/1/1/1/1", "1310 told what=256", "1310 answered reds=2 | <3>",
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, !buildwork_kit_read(core_str_from_cstr(lines[index]), &record));
    }
}

CTEST_SUITE("buildwork_stories",
            {"every_record_of_the_stories_passes_layout_values_and_rules", t_every_record_of_the_stories_passes_layout_values_and_rules},
            {"a_line_becomes_these_bytes", t_a_line_becomes_these_bytes},
            {"a_wrong_line_is_no_record", t_a_wrong_line_is_no_record})
