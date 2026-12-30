#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { SIX = 6, COMMON = 0, GUILTY = 1, FLAKY = 7, LATER_S = 1000 };

static landblame_answer last_one(const landblame_question *question) {
    const uint32_t last = question->count - 1u;
    return (landblame_answer){.kind = last == 0 ? LANDBLAME_UNSTEADY : LANDBLAME_CHANGE, .step = last};
}

static landblame_answer one_red_is_proof(const landblame_question *question) {
    landblame_question surer = *question;
    for (uint32_t step = 0; step < surer.count; step++) {
        if (surer.steps[step].reds > 0) surer.steps[step] = (landblame_seen){.reds = LANDBLAME_MOST_REDS, .red_machines = 2};
    }
    if (surer.alone.reds > 0) surer.alone = (landblame_seen){.reds = LANDBLAME_MOST_REDS, .red_machines = 2};
    return landblame_next(&surer);
}

static landrule_landing any_green(const landline *line) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &line->builds[index];
        if (build->how == LANDLINE_DONE && build->reds == 0 && landline_waiting(line) > 0) return (landrule_landing){.depth = 1};
    }
    return (landrule_landing){.reason = LANDRULE_NO_BUILD};
}

static landblame_answer g_bad;

static landblame_answer bad_answer(const landblame_question *question) {
    const landblame_answer answer = landblame_next(question);
    return answer.kind == LANDBLAME_CHANGE ? g_bad : answer;
}

static void t_an_answer_that_names_no_step_ends_the_run(ctest_t *test) {
    const landblame_answer answers[] = {{.kind = LANDBLAME_CHANGE},
                                        {.kind = LANDBLAME_NO_QUESTION},
                                        {.kind = LANDBLAME_CHANGE, .step = LANDBLAME_STEPS},
                                        {.kind = LANDBLAME_RUN_ALONE},
                                        {.kind = LANDBLAME_TOGETHER, .step = 1}};
    for (uint32_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        kit_small(SIX);
        kit_plant(0, LANDWORLD_BREAKS, COMMON, 0);
        kit_setup.blame = bad_answer;
        g_bad = answers[index];
        CHECK(test, !landsim_kit_run());
        CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_HELD) + landsim_kit_count(LANDLINE_LEFT), 0);
    }
}

static void t_blaming_the_last_change_is_wrong_blame(ctest_t *test) {
    kit_small(SIX);
    kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
    kit_plan.changes[GUILTY + 1].edits |= 1u << COMMON;
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 0);
    kit_setup.blame = last_one;
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 1);
}

static void t_landing_on_a_green_that_is_no_longer_current_is_seen(ctest_t *test) {
    kit_small(SIX);
    kit_plan.changes[SIX - 1].arrives_s = LATER_S;
    kit_plant(SIX - 1, LANDWORLD_BREAKS, COMMON, 0);
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
    kit_setup.may_land = any_green;
    CHECK(test, landsim_kit_run());
    CHECK_EQ_U64(test, kit_score.wrong_landings, 1);
}

static void t_one_red_as_proof_is_wrong_blame(ctest_t *test) {
    uint32_t wrong[2] = {0};
    for (uint32_t seed = 1; seed <= 20; seed++) {
        kit_small(SIX);
        for (uint32_t change = 0; change < SIX; change++) kit_plan.changes[change].edits |= 1u << FLAKY;
        kit_plan.config.seed = seed;
        kit_plan.checks[FLAKY].unsteady = true;
        kit_plan.config.faults.unsteady_reds = 3;
        kit_plan.config.faults.unsteady_runs = 19;
        CHECK(test, landsim_kit_run());
        wrong[0] += kit_score.wrongly_sent_back;
        kit_setup.blame = one_red_is_proof;
        CHECK(test, landsim_kit_run());
        wrong[1] += kit_score.wrongly_sent_back;
    }
    CHECK_EQ_U64(test, wrong[0], 0);
    CHECK(test, wrong[1] > 0);
}

CTEST_SUITE("landsim_bad_rules",
            {"an_answer_that_names_no_step_ends_the_run", t_an_answer_that_names_no_step_ends_the_run},
            {"blaming_the_last_change_is_wrong_blame", t_blaming_the_last_change_is_wrong_blame},
            {"landing_on_a_green_that_is_no_longer_current_is_seen", t_landing_on_a_green_that_is_no_longer_current_is_seen},
            {"one_red_as_proof_is_wrong_blame", t_one_red_as_proof_is_wrong_blame})
