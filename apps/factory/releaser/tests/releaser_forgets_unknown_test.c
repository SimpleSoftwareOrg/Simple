#include "apps/factory/releaser/factory_releaser.h"
#include "apps/factory/releaser/releaser_trial.h"
#include "apps/factory/releaser/tests/trialkit.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-releaser", factory_releaser_script, &factory_releaser_script_len},
    .trial = {"tests/releaser_trial.sh", releaser_trial_script, &releaser_trial_script_len},
};

static void t_a_check_that_cannot_read(ctest_t *test) {
    static const trialkit_part part = {{"forgets_unknown"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_check_that_ignores_its_end(ctest_t *test) {
    static const trialkit_part part = {{"forgets_hangs"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_nobody_to_ask(ctest_t *test) {
    static const trialkit_part part = {{"forgets_nobody"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_check_that_is_named_but_gone(ctest_t *test) {
    static const trialkit_part part = {{"forgets_gone"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"a_check_that_cannot_read", t_a_check_that_cannot_read},
    {"a_check_that_ignores_its_end", t_a_check_that_ignores_its_end},
    {"nobody_to_ask", t_nobody_to_ask},
    {"a_check_that_is_named_but_gone", t_a_check_that_is_named_but_gone},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_releaser_forgets_unknown", cases, sizeof cases / sizeof cases[0]);
}
