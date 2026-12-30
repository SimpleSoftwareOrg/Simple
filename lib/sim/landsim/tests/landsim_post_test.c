#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { SIX = 6, COMMON = 0, FIRST = 0, SECOND = 1, HOUR_S = 3600, WORLDS = 40, CHANGES = 60, SEEDS = 20, BATCH = 4, SHORT_ONES = 40, THREE = 3 };

static uint8_t g_ends[KIT_RECORDS];

static landrule_landing any_green(const landline *line) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &line->builds[index];
        if (build->how == LANDLINE_DONE && build->reds == 0 && landline_waiting(line) > 0) return (landrule_landing){.depth = 1};
    }
    return (landrule_landing){.reason = LANDRULE_NO_BUILD};
}

static void check_each_job_ends_once(ctest_t *test) {
    for (uint32_t number = 0; number < KIT_RECORDS; number++) g_ends[number] = 0;
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        const landsim_record *record = &kit_log[index];
        const bool is_build = record->kind == LANDSIM_FACT && record->fact.kind == LANDLINE_BUILD_ENDED;
        const uint32_t number = is_build ? record->fact.build : record->run.number;
        if (!is_build && record->kind != LANDSIM_RUN_ANSWERED) continue;
        CHECK_EQ_U64(test, g_ends[number], 0);
        g_ends[number] = 1;
    }
}

static void t_a_green_answer_for_an_old_stack_lands_nothing(ctest_t *test) {
    uint32_t ended;
    kit_small(2);
    kit_plan.changes[FIRST].edits |= 1u << COMMON;
    kit_plan.changes[FIRST].leaves_s = 2 * KIT_ARRIVES_S;
    kit_plant(SECOND, LANDWORLD_BREAKS_UNTIL, COMMON, FIRST);
    CHECK(test, landsim_kit_run());
    kit_setup.stop = (landsim_stop){.moment = LANDSIM_AFTER_THE_ACTION, .lasts_s = LANDSIM_VOID_S};
    kit_setup.stop.record = landsim_kit_next(LANDLINE_BUILD_STARTED, 0) + 1u;
    CHECK(test, landsim_kit_run());
    ended = landsim_kit_next(LANDLINE_BUILD_ENDED, 0);
    CHECK_EQ_U64(test, kit_log[ended].fact.how, LANDLINE_DONE);
    CHECK_EQ_U64(test, kit_log[ended].fact.reds, 0);
    CHECK_EQ_U64(test, kit_log[ended + 1u].fact.kind, LANDLINE_LEFT);
    CHECK_EQ_U64(test, kit_log[ended + 1u].time_s, kit_log[ended].time_s);
    CHECK_EQ_U64(test, kit_score.landed + kit_score.wrong_landings, 0);
    CHECK_EQ_U64(test, kit_score.fates[SECOND], LANDSCORE_SENT_BACK);
    kit_setup.may_land = any_green;
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.wrong_landings, 1);
}

static void t_an_answer_for_a_stopped_build_changes_nothing(ctest_t *test) {
    uint32_t ended;
    kit_small(2);
    kit_plan.changes[FIRST].leaves_s = KIT_ARRIVES_S + 1;
    CHECK(test, landsim_kit_run());
    ended = landsim_kit_next(LANDLINE_BUILD_ENDED, 0);
    CHECK_EQ_U64(test, kit_log[ended].fact.how, LANDLINE_VOID);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_BUILD_STARTED), 2);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_BUILD_ENDED), 2);
    check_each_job_ends_once(test);
    CHECK_EQ_U64(test, kit_score.landed, 1);
}

static void t_an_answer_after_the_hour_is_too_late(ctest_t *test) {
    kit_small(1);
    kit_setup.post = (landsim_post){.late_one_in = 1, .late_s = HOUR_S};
    kit_plan.config.machines = 1;
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.landed, 0);
    CHECK(test, landsim_kit_count(LANDLINE_BUILD_ENDED) > 2);
    check_each_job_ends_once(test);
}

static bool came_three_times(uint32_t number, uint32_t first_s) {
    const landsim_job *job = kit_sim.jobs;
    while (job < kit_sim.jobs + LANDSIM_JOBS && job->run.number != number) job++;
    return job < kit_sim.jobs + LANDSIM_JOBS && job->times == 0 && job->comes_s == first_s + THREE * kit_setup.post.again_s;
}

static void check_each_answer_came_three_times(ctest_t *test) {
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        const landsim_record *record = &kit_log[index];
        const bool is_build = record->kind == LANDSIM_FACT && record->fact.kind == LANDLINE_BUILD_ENDED && record->fact.how == LANDLINE_DONE;
        if (is_build) CHECK(test, came_three_times(record->fact.build, record->time_s));
        if (record->kind == LANDSIM_RUN_ANSWERED) CHECK(test, came_three_times(record->run.number, record->time_s));
    }
}

