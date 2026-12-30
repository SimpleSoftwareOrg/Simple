#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/personseal/personseal.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct sealed_row {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} sealed_row;

typedef struct sealed_table {
    const ev_entry *entry;
    const char *name;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_most;
    const sealed_row *rows;
    size_t count;
} sealed_table;

static const sealed_row ask_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, true, 4294967296, INT64_MAX},
    {"address_digest", EV_U8, EV_PLAIN, 8, 32, false, 0, 0},
    {"waiting", EV_U32, EV_PLAIN, 40, 1, false, 0, 0},
    {"digest_key", EV_U16, EV_PLAIN, 44, 1, true, 1, 65535},
    {"address_bytes", EV_U16, EV_TAIL_PART, 46, 1, true, 0, 294},
    {"name_bytes", EV_U16, EV_TAIL_PART, 48, 1, true, 0, 168},
    {"seal_version", EV_U8, EV_PLAIN, 50, 1, false, 0, 0},
    {"key_sort", EV_U8, EV_PLAIN, 51, 1, true, 3, 3},
    {"caller", EV_U8, EV_PLAIN, 52, 1, true, 1, 4},
    {"spare_byte", EV_U8, EV_PLAIN, 53, 1, true, 0, 0},
    {"spare", EV_U16, EV_PLAIN, 54, 1, true, 0, 0},
};

static const sealed_row known_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, true, 4294967296, INT64_MAX},
    {"address_digest", EV_U8, EV_PLAIN, 8, 32, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 40, 1, true, 1, UINT32_MAX},
    {"waiting", EV_U32, EV_PLAIN, 44, 1, false, 0, 0},
    {"digest_key", EV_U16, EV_PLAIN, 48, 1, true, 1, 65535},
    {"address_bytes", EV_U16, EV_TAIL_PART, 50, 1, true, 0, 294},
    {"name_bytes", EV_U16, EV_TAIL_PART, 52, 1, true, 0, 168},
    {"seal_version", EV_U8, EV_PLAIN, 54, 1, false, 0, 0},
    {"key_sort", EV_U8, EV_PLAIN, 55, 1, true, 1, 3},
    {"is_owner", EV_U8, EV_PLAIN, 56, 1, true, 0, 2},
    {"spare_byte", EV_U8, EV_PLAIN, 57, 1, true, 0, 0},
    {"spare_short", EV_U16, EV_PLAIN, 58, 1, true, 0, 0},
    {"waiting_free", EV_U32, EV_PLAIN, 60, 1, false, 0, 0},
};

static const sealed_row refused_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, true, 4294967296, INT64_MAX},
    {"address_digest", EV_U8, EV_PLAIN, 8, 32, false, 0, 0},
    {"waiting_free", EV_U32, EV_PLAIN, 40, 1, false, 0, 0},
    {"digest_key", EV_U16, EV_PLAIN, 44, 1, true, 1, 65535},
    {"reason", EV_U8, EV_PLAIN, 46, 1, true, 1, 6},
    {"spare_byte", EV_U8, EV_PLAIN, 47, 1, true, 0, 0},
};

static const sealed_table tables[] = {
    {&caller_ask_sealed_entry, "caller.ask_sealed", 56, EV_TAIL_TEXT, 462, ask_rows, sizeof ask_rows / sizeof ask_rows[0]},
    {&caller_known_sealed_entry, "caller.known_sealed", 64, EV_TAIL_TEXT, 462, known_rows, sizeof known_rows / sizeof known_rows[0]},
    {&caller_refused_sealed_entry, "caller.refused_sealed", 48, EV_TAIL_NONE, 0, refused_rows, sizeof refused_rows / sizeof refused_rows[0]},
};

enum { TABLES = sizeof tables / sizeof tables[0], FIRST_SEALED = 4 };

