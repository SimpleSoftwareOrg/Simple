#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/blockpage/rest/blockpage_rest.h"
#include "lib/view/screendoc/screendoc.h"

enum { REST_TEST_BUF = 4096, REST_TEST_ARENA = 32768 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char rest_test_arena_bytes[REST_TEST_ARENA];
static char rest_test_data[REST_TEST_BUF];
static char rest_test_words[REST_TEST_BUF];
static char rest_test_text[REST_TEST_BUF];

static const json_value_t *blockpage_rest_test_json(const char *text) {
    core_arena_t arena;
    const json_value_t *value = NULL;
    (void)core_arena_init(&arena, rest_test_arena_bytes, sizeof rest_test_arena_bytes);
    if (json_parse(&arena, core_str_from_cstr(text), NULL, (json_output_t){&value, NULL}) != JSON_OK) return NULL;
    return value;
}

static const char *blockpage_rest_test_button(uint64_t left, uint64_t batch, bool known) {
    core_buf_t out;
    (void)core_buf_init(&out, rest_test_words, sizeof rest_test_words);
    blockpage_rest_button_words(&out, left, batch, known);
    return core_buf_cstr(&out);
}

static void t_button_words_cover_every_count_and_batch_edge(ctest_t *test) {
    CHECK_EQ_STR(test, blockpage_rest_test_button(0, 10, true), "");
    CHECK_EQ_STR(test, blockpage_rest_test_button(1, 10, true), "Show 1 more");
    CHECK_EQ_STR(test, blockpage_rest_test_button(3, 10, true), "Show 3 more");
    CHECK_EQ_STR(test, blockpage_rest_test_button(10, 10, true), "Show 10 more");
    CHECK_EQ_STR(test, blockpage_rest_test_button(11, 10, true), "Show the next 10 of 11");
    CHECK_EQ_STR(test, blockpage_rest_test_button(34, 10, true), "Show the next 10 of 34");
    CHECK_EQ_STR(test, blockpage_rest_test_button(40, 40, true), "Show 40 more");
    CHECK_EQ_STR(test, blockpage_rest_test_button(41, 40, true), "Show the next 40 of 41");
    CHECK_EQ_STR(test, blockpage_rest_test_button(0, 10, false), "Show the next ones");
    CHECK_EQ_STR(test, blockpage_rest_test_button(12, 10, false), "Show the next ones");
}

static void t_batch_reads_source_rows_and_clamps_invalid_values(ctest_t *test) {
    CHECK_EQ_U64(test, blockpage_rest_batch(NULL, 0), 40);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{}"), 0), 40);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":1}"), 0), 1);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":10}"), 0), 10);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":40}"), 0), 40);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":0}"), 0), 40);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":41}"), 0), 40);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":10}"), 5), 5);
    CHECK_EQ_U64(test, blockpage_rest_batch(blockpage_rest_test_json("{\"rows\":10}"), 11), 10);
    CHECK_EQ_U64(test, blockpage_rest_batch(NULL, 5), 5);
    CHECK_EQ_U64(test, blockpage_rest_batch(NULL, 41), 40);
}

static void blockpage_rest_test_out_init(blockpage_rest_out *out, core_buf_t *data, core_buf_t *words, core_buf_t *text) {
    (void)core_buf_init(data, rest_test_data, sizeof rest_test_data);
    (void)core_buf_init(words, rest_test_words, sizeof rest_test_words);
    (void)core_buf_init(text, rest_test_text, sizeof rest_test_text);
    *out = (blockpage_rest_out){.data = data, .words = words, .text = text};
}

static void t_write_handles_empty_shown_none_left_and_sentence(ctest_t *test) {
    const json_value_t *fixture = blockpage_rest_test_json("{\"list\":[{\"id\":\"n1\"}],\"source\":{\"rows\":10}}");
    screenframe_source src = {.rows = json_obj_get(fixture, core_str_from_cstr("list")), .one = core_str_from_cstr("night"),
                              .many = core_str_from_cstr("nights"), .rest = 3};
    blockpage_rest_ask ask = {.rows = &src, .source_value = json_obj_get(fixture, core_str_from_cstr("source")), .key = core_str_from_cstr("b1"),
                              .source = core_str_from_cstr("nights"), .list = core_str_from_cstr("b1"), .shown = 0, .next_answered = true, .first = true};
    core_buf_t data;
    core_buf_t words;
    core_buf_t text;
    blockpage_rest_out out;
    blockpage_rest_test_out_init(&out, &data, &words, &text);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 0);
    CHECK_EQ_STR(test, core_buf_cstr(&data), ",\"more\":[]");
    ask.shown = 1;
    core_buf_truncate(&data, 0);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 0);
    CHECK_EQ_STR(test, core_buf_cstr(&data), ",\"more\":[]");
    src.cut = true;
    src.rest = 34;
    core_buf_truncate(&data, 0);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 5);
    CHECK(test, strstr(core_buf_cstr(&data), ",\"more\":[{\"id\":\"b1.nights\",\"words\":\"Show the next 10 of 34\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&data), "\"note\":[],\"next\":[{\"id\":\"press\",\"list\":\"b1\",\"after\":\"n1\","
                                             "\"words\":\"Show the next 10 of 34\"}]") != NULL);
    ask.next_answered = false;
    core_buf_truncate(&data, 0);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 5);
    CHECK(test, strstr(core_buf_cstr(&data), "\"note\":[{\"words\":\"34 more nights. Ask an owner of the club.\"}],\"next\":[]") != NULL);
}

