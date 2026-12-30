#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { SIX = 6, COMMON = 0, OTHER_COMMON = 7, FIRST = 1, SECOND = 3, SEEDS = 20, WORLD = 386 };
enum { BROKEN_S = 50, USELESS_S = 4000, REPAIR_S = 7000, LATE_S = 20000, DAYS_S = 200000, LONG_S = 1000000 };

static landsim_state g_again;

static void check_score(ctest_t *test, uint32_t landed, uint32_t sent_back) {
    CHECK_EQ_U64(test, kit_score.landed, landed);
    CHECK_EQ_U64(test, kit_score.sent_back, sent_back);
    CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 0);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
    CHECK_EQ_U64(test, kit_score.left_over, 0);
}

static void t_good_changes_land_together(ctest_t *test) {
    kit_small(SIX);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX, 0);
    CHECK_EQ_U64(test, kit_score.runs, 0);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_LANDED), 1);
}

static void t_a_change_that_makes_a_check_red_is_sent_back(ctest_t *test) {
    const landline_fact *left;
    kit_small(SIX);
    kit_plant(SECOND, LANDWORLD_BREAKS, COMMON, 0);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX - 1, 1);
    CHECK_EQ_U64(test, kit_score.fates[SECOND], LANDSCORE_SENT_BACK);
    left = &kit_log[landsim_kit_next(LANDLINE_LEFT, 0)].fact;
    CHECK_EQ_U64(test, left->why, LANDLINE_SENT_BACK);
    CHECK_EQ_U64(test, left->check, COMMON);
    CHECK_EQ_U64(test, left->other_seat, 0);
}

static void plan_pair(uint32_t first_leaves_s) {
    kit_small(SIX);
    kit_plan.changes[FIRST].edits |= 1u << COMMON;
    kit_plan.changes[FIRST].leaves_s = first_leaves_s;
    kit_plant(SECOND, LANDWORLD_BREAKS_WITH, COMMON, FIRST);
}

static void t_two_red_only_together(ctest_t *test) {
    uint32_t held;
    plan_pair(0);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX - 1, 1);
    held = landsim_kit_next(LANDLINE_HELD, 0);
    CHECK_EQ_U64(test, kit_log[held].fact.seat, kit_seat_of(SECOND));
    CHECK_EQ_U64(test, kit_log[held].fact.other_seat, kit_seat_of(FIRST));
    CHECK_EQ_U64(test, kit_score.fates[FIRST], LANDSCORE_LANDED);
    CHECK_EQ_U64(test, kit_score.fates[SECOND], LANDSCORE_SENT_BACK);
    CHECK_EQ_U64(test, kit_log[landsim_kit_next(LANDLINE_LEFT, 0)].fact.other_seat, kit_seat_of(FIRST));
}

static void t_the_later_of_a_pair_lands_when_the_first_is_taken_back(ctest_t *test) {
    uint32_t held_s;
    plan_pair(0);
    CHECK(test, landsim_kit_run());
    held_s = kit_log[landsim_kit_next(LANDLINE_HELD, 0)].time_s;
    CHECK(test, kit_landed_s(FIRST) > held_s + 1u);
    plan_pair(held_s + 1u);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX - 1, 0);
    CHECK_EQ_U64(test, kit_score.taken_back, 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_HELD), 1);
    CHECK_EQ_U64(test, kit_score.fates[SECOND], LANDSCORE_LANDED);
}

static void t_a_change_that_is_taken_back_leaves_the_line(ctest_t *test) {
    const landline_fact *left;
    kit_small(SIX);
    kit_plan.changes[FIRST].leaves_s = KIT_ARRIVES_S + 1;
    CHECK(test, landsim_kit_run());
    check_score(test, SIX - 1, 0);
    CHECK_EQ_U64(test, kit_score.taken_back, 1);
    left = &kit_log[landsim_kit_next(LANDLINE_LEFT, 0)].fact;
    CHECK_EQ_U64(test, left->seat, kit_seat_of(FIRST));
    CHECK_EQ_U64(test, left->why, LANDLINE_WITHDRAWN);
}

