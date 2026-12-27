#include "apps/factory/releaser/tests/trialkit.h"
#include "apps/factory/rescue/factory_rescue.h"
#include "apps/factory/rescue/rescue_trial.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-rescue", factory_rescue_script, &factory_rescue_script_len},
    .trial = {"tests/rescue_trial.sh", rescue_trial_script, &rescue_trial_script_len},
};

static void t_a_check_that_cannot_read(ctest_t *test) {
    static const trialkit_part part = {{"forgets_unknown"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_nobody_to_ask(ctest_t *test) {
    static const trialkit_part part = {{"forgets_nobody"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_check_that_ignores_its_end(ctest_t *test) {
    static const trialkit_part part = {{"forgets_hangs"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_child_that_lives_on(ctest_t *test) {
    static const trialkit_part part = {{"forgets_child"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_rescue_that_is_ended_while_it_asks(ctest_t *test) {
    static const trialkit_part part = {{"forgets_ended"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_question_alone_that_is_ended(ctest_t *test) {
    static const trialkit_part part = {{"forgets_ask_ended"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_start_ends_well_after_another_answer(ctest_t *test) {
    static const trialkit_part part = {{"forgets_start"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_start_ends_well_without_an_answer(ctest_t *test) {
    static const trialkit_part part = {{"forgets_start_late"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_start_ends_well_with_nobody_to_ask(ctest_t *test) {
    static const trialkit_part part = {{"forgets_start_alone"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"a_check_that_cannot_read", t_a_check_that_cannot_read},
    {"nobody_to_ask", t_nobody_to_ask},
    {"a_start_ends_well_after_another_answer", t_a_start_ends_well_after_another_answer},
    {"a_start_ends_well_without_an_answer", t_a_start_ends_well_without_an_answer},
    {"a_start_ends_well_with_nobody_to_ask", t_a_start_ends_well_with_nobody_to_ask},
    {"a_check_that_ignores_its_end", t_a_check_that_ignores_its_end},
    {"a_child_that_lives_on", t_a_child_that_lives_on},
    {"a_rescue_that_is_ended_while_it_asks", t_a_rescue_that_is_ended_while_it_asks},
    {"a_question_alone_that_is_ended", t_a_question_alone_that_is_ended},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_rescue_forgets_unknown", cases, sizeof cases / sizeof cases[0]);
}
