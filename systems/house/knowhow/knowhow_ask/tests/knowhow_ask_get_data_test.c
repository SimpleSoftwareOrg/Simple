#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_data_kit.h"

enum { GDATA_JSON_ROOM = 32768, GDATA_WORDS_ROOM = 2048, GDATA_ARENA_ROOM = 65536 };

static char gdata_args[1024];
static char gdata_json_buf[GDATA_JSON_ROOM];
static char gdata_words_buf[GDATA_WORDS_ROOM];
static unsigned char gdata_arena_buf[GDATA_ARENA_ROOM];
static uint32_t gdata_ids[6];
static knowhow_keep_state gdata_state;
static call_reply gdata_fixed;
static const unsigned char *gdata_tail;

static bool knowhow_ask_gdata_open(uint32_t person, const char *args, rows_data *data) {
    gdata_fixed = (call_reply){0};
    gdata_tail = NULL;
    if (knowhow_ask_dkit_ask(KNOWHOW_TOOL_GET, person, knowhow_ask_dkit_page_conn, args) != EVTEST_OK) return false;
    return knowhow_ask_dkit_check_page(&knowhow_columns_get_table, &gdata_fixed, data, &gdata_tail);
}

static bool knowhow_ask_gdata_to_json(const rows_data *data) {
    rows_words words = {.place = gdata_words_buf, .capacity = sizeof gdata_words_buf,
                        .shown = knowhow_ask_dkit_clean_keep, .broken = core_str_from_cstr("(broken)")};
    core_buf_t buffer;
    json_writer_t writer;
    core_arena_t arena;
    const json_value_t *root = NULL;
    rows_place place = {0};
    if (!core_buf_init(&buffer, gdata_json_buf, sizeof gdata_json_buf) || !json_w_init(&writer, &buffer)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(data, &place)) {
        if (!rows_data_write(data, place, &words, &writer)) return false;
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer) || !core_arena_init(&arena, gdata_arena_buf, sizeof gdata_arena_buf)) return false;
    return json_parse(&arena, core_buf_str(&buffer), NULL, (json_output_t){&root, NULL}) == JSON_OK;
}

static bool knowhow_ask_gdata_do(uint16_t tool, uint32_t person, uint32_t article, const char *extra) {
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u%s}", article, extra);
    return knowhow_ask_bench_ask_as(tool, person, gdata_args) == EVTEST_OK && knowhow_ask_bench_fold_outputs() == EVTEST_OK;
}

static bool knowhow_ask_gdata_link(uint32_t article, uint32_t target) {
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"target\":%u}", article, target);
    return knowhow_ask_bench_ask(KNOWHOW_TOOL_LINK, gdata_args) == EVTEST_OK && knowhow_ask_bench_fold_outputs() == EVTEST_OK;
}

static bool knowhow_ask_gdata_seed_articles(void) {
    if (!knowhow_ask_bench_reset()) return false;
    knowhow_ask_dkit_person_add(11, "ZQ-OTHER-READER", "other@example.com");
    gdata_ids[0] = bench_create("{\"title\":\"Open bar\",\"body\":\"# Head\\n\\nPour gently.\",\"steps\":[\"Unlock\"],"
                                "\"tags\":[\"bar\",\"Cash\"],\"category\":243}");
    gdata_ids[1] = bench_create("{\"title\":\"ZQ-SECRET-LINK\",\"body\":\"Hidden.\",\"access\":\"owners\"}");
    gdata_ids[2] = bench_create("{\"title\":\"Closed guide\",\"body\":\"Old.\"}");
    gdata_ids[3] = bench_create("{\"title\":\"Next guide\",\"body\":\"Later.\"}");
    return gdata_ids[0] != 0u && gdata_ids[1] != 0u && gdata_ids[2] != 0u && gdata_ids[3] != 0u;
}

