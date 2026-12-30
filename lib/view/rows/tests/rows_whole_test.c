#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { WHOLE_TAIL_BYTES = 1024, WHOLE_TEXT_BYTES = 2048, WHOLE_SHAPE = 1, WHOLE_OUTER = 1, WHOLE_INNER = 2 };

typedef struct whole_calls {
    uint32_t shown_count;
    uint32_t whole_count;
    uint8_t last_kind;
    uint8_t reserved[3];
} whole_calls;

static unsigned char whole_tail[WHOLE_TAIL_BYTES];
static char whole_json[WHOLE_TEXT_BYTES];
static char whole_masked[WHOLE_TEXT_BYTES];

static core_str_t whole_shown_cb(void *context, uint8_t kind, core_str_t text) {
    whole_calls *calls = context;
    calls->shown_count++;
    calls->last_kind = kind;
    return text;
}

static core_str_t whole_full_cb(void *context, uint8_t kind, core_str_t text) {
    whole_calls *calls = context;
    calls->whole_count++;
    calls->last_kind = kind;
    return text;
}

static rows_field whole_field(const char *name, uint8_t key, uint8_t kind, uint8_t whole) {
    return (rows_field){.name = name,
                        .shape = WHOLE_SHAPE,
                        .key = key,
                        .kind = kind,
                        .rank = ROWS_RANK_ALWAYS,
                        .class = ROWS_CLASS_OPEN,
                        .whole = whole,
                        .label = "Text"};
}

static bool whole_table_ok(const rows_field *columns, uint16_t count) {
    rows_table table = {.columns = columns, .shape = WHOLE_SHAPE, .column_count = count};
    return rows_table_sound(&table);
}

static void t_whole_sound_and_unsound_tables(ctest_t *test) {
    rows_field good[1] = {whole_field("body", 1, ROWS_COLUMN_WORDS, 1)};
    rows_field untold[1] = {{.name = "body", .shape = WHOLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .whole = 1}};
    rows_field bad_val[1] = {whole_field("body", 1, ROWS_COLUMN_WORDS, 2)};
    rows_field bad_max[1] = {whole_field("body", 1, ROWS_COLUMN_WORDS, 255)};
    rows_field paired[2] = {whole_field("target", 2, ROWS_COLUMN_STATE, 0), whole_field("body", 1, ROWS_COLUMN_WORDS, 1)};
    CHECK(test, whole_table_ok(good, 1));
    CHECK(test, whole_table_ok(untold, 1));
    CHECK(test, !whole_table_ok(bad_val, 1));
    CHECK(test, !whole_table_ok(bad_max, 1));
    paired[1].words_of = 2;
    CHECK(test, !whole_table_ok(paired, 2));
    paired[1].whole = 0;
    CHECK(test, whole_table_ok(paired, 2));
}

static void t_whole_refused_on_other_kinds(ctest_t *test) {
    for (uint8_t kind = ROWS_COLUMN_IDENTITY; kind <= ROWS_COLUMN_LINK; kind++) {
        rows_field column = whole_field("item", 1, kind, 1);
        CHECK(test, !whole_table_ok(&column, 1));
        column.whole = 0;
        CHECK(test, whole_table_ok(&column, 1));
    }
}

static void whole_fill_two(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, WHOLE_SHAPE);
    rows_text_data(builder, 1, core_str_from_cstr("short\nline"));
    rows_text_data(builder, 2, core_str_from_cstr("whole\nbody"));
}

static bool whole_write_table(const rows_table *table, rows_words *words, core_buf_t *out, rows_fill_fn fill) {
    rows_reply reply = {.fill = fill, .table = table};
    uint32_t bytes = 0;
    rows_data data;
    rows_place place = {0};
    json_writer_t writer;
    if (!rows_collect(&reply, whole_tail, sizeof whole_tail, &bytes)) return false;
    if (!rows_data_open(&data, whole_tail, bytes, table) || !rows_data_next(&data, &place)) return false;
    if (!core_buf_init(out, whole_json, sizeof whole_json) || !json_w_init(&writer, out)) return false;
    return rows_data_write(&data, place, words, &writer);
}

static void t_whole_cell_calls_shown_whole_once(ctest_t *test) {
    static const rows_field columns[2] = {
        {.name = "title", .shape = WHOLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Title"},
        {.name = "body", .shape = WHOLE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .whole = 1, .label = "Body"},
    };
    const rows_table table = {.columns = columns, .shape = WHOLE_SHAPE, .column_count = 2};
    whole_calls calls = {0};
    core_buf_t out;
    rows_words words = {.place = whole_masked,
                        .capacity = sizeof whole_masked,
                        .shown = whole_shown_cb,
                        .shown_whole = whole_full_cb,
                        .context = &calls,
                        .broken = core_str_from_cstr("(broken)")};
    CHECK(test, whole_write_table(&table, &words, &out, whole_fill_two));
    CHECK_EQ_U64(test, calls.shown_count, 1);
    CHECK_EQ_U64(test, calls.whole_count, 1);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"title\":\"short\\u000aline\",\"body\":\"whole\\u000abody\"}");
}

