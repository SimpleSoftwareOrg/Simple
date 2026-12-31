#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

static const char closing[] = "{\"title\":\"Closing the bar\",\"body\":\"Count the till.\",\"category\":3}";
static const char secret[] = "{\"title\":\"Safe notes\",\"body\":\"The key.\",\"access\":\"owners\"}";
static char asked[512];
static char expected[1024];
static knowhow_receipts preset;
static uint32_t articles[2];
static bool is_error;

static const char *with(uint32_t article, const char *more) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u%s}", article, more);
    return asked;
}

static const char *say(const char *format, uint32_t first) {
    uint32_t values[2] = {first, 0};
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

static bool two_articles(void) {
    if (!knowhow_ask_bench_reset()) return false;
    articles[0] = bench_create(closing);
    articles[1] = bench_create(secret);
    return articles[0] != 0u && articles[1] != 0u;
}

static const char *reply_as(uint16_t tool, uint32_t person, const char *arguments) {
    if (knowhow_ask_bench_ask_as(tool, person, arguments) != EVTEST_OK) return "";
    return knowhow_ask_bench_reply(&is_error);
}

static void t_staff_mark_an_article_read_and_owners_see_who_did(ctest_t *test) {
    CHECK(test, two_articles());
    CHECK(test, bench_done_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ""),
                              say("Article %u, version 1, is marked read by you.\n", articles[0])));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ",\"version\":1")), EVTEST_OK);
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), say("Article %u, version 1, was already marked read by you; nothing was changed.\n",
                                                   articles[0]));
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    CHECK(test, strstr(reply_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[0], "")), "\nYou marked version 1 read.\n\n") != NULL);
    CHECK(test, strstr(reply_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[0], "")), "Marked read for") == NULL);
    CHECK(test, strstr(reply_as(KNOWHOW_TOOL_GET, BENCH_OWNER, with(articles[0], "")), "\nMarked read for version 1: Sam Example\n\n") !=
                    NULL);
    CHECK(test, strstr(reply_as(KNOWHOW_TOOL_GET, BENCH_OWNER, with(articles[0], "")), "You ") == NULL);
    CHECK(test, bench_done_is(KNOWHOW_TOOL_READ, BENCH_OWNER, with(articles[1], ""),
                              say("Article %u, version 1, is marked read by you.\n", articles[1])));
}

static void t_a_new_version_wants_a_new_read(ctest_t *test) {
    CHECK(test, two_articles());
    CHECK(test, bench_done_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ""),
                              say("Article %u, version 1, is marked read by you.\n", articles[0])));
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, with(articles[0], ",\"body\":\"Count the till twice.\"")), 2);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ",\"version\":1"),
                                 "Refused: version 1 is not the current version; read the current version and mark that; nothing was "
                                 "changed.\n"));
    CHECK(test, strstr(reply_as(KNOWHOW_TOOL_GET, BENCH_OWNER, with(articles[0], "")), "\nMarked read for version 1: Sam Example\n") !=
                    NULL);
    CHECK(test, strstr(reply_as(KNOWHOW_TOOL_GET, BENCH_STAFF, with(articles[0], "")), "You ") == NULL);
    CHECK(test, bench_done_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ",\"version\":2"),
                              say("Article %u, version 2, is marked read by you.\n", articles[0])));
    CHECK(test, knowhow_keep_has_read(bench_receipts(), articles[0], 2, BENCH_STAFF));
}

static void t_owners_only_articles_are_not_found_for_staff_in_every_new_tool(ctest_t *test) {
    static const uint16_t tools[] = {KNOWHOW_TOOL_LINK, KNOWHOW_TOOL_CHECK, KNOWHOW_TOOL_ARCHIVE, KNOWHOW_TOOL_REQUIRE,
                                     KNOWHOW_TOOL_READ};
    char arguments[128];
    CHECK(test, two_articles());
    (void)snprintf(arguments, sizeof arguments, "{\"article\":%u,\"target\":%u,\"roles\":[\"bar\"]}", articles[1], articles[0]);
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK(test, knowhow_ask_bench_refused_is(tools[index], BENCH_STAFF, arguments, say("Not found: there is no know-how article %u.\n", articles[1])));
        CHECK(test, knowhow_ask_bench_refused_is(tools[index], BENCH_STAFF, "{\"article\":4000000000,\"target\":1}",
                                     "Not found: there is no know-how article 4000000000.\n"));
        CHECK(test, knowhow_ask_bench_refused_is(tools[index], BENCH_STRANGER, arguments,
                                     "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.\n"));
        CHECK(test, knowhow_ask_bench_refused_is(tools[index], BENCH_GONE, arguments,
                                     "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.\n"));
    }
}

static void t_read_marks_keep_64_people_and_refuse_the_65th(ctest_t *test) {
    CHECK(test, two_articles());
    memset(&preset, 0, sizeof preset);
    preset.reader_count = KNOWHOW_KEEP_READERS;
    for (uint32_t place = 0; place < KNOWHOW_KEEP_READERS; place++) preset.readers[place] = 1000u + place;
    CHECK(test, bench_preset_receipts(&preset));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ""),
                                 "Refused: read marks are kept for 64 people and all 64 places are taken; nothing was changed.\n"));
    preset.readers[KNOWHOW_KEEP_READERS - 1u] = BENCH_STAFF;
    CHECK(test, bench_preset_receipts(&preset));
    CHECK(test, bench_done_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ""),
                              say("Article %u, version 1, is marked read by you.\n", articles[0])));
    CHECK(test, knowhow_keep_has_read(bench_receipts(), articles[0], 1, BENCH_STAFF));
}

static void t_the_new_tools_refuse_unknown_arguments(ctest_t *test) {
    CHECK(test, two_articles());
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_READ, BENCH_STAFF, with(articles[0], ",\"person\":2"), "unknown argument: person.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CHECK, BENCH_OWNER, with(articles[0], ",\"day\":3"), "unknown argument: day.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, with(articles[0], ",\"archived\":\"yes\""),
                                 "archived must be true or false\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"stale\":1}", "stale must be true or false\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_READ, BENCH_STAFF, "{}", "article is required\n"));
}

CTEST_SUITE("knowhow_ask_receipt",
            {"staff_mark_an_article_read_and_owners_see_who_did", t_staff_mark_an_article_read_and_owners_see_who_did},
            {"a_new_version_wants_a_new_read", t_a_new_version_wants_a_new_read},
            {"owners_only_articles_are_not_found_for_staff_in_every_new_tool",
             t_owners_only_articles_are_not_found_for_staff_in_every_new_tool},
            {"read_marks_keep_64_people_and_refuse_the_65th", t_read_marks_keep_64_people_and_refuse_the_65th},
            {"the_new_tools_refuse_unknown_arguments", t_the_new_tools_refuse_unknown_arguments})
