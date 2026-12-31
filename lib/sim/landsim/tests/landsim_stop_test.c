#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { SIX = 6, TWELVE = 12, COMMON = 0, GUILTY = 1, LAST = SIX - 1, STEP_S = 100, SOON_S = 20, LASTS_S = 50 };
enum { BUILT_S = KIT_FIXED_S + KIT_CHECKS * KIT_RUN_S };

static bool stop_at(landline_kind kind, landsim_moment moment, uint32_t lasts_s) {
    const bool ran = landsim_kit_run();
    kit_setup.stop = (landsim_stop){.record = landsim_kit_next(kind, 0) + 1u, .moment = moment, .lasts_s = lasts_s};
    return ran && kit_setup.stop.record <= kit_sim.records;
}

static void move_main_at(uint32_t time_s) {
    kit_plan.changes[kit_plan.config.changes] = (landworld_change){.edits = 1u << COMMON, .arrives_s = time_s, .outside = true};
    kit_plan.added = 1;
}

static void check_all_landed(ctest_t *test, uint32_t changes) {
    CHECK_EQ_U64(test, kit_sim.stops, 1);
    CHECK_EQ_U64(test, kit_score.landed, changes);
    CHECK_EQ_U64(test, kit_score.sent_back + kit_score.wrong_landings + kit_score.left_over, 0);
}

static void check_one_landing(ctest_t *test) {
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_LANDING), 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_LANDED), 1);
    CHECK_EQ_U64(test, kit_world.moves[1].digest, kit_log[landsim_kit_next(LANDLINE_LANDED, 0)].fact.digest);
}

static void t_a_stop_between_the_move_of_main_and_the_fact(ctest_t *test) {
    kit_small(SIX);
    CHECK(test, stop_at(LANDLINE_LANDING, LANDSIM_AFTER_THE_ACTION, 0) && landsim_kit_run());
    check_all_landed(test, SIX);
    check_one_landing(test);
    CHECK_EQ_U64(test, kit_world.move_count, 2);
}

static void t_a_landing_that_did_not_move_main_is_done_again(ctest_t *test) {
    kit_small(SIX);
    CHECK(test, stop_at(LANDLINE_LANDING, LANDSIM_BEFORE_THE_ACTION, LASTS_S) && landsim_kit_run());
    check_all_landed(test, SIX);
    check_one_landing(test);
    CHECK_EQ_U64(test, kit_world.moves[1].at_s, KIT_ARRIVES_S + BUILT_S + LASTS_S);
}

static void t_main_moved_by_another_right_after_our_landing(ctest_t *test) {
    uint32_t landed;
    kit_small(SIX);
    CHECK(test, stop_at(LANDLINE_LANDING, LANDSIM_AFTER_THE_ACTION, LASTS_S));
    move_main_at(KIT_ARRIVES_S + BUILT_S + SOON_S);
    CHECK(test, landsim_kit_run());
    check_all_landed(test, SIX);
    check_one_landing(test);
    landed = landsim_kit_next(LANDLINE_LANDED, 0);
    CHECK_EQ_U64(test, kit_log[landed + 1u].fact.kind, LANDLINE_MAIN_MOVED);
    CHECK_EQ_U64(test, kit_log[landed + 1u].time_s, kit_log[landed].time_s);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_LEFT), 0);
}

static void plan_three_builds(void) {
    kit_small(TWELVE);
    for (uint32_t change = 0; change < TWELVE; change++) kit_plan.changes[change].arrives_s += change / 4u * STEP_S;
}

static void check_builds_are_void(ctest_t *test, uint32_t time_s, uint32_t builds) {
    const uint32_t moved = landsim_kit_next(LANDLINE_MAIN_MOVED, 1);
    uint32_t voided = 0;
    CHECK_EQ_U64(test, kit_log[moved].time_s, time_s);
    for (uint32_t index = landsim_kit_next(LANDLINE_BUILD_ENDED, moved); index < kit_sim.records; index = landsim_kit_next(LANDLINE_BUILD_ENDED, index + 1u)) {
        if (kit_log[index].fact.build > builds) continue;
        CHECK_EQ_U64(test, kit_log[index].fact.how, LANDLINE_VOID);
        CHECK_EQ_U64(test, kit_log[index].time_s, time_s);
        voided++;
    }
    CHECK_EQ_U64(test, voided, builds);
}