static void break_main(uint32_t breaks, bool mended_outside) {
    const uint32_t checks[] = {COMMON, OTHER_COMMON};
    kit_small(SIX);
    for (uint32_t index = 0; index < breaks; index++) {
        kit_plan.changes[SIX + index] = (landworld_change){.arrives_s = BROKEN_S, .outside = true};
        kit_plan.changes[SIX + breaks + index] = (landworld_change){.edits = 1ull << checks[index], .arrives_s = REPAIR_S + index,
                                                                    .repair = !mended_outside, .outside = mended_outside};
        kit_plant(SIX + index, LANDWORLD_BREAKS_UNTIL, checks[index], SIX + breaks + index);
    }
    for (uint32_t change = 0; change < SIX; change++) kit_plan.changes[change].edits |= 1ull << COMMON | 1ull << OTHER_COMMON;
    kit_plan.added = 2u * breaks;
}

static void check_repairs_first(ctest_t *test, uint32_t repairs) {
    uint32_t landing = landsim_kit_next(LANDLINE_LANDED, 0);
    CHECK_EQ_U64(test, kit_log[landing].time_s, kit_landed_s(SIX + repairs));
    CHECK_EQ_U64(test, kit_log[landing].time_s, kit_landed_s(SIX + 2u * repairs - 1u));
    for (uint32_t change = 0; change < SIX; change++) CHECK(test, kit_landed_s(change) > kit_log[landing].time_s);
}

static void check_only_looks(ctest_t *test, uint32_t repair_looks) {
    const uint32_t red = landsim_kit_next(LANDLINE_MAIN_RED, 0);
    const uint32_t landed = landsim_kit_next(LANDLINE_LANDED, 0);
    uint32_t looks[2] = {0};
    uint32_t looked_s[2] = {kit_log[red].time_s, 0};
    for (uint32_t index = red; index < landed; index++) {
        const bool on_repairs = kit_log[index].run_is_on_repairs;
        if (kit_log[index].kind != LANDSIM_RUN_ASKED) continue;
        if (looked_s[on_repairs] != 0) CHECK_EQ_U64(test, kit_log[index].time_s, looked_s[on_repairs] + LANDSIM_LOOK_S);
        looked_s[on_repairs] = kit_log[index].time_s;
        looks[on_repairs]++;
    }
    CHECK_EQ_U64(test, looks[false], (kit_log[landed].time_s - kit_log[red].time_s) / LANDSIM_LOOK_S);
    CHECK_EQ_U64(test, looks[true], repair_looks);
}

static void t_a_flaky_check_broken_on_main_lands_with_its_repair(ctest_t *test) {
    const uint32_t rates[][2] = {{3, 19}, {7, 11}, {19, 20}};
    for (uint32_t world = 0; world < 3 * SEEDS; world++) {
        break_main(1, false);
        kit_plan.config.seed = world / 3 + 1u;
        kit_plan.config.machines = 1u + world / 3 % 3;
        kit_plan.checks[COMMON].unsteady = true;
        kit_plan.config.faults.unsteady_reds = rates[world % 3][0];
        kit_plan.config.faults.unsteady_runs = rates[world % 3][1];
        kit_setup.ends_s = LONG_S;
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, kit_score.fates[SIX + 1], LANDSCORE_LANDED);
        CHECK_EQ_U64(test, kit_score.left_over, 0);
        CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
        CHECK_EQ_U64(test, kit_log[landsim_kit_next(LANDLINE_LANDED, 0)].time_s, kit_landed_s(SIX + 1));
    }
}

static void t_a_broken_main_sends_nobody_back_and_lands_only_its_repairs(ctest_t *test) {
    break_main(1, false);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX + 1, 0);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_MAIN_RED), 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_MAIN_GREEN), 0);
    check_repairs_first(test, 1);
    check_only_looks(test, 0);
}

static void t_two_faults_of_main_wait_for_both_repairs(ctest_t *test) {
    break_main(2, false);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX + 2, 0);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_MAIN_RED), 2);
    check_repairs_first(test, 2);
}