static uint32_t count_reds_with_three_answers(ctest_t *test, uint32_t seed, uint32_t again_s) {
    uint32_t reds = 0;
    kit_small(SIX);
    kit_plan.config.seed = seed;
    kit_plan.changes[FIRST].edits |= 1u << COMMON;
    kit_plan.checks[COMMON].unsteady = true;
    kit_plan.config.faults.unsteady_reds = 1;
    kit_plan.config.faults.unsteady_runs = 3;
    kit_setup.post = (landsim_post){.repeats = THREE - 1, .again_s = again_s};
    CHECK(test, landsim_kit_run());
    check_each_job_ends_once(test);
    CHECK_EQ_U64(test, kit_score.sent_back, 0);
    CHECK_EQ_U64(test, kit_score.landed, SIX);
    for (uint32_t index = 0; index < kit_sim.records; index++) reds += kit_log[index].fact.reds + (kit_log[index].run.said == LANDBOOK_RED ? 1u : 0);
    return reds;
}

static void t_an_answer_three_times_counts_once(ctest_t *test) {
    uint32_t single = 0;
    uint32_t several = 0;
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        const uint32_t reds = count_reds_with_three_answers(test, seed, HOUR_S);
        check_each_answer_came_three_times(test);
        single += reds == 1 ? 1u : 0;
        several += reds > 1 ? 1u : 0;
        count_reds_with_three_answers(test, seed, 1);
    }
    CHECK(test, single > 0 && several > 0);
}

static void t_an_answer_that_was_not_written_down_comes_again(ctest_t *test) {
    const uint32_t ended_s = KIT_ARRIVES_S + KIT_FIXED_S + KIT_CHECKS * KIT_RUN_S;
    kit_small(1);
    CHECK(test, landsim_kit_run());
    kit_setup.stop = (landsim_stop){.record = landsim_kit_next(LANDLINE_BUILD_ENDED, 0) + 1u, .moment = LANDSIM_BEFORE_THE_RECORD};
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_sim.stops, 1);
    CHECK_EQ_U64(test, kit_landed_s(FIRST), ended_s);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_BUILD_STARTED), 1);
}

static void t_old_answers_do_not_push_out_one_that_is_awaited(ctest_t *test) {
    kit_small(BATCH + SHORT_ONES);
    for (uint32_t change = BATCH; change < BATCH + SHORT_ONES; change++) {
        kit_plan.changes[change].arrives_s += (change - BATCH + 1u) * 5u;
        kit_plan.changes[change].leaves_s = kit_plan.changes[change].arrives_s + 3u;
    }
    CHECK(test, landsim_kit_run());
    CHECK(test, landsim_kit_count(LANDLINE_BUILD_STARTED) > LANDSIM_JOBS);
    CHECK_EQ_U64(test, kit_score.landed, BATCH);
    CHECK_EQ_U64(test, kit_landed_s(FIRST), KIT_ARRIVES_S + KIT_FIXED_S + KIT_CHECKS * KIT_RUN_S);
}

static void t_late_and_repeated_answers_do_no_harm(ctest_t *test) {
    for (uint64_t seed = 1; seed <= WORLDS; seed++) {
        const landworld_config config = {.seed = seed, .packages = 16, .uses_most = 1, .checks = 64, .check_least_s = 5, .check_most_s = 60,
                                         .changes = CHANGES, .changes_an_hour = 12, .machines = 2u + (uint32_t)(seed % 4u), .build_fixed_s = 30,
                                         .faults = {.breaks_permille = 150, .breaks_with_permille = 60, .taken_back_permille = 60,
                                                    .taken_back_within_s = HOUR_S, .main_breaks = seed % 3u, .main_breaks_at_s = 2 * HOUR_S,
                                                    .main_mended_after_s = HOUR_S}};
        kit_small(1);
        kit_setup.ends_s = 90 * HOUR_S;
        kit_setup.post = (landsim_post){.late_one_in = 5, .late_s = LANDSIM_VOID_S + (uint32_t)seed * 100u, .repeats = 2, .again_s = (uint32_t)seed * 7u};
        CHECK(test, landworld_invent(&kit_plan, &config) && landsim_kit_run());
        check_each_job_ends_once(test);
        CHECK_EQ_U64(test, kit_score.wrong_landings + kit_score.wrongly_sent_back + kit_score.left_over, 0);
        CHECK(test, kit_score.landed > 0);
    }
}

CTEST_SUITE("landsim_post",
            {"a_green_answer_for_an_old_stack_lands_nothing", t_a_green_answer_for_an_old_stack_lands_nothing},
            {"an_answer_for_a_stopped_build_changes_nothing", t_an_answer_for_a_stopped_build_changes_nothing},
            {"an_answer_after_the_hour_is_too_late", t_an_answer_after_the_hour_is_too_late},
            {"an_answer_three_times_counts_once", t_an_answer_three_times_counts_once},
            {"an_answer_that_was_not_written_down_comes_again", t_an_answer_that_was_not_written_down_comes_again},
            {"old_answers_do_not_push_out_one_that_is_awaited", t_old_answers_do_not_push_out_one_that_is_awaited},
            {"late_and_repeated_answers_do_no_harm", t_late_and_repeated_answers_do_no_harm})
