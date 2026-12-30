#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { SIX = 6, COMMON = 0, GUILTY = 1, MANY = 100, ROOM = LANDLINE_CHANGES - LANDLINE_REPAIR_STACK, SILENT = 2 };

static uint32_t next_of(landsim_kind kind, uint32_t from) {
    while (from < kit_sim.records && kit_log[from].kind != kind) from++;
    return from;
}

static void t_a_run_without_an_answer_is_asked_again(ctest_t *test) {
    const landsim_record *asked;
    const landsim_record *answered;
    kit_small(SIX);
    kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
    kit_plan.config.faults.machines[SILENT] = LANDWORLD_SILENT;
    CHECK(test, landsim_kit_run());
    asked = &kit_log[next_of(LANDSIM_RUN_ASKED, 0)];
    CHECK_EQ_U64(test, asked->run.machine, SILENT);
    answered = asked;
    while (answered->kind != LANDSIM_RUN_ANSWERED || answered->run.number != asked->run.number) answered++;
    CHECK(test, answered->run_is_void);
    CHECK_EQ_U64(test, answered->time_s, asked->time_s + LANDSIM_VOID_S);
    asked = &kit_log[next_of(LANDSIM_RUN_ASKED, (uint32_t)(answered - kit_log))];
    CHECK_EQ_U64(test, asked->run.key.tree, answered->run.key.tree);
    CHECK_EQ_U64(test, asked->time_s, answered->time_s);
    CHECK(test, asked->run.machine != SILENT);
    CHECK_EQ_U64(test, kit_score.fates[GUILTY], LANDSCORE_SENT_BACK);
    CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 0);
}

static void t_a_build_without_an_end_is_void_after_an_hour(ctest_t *test) {
    const landsim_record *ended;
    kit_small(1);
    kit_plan.config.faults.machines[0] = LANDWORLD_SILENT;
    CHECK(test, landsim_kit_run());
    ended = &kit_log[landsim_kit_next(LANDLINE_BUILD_ENDED, 0)];
    CHECK_EQ_U64(test, ended->fact.how, LANDLINE_VOID);
    CHECK_EQ_U64(test, ended->time_s, KIT_ARRIVES_S + LANDRULE_VOID_S);
    CHECK_EQ_U64(test, ended[1].fact.kind, LANDLINE_BUILD_STARTED);
    CHECK_EQ_U64(test, ended[1].time_s, ended->time_s);
    CHECK_EQ_U64(test, kit_score.landed, 1);
}

static void t_a_build_that_is_no_longer_current_is_stopped(ctest_t *test) {
    uint32_t ended;
    kit_small(2);
    kit_plan.config.machines = 1;
    kit_plan.changes[0].leaves_s = KIT_ARRIVES_S + 1;
    CHECK(test, landsim_kit_run());
    ended = landsim_kit_next(LANDLINE_BUILD_ENDED, 0);
    CHECK_EQ_U64(test, kit_log[ended].fact.how, LANDLINE_VOID);
    CHECK_EQ_U64(test, kit_log[ended].time_s, KIT_ARRIVES_S + 1);
    CHECK_EQ_U64(test, kit_log[landsim_kit_next(LANDLINE_BUILD_STARTED, ended)].time_s, KIT_ARRIVES_S + 1);
    CHECK_EQ_U64(test, kit_landed_s(1), KIT_ARRIVES_S + 1 + KIT_FIXED_S + KIT_CHECKS * KIT_RUN_S);
}

static void t_a_repeat_goes_to_a_machine_that_has_not_run_it(ctest_t *test) {
    const landsim_record *record;
    uint32_t runs = 0;
    uint32_t machines = 0;
    kit_small(SIX);
    kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
    CHECK(test, landsim_kit_run());
    record = &kit_log[next_of(LANDSIM_RUN_ASKED, 0)];
    CHECK(test, record->run.machine != kit_log[landsim_kit_next(LANDLINE_BUILD_STARTED, 0)].fact.machine);
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        record = &kit_log[index];
        if (record->kind != LANDSIM_RUN_ASKED) continue;
        runs++;
        if (runs > SIX / 2) machines |= UINT32_C(1) << record->run.machine;
    }
    CHECK_EQ_U64(test, runs, SIX);
    CHECK_EQ_U64(test, machines, 7);
}