static bool knowhow_ask_gdata_seed_full(void) {
    if (!knowhow_ask_gdata_seed_articles()) return false;
    if (!knowhow_ask_gdata_do(KNOWHOW_TOOL_CHECK, BENCH_OWNER, gdata_ids[0], "")) return false;
    if (!knowhow_ask_gdata_do(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, gdata_ids[2], "")) return false;
    if (!knowhow_ask_gdata_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, gdata_ids[0], ",\"people\":[11]")) return false;
    if (!knowhow_ask_gdata_do(KNOWHOW_TOOL_READ, BENCH_STAFF, gdata_ids[0], "")) return false;
    if (!knowhow_ask_gdata_link(gdata_ids[0], gdata_ids[3])) return false;
    if (!knowhow_ask_gdata_link(gdata_ids[0], gdata_ids[1])) return false;
    return knowhow_ask_gdata_link(gdata_ids[0], gdata_ids[2]);
}

static void knowhow_ask_gdata_check_owner_cells(ctest_t *test, const rows_data *data, rows_place place) {
    static const char *const names[13] = {"id", "open", "title", "tags", "access", "by", "version", "check",
                                          "checked_version", "checked_by", "readers", "may_change", "pieces"};
    char id_text[16];
    char open_text[24];
    const char *wants[13] = {id_text, open_text, "Open bar", "bar, Cash", "staff", "Olga Example", "1",
                             "checked", "1", "Olga Example", "Sam Example", "1", "3"};
    (void)snprintf(id_text, sizeof id_text, "%u", gdata_ids[0]);
    (void)snprintf(open_text, sizeof open_text, "article:%u", gdata_ids[0]);
    for (uint32_t index = 0; index < 13u; index++) {
        CHECK(test, knowhow_ask_dkit_cell_eq(data, place, names[index], wants[index]));
    }
    CHECK(test, knowhow_ask_dkit_absent(data, place, "state"));
    CHECK(test, knowhow_ask_dkit_absent(data, place, "next"));
}

static void knowhow_ask_gdata_check_staff_silent(ctest_t *test) {
    static const char *const hidden[4] = {"ZQ-SECRET-LINK", "Sam Example", "ZQ-OTHER-READER", "243"};
    char secret_num[16];
    (void)snprintf(secret_num, sizeof secret_num, "%u", gdata_ids[1]);
    CHECK(test, !knowhow_ask_dkit_contains(gdata_tail, gdata_fixed.bytes, secret_num));
    for (uint32_t index = 0; index < 4u; index++) {
        CHECK(test, !knowhow_ask_dkit_contains(gdata_tail, gdata_fixed.bytes, hidden[index]));
    }
}

static void knowhow_ask_gdata_check_staff_row(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_gdata_open(BENCH_STAFF, gdata_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "readers"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "may_change", "0"));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "read"));
    knowhow_ask_gdata_check_staff_silent(test);
    CHECK(test, knowhow_ask_gdata_to_json(&data));
}

static void knowhow_ask_gdata_owner_and_staff_rows(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_gdata_seed_full());
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_OWNER, gdata_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    knowhow_ask_gdata_check_owner_cells(test, &data, place);
    CHECK(test, knowhow_ask_dkit_contains(gdata_tail, gdata_fixed.bytes, "ZQ-SECRET-LINK"));
    CHECK(test, knowhow_ask_gdata_to_json(&data));
    knowhow_ask_gdata_check_staff_row(test);
}

static void knowhow_ask_gdata_check_missing_one(ctest_t *test, uint32_t piece) {
    static char reply_one[512];
    static char reply_two[512];
    bool err_one = false;
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"piece\":%u}", gdata_ids[1], piece);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"piece\":%u}", 4000000001u, piece);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"piece\":%u}", gdata_ids[1], piece);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args), EVTEST_OK);
    (void)snprintf(reply_one, sizeof reply_one, "%s", knowhow_ask_bench_reply(&err_one));
    (void)snprintf(reply_two, sizeof reply_two, "Not found: there is no know-how article %u.\n", gdata_ids[1]);
    CHECK(test, err_one);
    CHECK_EQ_STR(test, reply_one, reply_two);
}

