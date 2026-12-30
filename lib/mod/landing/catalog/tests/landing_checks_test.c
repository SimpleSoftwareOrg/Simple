#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/mod/landing/catalog/landing_sound_lines.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { LINE_ROOM = 640, STRAY = LANDING_ID_BYTES_LEAST + 5, NO_LENGTH_OF_AN_ID = 25, LISTS = 8 };

static char room[LINE_ROOM];
static core_buf_t text;
static landing_kit_record record;
static unsigned char tight[LANDING_KIT_BYTES];

static core_str_t word(const char *letters) {
    return core_str_from_cstr(letters);
}

static void put_changed(core_str_t base, core_str_t changes) {
    core_str_t fields;
    core_str_t rows;
    (void)core_str_split_once(base, word(" |"), &fields, &rows);
    core_buf_put_str(&text, fields);
    core_buf_put_str(&text, changes);
    if (rows.len == 0) return;
    core_buf_put_str(&text, word(" |"));
    core_buf_put_str(&text, rows);
}

static bool reads(char sign, core_str_t base, core_str_t rest) {
    if (!core_buf_init(&text, room, sizeof room)) return false;
    landing_kit_forget();
    core_buf_put_str(&text, word("1"));
    if (sign == '-') put_changed(base, rest);
    if (sign != '-') core_buf_put_str(&text, rest);
    return !core_buf_overflow(&text) && landing_kit_read(core_buf_str(&text), &record);
}

static bool is_sound(void) {
    return landing_kit_sound(record.entry, (ev_bytes){.bytes = record.bytes, .len = record.length});
}

static bool is_valid(void) {
    return landing_kit_valid(record.entry, (ev_bytes){.bytes = record.bytes, .len = record.length});
}

static void t_two_fields_of_a_record_fit_together(ctest_t *test) {
    core_str_t line;
    core_str_t base = {NULL, 0};
    core_str_t rest = {(const char *)landing_sound_lines, landing_sound_lines_len};
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        if (line.ptr[0] == '#') continue;
        core_str_t said = {line.ptr + 1, line.len - 1};
        if (line.ptr[0] == '+') base = said;
        const char *problem = reads(line.ptr[0], base, said) ? "" : "not read";
        CHECK_EQ_STR(test, problem, problem[0] == '\0' ? "" : core_buf_cstr(&text));
        bool right = is_sound() == (line.ptr[0] == '+') && (line.ptr[0] != '+' || is_valid());
        CHECK_EQ_STR(test, right ? "" : core_buf_cstr(&text), "");
    }
}

static const ev_field *field_named(const ev_entry *entry, const char *name) {
    for (uint32_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return &entry->fields[index];
    }
    return NULL;
}

static bool is_id(const char *name) {
    static const char *const names[] = {"commit", "tree", "on_commit", "ahead", "from_commit", "to_commit", "from_tree", "to_tree"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (strcmp(names[index], name) == 0) return true;
    }
    return false;
}

static bool is_set(uint32_t offset) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < LANDING_DIGEST_BYTES; index++) together |= record.bytes[offset + index];
    return together != 0;
}

static uint32_t check_ids(ctest_t *test, const ev_entry *entry, const ev_field *id_bytes) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (!is_id(field->name) || !is_set(field->offset)) continue;
        record.bytes[field->offset + STRAY] = 1;
        CHECK(test, !is_sound());
        record.bytes[id_bytes->offset] = LANDING_DIGEST_BYTES;
        CHECK(test, is_sound());
        record.bytes[id_bytes->offset] = LANDING_ID_BYTES_LEAST;
        record.bytes[field->offset + STRAY] = 0;
        found++;
    }
    return found;
}

static void t_an_id_is_as_long_as_the_record_says(ctest_t *test) {
    core_str_t line;
    core_str_t rest = {(const char *)landing_sound_lines, landing_sound_lines_len};
    uint32_t found = 0;
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        core_str_t said = {line.ptr + 1, line.len - 1};
        if (line.ptr[0] != '+' || !reads('+', said, said)) continue;
        const ev_entry *entry = landing_library.entries[record.entry];
        const ev_field *id_bytes = field_named(entry, "id_bytes");
        if (id_bytes == NULL) continue;
        found += check_ids(test, entry, id_bytes);
        record.bytes[id_bytes->offset] = NO_LENGTH_OF_AN_ID;
        CHECK(test, !is_sound());
    }
    CHECK(test, found > LANDING_KIT_ENTRIES);
}

