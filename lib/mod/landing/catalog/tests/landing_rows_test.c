#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/mod/landing/catalog/landing_layout.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { LAYOUT_ROOM = 65536, LINE_ROOM = 160 };

static char room[LAYOUT_ROOM];

static void put_words(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_char(into, ' ');
    core_buf_put_u64(into, number);
}

static const char *scalar_name(ev_scalar scalar) {
    static const char *const names[] = {[EV_U8] = "u8", [EV_U16] = "u16", [EV_U32] = "u32", [EV_U64] = "u64", [EV_I64] = "i64"};
    return scalar <= EV_I64 && names[scalar] != NULL ? names[scalar] : "other";
}

static const char *role_name(ev_role role) {
    static const char *const names[] = {[EV_PLAIN] = "plain", [EV_RESERVED] = "reserved", [EV_TAIL_PART] = "part", [EV_TAIL_COUNT] = "count"};
    return names[role];
}

static void put_field(core_buf_t *into, const char *kind, const ev_field *field) {
    put_words(into, kind);
    put_words(into, field->name);
    put_number(into, field->offset);
    core_buf_put_char(into, ' ');
    put_words(into, scalar_name(field->scalar));
    if (field->count != 1) {
        core_buf_put_char(into, '[');
        core_buf_put_u64(into, field->count);
        core_buf_put_char(into, ']');
    }
    core_buf_put_char(into, ' ');
    put_words(into, role_name(field->role));
    if (field->bounded) {
        put_number(into, field->low >= 0 ? (uint64_t)field->low : UINT64_MAX);
        put_number(into, field->high >= 0 ? (uint64_t)field->high : UINT64_MAX);
    } else {
        put_words(into, " any");
    }
    core_buf_put_char(into, '\n');
}

static void put_tail(core_buf_t *into, const ev_entry *entry) {
    if (entry->tail == EV_TAIL_NONE) put_words(into, " none");
    if (entry->tail == EV_TAIL_TEXT) put_words(into, " text");
    if (entry->tail == EV_TAIL_RECORDS) put_words(into, " rows");
    if (entry->tail != EV_TAIL_NONE) put_number(into, entry->tail_max_bytes);
    if (entry->tail == EV_TAIL_RECORDS) put_number(into, entry->tail_record_bytes);
    core_buf_put_char(into, '\n');
}

static void put_entry(core_buf_t *into, uint32_t place) {
    const ev_entry *entry = landing_library.entries[place];
    core_buf_put_u64(into, place);
    core_buf_put_char(into, ' ');
    put_words(into, entry->name);
    put_number(into, entry->fixed_bytes);
    put_tail(into, entry);
    for (uint32_t index = 0; index < entry->field_count; index++) put_field(into, "field ", &entry->fields[index]);
    for (uint32_t index = 0; index < entry->tail_field_count; index++) put_field(into, "row ", &entry->tail_fields[index]);
}

static const char *next_line(core_str_t *text, char line[LINE_ROOM]) {
    core_str_t found;
    core_buf_t into;
    (void)core_str_split_once(*text, core_str_from_cstr("\n"), &found, text);
    if (!core_buf_init(&into, line, LINE_ROOM)) return "no room";
    core_buf_put_str(&into, found);
    return core_buf_cstr(&into);
}

static void t_each_field_stands_where_the_layout_says(ctest_t *test) {
    core_buf_t text;
    static char want_line[LINE_ROOM];
    static char have_line[LINE_ROOM];
    core_str_t want = {(const char *)landing_layout, landing_layout_len};
    CHECK(test, core_buf_init(&text, room, sizeof room));
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) put_entry(&text, place);
    CHECK(test, !core_buf_overflow(&text));
    core_str_t have = core_buf_str(&text);
    while (want.len > 0) {
        const char *wanted = next_line(&want, want_line);
        CHECK_EQ_STR(test, next_line(&have, have_line), wanted);
    }
    CHECK_EQ_U64(test, have.len, 0);
}

static void t_each_entry_is_read_by_folds_and_open_to_the_outside(ctest_t *test) {
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        CHECK_EQ_I64(test, landing_library.entries[place]->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, landing_library.entries[place]->use, EV_CONSUMED);
    }
}

CTEST_SUITE("landing_rows",
            {"each_field_stands_where_the_layout_says", t_each_field_stands_where_the_layout_says},
            {"each_entry_is_read_by_folds_and_open_to_the_outside", t_each_entry_is_read_by_folds_and_open_to_the_outside})
