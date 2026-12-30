#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

static const char closing[] = "{\"title\":\"Closing the bar\",\"body\":\"Count the till. The till is red.\",\"steps\":[\"Open\",\"Close\"],"
                              "\"tags\":[\"bar\",\"door\"],\"category\":3}";
static const char secret[] = "{\"title\":\"Safe notes\",\"body\":\"The till key.\",\"category\":3,\"access\":\"owners\"}";
static const char cash[] = "{\"title\":\"Till count\",\"body\":\"Coins.\",\"tags\":[\"Cash\"],\"category\":5}";
static char asked[70000];
static char expected[4096];
static bool is_error;

static const char *with_article(uint32_t article, const char *more) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u%s}", article, more);
    return asked;
}

static uint32_t three[3];

static bool three_articles(void) {
    if (!knowhow_ask_bench_reset()) return false;
    three[0] = bench_create(closing);
    three[1] = bench_create(secret);
    three[2] = bench_create(cash);
    return three[0] != 0u && three[1] != 0u && three[2] != 0u;
}

static void t_get_shows_title_version_tags_steps_and_body(ctest_t *test) {
    CHECK(test, three_articles());
    (void)snprintf(expected, sizeof expected,
                   "Article %u: Closing the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n"
                   "Tags: bar,door\nSteps:\n1. Open\n2. Close\n\nCount the till. The till is red.\n",
                   three[0]);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_GET, with_article(three[0], ""), expected));
    (void)snprintf(expected, sizeof expected,
                   "Article %u: Closing the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n\n"
                   "The till is red.\n",
                   three[0]);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_GET, with_article(three[0], ",\"version\":1,\"offset\":16"), expected));
}

static void t_staff_see_staff_articles_and_strangers_see_nothing(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with_article(three[0], "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "Count the till.") != NULL);
    CHECK(test, !is_error);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STRANGER, with_article(three[0], ""),
                                 "Refused: the know-how base is for staff and owners signed in as a person.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LIST, BENCH_GONE, "{}",
                                 "Refused: the know-how base is for staff and owners signed in as a person.\n"));
    (void)snprintf(expected, sizeof expected,
                   "Not found: article %u does not keep that version; its history keeps the last 32 versions.\n", three[0]);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_OWNER, with_article(three[0], ",\"version\":2"), expected));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_OWNER, "{\"article\":0}", "article must be an article number such as 1234567\n"));
}

static const char *list_line(uint32_t index, const char *rest) {
    static char line[512];
    (void)snprintf(line, sizeof line, "%u | %s | version 1 | 2026-12-11 16:40 by Olga Example\n", three[index], rest);
    return line;
}

static void t_lists_follow_rights_category_and_tag(ctest_t *test) {
    static const char head[] = "Know-how articles (number | title | category | access | version | changed):\n";
    CHECK(test, three_articles());
    (void)snprintf(expected, sizeof expected, "%s", head);
    strcat(expected, list_line(0, "Closing the bar | category 3 | staff"));
    strcat(expected, list_line(1, "Safe notes | category 3 | owners only"));
    strcat(expected, list_line(2, "Till count | category 5 | staff"));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_LIST, "{}", expected));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"category\":3}"), EVTEST_OK);
    (void)snprintf(expected, sizeof expected, "%s", head);
    strcat(expected, list_line(0, "Closing the bar | category 3 | staff"));
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), expected);
    (void)snprintf(expected, sizeof expected, "%s", head);
    strcat(expected, list_line(2, "Till count | category 5 | staff"));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_LIST, "{\"tag\":\"CASH\"}", expected));
    (void)snprintf(expected, sizeof expected, "%s", head);
    strcat(expected, list_line(2, "Till count | category 5 | staff"));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_LIST, "{\"offset\":2}", expected));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_LIST, "{\"tag\":\"none\"}", "Know-how articles (number | title | category | access | "
                                                                       "version | changed):\nNo article matches.\n"));
}

