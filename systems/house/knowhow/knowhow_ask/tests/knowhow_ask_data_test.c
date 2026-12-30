#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_data_kit.h"

enum {
    DATA_JSON_ROOM = 16384,
    DATA_ARENA_ROOM = 65536,
    DATA_IDS_MAX = 64,
    DATA_TEST_READER = 10,
    DATA_TEST_CHECKER = 11,
    DATA_TEST_CREATOR = 12
};

static char data_asked[4096];
static char data_json_buf[DATA_JSON_ROOM];
static char data_clean_buf[1024];
static unsigned char data_arena_buf[DATA_ARENA_ROOM];
static knowhow_keep_state data_preset;
static uint32_t data_text_ids[DATA_IDS_MAX];
static uint32_t data_page_ids[DATA_IDS_MAX];

static void knowhow_ask_data_do(uint16_t tool, uint32_t person, const char *args) {
    (void)knowhow_ask_bench_ask_as(tool, person, args);
    (void)knowhow_ask_bench_fold_outputs();
}

static bool knowhow_ask_data_parse_row(const rows_data *data, rows_place place, const char *broken) {
    core_buf_t json_buf;
    json_writer_t writer;
    core_arena_t arena;
    const json_value_t *root = NULL;
    rows_words words = {.place = data_clean_buf, .capacity = sizeof data_clean_buf, .shown = knowhow_ask_dkit_clean_keep,
                        .broken = core_str_from_cstr(broken)};
    if (!core_buf_init(&json_buf, data_json_buf, sizeof data_json_buf) || !json_w_init(&writer, &json_buf)) return false;
    if (!rows_data_write(data, place, &words, &writer) || !json_w_done(&writer)) return false;
    if (!core_arena_init(&arena, data_arena_buf, sizeof data_arena_buf)) return false;
    return json_parse(&arena, core_buf_str(&json_buf), NULL, (json_output_t){&root, NULL}) == JSON_OK;
}

static void knowhow_ask_data_same_ids(ctest_t *test, uint16_t tool, uint32_t person, const char *args) {
    call_reply text_fixed = {0};
    const unsigned char *text_tail = NULL;
    rows_data data;
    core_buf_t buf;
    uint32_t text_count = 0;
    uint32_t page_count = 0;
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(tool, person, knowhow_ask_dkit_text_conn, args), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_reply_raw(&text_fixed, &text_tail));
    CHECK(test, core_buf_init(&buf, data_json_buf, sizeof data_json_buf));
    CHECK_EQ_I64(test, rows_render(text_tail, text_fixed.bytes, &buf), ROWS_RENDERED);
    text_count = knowhow_ask_dkit_text_ids(core_buf_cstr(&buf), tool == KNOWHOW_TOOL_LIST, data_text_ids, DATA_IDS_MAX);
    CHECK(test, knowhow_ask_dkit_ask_open(tool, person, args, &data));
    page_count = knowhow_ask_dkit_page_ids(&data, data_page_ids, DATA_IDS_MAX);
    CHECK_EQ_U64(test, text_count, page_count);
    for (uint32_t idx = 0; idx < text_count && idx < page_count; idx++) {
        CHECK_EQ_U64(test, data_text_ids[idx], data_page_ids[idx]);
    }
}

static void knowhow_ask_data_check_full_cells(ctest_t *test, const rows_data *data, rows_place place, uint32_t art) {
    char want_id[16];
    char want_open[24];
    char want_day[16];
    const char *names[14] = {"id", "open", "title", "tags", "access", "access_words", "changed", "by", "version",
                             "check", "check_words", "read", "read_words", "for_whom"};
    const char *wants[14];
    (void)snprintf(want_id, sizeof want_id, "%u", art);
    (void)snprintf(want_open, sizeof want_open, "article:%u", art);
    (void)snprintf(want_day, sizeof want_day, "%d", knowhow_columns_today(bench_time_us));
    wants[0] = want_id;
    wants[1] = want_open;
    wants[2] = "Closing";
    wants[3] = "bar, cash";
    wants[4] = "staff";
    wants[5] = "Staff";
    wants[6] = want_day;
    wants[7] = "Olga Example";
    wants[8] = "1";
    wants[9] = "checked";
    wants[10] = "Checked";
    wants[11] = "must_read";
    wants[12] = "Must read";
    wants[13] = "everyone, the bar";
    for (uint32_t idx = 0; idx < 14u; idx++) {
        CHECK(test, knowhow_ask_dkit_cell_eq(data, place, names[idx], wants[idx]));
    }
}

