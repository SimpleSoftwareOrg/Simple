#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

static void expect_all(ctest_t *test, const book_kit_change *changes, size_t count, bool want) {
    static book_kit_record record;
    for (size_t index = 0; index < count; index++) {
        const char *said = changes[index].head != NULL ? changes[index].head : changes[index].row;
        CHECK(test, book_kit_read(core_str_from_cstr(book_kit_good[changes[index].line]), &record));
        CHECK(test, book_kit_is_sound(&record) && catalog_book_kit_apply(&record, &changes[index]));
        CHECK_EQ_STR(test, book_kit_is_sound(&record) == want ? "" : said, "");
    }
}

static void t_the_share_fits_the_new_state(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_QUIET, "share=0", NULL}, {BOOK_KIT_QUIET, "share=1001", NULL}, {BOOK_KIT_BACK, "share=999", NULL}, {BOOK_KIT_BACK, "share=0", NULL},
        {BOOK_KIT_GONE_BY_LIST, "share=1", NULL}, {BOOK_KIT_GONE_BY_LIST, "share=1000", NULL}, {BOOK_KIT_LISTED, "to_state=1 share=999", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_QUIET, "share=1", NULL}, {BOOK_KIT_QUIET, "share=1000", NULL}, {BOOK_KIT_QUIET, "from=4 why=10", NULL},
        {BOOK_KIT_LISTED, "to_state=1", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_yes_and_a_proof_belong_to_the_list(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_GONE_BY_LIST, "proof=0", NULL}, {BOOK_KIT_GONE_BY_LIST, "yes=0 yes_form=0", NULL}, {BOOK_KIT_LISTED, "proof=d:P1", NULL},
        {BOOK_KIT_LISTED, "yes_form=0", NULL}, {BOOK_KIT_LISTED, "yes=0", NULL}, {BOOK_KIT_BACK, "yes=n:c1 yes_form=1", NULL},
        {BOOK_KIT_BY_HAND, "yes=n:c1 yes_form=1", NULL}, {BOOK_KIT_QUIET, "proof=d:P1", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_LISTED, "yes=0 yes_form=0", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_who_moved_it_says_what_stands_beside(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_QUIET, "rule=0", NULL}, {BOOK_KIT_LISTED, "rule=1", NULL}, {BOOK_KIT_BY_HAND, "rule=1", NULL}, {BOOK_KIT_QUIET, "person=3", NULL},
        {BOOK_KIT_LISTED, "run=77", NULL}, {BOOK_KIT_BACK, "run=77", NULL}, {BOOK_KIT_LISTED, "person=3", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_BY_HAND, "run=0 person=0", NULL}, {BOOK_KIT_BY_HAND, "run=0", NULL}, {BOOK_KIT_BY_HAND, "person=0", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_only_drawn_names_a_corner(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_QUIET, "corner=0", NULL}, {BOOK_KIT_BACK, "corner=2", NULL}, {BOOK_KIT_TRIAL_GOOD, "corner=1", NULL},
        {BOOK_KIT_GONE_BY_LIST, "corner=1", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_QUIET, "corner=1", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_the_figures_of_a_move_fit_each_other(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_QUIET, "reds=8", NULL}, {BOOK_KIT_QUIET, "catches=3", NULL}, {BOOK_KIT_QUIET, "false_alarms=4", NULL},
        {BOOK_KIT_QUIET, "unsteady=5", NULL}, {BOOK_KIT_QUIET, "wait_timed=0", NULL}, {BOOK_KIT_QUIET, "wait_ms=0", NULL},
        {BOOK_KIT_QUIET, "wait_timed=641", NULL}, {BOOK_KIT_QUIET, "cpu_timed=641", NULL}, {BOOK_KIT_QUIET, "cpu_ms=499", NULL},
        {BOOK_KIT_QUIET, "cpu_ms=0", NULL}, {BOOK_KIT_QUIET, "began=0", NULL}, {BOOK_KIT_QUIET, "most=0", NULL}, {BOOK_KIT_LISTED, "began=5", NULL},
        {BOOK_KIT_LISTED, "most=5", NULL}, {BOOK_KIT_BACK, "misses=0", NULL}, {BOOK_KIT_NEW_VERSION, "runs=1 began=5 most=1000000", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_QUIET, "cpu_ms=500", NULL}, {BOOK_KIT_QUIET, "cpu_ms=0 cpu_timed=0", NULL}, {BOOK_KIT_BACK, "misses=0 why=3", NULL},
        {BOOK_KIT_QUIET, "reds=641", NULL}, {BOOK_KIT_NEW_VERSION, "misses=4", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_what_is_noisy_says_what_was_most(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_UNSTEADY, "ended=51", NULL}, {BOOK_KIT_UNSTEADY, "ended=15", NULL}, {BOOK_KIT_UNSTEADY, "why=1", NULL},
        {BOOK_KIT_FALSE_ALARMS, "why=2", NULL}, {BOOK_KIT_FALSE_ALARMS, "unsteady=13", NULL}, {BOOK_KIT_UNSTEADY, "why=0", NULL},
        {BOOK_KIT_UNSTEADY, "why=4", NULL}, {BOOK_KIT_TRIAL_NEVER_RAN, "why=1", NULL}, {BOOK_KIT_TRIAL_NEVER_RAN, "why=2", NULL},
        {BOOK_KIT_TRIAL_NEVER_RAN, "ended=1", NULL}, {BOOK_KIT_FALSE_ALARMS, "false_alarms=4294967295 unsteady=2", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_UNSTEADY, "ended=50", NULL}, {BOOK_KIT_UNSTEADY, "ended=16", NULL}, {BOOK_KIT_UNSTEADY, "why=3", NULL},
        {BOOK_KIT_UNSTEADY, "version=0 corner=0", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_stage_needs_a_yes(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_STAGE, "yes=0", NULL}, {BOOK_KIT_STAGE, "yes=0 yes_form=0", NULL}, {BOOK_KIT_STAGE, "yes_form=0", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_STAGE, "stage=4", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_look_counts_no_more_than_the_places_it_saw(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_LOOK, "looked=3", NULL}, {BOOK_KIT_LOOK, "moved=3", NULL}, {BOOK_KIT_LOOK, "noisy=5", NULL}, {BOOK_KIT_LOOK, "next=3", NULL},
        {BOOK_KIT_LOOK, "held=1", NULL}, {BOOK_KIT_LOOK, "held=3", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_LOOK, "next=4", NULL}, {BOOK_KIT_LOOK, "noisy=4", NULL}, {BOOK_KIT_LOOK, "moved=0", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

CTEST_SUITE("book_read_moves",
            {"the_share_fits_the_new_state", t_the_share_fits_the_new_state},
            {"a_yes_and_a_proof_belong_to_the_list", t_a_yes_and_a_proof_belong_to_the_list},
            {"who_moved_it_says_what_stands_beside", t_who_moved_it_says_what_stands_beside},
            {"only_drawn_names_a_corner", t_only_drawn_names_a_corner},
            {"the_figures_of_a_move_fit_each_other", t_the_figures_of_a_move_fit_each_other},
            {"what_is_noisy_says_what_was_most", t_what_is_noisy_says_what_was_most},
            {"a_stage_needs_a_yes", t_a_stage_needs_a_yes},
            {"a_look_counts_no_more_than_the_places_it_saw", t_a_look_counts_no_more_than_the_places_it_saw})
