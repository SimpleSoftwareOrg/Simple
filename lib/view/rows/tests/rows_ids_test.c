#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { IDS_NIGHT = 1, IDS_POST = 2, IDS_LOOK = 3, IDS_NOTE = 4, IDS_HEAD = 7, IDS_TAIL_BYTES = 1024 };

static const rows_field ids_columns[] = {
    {.name = "id", .shape = IDS_NIGHT, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = IDS_NIGHT, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "id", .shape = IDS_POST, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "id", .shape = IDS_LOOK, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = IDS_NOTE, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list ids_lists[] = {
    {.name = "posts", .shape = IDS_POST, .parent = IDS_NIGHT},
    {.name = "look", .shape = IDS_LOOK, .parent = IDS_POST},
    {.name = "notes", .shape = IDS_NOTE, .parent = IDS_NIGHT},
};
static const rows_left ids_left[] = {{.shape = IDS_HEAD, .whole = true}};
static const rows_table ids_table = {.columns = ids_columns, .lists = ids_lists, .left = ids_left, .shape = IDS_NIGHT,
                                     .column_count = 5, .list_count = 3, .left_count = 1};

static unsigned char ids_tail[IDS_TAIL_BYTES];

static rows ids_builder(void) {
    return (rows){.bytes = ids_tail, .capacity = sizeof ids_tail, .data = true};
}

static void ids_row(rows *builder, uint16_t shape, const char *text) {
    rows_begin(builder, shape);
    rows_text_data(builder, 1, core_str_from_cstr(text));
}

static bool ids_found(const rows *builder, rows_place *found) {
    rows_data data;
    return !builder->overflow && rows_data_open(&data, ids_tail, builder->used, &ids_table) && rows_data_idless(&data, found);
}

static uint32_t ids_have(const rows_table *table) {
    uint32_t have = 0;
    for (uint32_t shape = 0; shape <= IDS_HEAD; shape++) {
        if (rows_table_ids(table, shape)) have |= 1u << shape;
    }
    return have;
}

static void t_a_table_says_whose_rows_have_an_id(ctest_t *test) {
    rows_field columns[5];
    rows_table table = ids_table;
    CHECK_EQ_U64(test, ids_have(&ids_table), 1u << IDS_NIGHT | 1u << IDS_POST | 1u << IDS_LOOK);
    CHECK_EQ_U64(test, ids_have(NULL), 0);
    for (uint32_t index = 0; index < 5; index++) columns[index] = ids_columns[index];
    table.columns = columns;
    columns[2].name = "post";
    CHECK_EQ_U64(test, ids_have(&table), 1u << IDS_NIGHT);
    columns[2].name = "id";
    columns[0].name = "night";
    CHECK_EQ_U64(test, ids_have(&table), 0);
}

static void t_a_shape_without_a_place_has_no_id(ctest_t *test) {
    static const rows_field column = {.name = "id", .shape = IDS_LOOK, .key = 1, .kind = ROWS_COLUMN_IDENTITY};
    const rows_table table = {.columns = &column, .shape = IDS_NIGHT, .column_count = 1};
    CHECK_EQ_U64(test, ids_have(&table), 0);
}

static void t_an_id_is_an_identity_and_nothing_else(ctest_t *test) {
    static const uint8_t kinds[] = {ROWS_COLUMN_WORDS, ROWS_COLUMN_PICTURE, ROWS_COLUMN_SWITCH};
    rows_field column = {.name = "id", .shape = IDS_NIGHT, .key = 1, .kind = ROWS_COLUMN_IDENTITY};
    const rows_table table = {.columns = &column, .shape = IDS_NIGHT, .column_count = 1};
    CHECK(test, rows_table_sound(&table));
    for (uint32_t index = 0; index < sizeof kinds; index++) {
        column.kind = kinds[index];
        CHECK(test, !rows_table_sound(&table));
    }
}

static void t_rows_with_ids_of_their_own_are_in_order(ctest_t *test) {
    rows builder = ids_builder();
    rows_place found = {0};
    CHECK(test, !ids_found(&builder, &found));
    ids_row(&builder, IDS_HEAD, "Nights");
    ids_row(&builder, IDS_NIGHT, "night-1");
    rows_text(&builder, 2, core_str_from_cstr(""));
    ids_row(&builder, IDS_POST, "post-1");
    ids_row(&builder, IDS_LOOK, "post-1");
    ids_row(&builder, IDS_POST, "post-2");
    ids_row(&builder, IDS_LOOK, "post-1");
    ids_row(&builder, IDS_NOTE, "a note needs none");
    ids_row(&builder, IDS_NOTE, "a note needs none");
    ids_row(&builder, IDS_NIGHT, "night-2");
    ids_row(&builder, IDS_POST, "post-1");
    rows_begin(&builder, IDS_NIGHT);
    rows_unsigned_data(&builder, 1, 7);
    rows_rest(&builder, IDS_NIGHT, 3);
    CHECK(test, !ids_found(&builder, &found));
    CHECK(test, rows_data_idless(NULL, &found));
}

static void ids_second(ctest_t *test, uint16_t shape, const char *first, const char *second) {
    rows builder = ids_builder();
    rows_place found = {0};
    ids_row(&builder, IDS_NIGHT, "night-1");
    if (shape == IDS_LOOK) ids_row(&builder, IDS_POST, "post-1");
    ids_row(&builder, shape, first);
    CHECK(test, !ids_found(&builder, &found));
    uint32_t start = builder.used;
    ids_row(&builder, shape, second);
    CHECK(test, ids_found(&builder, &found));
    CHECK_EQ_U64(test, found.start, start);
}

static void t_the_same_id_twice_in_a_list_is_found(ctest_t *test) {
    rows builder = ids_builder();
    rows_place found = {0};
    ids_second(test, IDS_NIGHT, "night-2", "night-2");
    ids_second(test, IDS_NIGHT, "night-2", "night-1");
    ids_second(test, IDS_POST, "post-1", "post-1");
    ids_second(test, IDS_LOOK, "look-1", "look-1");
    rows_begin(&builder, IDS_NIGHT);
    rows_unsigned_data(&builder, 1, 7);
    uint32_t start = builder.used;
    ids_row(&builder, IDS_NIGHT, "7");
    CHECK(test, ids_found(&builder, &found));
    CHECK_EQ_U64(test, found.start, start);
}

static void t_an_id_that_is_missing_empty_or_not_plain_is_found(ctest_t *test) {
    static const char *const odd[] = {"", " ", "night 2", "night\n2", "\x7f", "caf\xc3\xa9", "night\xe2\x80\x8b", "\xff",
                                      "0123456789012345678901234567890123456789012345678901234567890123x"};
    rows builder = ids_builder();
    rows_place found = {0};
    for (uint32_t index = 0; index < sizeof odd / sizeof *odd; index++) ids_second(test, IDS_NIGHT, "_.-", odd[index]);
    ids_row(&builder, IDS_NIGHT, "0123456789012345678901234567890123456789012345678901234567890123");
    CHECK(test, !ids_found(&builder, &found));
    uint32_t start = builder.used;
    rows_begin(&builder, IDS_NIGHT);
    rows_text(&builder, 2, core_str_from_cstr("title"));
    CHECK(test, ids_found(&builder, &found));
    CHECK_EQ_U64(test, found.start, start);
}

static void t_an_id_has_only_the_signs_of_an_address(ctest_t *test) {
    static const char signs[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-";
    for (int sign = 1; sign < 256; sign++) {
        char own[2] = {(char)sign, '\0'};
        rows builder = ids_builder();
        rows_place found = {0};
        ids_row(&builder, IDS_NIGHT, own);
        CHECK_EQ_U64(test, ids_found(&builder, &found), strchr(signs, sign) == NULL);
    }
}

CTEST_SUITE("rows_ids", {"a_table_says_whose_rows_have_an_id", t_a_table_says_whose_rows_have_an_id},
            {"a_shape_without_a_place_has_no_id", t_a_shape_without_a_place_has_no_id},
            {"an_id_is_an_identity_and_nothing_else", t_an_id_is_an_identity_and_nothing_else},
            {"rows_with_ids_of_their_own_are_in_order", t_rows_with_ids_of_their_own_are_in_order},
            {"the_same_id_twice_in_a_list_is_found", t_the_same_id_twice_in_a_list_is_found},
            {"an_id_that_is_missing_empty_or_not_plain_is_found", t_an_id_that_is_missing_empty_or_not_plain_is_found},
            {"an_id_has_only_the_signs_of_an_address", t_an_id_has_only_the_signs_of_an_address})
