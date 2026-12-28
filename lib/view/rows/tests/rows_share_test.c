#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { SHARE_TAIL_BYTES = 256, SHARE_TEXT_BYTES = 256, SHARE_WORDS_BYTES = 64 };
enum { KEY_SHARE = 1, KEY_WORDS = 2, KEY_FIGURE = 3, KEY_SECOND = 4, KEY_NONE = 9 };

static const rows_field share_columns[] = {
    {.name = "used", .shape = 1, .key = KEY_SHARE, .kind = ROWS_COLUMN_SHARE, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Used"},
};
static const rows_table share_table = {.columns = share_columns, .shape = 1, .column_count = 1};

static unsigned char share_tail[SHARE_TAIL_BYTES];
static char share_text[SHARE_TEXT_BYTES];
static char share_words[SHARE_WORDS_BYTES];

static rows share_begin(void) {
    rows builder = {.bytes = share_tail, .capacity = SHARE_TAIL_BYTES, .data = true};
    rows_begin(&builder, 1);
    return builder;
}

static core_str_t share_plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static core_str_t share_told(void *context, uint8_t kind, int64_t value) {
    (void)context;
    (void)kind;
    (void)value;
    return core_str_from_cstr("told");
}

static const char *share_json(const rows *builder) {
    rows_words words = {.place = share_words, .capacity = sizeof share_words, .shown = share_plain, .told = share_told,
                        .broken = core_str_from_cstr("(broken)")};
    core_buf_t buffer;
    json_writer_t writer;
    rows_place place = {0};
    rows_data data;
    if (builder->overflow || !rows_data_open(&data, share_tail, builder->used, &share_table)) return "not opened";
    if (!core_buf_init(&buffer, share_text, sizeof share_text) || !json_w_init(&writer, &buffer)) return "no writer";
    if (!rows_data_next(&data, &place) || !rows_data_write(&data, place, &words, &writer)) return "not written";
    return json_w_done(&writer) ? core_buf_cstr(&buffer) : "not done";
}

static const char *share_of(int64_t part, int64_t whole) {
    rows builder = share_begin();
    rows_share(&builder, KEY_SHARE, part, whole);
    return share_json(&builder);
}

static void t_a_share_is_a_whole_number_of_thousandths(ctest_t *test) {
    CHECK_EQ_STR(test, share_of(0, 5), "{\"used\":0}");
    CHECK_EQ_STR(test, share_of(1, 2), "{\"used\":500}");
    CHECK_EQ_STR(test, share_of(2, 3), "{\"used\":666}");
    CHECK_EQ_STR(test, share_of(5, 5), "{\"used\":1000}");
}

static void t_something_is_never_nothing_and_not_all_is_never_all(ctest_t *test) {
    CHECK_EQ_STR(test, share_of(1, INT64_MAX), "{\"used\":1}");
    CHECK_EQ_STR(test, share_of(4999, 5000), "{\"used\":999}");
    CHECK_EQ_STR(test, share_of(INT64_MAX - 1, INT64_MAX), "{\"used\":999}");
}

static void t_the_largest_numbers_do_not_overflow(ctest_t *test) {
    CHECK_EQ_STR(test, share_of(INT64_MAX, INT64_MAX), "{\"used\":1000}");
    CHECK_EQ_STR(test, share_of(INT64_MAX / 2, INT64_MAX), "{\"used\":499}");
    CHECK_EQ_STR(test, share_of(INT64_MAX / 4 * 3, INT64_MAX), "{\"used\":749}");
}

static void t_more_than_the_whole_is_the_whole(ctest_t *test) {
    CHECK_EQ_STR(test, share_of(6, 5), "{\"used\":1000}");
    CHECK_EQ_STR(test, share_of(INT64_MAX, 1), "{\"used\":1000}");
}

static void t_a_loss_is_nothing_of_the_whole(ctest_t *test) {
    CHECK_EQ_STR(test, share_of(-5000, 10000), "{\"used\":0}");
    CHECK_EQ_STR(test, share_of(-1, INT64_MAX), "{\"used\":0}");
    CHECK_EQ_STR(test, share_of(INT64_MIN, 1), "{\"used\":0}");
    CHECK_EQ_STR(test, share_of(INT64_MIN, INT64_MAX), "{\"used\":0}");
}

static void t_a_share_of_no_positive_whole_is_not_known(ctest_t *test) {
    CHECK_EQ_STR(test, share_of(3, 0), "{}");
    CHECK_EQ_STR(test, share_of(0, 0), "{}");
    CHECK_EQ_STR(test, share_of(3, -1), "{}");
    CHECK_EQ_STR(test, share_of(-3, -5), "{}");
    CHECK_EQ_STR(test, share_of(3, INT64_MIN), "{}");
}

static void t_a_share_takes_no_other_value(ctest_t *test) {
    rows builder = share_begin();
    rows_unsigned_data(&builder, KEY_SHARE, 1001);
    CHECK_EQ_STR(test, share_json(&builder), "not written");
    builder = share_begin();
    rows_signed_data(&builder, KEY_SHARE, -1);
    CHECK_EQ_STR(test, share_json(&builder), "not written");
    builder = share_begin();
    rows_signed_data(&builder, KEY_SHARE, 500);
    CHECK_EQ_STR(test, share_json(&builder), "not written");
    builder = share_begin();
    rows_cents_data(&builder, KEY_SHARE, 500);
    CHECK_EQ_STR(test, share_json(&builder), "not written");
    builder = share_begin();
    rows_text_data(&builder, KEY_SHARE, core_str_from_cstr("500"));
    CHECK_EQ_STR(test, share_json(&builder), "not written");
}

static void t_a_text_reply_holds_no_share(ctest_t *test) {
    char place[SHARE_WORDS_BYTES];
    core_buf_t text;
    rows builder = {.bytes = share_tail, .capacity = SHARE_TAIL_BYTES};
    rows_begin(&builder, 1);
    rows_literal(&builder, "Pay: ");
    rows_share(&builder, KEY_SHARE, 1, 2);
    CHECK(test, core_buf_init(&text, place, sizeof place));
    CHECK_EQ_U64(test, rows_render(share_tail, builder.used, &text), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "Pay: ");
}

static void t_a_share_has_a_label_and_is_no_column_of_words(ctest_t *test) {
    rows_field columns[] = {
        share_columns[0],
        {.name = "used_words", .shape = 1, .key = KEY_WORDS, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Used",
         .words_of = KEY_SHARE},
    };
    const rows_table table = {.columns = columns, .shape = 1, .column_count = 2};
    CHECK(test, rows_table_told(&share_table));
    CHECK(test, !rows_table_sound(&table));
    columns[0].kind = ROWS_COLUMN_NUMBER;
    CHECK(test, rows_table_sound(&table));
}

static const rows_field figure_columns[] = {
    {.name = "used", .shape = 1, .key = KEY_SHARE, .kind = ROWS_COLUMN_SHARE, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Used", .words_of = KEY_FIGURE},
    {.name = "pay", .shape = 1, .key = KEY_FIGURE, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Pay"},
    {.name = "pay_words", .shape = 1, .key = KEY_WORDS, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Pay", .words_of = KEY_FIGURE},
    {.name = "again", .shape = 1, .key = KEY_SECOND, .kind = ROWS_COLUMN_SHARE, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Again",
     .words_of = KEY_FIGURE},
};
enum { FIGURE_COLUMNS = 4 };

static void t_a_share_may_name_the_figure_it_comes_from(ctest_t *test) {
    rows_field columns[FIGURE_COLUMNS];
    const rows_table table = {.columns = columns, .shape = 1, .column_count = FIGURE_COLUMNS};
    memcpy(columns, figure_columns, sizeof columns);
    CHECK(test, rows_table_sound(&table));
    columns[1].kind = ROWS_COLUMN_NUMBER;
    CHECK(test, rows_table_sound(&table));
    columns[0].words_of = 0;
    columns[0].class = ROWS_CLASS_OPEN;
    CHECK(test, rows_table_sound(&table));
}

static bool figure_sound_with(uint8_t words_of, uint8_t kind, uint8_t class, uint8_t shape) {
    rows_field columns[2] = {figure_columns[0], figure_columns[1]};
    const rows_table table = {.columns = columns, .shape = 1, .column_count = 2};
    columns[0].words_of = words_of;
    columns[1].kind = kind;
    columns[1].class = class;
    columns[1].shape = shape;
    return rows_table_sound(&table);
}

static void t_a_share_is_refused_a_figure_that_is_none(ctest_t *test) {
    CHECK(test, figure_sound_with(KEY_FIGURE, ROWS_COLUMN_MONEY, ROWS_CLASS_PAY, 1));
    CHECK(test, !figure_sound_with(KEY_NONE, ROWS_COLUMN_MONEY, ROWS_CLASS_PAY, 1));
    CHECK(test, !figure_sound_with(KEY_FIGURE, ROWS_COLUMN_MONEY, ROWS_CLASS_PAY, 2));
    CHECK(test, !figure_sound_with(KEY_SHARE, ROWS_COLUMN_MONEY, ROWS_CLASS_PAY, 1));
    CHECK(test, !figure_sound_with(KEY_FIGURE, ROWS_COLUMN_SHARE, ROWS_CLASS_PAY, 1));
    CHECK(test, !figure_sound_with(KEY_FIGURE, ROWS_COLUMN_DAY, ROWS_CLASS_PAY, 1));
    CHECK(test, !figure_sound_with(KEY_FIGURE, ROWS_COLUMN_WORDS, ROWS_CLASS_PAY, 1));
    CHECK(test, !figure_sound_with(KEY_FIGURE, ROWS_COLUMN_MONEY, ROWS_CLASS_MONEY, 1));
}

CTEST_SUITE("rows_share", {"a_share_is_a_whole_number_of_thousandths", t_a_share_is_a_whole_number_of_thousandths},
            {"something_is_never_nothing_and_not_all_is_never_all", t_something_is_never_nothing_and_not_all_is_never_all},
            {"the_largest_numbers_do_not_overflow", t_the_largest_numbers_do_not_overflow},
            {"more_than_the_whole_is_the_whole", t_more_than_the_whole_is_the_whole},
            {"a_loss_is_nothing_of_the_whole", t_a_loss_is_nothing_of_the_whole},
            {"a_share_of_no_positive_whole_is_not_known", t_a_share_of_no_positive_whole_is_not_known},
            {"a_share_takes_no_other_value", t_a_share_takes_no_other_value},
            {"a_text_reply_holds_no_share", t_a_text_reply_holds_no_share},
            {"a_share_has_a_label_and_is_no_column_of_words", t_a_share_has_a_label_and_is_no_column_of_words},
            {"a_share_may_name_the_figure_it_comes_from", t_a_share_may_name_the_figure_it_comes_from},
            {"a_share_is_refused_a_figure_that_is_none", t_a_share_is_refused_a_figure_that_is_none})
