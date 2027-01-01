#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { EDIT_SHAPE = 1, EDIT_BIG = 401 };

static bool edit_sound(rows_field column) {
    rows_table table = {.columns = &column, .shape = EDIT_SHAPE, .column_count = 1};
    return rows_table_sound(&table);
}

static rows_field edit_col(uint8_t kind, uint8_t field, uint16_t bytes) {
    return (rows_field){.name = "val", .shape = EDIT_SHAPE, .key = 1, .kind = kind, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
                        .field = field, .field_bytes = bytes, .label = "Value", .fact = kind == ROWS_COLUMN_STATE ? "State" : NULL,
                        .states = kind == ROWS_COLUMN_STATE ? "a b" : NULL};
}

static void t_valid_editable_field_kinds_pass(ctest_t *test) {
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_WORDS, 1)));
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_WORDS, ROWS_FIELD_WORDS_MAX)));
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_MONEY, ROWS_FIELD_MONEY, 0)));
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_STATE, ROWS_FIELD_CHOICE, 0)));
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_SWITCH, ROWS_FIELD_YES, 0)));
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_NUMBER, ROWS_FIELD_NUMBER, 0)));
    CHECK(test, edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_NONE, 0)));
}

static void t_wrong_field_values_and_lengths_are_refused(ctest_t *test) {
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_NONE, 1)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_WORDS, 0)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_WORDS, EDIT_BIG)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_MONEY, ROWS_FIELD_MONEY, 8)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_STATE, ROWS_FIELD_CHOICE, 8)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_SWITCH, ROWS_FIELD_YES, 8)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_NUMBER, ROWS_FIELD_NUMBER, 8)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_NUMBER + 1, 0)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_WORDS, 255, 0)));
}

static void t_mismatched_kinds_and_flags_are_refused(ctest_t *test) {
    rows_field col = edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_WORDS, 20);
    col.whole = 1;
    CHECK(test, !edit_sound(col));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_IDENTITY, ROWS_FIELD_WORDS, 20)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_NUMBER, ROWS_FIELD_MONEY, 0)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_CHOICE, 0)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_DAY, ROWS_FIELD_YES, 0)));
    CHECK(test, !edit_sound(edit_col(ROWS_COLUMN_MONEY, ROWS_FIELD_NUMBER, 0)));
    col = edit_col(ROWS_COLUMN_STATE, ROWS_FIELD_CHOICE, 0);
    col.states = NULL;
    CHECK(test, !edit_sound(col));
    col = edit_col(ROWS_COLUMN_WORDS, ROWS_FIELD_WORDS, 20);
    col.name = "id";
    CHECK(test, !edit_sound(col));
}

static void t_words_of_with_field_words_is_refused(ctest_t *test) {
    rows_field cols[2] = {
        {.name = "state", .shape = EDIT_SHAPE, .key = 2, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
         .label = "Val", .fact = "State", .states = "a b"},
        {.name = "val", .shape = EDIT_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
         .words_of = 2, .field = ROWS_FIELD_WORDS, .field_bytes = 20, .label = "Val"},
    };
    rows_table table = {.columns = cols, .shape = EDIT_SHAPE, .column_count = 2};
    CHECK(test, !rows_table_sound(&table));
    cols[1].field = ROWS_FIELD_NONE;
    cols[1].field_bytes = 0;
    CHECK(test, rows_table_sound(&table));
}

CTEST_SUITE("rows_field_edit",
            {"valid_editable_field_kinds_pass", t_valid_editable_field_kinds_pass},
            {"wrong_field_values_and_lengths_are_refused", t_wrong_field_values_and_lengths_are_refused},
            {"mismatched_kinds_and_flags_are_refused", t_mismatched_kinds_and_flags_are_refused},
            {"words_of_with_field_words_is_refused", t_words_of_with_field_words_is_refused})