static void knowhow_ask_data_table_meta(ctest_t *test) {
    CHECK(test, rows_table_sound(&knowhow_columns_list_table) && rows_table_told(&knowhow_columns_list_table));
    CHECK(test, rows_table_sound(&knowhow_columns_found_table) && rows_table_told(&knowhow_columns_found_table));
    CHECK_EQ_U64(test, knowhow_columns_list_table.column_count, 14);
    CHECK_EQ_U64(test, knowhow_columns_found_table.column_count, 5);
    CHECK_EQ_STR(test, knowhow_columns_list_table.columns[7].name, "by");
    CHECK_EQ_U64(test, knowhow_columns_list_table.columns[7].class, 2);
    CHECK_EQ_STR(test, knowhow_columns_list_table.columns[13].label, "Required for");
    CHECK_EQ_STR(test, knowhow_columns_found_table.columns[4].label, "Text");
}

static void knowhow_ask_data_full_row(ctest_t *test) {
    uint32_t art = 0;
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    art = bench_create("{\"title\":\"Closing\",\"body\":\"Count the till.\",\"tags\":[\"bar\",\"cash\"],\"category\":3}");
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u,\"everyone\":true,\"roles\":[\"bar\"]}", art);
    knowhow_ask_data_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, data_asked);
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u}", art);
    knowhow_ask_data_do(KNOWHOW_TOOL_CHECK, BENCH_OWNER, data_asked);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{}", &data));
    CHECK(test, rows_data_next(&data, &place));
    knowhow_ask_data_check_full_cells(test, &data, place, art);
}

static void knowhow_ask_data_full_search_row(ctest_t *test) {
    uint32_t art = 0;
    char want_id[16];
    char want_open[24];
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    art = bench_create("{\"title\":\"Closing\",\"body\":\"Count the till.\",\"tags\":[\"bar\"]}");
    (void)snprintf(want_id, sizeof want_id, "%u", art);
    (void)snprintf(want_open, sizeof want_open, "article:%u", art);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, "{\"text\":\"till\"}", &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "id", want_id));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "open", want_open));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "title", "Closing"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "hits", "1"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "snippet", "Closing\nCount the till.\n\nbar"));
}

static void knowhow_ask_data_owners_only_hidden(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    const unsigned char *tail = NULL;
    CHECK(test, knowhow_ask_bench_reset());
    for (uint32_t idx = 0; idx < 41u; idx++) {
        (void)snprintf(data_asked, sizeof data_asked, "{\"title\":\"Public %u\",\"body\":\"shared\"}", idx);
        CHECK(test, bench_create(data_asked) != 0u);
    }
    CHECK(test, bench_create("{\"title\":\"ZQ-OWNERS-SECRET\",\"body\":\"shared\",\"access\":\"owners\"}") != 0u);
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(KNOWHOW_TOOL_LIST, BENCH_STAFF, knowhow_ask_dkit_page_conn, "{}"), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_check_page(&knowhow_columns_list_table, &fixed, &data, &tail));
    CHECK_EQ_U64(test, knowhow_ask_dkit_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, KNOWHOW_COLUMNS_SHAPE_ARTICLE), 1);
    CHECK(test, !knowhow_ask_dkit_contains(tail, fixed.bytes, "ZQ-OWNERS-SECRET"));
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, knowhow_ask_dkit_page_conn, "{\"text\":\"shared\"}"), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_check_page(&knowhow_columns_found_table, &fixed, &data, &tail));
    CHECK_EQ_U64(test, knowhow_ask_dkit_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, KNOWHOW_COLUMNS_SHAPE_FOUND), 1);
    CHECK(test, !knowhow_ask_dkit_contains(tail, fixed.bytes, "ZQ-OWNERS-SECRET"));
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, KNOWHOW_COLUMNS_SHAPE_ARTICLE), 2);
}

