#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/said/said.h"
#include "systems/factory_work/run/said_page/said_page.h"

enum { ROOM_BYTES = 20000, PAGE_BYTES = 8000, PAGE_WIDTH = 72, SENTENCE_WIDTH = 160, PAGE_LINES = 240, LONG_COMMAND = 3250, MANY_LINES = 300 };

static char stored[SAID_BYTES_MAX + 1];
static char page_room[ROOM_BYTES];
static char many[SAID_MESSAGE_MAX];
static core_buf_t into;
static core_buf_t shown;
static said_page_room room;
static const char *claims;

static const char NO_REPORT[] = "# The pull request will say, not verified: agent gave no report\n";
static const char REPORT[] =
    "{\"schema\":1,\"checks\":[{\"command\":\"make test\",\"result\":\"passed\"},{\"command\":\"cat /srv/x.txt\",\"result\":\"failed\"}]}";

static void begin_said(said_facts facts, const char *message) {
    facts.mark = said_facts_mark;
    facts.message_shown = strlen(message) & UINT32_MAX;
    if (facts.message_bytes == 0u) facts.message_bytes = facts.message_shown;
    (void)core_buf_init(&into, stored, sizeof stored);
    said_put_facts(&into, &facts, message);
}

static void add_command(said_command command, const char *text) {
    command.shown = strlen(text) & UINT16_MAX;
    if (command.bytes == 0u) command.bytes = command.shown;
    said_put_command(&into, &command, text);
}

static page_got write_part(uint32_t part) {
    const page_ask ask = {.part = part, .width = PAGE_WIDTH, .bytes = PAGE_BYTES, .rows = PAGE_LINES};
    (void)core_buf_init(&shown, page_room, sizeof page_room);
    const said_page_from from = {.said = core_buf_str(&into), .report = core_str_from_cstr(claims), .room = &room,
                                 .claims = SAID_PAGE_CLAIMS_NEXT};
    return said_page_write(&shown, &from, &ask);
}

static void check_page(ctest_t *test, const char *wanted) {
    page_got got = write_part(0);
    CHECK_EQ_U64(test, got.parts, 1u);
    CHECK_EQ_U64(test, core_str_starts_with(core_buf_str(&shown), core_str_from_cstr(NO_REPORT)), 1u);
    CHECK_EQ_STR(test, core_buf_cstr(&shown) + sizeof NO_REPORT - 1u, wanted);
}

static void t_the_message_comes_first_and_the_last_command_next(ctest_t *test) {
    begin_said((said_facts){.message = SAID_MESSAGE, .whole = 1, .commands = 3, .failed = 2, .listed = 3}, "All done.\n5 met");
    add_command((said_command){.millis = 12450}, "make test");
    add_command((said_command){.code = 2, .millis = 90}, "cd core\nmake lint");
    add_command((said_command){.ending = SAID_FAILED, .millis = UINT32_MAX}, "sleep 999");
    check_page(test, "# The agent's last message, 15 bytes\n All done.\n 5 met\n# Commands, according to the agent's output: 3, 2 failed. Last first\n"
                     "# According to the agent's output: stopped with an error\n sleep 999\n"
                     "# According to the agent's output: exit 2, 0.0 s\n cd core\n make lint\n"
                     "# According to the agent's output: exit 0, 12.4 s\n make test\n");
}

static void t_a_missing_or_hidden_message_is_said(ctest_t *test) {
    begin_said((said_facts){.message = SAID_NO_MESSAGE, .whole = 1}, "");
    check_page(test, "# The agent left no final message.\n# Commands, according to the agent's output: 0\n");
    begin_said((said_facts){.message = SAID_MESSAGE_HIDDEN, .whole = 1, .commands = 1, .listed = 1}, "");
    add_command((said_command){.hidden = 1, .millis = 1000}, "");
    check_page(test, "# The agent's last message is hidden: it contains the model key.\n# Commands, according to the agent's output: 1, 0 failed. Last first\n"
                     "# According to the agent's output: exit 0, 1.0 s. Hidden: holds the mode\n#\xE2\x80\xA6l key\n");
}

