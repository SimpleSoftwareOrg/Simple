#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "systems/factory_faults/fault/catalog/fault_stories.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

enum { STORIES = 18, SHOWN = 80 };

static fault_kit_record record;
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
    static const uint32_t wanted[FAULT_KIT_ENTRIES] = {93, 1, 46, 36, 37, 11, 14, 33, 12, 28, 4, 3, 12, 35, 7, 3};
    uint32_t counts[FAULT_KIT_ENTRIES] = {0};
    uint32_t stories = 0;
    uint64_t before = 0;
    core_str_t line;
    core_str_t rest = {(const char *)fault_stories, fault_stories_len};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_starts_with(line, core_str_from_cstr("## "))) stories++;
        if (!is_record(line)) continue;
        bool read = fault_kit_read(line, &record);
        expect(test, line, read && fault_kit_is_valid(&record) && fault_kit_is_sound(&record) && record.number > before);
        before = record.number;
        if (read) counts[record.entry]++;
    }
    CHECK_EQ_U64(test, rest.len, 0);
    CHECK_EQ_U64(test, stories, STORIES);
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) CHECK_EQ_U64(test, counts[index], wanted[index]);
}

static void t_a_line_becomes_these_bytes(ctest_t *test) {
    static const unsigned char want[sizeof(fault_work_undone)] = {0xE6, 3, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 16};
    CHECK(test, fault_kit_read(core_str_from_cstr("1034 work_undone item=998/2 undone_why=16"), &record));
    CHECK_EQ_U64(test, record.number, 1034);
    CHECK_EQ_MEM(test, record.bytes, record.length, want, sizeof want);
}

static void t_a_wrong_line_is_no_record(ctest_t *test) {
    static const char *const lines[] = {
        "work_undone item=900",
        "1034 work_done item=900",
        "1034 work_undone thing=900",
        "1034 work_undone item",
        "1034 work_undone item=90x",
        "1034 work_undone item=900/x",
        "1034 work_undone undone_why=256",
        "1034 work_undone item=900 | a text",
        "1010 kinded name_bytes=4 | five5",
        "1010 kinded name_bytes=4",
        "1010 kinded tree=a1",
        "1330 excused until_us=hx",
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, !fault_kit_read(core_str_from_cstr(lines[index]), &record));
    }
}

CTEST_SUITE("fault_stories",
            {"every_record_of_the_stories_passes_layout_values_and_rules", t_every_record_of_the_stories_passes_layout_values_and_rules},
            {"a_line_becomes_these_bytes", t_a_line_becomes_these_bytes},
            {"a_wrong_line_is_no_record", t_a_wrong_line_is_no_record})
