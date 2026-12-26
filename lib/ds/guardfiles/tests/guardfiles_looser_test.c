#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

#define RUN(test, cases) run((test), (cases), sizeof(cases) / sizeof(cases)[0])
#define WAY "lines_shut looser=4:removed,trial"
#define ALWAYS "one\ttidy\tlib\talways\n"
#define TRIAL "one\ttidy\tlib\ttrial\n"

static void run(ctest_t *test, const guardfiles_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_U64(test, guardfiles_kit_run(&cases[index]), cases[index].answer);
}

static void t_a_new_line_with_a_named_word_is_looser(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {WAY, ALWAYS, ALWAYS "two\ta\tb\tremoved\n", GUARDFILES_LOOSER},
        {WAY, ALWAYS, ALWAYS "two\ta\tb\ttrial\n", GUARDFILES_LOOSER},
        {WAY, ALWAYS, ALWAYS "two\ta\tb\ttrial\tmore\n", GUARDFILES_LOOSER},
        {WAY, ALWAYS, "two\ta\tb\ttrial\nzed\ta\tb\talways\n" ALWAYS, GUARDFILES_LOOSER},
        {WAY, "", TRIAL, GUARDFILES_LOOSER},
        {WAY, NULL, TRIAL, GUARDFILES_LOOSER},
        {WAY, TRIAL, TRIAL TRIAL, GUARDFILES_LOOSER},
        {"lines_shut looser=1:one", "", "one\n", GUARDFILES_LOOSER},
        {"lines_shut looser=2:a words=1", "", "why\ta\n", GUARDFILES_LOOSER},
        {"lines_shut words=2 looser=3:a", "", "one\twhy\ta\n", GUARDFILES_LOOSER},
        {"lines_shut looser=1:a,b,c,d,e,f,g,h", "", "h\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_new_line_with_another_word_is_stricter(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {WAY, ALWAYS, ALWAYS "two\ta\tb\talways\n", GUARDFILES_STRICTER},
        {WAY, ALWAYS, ALWAYS "trial\tremoved\ttrial\talways\tremoved\n", GUARDFILES_STRICTER},
        {WAY, "", "two\ta\tb\ttrials\n", GUARDFILES_STRICTER},
        {WAY, "", "two\ta\tb\ttria\n", GUARDFILES_STRICTER},
        {WAY, "", "two\ta\tb\tTrial\n", GUARDFILES_STRICTER},
        {WAY, "", "two\ta\tb\ttrial \n", GUARDFILES_STRICTER},
        {WAY, "", "two\ta\tb\tremoved,trial\n", GUARDFILES_STRICTER},
        {WAY, "", "two\ta\tb\t\n", GUARDFILES_STRICTER},
        {WAY, "", "# two\ta\tb\ttrial\n", GUARDFILES_EQUAL},
    };
    RUN(test, cases);
}

static void t_a_line_less_stays_looser(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {WAY, ALWAYS "two\ta\tb\talways\n", ALWAYS, GUARDFILES_LOOSER},
        {WAY, ALWAYS TRIAL, ALWAYS, GUARDFILES_LOOSER},
        {WAY, ALWAYS "short\n", ALWAYS, GUARDFILES_LOOSER},
        {WAY, ALWAYS TRIAL, TRIAL "\n# why\n" ALWAYS, GUARDFILES_EQUAL},
    };
    RUN(test, cases);
}