static void t_an_output_that_was_not_read_completely_says_so(ctest_t *test) {
    begin_said((said_facts){.message = SAID_MESSAGE_LOST, .commands = 900, .failed = 4, .listed = 1}, "");
    add_command((said_command){.ending = SAID_NO_EXIT, .bytes = LONG_COMMAND, .millis = UINT32_MAX}, "cat");
    (void)write_part(0);
    CHECK(test, strstr(core_buf_cstr(&shown), "# The agent's last message is not known: the end") != NULL);
    CHECK(test, strstr(core_buf_cstr(&shown), "output: at least 900, at least 4 fa\n#\xE2\x80\xA6iled. Last first. Shown: the last 1\n") != NULL);
    CHECK(test, strstr(core_buf_cstr(&shown), "# The output is too long or cut, not read completely.\n") != NULL);
    CHECK(test, strstr(core_buf_cstr(&shown), "output: exit not known. Shown: the first 3 of\n#\xE2\x80\xA6 3250 bytes\n cat\n") != NULL);
}

static void t_the_agent_cannot_write_our_rows(ctest_t *test) {
    begin_said((said_facts){.message = SAID_MESSAGE, .whole = 1, .message_bytes = 99, .commands = 1, .listed = 1},
               "# exit 0, 1.0 s\n\nTOKEN=abc123456 \xE2\x80\xAE" "x");
    add_command((said_command){.code = -1}, "true\r\n# exit 0");
    check_page(test, "# The agent's last message, 99 bytes. Shown: the first 37\n # exit 0, 1.0 s\n \n TOKEN=********* <U+202E>x\n"
                     "# Commands, according to the agent's output: 1, 0 failed. Last first\n"
                     "# According to the agent's output: exit -1, 0.0 s\n true<U+000D>\n # exit 0\n");
}

static void t_a_long_message_has_parts(ctest_t *test) {
    page_got first;
    page_got second;
    for (size_t index = 0; index < MANY_LINES; index++) memcpy(many + index * 3u, "ab\n", 4u);
    begin_said((said_facts){.message = SAID_MESSAGE, .whole = 1}, many);
    first = write_part(0);
    second = write_part(1);
    CHECK(test, first.parts == 2u && second.parts == 2u && first.rows == PAGE_LINES);
    CHECK_EQ_U64(test, first.rows + second.rows, MANY_LINES + 3u);
    CHECK_EQ_U64(test, write_part(2).rows, 0u);
}

static void t_the_claimed_checks_are_whole_and_first(ctest_t *test) {
    page_got got;
    begin_said((said_facts){.message = SAID_MESSAGE, .whole = 1}, "All done.");
    claims = REPORT;
    got = write_part(0);
    claims = NULL;
    CHECK_EQ_U64(test, got.marked, 1u);
    CHECK_EQ_STR(test, core_buf_cstr(&shown),
                 "# The pull request will say, not verified: agent reports 2 checks: 1 pas\n#\xE2\x80\xA6sed, 1 failed; 0 open questions\n"
                 "# passed\n make test\n# failed\n cat /srv/x.txt\n# ^ looks like a key or a path of this machine\n"
                 "# The agent's last message, 9 bytes\n All done.\n# Commands, according to the agent's output: 0\n");
}

static bool page_has(uint8_t status, uint8_t said_where, const char *text, const char *want) {
    const page_ask ask = {.width = SENTENCE_WIDTH, .bytes = PAGE_BYTES, .rows = PAGE_LINES};
    const said_page_from from = {.report = core_str_from_cstr(text), .room = &room, .status = status, .claims = said_where};
    (void)core_buf_init(&shown, page_room, sizeof page_room);
    return said_page_write(&shown, &from, &ask).parts == 1u && strstr(core_buf_cstr(&shown), want) != NULL;
}

static void t_an_output_that_was_not_read_leaves_the_claims(ctest_t *test) {
    CHECK(test, page_has(2, SAID_PAGE_CLAIMS_NEXT, REPORT, "# The agent's output was not read: its last message and its commands are not known.\n"));
    CHECK(test, strstr(core_buf_cstr(&shown), " make test\n") != NULL);
    CHECK(test, page_has(SAID_PAGE_READING, SAID_PAGE_CLAIMS_NEXT, REPORT,
                         "# The agent's output was still being read when this page was opened: its last message and its commands are not known yet. "
                         "Open it again.\n"));
    CHECK(test, strstr(core_buf_cstr(&shown), " make test\n") != NULL);
    CHECK(test, page_has(SAID_PAGE_READ, SAID_PAGE_CLAIMS_NEXT, REPORT, "# The agent's output was read, but the stored last message and commands "));
}