static void t_main_moved_from_outside_makes_all_builds_void(ctest_t *test) {
    const uint32_t moved_s = KIT_ARRIVES_S + 2 * STEP_S + SOON_S;
    plan_three_builds();
    move_main_at(moved_s);
    CHECK(test, landsim_kit_run());
    check_builds_are_void(test, moved_s, 3);
    CHECK_EQ_U64(test, kit_score.landed, TWELVE);
    CHECK(test, kit_landed_s(0) >= moved_s + KIT_FIXED_S);
}

static void t_main_moved_from_outside_during_an_open_landing(ctest_t *test) {
    const uint32_t opened_s = KIT_ARRIVES_S + BUILT_S;
    uint32_t landing;
    plan_three_builds();
    CHECK(test, stop_at(LANDLINE_LANDING, LANDSIM_BEFORE_THE_ACTION, LASTS_S));
    move_main_at(opened_s + SOON_S);
    CHECK(test, landsim_kit_run());
    check_all_landed(test, TWELVE);
    landing = landsim_kit_next(LANDLINE_LANDING, 0);
    CHECK_EQ_U64(test, kit_log[landing].time_s, opened_s);
    CHECK_EQ_U64(test, kit_log[landing + 1u].fact.kind, LANDLINE_MAIN_MOVED);
    CHECK(test, landsim_kit_next(LANDLINE_LANDING, landing + 1u) < landsim_kit_next(LANDLINE_LANDED, 0));
    for (uint32_t index = landing; index < kit_sim.records; index++) {
        const landline_fact *fact = &kit_log[index].fact;
        if (fact->kind == LANDLINE_BUILD_ENDED && fact->build <= 3) CHECK_EQ_U64(test, fact->how, LANDLINE_VOID);
    }
    CHECK(test, kit_landed_s(0) >= opened_s + LASTS_S + KIT_FIXED_S);
}

static void t_a_change_that_arrived_during_the_stop_joins(ctest_t *test) {
    uint32_t joined;
    kit_small(SIX);
    kit_plan.changes[LAST].arrives_s = KIT_ARRIVES_S + SOON_S;
    CHECK(test, stop_at(LANDLINE_BUILD_STARTED, LANDSIM_AFTER_THE_ACTION, LASTS_S) && landsim_kit_run());
    check_all_landed(test, SIX);
    joined = landsim_kit_next(LANDLINE_JOINED, kit_setup.stop.record);
    CHECK_EQ_U64(test, kit_log[joined].fact.change, LAST);
    CHECK_EQ_U64(test, kit_log[joined].time_s, KIT_ARRIVES_S + LASTS_S);
}

static void t_a_change_taken_back_during_the_stop_leaves(ctest_t *test) {
    const landsim_record *left;
    kit_small(SIX);
    kit_plan.changes[LAST].leaves_s = KIT_ARRIVES_S + SOON_S;
    CHECK(test, stop_at(LANDLINE_BUILD_STARTED, LANDSIM_AFTER_THE_ACTION, LASTS_S) && landsim_kit_run());
    check_all_landed(test, SIX - 1);
    CHECK_EQ_U64(test, kit_score.taken_back, 1);
    left = &kit_log[landsim_kit_next(LANDLINE_LEFT, 0)];
    CHECK_EQ_U64(test, left->fact.seat, kit_seat_of(LAST));
    CHECK_EQ_U64(test, left->fact.why, LANDLINE_WITHDRAWN);
    CHECK_EQ_U64(test, left->time_s, KIT_ARRIVES_S + LASTS_S);
}

static void t_a_change_taken_back_while_its_landing_is_open_lands(ctest_t *test) {
    kit_small(SIX);
    kit_plan.changes[LAST].leaves_s = KIT_ARRIVES_S + BUILT_S + SOON_S;
    CHECK(test, stop_at(LANDLINE_LANDING, LANDSIM_BEFORE_THE_ACTION, LASTS_S) && landsim_kit_run());
    check_all_landed(test, SIX);
    check_one_landing(test);
    CHECK_EQ_U64(test, kit_score.taken_back, 0);
}

static void t_a_change_is_sent_back_once_when_the_stop_came_first(ctest_t *test) {
    kit_small(SIX);
    kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
    CHECK(test, stop_at(LANDLINE_LEFT, LANDSIM_BEFORE_THE_ACTION, LASTS_S) && landsim_kit_run());
    CHECK_EQ_U64(test, kit_sim.stops, 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_LEFT), 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_JOINED), SIX);
    CHECK_EQ_U64(test, kit_score.fates[GUILTY], LANDSCORE_SENT_BACK);
    CHECK(test, kit_world.sent_back[GUILTY]);
}

