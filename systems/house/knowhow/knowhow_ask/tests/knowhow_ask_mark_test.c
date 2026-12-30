#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

static const int64_t day_us = 86400000000;
static const char closing[] = "{\"title\":\"Closing the bar\",\"body\":\"Count the till.\",\"category\":3}";
static const char cash[] = "{\"title\":\"Till count\",\"body\":\"Coins.\",\"category\":5}";
static const char secret[] = "{\"title\":\"Safe notes\",\"body\":\"The key.\",\"access\":\"owners\"}";
static char asked[512];
static char expected[4096];
static char second[1024];
static uint32_t articles[3];
static bool is_error;
static const char people_text[] = "people must be a list of at most 16 different person numbers from the people list\n";

static const char *with(uint32_t article, const char *more) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u%s}", article, more);
    return asked;
}

static const char *with_target(uint32_t article, uint32_t target, const char *more) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u,\"target\":%u%s}", article, target, more);
    return asked;
}

static const char *say(const char *format, uint32_t first, uint32_t other) {
    uint32_t values[2] = {first, other};
    uint32_t next = 0;
    size_t used = 0;
    for (const char *place = format; *place != 0 && used + 16u < sizeof expected; place++) {
        if (place[0] == '%' && place[1] == 'u' && next < 2u) {
            used += (size_t)snprintf(expected + used, sizeof expected - used, "%u", values[next]);
            next++;
            place++;
            continue;
        }
        expected[used] = *place;
        used++;
    }
    expected[used] = 0;
    return expected;
}

static bool three_articles(void) {
    if (!knowhow_ask_bench_reset()) return false;
    articles[0] = bench_create(closing);
    articles[1] = bench_create(cash);
    articles[2] = bench_create(secret);
    return articles[0] != 0u && articles[1] != 0u && articles[2] != 0u;
}

static const char *head_of(uint32_t article, const char *title, uint32_t category, const char *access) {
    static char head[512];
    (void)snprintf(head, sizeof head, "Article %u: %s\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category %u; %s\n", article,
                   title, category, access);
    return head;
}

static void t_a_link_shows_in_get_for_those_who_may_see_its_target(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK(test, bench_done_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(articles[0], articles[1], ""),
                              say("Article %u now links to article %u.\n", articles[0], articles[1])));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(articles[0], articles[2], ",\"linked\":true"),
                              say("Article %u now links to article %u.\n", articles[0], articles[2])));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_LINK, with_target(articles[0], articles[1], ""),
                                say("Article %u already links to article %u; nothing was changed.\n", articles[0], articles[1])));
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    (void)snprintf(second, sizeof second, "%sSee also: %u Till count; %u Safe notes\n\nCount the till.\n",
                   head_of(articles[0], "Closing the bar", 3, "staff"), articles[1], articles[2]);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_GET, with(articles[0], ""), second));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[0], "")), EVTEST_OK);
    (void)snprintf(second, sizeof second, "%sSee also: %u Till count\n\nCount the till.\n",
                   head_of(articles[0], "Closing the bar", 3, "staff"), articles[1]);
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), second);
    CHECK(test, bench_done_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(articles[0], articles[1], ",\"linked\":false"),
                              say("Article %u no longer links to article %u.\n", articles[0], articles[1])));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_LINK, with_target(articles[0], articles[1], ",\"linked\":false"),
                                say("Article %u does not link to article %u; nothing was changed.\n", articles[0], articles[1])));
}

static void t_links_are_refused_with_clear_texts(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(articles[0], articles[0], ""),
                                 "target must be another article than article\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(articles[0], 999, ""),
                                 "Not found: there is no know-how article 999.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with(articles[0], ""), "target is required\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(articles[0], articles[1], ",\"linked\":1"),
                                 "linked must be true or false\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_STAFF, with_target(articles[0], articles[1], ""),
                                 "Refused: only owners can link know-how articles; nothing was changed.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_STAFF, with_target(articles[2], articles[1], ""),
                                 say("Not found: there is no know-how article %u.\n", articles[2], 0)));
}