static void t_the_id_in_a_row_is_as_long_too(ctest_t *test) {
    static const char *const lines[] = {" fit_wanted on_commit=c1 on_landing=4 changes=1 what=1 | c2/1/1",
                                        " opened to_commit=c2 to_tree=t2 from_commit=c1 from_tree=t1 question=q1 answer=a1 landing=5 before=4 build=1 "
                                        "changes=1 line=1 attempt=1 | 5.1.1/c2/1/1"};
    static const uint32_t places[] = {sizeof(landing_fit_wanted) + offsetof(landing_fit_row, commit),
                                      sizeof(landing_opened) + offsetof(landing_opened_row, commit)};
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, reads('+', word(lines[index]), word(lines[index])));
        CHECK(test, is_sound());
        record.bytes[places[index] + STRAY] = 1;
        CHECK(test, !is_sound());
    }
}

static bool cut_is_sound(uint32_t length) {
    unsigned char *start = tight + sizeof tight - length;
    memcpy(start, record.bytes, length);
    return landing_kit_sound(record.entry, (ev_bytes){.bytes = start, .len = length});
}

static void t_a_tail_that_is_cut_is_refused(ctest_t *test) {
    core_str_t line;
    core_str_t rest = {(const char *)landing_sound_lines, landing_sound_lines_len};
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        core_str_t said = {line.ptr + 1, line.len - 1};
        if (line.ptr[0] != '+' || !reads('+', said, said)) continue;
        const ev_entry *entry = landing_library.entries[record.entry];
        for (uint32_t length = 0; length < record.length; length++) CHECK(test, !cut_is_sound(length));
        if (entry->tail == EV_TAIL_NONE) continue;
        CHECK(test, !landing_kit_sound(record.entry, (ev_bytes){.bytes = record.bytes, .len = record.length + 1}));
    }
}

static void t_a_list_that_begins_behind_the_end_is_refused(ctest_t *test) {
    core_str_t line = word(" left change=1 version=1 landing=4 why=4 costs=1 name://lib/kite:kite_test paths:lib/kite/kite.c");
    CHECK(test, reads('+', line, line));
    for (uint32_t length = sizeof(landing_left); length < record.length; length++) CHECK(test, !cut_is_sound(length));
}

static bool is_list(const ev_field *field) {
    return strcmp(field->name, "folders_bytes") == 0 || strcmp(field->name, "paths_bytes") == 0;
}

static uint32_t check_lists(ctest_t *test, const ev_entry *entry) {
    uint32_t end = entry->fixed_bytes;
    uint32_t found = 0;
    for (uint32_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint16_t bytes = 0;
        if (field->role != EV_TAIL_PART) continue;
        memcpy(&bytes, record.bytes + field->offset, sizeof bytes);
        end += bytes;
        if (bytes == 0 || !is_list(field)) continue;
        record.bytes[end - 1] = 'x';
        CHECK(test, !is_sound());
        record.bytes[end - 1] = 0;
        CHECK(test, is_sound());
        found++;
    }
    return found;
}

static void t_a_list_ends_with_a_zero_byte(ctest_t *test) {
    core_str_t line;
    core_str_t rest = {(const char *)landing_sound_lines, landing_sound_lines_len};
    uint32_t found = 0;
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        core_str_t said = {line.ptr + 1, line.len - 1};
        if (line.ptr[0] == '+' && reads('+', said, said)) found += check_lists(test, landing_library.entries[record.entry]);
    }
    CHECK(test, found >= LISTS);
}

static void t_a_question_has_its_text(ctest_t *test) {
    core_str_t line = word(" asked key=k1 question=q1 tree=t2 ahead=t1 build=1 landing=1 limit_ms=9 form=1 use=1 why=1 try=1 change=1 version=1");
    CHECK(test, reads('+', line, line));
    CHECK(test, is_sound());
    memset(record.bytes + offsetof(landing_asked, question_bytes), 0, sizeof(uint16_t));
    CHECK(test, !landing_kit_sound(record.entry, (ev_bytes){.bytes = record.bytes, .len = sizeof(landing_asked)}));
}

CTEST_SUITE("landing_checks",
            {"two_fields_of_a_record_fit_together", t_two_fields_of_a_record_fit_together},
            {"an_id_is_as_long_as_the_record_says", t_an_id_is_as_long_as_the_record_says},
            {"the_id_in_a_row_is_as_long_too", t_the_id_in_a_row_is_as_long_too},
            {"a_list_that_begins_behind_the_end_is_refused", t_a_list_that_begins_behind_the_end_is_refused},
            {"a_list_ends_with_a_zero_byte", t_a_list_ends_with_a_zero_byte},
            {"a_question_has_its_text", t_a_question_has_its_text},
            {"a_tail_that_is_cut_is_refused", t_a_tail_that_is_cut_is_refused})