static void knowhow_ask_gdata_owners_only_matches_missing(ctest_t *test) {
    static const uint32_t pieces[3] = {0, 5, 4095};
    CHECK(test, knowhow_ask_gdata_seed_full());
    for (uint32_t index = 0; index < 3u; index++) {
        knowhow_ask_gdata_check_missing_one(test, pieces[index]);
    }
}

static void knowhow_ask_gdata_old_in_memory(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    gdata_ids[0] = bench_create("{\"title\":\"Ver\",\"body\":\"Old.\"}");
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"body\":\"New.\"}", gdata_ids[0]);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, gdata_args), 2);
    gdata_state.book = *knowhow_ask_bench_book();
    gdata_state.text = *bench_text();
    gdata_state.text.entries[0].version = 1;
    CHECK(test, knowhow_ask_bench_preset(&gdata_state));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"version\":1}", gdata_ids[0]);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args));
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_output_kind(0), KNOWHOW_CALL_REPLY);
}

static void knowhow_ask_gdata_old_version_and_not_ready(ctest_t *test) {
    rows_data data;
    bool is_error = false;
    CHECK(test, knowhow_ask_bench_reset());
    gdata_ids[0] = bench_create("{\"title\":\"Ver\",\"body\":\"ZQ-OLD-VERSION-BODY\"}");
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"body\":\"Fresh body.\"}", gdata_ids[0]);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, gdata_args), 2);
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_STAFF, gdata_args, &data));
    CHECK(test, !knowhow_ask_dkit_contains(gdata_tail, gdata_fixed.bytes, "ZQ-OLD-VERSION-BODY"));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"version\":1}", gdata_ids[0]);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args));
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_output_kind(0), KNOWHOW_CALL_REPLY);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args), EVTEST_OK);
    CHECK_EQ_I64(test, bench_wanted(), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "ZQ-OLD-VERSION-BODY") != NULL && !is_error);
    knowhow_ask_gdata_old_in_memory(test);
}

static void knowhow_ask_gdata_text_not_ready(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    gdata_ids[0] = bench_create("{\"title\":\"Ver\",\"body\":\"Body.\"}");
    gdata_state.book = *knowhow_ask_bench_book();
    gdata_state.text = *bench_text();
    gdata_state.text.count = 0;
    CHECK(test, knowhow_ask_bench_preset(&gdata_state));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args));
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_output_kind(0), KNOWHOW_CALL_REPLY);
}

static void knowhow_ask_gdata_missing_link_and_lifecycle(ctest_t *test) {
    rows_data data;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, "{\"article\":5555}"));
    gdata_ids[0] = bench_create("{\"title\":\"Live\",\"body\":\"One.\\n\\nTwo.\"}");
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"piece\":1}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_STAFF, gdata_args, &data));
    gdata_state.book = *knowhow_ask_bench_book();
    gdata_state.text = *bench_text();
    gdata_state.book.articles[0].marks.link_count = 1;
    gdata_state.book.articles[0].marks.links[0] = 999999u;
    CHECK(test, knowhow_ask_bench_preset(&gdata_state));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_OWNER, gdata_args, &data));
    CHECK(test, !knowhow_ask_dkit_contains(gdata_tail, gdata_fixed.bytes, "999999"));
    CHECK(test, knowhow_ask_gdata_to_json(&data));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"access\":\"owners\"}", gdata_ids[0]);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, gdata_args), 2);
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gdata_args));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"body\":\"Only.\"}", gdata_ids[0]);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, gdata_args), 3);
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u,\"piece\":1}", gdata_ids[0]);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_OWNER, gdata_args));
}