static void knowhow_ask_data_refusals_and_non_data(ctest_t *test) {
    call_reply fixed = {0};
    const unsigned char *tail = NULL;
    uint32_t art = 0;
    call_request non_person = {.ticket = {.conn = knowhow_ask_dkit_page_conn, .person = BENCH_OWNER, .tool = KNOWHOW_TOOL_LIST,
                                          .caller = CALL_CALLER_READER},
                               .starts = BENCH_STARTS, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = 2};
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_LIST, BENCH_STRANGER, "{}"));
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_LIST, BENCH_GONE, "{}"));
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_LIST, 0, "{}"));
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{}"));
    CHECK_EQ_I64(test, knowhow_ask_bench_send(&non_person, "{}", 2), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_reply_raw(&fixed, &tail));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_U64(test, fixed.bytes, 0);
    CHECK(test, rows_look_why(&fixed) == NULL);
    art = bench_create("{\"title\":\"Hist\",\"body\":\"b\"}");
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u}", art);
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(KNOWHOW_TOOL_HISTORY, BENCH_OWNER, knowhow_ask_dkit_page_conn, data_asked), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_reply_raw(&fixed, &tail));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, rows_look_why(&fixed), "not on a page yet");
}

static void knowhow_ask_data_seed_plain(uint32_t total, uint32_t base_id) {
    memset(&data_preset, 0, sizeof data_preset);
    for (uint32_t idx = 0; idx < total; idx++) {
        data_preset.book.articles[idx] = (knowhow_keep_article){.article = base_id + idx, .latest = 1, .kept = 1,
                                                                .access = KNOWHOW_ACCESS_STAFF, .created_us = bench_time_us,
                                                                .changed_us = bench_time_us};
        data_preset.book.articles[idx].versions[0] = (knowhow_keep_version){.number = 1, .editor = BENCH_OWNER};
    }
    data_preset.book.count = total;
}

static void knowhow_ask_data_counts_and_512(ctest_t *test) {
    rows_data data;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data) && data.bytes == 0u);
    knowhow_ask_data_seed_plain(40, 1000);
    CHECK(test, knowhow_ask_bench_preset(&data_preset));
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK_EQ_U64(test, knowhow_ask_dkit_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, KNOWHOW_COLUMNS_SHAPE_ARTICLE), 0);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"offset\":40}", &data) && data.bytes == 0u);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"offset\":60000}", &data) && data.bytes == 0u);
}

static void knowhow_ask_data_full_book_512(ctest_t *test) {
    rows_data data;
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_data_seed_plain(KNOWHOW_KEEP_ARTICLES, 2000);
    CHECK(test, knowhow_ask_bench_preset(&data_preset));
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK_EQ_U64(test, knowhow_ask_dkit_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, KNOWHOW_COLUMNS_SHAPE_ARTICLE), 472);
}

static void knowhow_ask_data_filters_and_search_match_text(ctest_t *test) {
    uint32_t third = 0;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, bench_create("{\"title\":\"Alpha\",\"body\":\"till till\",\"tags\":[\"bar\"],\"category\":3}") != 0u);
    CHECK(test, bench_create("{\"title\":\"Till beta\",\"body\":\"coins\",\"tags\":[\"cash\"],\"category\":5}") != 0u);
    third = bench_create("{\"title\":\"Gamma\",\"body\":\"archived till\"}");
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u}", third);
    knowhow_ask_data_do(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, data_asked);
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}");
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"category\":5}");
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"tag\":\"CASH\"}");
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"archived\":true}");
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"offset\":1}");
    bench_at(bench_time_us + 180 * knowhow_ask_dkit_day_us);
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"stale\":true}");
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{\"text\":\"till\"}");
    knowhow_ask_data_same_ids(test, KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{\"text\":\"till\",\"offset\":1}");
}

