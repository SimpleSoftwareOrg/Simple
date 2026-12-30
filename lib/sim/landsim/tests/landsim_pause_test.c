#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { MINUTE_S = 60, HOUR_S = 3600, SIX = 6, COMMON = 0, SECOND = 3, SOUND_FROM_S = 20000, BAD_FROM_S = 30000 };

static landsim_state g_again;
static landworld_health g_health;
static uint32_t g_sound_from_s;
static uint32_t g_bad_from_s;

static landrule_build with_a_changing_machine(const landline *line, uint32_t now_s) {
    const bool is_sound = now_s >= g_sound_from_s && now_s < g_bad_from_s;
    kit_plan.config.faults.machines[0] = is_sound ? LANDWORLD_SOUND : g_health;
    return landrule_next_build(line, now_s);
}

static uint32_t next_start(uint32_t from_s) {
    uint32_t index = landsim_kit_next(LANDLINE_BUILD_STARTED, 0);
    while (index < kit_sim.records && kit_log[index].time_s < from_s) index = landsim_kit_next(LANDLINE_BUILD_STARTED, index + 1u);
    return index;
}

static uint32_t check_pauses(ctest_t *test, uint32_t start, landline_how how, uint32_t until_s) {
    uint32_t pause_s = MINUTE_S;
    uint32_t pauses = 0;
    while (true) {
        const uint32_t end = landsim_kit_next(LANDLINE_BUILD_ENDED, start);
        const uint32_t again = landsim_kit_next(LANDLINE_BUILD_STARTED, end);
        if (again == kit_sim.records || kit_log[end].fact.how != how || kit_log[again].time_s >= until_s) return pauses;
        CHECK_EQ_U64(test, kit_log[again].time_s - kit_log[end].time_s, pause_s);
        pause_s = pause_s * 2u < HOUR_S ? pause_s * 2u : HOUR_S;
        pauses++;
        start = again;
    }
}

static void one_machine(landworld_health health) {
    kit_small(2);
    g_health = health;
    g_sound_from_s = SOUND_FROM_S;
    g_bad_from_s = BAD_FROM_S;
    kit_plan.config.machines = 1;
    kit_plan.changes[1].arrives_s = BAD_FROM_S;
    kit_setup.next_build = with_a_changing_machine;
    kit_setup.ends_s = 80000;
}

static void t_a_failing_machine_rests_from_the_second_failure_on(ctest_t *test) {
    uint32_t second;
    one_machine(LANDWORLD_FAILING);
    CHECK(test, landsim_kit_run());
    second = landsim_kit_next(LANDLINE_BUILD_STARTED, next_start(0) + 1u);
    CHECK_EQ_U64(test, kit_log[second].time_s, KIT_ARRIVES_S + 1);
    CHECK_EQ_U64(test, check_pauses(test, second, LANDLINE_MACHINE_FAILED, BAD_FROM_S), 11);
    CHECK_EQ_U64(test, kit_score.fates[0], LANDSCORE_LANDED);
    second = landsim_kit_next(LANDLINE_BUILD_STARTED, next_start(BAD_FROM_S) + 1u);
    CHECK_EQ_U64(test, kit_log[second].time_s, BAD_FROM_S + 1);
    CHECK(test, check_pauses(test, second, LANDLINE_MACHINE_FAILED, kit_setup.ends_s) > 6);
}

static void t_a_silent_machine_rests_after_the_first_void(ctest_t *test) {
    one_machine(LANDWORLD_SILENT);
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, check_pauses(test, next_start(0), LANDLINE_VOID, BAD_FROM_S), 6);
    CHECK_EQ_U64(test, kit_score.fates[0], LANDSCORE_LANDED);
    CHECK(test, check_pauses(test, next_start(BAD_FROM_S), LANDLINE_VOID, kit_setup.ends_s) > 5);
}

static void t_a_run_without_an_answer_ends_in_a_pause_too(ctest_t *test) {
    landsim_record record = {.kind = LANDSIM_RUN_ASKED, .run = {.key = {1, 1}, .number = 1}};
    g_again = (landsim_state){.newest = 0};
    CHECK(test, landsim_fold(&g_again, &record));
    record = (landsim_record){.kind = LANDSIM_RUN_ANSWERED, .time_s = LANDSIM_VOID_S, .run = record.run, .run_is_void = true};
    CHECK(test, landsim_fold(&g_again, &record));
    CHECK_EQ_U64(test, g_again.machines[0].rests_until_s, LANDSIM_VOID_S + MINUTE_S);
}

static landblame_answer the_first_one_is_sound_after_eight_reds(const landblame_question *question) {
    landblame_question longer = *question;
    longer.needed_reds = LANDBLAME_MOST_REDS;
    if (question->steps[question->count - 1u].reds == LANDBOOK_REDS) kit_plan.config.faults.machines[0] = LANDWORLD_SOUND;
    return landblame_next(&longer);
}

static bool has_a_row_of_one_machine(void) {
    for (uint32_t index = 0; index < LANDSIM_ROWS; index++) {
        const landbook_row *row = &kit_sim.state.book[index];
        uint32_t reds = 0;
        while (reds < row->reds && row->red_machines[reds] == row->red_machines[0]) reds++;
        if (reds == LANDBOOK_REDS) return true;
    }
    return false;
}

static void t_a_machine_that_comes_back_does_not_reopen_a_full_row(ctest_t *test) {
    uint32_t worlds = 0;
    for (uint16_t run_s = 1; run_s < 2 * MINUTE_S; run_s++) {
        kit_small(SIX);
        kit_plan.config.machines = 2;
        kit_plan.checks[COMMON].run_s = run_s;
        kit_plant(SECOND, LANDWORLD_BREAKS, COMMON, 0);
        kit_plan.config.faults.machines[0] = LANDWORLD_FAILING;
        kit_setup.blame = the_first_one_is_sound_after_eight_reds;
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, kit_score.landed, SIX - 1);
        CHECK_EQ_U64(test, kit_score.sent_back, 1);
        CHECK_EQ_U64(test, kit_score.wrongly_sent_back + kit_score.left_over, 0);
        if (has_a_row_of_one_machine() && kit_sim.state.machines[0].pause_s == 0) worlds++;
    }
    CHECK(test, worlds > 0);
}

CTEST_SUITE("landsim_pause",
            {"a_failing_machine_rests_from_the_second_failure_on", t_a_failing_machine_rests_from_the_second_failure_on},
            {"a_silent_machine_rests_after_the_first_void", t_a_silent_machine_rests_after_the_first_void},
            {"a_run_without_an_answer_ends_in_a_pause_too", t_a_run_without_an_answer_ends_in_a_pause_too},
            {"a_machine_that_comes_back_does_not_reopen_a_full_row", t_a_machine_that_comes_back_does_not_reopen_a_full_row})
