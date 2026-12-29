#include <string.h>

#include "ctest/ctest.h"
#include "systems/screens/book/screens_ask/tests/screens_ask_bench.h"

static const char try_month[] =
    "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"name\":\"month\",\"title\":\"All nights\"},\"made_from\":0,\"reason\":\"Shorter words\"}";

static void t_nobody_but_an_owner(ctest_t *test) {
    static const uint32_t people[] = {BENCH_STAFF, BENCH_NOBODY, 0};
    bool failed = false;
    CHECK(test, bench_reset());
    for (uint16_t tool = 0; tool < SCREENS_TOOLS; tool++) {
        for (uint32_t index = 0; index < sizeof people / sizeof people[0]; index++) {
            CHECK(test, bench_says(bench_ask_as(people[index], tool, "{}"), "changed by the owners, signed in as a person"));
            CHECK(test, bench_failed() && bench_outputs() == 1u);
        }
    }
    const bench_call service = {.conn = 5, .person = BENCH_OWNER, .tool = SCREENS_TOOL_LIST, .caller = CALL_CALLER_PERSON + 1, .arguments = "{}"};
    CHECK_EQ_I64(test, bench_send(&service), EVTEST_OK);
    CHECK(test, bench_says(bench_reply(&failed), "signed in as a person") && failed);
    CHECK(test, bench_ask_as(BENCH_OTHER_OWNER, SCREENS_TOOL_LIST, "{}") != NULL && !bench_failed());
}

static void t_list_and_show(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK_EQ_STR(test, bench_ask(SCREENS_TOOL_LIST, "{}"),
                 "what | number that stands | who and when | why\npage nights | 0 | in the program\nblock month | 0 | in the program\n"
                 "block tips | 0 | in the program");
    CHECK(test, bench_ask(SCREENS_TOOL_TRY, try_month) != NULL && !bench_failed());
    CHECK_EQ_STR(test, bench_ask(SCREENS_TOOL_LIST, "{\"kind\":\"block\"}"),
                 "what | number that stands | who and when | why\nblock month | 0 | in the program\nblock tips | 0 | in the program\n"
                 "try of the block month | 1 | Olga Example (by Claude), 2026-12-29 | Shorter words | /try/block/month?try=1");
    CHECK_EQ_STR(test, bench_ask(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"month\"}"),
                 "The block month: the one in the program (0). To change it, try the changed text with made_from 0.\n\n"
                 "{\"name\":\"month\",\"title\":\"The month\"}");
    CHECK_EQ_STR(test, bench_ask(SCREENS_TOOL_SHOW, "{\"number\":1}"),
                 "The block month, a try: number 1 of Olga Example (by Claude), 2026-12-29, made from 0.\nWhy: Shorter words\n\n"
                 "{\"name\":\"month\",\"title\":\"All nights\"}");
    CHECK(test, bench_ask(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}") != NULL && !bench_failed());
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"month\"}"), "with made_from 1.\n\n{\"name\":\"month\",\"title\":\"All"));
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"month\",\"built_in\":true}"), "\"title\":\"The month\""));
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_SHOW, "{\"kind\":\"block\",\"name\":\"moon\"}"), "Not found") && bench_failed());
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_SHOW, "{\"number\":8}"), "Not found") && bench_failed());
}

