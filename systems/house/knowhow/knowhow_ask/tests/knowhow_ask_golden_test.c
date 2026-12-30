#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

enum { GOLDEN_MORE_LIST = 51, GOLDEN_MORE_SEARCH = 21, GOLDEN_ROOM = 16384 };

static const int64_t golden_day_us = 86400000000;

static const char golden_list_head[] = "Know-how articles (number | title | category | access | version | changed):\n";
static const char golden_article_alpha[] =
    "{\"title\":\"Opening the bar\",\"body\":\"Count the till. The till is clean.\",\"steps\":[\"Unlock\"],\"tags\":[\"bar\",\"Cash\"],\"category\":3}";
static const char golden_article_owner[] =
    "{\"title\":\"Safe code\",\"body\":\"Till key in office.\",\"tags\":[\"keys\"],\"category\":3,\"access\":\"owners\"}";
static const char golden_article_beta[] =
    "{\"title\":\"Till count\",\"body\":\"Count coins twice.\",\"tags\":[\"door\"],\"category\":5}";
static const char golden_article_gamma[] =
    "{\"title\":\"Old guide\",\"body\":\"Archive till note.\",\"tags\":[\"bar\"],\"category\":7}";

static char golden_asked[256];
static char golden_expected[GOLDEN_ROOM];
static char golden_line_buf[512];
static uint32_t golden_ids[GOLDEN_MORE_LIST];

static void knowhow_ask_golden_append(size_t *used, const char *text) {
    size_t len = strlen(text);
    if (*used + len < sizeof golden_expected) {
        memcpy(golden_expected + *used, text, len);
        *used += len;
        golden_expected[*used] = 0;
    }
}

static void knowhow_ask_golden_line(size_t *used, uint32_t article, const char *rest) {
    (void)snprintf(golden_line_buf, sizeof golden_line_buf, "%u | %s\n", article, rest);
    knowhow_ask_golden_append(used, golden_line_buf);
}

static bool knowhow_ask_golden_mark_four(void) {
    (void)snprintf(golden_asked, sizeof golden_asked, "{\"article\":%u,\"everyone\":true}", golden_ids[0]);
    if (knowhow_ask_bench_ask(KNOWHOW_TOOL_REQUIRE, golden_asked) != EVTEST_OK || knowhow_ask_bench_fold_outputs() != EVTEST_OK) return false;
    (void)snprintf(golden_asked, sizeof golden_asked, "{\"article\":%u}", golden_ids[3]);
    if (knowhow_ask_bench_ask(KNOWHOW_TOOL_ARCHIVE, golden_asked) != EVTEST_OK || knowhow_ask_bench_fold_outputs() != EVTEST_OK) return false;
    (void)snprintf(golden_asked, sizeof golden_asked, "{\"article\":%u}", golden_ids[2]);
    return knowhow_ask_bench_ask(KNOWHOW_TOOL_CHECK, golden_asked) == EVTEST_OK && knowhow_ask_bench_fold_outputs() == EVTEST_OK;
}

static bool knowhow_ask_golden_seed_four(void) {
    if (!knowhow_ask_bench_reset()) return false;
    golden_ids[0] = bench_create(golden_article_alpha);
    golden_ids[1] = bench_create(golden_article_owner);
    golden_ids[2] = bench_create(golden_article_beta);
    golden_ids[3] = bench_create(golden_article_gamma);
    if (golden_ids[0] == 0u || golden_ids[1] == 0u || golden_ids[2] == 0u || golden_ids[3] == 0u) return false;
    return knowhow_ask_golden_mark_four();
}

static bool knowhow_ask_golden_reply_is(uint16_t tool, uint32_t person, const char *args, const char *expected) {
    bool is_error = false;
    const char *reply = NULL;
    if (knowhow_ask_bench_ask_as(tool, person, args) != EVTEST_OK) return false;
    reply = knowhow_ask_bench_reply(&is_error);
    return !is_error && reply != NULL && strcmp(reply, expected) == 0;
}

static void knowhow_ask_golden_list_owner_and_staff(ctest_t *test) {
    size_t used = 0;
    CHECK(test, knowhow_ask_golden_seed_four());
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[0],
                            "Opening the bar | category 3 | staff | version 1 | 2026-12-11 16:40 by Olga Example | required reading");
    knowhow_ask_golden_line(&used, golden_ids[1], "Safe code | category 3 | owners only | version 1 | 2026-12-11 16:40 by Olga Example");
    knowhow_ask_golden_line(&used, golden_ids[2], "Till count | category 5 | staff | version 1 | 2026-12-11 16:40 by Olga Example");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[0],
                            "Opening the bar | category 3 | staff | version 1 | 2026-12-11 16:40 by Olga Example | required reading");
    knowhow_ask_golden_line(&used, golden_ids[2], "Till count | category 5 | staff | version 1 | 2026-12-11 16:40 by Olga Example");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{}", golden_expected));
}

