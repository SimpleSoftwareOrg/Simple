#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/publish/publish.h"

enum { ISSUE = 576, RUN = 1234, MANY = 64, ROW = 128 };

static const uint8_t hash[PUBLISH_HASH_BYTES] = {0x12, 0x34, 0xab, 0xcd};
static const char title[] = "README: name the licence";
static const char rows[] = "M 3 1 README.md\nA 9 0 docs/licence.md\n";
static const char plain_request[] =
    "{\"title\":\"README: name the licence\",\"head\":\"agent/576-1234-1234abcd\",\"base\":\"main\",\"body\":\""
    "Part of #576.\\u000a\\u000a"
    "Written by an agent of the software factory, run 1234. No person has reviewed it yet.\\u000a\\u000a"
    "Files changed: 2 (+12, -1)\\u000a\\u000a~~~\\u000aM 3 1 README.md\\u000aA 9 0 docs/licence.md\\u000a~~~\\u000a\\u000a"
    "agent gave no report\\u000a\"}";
static const char ran_out[] = "~~~\\u000a\\u000aThe run was stopped at its time limit; the agent did not finish."
                              "\\u000a\\u000aagent gave no report\\u000a\"}";
static const char told_end[] =
    "agent reports 2 checks: 1 passed, 1 failed; 0 open questions\\u000a\\u000a"
    "Reported by the agent, not verified:\\u000a\\u000a~~~\\u000apassed make test\\u000afailed echo ?~? ?5\\u000a~~~\\u000a\"}";

static patch_sum sum;
static report agent;
static report_reader reader;
static publish_room room;

static publish_card card_of(void) {
    publish_card card = {.run_id = RUN, .issue = ISSUE, .title = title, .title_len = sizeof title - 1u,
                         .hash = hash, .sum = &sum};
    memset(&sum, 0, sizeof sum);
    sum.files = 2;
    sum.added = 12;
    sum.removed = 1;
    sum.rows_bytes = sizeof rows - 1u;
    memcpy(sum.rows, rows, sizeof rows - 1u);
    return card;
}

static void check_of(uint32_t index, uint8_t result, const char *command) {
    agent.rows[index].result = result;
    agent.rows[index].len = strlen(command) & UINT8_MAX;
    memcpy(agent.rows[index].command, command, strlen(command));
}

static bool ends_with(const char *text, size_t len, const char *tail) {
    size_t size = strlen(tail);
    return len >= size && memcmp(text + len - size, tail, size) == 0;
}

static void t_the_message_is_pinned(ctest_t *test) {
    static const char want[] = "README: name the licence\n\nPart of #576.\n\n"
                               "Written by an agent of the software factory, run 1234.\n";
    publish_card card = card_of();
    static char text[PUBLISH_MESSAGE_MAX];
    CHECK_EQ_U64(test, publish_message(&card, text, sizeof text), sizeof want - 1u);
    CHECK_EQ_STR(test, text, want);
    CHECK_EQ_U64(test, publish_message(&card, text, 40u), 0u);
}

static void t_the_request_without_a_report_is_pinned(ctest_t *test) {
    publish_card card = card_of();
    CHECK_EQ_U64(test, publish_request(&card, &room), sizeof plain_request - 1u);
    CHECK_EQ_STR(test, room.text, plain_request);
}

static void t_the_report_stands_apart(ctest_t *test) {
    publish_card card = card_of();
    size_t len;
    memset(&agent, 0, sizeof agent);
    agent.checks = 2;
    agent.passed = 1;
    agent.failed = 1;
    check_of(0u, REPORT_PASSED, "make test");
    check_of(1u, REPORT_FAILED, "echo ?~? ?5");
    card.agent = &agent;
    len = publish_request(&card, &room);
    CHECK(test, ends_with(room.text, len, told_end));
}

static const char answered_end[] =
    "agent reports 0 checks: 0 passed, 0 failed; 0 open questions\\u000a\\u000a"
    "Done items as the agent answers them; its own words, not checked by the factory:\\u000a\\u000a~~~\\u000a"
    "1. met: One. -- 19 -> 7 ms\\u000a(1 more)\\u000a~~~\\u000a\"}";

static const char unanswered_end[] = "agent reports 0 checks: 0 passed, 0 failed; 0 open questions\\u000a\"}";

static bool request_of(const char *text, const char *tail) {
    publish_card card = card_of();
    if (!report_read(&reader, (const unsigned char *)text, strlen(text), &agent)) return false;
    card.agent = &agent;
    return ends_with(room.text, publish_request(&card, &room), tail);
}

static void t_the_done_items_follow_the_checks(ctest_t *test) {
    CHECK(test, request_of("{\"done_when\":[{\"item\":\"One.\",\"answer\":\"met\",\"note\":\"19 -> 7 ms\"}]}",
                           "1. met: One. -- 19 -> 7 ms\\u000a~~~\\u000a\"}"));
    agent.done_all = 2;
    publish_card card = card_of();
    card.agent = &agent;
    CHECK(test, ends_with(room.text, publish_request(&card, &room), answered_end));
}

