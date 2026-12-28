#include "apps/club/face/waits/waits.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { WAITS_TEST_BYTES = 65536, WAITS_TEST_WORDS = 512 };

typedef struct waits_test_spec {
    uint32_t count;
    uint32_t rest;
    bool read;
    uint8_t reserved[7];
} waits_test_spec;

static unsigned char waits_test_src[WAITS_TEST_BYTES];
static unsigned char waits_test_out[WAITS_TEST_BYTES];
static char waits_test_json[WAITS_TEST_BYTES];
static char waits_test_words[WAITS_TEST_WORDS];
static uint32_t waits_test_out_bytes;

static void waits_test_fill_src(rows *builder, const void *subject) {
    const waits_test_spec *spec = subject;
    for (uint32_t index = 0u; index < spec->count; index++) {
        char number[16];
        core_buf_t out;
        (void)core_buf_init(&out, number, sizeof number);
        core_buf_put_u64(&out, (uint64_t)index + 1u);
        rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE);
        rows_text_data(builder, KNOWHOW_COLUMNS_KEY_ID, core_buf_str(&out));
    }
    rows_rest(builder, KNOWHOW_COLUMNS_SHAPE_PAGE, spec->rest);
}

static void waits_test_join(rows *builder, const void *subject) {
    waits_fill(builder, subject);
}

static core_str_t waits_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *waits_test_write_json(void) {
    rows_data data;
    rows_place place = {0};
    rows_words words = {.place = waits_test_words, .capacity = sizeof waits_test_words,
                        .shown = waits_test_shown, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    json_writer_t writer;
    memset(waits_test_json, 0, sizeof waits_test_json);
    if (!rows_data_open(&data, waits_test_out, waits_test_out_bytes, &waits_table)) return "bad open";
    if (!core_buf_init(&out, waits_test_json, sizeof waits_test_json - 1u) || !json_w_init(&writer, &out)) return "bad buf";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer) ? waits_test_json : "bad json";
}

static bool waits_test_cut;

static const char *waits_test_run(const waits_test_spec *spec) {
    rows_data source;
    uint32_t src_bytes = 0;
    rows_reply src_reply = {.fill = waits_test_fill_src, .subject = spec};
    waits_ask ask = {.articles = &source, .articles_read = spec->read, .articles_cut = waits_test_cut};
    rows_reply out_reply = {.fill = waits_test_join, .subject = &ask};
    if (!rows_collect(&src_reply, waits_test_src, sizeof waits_test_src, &src_bytes)) return "bad src";
    if (!rows_data_open(&source, waits_test_src, src_bytes, &knowhow_keep_page_table)) return "bad read";
    if (!rows_collect(&out_reply, waits_test_out, sizeof waits_test_out, &waits_test_out_bytes)) return "bad out";
    return waits_test_write_json();
}

static void t_waits_table_is_sound_and_links_to_knowhow(ctest_t *test) {
    CHECK(test, rows_table_sound(&waits_table));
    CHECK(test, rows_table_told(&waits_table));
    CHECK(test, rows_table_ids(&waits_table, WAITS_SHAPE_OUTER));
    CHECK(test, rows_table_ids(&waits_table, WAITS_SHAPE_ROW));
    CHECK_EQ_STR(test, waits_table.columns[4].thing, "page_knowhow");
}

static void t_three_articles_wait(ctest_t *test) {
    const waits_test_spec spec = {.count = 3u, .rest = 0u, .read = true};
    CHECK_EQ_STR(test, waits_test_run(&spec),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"3 articles to read\",\"to\":\"page_knowhow:all\"}]}]");
}

static void t_one_article(ctest_t *test) {
    const waits_test_spec spec = {.count = 1u, .rest = 0u, .read = true};
    CHECK_EQ_STR(test, waits_test_run(&spec),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"1 article to read\",\"to\":\"page_knowhow:all\"}]}]");
}

static void t_nothing_waits_is_no_outer_row(ctest_t *test) {
    const waits_test_spec spec = {.count = 0u, .rest = 0u, .read = true};
    CHECK_EQ_STR(test, waits_test_run(&spec), "[]");
}

static void t_forty_and_more(ctest_t *test) {
    const waits_test_spec exact = {.count = 40u, .rest = 0u, .read = true};
    const waits_test_spec over_rest = {.count = 40u, .rest = 1u, .read = true};
    const waits_test_spec over_rows = {.count = 41u, .rest = 0u, .read = true};
    CHECK_EQ_STR(test, waits_test_run(&exact),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"40 articles to read\",\"to\":\"page_knowhow:all\"}]}]");
    CHECK_EQ_STR(test, waits_test_run(&over_rest),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"More than 40 articles to read\",\"to\":\"page_knowhow:all\"}]}]");
    CHECK_EQ_STR(test, waits_test_run(&over_rows),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"More than 40 articles to read\",\"to\":\"page_knowhow:all\"}]}]");
}

static void t_a_read_that_was_cut_says_more_than(ctest_t *test) {
    const waits_test_spec three = {.count = 3u, .read = true};
    const waits_test_spec none = {.read = true};
    waits_test_cut = true;
    CHECK_EQ_STR(test, waits_test_run(&three),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"More than 3 articles to read\",\"to\":\"page_knowhow:all\"}]}]");
    CHECK_EQ_STR(test, waits_test_run(&none), "[]");
    waits_test_cut = false;
}

static void t_unread_or_null_emits_nothing(ctest_t *test) {
    const waits_test_spec unread = {.count = 3u, .rest = 0u, .read = false};
    waits_ask empty = {.articles = NULL, .articles_read = true};
    rows_reply out_reply = {.fill = waits_test_join, .subject = &empty};
    CHECK_EQ_STR(test, waits_test_run(&unread), "[]");
    CHECK(test, rows_collect(&out_reply, waits_test_out, sizeof waits_test_out, &waits_test_out_bytes));
    CHECK_EQ_STR(test, waits_test_write_json(), "[]");
    out_reply.subject = NULL;
    CHECK(test, rows_collect(&out_reply, waits_test_out, sizeof waits_test_out, &waits_test_out_bytes));
    CHECK_EQ_STR(test, waits_test_write_json(), "[]");
}

static void t_many_rows_stop_at_forty_plus_one(ctest_t *test) {
    const waits_test_spec hostile = {.count = 200u, .rest = 0u, .read = true};
    CHECK_EQ_STR(test, waits_test_run(&hostile),
                 "[{\"id\":\"waits\",\"rows\":[{\"id\":\"articles\",\"text\":\"More than 40 articles to read\",\"to\":\"page_knowhow:all\"}]}]");
}

CTEST_SUITE("waits",
            {"waits_table_is_sound_and_links_to_knowhow", t_waits_table_is_sound_and_links_to_knowhow},
            {"three_articles_wait", t_three_articles_wait},
            {"one_article", t_one_article},
            {"nothing_waits_is_no_outer_row", t_nothing_waits_is_no_outer_row},
            {"forty_and_more", t_forty_and_more},
            {"a_read_that_was_cut_says_more_than", t_a_read_that_was_cut_says_more_than},
            {"unread_or_null_emits_nothing", t_unread_or_null_emits_nothing},
            {"many_rows_stop_at_forty_plus_one", t_many_rows_stop_at_forty_plus_one})
