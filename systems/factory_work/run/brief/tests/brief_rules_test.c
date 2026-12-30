#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"

enum { RULES_ROOM = 256 };

static const char mark[] = "tree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\n\n";
static char text[RULES_ROOM];
static char twice[RULES_ROOM];
static brief_rules rules;

static void joined(char *into, const char *first, const char *second) {
    size_t head = strlen(first);
    size_t tail = strlen(second);
    memcpy(into, first, head);
    memcpy(into + head, mark, sizeof mark - 1u);
    memcpy(into + head + sizeof mark - 1u, second, tail + 1u);
}

static bool reads(const char *bytes) {
    return brief_rules_read(bytes, strlen(bytes), &rules);
}

static bool reads_both(const char *agents, const char *checks) {
    joined(text, agents, checks);
    return reads(text);
}

static bool told_apart(const char *agents, const char *checks) {
    if (!reads_both(agents, checks)) return false;
    if (rules.agents_len != strlen(agents) || rules.checks_len != strlen(checks)) return false;
    return memcmp(rules.agents, agents, rules.agents_len) == 0 && memcmp(rules.checks, checks, rules.checks_len) == 0;
}

static void t_the_two_files_are_told_apart(ctest_t *test) {
    CHECK(test, told_apart("one\n", "two\n"));
    CHECK(test, told_apart("no line end", "two\n"));
    CHECK(test, told_apart("", "two"));
}

static void t_an_empty_second_file_is_refused(ctest_t *test) {
    CHECK(test, !reads_both("one\n", ""));
    CHECK(test, !reads_both("one\n", " \n\n"));
    CHECK(test, !reads_both("", ""));
}

static void t_the_last_mark_counts(ctest_t *test) {
    joined(twice, "one\n", "of the first file\n");
    CHECK(test, told_apart(twice, "two\n"));
}

static void t_an_answer_without_the_mark_is_one_file(ctest_t *test) {
    CHECK(test, reads("one\n") && rules.agents_len == 4u && rules.checks == NULL && rules.checks_len == 0u);
    CHECK(test, reads("") && rules.agents_len == 0u && rules.checks == NULL);
}

CTEST_SUITE("brief_rules",
            {"the_two_files_are_told_apart", t_the_two_files_are_told_apart},
            {"an_empty_second_file_is_refused", t_an_empty_second_file_is_refused},
            {"the_last_mark_counts", t_the_last_mark_counts},
            {"an_answer_without_the_mark_is_one_file", t_an_answer_without_the_mark_is_one_file})