static void t_a_report_without_notes_gives_the_body_as_before(ctest_t *test) {
    CHECK(test, request_of("{\"done_when\":[{\"item\":\"One.\",\"answer\":\"met\"}]}", unanswered_end));
    CHECK(test, request_of("{}", unanswered_end));
}

static bool ends_as(uint8_t outcome, uint8_t cause, const char *word) {
    const char *said = publish_unfinished(outcome, cause);
    return said != NULL && strstr(said, word) != NULL;
}

static void t_an_unfinished_run_is_told_before_the_agents_words(ctest_t *test) {
    publish_card card = card_of();
    card.unfinished = publish_unfinished(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL);
    CHECK(test, ends_with(room.text, publish_request(&card, &room), ran_out));
    CHECK(test, ends_as(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, "stopped by order"));
    CHECK(test, ends_as(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, "restart of the factory"));
    CHECK(test, ends_as(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_SIGNAL, "The run failed"));
    CHECK(test, ends_as(RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA, "The run failed"));
    CHECK(test, publish_unfinished(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE) == NULL);
}

static void t_long_lists_say_what_is_left_out(ctest_t *test) {
    publish_card card = card_of();
    sum.files = MANY;
    memset(&agent, 0, sizeof agent);
    agent.checks = REPORT_CHECKS + 3;
    card.agent = &agent;
    CHECK(test, publish_request(&card, &room) > 0u);
    CHECK(test, strstr(room.body, "docs/licence.md\n(62 more)\n~~~\n") != NULL);
    CHECK(test, strstr(room.body, "other \n(3 more)\n~~~\n") != NULL);
}

static void t_the_largest_body_fits(ctest_t *test) {
    publish_card card = card_of();
    memset(sum.rows, 'x', sizeof sum.rows);
    for (size_t index = ROW - 1u; index < sizeof sum.rows; index += ROW) sum.rows[index] = '\n';
    sum.rows_bytes = sizeof sum.rows;
    sum.files = MANY;
    memset(&agent, 0, sizeof agent);
    agent.checks = REPORT_CHECKS;
    for (uint32_t index = 0; index < REPORT_CHECKS; index++) {
        agent.rows[index].result = REPORT_PASSED;
        agent.rows[index].len = REPORT_COMMAND;
        memset(agent.rows[index].command, 'c', REPORT_COMMAND);
    }
    card.agent = &agent;
    CHECK(test, publish_request(&card, &room) > sizeof sum.rows);
    CHECK(test, strstr(room.body, " more)") == NULL);
}

static void t_a_hostile_title_closes_nothing(ctest_t *test) {
    publish_card card = card_of();
    static char text[PUBLISH_MESSAGE_MAX];
    card.title = "Closes #5 @all\n";
    card.title_len = 15u;
    CHECK(test, publish_message(&card, text, sizeof text) > 0u);
    CHECK(test, strncmp(text, "Closes 5 all \n\nPart of #576.", 28u) == 0);
    CHECK(test, publish_request(&card, &room) > 0u);
    CHECK(test, strncmp(room.text, "{\"title\":\"Closes 5 all \",", 25u) == 0);
}

static uint32_t times(const char *text, const char *word) {
    uint32_t count = 0;
    for (const char *found = strstr(text, word); found != NULL; found = strstr(found + 1, word)) count++;
    return count;
}

static void t_hostile_commands_stay_in_the_block(ctest_t *test) {
    static const char told[] = "{\"checks\": [{\"command\": \"~~~\\nCloses #5 @all `id`\", \"result\": \"passed\"}]}";
    publish_card card = card_of();
    CHECK(test, report_read(&reader, (const unsigned char *)told, sizeof told - 1u, &agent));
    card.agent = &agent;
    CHECK(test, publish_request(&card, &room) > 0u);
    CHECK_EQ_U64(test, times(room.body, "~~~"), 4u);
    CHECK_EQ_U64(test, times(room.body, "#"), 1u);
    CHECK_EQ_U64(test, times(room.body, "@"), 0u);
    CHECK_EQ_U64(test, times(room.body, "`"), 0u);
    CHECK_EQ_U64(test, times(room.body, "\npassed "), 1u);
}

CTEST_SUITE("publish_text",
            {"the_message_is_pinned", t_the_message_is_pinned},
            {"the_request_without_a_report_is_pinned", t_the_request_without_a_report_is_pinned},
            {"the_report_stands_apart", t_the_report_stands_apart},
            {"an_unfinished_run_is_told_before_the_agents_words", t_an_unfinished_run_is_told_before_the_agents_words},
            {"long_lists_say_what_is_left_out", t_long_lists_say_what_is_left_out},
            {"the_largest_body_fits", t_the_largest_body_fits},
            {"a_hostile_title_closes_nothing", t_a_hostile_title_closes_nothing},
            {"hostile_commands_stay_in_the_block", t_hostile_commands_stay_in_the_block},
            {"the_done_items_follow_the_checks", t_the_done_items_follow_the_checks},
            {"a_report_without_notes_gives_the_body_as_before", t_a_report_without_notes_gives_the_body_as_before})
