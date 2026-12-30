#include "apps/factory/releaser/tests/trialkit.h"
#include "apps/factory/rescue/factory_rescue.h"
#include "apps/factory/rescue/rescue_trial.h"
#include "ctest/ctest.h"

static const trialkit_trial trial = {
    .program = {"factory-rescue", factory_rescue_script, &factory_rescue_script_len},
    .trial = {"tests/rescue_trial.sh", rescue_trial_script, &rescue_trial_script_len},
};

static void t_pinned_before_and_by_name(ctest_t *test) {
    static const trialkit_part part = {{"plain"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_what_cannot_start_changes_nothing(ctest_t *test) {
    static const trialkit_part part = {{"refused"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_never_ready_is_no_success(ctest_t *test) {
    static const trialkit_part part = {{"mute"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_an_old_file_run_is_no_start(ctest_t *test) {
    static const trialkit_part part = {{"killed"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_nothing_to_start_with_is_no_success(ctest_t *test) {
    static const trialkit_part part = {{"nothing_starts"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_hung_factory_starts_again(ctest_t *test) {
    static const trialkit_part part = {{"hung"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_service_that_lies(ctest_t *test) {
    static const trialkit_part part = {{"service_lies"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_held_version(ctest_t *test) {
    static const trialkit_part part = {{"held"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_starter_that_has_given_up(ctest_t *test) {
    static const trialkit_part part = {{"given_up"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_look_that_hangs_and_a_cut_file(ctest_t *test) {
    static const trialkit_part part = {{"cannot_start"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_bad_version_is_no_success(ctest_t *test) {
    static const trialkit_part part = {{"bad"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_damaged_table(ctest_t *test) {
    static const trialkit_part part = {{"table"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_nothing_is_ended_that_cannot_start_again(ctest_t *test) {
    static const trialkit_part part = {{"nothing_is_ended"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static void t_a_folder_through_a_link(ctest_t *test) {
    static const trialkit_part part = {{"link"}};
    CHECK_EQ_STR(test, trialkit_run(&trial, &part), "ok");
}

static const ctest_case_t cases[] = {
    {"pinned_before_and_by_name", t_pinned_before_and_by_name},
    {"what_cannot_start_changes_nothing", t_what_cannot_start_changes_nothing},
    {"never_ready_is_no_success", t_never_ready_is_no_success},
    {"an_old_file_run_is_no_start", t_an_old_file_run_is_no_start},
    {"nothing_to_start_with_is_no_success", t_nothing_to_start_with_is_no_success},
    {"a_hung_factory_starts_again", t_a_hung_factory_starts_again},
    {"a_service_that_lies", t_a_service_that_lies},
    {"a_held_version", t_a_held_version},
    {"a_starter_that_has_given_up", t_a_starter_that_has_given_up},
    {"a_look_that_hangs_and_a_cut_file", t_a_look_that_hangs_and_a_cut_file},
    {"a_bad_version_is_no_success", t_a_bad_version_is_no_success},
    {"a_damaged_table", t_a_damaged_table},
    {"nothing_is_ended_that_cannot_start_again", t_nothing_is_ended_that_cannot_start_again},
    {"a_folder_through_a_link", t_a_folder_through_a_link},
};

int main(int count, char **words) {
    if (trialkit_is_starter(words)) return trialkit_starter(count, words);
    return ctest_run(count, words, "factory_rescue", cases, sizeof cases / sizeof cases[0]);
}