static void knowhow_ask_gdata_unnamed_checker(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_ask_bench_reset());
    gdata_ids[0] = bench_create("{\"title\":\"PersonChecker\",\"body\":\"Body.\"}");
    gdata_state.book = *knowhow_ask_bench_book();
    gdata_state.text = *bench_text();
    gdata_state.book.articles[0].marks.checked_day = 20000;
    gdata_state.book.articles[0].marks.checked_version = 1;
    gdata_state.book.articles[0].marks.checker = 777;
    CHECK(test, knowhow_ask_bench_preset(&gdata_state));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_OWNER, gdata_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "checked_by", "person 777"));
}

static void knowhow_ask_gdata_hostile_and_archived(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    char hostile_name[48];
    CHECK(test, knowhow_ask_bench_reset());
    (void)snprintf(hostile_name, sizeof hostile_name, "Bad\x01\"\\{\xFFName");
    knowhow_ask_dkit_person_add(22, hostile_name, "h@example.com");
    gdata_ids[0] = bench_create("{\"title\":\"T\\\"{\\\\x\",\"body\":\"A\\\"{\\\\B\\n\\tC\",\"steps\":[\"S\\\"{\\\\1\"]}");
    gdata_state.book = *knowhow_ask_bench_book();
    gdata_state.text = *bench_text();
    gdata_state.book.articles[0].marks.checked_day = 20000;
    gdata_state.book.articles[0].marks.checked_version = 1;
    gdata_state.book.articles[0].marks.checker = 22;
    gdata_state.book.articles[0].marks.archived = 1;
    CHECK(test, knowhow_ask_bench_preset(&gdata_state));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_OWNER, gdata_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "state", "archived"));
    CHECK(test, knowhow_ask_gdata_to_json(&data));
    knowhow_ask_gdata_unnamed_checker(test);
}

static void knowhow_ask_gdata_readers_400_truncation(ctest_t *test) {
    static knowhow_receipts receipts;
    rows_data data;
    rows_place place = {0};
    core_str_t readers;
    static char long_name[128];
    CHECK(test, knowhow_ask_bench_reset());
    memset(long_name, 'R', 60);
    long_name[60] = 0;
    memset(&receipts, 0, sizeof receipts);
    receipts.count = 1;
    receipts.reader_count = 7;
    gdata_ids[0] = bench_create("{\"title\":\"Readers\",\"body\":\"Body.\"}");
    receipts.receipts[0].article = gdata_ids[0];
    receipts.receipts[0].version = 1;
    receipts.receipts[0].readers = 0x7Fu;
    for (uint32_t slot = 0; slot < 7u; slot++) {
        receipts.readers[slot] = 100u + slot;
        knowhow_ask_dkit_person_add(100u + slot, long_name, "r@example.com");
    }
    CHECK(test, bench_preset_receipts(&receipts));
    (void)snprintf(gdata_args, sizeof gdata_args, "{\"article\":%u}", gdata_ids[0]);
    CHECK(test, knowhow_ask_gdata_open(BENCH_OWNER, gdata_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    readers = knowhow_ask_dkit_cell(&data, place, "readers");
    CHECK(test, readers.ptr != NULL && readers.len == 374u);
    CHECK(test, readers.len >= 4u && memcmp(readers.ptr + readers.len - 4u, " ...", 4u) == 0);
}

CTEST_SUITE("knowhow_ask_get_data",
            {"owner_and_staff_rows", knowhow_ask_gdata_owner_and_staff_rows},
            {"owners_only_matches_missing", knowhow_ask_gdata_owners_only_matches_missing},
            {"old_version_and_not_ready", knowhow_ask_gdata_old_version_and_not_ready},
            {"text_not_ready", knowhow_ask_gdata_text_not_ready},
            {"missing_link_and_lifecycle", knowhow_ask_gdata_missing_link_and_lifecycle},
            {"hostile_and_archived", knowhow_ask_gdata_hostile_and_archived},
            {"readers_400_truncation", knowhow_ask_gdata_readers_400_truncation})
