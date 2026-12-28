#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

static const rows_field columns_good[] = {
    {.name = "event", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = 2, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = 3, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list columns_lists[] = {{.name = "posts", .shape = 2, .parent = 1}, {.name = "ready", .shape = 3, .parent = 2}};

static rows_table columns_table(const rows_field *columns, uint16_t count) {
    return (rows_table){.columns = columns, .lists = columns_lists, .shape = 1, .column_count = count, .list_count = 2};
}

static bool columns_sound_with(rows_field extra) {
    rows_field columns[5] = {columns_good[0], columns_good[1], columns_good[2], columns_good[3], extra};
    rows_table table = columns_table(columns, 5);
    return rows_table_sound(&table);
}

static bool columns_lists_sound(const rows_list *lists, uint16_t count) {
    rows_table table = {.columns = columns_good, .lists = lists, .shape = 1, .column_count = 2, .list_count = count};
    return rows_table_sound(&table);
}

static void t_a_table_with_names_and_inner_lists_is_sound(ctest_t *test) {
    rows_table table = columns_table(columns_good, 4);
    CHECK(test, rows_table_sound(&table));
    CHECK(test, columns_sound_with((rows_field){.name = "hash_2", .shape = 1, .key = 3, .kind = ROWS_COLUMN_IDENTITY}));
}

static void t_a_name_or_key_stands_once_in_a_row(ctest_t *test) {
    CHECK(test, !columns_sound_with((rows_field){.name = "title", .shape = 1, .key = 9, .kind = ROWS_COLUMN_WORDS}));
    CHECK(test, !columns_sound_with((rows_field){.name = "other", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS}));
    CHECK(test, !columns_sound_with((rows_field){.name = "posts", .shape = 1, .key = 9, .kind = ROWS_COLUMN_WORDS}));
    CHECK(test, columns_sound_with((rows_field){.name = "posts", .shape = 3, .key = 9, .kind = ROWS_COLUMN_WORDS}));
}

static void t_a_name_is_small_letters_digits_and_low_lines(ctest_t *test) {
    static const char *const names[] = {"", "Title", "a b", "a/b", "a\"b", "1a", "_a", "tïtle",
                                        "a234567890123456789012345678901234567890"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, !columns_sound_with((rows_field){.name = names[index], .shape = 1, .key = 9, .kind = ROWS_COLUMN_WORDS}));
    }
    CHECK(test, !columns_sound_with((rows_field){.name = NULL, .shape = 1, .key = 9, .kind = ROWS_COLUMN_WORDS}));
}

static rows_field columns_told(uint8_t kind) {
    return (rows_field){.name = "extra", .shape = 1, .key = 9, .kind = kind, .rank = 1, .class = 1, .label = "Extra"};
}

static void t_a_kind_is_one_of_eleven(ctest_t *test) {
    for (uint8_t kind = 0; kind < 255; kind++) CHECK_EQ_U64(test, columns_sound_with(columns_told(kind)), kind >= 1 && kind <= 11);
}

static void t_only_the_first_four_kinds_may_leave_out_label_rank_and_class(ctest_t *test) {
    for (uint8_t kind = 0; kind < 14; kind++) {
        bool sound = columns_sound_with((rows_field){.name = "extra", .shape = 1, .key = 9, .kind = kind});
        CHECK_EQ_U64(test, sound, kind >= 1 && kind <= 4);
    }
}

static void t_label_rank_and_class_are_told_together(ctest_t *test) {
    for (uint8_t kind = 1; kind <= 11; kind += 4) {
        rows_field column = columns_told(kind);
        column.label = NULL;
        CHECK(test, !columns_sound_with(column));
        column = columns_told(kind);
        column.rank = 0;
        CHECK(test, !columns_sound_with(column));
        column = columns_told(kind);
        column.class = 0;
        CHECK(test, !columns_sound_with(column));
    }
}

static void t_a_rank_is_one_of_three_and_a_class_one_of_nine(ctest_t *test) {
    for (uint8_t value = 1; value < 255; value++) {
        rows_field column = columns_told(6);
        column.rank = value;
        CHECK_EQ_U64(test, columns_sound_with(column), value <= 3);
        column = columns_told(6);
        column.class = value;
        CHECK_EQ_U64(test, columns_sound_with(column), value <= 9);
    }
    CHECK_EQ_U64(test, ROWS_CLASS_ACCOUNT, 8);
    CHECK_EQ_U64(test, ROWS_CLASS_SIGNIN, 9);
}

static void t_a_label_has_one_to_40_bytes_on_one_line(ctest_t *test) {
    static const char *const bad[] = {"", "two\nlines", "bell\x7f", "half \xC3", "Forty letters are the most a label holds."};
    rows_field column = columns_told(5);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        column.label = bad[index];
        CHECK(test, !columns_sound_with(column));
    }
    column.label = "Forty letters are the most a label holds";
    CHECK_EQ_U64(test, core_str_from_cstr(column.label).len, 40);
    CHECK(test, columns_sound_with(column));
}