static void t_the_runs_of_a_dropped_question_still_count(ctest_t *test) {
    uint32_t third;
    uint32_t left_s;
    kit_small(SIX);
    kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
    CHECK(test, landsim_kit_run());
    third = next_of(LANDSIM_RUN_ASKED, next_of(LANDSIM_RUN_ASKED, next_of(LANDSIM_RUN_ASKED, 0) + 1u) + 1u);
    left_s = kit_log[third].time_s + 1u;
    kit_plan.changes[GUILTY + 1].leaves_s = left_s;
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_log[landsim_kit_next(LANDLINE_LEFT, 0)].time_s, left_s);
    CHECK(test, kit_log[landsim_kit_next(LANDLINE_BUILD_STARTED, landsim_kit_next(LANDLINE_LEFT, 0))].time_s >= left_s);
    CHECK_EQ_U64(test, kit_score.fates[GUILTY], LANDSCORE_SENT_BACK);
    CHECK_EQ_U64(test, kit_score.runs, SIX);
}

static void t_a_run_comes_before_a_build(ctest_t *test) {
    uint32_t ended;
    kit_small(SIX);
    kit_plan.config.machines = 1;
    kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
    CHECK(test, landsim_kit_run());
    ended = landsim_kit_next(LANDLINE_BUILD_ENDED, 0);
    CHECK_EQ_U64(test, kit_log[ended + 1u].kind, LANDSIM_RUN_ASKED);
    CHECK(test, next_of(LANDSIM_RUN_ASKED, ended + 2u) < landsim_kit_next(LANDLINE_BUILD_STARTED, ended));
    CHECK_EQ_U64(test, kit_score.landed, SIX - 1);
}

static void t_a_full_line_takes_the_rest_later_and_has_room_for_a_repair(ctest_t *test) {
    uint32_t most = 0;
    kit_small(MANY);
    kit_plan.changes[MANY] = (landworld_change){.edits = 1u << COMMON, .arrives_s = 1, .outside = true};
    kit_plan.changes[MANY + 1] = (landworld_change){.edits = 1u << COMMON, .arrives_s = 5000, .repair = true};
    kit_plan.added = 2;
    kit_plant(MANY, LANDWORLD_BREAKS_UNTIL, COMMON, MANY + 1);
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.landed, MANY + 1);
    CHECK_EQ_U64(test, kit_score.wrong_landings + kit_score.left_over, 0);
    for (uint32_t index = landsim_kit_next(LANDLINE_JOINED, 0); kit_log[index].fact.kind == LANDLINE_JOINED; index++) most++;
    CHECK_EQ_U64(test, most, ROOM);
}

static void t_a_full_log_ends_the_run(ctest_t *test) {
    uint32_t needed;
    kit_small(SIX);
    CHECK(test, landsim_kit_run());
    needed = kit_sim.records;
    kit_setup.capacity = needed - 1u;
    CHECK(test, !landsim_kit_run());
    CHECK_EQ_U64(test, kit_sim.records, needed - 1u);
}

static void t_a_build_without_slots_ends_the_run(ctest_t *test) {
    kit_small(1);
    kit_setup.machine_slots = 0;
    CHECK(test, !landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.landed, 0);
}

CTEST_SUITE("landsim_work",
            {"a_run_without_an_answer_is_asked_again", t_a_run_without_an_answer_is_asked_again},
            {"a_build_without_an_end_is_void_after_an_hour", t_a_build_without_an_end_is_void_after_an_hour},
            {"a_build_that_is_no_longer_current_is_stopped", t_a_build_that_is_no_longer_current_is_stopped},
            {"a_repeat_goes_to_a_machine_that_has_not_run_it", t_a_repeat_goes_to_a_machine_that_has_not_run_it},
            {"the_runs_of_a_dropped_question_still_count", t_the_runs_of_a_dropped_question_still_count},
            {"a_run_comes_before_a_build", t_a_run_comes_before_a_build},
            {"a_full_line_takes_the_rest_later_and_has_room_for_a_repair", t_a_full_line_takes_the_rest_later_and_has_room_for_a_repair},
            {"a_full_log_ends_the_run", t_a_full_log_ends_the_run},
            {"a_build_without_slots_ends_the_run", t_a_build_without_slots_ends_the_run})
