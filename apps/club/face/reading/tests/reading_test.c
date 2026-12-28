#include "apps/club/face/reading/reading.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { READING_TEST_BYTES = 65536, READING_TEST_WORDS = 1024 };

typedef struct reading_test_list {
    uint32_t count;
    uint32_t rest;
    const char *line_words;
} reading_test_list;

static unsigned char reading_test_src[READING_TEST_BYTES];
static unsigned char reading_test_out[READING_TEST_BYTES];
static char reading_test_json[READING_TEST_BYTES];
static char reading_test_words[READING_TEST_WORDS];
static uint32_t reading_test_bytes;

static core_str_t reading_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void reading_test_fill_src(rows *builder, const void *subject) {
    const reading_test_list *spec = subject;
    char digits[16];
    char link[32];
    for (uint32_t index = 0; index < spec->count; index++) {
        core_buf_t id_buf;
        core_buf_t link_buf;
        (void)core_buf_init(&id_buf, digits, sizeof digits);
        (void)core_buf_init(&link_buf, link, sizeof link);
        core_buf_put_u64(&id_buf, index + 1u);
        core_buf_put_str(&link_buf, core_str_from_cstr("article:"));
        core_buf_put_u64(&link_buf, index + 1u);
        rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE);
        rows_text_data(builder, KNOWHOW_COLUMNS_KEY_ID, core_buf_str(&id_buf));
        rows_text_data(builder, KNOWHOW_COLUMNS_KEY_OPEN, core_buf_str(&link_buf));
        rows_text_data(builder, KNOWHOW_COLUMNS_KEY_TITLE, core_str_from_cstr("Closing"));
        if (spec->line_words != NULL) {
            rows_text_data(builder, KNOWHOW_COLUMNS_KEY_LINE_WORDS, core_str_from_cstr(spec->line_words));
        }
    }
    rows_rest(builder, KNOWHOW_COLUMNS_SHAPE_PAGE, spec->rest);
}

static bool reading_test_cut;

static void reading_test_join_cb(rows *builder, const void *subject) {
    reading_fill(builder, subject, reading_test_cut);
}

static const char *reading_test_run(const reading_test_list *spec) {
    rows_data src;
    rows_data joined;
    rows_place place = {0};
    rows_words words = {.place = reading_test_words,
                        .capacity = sizeof reading_test_words,
                        .shown = reading_test_shown,
                        .broken = core_str_from_cstr("?")};
    core_buf_t out;
    json_writer_t writer;
    uint32_t src_bytes = 0;
    rows_reply given = {.fill = reading_test_fill_src, .subject = spec};
    rows_reply reply = {.fill = reading_test_join_cb, .subject = &src};
    memset(reading_test_json, 0, sizeof reading_test_json);
    if (!rows_collect(&given, reading_test_src, sizeof reading_test_src, &src_bytes)) return "no src";
    if (!rows_data_open(&src, reading_test_src, src_bytes, &knowhow_keep_page_table)) return "bad src";
    if (!rows_collect(&reply, reading_test_out, sizeof reading_test_out, &reading_test_bytes)) return "no join";
    if (!rows_data_open(&joined, reading_test_out, reading_test_bytes, &reading_table)) return "bad join";
    if (!core_buf_init(&out, reading_test_json, sizeof reading_test_json - 1u) || !json_w_init(&writer, &out)) return "no jw";
    json_w_begin_array(&writer);
    while (rows_data_next(&joined, &place)) (void)rows_data_write(&joined, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer) ? reading_test_json : "bad jw";
}

static void t_reading_tables_are_sound(ctest_t *test) {
    CHECK(test, rows_table_sound(&reading_table) && rows_table_told(&reading_table));
    CHECK(test, rows_table_ids(&reading_table, 1) && rows_table_ids(&reading_table, 2));
}

static void t_reading_nothing_gives_no_outer_row(ctest_t *test) {
    reading_test_list empty = {0};
    CHECK_EQ_STR(test, reading_test_run(&empty), "[]");
}

static void t_reading_headline_counts(ctest_t *test) {
    reading_test_list one = {.count = 1, .line_words = "bar \xC2\xB7 22 Jan"};
    reading_test_list three = {.count = 3};
    reading_test_list forty_one = {.count = 40, .rest = 1};
    CHECK(test, strstr(reading_test_run(&one), "\"headline\":\"1 to read\"") != NULL);
    CHECK(test, strstr(reading_test_json, "\"line_words\":\"bar \xC2\xB7 22 Jan\"") != NULL);
    CHECK(test, strstr(reading_test_run(&three), "\"headline\":\"3 to read\"") != NULL);
    CHECK(test, strstr(reading_test_run(&forty_one), "\"headline\":\"More than 40 to read\"") != NULL);
}

static void t_reading_says_when_its_read_was_cut(ctest_t *test) {
    reading_test_list two = {.count = 2};
    reading_test_list empty = {0};
    reading_test_cut = true;
    CHECK(test, strstr(reading_test_run(&two), "\"headline\":\"More than 2 to read\"") != NULL);
    CHECK_EQ_STR(test, reading_test_run(&empty), "[]");
    reading_test_cut = false;
}

CTEST_SUITE("reading",
            {"reading_tables_are_sound", t_reading_tables_are_sound},
            {"reading_nothing_gives_no_outer_row", t_reading_nothing_gives_no_outer_row},
            {"reading_headline_counts", t_reading_headline_counts},
            {"reading_says_when_its_read_was_cut", t_reading_says_when_its_read_was_cut})
