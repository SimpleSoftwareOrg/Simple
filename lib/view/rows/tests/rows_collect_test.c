#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { COLLECT_BYTES = 256, COLLECT_SMALL = 20, COLLECT_GUARD = 0x5A };

static unsigned char collect_place[ROWS_TAIL_MAX + 8];

static void collect_fill_plain(rows *builder, const void *subject) {
    rows_begin(builder, 1);
    rows_text(builder, 1, *(const core_str_t *)subject);
    rows_literal(builder, "\n");
}

static void collect_fill_both(rows *builder, const void *subject) {
    rows_begin(builder, 1);
    rows_unsigned_data(builder, 7, 41);
    rows_text(builder, 1, *(const core_str_t *)subject);
    rows_text_data(builder, 8, core_str_from_cstr("7c1e"));
    rows_literal(builder, "\n");
}

static void collect_fill_data_first(rows *builder, const void *subject) {
    rows_text_data(builder, 8, *(const core_str_t *)subject);
}

static void t_a_reply_with_data_cells_is_byte_for_byte_the_reply_without_them(ctest_t *test) {
    static unsigned char before[COLLECT_BYTES];
    core_str_t title = core_str_from_cstr("Lantern Night");
    uint32_t bytes = kit_reply(collect_fill_plain, &title, 0)->prepared;
    CHECK_EQ_U64(test, bytes, 24);
    memcpy(before, kit_tail(), bytes);
    CHECK_EQ_STR(test, kit_text_of(collect_fill_both, &title), "Lantern Night\n");
    CHECK_EQ_MEM(test, kit_tail(), bytes, before, bytes);
}

static void t_collecting_writes_the_data_cells_too(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 1, 0, ROWS_TAG_DATA_NUMBER, 7, 41, 0, 0, 0, 0, 0, 0, 0,
                                             ROWS_TAG_TEXT, 1, 2, 0, 'a', 'b', ROWS_TAG_DATA_TEXT, 8, 4, 0, '7', 'c', '1', 'e',
                                             ROWS_TAG_LITERAL, 1, 0, '\n'};
    core_str_t title = core_str_from_cstr("ab");
    rows_reply reply = {.fill = collect_fill_both, .subject = &title};
    uint32_t bytes = 0;
    CHECK(test, rows_collect(&reply, collect_place, COLLECT_BYTES, &bytes));
    CHECK_EQ_MEM(test, collect_place, bytes, expected, sizeof expected);
}

static void t_a_data_cell_opens_a_row_and_changes_no_width(ctest_t *test) {
    rows builder = {.bytes = collect_place, .capacity = COLLECT_BYTES, .data = true};
    rows_text_data(&builder, 1, core_str_from_cstr("hidden\nhash"));
    rows_unsigned_data(&builder, 2, 123456);
    CHECK_EQ_U64(test, builder.rows, 1);
    CHECK_EQ_U64(test, rows_shown(&builder), 0);
    CHECK_EQ_U64(test, rows_column(&builder), 0);
    CHECK_EQ_U64(test, builder.used, 3 + 4 + 11 + 10);
}

static void t_a_data_cell_without_collecting_opens_no_row(ctest_t *test) {
    core_str_t hash = core_str_from_cstr("7c1e");
    const kit_answer *answer = kit_reply(collect_fill_data_first, &hash, 0);
    CHECK_EQ_U64(test, answer->prepared, 0);
    CHECK_EQ_U64(test, answer->fixed.rows, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 0);
}

static void t_text_rendering_refuses_a_data_cell(ctest_t *test) {
    core_str_t title = core_str_from_cstr("ab");
    rows_reply reply = {.fill = collect_fill_both, .subject = &title};
    uint32_t bytes = 0;
    CHECK(test, rows_collect(&reply, collect_place, COLLECT_BYTES, &bytes));
    CHECK_EQ_U64(test, kit_render(collect_place, bytes), ROWS_MALFORMED);
    collect_place[3] = ROWS_TAG_UNSIGNED;
    CHECK_EQ_U64(test, kit_render(collect_place, bytes), ROWS_MALFORMED);
}

