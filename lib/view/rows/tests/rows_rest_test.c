#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { REST_NIGHT = 1, REST_POST = 2, REST_HEAD = 7, REST_MORE = 9, REST_TAIL_BYTES = 1024 };

static const rows_field rest_columns[] = {
    {.name = "title", .shape = REST_NIGHT, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = REST_POST, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list rest_lists[] = {{.name = "posts", .shape = REST_POST, .parent = REST_NIGHT}};
static const rows_left rest_left[] = {
    {.shape = REST_HEAD, .whole = true}, {.shape = REST_NIGHT, .key = 5}, {.words = " paid", .shape = REST_NIGHT}};
static const rows_table rest_table = {.columns = rest_columns, .lists = rest_lists, .left = rest_left, .shape = REST_NIGHT,
                                      .column_count = 2, .list_count = 1, .left_count = 3};

static unsigned char rest_tail[REST_TAIL_BYTES];

static void rest_named(rows *builder, uint16_t shape, uint8_t key) {
    rows_begin(builder, shape);
    rows_text(builder, key, core_str_from_cstr("a"));
}

static void rest_fill(rows *builder, const void *subject) {
    const uint64_t *posts = subject;
    rest_named(builder, REST_NIGHT, 1);
    rest_named(builder, REST_POST, 1);
    rows_rest(builder, REST_POST, *posts);
    rest_named(builder, REST_NIGHT, 1);
    rows_rest(builder, REST_NIGHT, 12);
    rows_begin(builder, REST_HEAD);
    rows_literal(builder, "12 more\n");
}

static bool rest_collected(rows_data *data, uint64_t posts) {
    const rows_reply reply = {.fill = rest_fill, .subject = &posts};
    uint32_t bytes = 0;
    return rows_collect(&reply, rest_tail, sizeof rest_tail, &bytes) && rows_data_open(data, rest_tail, bytes, &rest_table);
}

static void t_a_shortened_list_says_how_many_are_missing(ctest_t *test) {
    rows_place place = {0};
    rows_data data;
    CHECK(test, rest_collected(&data, 3));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, REST_NIGHT), 12);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, REST_POST), 3);
    CHECK(test, rows_data_next(&data, &place));
    CHECK_EQ_U64(test, rows_data_rest(&data, place, REST_POST), 3);
    CHECK_EQ_U64(test, rows_data_rest(&data, place, REST_NIGHT), 0);
    CHECK(test, rows_data_next(&data, &place));
    CHECK_EQ_U64(test, rows_data_rest(&data, place, REST_POST), 0);
    CHECK(test, !rows_data_next(&data, &place));
    CHECK(test, !rows_data_unnamed(&data, &place));
}

static void t_a_rest_never_reaches_a_text_reply(ctest_t *test) {
    const uint64_t few = 3, none = 0;
    const rows_reply with = {.fill = rest_fill, .subject = &few}, without = {.fill = rest_fill, .subject = &none};
    static unsigned char first[REST_TAIL_BYTES], second[REST_TAIL_BYTES];
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&with, 1, &fixed);
    CHECK_EQ_U64(test, bytes, 3 * 8 + 3 + 3 + 8);
    CHECK_EQ_U64(test, fixed.rows, 4);
    CHECK_EQ_U64(test, rows_prepare(&without, 1, &fixed), bytes);
    rows_fill(&with, first, bytes);
    rows_fill(&without, second, bytes);
    CHECK_EQ_MEM(test, first, bytes, second, bytes);
}

static void t_a_rest_of_nothing_is_not_written_and_large_ones_do_not_wrap(ctest_t *test) {
    rows builder = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows_data data;
    rest_named(&builder, REST_NIGHT, 1);
    uint32_t used = builder.used;
    rows_rest(&builder, REST_NIGHT, 0);
    rows_rest(NULL, REST_NIGHT, 5);
    CHECK_EQ_U64(test, builder.used, used);
    rows_rest(&builder, REST_NIGHT, UINT64_MAX);
    rows_rest(&builder, REST_NIGHT, 5);
    CHECK(test, rows_data_open(&data, rest_tail, builder.used, &rest_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, REST_NIGHT), UINT64_MAX);
    CHECK_EQ_U64(test, rows_data_rest(NULL, (rows_place){0, 5}, REST_NIGHT), 0);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes + 1}, REST_NIGHT), 0);
}

static void t_a_rest_cut_off_at_the_end_is_none(ctest_t *test) {
    unsigned char tail[3];
    rows builder = {.bytes = tail, .capacity = sizeof tail, .data = true};
    rows_place found = {0};
    rows_data data;
    rows_begin(&builder, ROWS_SHAPE_REST);
    CHECK_EQ_U64(test, builder.used, sizeof tail);
    CHECK(test, rows_data_open(&data, tail, sizeof tail, &rest_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, REST_NIGHT), 0);
    CHECK(test, rows_data_unnamed(&data, &found));
}