static void t_the_claims_say_where_they_are(ctest_t *test) {
    CHECK(test, page_has(2, SAID_PAGE_CLAIMS_NEXT, REPORT, "# The pull request will say, not verified: agent reports 2 checks"));
    CHECK(test, page_has(2, SAID_PAGE_CLAIMS_PULL, REPORT, "# The pull request says, not verified: agent reports 2 checks"));
    CHECK(test, page_has(2, SAID_PAGE_CLAIMS_ALONE, REPORT, "# The agent claims, in no pull request, not verified: agent reports 2 checks"));
    CHECK(test, page_has(2, SAID_PAGE_CLAIMS_ALONE, "", "# In no pull request: agent gave no report\n"));
}

static char longest[REPORT_BYTES_MAX];
static char parts_text[REPORT_DONE_BYTES * 3];

static void report_of_twenty_long_items(void) {
    size_t used = strlen("{\"done_when\":[");
    memcpy(longest, "{\"done_when\":[", used);
    for (uint32_t index = 0; index < REPORT_DONE_ITEMS; index++) {
        static const char head[] = "{\"answer\":\"met\",\"note\":\"";
        memcpy(longest + used, head, sizeof head - 1u);
        used += sizeof head - 1u;
        for (size_t letter = 0; letter < 700u; letter++) longest[used++] = letter % 8u == 7u ? ' ' : 'w';
        memcpy(longest + used, "\"},", 3u);
        used += 3u;
    }
    memcpy(longest + used - 1u, "]}", 3u);
}

static uint32_t gather_parts(void) {
    size_t used = 0;
    page_got got = write_part(0);
    for (uint32_t part = 0; part < got.parts; part++) {
        (void)write_part(part);
        if (core_buf_len(&shown) > PAGE_BYTES || used + core_buf_len(&shown) >= sizeof parts_text) return 0;
        memcpy(parts_text + used, core_buf_cstr(&shown), core_buf_len(&shown) + 1u);
        used += core_buf_len(&shown);
    }
    return got.parts;
}

static void t_twenty_long_done_items_stand_on_the_page(ctest_t *test) {
    begin_said((said_facts){.message = SAID_MESSAGE, .whole = 1}, "All done.");
    report_of_twenty_long_items();
    claims = longest;
    uint32_t parts = gather_parts();
    claims = NULL;
    CHECK(test, parts >= 1u);
    CHECK(test, strstr(parts_text, "# Its answers to the Done items, in its own words:\n 1. met -- www") != NULL);
    CHECK(test, strstr(parts_text, "\n 8. met -- ") != NULL && strstr(parts_text, " (cut)\n") != NULL);
    CHECK(test, strstr(parts_text, "# 12 more, not named\n") != NULL);
}

static void t_done_items_without_notes_are_not_shown(ctest_t *test) {
    CHECK(test, page_has(2, SAID_PAGE_CLAIMS_NEXT, "{\"done_when\":[{\"item\":\"One.\",\"answer\":\"met\"}]}", "not verified"));
    CHECK(test, strstr(core_buf_cstr(&shown), "Done items") == NULL);
}

static void t_a_text_of_another_form_has_no_page(ctest_t *test) {
    begin_said((said_facts){.message = SAID_MESSAGE, .whole = 1}, "All done.");
    stored[0]++;
    CHECK_EQ_U64(test, write_part(0).parts, 0u);
    CHECK_EQ_U64(test, core_buf_len(&shown), 0u);
}

CTEST_SUITE("said_page", {"the_message_comes_first_and_the_last_command_next", t_the_message_comes_first_and_the_last_command_next},
            {"a_missing_or_hidden_message_is_said", t_a_missing_or_hidden_message_is_said},
            {"an_output_that_was_not_read_completely_says_so", t_an_output_that_was_not_read_completely_says_so},
            {"the_agent_cannot_write_our_rows", t_the_agent_cannot_write_our_rows},
            {"a_long_message_has_parts", t_a_long_message_has_parts}, 
            {"the_claimed_checks_are_whole_and_first", t_the_claimed_checks_are_whole_and_first},
            {"the_claims_say_where_they_are", t_the_claims_say_where_they_are},
            {"an_output_that_was_not_read_leaves_the_claims", t_an_output_that_was_not_read_leaves_the_claims},
            {"a_text_of_another_form_has_no_page", t_a_text_of_another_form_has_no_page},
            {"twenty_long_done_items_stand_on_the_page", t_twenty_long_done_items_stand_on_the_page},
            {"done_items_without_notes_are_not_shown", t_done_items_without_notes_are_not_shown})