static void knowhow_ask_data_check_required_all(ctest_t *test, uint32_t art) {
    call_reply fixed = {0};
    rows_data data;
    const unsigned char *tail = NULL;
    rows_place place = {0};
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u,\"everyone\":true,\"people\":[%u,%u],\"roles\":[\"bar\",\"door\"],\"positions\":[1]}",
                   art, BENCH_STAFF, DATA_TEST_READER);
    knowhow_ask_data_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, data_asked);
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(KNOWHOW_TOOL_LIST, BENCH_STAFF, knowhow_ask_dkit_page_conn, "{}"), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_check_page(&knowhow_columns_list_table, &fixed, &data, &tail));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "for_whom", "everyone, you, the bar, the door, some positions"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "read", "must_read"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "read_words", "Must read"));
    CHECK(test, !knowhow_ask_dkit_contains(tail, fixed.bytes, "ZQ-PRIVATE-READER"));
}

static void knowhow_ask_data_required_and_privacy(ctest_t *test) {
    uint32_t art = 0;
    call_reply fixed = {0};
    rows_data data;
    const unsigned char *tail = NULL;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_dkit_person_add(DATA_TEST_READER, "ZQ-PRIVATE-READER", "priv@example.com");
    art = bench_create("{\"title\":\"Rules\",\"body\":\"Read.\"}");
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u,\"people\":[%u]}", art, DATA_TEST_READER);
    knowhow_ask_data_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, data_asked);
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(KNOWHOW_TOOL_LIST, BENCH_STAFF, knowhow_ask_dkit_page_conn, "{}"), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_check_page(&knowhow_columns_list_table, &fixed, &data, &tail));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "read"));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "for_whom"));
    CHECK(test, !knowhow_ask_dkit_contains(tail, fixed.bytes, "ZQ-PRIVATE-READER"));
    knowhow_ask_data_check_required_all(test, art);
}

static void knowhow_ask_data_read_new_version_resets(ctest_t *test) {
    uint32_t art = 0;
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    art = bench_create("{\"title\":\"Policy\",\"body\":\"v1\"}");
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u,\"people\":[%u]}", art, BENCH_STAFF);
    knowhow_ask_data_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, data_asked);
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u}", art);
    knowhow_ask_data_do(KNOWHOW_TOOL_READ, BENCH_STAFF, data_asked);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{}", &data));
    CHECK(test, rows_data_next(&data, &place) && knowhow_ask_dkit_cell_eq(&data, place, "read", "read"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "read_words", "Read"));
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u,\"body\":\"v2\"}", art);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, data_asked), 2);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{}", &data));
    place = (rows_place){0};
    CHECK(test, rows_data_next(&data, &place) && knowhow_ask_dkit_cell_eq(&data, place, "read", "must_read"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "read_words", "Must read"));
}

static void knowhow_ask_data_check_missing_editor(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    data_preset.book = *knowhow_ask_bench_book();
    data_preset.text = *bench_text();
    data_preset.book.articles[0].versions[0].editor = 12;
    data_preset.text.count = 0;
    CHECK(test, knowhow_ask_bench_preset(&data_preset));
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "by", "person 12"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "title", "(text not available)"));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "tags"));
}

static void knowhow_ask_data_editor_stale_and_missing_text(ctest_t *test) {
    uint32_t art = 0;
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    art = bench_create("{\"title\":\"Note\",\"body\":\"x\"}");
    (void)snprintf(data_asked, sizeof data_asked, "{\"article\":%u}", art);
    knowhow_ask_data_do(KNOWHOW_TOOL_CHECK, BENCH_OWNER, data_asked);
    bench_at(bench_time_us + 179 * knowhow_ask_dkit_day_us);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "check", "checked"));
    bench_at(bench_time_us + 180 * knowhow_ask_dkit_day_us);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    place = (rows_place){0};
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "check", "not_checked"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "check_words", "Not checked for 180 days"));
    knowhow_ask_data_check_missing_editor(test);
}