static void t_a_repair_that_mends_nothing_lands_with_the_real_one(ctest_t *test) {
    uint32_t ended;
    break_main(1, false);
    kit_plan.changes[SIX + 2] = (landworld_change){.edits = 1ull << COMMON, .arrives_s = USELESS_S, .repair = true};
    kit_plan.added++;
    CHECK(test, landsim_kit_run());
    check_score(test, SIX + 2, 0);
    CHECK_EQ_U64(test, kit_landed_s(SIX + 2), kit_landed_s(SIX + 1));
    check_repairs_first(test, 1);
    ended = landsim_kit_next(LANDLINE_BUILD_ENDED, landsim_kit_next(LANDLINE_MAIN_RED, 0));
    CHECK(test, kit_log[ended].time_s > USELESS_S);
    check_only_looks(test, 1u + (REPAIR_S - 1u - kit_log[ended].time_s) / LANDSIM_LOOK_S);
}

static void t_one_machine_looks_at_the_repairs_every_ten_minutes(ctest_t *test) {
    uint32_t looked_s = 0;
    uint32_t looks = 0;
    break_main(1, false);
    kit_plan.config.machines = 1;
    kit_plan.changes[SIX + 1].arrives_s = LATE_S;
    kit_plan.changes[SIX + 2] = (landworld_change){.edits = 1ull << COMMON, .arrives_s = USELESS_S, .repair = true};
    kit_plan.added++;
    CHECK(test, landsim_kit_run());
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        if (kit_log[index].kind != LANDSIM_RUN_ASKED || !kit_log[index].run_is_on_repairs) continue;
        if (looks++ > 0) CHECK_EQ_U64(test, kit_log[index].time_s, looked_s + LANDSIM_LOOK_S);
        looked_s = kit_log[index].time_s;
    }
    CHECK(test, looks > 0 && looked_s + LANDSIM_LOOK_S >= LATE_S);
    CHECK_EQ_U64(test, kit_score.left_over, 0);
}

static landworld_config two_faults_and_flaky_checks(uint64_t seed) {
    landworld_config config = {.seed = seed, .packages = 3, .uses_most = 2, .checks = 104, .check_least_s = 5, .check_most_s = 120,
                               .changes = 80, .changes_an_hour = 30, .machines = 3, .build_fixed_s = 30};
    config.faults = (landworld_faults){.breaks_permille = 218, .breaks_with_permille = 162, .unsteadies_permille = 10,
                                       .unsteady_checks_permille = 116, .unsteady_reds = 9, .unsteady_runs = 11,
                                       .taken_back_permille = 100, .taken_back_within_s = 3600, .main_breaks = 2,
                                       .main_breaks_at_s = 7200, .main_mended_after_s = 3600, .repair_of_nothing = true};
    return config;
}

static bool is_one_sent_back(uint32_t change) {
    return kit_score.fates[change] == LANDSCORE_WRONGLY_SENT_BACK || kit_score.fates[change + 1u] == LANDSCORE_WRONGLY_SENT_BACK;
}

static bool is_repair(uint32_t seat) {
    for (uint32_t index = 0; index < g_again.line.count; index++) {
        if (g_again.line.changes[index].seat == seat) return g_again.line.changes[index].repair != 0;
    }
    return false;
}

static void check_no_repair_is_held_on_a_red_main(ctest_t *test) {
    g_again = (landsim_state){.newest = 0};
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        const landline_fact *fact = &kit_log[index].fact;
        CHECK(test, landsim_fold(&g_again, &kit_log[index]));
        if (fact->kind == LANDLINE_HELD && is_repair(fact->seat)) CHECK_EQ_U64(test, g_again.line.mark_count, 0);
    }
}

static void check_both_repairs_land(ctest_t *test, uint32_t first) {
    CHECK_EQ_U64(test, kit_score.fates[first], LANDSCORE_LANDED);
    CHECK_EQ_U64(test, kit_score.fates[first + 1u], LANDSCORE_LANDED);
}

static void t_two_needed_repairs_do_not_wait_for_each_other(ctest_t *test) {
    uint32_t worlds = 0;
    for (uint64_t seed = WORLD; seed < WORLD + SEEDS; seed++) {
        const landworld_config config = two_faults_and_flaky_checks(seed);
        kit_small(1);
        kit_setup.machine_slots = 64;
        CHECK(test, landworld_invent(&kit_plan, &config) && landsim_kit_run());
        check_no_repair_is_held_on_a_red_main(test);
        if (is_one_sent_back(config.changes + 2)) continue;
        worlds++;
        check_both_repairs_land(test, config.changes + 2);
    }
    CHECK(test, worlds > SEEDS / 5);
}

