#include "apps/factory/releaser/factory_releaser.h"
#include "apps/factory/releaser/releaser_trial.h"
#include "apps/factory/releaser/tests/trialkit.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-releaser", factory_releaser_script, &factory_releaser_script_len},
    .trial = {"tests/releaser_trial.sh", releaser_trial_script, &releaser_trial_script_len},
};

static void t_hold_and_words(ctest_t *test) {
    static const trialkit_part part = {{"hold"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_versions_that_cannot(ctest_t *test) {
    static const trialkit_part part = {{"refuses_versions"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_versions_with_a_part_missing(ctest_t *test) {
    static const trialkit_part part = {{"refuses_torn"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_runs_at_work(ctest_t *test) {
    static const trialkit_part part = {{"refuses_runs"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_run_that_waits_for_publish(ctest_t *test) {
    static const trialkit_part part = {{"refuses_publish"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_copy_cut_in_one_file(ctest_t *test) {
    static const trialkit_part part = {{"refuses_copy"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_folder_not_to_be_written(ctest_t *test) {
    static const trialkit_part part = {{"refuses_folder"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_closed_way(ctest_t *test) {
    static const trialkit_part part = {{"refuses_way"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_another_past_with_the_word_of_a_person(ctest_t *test) {
    static const trialkit_part part = {{"past_unproven"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_an_old_version_on_trial(ctest_t *test) {
    static const trialkit_part part = {{"old_on_trial"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"hold_and_words", t_hold_and_words},
    {"versions_that_cannot", t_versions_that_cannot},
    {"versions_with_a_part_missing", t_versions_with_a_part_missing},
    {"runs_at_work", t_runs_at_work},
    {"a_run_that_waits_for_publish", t_a_run_that_waits_for_publish},
    {"a_copy_cut_in_one_file", t_a_copy_cut_in_one_file},
    {"a_folder_not_to_be_written", t_a_folder_not_to_be_written},
    {"a_closed_way", t_a_closed_way},
    {"another_past_with_the_word_of_a_person", t_another_past_with_the_word_of_a_person},
    {"an_old_version_on_trial", t_an_old_version_on_trial},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_releaser_refusal", cases, sizeof cases / sizeof cases[0]);
}