static void knowhow_ask_data_search_edges(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    size_t used = 0;
    CHECK(test, knowhow_ask_bench_reset());
    used += (size_t)snprintf(data_asked + used, sizeof data_asked - used, "{\"title\":\"qq\",\"body\":\"");
    for (uint32_t idx = 0; idx < 70u; idx++) used += (size_t)snprintf(data_asked + used, sizeof data_asked - used, "qq ");
    (void)snprintf(data_asked + used, sizeof data_asked - used, "\"}");
    CHECK(test, bench_create(data_asked) != 0u);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{\"text\":\"qq\"}", &data));
    CHECK(test, rows_data_next(&data, &place) && knowhow_ask_dkit_cell_eq(&data, place, "hits", "64"));
    CHECK(test, knowhow_ask_dkit_cell(&data, place, "snippet").len > 0u);
}

static void knowhow_ask_data_check_marks(ctest_t *test, const unsigned char *tail, uint32_t bytes) {
    static const char *const marks[5] = {"ZQ-CHECKER-MARK", "ZQ-CREATOR-MARK", "ZQ-BODY-MARK", "ZQ-STEP-MARK", "ZQ-HASH-MARK"};
    for (uint32_t idx = 0; idx < 5u; idx++) CHECK(test, !knowhow_ask_dkit_contains(tail, bytes, marks[idx]));
}

static void knowhow_ask_data_hostile_json_and_marks(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    const unsigned char *tail = NULL;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_dkit_person_add(DATA_TEST_CHECKER, "ZQ-CHECKER-MARK", "chk@example.com");
    knowhow_ask_dkit_person_add(DATA_TEST_CREATOR, "ZQ-CREATOR-MARK", "crt@example.com");
    CHECK(test, bench_create("{\"title\":\"Bad \\\"\\\\{XY\",\"body\":\"ZQ-BODY-MARK\",\"steps\":[\"ZQ-STEP-MARK\"],"
                             "\"category\":217}") != 0u);
    data_preset.book = *knowhow_ask_bench_book();
    data_preset.text = *bench_text();
    data_preset.book.articles[0].creator = DATA_TEST_CREATOR;
    data_preset.book.articles[0].marks.checker = DATA_TEST_CHECKER;
    data_preset.book.articles[0].marks.checked_day = knowhow_columns_today(bench_time_us);
    data_preset.text.pool[data_preset.text.entries[0].start + 7u] = 0x01;
    data_preset.text.pool[data_preset.text.entries[0].start + 8u] = '\n';
    memcpy(data_preset.book.articles[0].versions[0].hash, "ZQ-HASH-MARK-0123456789012345678", 32);
    CHECK(test, knowhow_ask_bench_preset(&data_preset));
    CHECK_EQ_I64(test, knowhow_ask_dkit_ask(KNOWHOW_TOOL_LIST, BENCH_OWNER, knowhow_ask_dkit_page_conn, "{}"), EVTEST_OK);
    CHECK(test, knowhow_ask_dkit_check_page(&knowhow_columns_list_table, &fixed, &data, &tail));
    knowhow_ask_data_check_marks(test, tail, fixed.bytes);
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_data_parse_row(&data, place, "?"));
}

static bool knowhow_ask_data_seed_invalid_utf8(void) {
    if (!knowhow_ask_bench_reset()) return false;
    if (bench_create("{\"title\":\"Clean\",\"body\":\"b\"}") == 0u || bench_create("{\"title\":\"Next\",\"body\":\"b\"}") == 0u) return false;
    data_preset.book = *knowhow_ask_bench_book();
    data_preset.text = *bench_text();
    data_preset.text.pool[data_preset.text.entries[0].start] = (char)0xFFu;
    return knowhow_ask_bench_preset(&data_preset);
}