static void t_a_verdict_is_judged_by_the_main_of_its_time(ctest_t *test) {
    static const landsim_moment moments[] = {LANDSIM_BEFORE_THE_ACTION, LANDSIM_AFTER_THE_ACTION};
    for (uint32_t index = 0; index < sizeof moments / sizeof moments[0]; index++) {
        const landsim_record *left;
        uint32_t left_s;
        kit_small(2);
        kit_plant(GUILTY, LANDWORLD_BREAKS, COMMON, 0);
        CHECK(test, stop_at(LANDLINE_LEFT, moments[index], LASTS_S));
        left = &kit_log[kit_setup.stop.record - 1u];
        left_s = left->time_s;
        move_main_at(left_s + SOON_S);
        kit_plan.changes[kit_plan.config.changes].effect = LANDWORLD_BREAKS;
        kit_plan.changes[kit_plan.config.changes].check = COMMON;
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, kit_sim.stops, 1);
        CHECK_EQ_U64(test, left->fact.kind, LANDLINE_LEFT);
        CHECK_EQ_U64(test, left->time_s, left_s);
        CHECK_EQ_U64(test, landsim_kit_next(LANDLINE_MAIN_MOVED, 1), kit_setup.stop.record);
        CHECK_EQ_U64(test, kit_score.sent_back, 1);
        CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 0);
        CHECK_EQ_U64(test, kit_score.fates[GUILTY], LANDSCORE_SENT_BACK);
        CHECK(test, kit_world.sent_back[GUILTY]);
    }
}

static void t_a_build_goes_on_during_the_stop(ctest_t *test) {
    kit_small(1);
    CHECK(test, stop_at(LANDLINE_BUILD_STARTED, LANDSIM_AFTER_THE_ACTION, LASTS_S) && landsim_kit_run());
    check_all_landed(test, 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_BUILD_STARTED), 1);
    CHECK_EQ_U64(test, kit_landed_s(0), KIT_ARRIVES_S + BUILT_S);
}

static void t_a_build_that_was_only_written_down_is_void_after_an_hour(ctest_t *test) {
    kit_small(1);
    CHECK(test, stop_at(LANDLINE_BUILD_STARTED, LANDSIM_BEFORE_THE_ACTION, 0) && landsim_kit_run());
    check_all_landed(test, 1);
    CHECK_EQ_U64(test, kit_score.builds, 1);
    CHECK_EQ_U64(test, kit_log[landsim_kit_next(LANDLINE_BUILD_ENDED, 0)].fact.how, LANDLINE_VOID);
    CHECK_EQ_U64(test, kit_log[landsim_kit_next(LANDLINE_BUILD_ENDED, 0)].time_s, KIT_ARRIVES_S + LANDRULE_VOID_S);
}

CTEST_SUITE("landsim_stop",
            {"a_stop_between_the_move_of_main_and_the_fact", t_a_stop_between_the_move_of_main_and_the_fact},
            {"a_landing_that_did_not_move_main_is_done_again", t_a_landing_that_did_not_move_main_is_done_again},
            {"main_moved_by_another_right_after_our_landing", t_main_moved_by_another_right_after_our_landing},
            {"main_moved_from_outside_makes_all_builds_void", t_main_moved_from_outside_makes_all_builds_void},
            {"main_moved_from_outside_during_an_open_landing", t_main_moved_from_outside_during_an_open_landing},
            {"a_change_that_arrived_during_the_stop_joins", t_a_change_that_arrived_during_the_stop_joins},
            {"a_change_taken_back_during_the_stop_leaves", t_a_change_taken_back_during_the_stop_leaves},
            {"a_change_taken_back_while_its_landing_is_open_lands", t_a_change_taken_back_while_its_landing_is_open_lands},
            {"a_change_is_sent_back_once_when_the_stop_came_first", t_a_change_is_sent_back_once_when_the_stop_came_first},
            {"a_verdict_is_judged_by_the_main_of_its_time", t_a_verdict_is_judged_by_the_main_of_its_time},
            {"a_build_goes_on_during_the_stop", t_a_build_goes_on_during_the_stop},
            {"a_build_that_was_only_written_down_is_void_after_an_hour", t_a_build_that_was_only_written_down_is_void_after_an_hour})
