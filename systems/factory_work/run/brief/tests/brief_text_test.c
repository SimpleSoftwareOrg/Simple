#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"

enum { MOST_STEPS = 500 };
enum { BIG_BODY = 60000, ITEMS = 400, LONG_RULES = 16385, SLACK = 64, LARGE_ISSUE = 18000, ISSUE_LINE = 50 };

static const char base[] = "0123456789abcdef0123456789abcdef01234567";
static const char list_head[] = "## Done when\n\n- [ ] One.\n\n# Notes\n\n";
static const char item_line[] = "- [ ] aaaaaaaaaa\n";
static const char result_tail[] =
    "- Last, run `jq -e type /work/repo/.git/factory/result.json`: one JSON object with nothing behind it prints \"object\" once and no error.\n";
static brief_card card;
static char text[BRIEF_TEXT_MAX];
static char rules[LONG_RULES];

static void card_of(const char *title, const char *labels, const char *body) {
    memset(&card, 0, sizeof card);
    card.author = BRIEF_AUTHOR_INSIDE;
    card.sort = BRIEF_SORT_ISSUE;
    card.title_len = strlen(title) & UINT32_MAX;
    card.labels_len = strlen(labels) & UINT32_MAX;
    card.body_len = strlen(body) & UINT32_MAX;
    memcpy(card.title, title, card.title_len);
    memcpy(card.labels, labels, card.labels_len);
    memcpy(card.body, body, card.body_len);
}

static uint8_t render(size_t rules_len, size_t *len) {
    brief_input input = {.card = &card, .rules = rules, .rules_len = rules_len, .base = base, .issue = 7u,
                         .step_limit = MOST_STEPS};
    return brief_render(&input, text, sizeof text, len);
}

static bool holds(size_t len, const char *needle) {
    size_t want = strlen(needle);
    for (size_t start = 0; start + want <= len; start++) {
        if (memcmp(text + start, needle, want) == 0) return true;
    }
    return false;
}

static bool timed(uint32_t wall_limit_ms, const char *needle) {
    brief_input input = {.card = &card, .rules = rules, .base = base, .issue = 7u, .wall_limit_ms = wall_limit_ms};
    size_t len = 0;
    if (brief_render(&input, text, sizeof text, &len) != BRIEF_OK) return false;
    return holds(len, needle);
}

static void t_the_wall_limit_is_told_in_minutes(ctest_t *test) {
    card_of("t", "", "## Done when\n- [ ] One.\n");
    CHECK(test, timed(3600000u, "\n- You have 60 minutes in all; the run is stopped when they are over. Run `date` first, "
                                "and leave the last 10 minutes for the checks and the result.\n"));
    CHECK(test, timed(1319999u, "- You have 21 minutes in all;") && timed(1319999u, "Run `date` first"));
    CHECK(test, timed(1200000u, "\n- You have 20 minutes in all; the run is stopped when they are over.\n"));
    CHECK(test, !timed(1200000u, "Run `date`"));
    CHECK(test, timed(60000u, "- You have 1 minute in all;"));
    CHECK(test, !timed(59999u, "You have"));
}

static bool counted(uint32_t step_limit, const char *needle) {
    brief_input input = {.card = &card, .rules = rules, .base = base, .issue = 7u, .wall_limit_ms = 60000u, .step_limit = step_limit};
    size_t len = 0;
    if (brief_render(&input, text, sizeof text, &len) != BRIEF_OK) return false;
    return holds(len, needle);
}

static void t_the_step_limit_is_told(ctest_t *test) {
    card_of("t", "", "## Done when\n- [ ] One.\n");
    CHECK(test, counted(150u, " over.\n- You have 150 steps in all; the run is stopped when you begin one more. "
                              "A step is one answer of yours with its tool calls.\n"));
    CHECK(test, counted(1u, "\n- You have 1 step in all;"));
    CHECK(test, !counted(0u, " in all; the run is stopped when you begin one more."));
}

static void t_the_result_is_written_early_and_no_stress_runs(ctest_t *test) {
    card_of("t", "", "## Done when\n- [ ] One.\n");
    CHECK(test, timed(3600000u, "\n- Do not run stress or endurance runs; the factory's people run those.\n"));
    CHECK(test, timed(3600000u, "\nWrite your result to /work/repo/.git/factory/result.json, with this shape:\n"));
    CHECK(test, timed(3600000u, "\n- Write it first as soon as the first check has passed, and update it after each later "
                                "step. List only checks that you ran.\n- files_changed:"));
}

