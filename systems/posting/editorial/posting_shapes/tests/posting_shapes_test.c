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

static void a_row_of_another_page_is_unknown(ctest_t *test) {
    CHECK(test, !has_column(&posting_sheets_planned_table, 1u, "needs"));
    CHECK(test, !has_column(&posting_sheets_waiting_table, 2u, "prices"));
    CHECK(test, !has_column(&posting_sheets_post_table, 7u, "leaves"));
}

CTEST_SUITE("posting_shapes",
            {"every_table_is_sound", every_table_is_sound},
            {"the_rows_keep_their_numbers", the_rows_keep_their_numbers},
            {"a_row_of_another_page_is_unknown", a_row_of_another_page_is_unknown})