static void knowhow_ask_data_invalid_utf8_cell(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_data_seed_invalid_utf8());
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_data_parse_row(&data, place, "BROKEN"));
    CHECK(test, strstr(data_json_buf, "\"title\":\"BROKEN\"") != NULL);
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "title", "Next"));
}

static void knowhow_ask_data_build_cyrillic_and_tags(void) {
    size_t used = 0;
    used += (size_t)snprintf(data_asked + used, sizeof data_asked - used, "{\"title\":\"");
    for (uint32_t pair = 0; pair < 80u; pair++) {
        data_asked[used] = '\xd0';
        data_asked[used + 1u] = '\x96';
        used += 2u;
    }
    used += (size_t)snprintf(data_asked + used, sizeof data_asked - used, "\",\"body\":\"b\",\"tags\":[");
    for (uint32_t tag = 0; tag < 16u; tag++) {
        if (tag > 0u) data_asked[used++] = ',';
        data_asked[used++] = '"';
        memset(data_asked + used, 'a' + (int)tag, 31);
        used += 31u;
        data_asked[used++] = '"';
    }
    (void)snprintf(data_asked + used, sizeof data_asked - used, "]}");
}

static void knowhow_ask_data_tags_sixteen_and_cyrillic(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    core_str_t got;
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_data_build_cyrillic_and_tags();
    CHECK(test, bench_create(data_asked) != 0u);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK_EQ_U64(test, knowhow_ask_dkit_cell(&data, place, "title").len, 160);
    got = knowhow_ask_dkit_cell(&data, place, "tags");
    CHECK(test, got.len <= 244u && memcmp(got.ptr + got.len - 4u, " ...", 4u) == 0);
}

static bool knowhow_ask_data_snippet_edge(const char *needle, bool at_start) {
    rows_data data;
    rows_place place = {0};
    core_str_t snippet;
    size_t len = strlen(needle);
    char args[64];
    (void)snprintf(args, sizeof args, "{\"text\":\"%s\"}", needle);
    if (!knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, args, &data) || !rows_data_next(&data, &place)) return false;
    snippet = knowhow_ask_dkit_cell(&data, place, "snippet");
    if (snippet.len < len) return false;
    return memcmp(at_start ? snippet.ptr : snippet.ptr + snippet.len - len, needle, len) == 0;
}

static void knowhow_ask_data_snippet_first_last(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, bench_create("{\"title\":\"START\",\"body\":\"middle words\",\"tags\":[\"END\"]}") != 0u);
    CHECK(test, knowhow_ask_data_snippet_edge("START", true));
    CHECK(test, knowhow_ask_data_snippet_edge("END", false));
}

CTEST_SUITE("knowhow_ask_data", {"table_meta", knowhow_ask_data_table_meta}, {"full_row", knowhow_ask_data_full_row},
            {"full_search_row", knowhow_ask_data_full_search_row}, {"owners_only_hidden", knowhow_ask_data_owners_only_hidden},
            {"refusals_and_non_data", knowhow_ask_data_refusals_and_non_data}, {"counts_and_512", knowhow_ask_data_counts_and_512},
            {"full_book_512", knowhow_ask_data_full_book_512},
            {"filters_and_search_match_text", knowhow_ask_data_filters_and_search_match_text},
            {"required_and_privacy", knowhow_ask_data_required_and_privacy},
            {"read_new_version_resets", knowhow_ask_data_read_new_version_resets},
            {"editor_stale_and_missing_text", knowhow_ask_data_editor_stale_and_missing_text},
            {"search_edges", knowhow_ask_data_search_edges}, {"hostile_json_and_marks", knowhow_ask_data_hostile_json_and_marks},
            {"invalid_utf8_cell", knowhow_ask_data_invalid_utf8_cell},
            {"tags_sixteen_and_cyrillic", knowhow_ask_data_tags_sixteen_and_cyrillic},
            {"snippet_first_last", knowhow_ask_data_snippet_first_last})