static void t_a_line_that_changes_its_word_is_looser(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {WAY, ALWAYS, TRIAL, GUARDFILES_LOOSER},
        {WAY, TRIAL, ALWAYS, GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_new_line_without_the_column_is_not_known(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {WAY, ALWAYS, ALWAYS "two\ta\ttrial\n", GUARDFILES_NOT_KNOWN},
        {WAY, ALWAYS, ALWAYS "two\n", GUARDFILES_NOT_KNOWN},
        {WAY, ALWAYS, "two a b trial\n", GUARDFILES_NOT_KNOWN},
        {WAY, "", "a short line\n" TRIAL, GUARDFILES_NOT_KNOWN},
        {WAY, "two\n", "two\n" ALWAYS, GUARDFILES_STRICTER},
        {"lines_shut looser=32:a", "", "one\ta\n", GUARDFILES_NOT_KNOWN},
    };
    RUN(test, cases);
}

static const char *const g_unreadable[] = {
    "a\tlines_shut looser=\n",
    "a\tlines_shut looser=4\n",
    "a\tlines_shut looser=4:\n",
    "a\tlines_shut looser=:trial\n",
    "a\tlines_shut looser=0:trial\n",
    "a\tlines_shut looser=33:trial\n",
    "a\tlines_shut looser=x:trial\n",
    "a\tlines_shut looser=3,4:trial\n",
    "a\tlines_shut looser=3:removed,4:trial\n",
    "a\tlines_shut looser=4:removed looser=3:trial\n",
    "a\tlines_shut looser=4:removed,trial,removed\n",
    "a\tlines_shut looser=4:,trial\n",
    "a\tlines_shut looser=4:removed,,trial\n",
    "a\tlines_shut looser=4:trial,\n",
    "a\tlines_shut looser=4:removed, trial\n",
    "a\tlines_shut looser=4:a,b,c,d,e,f,g,h,i\n",
    "a\tlines_shut looser=4:trial words=4\n",
    "a\tlines_shut words=4 looser=4:trial\n",
    "a\tlines_shut Looser=4:trial\n",
    "a\tlines_open looser=4:trial\n",
    "a\tnumbers_max looser=4:trial\n",
    "a\tnumbers_min looser=4:trial\n",
    "a\ttoml_lists looser=4:trial\n",
    "a\tjudge looser=4:trial\n",
    "a\tsealed looser=4:trial\n",
};

static void t_an_option_that_cannot_be_read_makes_everything_not_known(ctest_t *test) {
    for (size_t index = 0; index < sizeof g_unreadable / sizeof g_unreadable[0]; index++) {
        const guardfiles_change both[] = {guardfiles_kit_change("a", "", ""), guardfiles_kit_change("other", "", "")};
        CHECK_EQ_U64(test, guardfiles_kit_judge(g_unreadable[index], both, 2), GUARDFILES_NOT_KNOWN);
        CHECK_EQ_U64(test, guardfiles_kit_answers[0], GUARDFILES_NOT_KNOWN);
        CHECK_EQ_U64(test, guardfiles_kit_answers[1], GUARDFILES_NOT_KNOWN);
    }
}

static void t_a_changed_option_in_the_list_is_looser(ctest_t *test) {
    static const char with[] = "a\tlines_shut looser=4:removed,trial\n";
    static const char *const others[] = {"a\tlines_shut\n", "a\tlines_shut looser=4:removed\n", "a\tlines_shut looser=3:removed,trial\n"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        const guardfiles_change change = guardfiles_kit_change(GUARDFILES_KIT_LIST, with, others[index]);
        CHECK_EQ_U64(test, guardfiles_kit_judge(with, &change, 1), GUARDFILES_LOOSER);
    }
}

static void t_without_the_option_nothing_changes(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_shut", ALWAYS, ALWAYS TRIAL, GUARDFILES_STRICTER},
        {"lines_shut", ALWAYS, ALWAYS "two\ta\tb\tremoved\n", GUARDFILES_STRICTER},
        {"lines_shut", ALWAYS, ALWAYS "two\n", GUARDFILES_STRICTER},
        {"lines_shut words=4", ALWAYS, TRIAL, GUARDFILES_EQUAL},
        {"lines_shut", ALWAYS, TRIAL, GUARDFILES_LOOSER},
        {"lines_open", ALWAYS, ALWAYS "two\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

CTEST_SUITE("guardfiles_looser",
            {"a_new_line_with_a_named_word_is_looser", t_a_new_line_with_a_named_word_is_looser},
            {"a_new_line_with_another_word_is_stricter", t_a_new_line_with_another_word_is_stricter},
            {"a_line_less_stays_looser", t_a_line_less_stays_looser},
            {"a_line_that_changes_its_word_is_looser", t_a_line_that_changes_its_word_is_looser},
            {"a_new_line_without_the_column_is_not_known", t_a_new_line_without_the_column_is_not_known},
            {"an_option_that_cannot_be_read_makes_everything_not_known", t_an_option_that_cannot_be_read_makes_everything_not_known},
            {"a_changed_option_in_the_list_is_looser", t_a_changed_option_in_the_list_is_looser},
            {"without_the_option_nothing_changes", t_without_the_option_nothing_changes})