static void two_repairs_with_a_flaky_check(uint32_t seed, uint32_t arrives_s) {
    break_main(2, false);
    kit_plan.config.seed = seed;
    for (uint32_t repair = SIX + 2; repair < SIX + 4; repair++) {
        kit_plan.changes[repair].arrives_s = arrives_s;
        kit_plan.changes[repair].edits |= 1u << FIRST;
    }
    kit_plan.checks[FIRST].unsteady = true;
    kit_plan.config.faults.unsteady_reds = 7;
    kit_plan.config.faults.unsteady_runs = 11;
    kit_setup.ends_s = DAYS_S;
}

static void t_a_repair_held_before_main_is_red_comes_back(ctest_t *test) {
    uint32_t held = 0;
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        two_repairs_with_a_flaky_check(seed, KIT_ARRIVES_S - 1);
        CHECK(test, landsim_kit_run());
        if (kit_log[landsim_kit_next(LANDLINE_HELD, 0)].fact.seat != kit_seat_of(SIX + 3)) continue;
        CHECK(test, landsim_kit_next(LANDLINE_HELD, 0) < landsim_kit_next(LANDLINE_MAIN_RED, 0));
        held++;
        check_both_repairs_land(test, SIX + 2);
        CHECK_EQ_U64(test, kit_score.left_over, 0);
    }
    CHECK(test, held > 0);
}

static void t_a_third_repair_does_not_stop_the_two_needed_ones(ctest_t *test) {
    uint32_t worlds = 0;
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        two_repairs_with_a_flaky_check(seed, REPAIR_S);
        kit_plan.changes[SIX + 4] = (landworld_change){.edits = 1u << SECOND, .arrives_s = REPAIR_S + 1, .repair = true};
        kit_plan.added++;
        CHECK(test, landsim_kit_run());
        if (is_one_sent_back(SIX + 2)) continue;
        worlds++;
        check_both_repairs_land(test, SIX + 2);
        CHECK_EQ_U64(test, kit_score.left_over, 0);
    }
    CHECK(test, worlds > SEEDS / 2);
}

static void t_a_main_mended_from_outside_lets_the_line_go_on(ctest_t *test) {
    break_main(1, true);
    CHECK(test, landsim_kit_run());
    check_score(test, SIX, 0);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_MAIN_RED), 1);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_MAIN_MOVED), 3);
    for (uint32_t change = 0; change < SIX; change++) CHECK(test, kit_landed_s(change) > REPAIR_S);
}

CTEST_SUITE("landsim_faults",
            {"good_changes_land_together", t_good_changes_land_together},
            {"a_change_that_makes_a_check_red_is_sent_back", t_a_change_that_makes_a_check_red_is_sent_back},
            {"two_red_only_together", t_two_red_only_together},
            {"the_later_of_a_pair_lands_when_the_first_is_taken_back", t_the_later_of_a_pair_lands_when_the_first_is_taken_back},
            {"a_change_that_is_taken_back_leaves_the_line", t_a_change_that_is_taken_back_leaves_the_line},
            {"a_broken_main_sends_nobody_back_and_lands_only_its_repairs", t_a_broken_main_sends_nobody_back_and_lands_only_its_repairs},
            {"a_flaky_check_broken_on_main_lands_with_its_repair", t_a_flaky_check_broken_on_main_lands_with_its_repair},
            {"two_faults_of_main_wait_for_both_repairs", t_two_faults_of_main_wait_for_both_repairs},
            {"a_repair_that_mends_nothing_lands_with_the_real_one", t_a_repair_that_mends_nothing_lands_with_the_real_one},
            {"one_machine_looks_at_the_repairs_every_ten_minutes", t_one_machine_looks_at_the_repairs_every_ten_minutes},
            {"two_needed_repairs_do_not_wait_for_each_other", t_two_needed_repairs_do_not_wait_for_each_other},
            {"a_repair_held_before_main_is_red_comes_back", t_a_repair_held_before_main_is_red_comes_back},
            {"a_third_repair_does_not_stop_the_two_needed_ones", t_a_third_repair_does_not_stop_the_two_needed_ones},
            {"a_main_mended_from_outside_lets_the_line_go_on", t_a_main_mended_from_outside_lets_the_line_go_on})
