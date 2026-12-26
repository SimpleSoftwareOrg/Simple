#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/mod/explore/catalog/explore_stories.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"

enum { STORIES = 19, SHOWN = 80 };

static explore_kit_record record;
static char room[EXPLORE_KIT_LINE];
static char shown[SHOWN];

static bool is_record(core_str_t line) {
    size_t first = core_str_starts_with(line, core_str_from_cstr("x")) ? 1 : 0;
    return line.len > first && line.ptr[first] >= '0' && line.ptr[first] <= '9';
}

static void expect(ctest_t *test, core_str_t line, bool holds) {
    size_t length = line.len < SHOWN - 1 ? line.len : SHOWN - 1;
    memset(shown, 0, sizeof shown);
    if (!holds) memcpy(shown, line.ptr, length);
    CHECK_EQ_STR(test, shown, "");
}

static void read_block(ctest_t *test, core_str_t written, uint64_t *before, uint32_t counts[EXPLORE_KIT_ENTRIES]) {
    core_str_t block;
    size_t many = explore_kit_repeats(written, &block);
    CHECK(test, many > 0);
    for (size_t place = 0; place < many; place++) {
        core_str_t line = block;
        bool read = explore_kit_expand(block, place, room, &line) && explore_kit_read(line, &record);
        expect(test, line, read && explore_kit_is_valid(&record) && explore_kit_is_sound(&record) && record.number > *before);
        *before = record.number;
        if (read) counts[record.entry]++;
    }
}

static void t_every_record_of_the_stories_passes_layout_values_and_rules(ctest_t *test) {
    static const uint32_t wanted[EXPLORE_KIT_ENTRIES] = {434, 5, 5, 289, 283, 16, 1, 11, 13, 15, 4, 422, 7, 6, 11, 10, 13, 1};
    uint32_t counts[EXPLORE_KIT_ENTRIES] = {0};
    uint32_t stories = 0;
    uint64_t before = 0;
    core_str_t line;
    core_str_t rest = {(const char *)explore_stories, explore_stories_len};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_starts_with(line, core_str_from_cstr("## "))) stories++;
        if (core_str_starts_with(line, core_str_from_cstr("## 19."))) before = 0;
        if (is_record(line)) read_block(test, line, &before, counts);
    }
    CHECK_EQ_U64(test, rest.len, 0);
    CHECK_EQ_U64(test, stories, STORIES);
    for (size_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) CHECK_EQ_U64(test, counts[index], wanted[index]);
}

static void t_a_line_becomes_these_bytes(ctest_t *test) {
    static const unsigned char want[] = {5, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0x16, 0x9F, 7, 0, 1, 0, 1, 0, 0, 0, 0, 0,
                                         56, 0, 0, 0, 0, 0, 0, 0, 0x90, 1, 0, 0, 3, 0, 1, 1};
    core_str_t line = core_str_from_cstr("82 judged version=5 target=2 node=1 hour=499478 count=1 | 56.3.1.1.400");
    CHECK(test, explore_kit_read(line, &record));
    CHECK_EQ_U64(test, record.number, 82);
    CHECK_EQ_MEM(test, record.bytes, record.length, want, sizeof want);
}

static void t_a_block_becomes_its_lines(ctest_t *test) {
    core_str_t block;
    core_str_t line;
    CHECK_EQ_U64(test, explore_kit_repeats(core_str_from_cstr("x64 380 checked find=3## node=(7+#)"), &block), 64);
    CHECK(test, explore_kit_expand(block, 5, room, &line));
    CHECK(test, core_str_eq(line, core_str_from_cstr("385 checked find=305 node=12")));
    CHECK(test, explore_kit_expand(block, 63, room, &line));
    CHECK(test, core_str_eq(line, core_str_from_cstr("443 checked find=363 node=70")));
}

static void t_a_wrong_line_is_no_record(ctest_t *test) {
    static const char *const lines[] = {
        "switched person=1",         "10 switch person=1",       "10 switched people=1",      "10 switched person",
        "10 switched person=1x",     "10 switched is_on=256",       "50 found app_digest=5",     "20 target name_bytes=4",
        "20 target name_bytes=4 | shops", "20 target name_bytes=4 | shop ; more", "40 judged count=1", "40 judged count=1 | 1.2.3.4",
        "40 judged count=1 | 1.0.1.1.1, 2.0.1.1.1", "40 judged count=1 | 1.0.1.1.1.1", "40 judged count=300",
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, !explore_kit_read(core_str_from_cstr(lines[index]), &record));
    }
}

CTEST_SUITE("explore_stories",
            {"every_record_of_the_stories_passes_layout_values_and_rules", t_every_record_of_the_stories_passes_layout_values_and_rules},
            {"a_line_becomes_these_bytes", t_a_line_becomes_these_bytes},
            {"a_block_becomes_its_lines", t_a_block_becomes_its_lines},
            {"a_wrong_line_is_no_record", t_a_wrong_line_is_no_record})