static void t_search_ranks_title_hits_first_and_hides_owner_articles(ctest_t *test) {
    CHECK(test, three_articles());
    (void)snprintf(expected, sizeof expected,
                   "Articles with \"TILL\": 3 (title hits first, then the most hits)\n%u | Till count | 1 hit\n"
                   "   Till count Coins.  Cash\n%u | Closing the bar | 2 hits\n"
                   "   Closing the bar Count the till. The till is red. Open Close bar,door\n%u | Safe notes | 1 hit\n"
                   "   Safe notes The till key.  \n",
                   three[2], three[0], three[1]);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_SEARCH, "{\"text\":\"TILL\"}", expected));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_SEARCH, BENCH_STAFF, "{\"text\":\"till\"}"), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "\"till\": 2 (") != NULL);
    (void)snprintf(expected, sizeof expected,
                   "Articles with \"till\": 3 (title hits first, then the most hits)\n%u | Safe notes | 1 hit\n"
                   "   Safe notes The till key.  \n",
                   three[1]);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_SEARCH, "{\"text\":\"till\",\"offset\":2}", expected));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{\"text\":\"\"}",
                                 "text must be 1 to 256 bytes of UTF-8 text without control characters\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_SEARCH, BENCH_OWNER, "{}", "text is required\n"));
}

static void t_history_lists_versions_newest_first_with_their_store_state(ctest_t *test) {
    uint32_t article;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(cash);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, with_article(article, ",\"body\":\"Notes.\"")), 2);
    (void)snprintf(expected, sizeof expected,
                   "History of article %u: Till count (newest first; the last 32 versions are kept)\n"
                   "version 2 | 2026-12-11 16:40 | Olga Example | 20 bytes | text being stored\n"
                   "version 1 | 2026-12-11 16:40 | Olga Example | 20 bytes | text stored\n",
                   article);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_HISTORY, with_article(article, ""), expected));
    bench_at(bench_time_us + KNOWHOW_ASK_WAIT_US + 1);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_HISTORY, with_article(article, "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "20 bytes | text not stored\nversion 1") != NULL);
}

static void t_an_earlier_version_is_read_from_its_blob(ctest_t *test) {
    uint32_t article;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(cash);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, with_article(article, ",\"body\":\"Notes.\"")), 2);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with_article(article, ",\"version\":1")), EVTEST_OK);
    CHECK_EQ_I64(test, bench_wanted(), EVTEST_OK);
    (void)snprintf(expected, sizeof expected,
                   "Article %u: Till count\nVersion 1 of 2, 2026-12-11 16:40 by Olga Example; category 5; staff\nTags: Cash\n\n"
                   "Coins.\n",
                   article);
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), expected);
    CHECK(test, !is_error);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_OWNER, with_article(article, ",\"version\":2,\"offset\":7"),
                                 "offset is past the end of the body, which has 6 bytes\n"));
}

static void t_a_long_body_comes_in_pages(ctest_t *test) {
    uint32_t article;
    uint32_t next;
    const char *reply;
    CHECK(test, knowhow_ask_bench_reset());
    (void)snprintf(asked, sizeof asked, "{\"title\":\"Long\",\"body\":\"");
    memset(asked + 24, 'L', 50000);
    strcpy(asked + 24 + 50000, "\xd0\x96\"}");
    article = bench_create(asked);
    CHECK(test, article != 0u);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_GET, with_article(article, "")), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    next = bench_number_after(reply, " and offset ");
    CHECK(test, strstr(reply, "More: the body has 50002 bytes") != NULL);
    CHECK(test, next > 20000u && next < 24000u);
    CHECK(test, strlen(reply) < 24000u);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_GET, with_article(article, ",\"offset\":24000")), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    CHECK(test, strstr(reply, " and offset ") != NULL);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_GET, with_article(article, ",\"offset\":50000")), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    CHECK(test, strstr(reply, "More:") == NULL);
    CHECK(test, strstr(reply, "\n\n\xd0\x96\n") != NULL);
}

CTEST_SUITE("knowhow_ask_read",
            {"get_shows_title_version_tags_steps_and_body", t_get_shows_title_version_tags_steps_and_body},
            {"staff_see_staff_articles_and_strangers_see_nothing", t_staff_see_staff_articles_and_strangers_see_nothing},
            {"lists_follow_rights_category_and_tag", t_lists_follow_rights_category_and_tag},
            {"search_ranks_title_hits_first_and_hides_owner_articles", t_search_ranks_title_hits_first_and_hides_owner_articles},
            {"history_lists_versions_newest_first_with_their_store_state",
             t_history_lists_versions_newest_first_with_their_store_state},
            {"an_earlier_version_is_read_from_its_blob", t_an_earlier_version_is_read_from_its_blob},
            {"a_long_body_comes_in_pages", t_a_long_body_comes_in_pages})