static void t_the_guide_names_all_there_is(ctest_t *test) {
    CHECK(test, bench_reset());
    const char *reply = bench_ask(SCREENS_TOOL_GUIDE, "{}");
    CHECK(test, bench_says(reply, "A block that works, as it is in the program:\n{\"name\":\"tips\"}\n") && !bench_failed());
    reply = bench_ask(SCREENS_TOOL_GUIDE, "{\"about\":\"document\"}");
    CHECK(test, bench_says(reply, "\nCalendar:") && bench_says(reply, "juiTone (quiet, accent, success, warning, error)") && !bench_failed());
    CHECK_EQ_STR(test, bench_ask(SCREENS_TOOL_GUIDE, "{\"about\":\"reads\"}"),
                 "The reads a block can show. For the facts of one: guide with read and its name.\n"
                 "nights.list | arguments: limit (number 1 to 9), range (one of week, month)\n"
                 "Values of an address or a setting that an argument can take with {\"param\":\"...\"}: night");
    CHECK_EQ_STR(test, bench_ask(SCREENS_TOOL_GUIDE, "{\"read\":\"nights.list\"}"),
                 "nights.list | arguments: limit (number 1 to 9), range (one of week, month)\nIn each row:\n- title: text. Night\n"
                 "In the list tips, inside rows:\n- tip_cents: money. One tip, in cents\n- source: state (none cash card)");
    reply = bench_ask(SCREENS_TOOL_GUIDE, "{\"about\":\"actions\"}");
    CHECK(test, bench_says(reply, "\n- tips.give: Gives a tip | takes from the row: id") && !bench_failed());
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_GUIDE, "{\"about\":\"rest\"}"), "about is start") && bench_failed());
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_GUIDE, "{\"read\":\"no.read\"}"), "Not found") && bench_failed());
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
    CHECK(test, bench_reset());
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        const char *reply = bench_ask(SCREENS_TOOL_TRY, wrong[index]);
        if (reply == NULL || !bench_failed() || bench_outputs() != 1u) CHECK_EQ_STR(test, reply, wrong[index]);
        CHECK_EQ_U64(test, screenbook_next_number(bench_book()), 1);
    }
}

enum { ASK_ROOM = 65000, PART_BYTES = 34 };
static char asking[ASK_ROOM];

static void ask_with(uint32_t bytes, bool as_text) {
    static const char part[] = "{\"id\":\"p1\",\"text\":\"a\",\"weight\":1}";
    static const char escaped[] = "{\\\"id\\\":\\\"p1\\\",\\\"text\\\":\\\"a\\\",\\\"weight\\\":1}";
    const char *piece = as_text ? escaped : part;
    uint32_t held = 0;
    asking[0] = 0;
    strcat(asking, "{\"kind\":\"block\",\"name\":\"month\",\"reason\":\"a\",\"document\":");
    strcat(asking, as_text ? "\"{\\\"rows\\\":[" : "{\"rows\":[");
    char *end = asking + strlen(asking);
    for (held = 0; held + PART_BYTES + 12 < bytes; held += PART_BYTES + 1) {
        if (held != 0) *end++ = ',';
        memcpy(end, piece, strlen(piece));
        end += strlen(piece);
    }
    memcpy(end, as_text ? "]}\"}" : "]}}", as_text ? 5 : 4);
}

static void t_a_document_of_sixteen_thousand_bytes(ctest_t *test) {
    CHECK(test, bench_reset());
    ask_with(SCREENBOOK_TEXT_BYTES - 40, false);
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_TRY, asking), "Try 1 of the block month is stored."));
    ask_with(SCREENBOOK_TEXT_BYTES - 40, true);
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_TRY, asking), "Try 2 of the block month is stored."));
    CHECK(test, bench_ask(SCREENS_TOOL_SHOW, "{\"number\":2}") != NULL && !bench_failed());
    ask_with(SCREENBOOK_TEXT_BYTES + 200, false);
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_TRY, asking), "longer than 16384 bytes"));
    ask_with(SCREENBOOK_TEXT_BYTES + 200, true);
    CHECK(test, bench_says(bench_ask(SCREENS_TOOL_TRY, asking), "longer than 16384 bytes"));
}

CTEST_SUITE("screens_ask_read", {"nobody_but_an_owner", t_nobody_but_an_owner}, {"list_and_show", t_list_and_show},
            {"the_guide_names_all_there_is", t_the_guide_names_all_there_is},
            {"bad_arguments_change_nothing", t_bad_arguments_change_nothing},
            {"a_document_of_sixteen_thousand_bytes", t_a_document_of_sixteen_thousand_bytes})
