#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/page/catalog/page_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

typedef struct entry_expect {
    const ev_entry *entry;
    const char *name;
    const row_expect *rows;
    uint32_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_max_bytes;
    uint32_t tail_record_bytes;
} entry_expect;

static const row_expect asked_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, true, 1, 9223372036854775807},
    {"email_bytes", EV_U16, EV_TAIL_PART, 16, 1, true, 1, 255},
    {"text_bytes", EV_U16, EV_TAIL_PART, 18, 1, true, 2, 49152},
    {"route", EV_U8, EV_PLAIN, 20, 1, true, 1, 1},
    {"reserved", EV_U8, EV_RESERVED, 21, 3, false, 0, 0},
};

static const row_expect answered_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, true, 1, 9223372036854775807},
    {"number", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"status", EV_U16, EV_PLAIN, 20, 1, true, 200, 599},
    {"text_bytes", EV_U16, EV_TAIL_PART, 22, 1, true, 0, 512},
};

static const entry_expect entries[] = {
    {&page_asked_entry, "page.asked", asked_rows, sizeof asked_rows / sizeof asked_rows[0], 24, EV_TAIL_TEXT, 49407, 0},
    {&page_answered_entry, "page.answered", answered_rows, sizeof answered_rows / sizeof answered_rows[0], 24, EV_TAIL_TEXT, 512, 0},
};

enum { ENTRIES = sizeof entries / sizeof entries[0] };

static void page_expect_row(ctest_t *test, const ev_field *row, const row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void t_every_row_is_the_documented_one(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        for (uint32_t row = 0; row < want->row_count; row++) page_expect_row(test, &want->entry->fields[row], &want->rows[row]);
    }
}

static void t_every_entry_crosses_a_border_and_is_consumed(ctest_t *test) {
    CHECK_EQ_U64(test, page_library.entry_count, ENTRIES);
    CHECK_EQ_U64(test, page_library.scope, EV_SCOPE_LIBRARY);
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const entry_expect *want = &entries[index];
        CHECK(test, page_library.entries[index] == want->entry);
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_I64(test, want->entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, want->entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, evcat_entry_check(want->entry, NULL), EVCAT_OK);
    }
}

static void t_sizes_and_tails_are_the_documented_ones(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, want->entry->tail, want->tail);
        CHECK_EQ_U64(test, want->entry->tail_max_bytes, want->tail_max_bytes);
        CHECK_EQ_U64(test, want->entry->tail_record_bytes, want->tail_record_bytes);
        CHECK_EQ_U64(test, evcat_payload_max(want->entry), want->fixed_bytes + want->tail_max_bytes);
    }
}

static void t_codes_keep_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, PAGE_EMAIL_MAX, 255);
    CHECK_EQ_U64(test, PAGE_ASKED_TEXT_MIN, 2);
    CHECK_EQ_U64(test, PAGE_ASKED_TEXT_MAX, 49152);
    CHECK_EQ_U64(test, PAGE_ANSWERED_TEXT_MAX, 512);
    CHECK_EQ_U64(test, PAGE_STATUS_LOW, 200);
    CHECK_EQ_U64(test, PAGE_STATUS_HIGH, 599);
    CHECK_EQ_U64(test, PAGE_ROUTE_ACTION, 1);
}

CTEST_SUITE("page_rows",
            {"every_row_is_the_documented_one", t_every_row_is_the_documented_one},
            {"every_entry_crosses_a_border_and_is_consumed", t_every_entry_crosses_a_border_and_is_consumed},
            {"sizes_and_tails_are_the_documented_ones", t_sizes_and_tails_are_the_documented_ones},
            {"codes_keep_their_values", t_codes_keep_their_values})