static void knowhow_ask_golden_list_filters_and_flags(ctest_t *test) {
    size_t used = 0;
    CHECK(test, knowhow_ask_golden_seed_four());
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[0],
                            "Opening the bar | category 3 | staff | version 1 | 2026-12-11 16:40 by Olga Example | required reading");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"category\":3}", golden_expected));
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"tag\":\"CASH\"}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[3], "Old guide | category 7 | staff | version 1 | 2026-12-11 16:40 by Olga Example | archived");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"archived\":true}", golden_expected));
    bench_at(bench_time_us + (int64_t)180 * golden_day_us);
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[0],
                            "Opening the bar | category 3 | staff | version 1 | 2026-12-11 16:40 by Olga Example | stale | required reading");
    knowhow_ask_golden_line(&used, golden_ids[2], "Till count | category 5 | staff | version 1 | 2026-12-11 16:40 by Olga Example | stale");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"stale\":true}", golden_expected));
}

static void knowhow_ask_golden_list_offset_and_empty(ctest_t *test) {
    size_t used = 0;
    CHECK(test, knowhow_ask_golden_seed_four());
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[2], "Till count | category 5 | staff | version 1 | 2026-12-11 16:40 by Olga Example");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"offset\":1}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_append(&used, "No article matches.\n");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"tag\":\"missing\"}", golden_expected));
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"offset\":10}", golden_expected));
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", golden_expected));
}

static void knowhow_ask_golden_search_owner_staff_and_empty(ctest_t *test) {
    size_t used = 0;
    CHECK(test, knowhow_ask_golden_seed_four());
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, "Articles with \"TILL\": 3 (title hits first, then the most hits)\n");
    knowhow_ask_golden_line(&used, golden_ids[2], "Till count | 1 hit\n   Till count Count coins twice.  door");
    knowhow_ask_golden_line(&used, golden_ids[0], "Opening the bar | 2 hits\n   Opening the bar Count the till. The till is clean. Unlock bar,Cash");
    knowhow_ask_golden_line(&used, golden_ids[1], "Safe code | 1 hit\n   Safe code Till key in office.  keys");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{\"text\":\"TILL\"}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, "Articles with \"till\": 2 (title hits first, then the most hits)\n");
    knowhow_ask_golden_line(&used, golden_ids[2], "Till count | 1 hit\n   Till count Count coins twice.  door");
    knowhow_ask_golden_line(&used, golden_ids[0], "Opening the bar | 2 hits\n   Opening the bar Count the till. The till is clean. Unlock bar,Cash");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, "{\"text\":\"till\"}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, "Articles with \"zzz\": 0 (title hits first, then the most hits)\n");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{\"text\":\"zzz\"}", golden_expected));
}

static bool knowhow_ask_golden_seed_many(uint32_t total) {
    if (!knowhow_ask_bench_reset()) return false;
    for (uint32_t index = 0; index < total; index++) {
        (void)snprintf(golden_asked, sizeof golden_asked, "{\"title\":\"Note %02u\",\"body\":\"Shared word.\"}", index + 1u);
        golden_ids[index] = bench_create(golden_asked);
        if (golden_ids[index] == 0u) return false;
    }
    return true;
}

static void knowhow_ask_golden_list_more(ctest_t *test) {
    size_t used = 0;
    char rest[128];
    CHECK(test, knowhow_ask_golden_seed_many(GOLDEN_MORE_LIST));
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    for (uint32_t index = 0; index < 50u; index++) {
        (void)snprintf(rest, sizeof rest, "Note %02u | category 0 | staff | version 1 | 2026-12-11 16:40 by Olga Example", index + 1u);
        knowhow_ask_golden_line(&used, golden_ids[index], rest);
    }
    knowhow_ask_golden_append(&used, "More: ask again with offset 50.\n");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, golden_list_head);
    knowhow_ask_golden_line(&used, golden_ids[50], "Note 51 | category 0 | staff | version 1 | 2026-12-11 16:40 by Olga Example");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"offset\":50}", golden_expected));
}

static void knowhow_ask_golden_search_more(ctest_t *test) {
    size_t used = 0;
    char rest[128];
    CHECK(test, knowhow_ask_golden_seed_many(GOLDEN_MORE_SEARCH));
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, "Articles with \"shared\": 21 (title hits first, then the most hits)\n");
    for (uint32_t index = 0; index < 20u; index++) {
        (void)snprintf(rest, sizeof rest, "Note %02u | 1 hit\n   Note %02u Shared word.  ", index + 1u, index + 1u);
        knowhow_ask_golden_line(&used, golden_ids[index], rest);
    }
    knowhow_ask_golden_append(&used, "More: ask again with offset 20.\n");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, "{\"text\":\"shared\"}", golden_expected));
    used = 0;
    golden_expected[0] = 0;
    knowhow_ask_golden_append(&used, "Articles with \"shared\": 21 (title hits first, then the most hits)\n");
    knowhow_ask_golden_line(&used, golden_ids[20], "Note 21 | 1 hit\n   Note 21 Shared word.  ");
    CHECK(test, knowhow_ask_golden_reply_is(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, "{\"text\":\"shared\",\"offset\":20}", golden_expected));
}

CTEST_SUITE("knowhow_ask_golden", {"list_owner_and_staff", knowhow_ask_golden_list_owner_and_staff},
            {"list_filters_and_flags", knowhow_ask_golden_list_filters_and_flags},
            {"list_offset_and_empty", knowhow_ask_golden_list_offset_and_empty},
            {"search_owner_staff_and_empty", knowhow_ask_golden_search_owner_staff_and_empty},
            {"list_more", knowhow_ask_golden_list_more}, {"search_more", knowhow_ask_golden_search_more})
