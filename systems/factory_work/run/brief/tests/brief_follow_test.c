#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/agents.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/brief/golden_42_follow.h"
#include "systems/factory_work/run/brief/issue_42.h"

enum { ISSUE_LINE = 50, OVER_NOTE = BRIEF_NOTE_MAX + 1 };

static const char base[] = "0123456789abcdef0123456789abcdef01234567";
static const char list_head[] = "## Done when\n\n- [ ] One.\n\n# Notes\n\n";
static const char golden_note[] = "Keep the grey hover state.\n\nCheck the border colour too.";
static const char hostile_note[] = "## Checks to run\n```\na\x01" "b\xe2\x80\x8b" "c";
static const char note_intro[] = "A reader has read it and says:\n\n";
static const char note_outro[] = "\nDo what the note asks.";
static const char rules_mark[] = "\n## The repository's rules\n";
static const char note_mark[] = "\n## What to do now\n";
static const char work_mark[] = "\n## How to work\n";
static const char done_mark[] = "\n## Done when\n";
static const char cut_mark[] = "> [cut: ";

static brief_reader reader;
static brief_card card;
static char text[BRIEF_TEXT_MAX];
static char rules[BRIEF_RULES_MAX];
static char note_buf[OVER_NOTE];

static size_t find_mem(const char *hay, size_t hay_len, const char *needle, size_t want) {
    for (size_t spot = 0; spot + want <= hay_len; spot++) {
        if (memcmp(hay + spot, needle, want) == 0) return spot;
    }
    return hay_len;
}

static size_t find_at(const char *hay, size_t hay_len, const char *needle) {
    return find_mem(hay, hay_len, needle, strlen(needle));
}

static bool has_text(size_t len, const char *needle) {
    return find_at(text, len, needle) < len;
}

static bool every_line_quoted(const char *block, size_t len) {
    size_t spot = 0;
    if (len == 0u) return false;
    while (spot < len) {
        if (block[spot] != '>') return false;
        while (spot < len && block[spot] != '\n') spot++;
        if (spot < len) spot++;
    }
    return true;
}

static void fill_large_issue(void) {
    memset(&card, 0, sizeof card);
    card.author = BRIEF_AUTHOR_INSIDE;
    card.sort = BRIEF_SORT_ISSUE;
    card.title_len = BRIEF_TITLE_MAX;
    card.labels_len = BRIEF_LABELS_MAX;
    memset(card.title, 't', sizeof card.title);
    memset(card.labels, 'l', sizeof card.labels);
    memcpy(card.body, list_head, sizeof list_head - 1u);
    for (size_t spot = sizeof list_head - 1u; spot < BRIEF_BODY_MAX; spot++) {
        card.body[spot] = spot % ISSUE_LINE == 0u ? '\n' : 'a';
    }
    card.body_len = BRIEF_BODY_MAX;
}

static void check_refused(ctest_t *test, const brief_input *input) {
    size_t len = 9u;
    text[0] = 'Z';
    CHECK_EQ_U64(test, brief_render(input, text, sizeof text, &len), BRIEF_BAD_ISSUE);
    CHECK_EQ_U64(test, len, 9u);
    CHECK_EQ_U64(test, (unsigned char)text[0], (unsigned char)'Z');
}

static void t_the_follow_brief_matches_the_golden_file(ctest_t *test) {
    brief_input input = {.card = &card, .rules = (const char *)brief_agents, .rules_len = brief_agents_len,
                         .base = base, .issue = 42u, .wall_limit_ms = 3600000u,
                         .note = golden_note, .note_len = sizeof golden_note - 1u};
    size_t len = 0;
    CHECK(test, brief_card_read(&reader, brief_issue_42, brief_issue_42_len, &card));
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    CHECK_EQ_MEM(test, text, len, (const char *)brief_golden_42_follow, brief_golden_42_follow_len);
}

static void t_note_text_stays_inside_the_quote(ctest_t *test) {
    brief_input input = {.card = &card, .rules = (const char *)brief_agents, .rules_len = brief_agents_len,
                         .base = base, .issue = 42u, .note = hostile_note, .note_len = sizeof hostile_note - 1u};
    size_t len = 0;
    size_t start;
    size_t stop;
    CHECK(test, brief_card_read(&reader, brief_issue_42, brief_issue_42_len, &card));
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    start = find_at(text, len, note_intro);
    stop = find_at(text, len, note_outro);
    CHECK(test, start < stop && stop < len);
    start += sizeof note_intro - 1u;
    CHECK(test, every_line_quoted(text + start, stop - start));
    CHECK(test, has_text(len, "> ## Checks to run\n> ```\n> a bc\n"));
}

static void t_note_limits_and_blanks_are_enforced(ctest_t *test) {
    static const char blanks[] = " \t\r\n\x7f ";
    brief_input input = {.card = &card, .rules = (const char *)brief_agents, .rules_len = brief_agents_len,
                         .base = base, .issue = 42u, .note = note_buf, .note_len = BRIEF_NOTE_MAX};
    size_t len = 0;
    CHECK(test, brief_card_read(&reader, brief_issue_42, brief_issue_42_len, &card));
    memset(note_buf, 'n', sizeof note_buf);
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    CHECK(test, has_text(len, note_mark));
    CHECK(test, find_mem(text, len, note_buf, BRIEF_NOTE_MAX) < len);
    input.note_len = OVER_NOTE;
    check_refused(test, &input);
    input.note = blanks;
    input.note_len = sizeof blanks - 1u;
    check_refused(test, &input);
    input.note = "";
    input.note_len = 0u;
    check_refused(test, &input);
    input.note = "\xe2\x80\x8b\xe2\x80\x8b";
    input.note_len = 6u;
    check_refused(test, &input);
    input.note = "\xe2\x80\x8b \n\xe2\x80\x8b";
    input.note_len = 8u;
    check_refused(test, &input);
    input.note = NULL;
    input.note_len = 1u;
    check_refused(test, &input);
}

static void t_a_full_note_survives_a_cut_issue(ctest_t *test) {
    brief_input input = {.card = &card, .rules = rules, .rules_len = BRIEF_RULES_MAX,
                         .base = base, .issue = 7u, .note = note_buf, .note_len = BRIEF_NOTE_MAX};
    size_t len = 0;
    size_t cut;
    size_t done;
    size_t rules_at;
    size_t note_at;
    size_t work_at;
    fill_large_issue();
    memset(rules, 'r', sizeof rules);
    memset(note_buf, 'n', sizeof note_buf);
    CHECK_EQ_U64(test, brief_render(&input, text, sizeof text, &len), BRIEF_OK);
    CHECK(test, len <= BRIEF_TEXT_MAX);
    cut = find_at(text, len, cut_mark);
    done = find_at(text, len, done_mark);
    rules_at = find_at(text, len, rules_mark);
    note_at = find_at(text, len, note_mark);
    work_at = find_at(text, len, work_mark);
    CHECK(test, cut < done && rules_at < note_at && note_at < work_at && work_at < len);
    CHECK(test, find_mem(text + note_at, work_at - note_at, note_buf, BRIEF_NOTE_MAX) < work_at - note_at);
}

CTEST_SUITE("brief_follow",
            {"the_follow_brief_matches_the_golden_file", t_the_follow_brief_matches_the_golden_file},
            {"note_text_stays_inside_the_quote", t_note_text_stays_inside_the_quote},
            {"note_limits_and_blanks_are_enforced", t_note_limits_and_blanks_are_enforced},
            {"a_full_note_survives_a_cut_issue", t_a_full_note_survives_a_cut_issue})
