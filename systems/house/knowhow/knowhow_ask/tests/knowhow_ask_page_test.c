#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_data_kit.h"

enum { BOTH_KINDS = 7, BOTH_IDS = 40, BOTH_ROOM = 256, BOTH_NOBODY = 0 };

static knowhow_keep_scratch both_scratch;
static unsigned char both_place[ROWS_TAIL_MAX];
static char both_asked[BOTH_ROOM];
static uint32_t both_articles[BOTH_KINDS];
static const char *const both_titles[BOTH_KINDS] = {"Plain", "All", "Bar", "Door", "Hidden", "Old", "Named"};

static knowhow_keep_read both_read(uint32_t person, uint32_t article, bool to_read) {
    return (knowhow_keep_read){.roles = bench_roles(), .book = knowhow_ask_bench_book(), .text = bench_text(), .receipts = bench_receipts(),
                               .scratch = &both_scratch, .person = person, .article = article, .rows = BOTH_IDS, .to_read = to_read};
}

static uint32_t both_make(const char *title, const char *extra) {
    (void)snprintf(both_asked, sizeof both_asked, "{\"title\":\"%s\",\"body\":\"Words of %s\"%s}", title, title, extra);
    return bench_create(both_asked);
}

static void both_do(uint16_t tool, uint32_t person, uint32_t article, const char *extra) {
    (void)snprintf(both_asked, sizeof both_asked, "{\"article\":%u%s}", article, extra);
    (void)knowhow_ask_bench_ask_as(tool, person, both_asked);
    (void)knowhow_ask_bench_fold_outputs();
}

static bool both_seed(void) {
    if (!knowhow_ask_bench_reset()) return false;
    for (uint32_t index = 0; index < BOTH_KINDS; index++) {
        both_articles[index] = both_make(both_titles[index], index == 4u ? ",\"access\":\"owners\"" : "");
        if (both_articles[index] == 0u) return false;
    }
    both_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, both_articles[1], ",\"everyone\":true");
    both_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, both_articles[2], ",\"roles\":[\"bar\"]");
    both_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, both_articles[3], ",\"roles\":[\"door\"]");
    both_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, both_articles[4], ",\"everyone\":true");
    both_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, both_articles[6], ",\"people\":[2]");
    both_do(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, both_articles[5], "");
    both_do(KNOWHOW_TOOL_READ, BENCH_STAFF, both_articles[2], "");
    return knowhow_keep_count(knowhow_ask_bench_book()) == BOTH_KINDS;
}

static uint32_t both_page_ids(uint32_t person, bool to_read, uint32_t *ids) {
    knowhow_keep_read read = both_read(person, 0, to_read);
    rows_data data;
    uint32_t bytes = 0;
    if (!knowhow_keep_list_collect(&read, both_place, sizeof both_place, &bytes)) return UINT32_MAX;
    if (!rows_data_open(&data, both_place, bytes, &knowhow_keep_page_table)) return UINT32_MAX;
    return knowhow_ask_dkit_page_ids(&data, ids, BOTH_IDS);
}

static uint32_t both_tool_ids(uint32_t person, bool to_read, uint32_t *ids) {
    bool is_error = false;
    if (knowhow_ask_bench_ask_as(KNOWHOW_TOOL_LIST, person, to_read ? "{\"to_read\":true}" : "{}") != EVTEST_OK) return UINT32_MAX;
    const char *said = knowhow_ask_bench_reply(&is_error);
    if (is_error || said == NULL) return UINT32_MAX;
    return knowhow_ask_dkit_text_ids(said, true, ids, BOTH_IDS);
}

static bool both_holds(const uint32_t *ids, uint32_t count, uint32_t wanted) {
    for (uint32_t index = 0; index < count; index++) {
        if (ids[index] == wanted) return true;
    }
    return false;
}

static uint32_t both_compare(ctest_t *test, uint32_t person, bool to_read) {
    uint32_t page[BOTH_IDS] = {0};
    uint32_t told[BOTH_IDS] = {0};
    uint32_t count = both_page_ids(person, to_read, page);
    CHECK_EQ_U64(test, count, both_tool_ids(person, to_read, told));
    if (count > BOTH_IDS) return count;
    for (uint32_t index = 0; index < count; index++) CHECK(test, both_holds(told, count, page[index]));
    return count;
}

static bool both_page_opens(uint32_t person, uint32_t article) {
    knowhow_keep_read read = both_read(person, article, false);
    uint32_t bytes = 0;
    bool answered = knowhow_keep_article_collect(&read, both_place, sizeof both_place, &bytes);
    return answered && bytes > 0u && knowhow_keep_sees(&read);
}

static bool both_tool_opens(uint32_t person, uint32_t article) {
    bool is_error = false;
    (void)snprintf(both_asked, sizeof both_asked, "{\"article\":%u}", article);
    if (knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, person, both_asked) != EVTEST_OK) return false;
    return knowhow_ask_bench_reply(&is_error) != NULL && !is_error;
}

static void both_check_person(ctest_t *test, uint32_t person, uint32_t listed, uint32_t to_read) {
    CHECK(test, both_seed());
    CHECK_EQ_U64(test, both_compare(test, person, false), listed);
    CHECK_EQ_U64(test, both_compare(test, person, true), to_read);
    for (uint32_t index = 0; index < BOTH_KINDS; index++) {
        CHECK_EQ_U64(test, both_page_opens(person, both_articles[index]) ? 1u : 0u, both_tool_opens(person, both_articles[index]) ? 1u : 0u);
    }
    CHECK(test, !both_page_opens(person, 4000000000u) && !both_tool_opens(person, 4000000000u));
}

