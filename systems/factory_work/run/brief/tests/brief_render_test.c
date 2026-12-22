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

CTEST_SUITE("brief_render",
            {"the_brief_matches_the_golden_file", t_the_brief_matches_the_golden_file},
            {"a_bad_input_is_refused", t_a_bad_input_is_refused})