static void t_what_does_not_fit_is_refused_and_nothing_is_written_past_the_end(ctest_t *test) {
    core_str_t title = core_str_from_cstr("a title that is too long");
    rows_reply reply = {.fill = collect_fill_both, .subject = &title};
    uint32_t bytes = 5;
    memset(collect_place, COLLECT_GUARD, sizeof collect_place);
    CHECK(test, !rows_collect(&reply, collect_place, COLLECT_SMALL, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, collect_place[COLLECT_SMALL], COLLECT_GUARD);
}

static void t_collecting_never_takes_the_flat_form(ctest_t *test) {
    core_str_t title = {rows_kit_repeat('x', 65000), 65000};
    rows_reply reply = {.fill = collect_fill_both, .subject = &title};
    uint32_t bytes = 0;
    CHECK(test, rows_collect(&reply, collect_place, sizeof collect_place, &bytes));
    CHECK_EQ_U64(test, bytes, 65000 + 3 + 10 + 4 + 8 + 4);
    title.len = 65488 - 28;
    CHECK(test, !rows_collect(&reply, collect_place, sizeof collect_place, &bytes));
}

static const rows_field collect_columns[] = {
    {.name = "id", .shape = 1, .key = 7, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "title", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_GUEST, .label = "Title"},
};
static const rows_table collect_table = {.columns = collect_columns, .shape = 1, .column_count = 2};

static void collect_fill_rest(rows *builder, const void *subject) {
    collect_fill_both(builder, subject);
    rows_rest(builder, 1, 5);
}

static void t_a_class_left_out_takes_no_room(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 1, 0, ROWS_TAG_DATA_NUMBER, 7, 41, 0, 0, 0, 0, 0, 0, 0};
    core_str_t title = {rows_kit_repeat('x', 65000), 65000};
    rows_data data = {0};
    rows_reply reply = {.fill = collect_fill_rest, .subject = &title, .table = &collect_table, .classes_left_out = 1u << ROWS_CLASS_GUEST};
    uint32_t bytes = 0;
    CHECK(test, rows_collect(&reply, collect_place, sizeof expected + 23, &bytes));
    CHECK_EQ_U64(test, bytes, sizeof expected + 23);
    CHECK_EQ_MEM(test, collect_place, sizeof expected, expected, sizeof expected);
    CHECK(test, rows_data_open(&data, collect_place, bytes, &collect_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, 1), 5);
    CHECK(test, !rows_data_closed(&data, reply.classes_left_out) && rows_data_closed(&data, 1u << ROWS_CLASS_OPEN));
    CHECK(test, !rows_collect(&reply, collect_place, sizeof expected + 22, &bytes));
    reply.classes_left_out = 1u << ROWS_CLASS_MONEY;
    CHECK(test, !rows_collect(&reply, collect_place, COLLECT_BYTES, &bytes));
    reply.table = NULL;
    title.len = 2;
    CHECK(test, !rows_collect(&reply, collect_place, COLLECT_BYTES, &bytes));
}

static void t_a_reply_that_holds_a_class_left_out_is_found(ctest_t *test) {
    core_str_t title = core_str_from_cstr("ab");
    rows_reply reply = {.fill = collect_fill_rest, .subject = &title};
    rows_data data = {0};
    uint32_t bytes = 0;
    CHECK(test, rows_collect(&reply, collect_place, COLLECT_BYTES, &bytes));
    CHECK(test, rows_data_open(&data, collect_place, bytes, &collect_table));
    CHECK(test, rows_data_closed(&data, 1u << ROWS_CLASS_GUEST) && !rows_data_closed(&data, 1u << ROWS_CLASS_MONEY));
    CHECK(test, !rows_data_closed(&data, 0) && !rows_data_closed(NULL, 1u << ROWS_CLASS_GUEST));
}

static void t_nothing_to_collect_from_is_refused(ctest_t *test) {
    rows_reply empty = {.fill = NULL};
    uint32_t bytes = 5;
    CHECK(test, !rows_collect(NULL, collect_place, COLLECT_BYTES, &bytes));
    CHECK(test, !rows_collect(&empty, collect_place, COLLECT_BYTES, &bytes));
    CHECK(test, !rows_collect(&empty, NULL, COLLECT_BYTES, &bytes));
    CHECK(test, !rows_collect(&empty, collect_place, COLLECT_BYTES, NULL));
    CHECK_EQ_U64(test, bytes, 0);
    rows_text_data(NULL, 1, core_str_from_cstr("x"));
    rows_unsigned_data(NULL, 1, 1);
}

CTEST_SUITE("rows_collect",
            {"a_reply_with_data_cells_is_byte_for_byte_the_reply_without_them",
             t_a_reply_with_data_cells_is_byte_for_byte_the_reply_without_them},
            {"collecting_writes_the_data_cells_too", t_collecting_writes_the_data_cells_too},
            {"a_data_cell_opens_a_row_and_changes_no_width", t_a_data_cell_opens_a_row_and_changes_no_width},
            {"a_data_cell_without_collecting_opens_no_row", t_a_data_cell_without_collecting_opens_no_row},
            {"text_rendering_refuses_a_data_cell", t_text_rendering_refuses_a_data_cell},
            {"what_does_not_fit_is_refused_and_nothing_is_written_past_the_end",
             t_what_does_not_fit_is_refused_and_nothing_is_written_past_the_end},
            {"collecting_never_takes_the_flat_form", t_collecting_never_takes_the_flat_form},
            {"a_class_left_out_takes_no_room", t_a_class_left_out_takes_no_room},
            {"a_reply_that_holds_a_class_left_out_is_found", t_a_reply_that_holds_a_class_left_out_is_found},
            {"nothing_to_collect_from_is_refused", t_nothing_to_collect_from_is_refused})