static void both_test_an_owner(ctest_t *test) {
    both_check_person(test, BENCH_OWNER, 6, 4);
    CHECK(test, both_page_opens(BENCH_OWNER, both_articles[4]));
}

static void both_test_staff(ctest_t *test) {
    both_check_person(test, BENCH_STAFF, 5, 3);
    CHECK(test, both_page_opens(BENCH_STAFF, both_articles[0]) && !both_page_opens(BENCH_STAFF, both_articles[4]));
}

static void both_test_a_removed_person(ctest_t *test) {
    both_check_person(test, BENCH_GONE, UINT32_MAX, UINT32_MAX);
}

static void both_test_an_unknown_person(ctest_t *test) {
    both_check_person(test, BENCH_STRANGER, UINT32_MAX, UINT32_MAX);
    both_check_person(test, BOTH_NOBODY, UINT32_MAX, UINT32_MAX);
}

static bool both_page_cell(const rows_data *data, rows_place row, const char *name, const char *want) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t said = rows_data_text(data, row, core_str_from_cstr(name), digits);
    return core_str_eq(said, core_str_from_cstr(want));
}

static bool both_page_row(uint32_t article, rows_data *data, rows_place *row) {
    knowhow_keep_read read = both_read(BENCH_STAFF, article, false);
    uint32_t bytes = 0;
    if (!knowhow_keep_article_collect(&read, both_place, sizeof both_place, &bytes)) return false;
    return rows_data_open(data, both_place, bytes, &knowhow_keep_article_table) && rows_data_next(data, row);
}

static bool both_page_asks(uint32_t kind, uint32_t version) {
    char number[BOTH_ROOM];
    rows_data data;
    rows_place row = {0};
    (void)snprintf(number, sizeof number, "%u", version);
    if (!both_page_row(both_articles[kind], &data, &row) || !both_page_cell(&data, row, "confirm", "tell")) return false;
    return both_page_cell(&data, row, "say_title", both_titles[kind]) && both_page_cell(&data, row, "version_number", number);
}

static bool both_page_is_done(uint32_t article) {
    rows_data data;
    rows_place row = {0};
    return both_page_row(article, &data, &row) && both_page_cell(&data, row, "confirm", "none");
}

static bool both_found_by_title(uint32_t kind) {
    uint32_t ids[BOTH_IDS] = {0};
    bool is_error = false;
    (void)snprintf(both_asked, sizeof both_asked, "{\"text\":\"%s\"}", both_titles[kind]);
    if (knowhow_ask_bench_ask_as(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, both_asked) != EVTEST_OK) return false;
    const char *said = knowhow_ask_bench_reply(&is_error);
    if (is_error || said == NULL) return false;
    return both_holds(ids, knowhow_ask_dkit_text_ids(said, true, ids, BOTH_IDS), both_articles[kind]);
}

static bool both_confirm(uint32_t article, uint32_t version) {
    char wanted[BOTH_ROOM];
    (void)snprintf(both_asked, sizeof both_asked, "{\"article\":%u,\"version\":%u}", article, version);
    (void)snprintf(wanted, sizeof wanted, "Article %u, version %u, is marked read by you.\n", article, version);
    return bench_done_is(KNOWHOW_TOOL_READ, BENCH_STAFF, both_asked, wanted);
}

static uint32_t both_waiting(uint32_t article, bool *waits) {
    uint32_t ids[BOTH_IDS] = {0};
    uint32_t count = both_page_ids(BENCH_STAFF, true, ids);
    *waits = both_holds(ids, count, article);
    return count;
}

static void both_test_what_the_page_asks_to_say_confirms_the_reading(ctest_t *test) {
    bool waits = false;
    CHECK(test, both_seed());
    uint32_t article = both_articles[1];
    uint32_t before = both_waiting(article, &waits);
    CHECK(test, waits && both_page_asks(1, 1) && both_found_by_title(1));
    CHECK(test, both_confirm(article, 1));
    CHECK(test, both_page_is_done(article));
    CHECK_EQ_U64(test, both_waiting(article, &waits), before - 1);
    CHECK(test, !waits);
}

static void both_test_a_new_version_asks_again_and_the_old_one_no_longer_counts(ctest_t *test) {
    bool is_error = false;
    CHECK(test, both_seed());
    uint32_t article = both_articles[2];
    CHECK(test, both_page_is_done(article));
    (void)snprintf(both_asked, sizeof both_asked, "{\"article\":%u,\"body\":\"Other words\"}", article);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, both_asked), 2);
    CHECK(test, both_page_asks(2, 2) && !both_page_asks(2, 1));
    (void)snprintf(both_asked, sizeof both_asked, "{\"article\":%u,\"version\":1}", article);
    CHECK(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_READ, BENCH_STAFF, both_asked) == EVTEST_OK && knowhow_ask_bench_reply(&is_error) != NULL && is_error);
    CHECK(test, both_page_asks(2, 2));
}

CTEST_SUITE("knowhow_ask_page",
            {"what_the_page_asks_to_say_confirms_the_reading", both_test_what_the_page_asks_to_say_confirms_the_reading},
            {"a_new_version_asks_again_and_the_old_one_no_longer_counts", both_test_a_new_version_asks_again_and_the_old_one_no_longer_counts},
            {"an_owner", both_test_an_owner},
            {"staff", both_test_staff},
            {"a_removed_person", both_test_a_removed_person},
            {"an_unknown_person", both_test_an_unknown_person})