static void t_an_article_links_to_at_most_sixteen_others(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, knowhow_ask_bench_reset());
    first = bench_create(closing);
    for (uint32_t index = 0; index < 17u; index++) {
        uint32_t other = bench_create(cash);
        bool done = bench_done_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(first, other, ""),
                                  say("Article %u now links to article %u.\n", first, other));
        if (index < 16u) CHECK(test, done);
        if (index < 16u) continue;
        CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LINK, BENCH_OWNER, with_target(first, other, ""),
                                     say("Refused: article %u already links to 16 articles, the most it can; remove a link first; "
                                         "nothing was changed.\n", first, 0)));
    }
    CHECK_EQ_U64(test, knowhow_keep_links(knowhow_keep_find(knowhow_ask_bench_book(), first)), 16);
}

static void t_a_check_today_makes_the_article_stale_180_days_later(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    articles[0] = bench_create(closing);
    CHECK(test, bench_done_is(KNOWHOW_TOOL_CHECK, BENCH_OWNER, with(articles[0], ""),
                              say("Checked article %u, version 1, on 2026-12-11; it turns stale on 2027-06-09 unless it is "
                                  "checked again.\n", articles[0], 0)));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_CHECK, with(articles[0], ""),
                                say("Article %u, version 1, was already checked today; nothing was changed.\n", articles[0], 0)));
    bench_at(bench_time_us + 100 * day_us);
    articles[1] = bench_create(cash);
    bench_at(bench_time_us + 179 * day_us);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_LIST, "{\"stale\":true}"), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "No article matches.") != NULL);
    bench_at(bench_time_us + 180 * day_us);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_LIST, "{\"stale\":true}"), EVTEST_OK);
    (void)snprintf(second, sizeof second, "%u | Closing the bar | category 3 | staff | version 1 | 2026-12-11 16:40 by Olga Example | stale\n",
                   articles[0]);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), second) != NULL);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "Till count") == NULL);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_GET, with(articles[0], "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "\nChecked 2026-12-11 by Olga Example at version 1; stale: not checked for 180 days or "
                                                "more.\n") != NULL);
    bench_at(bench_time_us + 280 * day_us);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[1], "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "\nNever checked; stale: not checked for 180 days or more.\n") != NULL);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CHECK, BENCH_STAFF, with(articles[1], ""),
                                 "Refused: only owners can mark know-how articles checked; nothing was changed.\n"));
}

static void t_an_archived_article_leaves_list_and_search_until_it_comes_back(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK(test, bench_done_is(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, with(articles[1], ""),
                              say("Archived article %u: list and search leave it out; archive it with archived false to bring it "
                                  "back.\n", articles[1], 0)));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_ARCHIVE, with(articles[1], ",\"archived\":true"),
                                say("Article %u is already archived; nothing was changed.\n", articles[1], 0)));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_LIST, "{}"), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "Till count") == NULL);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_SEARCH, "{\"text\":\"coins\"}"), EVTEST_OK);
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), "Articles with \"coins\": 0 (title hits first, then the most hits)\n");
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"archived\":true}"), EVTEST_OK);
    (void)snprintf(second, sizeof second, "Know-how articles (number | title | category | access | version | changed):\n"
                   "%u | Till count | category 5 | staff | version 1 | 2026-12-11 16:40 by Olga Example | archived\n", articles[1]);
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), second);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[1], "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "\nArchived: list and search leave it out.\n") != NULL);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_ARCHIVE, BENCH_STAFF, with(articles[1], ",\"archived\":false"),
                                 "Refused: only owners can archive know-how articles or bring them back; nothing was changed.\n"));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, with(articles[1], ",\"archived\":false"),
                              say("Article %u is back in use.\n", articles[1], 0)));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_ARCHIVE, with(articles[1], ",\"archived\":false"),
                                say("Article %u is not archived; nothing was changed.\n", articles[1], 0)));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_SEARCH, "{\"text\":\"coins\"}"), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "\"coins\": 1 ") != NULL);
}

