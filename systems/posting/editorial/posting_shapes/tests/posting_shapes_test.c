#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_shapes/posting_shapes.h"

static const rows_field *column_of(const rows_table *table, uint32_t shape, const char *name) {
    return rows_table_column(table, shape, core_str_from_cstr(name));
}

static void every_column_is_a_fact(ctest_t *test) {
    CHECK(test, rows_table_sound(&posting_sheets_list_table));
    CHECK(test, rows_table_sound(&posting_sheets_whole_table));
    CHECK(test, rows_table_facts(&posting_sheets_list_table));
    CHECK(test, rows_table_facts(&posting_sheets_whole_table));
}

static void every_state_of_a_post_is_named(ctest_t *test) {
    const rows_field *post = column_of(&posting_sheets_list_table, POSTING_SHEETS_SHAPE_POST, "state");
    const rows_field *place = column_of(&posting_sheets_whole_table, POSTING_SHEETS_SHAPE_PLACE, "state");
    core_str_t left = core_str_from_cstr(post == NULL ? "" : post->states);
    core_str_t word = {0};
    uint32_t count = 0u;
    CHECK(test, post != NULL && place != NULL);
    while (rows_state_next(&left, &word)) count += 1u;
    CHECK_EQ_U64(test, count, POSTING_COLUMNS_STATE_COUNT);
    for (uint8_t state = 1u; post != NULL && place != NULL && state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        CHECK(test, rows_state_known(post, core_str_from_cstr(posting_columns_state_word(state))));
        CHECK(test, rows_state_known(place, core_str_from_cstr(posting_columns_state_word(state))));
    }
}

static void a_list_has_no_text_and_no_step(ctest_t *test) {
    static const char *const names[] = {"text", "step", "call_name", "says", "button", "starts_at"};
    for (uint32_t index = 0u; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, column_of(&posting_sheets_whole_table, POSTING_SHEETS_SHAPE_POST, names[index]) != NULL);
        CHECK(test, column_of(&posting_sheets_list_table, POSTING_SHEETS_SHAPE_POST, names[index]) == NULL);
    }
    CHECK(test, column_of(&posting_sheets_list_table, POSTING_SHEETS_SHAPE_LOOK, "what") != NULL);
    CHECK(test, column_of(&posting_sheets_list_table, POSTING_SHEETS_SHAPE_NOTE, "text") == NULL);
}

static void a_yes_is_not_part_of_a_post(ctest_t *test) {
    CHECK(test, column_of(&posting_sheets_whole_table, POSTING_SHEETS_SHAPE_APPROVAL, "yes") == NULL);
    CHECK(test, rows_table_list(&posting_sheets_whole_table, POSTING_SHEETS_SHAPE_POST, core_str_from_cstr("approval")) == NULL);
}

CTEST_SUITE("posting_shapes",
            {"every_column_is_a_fact", every_column_is_a_fact},
            {"every_state_of_a_post_is_named", every_state_of_a_post_is_named},
            {"a_list_has_no_text_and_no_step", a_list_has_no_text_and_no_step},
            {"a_yes_is_not_part_of_a_post", a_yes_is_not_part_of_a_post})