static void rest_unnamed(ctest_t *test, const rows *builder, uint32_t start) {
    rows_place found = {0};
    rows_data data;
    CHECK(test, rows_data_open(&data, rest_tail, builder->used, &rest_table));
    CHECK(test, rows_data_unnamed(&data, &found));
    CHECK_EQ_U64(test, found.start, start);
}

static void t_what_the_table_does_not_name_is_found(ctest_t *test) {
    const rows empty = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rest_named(&builder, REST_MORE, 1);
    rest_unnamed(test, &builder, 8);
    builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rows_text(&builder, 2, core_str_from_cstr("a"));
    rest_unnamed(test, &builder, 8);
    builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rest_named(&builder, REST_POST, 5);
    rest_unnamed(test, &builder, 11);
    builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rows_rest(&builder, REST_NIGHT, 2);
    rows_text(&builder, 1, core_str_from_cstr("lost"));
    rest_unnamed(test, &builder, 8 + 3 + 20);
}

static void t_a_rest_of_rows_nobody_knows_is_found(ctest_t *test) {
    const uint16_t shapes[] = {77, REST_MORE, ROWS_SHAPE_REST};
    rows builder = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows_place found = {0};
    rows_data data;
    rest_named(&builder, REST_NIGHT, 1);
    const rows before = builder;
    rows_rest(&builder, REST_HEAD, 5);
    CHECK(test, rows_data_open(&data, rest_tail, builder.used, &rest_table));
    CHECK(test, !rows_data_unnamed(&data, &found));
    for (uint32_t index = 0; index < sizeof shapes / sizeof *shapes; index++) {
        builder = before;
        rows_rest(&builder, shapes[index], 5);
        rest_unnamed(test, &builder, 8);
    }
}

static void t_a_rest_that_is_not_written_as_one_is_found(ctest_t *test) {
    rows builder = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rest_named(&builder, REST_NIGHT, 1);
    const rows before = builder;
    rows_begin(&builder, ROWS_SHAPE_REST);
    rows_unsigned_data(&builder, 1, REST_NIGHT);
    rows_text(&builder, 2, core_str_from_cstr("abcdefgh"));
    rest_unnamed(test, &builder, 8);
    builder = before;
    rows_begin(&builder, ROWS_SHAPE_REST);
    rows_unsigned_data(&builder, 1, 65536 + REST_NIGHT);
    rows_unsigned_data(&builder, 2, 5);
    rest_unnamed(test, &builder, 8);
}

static void t_a_named_cell_twice_in_a_row_is_found(ctest_t *test) {
    rows builder = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows_place found = {0};
    rows_data data;
    rest_named(&builder, REST_NIGHT, 5);
    rows_text(&builder, 5, core_str_from_cstr("a"));
    rows_text(&builder, 1, core_str_from_cstr("a"));
    rest_named(&builder, REST_POST, 1);
    rest_named(&builder, REST_NIGHT, 1);
    CHECK(test, rows_data_open(&data, rest_tail, builder.used, &rest_table));
    CHECK(test, !rows_data_unnamed(&data, &found));
    rows_text(&builder, 1, core_str_from_cstr("cancelled"));
    rest_unnamed(test, &builder, 8 + 5 + 5 + 8 + 8);
}

static bool rest_literal_found(const char *literal) {
    rows builder = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows_place found = {0};
    rows_data data;
    rest_named(&builder, REST_NIGHT, 1);
    rows_literal(&builder, literal);
    return rows_data_open(&data, rest_tail, builder.used, &rest_table) && rows_data_unnamed(&data, &found) && found.start == 8;
}

static void t_fixed_words_are_found_unless_the_table_names_them(ctest_t *test) {
    static const char *const words[] = {
        " CANCELLED", "\n  cancelled\n", "x", "0", " paid ", "paid", " pai", " PAID", "!", "*", "?", "+", "#", "\xe2\x9c\x93", "(x)"};
    static const char *const layout[] = {" paid", " ", "\n", "", ", ", ": ", "; ", " - ", " (", ")", "/", " | ", ".\n", "\"", "[", "]", "\t"};
    for (uint32_t index = 0; index < sizeof words / sizeof *words; index++) CHECK(test, rest_literal_found(words[index]));
    for (uint32_t index = 0; index < sizeof layout / sizeof *layout; index++) CHECK(test, !rest_literal_found(layout[index]));
}

static void t_words_named_for_one_kind_of_row_are_found_in_others(ctest_t *test) {
    const rows empty = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rest_named(&builder, REST_POST, 1);
    rows_literal(&builder, " paid");
    rest_unnamed(test, &builder, 16);
    builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rows_literal(&builder, "x");
    rest_tail[builder.used - 1] = 0;
    rest_unnamed(test, &builder, 8);
    builder = empty;
    rest_named(&builder, REST_NIGHT, 1);
    rows_rest(&builder, REST_NIGHT, 2);
    rows_literal(&builder, " paid");
    rest_unnamed(test, &builder, 8 + 3 + 20);
    builder = empty;
    rest_named(&builder, REST_NIGHT, 0);
    rest_unnamed(test, &builder, 3);
}

