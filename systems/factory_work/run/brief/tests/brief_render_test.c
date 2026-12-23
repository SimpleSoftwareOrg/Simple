#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/agents.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/brief/golden_42.h"
#include "systems/factory_work/run/brief/issue_42.h"

static const char base[] = "0123456789abcdef0123456789abcdef01234567";
static brief_reader reader;
static brief_card card;
static char text[BRIEF_TEXT_MAX];

static void t_the_brief_matches_the_golden_file(ctest_t *test) {
    brief_input input = {.card = &card, .rules = (const char *)brief_agents, .rules_len = brief_agents_len,
                         .base = base, .issue = 42u, .wall_limit_ms = 3600000u};
    size_t len = 0;
    CHECK(test, brief_card_read(&reader, brief_issue_42, brief_issue_42_len, &card));
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    CHECK_EQ_MEM(test, text, len, (const char *)brief_golden_42, brief_golden_42_len);
}

static void t_a_bad_input_is_refused(ctest_t *test) {
    brief_input input = {.card = &card, .rules = NULL, .rules_len = 1u, .base = base, .issue = 42u};
    size_t len = 7u;
    CHECK(test, brief_card_read(&reader, brief_issue_42, brief_issue_42_len, &card));
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_BAD_ISSUE);
    input.rules_len = 0u;
    CHECK_EQ_U64(test, brief_render(&input, NULL, sizeof text, &len), BRIEF_BAD_ISSUE);
    CHECK_EQ_U64(test, brief_render(NULL, text, sizeof text, &len), BRIEF_BAD_ISSUE);
    CHECK_EQ_U64(test, brief_render(&input, text, 100u, &len), BRIEF_BAD_ISSUE);
    CHECK_EQ_U64(test, len, 7u);
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    CHECK(test, len > 0u && text[len - 1u] == '\n');
}

static bool read_card_text(const char *json) {
    return brief_card_read(&reader, (const unsigned char *)json, strlen(json), &card);
}

static void check_sort_rows(ctest_t *test) {
    static const char *const pulls[] = {
        "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":true}",
        "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":null}",
        "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":{}}",
        "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":\"false\"}",
        "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":false,\"pull_request\":true}",
        "{\"title\":\"t\",\"author_association\":\"MEMBER\"}"};
    brief_input input = {.card = &card, .rules = (const char *)brief_agents, .rules_len = brief_agents_len,
                         .base = base, .issue = 42u};
    size_t len = 9u;
    text[0] = 'Z';
    for (size_t index = 0; index < sizeof pulls / sizeof pulls[0]; index++) {
        CHECK(test, read_card_text(pulls[index]));
        CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_PULL);
        CHECK_EQ_U64(test, len, 9u);
        CHECK_EQ_U64(test, (uint8_t)text[0], (uint8_t)'Z');
    }
}

static void t_outsider_and_pull_are_refused(ctest_t *test) {
    static const char *const outsiders[] = {
        "{\"title\":\"t\",\"body\":\"No list.\",\"pull_request\":false}",
        "{\"title\":\"t\",\"body\":\"No list.\",\"author_association\":\"NONE\",\"pull_request\":false}",
        "{\"title\":\"t\",\"body\":\"No list.\",\"author_association\":\"NONE\",\"pull_request\":true}"};
    brief_input input = {.card = &card, .rules = (const char *)brief_agents, .rules_len = brief_agents_len,
                         .base = base, .issue = 42u};
    size_t len = 9u;
    text[0] = 'Z';
    for (size_t index = 0; index < sizeof outsiders / sizeof outsiders[0]; index++) {
        CHECK(test, read_card_text(outsiders[index]));
        CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OUTSIDER);
        CHECK_EQ_U64(test, len, 9u);
        CHECK_EQ_U64(test, (uint8_t)text[0], (uint8_t)'Z');
    }
    check_sort_rows(test);
}

CTEST_SUITE("brief_render",
            {"the_brief_matches_the_golden_file", t_the_brief_matches_the_golden_file},
            {"a_bad_input_is_refused", t_a_bad_input_is_refused},
            {"outsider_and_pull_are_refused", t_outsider_and_pull_are_refused})