static void expect_row(ctest_t *test, const ev_field *row, const sealed_row *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void t_the_sealed_rows_are_those_of_the_design(ctest_t *test) {
    for (size_t index = 0; index < TABLES; index++) {
        const sealed_table *want = &tables[index];
        CHECK_EQ_U64(test, want->entry->field_count, want->count);
        for (size_t row = 0; row < want->count && row < want->entry->field_count; row++) {
            expect_row(test, &want->entry->fields[row], &want->rows[row]);
        }
    }
}

static void t_the_sealed_entries_come_after_the_four_older_ones(ctest_t *test) {
    CHECK_EQ_U64(test, caller_library.entry_count, FIRST_SEALED + TABLES);
    for (size_t index = 0; index < TABLES; index++) {
        const sealed_table *want = &tables[index];
        CHECK(test, caller_library.entries[FIRST_SEALED + index] == want->entry);
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_I64(test, want->entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, want->entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, want->entry->tail, want->tail);
        CHECK_EQ_U64(test, want->entry->tail_max_bytes, want->tail_most);
        CHECK(test, want->entry->tail_fields == NULL);
    }
}

static void t_spare_can_grow(ctest_t *test) {
    size_t spares = 0;
    for (size_t index = 0; index < TABLES; index++) {
        for (size_t row = 0; row < tables[index].entry->field_count; row++) {
            const ev_field *field = &tables[index].entry->fields[row];
            CHECK(test, field->role != EV_RESERVED);
            if (!field->bounded || field->high != 0) continue;
            CHECK_EQ_I64(test, field->role, EV_PLAIN);
            spares++;
        }
    }
    CHECK_EQ_U64(test, spares, 5);
}

static void t_the_form_of_a_sealed_text_is_that_of_members(ctest_t *test) {
    CHECK_EQ_U64(test, CALLER_ADDRESS_SEALED_MOST, PEOPLE_ADDRESS_HELD_MOST);
    CHECK_EQ_U64(test, CALLER_NAME_SEALED_MOST, PEOPLE_NAME_HELD_MOST);
    CHECK_EQ_U64(test, CALLER_DIGEST_BYTES, PEOPLE_DIGEST_BYTES);
    CHECK_EQ_U64(test, CALLER_KEY_OF_PERSON, PEOPLE_KEY_OF_PERSON);
    CHECK_EQ_U64(test, sizeof(((caller_ask_sealed *)0)->seal_version), sizeof(((people_person_sealed *)0)->seal_version));
    CHECK_EQ_U64(test, sizeof(((caller_known_sealed *)0)->digest_key), sizeof(((people_person_sealed *)0)->digest_key));
    CHECK_EQ_U64(test, sizeof(((caller_known_sealed *)0)->key_sort), sizeof(((people_person_sealed *)0)->key_sort));
}

static void t_the_sorts_of_keys_are_those_of_the_seal(ctest_t *test) {
    CHECK_EQ_U64(test, CALLER_KEY_OF_PERSON, PERSONSEAL_OF_PERSON);
    CHECK_EQ_U64(test, CALLER_KEY_OF_WAITING, PERSONSEAL_OF_WAITING);
    CHECK_EQ_U64(test, CALLER_SEAL_ADDS, PERSONSEAL_ADDED_BYTES);
    CHECK_EQ_U64(test, CALLER_DIGEST_BYTES, PERSONSEAL_DIGEST_BYTES);
}

static void t_the_caller_has_the_numbers_of_the_ticket(ctest_t *test) {
    CHECK_EQ_U64(test, CALLER_IS_PERSON, CALL_CALLER_PERSON);
    CHECK_EQ_U64(test, CALLER_IS_READER, CALL_CALLER_READER);
    CHECK_EQ_U64(test, CALLER_IS_CLAIMED, CALL_CALLER_LOGGED);
    CHECK_EQ_U64(test, CALLER_IS_PROGRAM, 4);
}

static void t_the_numbers_of_owner_and_reason_stay(ctest_t *test) {
    CHECK_EQ_U64(test, CALLER_OWNER_NOT_KNOWN, 0);
    CHECK_EQ_U64(test, CALLER_IS_NO_OWNER, 1);
    CHECK_EQ_U64(test, CALLER_IS_OWNER, 2);
    CHECK_EQ_U64(test, CALLER_NO_OWNER_YET, 4);
    CHECK_EQ_U64(test, CALLER_INVITED, 5);
    CHECK_EQ_U64(test, CALLER_NOT_COMPARED, 6);
}

CTEST_SUITE("caller_sealed_rows",
            {"the_sealed_rows_are_those_of_the_design", t_the_sealed_rows_are_those_of_the_design},
            {"the_sealed_entries_come_after_the_four_older_ones", t_the_sealed_entries_come_after_the_four_older_ones},
            {"spare_can_grow", t_spare_can_grow},
            {"the_form_of_a_sealed_text_is_that_of_members", t_the_form_of_a_sealed_text_is_that_of_members},
            {"the_sorts_of_keys_are_those_of_the_seal", t_the_sorts_of_keys_are_those_of_the_seal},
            {"the_caller_has_the_numbers_of_the_ticket", t_the_caller_has_the_numbers_of_the_ticket},
            {"the_numbers_of_owner_and_reason_stay", t_the_numbers_of_owner_and_reason_stay})
