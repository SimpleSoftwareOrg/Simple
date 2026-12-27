#include "apps/factory/releaser/factory_releaser.h"
#include "apps/factory/releaser/releaser_trial.h"
#include "apps/factory/releaser/tests/trialkit.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-releaser", factory_releaser_script, &factory_releaser_script_len},
    .trial = {"tests/releaser_trial.sh", releaser_trial_script, &releaser_trial_script_len},
};

static void t_a_good_version_stays(ctest_t *test) {
    static const trialkit_part part = {{"good"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_ends(ctest_t *test) {
    static const trialkit_part part = {{"bad", "ends"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_never_answers(ctest_t *test) {
    static const trialkit_part part = {{"bad", "mute"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_ends_in_its_trial(ctest_t *test) {
    static const trialkit_part part = {{"late"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_falls_silent(ctest_t *test) {
    static const trialkit_part part = {{"bad", "silent"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_changes_old_events(ctest_t *test) {
    static const trialkit_part part = {{"changes", "eater"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_changes_old_events_and_ends(ctest_t *test) {
    static const trialkit_part part = {{"changes", "biter"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_lost_answer_to_take(ctest_t *test) {
    static const trialkit_part part = {{"lost_take"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_is_asked_seldom(ctest_t *test) {
    static const trialkit_part part = {{"asks"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_tells_no_runs(ctest_t *test) {
    static const trialkit_part part = {{"tells_no_runs"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_goes_silent_in_the_middle(ctest_t *test) {
    static const trialkit_part part = {{"falls_silent"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_misses_some_questions(ctest_t *test) {
    static const trialkit_part part = {{"misses_some"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_going_back_that_fails_once(ctest_t *test) {
    static const trialkit_part part = {{"failed_back"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_person_in_between(ctest_t *test) {
    static const trialkit_part part = {{"person"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_settle_asks_what_runs(ctest_t *test) {
    static const trialkit_part part = {{"settle"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_row_that_is_not_written(ctest_t *test) {
    static const trialkit_part part = {{"lost_row"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_one_that_was_broken_off(ctest_t *test) {
    static const trialkit_part part = {{"broken_off"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"a_good_version_stays", t_a_good_version_stays},
    {"one_that_ends", t_one_that_ends},
    {"one_that_never_answers", t_one_that_never_answers},
    {"one_that_ends_in_its_trial", t_one_that_ends_in_its_trial},
    {"one_that_falls_silent", t_one_that_falls_silent},
    {"one_that_changes_old_events", t_one_that_changes_old_events},
    {"one_that_changes_old_events_and_ends", t_one_that_changes_old_events_and_ends},
    {"a_lost_answer_to_take", t_a_lost_answer_to_take},
    {"one_that_is_asked_seldom", t_one_that_is_asked_seldom},
    {"one_that_tells_no_runs", t_one_that_tells_no_runs},
    {"one_that_goes_silent_in_the_middle", t_one_that_goes_silent_in_the_middle},
    {"one_that_misses_some_questions", t_one_that_misses_some_questions},
    {"a_going_back_that_fails_once", t_a_going_back_that_fails_once},
    {"a_person_in_between", t_a_person_in_between},
    {"a_row_that_is_not_written", t_a_row_that_is_not_written},
    {"one_that_was_broken_off", t_one_that_was_broken_off},
    {"settle_asks_what_runs", t_settle_asks_what_runs},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_releaser_outcome", cases, sizeof cases / sizeof cases[0]);
}
