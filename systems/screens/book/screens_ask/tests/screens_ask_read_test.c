#include <string.h>

#include "ctest/ctest.h"
#include "systems/screens/book/screens_ask/tests/screens_ask_bench.h"

static const char try_month[] =
    "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"name\":\"month\",\"title\":\"All nights\"},\"made_from\":0,\"reason\":\"Shorter words\"}";

static void nobody_with(ctest_t *test, uint16_t tool) {
    static const uint32_t people[] = {BENCH_STAFF, BENCH_NOBODY, 0};
    for (uint32_t index = 0; index < sizeof people / sizeof people[0]; index++) {
        CHECK(test, screens_bench_says(screens_bench_ask_as(people[index], tool, "{}"), "changed by the owners, signed in as a person"));
        CHECK(test, screens_bench_failed() && screens_bench_outputs() == 1u);
    }
}

static void t_nobody_but_an_owner(ctest_t *test) {
    bool failed = false;
    CHECK(test, screens_bench_reset());
    for (uint16_t tool = 0; tool < SCREENS_TOOLS; tool++) nobody_with(test, tool);
    const screens_bench_call service = {.conn = 5, .person = BENCH_OWNER, .tool = SCREENS_TOOL_LIST, .caller = CALL_CALLER_PERSON + 1, .arguments = "{}"};
    CHECK_EQ_I64(test, screens_bench_send(&service), EVTEST_OK);
    CHECK(test, screens_bench_says(screens_bench_reply(&failed), "signed in as a person") && failed);
    CHECK(test, screens_bench_ask_as(BENCH_OTHER_OWNER, SCREENS_TOOL_LIST, "{}") != NULL && !screens_bench_failed());
}

static void t_a_tool_of_a_newer_version_is_answered(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_refused(SCREENS_TOOLS, "{}", "this tool is not in this version. Nothing was done."));
    CHECK(test, screens_bench_refused(CALL_TOOL_MAX, "{}", "this tool is not in this version. Nothing was done."));
}

static void t_list(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_LIST, "{}"),
                 "what | number that stands | who and when | why\npage nights | 0 | in the program\nblock month | 0 | in the program\n"
                 "block tips | 0 | in the program\nThe store holds 0 of 4194304 bytes.");
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_LIST, "{\"kind\":\"block\"}"),
                 "what | number that stands | who and when | why\nblock month | 0 | in the program\nblock tips | 0 | in the program\n"
                 "try of the block month | 1 | Olga Example (by Claude), 2026-12-29 | Shorter words | /try/block/month?try=1 on 2026-12-29\n"
                 "The store holds 37 of 4194304 bytes.");
}

static void t_show_gives_text_and_number(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"month\"}"),
                 "The block month: the one in the program (0). To change it, try the changed text with made_from 0.\n\n"
                 "{\"name\":\"month\",\"title\":\"The month\"}");
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_SHOW, "{\"number\":1}"),
                 "The block month, a try: number 1 of Olga Example (by Claude), 2026-12-29, made from 0.\nWhy: Shorter words\n\n"
                 "{\"name\":\"month\",\"title\":\"All nights\"}");
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"month\"}", "with made_from 1.\n\n{\"name\":\"month\""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"month\",\"built_in\":true}", "\"title\":\"The month\""));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"moon\"}", "Not found"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_SHOW, "{\"number\":8}", "Not found"));
}

static void t_the_guide_names_all_there_is(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{}", "A block that works, as it is in the program:\n{\"name\":\"tips\"}\n"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "\nCalendar:"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "juiTone (quiet, accent, success, warning, error)"));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_GUIDE, "{\"about\":\"reads\"}"),
                 "The reads a block can show. For the facts of one: guide with read and its name.\n"
                 "nights.list | arguments: limit (number 1 to 9), range (one of week, month)\n"
                 "Values of an address or a setting that an argument can take with {\"param\":\"...\"}: night");
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_GUIDE, "{\"read\":\"nights.list\"}"),
                 "nights.list | arguments: limit (number 1 to 9), range (one of week, month)\nIn each row:\n- title: text. Night\n"
                 "In the list tips, inside rows:\n- tip_cents: money. One tip, in cents\n- source: state (none cash card)");
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"actions\"}", "\n- tips.give: Gives a tip | takes from the row: id\n"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"actions\"}", "with what will change, unless it is done at once:\n"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"actions\"}",
                                   "\n- tips.seen | done at once, without a question; its words and its place come from the action"
                                   " | takes from the row: id"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_GUIDE, "{\"about\":\"rest\"}", "about is start"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_GUIDE, "{\"read\":\"no.read\"}", "Not found"));
}

static void t_the_guide_shows_how_a_chart_is_written(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "\nBarChart: rows* (list of the row) label* (day, words or juiPick)"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", " with \"@catalogId\": \"io.github.simplesoftwareorg.jui.chart.v1\""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "\"component\":\"Series\""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "field in days (kind day) or ids"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "Fields inside rows:"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}", "{\"@path\":\"/<source>/rows\"}"));
}

static void t_bad_arguments_change_nothing(ctest_t *test) {
    static const char *const wrong[] = {
        "[]", "{", "{\"kind\":\"row\",\"name\":\"month\",\"document\":{},\"reason\":\"a\"}",
        "{\"kind\":\"block\",\"document\":{},\"reason\":\"a\"}", "{\"kind\":\"block\",\"name\":\"Month\",\"document\":{},\"reason\":\"a\"}",
        "{\"kind\":\"block\",\"name\":\"a_name_that_is_far_too_long\",\"document\":{},\"reason\":\"a\"}",
        "{\"kind\":\"block\",\"name\":\"month\",\"reason\":\"a\"}", "{\"kind\":\"block\",\"name\":\"month\",\"document\":7,\"reason\":\"a\"}",
        "{\"kind\":\"block\",\"name\":\"month\",\"document\":\"\",\"reason\":\"a\"}", "{\"kind\":\"block\",\"name\":\"month\",\"document\":{}}",
        "{\"kind\":\"block\",\"name\":\"month\",\"document\":{},\"reason\":\"\"}",
        "{\"kind\":\"block\",\"name\":\"month\",\"document\":{},\"reason\":\"two\\nlines\"}",
        "{\"kind\":\"block\",\"name\":\"month\",\"document\":{},\"reason\":\"a\",\"made_from\":-1}",
        "{\"kind\":\"block\",\"name\":\"month\",\"document\":{},\"reason\":\"a\",\"made_from\":4294967296}",
        "{\"kind\":\"block\",\"name\":\"month\",\"document\":{},\"reason\":\"a\",\"extra\":1}"};
    CHECK(test, screens_bench_reset());
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        const char *reply = screens_bench_ask(SCREENS_TOOL_TRY, wrong[index]);
        if (reply == NULL || !screens_bench_failed() || screens_bench_outputs() != 1u) CHECK_EQ_STR(test, reply, wrong[index]);
        CHECK_EQ_U64(test, screenbook_next_number(screens_bench_book()), 1);
    }
}

CTEST_SUITE("screens_ask_read", {"nobody_but_an_owner", t_nobody_but_an_owner},
            {"a_tool_of_a_newer_version_is_answered", t_a_tool_of_a_newer_version_is_answered},
            {"list", t_list}, {"show_gives_text_and_number", t_show_gives_text_and_number},
            {"the_guide_names_all_there_is", t_the_guide_names_all_there_is},
            {"the_guide_shows_how_a_chart_is_written", t_the_guide_shows_how_a_chart_is_written},
            {"bad_arguments_change_nothing", t_bad_arguments_change_nothing})
