#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/tests/landing_fold.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"
#include "lib/mod/landing/catalog/tests/landing_outside.h"

enum { LINE_ROOM = 256, WORK_ROOM = 64 };

typedef struct moment {
    uint32_t story;
    uint32_t landing;
    const char *changes;
} moment;

static landing_outside seen;
static landing_fold whole;
static landing_fold copy;

static const ev_entry *entry_of(const landing_kit_line *line) {
    return landing_library.entries[line->entry];
}

static bool is_landing(const landing_kit_line *line, const ev_entry *entry, uint32_t landing) {
    uint32_t found = 0;
    if (line->kind != LANDING_KIT_RECORD || entry_of(line) != entry) return false;
    uint32_t place = entry == &landing_good_entry ? (uint32_t)offsetof(landing_good, landing) : (uint32_t)offsetof(landing_landed, landing);
    memcpy(&found, line->payload.bytes + place, sizeof found);
    return found == landing;
}

static uint32_t see_until(const ev_entry *entry, const moment *until) {
    const landing_kit_log *log = landing_kit_stories();
    landing_outside_begin(&seen);
    for (uint32_t index = 0; index < log->count; index++) {
        const landing_kit_line *line = &log->lines[index];
        if (line->kind != LANDING_KIT_RECORD) continue;
        landing_outside_record(&seen, entry_of(line), line->payload);
        if (line->story == until->story && is_landing(line, entry, until->landing)) return index;
    }
    return 0;
}

static void t_the_changes_of_a_landing_are_known_from_outside(ctest_t *test) {
    static const moment landings[] = {{5, 5, "5.1"}, {5, 6, "6.1"}, {14, 16, "20.1"}, {14, 18, "22.1 23.1"}, {18, 21, "26.1"}, {19, 23, "29.1"}};
    for (size_t index = 0; index < sizeof landings / sizeof landings[0]; index++) {
        char room[WORK_ROOM];
        core_buf_t changes;
        CHECK(test, core_buf_init(&changes, room, sizeof room));
        CHECK(test, see_until(&landing_landed_entry, &landings[index]) != 0);
        landing_outside_landing(&seen, landings[index].landing, &changes);
        CHECK_EQ_STR(test, core_buf_cstr(&changes), landings[index].changes);
    }
}

static void t_a_second_version_is_named_as_such(ctest_t *test) {
    static const char *const lines[] = {
        "1 opened to_commit=m5 to_tree=t5 from_commit=m4 from_tree=t4 question=q1 answer=a1 landing=5 before=4 build=1 changes=2 line=1 attempt=9 "
        "| 1.1.1/c1/7/3, 2.1.1/c2/8/1",
        "2 landed opened=1 commit=m5 tree=t5 landing=5 changes=2 attempt=9"};
    static landing_kit_record record;
    char room[WORK_ROOM];
    core_buf_t changes;
    landing_outside_begin(&seen);
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, landing_kit_read(core_str_from_cstr(lines[index]), &record));
        landing_outside_record(&seen, landing_library.entries[record.entry], (ev_bytes){.bytes = record.bytes, .len = record.length});
    }
    CHECK(test, core_buf_init(&changes, room, sizeof room));
    landing_outside_landing(&seen, 5, &changes);
    CHECK_EQ_STR(test, core_buf_cstr(&changes), "7.3 8.1");
}

static void t_the_changes_that_became_good_are_known_from_outside(ctest_t *test) {
    static const moment moves[] = {{2, 2, "1.1"}, {5, 6, "2.1 3.1 5.1 6.1"}, {8, 10, "7.1 9.1"}, {14, 18, ""}};
    for (size_t index = 0; index < sizeof moves / sizeof moves[0]; index++) {
        char room[WORK_ROOM];
        core_buf_t changes;
        CHECK(test, core_buf_init(&changes, room, sizeof room));
        CHECK(test, see_until(&landing_good_entry, &moves[index]) != 0);
        landing_outside_good(&seen, &changes);
        CHECK_EQ_STR(test, core_buf_cstr(&changes), moves[index].changes);
    }
}

static void t_a_doubt_is_known_from_good_alone(ctest_t *test) {
    static const uint32_t doubts[] = {1, 0};
    const landing_kit_log *log = landing_kit_stories();
    uint32_t count = 0;
    landing_outside_begin(&seen);
    for (uint32_t index = 0; index < log->count; index++) {
        const landing_kit_line *line = &log->lines[index];
        if (line->kind != LANDING_KIT_RECORD || entry_of(line) != &landing_good_entry) continue;
        landing_outside_record(&seen, entry_of(line), line->payload);
        if (line->story != 9) continue;
        CHECK(test, count < sizeof doubts / sizeof doubts[0]);
        CHECK_EQ_U64(test, seen.doubted, doubts[count % 2]);
        CHECK_EQ_U64(test, seen.good, 10);
        count++;
    }
    CHECK_EQ_U64(test, count, 2);
}

static void compare_lines(ctest_t *test) {
    static char here_room[LINE_ROOM];
    static char there_room[LINE_ROOM];
    core_buf_t here;
    core_buf_t there;
    CHECK(test, core_buf_init(&here, here_room, sizeof here_room) && core_buf_init(&there, there_room, sizeof there_room));
    CHECK(test, landing_fold_tell(&whole, core_str_from_cstr("line"), &here) && landing_fold_tell(&copy, core_str_from_cstr("line"), &there));
    CHECK_EQ_STR(test, core_buf_cstr(&there), core_buf_cstr(&here));
}

static void t_a_copy_of_the_line_is_the_line(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    landing_fold_begin(&whole);
    landing_fold_begin(&copy);
    for (uint32_t index = 0; index < log->count; index++) {
        const landing_kit_line *line = &log->lines[index];
        if (line->kind == LANDING_KIT_EMPTY) landing_fold_begin(&whole);
        if (line->kind == LANDING_KIT_EMPTY) landing_fold_begin(&copy);
        if (line->kind != LANDING_KIT_RECORD) continue;
        landing_fold_record(&whole, line->number, entry_of(line), line->payload);
        if (landing_kit_crosses(entry_of(line))) landing_fold_record(&copy, line->number, entry_of(line), line->payload);
        compare_lines(test);
    }
}

CTEST_SUITE("landing_reader",
            {"the_changes_of_a_landing_are_known_from_outside", t_the_changes_of_a_landing_are_known_from_outside},
            {"a_second_version_is_named_as_such", t_a_second_version_is_named_as_such},
            {"the_changes_that_became_good_are_known_from_outside", t_the_changes_that_became_good_are_known_from_outside},
            {"a_doubt_is_known_from_good_alone", t_a_doubt_is_known_from_good_alone},
            {"a_copy_of_the_line_is_the_line", t_a_copy_of_the_line_is_the_line})