static void t_required_reading_is_set_by_roles_and_positions(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK(test, bench_done_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[0], ",\"roles\":[\"door\",\"bar\"],\"positions\":[5,3,5]"),
                              say("Article %u is required reading for bar, door (roles are set with labour set_role); positions 3, 5.\n", articles[0], 0)));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_REQUIRE, with(articles[0], ",\"roles\":[\"bar\",\"door\"],\"positions\":[3,5]"),
                                say("Article %u already has that required reading; nothing was changed.\n", articles[0], 0)));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_LIST, "{\"category\":3}"), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "Olga Example | required reading\n") != NULL);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[0], "")), EVTEST_OK);
    (void)snprintf(second, sizeof second,
                   "%sRequired reading for bar, door (roles are set with labour set_role); positions 3, 5.\nYou have not marked version 1 read; "
                   "mark_knowhow_read records it.\n\nCount the till.\n", head_of(articles[0], "Closing the bar", 3, "staff"));
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), second);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[0], ",\"roles\":[\"cook\"]"),
                                 "roles must be a list of the staff roles bar and door (roles are set with labour set_role)\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[0], ",\"positions\":[33]"),
                                 "positions must be a list of at most 32 staff position numbers from 1 to 32\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[0], ""),
                                 "give everyone, people, roles, positions or a mix; what is left out is cleared\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_STAFF, with(articles[0], ",\"roles\":[]"),
                                 "Refused: only owners can set the required reading of know-how articles; nothing was changed.\n"));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[0], ",\"roles\":[],\"positions\":[]"),
                              say("Article %u is no longer required reading.\n", articles[0], 0)));
}

static void t_required_reading_needs_no_roles(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK(test, bench_done_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"everyone\":true"),
                              say("Article %u is required reading for everyone.\n", articles[1], 0)));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"people\":[2,1]"),
                              say("Article %u is required reading for Sam Example, Olga Example.\n", articles[1], 0)));
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_REQUIRE, with(articles[1], ",\"people\":[2,1],\"roles\":[]"),
                                say("Article %u already has that required reading; nothing was changed.\n", articles[1], 0)));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[1], "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "\nRequired reading for Sam Example, Olga Example.\nYou have not marked version 1") != NULL);
}

static void t_named_readers_are_active_people_listed_once(ctest_t *test) {
    CHECK(test, three_articles());
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"people\":[3]"), people_text));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"people\":[2,2]"), people_text));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"everyone\":1"),
                                 "everyone must be true or false\n"));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"everyone\":true,\"people\":[1]"),
                              say("Article %u is required reading for everyone; Olga Example.\n", articles[1], 0)));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, with(articles[1], ",\"people\":[1]"),
                              say("Article %u is required reading for Olga Example.\n", articles[1], 0)));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[1], "")), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "You have not marked") == NULL);
}

CTEST_SUITE("knowhow_ask_mark",
            {"a_link_shows_in_get_for_those_who_may_see_its_target", t_a_link_shows_in_get_for_those_who_may_see_its_target},
            {"links_are_refused_with_clear_texts", t_links_are_refused_with_clear_texts},
            {"an_article_links_to_at_most_sixteen_others", t_an_article_links_to_at_most_sixteen_others},
            {"a_check_today_makes_the_article_stale_180_days_later", t_a_check_today_makes_the_article_stale_180_days_later},
            {"an_archived_article_leaves_list_and_search_until_it_comes_back",
             t_an_archived_article_leaves_list_and_search_until_it_comes_back},
            {"required_reading_is_set_by_roles_and_positions", t_required_reading_is_set_by_roles_and_positions},
            {"required_reading_needs_no_roles", t_required_reading_needs_no_roles},
            {"named_readers_are_active_people_listed_once", t_named_readers_are_active_people_listed_once})
