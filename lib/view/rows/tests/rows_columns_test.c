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

static void t_a_kind_is_one_of_four(ctest_t *test) {
    for (uint8_t kind = 0; kind < 7; kind++) {
        bool sound = columns_sound_with((rows_field){.name = "extra", .shape = 1, .key = 9, .kind = kind});
        CHECK_EQ_U64(test, sound, kind >= 1 && kind <= 4);
    }
}

static void t_a_column_belongs_to_a_row_the_table_knows(ctest_t *test) {
    CHECK(test, !columns_sound_with((rows_field){.name = "extra", .shape = 4, .key = 9, .kind = ROWS_COLUMN_WORDS}));
}

static void t_a_list_has_one_place_and_at_most_three_levels(ctest_t *test) {
    static const rows_list twice[] = {{.name = "posts", .shape = 2, .parent = 1}, {.name = "other", .shape = 2, .parent = 1}};
    static const rows_list same_name[] = {{.name = "posts", .shape = 2, .parent = 1}, {.name = "posts", .shape = 3, .parent = 1}};
    static const rows_list circle[] = {{.name = "one", .shape = 2, .parent = 3}, {.name = "two", .shape = 3, .parent = 2}};
    static const rows_list own_top[] = {{.name = "one", .shape = 1, .parent = 1}};
    static const rows_list deep[] = {{.name = "one", .shape = 2, .parent = 1}, {.name = "two", .shape = 3, .parent = 2},
                                     {.name = "three", .shape = 4, .parent = 3}};
    CHECK(test, !columns_lists_sound(twice, 2));
    CHECK(test, !columns_lists_sound(same_name, 2));
    CHECK(test, !columns_lists_sound(circle, 2));
    CHECK(test, !columns_lists_sound(own_top, 1));
    CHECK(test, columns_lists_sound(deep, 2));
    CHECK(test, !columns_lists_sound(deep, 3));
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
            {"a_kind_is_one_of_four", t_a_kind_is_one_of_four},
            {"a_column_belongs_to_a_row_the_table_knows", t_a_column_belongs_to_a_row_the_table_knows},
            {"a_list_has_one_place_and_at_most_three_levels", t_a_list_has_one_place_and_at_most_three_levels},
            {"no_table_or_a_count_without_entries_is_not_sound", t_no_table_or_a_count_without_entries_is_not_sound},
            {"a_name_is_found_in_its_own_row_only", t_a_name_is_found_in_its_own_row_only})