static void t_a_table_is_told_when_every_column_is(ctest_t *test) {
    rows_field columns[2] = {columns_told(1), columns_told(6)};
    rows_table table = {.columns = columns, .shape = 1, .column_count = 2};
    columns[1].name = "amount";
    columns[1].key = 10;
    CHECK(test, rows_table_told(&table));
    columns[0] = columns_good[1];
    CHECK(test, rows_table_sound(&table));
    CHECK(test, !rows_table_told(&table));
    CHECK(test, !rows_table_told(NULL));
}

static void t_a_column_belongs_to_a_row_the_table_knows(ctest_t *test) {
    CHECK(test, !columns_sound_with((rows_field){.name = "extra", .shape = 4, .key = 9, .kind = ROWS_COLUMN_WORDS}));
}

static void t_a_list_has_one_place_and_at_most_four_levels(ctest_t *test) {
    static const rows_list twice[] = {{.name = "posts", .shape = 2, .parent = 1}, {.name = "other", .shape = 2, .parent = 1}};
    static const rows_list same_name[] = {{.name = "posts", .shape = 2, .parent = 1}, {.name = "posts", .shape = 3, .parent = 1}};
    static const rows_list circle[] = {{.name = "one", .shape = 2, .parent = 3}, {.name = "two", .shape = 3, .parent = 2}};
    static const rows_list own_top[] = {{.name = "one", .shape = 1, .parent = 1}};
    static const rows_list deep[] = {{.name = "one", .shape = 2, .parent = 1}, {.name = "two", .shape = 3, .parent = 2},
                                     {.name = "three", .shape = 4, .parent = 3}, {.name = "four", .shape = 5, .parent = 4}};
    CHECK(test, !columns_lists_sound(twice, 2));
    CHECK(test, !columns_lists_sound(same_name, 2));
    CHECK(test, !columns_lists_sound(circle, 2));
    CHECK(test, !columns_lists_sound(own_top, 1));
    CHECK(test, columns_lists_sound(deep, 3));
    CHECK(test, !columns_lists_sound(deep, 4));
}

static void t_no_table_or_a_count_without_entries_is_not_sound(ctest_t *test) {
    rows_table table = {.columns = NULL, .shape = 1, .column_count = 1};
    CHECK(test, !rows_table_sound(NULL));
    CHECK(test, !rows_table_sound(&table));
    table = (rows_table){.columns = columns_good, .shape = 1, .column_count = 2, .list_count = 1};
    CHECK(test, !rows_table_sound(&table));
    table = (rows_table){.shape = 1};
    CHECK(test, !rows_table_sound(&table));
}

static void t_a_name_is_found_in_its_own_row_only(ctest_t *test) {
    rows_table table = columns_table(columns_good, 4);
    CHECK(test, rows_table_column(&table, 1, core_str_from_cstr("title")) == &columns_good[1]);
    CHECK(test, rows_table_column(&table, 2, core_str_from_cstr("title")) == NULL);
    CHECK(test, rows_table_column(&table, 3, core_str_from_cstr("text")) == &columns_good[3]);
    CHECK(test, rows_table_column(&table, 1, core_str_from_cstr("tit")) == NULL);
    CHECK(test, rows_table_column(NULL, 1, core_str_from_cstr("title")) == NULL);
    CHECK(test, rows_table_list(&table, 2, core_str_from_cstr("ready")) == &columns_lists[1]);
    CHECK(test, rows_table_list(&table, 1, core_str_from_cstr("ready")) == NULL);
    CHECK(test, rows_table_list(NULL, 1, core_str_from_cstr("ready")) == NULL);
}

CTEST_SUITE("rows_columns", {"a_table_with_names_and_inner_lists_is_sound", t_a_table_with_names_and_inner_lists_is_sound},
            {"a_name_or_key_stands_once_in_a_row", t_a_name_or_key_stands_once_in_a_row},
            {"a_name_is_small_letters_digits_and_low_lines", t_a_name_is_small_letters_digits_and_low_lines},
            {"a_kind_is_one_of_eleven", t_a_kind_is_one_of_eleven},
            {"only_the_first_four_kinds_may_leave_out_label_rank_and_class",
             t_only_the_first_four_kinds_may_leave_out_label_rank_and_class},
            {"label_rank_and_class_are_told_together", t_label_rank_and_class_are_told_together},
            {"a_rank_is_one_of_three_and_a_class_one_of_nine", t_a_rank_is_one_of_three_and_a_class_one_of_nine},
            {"a_label_has_one_to_40_bytes_on_one_line", t_a_label_has_one_to_40_bytes_on_one_line},
            {"a_table_is_told_when_every_column_is", t_a_table_is_told_when_every_column_is},
            {"a_column_belongs_to_a_row_the_table_knows", t_a_column_belongs_to_a_row_the_table_knows},
            {"a_list_has_one_place_and_at_most_four_levels", t_a_list_has_one_place_and_at_most_four_levels},
            {"no_table_or_a_count_without_entries_is_not_sound", t_no_table_or_a_count_without_entries_is_not_sound},
            {"a_name_is_found_in_its_own_row_only", t_a_name_is_found_in_its_own_row_only})
