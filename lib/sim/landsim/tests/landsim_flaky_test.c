#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { SIX = 6, FLAKY = 7, HOUR_S = 3600, WORLDS = 40, CHANGES = 100, SEEDS = 20 };

static uint32_t g_held;
static uint32_t g_held_reds;
static uint32_t g_usual_reds;

static uint32_t next_run(uint32_t from) {
    while (from < kit_sim.records && kit_log[from].kind != LANDSIM_RUN_ASKED) from++;
    return from;
}

static void make_flaky(uint32_t reds, uint32_t runs) {
    kit_plan.checks[FLAKY].unsteady = true;
    kit_plan.config.faults.unsteady_reds = reds;
    kit_plan.config.faults.unsteady_runs = runs;
}

static uint32_t check_looks(ctest_t *test) {
    const uint32_t green = landsim_kit_next(LANDLINE_MAIN_GREEN, 0);
    uint32_t looked_s = kit_log[landsim_kit_next(LANDLINE_MAIN_RED, 0)].time_s;
    uint32_t looks = 0;
    for (uint32_t index = next_run(landsim_kit_next(LANDLINE_MAIN_RED, 0)); index < green; index = next_run(index + 1u)) {
        CHECK_EQ_U64(test, kit_log[index].time_s, looked_s + LANDSIM_LOOK_S);
        looked_s = kit_log[index].time_s;
        looks++;
    }
    CHECK_EQ_U64(test, kit_log[green - 1u].run.said, LANDBOOK_GREEN);
    return looks;
}

static void t_a_flaky_check_does_not_stop_main_for_good(ctest_t *test) {
    uint32_t looks = 0;
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        kit_small(SIX);
        kit_plan.config.seed = seed;
        make_flaky(19, 20);
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, kit_score.landed, SIX);
        CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_MAIN_GREEN), landsim_kit_count(LANDLINE_MAIN_RED));
        if (landsim_kit_count(LANDLINE_MAIN_RED) > 0) looks += check_looks(test);
    }
    CHECK(test, looks > SEEDS);
}

static void t_a_change_that_makes_a_check_flaky_is_not_blamed(ctest_t *test) {
    uint32_t cleared = 0;
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        kit_small(SIX);
        kit_plan.config.seed = seed;
        kit_plant(2, LANDWORLD_UNSTEADIES, FLAKY, 0);
        kit_plan.config.faults.unsteady_reds = 3;
        kit_plan.config.faults.unsteady_runs = 19;
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, kit_score.landed, SIX);
        CHECK_EQ_U64(test, kit_score.landed_unsteady, 1);
        cleared += landsim_kit_count(LANDLINE_RED_CLEARED);
    }
    CHECK(test, cleared > 0);
}

static landblame_answer hold_first(const landblame_question *question) {
    const landsim_state *state = &kit_sim.state;
    if (g_held == 0 && question->count > 2) {
        g_held++;
        return (landblame_answer){.kind = LANDBLAME_TOGETHER, .step = 2};
    }
    if (landbook_unsteady(state->book, LANDSIM_ROWS, FLAKY)) return landblame_next(question);
    if (state->line.changes[0].blocker != 0) g_held_reds = question->needed_reds;
    else g_usual_reds = question->needed_reds;
    return landblame_next(question);
}

static bool has_eight_reds(void) {
    for (uint32_t row = 0; row < LANDSIM_ROWS; row++) {
        if (kit_sim.state.book[row].reds == LANDBOOK_REDS) return true;
    }
    return false;
}

static void t_a_held_change_with_a_flaky_check_is_asked_for_eight_reds(ctest_t *test) {
    uint32_t sent_back = 0;
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        kit_small(2);
        kit_plan.config.seed = seed;
        kit_plan.changes[0].edits = kit_plan.changes[1].edits = 1u << FLAKY;
        make_flaky(9, 10);
        kit_setup.blame = hold_first;
        g_held = 0;
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_HELD), g_held);
        if (kit_score.fates[1] != LANDSCORE_WRONGLY_SENT_BACK) continue;
        sent_back++;
        CHECK(test, has_eight_reds());
    }
    CHECK(test, sent_back > 0);
    CHECK_EQ_U64(test, g_usual_reds, LANDBLAME_FEWEST_REDS);
    CHECK_EQ_U64(test, g_held_reds, LANDBLAME_MOST_REDS);
}

static uint32_t wrong_blame(ctest_t *test, uint32_t reds, uint32_t runs) {
    uint32_t wrong = 0;
    for (uint64_t seed = 1; seed <= WORLDS; seed++) {
        landworld_config config = {.seed = seed, .packages = 16, .uses_most = 1, .checks = 64, .check_least_s = 5, .check_most_s = 60,
                                   .changes = CHANGES, .changes_an_hour = 12, .machines = 4, .build_fixed_s = 30};
        config.faults = (landworld_faults){.unsteady_checks_permille = 50, .unsteady_reds = reds, .unsteady_runs = runs};
        CHECK(test, landworld_invent(&kit_plan, &config) && landsim_kit_run());
        CHECK_EQ_U64(test, kit_score.wrong_landings + kit_score.left_over, 0);
        CHECK_EQ_U64(test, kit_score.wrongly_sent_back, kit_score.sent_back);
        CHECK_EQ_U64(test, kit_score.sent_back + kit_score.landed, CHANGES);
        wrong += kit_score.wrongly_sent_back;
    }
    return wrong;
}

static void t_flaky_checks_blame_as_few_as_the_readme_says(ctest_t *test) {
    kit_small(SIX);
    kit_setup.ends_s = 40 * HOUR_S;
    CHECK_EQ_U64(test, wrong_blame(test, 3, 19), 0);
    CHECK_EQ_U64(test, wrong_blame(test, 7, 11), 56);
}

CTEST_SUITE("landsim_flaky",
            {"a_flaky_check_does_not_stop_main_for_good", t_a_flaky_check_does_not_stop_main_for_good},
            {"a_change_that_makes_a_check_flaky_is_not_blamed", t_a_change_that_makes_a_check_flaky_is_not_blamed},
            {"a_held_change_with_a_flaky_check_is_asked_for_eight_reds", t_a_held_change_with_a_flaky_check_is_asked_for_eight_reds},
            {"flaky_checks_blame_as_few_as_the_readme_says", t_flaky_checks_blame_as_few_as_the_readme_says})