static void t_write_handles_unknown_rest_and_numeric_row_id(ctest_t *test) {
    const json_value_t *rows = blockpage_rest_test_json("[{\"id\":42}]");
    screenframe_source src = {.rows = rows, .one = core_str_from_cstr("night"), .many = core_str_from_cstr("nights"), .cut = true, .rest = 0};
    blockpage_rest_ask ask = {.rows = &src, .key = core_str_from_cstr("b2"), .source = core_str_from_cstr("nights"),
                              .list = core_str_from_cstr("b2_nights"), .shown = 1, .next_answered = true, .first = false};
    core_buf_t data;
    core_buf_t words;
    core_buf_t text;
    blockpage_rest_out out;
    blockpage_rest_test_out_init(&out, &data, &words, &text);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 5);
    CHECK(test, strstr(core_buf_cstr(&data), ",\"more\":[{\"id\":\"b2.nights\",\"words\":\"Show the next ones\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&data), "\"note\":[],\"next\":[{\"id\":\"press\",\"list\":\"b2_nights\",\"after\":\"42\","
                                             "\"words\":\"Show the next ones\"}]") != NULL);
    ask.next_answered = false;
    core_buf_truncate(&data, 0);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 5);
    CHECK(test, strstr(core_buf_cstr(&data), "\"note\":[{\"words\":\"There are more nights. Ask an owner of the club.\"}],\"next\":[]") != NULL);
}

static void t_rows_without_a_name_get_no_sentence(ctest_t *test) {
    const json_value_t *rows = blockpage_rest_test_json("[{\"id\":\"month\"}]");
    screenframe_source src = {.rows = rows, .cut = true, .rest = 0};
    blockpage_rest_ask ask = {.rows = &src, .key = core_str_from_cstr("b1"), .source = core_str_from_cstr("month"),
                              .list = core_str_from_cstr("b1"), .shown = 1, .next_answered = false, .first = true};
    core_buf_t data;
    core_buf_t words;
    core_buf_t text;
    blockpage_rest_out out;
    blockpage_rest_test_out_init(&out, &data, &words, &text);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 0);
    CHECK_EQ_STR(test, core_buf_cstr(&data), ",\"more\":[]");
    src.many = core_str_from_cstr("nights");
    core_buf_truncate(&data, 0);
    CHECK_EQ_U64(test, blockpage_rest_write(&ask, &out), 5);
}

static void t_parts_keep_borderless_button_and_next_action(ctest_t *test) {
    core_buf_t out;
    (void)core_buf_init(&out, rest_test_data, sizeof rest_test_data);
    blockpage_rest_parts(&out);
    const char *text = core_buf_cstr(&out);
    CHECK(test, strstr(text, "\"id\":\"_next\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"_next__t\"") != NULL);
    CHECK(test, strstr(text, "\"action\":{\"event\":{\"name\":\"_next\",\"context\":"
                             "{\"list\":{\"@path\":\"list\"},\"after\":{\"@path\":\"after\"}}}}") != NULL);
    const char *words = "{\"id\":\"_next__t\",\"component\":\"Text\",\"juiTone\":\"accent\",\"juiVerbatim\":true,"
                        "\"text\":{\"@path\":\"words\"}}";
    const char *found = strstr(text, words);
    CHECK(test, found != NULL && strstr(found + 1, words) == NULL);
    CHECK(test, strstr(text, "{\"id\":\"_more__t\",\"component\":\"Text\",\"variant\":\"caption\",\"juiVerbatim\":true,"
                             "\"text\":{\"@path\":\"words\"}}") != NULL);
}

CTEST_SUITE("blockpage_rest",
            {"button_words_cover_every_count_and_batch_edge", t_button_words_cover_every_count_and_batch_edge},
            {"batch_reads_source_rows_and_clamps_invalid_values", t_batch_reads_source_rows_and_clamps_invalid_values},
            {"write_handles_empty_shown_none_left_and_sentence", t_write_handles_empty_shown_none_left_and_sentence},
            {"write_handles_unknown_rest_and_numeric_row_id", t_write_handles_unknown_rest_and_numeric_row_id},
            {"rows_without_a_name_get_no_sentence", t_rows_without_a_name_get_no_sentence},
            {"parts_keep_borderless_button_and_next_action", t_parts_keep_borderless_button_and_next_action})
