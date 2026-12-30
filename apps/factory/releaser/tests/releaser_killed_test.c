#include "apps/factory/releaser/factory_releaser.h"
#include "apps/factory/releaser/releaser_trial.h"
#include "apps/factory/releaser/tests/trialkit.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-releaser", factory_releaser_script, &factory_releaser_script_len},
    .trial = {"tests/releaser_trial.sh", releaser_trial_script, &releaser_trial_script_len},
};

static void t_good_killed_at_1(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "1"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_2(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "2"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_3(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "3"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_4(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "4"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_5(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "5"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_6(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "6"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_7(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "7"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_8(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "8"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_9(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "9"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_10(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "10"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_11(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "11"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_12(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "12"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_13(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "13"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_14(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "14"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_15(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "15"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_good_killed_at_16(ctest_t *test) {
    static const trialkit_part part = {{"killed", "good", "16"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_5(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "5"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_8(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "8"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_9(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "9"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_10(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "10"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_11(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "11"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_12(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "12"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_13(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "13"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_ends_killed_at_14(ctest_t *test) {
    static const trialkit_part part = {{"killed", "ends", "14"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"good_killed_at_1", t_good_killed_at_1},   {"good_killed_at_2", t_good_killed_at_2},
    {"good_killed_at_3", t_good_killed_at_3},   {"good_killed_at_4", t_good_killed_at_4},
    {"good_killed_at_5", t_good_killed_at_5},   {"good_killed_at_6", t_good_killed_at_6},
    {"good_killed_at_7", t_good_killed_at_7},   {"good_killed_at_8", t_good_killed_at_8},
    {"good_killed_at_9", t_good_killed_at_9},   {"good_killed_at_10", t_good_killed_at_10},
    {"good_killed_at_11", t_good_killed_at_11}, {"good_killed_at_12", t_good_killed_at_12},
    {"good_killed_at_13", t_good_killed_at_13}, {"good_killed_at_14", t_good_killed_at_14},
    {"good_killed_at_15", t_good_killed_at_15}, {"good_killed_at_16", t_good_killed_at_16},
    {"ends_killed_at_5", t_ends_killed_at_5},   {"ends_killed_at_8", t_ends_killed_at_8},
    {"ends_killed_at_9", t_ends_killed_at_9},   {"ends_killed_at_10", t_ends_killed_at_10},
    {"ends_killed_at_11", t_ends_killed_at_11}, {"ends_killed_at_12", t_ends_killed_at_12},
    {"ends_killed_at_13", t_ends_killed_at_13}, {"ends_killed_at_14", t_ends_killed_at_14},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_releaser_killed", cases, sizeof cases / sizeof cases[0]);
}
