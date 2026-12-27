#include "apps/factory/releaser/factory_releaser.h"
#include "apps/factory/releaser/releaser_trial.h"
#include "apps/factory/releaser/tests/trialkit.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-releaser", factory_releaser_script, &factory_releaser_script_len},
    .trial = {"tests/releaser_trial.sh", releaser_trial_script, &releaser_trial_script_len},
};

static void t_a_going_back_names_what_is_forgotten(ctest_t *test) {
    static const trialkit_part part = {{"forgets"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_nothing_forgotten_adds_no_word(ctest_t *test) {
    static const trialkit_part part = {{"forgets_nothing"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_release_killed_while_it_asks(ctest_t *test) {
    static const trialkit_part part = {{"forgets_again"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_another_answer_without_a_hold(ctest_t *test) {
    static const trialkit_part part = {{"forgets_otherwise"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"a_going_back_names_what_is_forgotten", t_a_going_back_names_what_is_forgotten},
    {"nothing_forgotten_adds_no_word", t_nothing_forgotten_adds_no_word},
    {"a_release_killed_while_it_asks", t_a_release_killed_while_it_asks},
    {"another_answer_without_a_hold", t_another_answer_without_a_hold},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_releaser_forgets", cases, sizeof cases / sizeof cases[0]);
}
