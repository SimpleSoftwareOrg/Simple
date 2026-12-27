#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landmove/tests/landmove_kit.h"

static landmove_kit kit;

typedef struct edit {
    uint32_t commit;
    const char *old;
    const char *fresh;
    const char *why;
} edit;

static void change_text(char *text, const char *old, const char *fresh) {
    static char rest[LANDMOVE_KIT_ROOM];
    char *found = strstr(text, old);
    if (found == NULL) return;
    (void)snprintf(rest, sizeof rest, "%s", found + strlen(old));
    size_t used = (size_t)(found - text);
    (void)snprintf(found, LANDMOVE_KIT_ROOM - used, "%s%s", fresh, rest);
}

static const char *of_commit(uint32_t commit, const char *why) {
    static char text[LANDMOVE_WHY_ROOM];
    (void)snprintf(text, sizeof text, "commit-lines: commit %s: %s", kit.commits[commit].commit.hex, why);
    return text;
}

static void commits_that_begin_later_are_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    change_text(kit.commits[LANDMOVE_KIT_TWO].message, "Landing: 12 2/2", "Landing: 12 1/1");
    CHECK(test, landmove_kit_refuses(&kit, "elsewhere: the commits of the landing do not begin at the old commit"));
}

static void lines_that_differ_are_refused(ctest_t *test) {
    static const edit rows[] = {
        {LANDMOVE_KIT_TWO, "sha256:", "sha256:0", "bad landing question"},
        {LANDMOVE_KIT_TWO, "Landing: 12 2/2", "Landing: 11 2/2", "the number of its landing was there before"},
        {LANDMOVE_KIT_TWO, "Landing: 12 2/2", "Landing: 12 17/17", "its landing has more than 16 commits"},
        {LANDMOVE_KIT_TWO, "Landing: 12 2/2", "Landing: 12 1/2", "it has another place in the landing"},
        {LANDMOVE_KIT_ONE, "Landing: 12 1/2", "Landing: 13 1/2", "it belongs to another landing"},
        {LANDMOVE_KIT_ONE, "Landing: 12 1/2", "Landing: 12 1/3", "it has another place in the landing"},
        {LANDMOVE_KIT_ONE, "Landing-change: 57.2\n", "Landing-change: 57.2\nLanding-change: 59.1\n", "it stands for more than one change"},
    };
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        landmove_kit_good(&kit);
        change_text(kit.commits[rows[row].commit].message, rows[row].old, rows[row].fresh);
        CHECK(test, landmove_kit_refuses(&kit, of_commit(rows[row].commit, rows[row].why)));
    }
}

static void another_question_in_the_commit(ctest_t *test) {
    landmove_kit_good(&kit);
    char *digit = strstr(kit.commits[LANDMOVE_KIT_ONE].message, "sha256:") + strlen("sha256:");
    *digit = *digit == '0' ? '1' : '0';
    CHECK(test, landmove_kit_refuses(&kit, of_commit(LANDMOVE_KIT_ONE, "it names another question")));
}

static void breaks_and_taking_back_are_left_out(ctest_t *test) {
    landmove_kit_good(&kit);
    (void)strcat(kit.commits[LANDMOVE_KIT_TWO].message, "Landing-breaks: lib/one\n");
    CHECK(test, landmove_kit_refuses(&kit, of_commit(LANDMOVE_KIT_TWO, "it says that folders may break, and that is not moved here")));
    landmove_kit_good(&kit);
    (void)strcat(kit.commits[LANDMOVE_KIT_TWO].message, "Landing-takes-back: 9\n");
    CHECK(test, landmove_kit_refuses(&kit, "not-that-undoing: a landing that takes one back is not moved here"));
}

static void a_commit_with_two_parents_is_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.commits[LANDMOVE_KIT_ONE].parent_count = 2;
    CHECK(test, landmove_kit_refuses(&kit, of_commit(LANDMOVE_KIT_ONE, "it has not exactly one parent")));
}

static void content_that_nobody_agreed_to_is_refused(ctest_t *test) {
    static const char first[] = "not-what-was-read: change 57.2: its commit does not hold what was agreed to";
    landmove_kit_good(&kit);
    kit.conflict = true;
    CHECK(test, landmove_kit_refuses(&kit, first));
    landmove_kit_good(&kit);
    kit.commits[LANDMOVE_KIT_ONE].tree = kit.commits[LANDMOVE_KIT_ASIDE].tree;
    CHECK(test, landmove_kit_refuses(&kit, first));
}

static void a_message_that_nobody_agreed_to_is_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    change_text(kit.commits[LANDMOVE_KIT_ONE].message, "First title", "Other title");
    CHECK(test, landmove_kit_refuses(&kit, "not-what-was-read: change 57.2: its message is not the agreed one"));
    landmove_kit_good(&kit);
    (void)strcat(kit.commits[LANDMOVE_KIT_OFFER_TWO].message, "\nLanding-breaks: lib/one\n");
    CHECK(test, landmove_kit_refuses(&kit, "not-what-was-read: change 58.1: its message is not the agreed one"));
}

CTEST_SUITE("landmove_commits", {"lines_that_differ_are_refused", lines_that_differ_are_refused},
            {"commits_that_begin_later_are_refused", commits_that_begin_later_are_refused},
            {"another_question_in_the_commit", another_question_in_the_commit}, {"breaks_and_taking_back_are_left_out", breaks_and_taking_back_are_left_out},
            {"a_commit_with_two_parents_is_refused", a_commit_with_two_parents_is_refused},
            {"content_that_nobody_agreed_to_is_refused", content_that_nobody_agreed_to_is_refused},
            {"a_message_that_nobody_agreed_to_is_refused", a_message_that_nobody_agreed_to_is_refused})