static void t_whole_cell_without_shown_whole_uses_shown(ctest_t *test) {
    static const rows_field columns[2] = {
        {.name = "title", .shape = WHOLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Title"},
        {.name = "body", .shape = WHOLE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .whole = 1, .label = "Body"},
    };
    const rows_table table = {.columns = columns, .shape = WHOLE_SHAPE, .column_count = 2};
    whole_calls calls = {0};
    core_buf_t out;
    rows_words words = {.place = whole_masked,
                        .capacity = sizeof whole_masked,
                        .shown = whole_shown_cb,
                        .context = &calls,
                        .broken = core_str_from_cstr("(broken)")};
    CHECK(test, whole_write_table(&table, &words, &out, whole_fill_two));
    CHECK_EQ_U64(test, calls.shown_count, 2);
    CHECK_EQ_U64(test, calls.whole_count, 0);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"title\":\"short\\u000aline\",\"body\":\"whole\\u000abody\"}");
}

static void whole_fill_unreadable(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, WHOLE_SHAPE);
    rows_text_data(builder, 1, core_str_from_cstr("bad\xc3"));
    rows_text_data(builder, 2, core_str_from_cstr("bad\xc3"));
}

static void t_unreadable_text_reaches_only_shown_whole(ctest_t *test) {
    static const rows_field columns[2] = {
        {.name = "title", .shape = WHOLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Title"},
        {.name = "body", .shape = WHOLE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .whole = 1, .label = "Body"},
    };
    const rows_table table = {.columns = columns, .shape = WHOLE_SHAPE, .column_count = 2};
    whole_calls calls = {0};
    core_buf_t out;
    rows_words words = {.place = whole_masked,
                        .capacity = sizeof whole_masked,
                        .shown = whole_shown_cb,
                        .shown_whole = whole_full_cb,
                        .context = &calls,
                        .broken = core_str_from_cstr("(broken)")};
    CHECK(test, whole_write_table(&table, &words, &out, whole_fill_unreadable));
    CHECK_EQ_U64(test, calls.shown_count, 0);
    CHECK_EQ_U64(test, calls.whole_count, 1);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"title\":\"(broken)\",\"body\":\"(broken)\"}");
}

static void whole_fill_number_in_whole(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, WHOLE_SHAPE);
    rows_unsigned_data(builder, 1, 42);
}

static void t_whole_number_cell_calls_shown_whole(ctest_t *test) {
    static const rows_field columns[1] = {
        {.name = "body", .shape = WHOLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .whole = 1, .label = "Body"},
    };
    const rows_table table = {.columns = columns, .shape = WHOLE_SHAPE, .column_count = 1};
    whole_calls calls = {0};
    core_buf_t out;
    rows_words words = {.place = whole_masked,
                        .capacity = sizeof whole_masked,
                        .shown = whole_shown_cb,
                        .shown_whole = whole_full_cb,
                        .context = &calls,
                        .broken = core_str_from_cstr("(broken)")};
    CHECK(test, whole_write_table(&table, &words, &out, whole_fill_number_in_whole));
    CHECK_EQ_U64(test, calls.shown_count, 0);
    CHECK_EQ_U64(test, calls.whole_count, 1);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"body\":\"42\"}");
}

static void t_whole_survives_field_copy_and_join_table(ctest_t *test) {
    static const rows_field original[2] = {
        {.name = "id", .shape = WHOLE_OUTER, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = 1, .label = "Post"},
        {.name = "body", .shape = WHOLE_INNER, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .whole = 1, .label = "Body"},
    };
    rows_field copied[2];
    copied[0] = original[0];
    copied[1] = original[1];
    CHECK_EQ_U64(test, copied[1].whole, 1);
    CHECK_EQ_U64(test, copied[0].whole, 0);
    static const rows_list lists[1] = {{.name = "items", .shape = WHOLE_INNER, .parent = WHOLE_OUTER}};
    const rows_table joined = {.columns = copied, .lists = lists, .shape = WHOLE_OUTER, .column_count = 2, .list_count = 1};
    CHECK(test, rows_table_sound(&joined));
    CHECK_EQ_U64(test, rows_table_column(&joined, WHOLE_INNER, core_str_from_cstr("body"))->whole, 1);
}

CTEST_SUITE("rows_whole", {"whole_sound_and_unsound_tables", t_whole_sound_and_unsound_tables},
            {"whole_refused_on_other_kinds", t_whole_refused_on_other_kinds},
            {"whole_cell_calls_shown_whole_once", t_whole_cell_calls_shown_whole_once},
            {"whole_cell_without_shown_whole_uses_shown", t_whole_cell_without_shown_whole_uses_shown},
            {"unreadable_text_reaches_only_shown_whole", t_unreadable_text_reaches_only_shown_whole},
            {"whole_number_cell_calls_shown_whole", t_whole_number_cell_calls_shown_whole},
            {"whole_survives_field_copy_and_join_table", t_whole_survives_field_copy_and_join_table})
