#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

typedef struct sets_row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} sets_row_expect;

typedef struct sets_entry_expect {
    const ev_entry *entry;
    const char *name;
    ev_border border;
    const sets_row_expect *rows;
    uint32_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_max_bytes;
    uint32_t tail_record_bytes;
} sets_entry_expect;

static const sets_row_expect attached_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"inputs", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"hash", EV_U8, EV_PLAIN, 48, 32, false, 0, 0},
    {"small", EV_U8, EV_PLAIN, 80, 32, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 112, 1, false, 0, 0},
    {"bytes", EV_U32, EV_PLAIN, 116, 1, true, 1, 1000000},
    {"small_bytes", EV_U32, EV_PLAIN, 120, 1, true, 1, 40000},
    {"subject_kind", EV_U8, EV_PLAIN, 124, 1, true, 1, 3},
    {"size", EV_U8, EV_PLAIN, 125, 1, true, 1, 10},
    {"source", EV_U8, EV_PLAIN, 126, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 127, 1, false, 0, 0},
};

static const sets_row_expect ok_given_rows[] = {
    {"number", EV_U32, EV_PLAIN, 0, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 4, 1, true, 1, 4294967295},
    {"set_count", EV_U8, EV_TAIL_COUNT, 8, 1, true, 1, 64},
    {"reserved", EV_U8, EV_RESERVED, 9, 7, false, 0, 0},
};

static const sets_row_expect ok_record_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"facts", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"hashes", EV_U8, EV_PLAIN, 48, 256, false, 0, 0},
    {"subject_kind", EV_U8, EV_PLAIN, 304, 1, true, 1, 3},
    {"size_count", EV_U8, EV_PLAIN, 305, 1, true, 1, 8},
    {"sizes", EV_U8, EV_PLAIN, 306, 8, true, 0, 10},
    {"reserved", EV_U8, EV_RESERVED, 314, 6, false, 0, 0},
};

static const sets_row_expect ok_taken_back_rows[] = {
    {"number", EV_U32, EV_PLAIN, 0, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 4, 1, true, 1, 4294967295},
};

static const sets_row_expect note_set_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"text_bytes", EV_U16, EV_TAIL_PART, 20, 1, true, 0, 1120},
    {"subject_kind", EV_U8, EV_PLAIN, 22, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 23, 1, false, 0, 0},
};

static const sets_row_expect size_waived_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"subject_kind", EV_U8, EV_PLAIN, 20, 1, true, 1, 3},
    {"size", EV_U8, EV_PLAIN, 21, 1, true, 1, 10},
    {"waived", EV_U8, EV_PLAIN, 22, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 23, 1, false, 0, 0},
};

static const sets_entry_expect own_entries[] = {
    {&sets_attached_entry, "sets.attached", EV_INTERNAL, attached_rows, sizeof attached_rows / sizeof attached_rows[0], 128, EV_TAIL_NONE, 0, 0},
    {&sets_ok_given_entry, "sets.ok_given", EV_EXTERNAL, ok_given_rows, sizeof ok_given_rows / sizeof ok_given_rows[0], 16, EV_TAIL_RECORDS, 20480, 320},
    {&sets_ok_taken_back_entry, "sets.ok_taken_back", EV_EXTERNAL, ok_taken_back_rows, sizeof ok_taken_back_rows / sizeof ok_taken_back_rows[0], 8,
     EV_TAIL_NONE, 0, 0},
    {&sets_note_set_entry, "sets.note_set", EV_INTERNAL, note_set_rows, sizeof note_set_rows / sizeof note_set_rows[0], 24, EV_TAIL_TEXT, 1120, 0},
    {&sets_size_waived_entry, "sets.size_waived", EV_INTERNAL, size_waived_rows, sizeof size_waived_rows / sizeof size_waived_rows[0], 24,
     EV_TAIL_NONE, 0, 0},
};

static const ev_entry *const listed_entries[] = {
    &sets_attached_entry, &sets_ok_given_entry, &sets_ok_taken_back_entry, &sets_note_set_entry, &sets_size_waived_entry,
    &clock_tick_entry,    &clock_wake_entry,    &page_asked_entry,         &page_answered_entry,
};

enum { OWN_ENTRIES = sizeof own_entries / sizeof own_entries[0] };

