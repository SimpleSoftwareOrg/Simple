#include "apps/factory/releaser/tests/trialkit.h"
#include "apps/factory/rescue/factory_rescue.h"
#include "apps/factory/rescue/rescue_trial.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-rescue", factory_rescue_script, &factory_rescue_script_len},
    .trial = {"tests/rescue_trial.sh", rescue_trial_script, &rescue_trial_script_len},
};

static void t_a_way_back_names_what_it_forgets(ctest_t *test) {
    static const trialkit_part part = {{"forgets"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_nothing_forgotten_is_said_too(ctest_t *test) {
    static const trialkit_part part = {{"forgets_nothing"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_version_is_not_asked_about_itself(ctest_t *test) {
    static const trialkit_part part = {{"forgets_itself"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_the_word_ask_changes_nothing(ctest_t *test) {
    static const trialkit_part part = {{"forgets_ask"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_dead_starter_changes_nothing_about_it(ctest_t *test) {
    static const trialkit_part part = {{"forgets_dead"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_another_answer_without_a_hold(ctest_t *test) {
    static const trialkit_part part = {{"forgets_otherwise"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"a_way_back_names_what_it_forgets", t_a_way_back_names_what_it_forgets},
    {"nothing_forgotten_is_said_too", t_nothing_forgotten_is_said_too},
    {"a_version_is_not_asked_about_itself", t_a_version_is_not_asked_about_itself},
    {"the_word_ask_changes_nothing", t_the_word_ask_changes_nothing},
    {"a_dead_starter_changes_nothing_about_it", t_a_dead_starter_changes_nothing_about_it},
    {"another_answer_without_a_hold", t_another_answer_without_a_hold},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_rescue_forgets", cases, sizeof cases / sizeof cases[0]);
}