static void t_what_the_table_leaves_out_on_purpose_is_not_a_fault(ctest_t *test) {
    rows builder = {.bytes = rest_tail, .capacity = sizeof rest_tail, .data = true};
    rows_place found = {0};
    rows_data data;
    rest_named(&builder, REST_HEAD, 200);
    rows_literal(&builder, "Nights\n");
    rest_named(&builder, REST_NIGHT, 1);
    rows_text(&builder, 5, core_str_from_cstr("a"));
    rest_named(&builder, REST_POST, 1);
    CHECK(test, rows_data_open(&data, rest_tail, builder.used, &rest_table));
    CHECK(test, !rows_data_unnamed(&data, &found));
    CHECK(test, rows_data_unnamed(NULL, &found) && rows_data_unnamed(&data, NULL));
}

static void t_a_table_cannot_leave_out_what_it_names(ctest_t *test) {
    const rows_left bad[] = {
        {.shape = REST_NIGHT, .whole = true}, {.shape = REST_POST, .whole = true}, {.shape = REST_NIGHT, .key = 1}, {.shape = REST_HEAD, .key = 1},
        {.shape = ROWS_SHAPE_REST, .whole = true}, {.words = "", .shape = REST_NIGHT}, {.words = " - ", .shape = REST_NIGHT},
        {.words = " paid", .shape = REST_NIGHT, .key = 5}, {.words = " paid", .shape = REST_HEAD}, {.words = " paid", .shape = REST_NIGHT, .whole = true},
        {.words = " paid", .shape = REST_MORE, .whole = true},
        {.words = " paid", .shape = ROWS_SHAPE_REST}};
    rows_table table = rest_table;
    CHECK(test, rows_table_sound(&table));
    table.left_count = 1;
    for (uint32_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        table.left = &bad[index];
        CHECK(test, !rows_table_sound(&table));
    }
    table.left = NULL;
    CHECK(test, !rows_table_sound(&table));
}

static void t_no_row_of_a_table_has_the_shape_of_a_rest(ctest_t *test) {
    const rows_field column = {.name = "title", .shape = ROWS_SHAPE_REST, .key = 1, .kind = ROWS_COLUMN_WORDS};
    const rows_table outer = {.columns = &column, .shape = ROWS_SHAPE_REST, .column_count = 1};
    const rows_list list = {.name = "posts", .shape = ROWS_SHAPE_REST, .parent = REST_NIGHT};
    const rows_table inner = {.columns = rest_columns, .lists = &list, .shape = REST_NIGHT, .column_count = 1, .list_count = 1};
    CHECK(test, !rows_table_sound(&outer));
    CHECK(test, !rows_table_sound(&inner));
}

static void t_the_rows_after_the_kept_ones_are_counted(ctest_t *test) {
    rows_data data;
    CHECK(test, rest_collected(&data, 3));
    CHECK_EQ_U64(test, rows_data_after(&data, 0), 14);
    CHECK_EQ_U64(test, rows_data_after(&data, 2), 12);
    CHECK_EQ_U64(test, rows_data_after(&data, 14), 0);
    CHECK_EQ_U64(test, rows_data_after(&data, 15), 0);
    CHECK_EQ_U64(test, rows_data_after(NULL, 0), 0);
}

CTEST_SUITE("rows_rest", {"a_shortened_list_says_how_many_are_missing", t_a_shortened_list_says_how_many_are_missing},
            {"a_rest_never_reaches_a_text_reply", t_a_rest_never_reaches_a_text_reply},
            {"a_rest_of_nothing_is_not_written_and_large_ones_do_not_wrap", t_a_rest_of_nothing_is_not_written_and_large_ones_do_not_wrap},
            {"a_rest_cut_off_at_the_end_is_none", t_a_rest_cut_off_at_the_end_is_none},
            {"what_the_table_does_not_name_is_found", t_what_the_table_does_not_name_is_found},
            {"a_rest_of_rows_nobody_knows_is_found", t_a_rest_of_rows_nobody_knows_is_found},
            {"a_rest_that_is_not_written_as_one_is_found", t_a_rest_that_is_not_written_as_one_is_found},
            {"a_named_cell_twice_in_a_row_is_found", t_a_named_cell_twice_in_a_row_is_found},
            {"fixed_words_are_found_unless_the_table_names_them", t_fixed_words_are_found_unless_the_table_names_them},
            {"words_named_for_one_kind_of_row_are_found_in_others", t_words_named_for_one_kind_of_row_are_found_in_others},
            {"what_the_table_leaves_out_on_purpose_is_not_a_fault", t_what_the_table_leaves_out_on_purpose_is_not_a_fault},
            {"a_table_cannot_leave_out_what_it_names", t_a_table_cannot_leave_out_what_it_names},
            {"no_row_of_a_table_has_the_shape_of_a_rest", t_no_row_of_a_table_has_the_shape_of_a_rest},
            {"the_rows_after_the_kept_ones_are_counted", t_the_rows_after_the_kept_ones_are_counted})