static void sets_check_row(ctest_t *test, const ev_field *row, const sets_row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void t_the_catalog_is_pictures_sets_with_its_kinds_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, sets_catalog.name, "pictures.sets");
    CHECK_EQ_U64(test, sets_catalog.scope, 1);
    CHECK_EQ_U64(test, sets_catalog.entry_count, 9);
    for (uint16_t index = 0; index < 9; index++) CHECK(test, evcat_entry(&sets_catalog, 4096 + index) == listed_entries[index]);
    CHECK(test, evcat_entry(&sets_catalog, 4105) == NULL);
}

static void t_every_kind_has_its_number(ctest_t *test) {
    CHECK_EQ_U64(test, SETS_ATTACHED, 4096);
    CHECK_EQ_U64(test, SETS_OK_GIVEN, 4097);
    CHECK_EQ_U64(test, SETS_OK_TAKEN_BACK, 4098);
    CHECK_EQ_U64(test, SETS_NOTE_SET, 4099);
    CHECK_EQ_U64(test, SETS_SIZE_WAIVED, 4100);
    CHECK_EQ_U64(test, SETS_CLOCK_TICK, 4101);
    CHECK_EQ_U64(test, SETS_CLOCK_WAKE, 4102);
    CHECK_EQ_U64(test, SETS_PAGE_ASKED, 4103);
    CHECK_EQ_U64(test, SETS_PAGE_ANSWERED, 4104);
    CHECK_EQ_U64(test, SETS_ENTRY_COUNT, 9);
    CHECK_EQ_U64(test, SETS_OWN_COUNT, 5);
}

static void t_the_libraries_are_the_clock_and_the_page(ctest_t *test) {
    CHECK_EQ_U64(test, sets_catalog.library_count, 2);
    CHECK_EQ_U64(test, SETS_LIBRARY_COUNT, 2);
    CHECK(test, sets_catalog.libraries[0] == &clock_library);
    CHECK(test, sets_catalog.libraries[1] == &page_library);
}

static void t_every_row_is_the_documented_one(ctest_t *test) {
    CHECK_EQ_U64(test, OWN_ENTRIES, 5);
    for (uint32_t index = 0; index < OWN_ENTRIES; index++) {
        const sets_entry_expect *want = &own_entries[index];
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        for (uint32_t row = 0; row < want->row_count; row++) sets_check_row(test, &want->entry->fields[row], &want->rows[row]);
    }
}

static void t_every_row_of_an_ok_record_is_the_documented_one(ctest_t *test) {
    CHECK_EQ_U64(test, sets_ok_given_entry.tail_field_count, 7);
    CHECK_EQ_U64(test, sizeof ok_record_rows / sizeof ok_record_rows[0], 7);
    for (uint32_t row = 0; row < 7; row++) sets_check_row(test, &sets_ok_given_entry.tail_fields[row], &ok_record_rows[row]);
}

static void t_the_own_entries_have_their_border_and_size(ctest_t *test) {
    for (uint32_t index = 0; index < OWN_ENTRIES; index++) {
        const sets_entry_expect *want = &own_entries[index];
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_I64(test, want->entry->border, want->border);
        CHECK_EQ_I64(test, want->entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, want->entry->tail, want->tail);
        CHECK_EQ_U64(test, want->entry->tail_max_bytes, want->tail_max_bytes);
        CHECK_EQ_U64(test, want->entry->tail_record_bytes, want->tail_record_bytes);
        CHECK_EQ_U64(test, evcat_payload_max(want->entry), want->fixed_bytes + want->tail_max_bytes);
    }
}

CTEST_SUITE("sets_rows",
            {"the_catalog_is_pictures_sets_with_its_kinds_in_order", t_the_catalog_is_pictures_sets_with_its_kinds_in_order},
            {"every_kind_has_its_number", t_every_kind_has_its_number},
            {"the_libraries_are_the_clock_and_the_page", t_the_libraries_are_the_clock_and_the_page},
            {"every_row_is_the_documented_one", t_every_row_is_the_documented_one},
            {"every_row_of_an_ok_record_is_the_documented_one", t_every_row_of_an_ok_record_is_the_documented_one},
            {"the_own_entries_have_their_border_and_size", t_the_own_entries_have_their_border_and_size})
