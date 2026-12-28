#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_shapes/posting_shapes.h"

static bool has_column(const rows_table *table, uint32_t shape, const char *name) {
    return rows_table_column(table, shape, core_str_from_cstr(name)) != NULL;
}

static void every_table_is_sound(ctest_t *test) {
    CHECK(test, rows_table_sound(&posting_sheets_waiting_table));
    CHECK(test, rows_table_sound(&posting_sheets_planned_table));
    CHECK(test, rows_table_sound(&posting_sheets_not_sent_table));
    CHECK(test, rows_table_sound(&posting_sheets_post_table));
}

static void the_rows_keep_their_numbers(ctest_t *test) {
    CHECK(test, has_column(&posting_sheets_waiting_table, 1u, "needs"));
    CHECK(test, has_column(&posting_sheets_post_table, 2u, "prices"));
    CHECK(test, has_column(&posting_sheets_post_table, 4u, "since"));
    CHECK(test, has_column(&posting_sheets_planned_table, 7u, "leaves"));
    CHECK(test, has_column(&posting_sheets_not_sent_table, 8u, "step"));
    CHECK(test, has_column(&posting_sheets_post_table, 9u, "words"));
    CHECK(test, has_column(&posting_sheets_post_table, 10u, "at"));
}

static const rows_field *column_of(const rows_table *table, uint32_t shape, const char *name) {
    return rows_table_column(table, shape, core_str_from_cstr(name));
}

typedef struct posting_shapes_cell {
    const char *name;
    uint8_t key;
    uint8_t kind;
    uint8_t whole;
    uint8_t reserved[5];
} posting_shapes_cell;

static void the_approval_row_has_its_cells(ctest_t *test) {
    static const posting_shapes_cell cells[] = {
        {"id", POSTING_SHEETS_APPROVAL_KEY_ID, ROWS_COLUMN_IDENTITY, 0u, {0}},
        {"yes", POSTING_SHEETS_APPROVAL_KEY_YES, ROWS_COLUMN_STATE, 0u, {0}},
        {"person", POSTING_SHEETS_APPROVAL_KEY_PERSON, ROWS_COLUMN_IDENTITY, 0u, {0}},
        {"at", POSTING_SHEETS_APPROVAL_KEY_AT, ROWS_COLUMN_MOMENT, 0u, {0}},
        {"why", POSTING_SHEETS_APPROVAL_KEY_WHY, ROWS_COLUMN_WORDS, 1u, {0}}
    };
    uint32_t index;
    const rows_list *list;
    for (index = 0u; index < sizeof cells / sizeof cells[0]; index++) {
        const rows_field *field = column_of(&posting_sheets_post_table, 18u, cells[index].name);
        CHECK(test, field != NULL);
        if (field == NULL) continue;
        CHECK_EQ_U64(test, field->key, cells[index].key);
        CHECK_EQ_U64(test, field->kind, cells[index].kind);
        CHECK_EQ_U64(test, field->whole, cells[index].whole);
    }
    list = rows_table_list(&posting_sheets_post_table, 2u, core_str_from_cstr("approval"));
    CHECK(test, POSTING_SHEETS_SHAPE_APPROVAL == 18u);
    CHECK(test, list != NULL);
    CHECK(test, !has_column(&posting_sheets_waiting_table, 18u, "yes"));
    CHECK(test, !has_column(&posting_sheets_planned_table, 18u, "yes"));
    CHECK(test, !has_column(&posting_sheets_not_sent_table, 18u, "yes"));
}

static void a_row_of_another_page_is_unknown(ctest_t *test) {
    CHECK(test, !has_column(&posting_sheets_planned_table, 1u, "needs"));
    CHECK(test, !has_column(&posting_sheets_waiting_table, 2u, "prices"));
    CHECK(test, !has_column(&posting_sheets_post_table, 7u, "leaves"));
}

CTEST_SUITE("posting_shapes",
            {"every_table_is_sound", every_table_is_sound},
            {"the_rows_keep_their_numbers", the_rows_keep_their_numbers},
            {"the_approval_row_has_its_cells", the_approval_row_has_its_cells},
            {"a_row_of_another_page_is_unknown", a_row_of_another_page_is_unknown})