static void t_lines_are_trimmed_and_controls_blanked(ctest_t *test) {
    size_t len = 0;
    card_of("A\tB\001C  ", "", "Intro \x7f\n## Done when \n- [ ] One\n- [ ]   \n- [x] Two\n# Next\n- [ ] Three\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, holds(len, "# Issue #7: your task\n"));
    CHECK(test, holds(len, "\n> Title: A\tB C\n> Labels: (none)\n>\n> Intro\n> ## Done when\n> - [ ] One\n> - [ ]\n"));
    CHECK(test, holds(len, "holds:\n\n- [ ] One\n\n## The repository's rules\n\n"));
    CHECK(test, holds(len, "> - [ ] Three\n"));
    CHECK(test, !holds(len, "\n- [ ] Three\n"));
}

static bool holds_any_case(size_t len, const char *word) {
    size_t length = strlen(word);
    for (size_t place = 0; place + length <= len; place++) {
        if (strncasecmp(text + place, word, length) == 0) return true;
    }
    return false;
}

static void t_the_brief_names_no_project_and_no_check_of_its_own(ctest_t *test) {
    static const char *const words[] = {"jui", "SimpleSoftwareOrg", "gate_job", "build.sh", "buck"};
    size_t len = 0;
    card_of("t", "", "## Done when\n- [ ] One.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) CHECK(test, !holds_any_case(len, words[index]));
    CHECK(test, holds(len, "the checks that .github/factory/brief.md, quoted above, names"));
}

static void t_hidden_characters_reach_no_brief(ctest_t *test) {
    size_t len = 0;
    card_of("a\xe2\x80\xae" "z", "la\xc2\xad" "bel", "x\xf3\xa0\x81\x81y\n## Done when\n- [ ] O\xe2\x80\x8bne \xc3\xa9\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, holds(len, "\n> Title: az\n> Labels: label\n>\n> xy\n"));
    CHECK(test, holds(len, "holds:\n\n- [ ] One \xc3\xa9\n"));
    card_of("Party \u2764\uFE0F!", "a\uFE0F\uFE0Fb", "\U0001F468\u200D\U0001F469\u200D\U0001F467\n## Done when\n- [ ] One\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, holds(len, "\n> Title: Party \u2764\uFE0F!\n> Labels: ab\n>\n> \U0001F468\u200D\U0001F469\u200D\U0001F467\n"));
}

static void t_a_missing_list_is_no_done(ctest_t *test) {
    size_t len = 0;
    card_of("t", "", "No list here.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
    card_of("t", "", "## Done when\n\nNothing yet.\n- [x] Done already.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
    card_of("t", "", "### Done when\n- [ ] One.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
    card_of("t", "", "");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
}

static void t_a_plain_done_line_starts_a_list(ctest_t *test) {
    size_t len = 0;
    card_of("t", "", "Why\n\nDone when: \n\n- First.\n- [ ] Second.\n- [x] Old.\n\n- Not an item.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, holds(len, "holds:\n\n- [ ] First.\n- [ ] Second.\n\n## The repository's rules"));
    card_of("t", "", "## Done when\n\n- One.\n\n- Two.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, holds(len, "holds:\n\n- [ ] One.\n- [ ] Two.\n\n## The repository's rules"));
    card_of("t", "", "Done when: it works.\n- One.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
    card_of("t", "", "Done when:\n# Next\n- One.\n");
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
}

static void t_a_bold_done_line_starts_a_list(ctest_t *test) {
    static const char *const bodies[] = {
        "Why\n\n**Done when**\n- First.\n- [ ] Second.\n\n- Not an item.\n",
        "Why\n\n**Done when:**\n\n- First.\n- Second.\n\n- Not an item.\n",
        "Why\n\n**Done when**: \r\n- First.\r\n- Second.\r\n# Next\n- Not an item.\n"};
    size_t len = 0;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        card_of("t", "", bodies[index]);
        CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
        CHECK(test, holds(len, "holds:\n\n- [ ] First.\n- [ ] Second.\n\n## The repository's rules"));
    }
}

static void t_a_line_that_only_holds_the_words_is_no_list(ctest_t *test) {
    static const char *const bodies[] = {
        "**Done when.** It works.\n- One.\n", "**Done when** it works:\n- One.\n", "It is **Done when**\n- One.\n",
        "**Done when\n- One.\n", "Done when\n- One.\n", "**Done when:**:\n- One.\n", "**done when**\n- One.\n",
        "> **Done when**\n- One.\n", "- **Done when**\n- One.\n"};
    size_t len = 0;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        card_of("t", "", bodies[index]);
        CHECK_EQ_U64(test, render(0u, &len), BRIEF_NO_DONE);
    }
}

static void t_long_lists_and_rules_are_refused(ctest_t *test) {
    size_t len = 0;
    card_of("t", "", "## Done when\n");
    for (uint32_t index = 0; index < ITEMS; index++) {
        memcpy(card.body + card.body_len, item_line, sizeof item_line - 1u);
        card.body_len = (card.body_len + sizeof item_line - 1u) & UINT32_MAX;
    }
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_BAD_ISSUE);
    memset(rules, 'r', sizeof rules);
    card_of("t", "", "## Done when\n- [ ] One.\n");
    CHECK_EQ_U64(test, render(LONG_RULES, &len), BRIEF_BAD_RULES);
    CHECK_EQ_U64(test, render(LONG_RULES - 1u, &len), BRIEF_OK);
    CHECK(test, holds(len, "rrrr\n\n## How to work\n"));
}

static void t_the_second_file_starts_on_its_own_line(ctest_t *test) {
    brief_input input = {.card = &card, .rules = "- first", .rules_len = 7u, .checks = "# Checks\n", .checks_len = 9u, .base = base, .issue = 7u};
    size_t len = 0;
    card_of("t", "", "## Done when\n- [ ] One.\n");
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    CHECK(test, holds(len, "> - first\n> # Checks\n\n## How to work\n"));
    memset(rules, 'r', sizeof rules);
    input.rules = rules;
    input.rules_len = LONG_RULES - 1u - input.checks_len;
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    input.rules_len++;
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_BAD_RULES);
}

static void t_a_long_body_is_cut_with_a_mark(ctest_t *test) {
    size_t len = 0;
    size_t tail = sizeof result_tail - 1u;
    card_of("t", "", list_head);
    memset(card.body + card.body_len, 'a', BIG_BODY - card.body_len);
    card.body_len = BIG_BODY;
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, len <= BRIEF_TEXT_MAX);
    CHECK(test, len > BRIEF_TEXT_MAX - SLACK);
    CHECK(test, holds(len, "aaaa\n> [cut: "));
    CHECK(test, holds(len, " more bytes of the issue text]\n\n## Done when\n"));
    CHECK(test, holds(len, "holds:\n\n- [ ] One.\n\n## The repository's rules"));
    CHECK(test, len >= tail && memcmp(text + len - tail, result_tail, tail) == 0);
}

static void fill_body(size_t len) {
    card_of("", "", list_head);
    card.title_len = BRIEF_TITLE_MAX;
    card.labels_len = BRIEF_LABELS_MAX;
    memset(card.title, 't', sizeof card.title);
    memset(card.labels, 'l', sizeof card.labels);
    for (size_t spot = card.body_len; spot < len; spot++) card.body[spot] = spot % ISSUE_LINE == 0u ? '\n' : 'a';
    card.body_len = len & UINT32_MAX;
}

static void t_a_large_issue_with_the_longest_rules_is_whole(ctest_t *test) {
    size_t len = 0;
    memset(rules, 'r', sizeof rules);
    fill_body(LARGE_ISSUE);
    CHECK_EQ_U64(test, render(LONG_RULES - 1u, &len), BRIEF_OK);
    CHECK(test, !holds(len, "> [cut: "));
    CHECK(test, holds(len, "- For each test you add: break the one line"));
    CHECK(test, holds(len, "- A cause counts as found only when"));
}

static void t_one_byte_over_the_limit_is_cut(ctest_t *test) {
    size_t len = 0;
    size_t room;
    fill_body(LARGE_ISSUE);
    card.body[LARGE_ISSUE - 1] = 'a';
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    room = BRIEF_TEXT_MAX - len;
    memset(card.body + LARGE_ISSUE, 'a', room + 1u);
    card.body_len = (LARGE_ISSUE + room) & UINT32_MAX;
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK_EQ_U64(test, len, BRIEF_TEXT_MAX);
    CHECK(test, !holds(len, "> [cut: "));
    card.body_len++;
    CHECK_EQ_U64(test, render(0u, &len), BRIEF_OK);
    CHECK(test, len <= BRIEF_TEXT_MAX && holds(len, "> [cut: "));
}

CTEST_SUITE("brief_text",
            {"the_step_limit_is_told", t_the_step_limit_is_told},
            {"the_wall_limit_is_told_in_minutes", t_the_wall_limit_is_told_in_minutes},
            {"the_result_is_written_early_and_no_stress_runs", t_the_result_is_written_early_and_no_stress_runs},
            {"lines_are_trimmed_and_controls_blanked", t_lines_are_trimmed_and_controls_blanked},
            {"the_brief_names_no_project_and_no_check_of_its_own", t_the_brief_names_no_project_and_no_check_of_its_own},
            {"hidden_characters_reach_no_brief", t_hidden_characters_reach_no_brief},
            {"a_missing_list_is_no_done", t_a_missing_list_is_no_done},
            {"a_plain_done_line_starts_a_list", t_a_plain_done_line_starts_a_list},
            {"a_bold_done_line_starts_a_list", t_a_bold_done_line_starts_a_list},
            {"a_line_that_only_holds_the_words_is_no_list", t_a_line_that_only_holds_the_words_is_no_list},
            {"long_lists_and_rules_are_refused", t_long_lists_and_rules_are_refused},
            {"the_second_file_starts_on_its_own_line", t_the_second_file_starts_on_its_own_line},
            {"a_long_body_is_cut_with_a_mark", t_a_long_body_is_cut_with_a_mark},
            {"a_large_issue_with_the_longest_rules_is_whole", t_a_large_issue_with_the_longest_rules_is_whole},
            {"one_byte_over_the_limit_is_cut", t_one_byte_over_the_limit_is_cut})
