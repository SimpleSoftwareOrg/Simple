#include "apps/club/face/waits/waits.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { WAITS_TEST_BYTES = 65536, WAITS_TEST_WORDS = 512, WAITS_TEST_POST_SHAPE = 1 };

typedef struct waits_test_spec {
    uint32_t count;
    uint32_t rest;
    uint32_t post_count;
    bool read;
    bool post_read;
    uint8_t reserved[2];
} waits_test_spec;

static const rows_field waits_test_post_cols[2] = {
    {.name = "id", .shape = WAITS_TEST_POST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "count", .shape = WAITS_TEST_POST_SHAPE, .key = 2, .kind = ROWS_COLUMN_NUMBER,
     .label = "Waiting", .fact = "How many posts wait", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};
static const rows_table waits_test_post_table = {
    .columns = waits_test_post_cols, .shape = WAITS_TEST_POST_SHAPE, .column_count = 2};

static unsigned char waits_test_src[WAITS_TEST_BYTES];
static unsigned char waits_test_post_src[WAITS_TEST_BYTES];
static unsigned char waits_test_out[WAITS_TEST_BYTES];
static char waits_test_json[WAITS_TEST_BYTES];
static char waits_test_words[WAITS_TEST_WORDS];
static uint32_t waits_test_out_bytes;
static bool waits_test_cut;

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

static void waits_test_fill_post(rows *builder, const void *subject) {
    const waits_test_spec *spec = subject;
    if (spec->post_count == 0u) return;
    rows_begin(builder, WAITS_TEST_POST_SHAPE);
    rows_text_data(builder, 1u, core_str_from_cstr("waiting"));
    rows_unsigned_data(builder, 2u, spec->post_count);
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

static const char *waits_test_run(const waits_test_spec *spec) {
    rows_data articles;
    rows_data posts;
    uint32_t src_bytes = 0u;
    uint32_t post_bytes = 0u;
    rows_reply src_reply = {.fill = waits_test_fill_src, .subject = spec};
    rows_reply post_reply = {.fill = waits_test_fill_post, .subject = spec};
    waits_ask ask = {.articles = &articles, .posts = &posts, .articles_read = spec->read,
                     .articles_cut = waits_test_cut, .posts_read = spec->post_read};
    rows_reply out_reply = {.fill = waits_test_join, .subject = &ask};
    if (!rows_collect(&src_reply, waits_test_src, sizeof waits_test_src, &src_bytes)) return "bad src";
    if (!rows_collect(&post_reply, waits_test_post_src, sizeof waits_test_post_src, &post_bytes)) return "bad post";
    if (!rows_data_open(&articles, waits_test_src, src_bytes, &knowhow_keep_page_table)) return "bad read";
    if (!rows_data_open(&posts, waits_test_post_src, post_bytes, &waits_test_post_table)) return "bad post read";
    if (!rows_collect(&out_reply, waits_test_out, sizeof waits_test_out, &waits_test_out_bytes)) return "bad out";
    return waits_test_write_json();
}

static void t_waits_table_is_sound_and_links_to_both_pages(ctest_t *test) {
    CHECK(test, rows_table_sound(&waits_table));
    CHECK(test, rows_table_told(&waits_table));
    CHECK(test, rows_table_ids(&waits_table, WAITS_SHAPE));
    CHECK_EQ_STR(test, rows_table_column(&waits_table, WAITS_SHAPE, core_str_from_cstr("to_posts"))->thing, "page_posts");
    CHECK_EQ_STR(test, rows_table_column(&waits_table, WAITS_SHAPE, core_str_from_cstr("to_articles"))->thing, "page_knowhow");
}

static void t_articles_that_wait_are_counted(ctest_t *test) {
    const waits_test_spec three = {.count = 3u, .read = true, .post_read = true};
    const waits_test_spec one = {.count = 1u, .read = true, .post_read = true};
    CHECK_EQ_STR(test, waits_test_run(&three),
                 "[{\"id\":\"waits\",\"posts_count\":0,\"articles_count\":3,\"articles_more\":false,\"to_articles\":\"page_knowhow:all\""
                 ",\"to_posts\":null}]");
    CHECK_EQ_STR(test, waits_test_run(&one),
                 "[{\"id\":\"waits\",\"posts_count\":0,\"articles_count\":1,\"articles_more\":false,\"to_articles\":\"page_knowhow:all\""
                 ",\"to_posts\":null}]");
}

static void t_posts_that_wait_are_counted(ctest_t *test) {
    const waits_test_spec both = {.count = 3u, .post_count = 2u, .read = true, .post_read = true};
    const waits_test_spec posts_only = {.post_count = 1u, .read = true, .post_read = true};
    CHECK_EQ_STR(test, waits_test_run(&both),
                 "[{\"id\":\"waits\",\"posts_count\":2,\"articles_count\":3,\"articles_more\":false,\"to_posts\":\"page_posts:all\""
                 ",\"to_articles\":\"page_knowhow:all\"}]");
    CHECK_EQ_STR(test, waits_test_run(&posts_only),
                 "[{\"id\":\"waits\",\"posts_count\":1,\"articles_count\":0,\"articles_more\":false,\"to_posts\":\"page_posts:all\""
                 ",\"to_articles\":null}]");
}

static void t_what_was_not_read_is_not_known(ctest_t *test) {
    const waits_test_spec no_posts = {.count = 3u, .post_count = 2u, .read = true};
    const waits_test_spec no_articles = {.count = 3u, .post_count = 2u, .post_read = true};
    const waits_test_spec neither = {.count = 3u, .post_count = 2u};
    CHECK_EQ_STR(test, waits_test_run(&no_posts),
                 "[{\"id\":\"waits\",\"articles_count\":3,\"articles_more\":false,\"to_articles\":\"page_knowhow:all\",\"posts_count\":null"
                 ",\"to_posts\":null}]");
    CHECK_EQ_STR(test, waits_test_run(&no_articles),
                 "[{\"id\":\"waits\",\"posts_count\":2,\"to_posts\":\"page_posts:all\",\"articles_count\":null,\"articles_more\":null"
                 ",\"to_articles\":null}]");
    CHECK_EQ_STR(test, waits_test_run(&neither), "[]");
}

static void t_nothing_waits_is_no_row(ctest_t *test) {
    const waits_test_spec spec = {.count = 0u, .read = true, .post_read = true};
    CHECK_EQ_STR(test, waits_test_run(&spec), "[]");
}

static void t_forty_and_more(ctest_t *test) {
    const waits_test_spec exact = {.count = 40u, .read = true};
    const waits_test_spec more[3] = {{.count = 40u, .rest = 1u, .read = true}, {.count = 41u, .read = true}, {.count = 200u, .read = true}};
    CHECK_EQ_STR(test, waits_test_run(&exact),
                 "[{\"id\":\"waits\",\"articles_count\":40,\"articles_more\":false,\"to_articles\":\"page_knowhow:all\",\"posts_count\":null"
                 ",\"to_posts\":null}]");
    for (size_t index = 0; index < 3; index++) {
        CHECK_EQ_STR(test, waits_test_run(&more[index]),
                     "[{\"id\":\"waits\",\"articles_count\":40,\"articles_more\":true,\"to_articles\":\"page_knowhow:all\",\"posts_count\":null"
                     ",\"to_posts\":null}]");
    }
}

static void t_a_read_that_was_cut_says_there_are_more(ctest_t *test) {
    const waits_test_spec three = {.count = 3u, .read = true};
    const waits_test_spec none = {.read = true};
    waits_test_cut = true;
    CHECK_EQ_STR(test, waits_test_run(&three),
                 "[{\"id\":\"waits\",\"articles_count\":3,\"articles_more\":true,\"to_articles\":\"page_knowhow:all\",\"posts_count\":null"
                 ",\"to_posts\":null}]");
    CHECK_EQ_STR(test, waits_test_run(&none), "[]");
    waits_test_cut = false;
}

static void t_unread_or_null_emits_nothing(ctest_t *test) {
    const waits_test_spec unread = {.count = 3u, .read = false};
    waits_ask empty = {.articles = NULL, .posts = NULL, .articles_read = true, .posts_read = true};
    rows_reply out_reply = {.fill = waits_test_join, .subject = &empty};
    CHECK_EQ_STR(test, waits_test_run(&unread), "[]");
    CHECK(test, rows_collect(&out_reply, waits_test_out, sizeof waits_test_out, &waits_test_out_bytes));
    CHECK_EQ_STR(test, waits_test_write_json(), "[]");
    out_reply.subject = NULL;
    CHECK(test, rows_collect(&out_reply, waits_test_out, sizeof waits_test_out, &waits_test_out_bytes));
    CHECK_EQ_STR(test, waits_test_write_json(), "[]");
}

CTEST_SUITE("waits",
            {"waits_table_is_sound_and_links_to_both_pages", t_waits_table_is_sound_and_links_to_both_pages},
            {"articles_that_wait_are_counted", t_articles_that_wait_are_counted},
            {"posts_that_wait_are_counted", t_posts_that_wait_are_counted},
            {"what_was_not_read_is_not_known", t_what_was_not_read_is_not_known},
            {"nothing_waits_is_no_row", t_nothing_waits_is_no_row},
            {"forty_and_more", t_forty_and_more},
            {"a_read_that_was_cut_says_there_are_more", t_a_read_that_was_cut_says_there_are_more},
            {"unread_or_null_emits_nothing", t_unread_or_null_emits_nothing})
