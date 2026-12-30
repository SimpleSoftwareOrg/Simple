#include "lib/sim/landplain/tests/landplain_kit.h"

enum { MANY = 20, MACHINES = 4, WAIT_S = 3600 };

static landplain_rule rule_of(uint32_t batch_most, bool repeats_elsewhere) {
    return (landplain_rule){.batch_most = batch_most, .machine_slots = 1, .ends_s = KIT_ENDS_S, .repeats_elsewhere = repeats_elsewhere};
}

static void machines(uint32_t count, landworld_health first, landworld_health second) {
    kit_three_changes();
    kit_plan.config.machines = count;
    kit_plan.config.faults.machines[0] = first;
    kit_plan.config.faults.machines[1] = second;
    kit_plan.config.faults.sick_one_in = 1;
}

static void t_one_build_uses_the_slots_of_all_machines(ctest_t *test) {
    const landplain_rule rule = rule_of(LANDPLAIN_BATCH, false);
    machines(1, LANDWORLD_SOUND, LANDWORLD_SOUND);
    CHECK(test, kit_run(&rule));
    kit_check_waits(test, 60 + 60, 60 + 60);
    machines(2, LANDWORLD_SOUND, LANDWORLD_SOUND);
    CHECK(test, kit_run(&rule));
    kit_check_waits(test, 60 + 60 / 2, 60 + 60 / 2);
}

static void t_repeats_use_the_slots_of_all_machines(ctest_t *test) {
    const landplain_rule rule = rule_of(LANDPLAIN_BATCH, true);
    machines(2, LANDWORLD_SICK, LANDWORLD_SOUND);
    CHECK(test, kit_run(&rule));
    kit_check_waits(test, 90 + 90, 90 + 90);
    machines(1, LANDWORLD_SOUND, LANDWORLD_SOUND);
    kit_plan.changes[0].effect = LANDWORLD_BREAKS;
    kit_plan.changes[0].leaves_s = KIT_ARRIVES_S + 120 + 2 * 90;
    CHECK(test, kit_run(&rule));
    kit_check_waits(test, 120 + 2 * 90 + 90, 120 + 2 * 90 + 90);
}

static void t_a_sick_machine_blames_only_its_own_repeats(ctest_t *test) {
    const landplain_rule same = rule_of(LANDPLAIN_BATCH, false);
    const landplain_rule elsewhere = rule_of(LANDPLAIN_BATCH, true);
    machines(2, LANDWORLD_SICK, LANDWORLD_SOUND);
    CHECK(test, kit_run(&same));
    kit_check_fates(test, 0, 3, 3);
    CHECK(test, kit_run(&elsewhere));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 1, 60);
    kit_check_runs(test, 3, 60);
}

static void t_one_machine_repeats_on_itself(ctest_t *test) {
    const landplain_rule elsewhere = rule_of(1, true);
    machines(1, LANDWORLD_SICK, LANDWORLD_SOUND);
    CHECK(test, kit_run(&elsewhere));
    kit_check_fates(test, 0, 3, 3);
}

static void t_a_failed_build_starts_again_on_the_next_machine(ctest_t *test) {
    const landplain_rule rule = rule_of(1, false);
    machines(2, LANDWORLD_FAILING, LANDWORLD_SOUND);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 4, 90);
    kit_check_runs(test, 0, 0);
    kit_check_waits(test, 1 + 90 + 80, 1 + 90 + 80 + 70);
}

static void t_a_silent_build_starts_again_after_an_hour(ctest_t *test) {
    const landplain_rule rule = rule_of(1, false);
    machines(2, LANDWORLD_SILENT, LANDWORLD_SOUND);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 4, 90);
    kit_check_runs(test, 0, 0);
    kit_check_waits(test, WAIT_S + 90 + 80, WAIT_S + 90 + 80 + 70);
}

static void t_a_build_of_more_than_an_hour_has_no_end(ctest_t *test) {
    const landplain_rule rule = rule_of(LANDPLAIN_BATCH, false);
    machines(1, LANDWORLD_SOUND, LANDWORLD_SOUND);
    kit_plan.checks[0].run_s = WAIT_S - KIT_FIXED_S - 30;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    kit_plan.checks[0].run_s++;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 0, 0, 0);
    CHECK_EQ_U64(test, kit_score.left_over, 3);
    CHECK_EQ_U64(test, kit_score.builds, (KIT_ENDS_S - KIT_ARRIVES_S) / WAIT_S + 1);
}

static void check_bad_repeat(ctest_t *test, landworld_health health, uint32_t lost_s) {
    static landplain_rule rule;
    rule = rule_of(LANDPLAIN_BATCH, true);
    machines(3, LANDWORLD_SOUND, health);
    kit_plan.changes[0].effect = LANDWORLD_BREAKS;
    kit_plan.config.changes = 1;
    CHECK(test, landworld_start(&kit_world, &kit_plan) && landplain_run(&kit_plain, &kit_world, &rule, &kit_score));
    kit_check_fates(test, 0, 1, 0);
    kit_check_builds(test, 1, 60);
    kit_check_runs(test, 3, 60);
    kit_plan.config.changes = 2;
    CHECK(test, kit_run(&(landplain_rule){.batch_most = 1, .machine_slots = 1, .ends_s = KIT_ENDS_S, .repeats_elsewhere = true}));
    kit_check_waits(test, 90 + lost_s + 2 * 90 + 90, 90 + lost_s + 2 * 90 + 90);
}

static void t_a_repeat_without_an_answer_goes_to_the_next_machine(ctest_t *test) {
    check_bad_repeat(test, LANDWORLD_FAILING, 1);
    check_bad_repeat(test, LANDWORLD_SILENT, WAIT_S);
}

static void t_the_repeats_leave_a_machine_that_the_builds_moved_to(ctest_t *test) {
    const landplain_rule rule = rule_of(1, true);
    machines(3, LANDWORLD_FAILING, LANDWORLD_SICK);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    CHECK(test, kit_score.runs > 0);
}

static void the_middle_one_guilty_with(uint32_t bad, landworld_health health) {
    machines(2, LANDWORLD_SOUND, LANDWORLD_SOUND);
    kit_plan.config.faults.machines[bad] = health;
    kit_plan.changes[1].effect = LANDWORLD_BREAKS;
}

static void check_repeats_come_home(ctest_t *test, landworld_health health, uint32_t lost_s) {
    const landplain_rule rule = rule_of(1, true);
    the_middle_one_guilty_with(1, health);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 2, 1, 0);
    kit_check_builds(test, 3, 90);
    kit_check_runs(test, 1 + 2, 2 * 20);
    kit_check_waits(test, 90, 90 + 80 + lost_s + 2 * 80 + 70);
    the_middle_one_guilty_with(0, health);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 2, 1, 0);
    kit_check_builds(test, 1 + 3, 90);
    kit_check_runs(test, 1 + 2, 2 * 20);
    kit_check_waits(test, lost_s + 90, lost_s + 90 + 80 + lost_s + 2 * 80 + 70);
}

static void t_repeats_come_home_when_the_only_other_machine_is_bad(ctest_t *test) {
    check_repeats_come_home(test, LANDWORLD_FAILING, 1);
    check_repeats_come_home(test, LANDWORLD_SILENT, WAIT_S);
}

static void t_repeats_come_home_when_both_other_machines_are_bad(ctest_t *test) {
    const landplain_rule rule = rule_of(1, true);
    machines(3, LANDWORLD_SOUND, LANDWORLD_FAILING);
    kit_plan.config.faults.machines[2] = LANDWORLD_SILENT;
    kit_plan.changes[1].effect = LANDWORLD_BREAKS;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 2, 1, 0);
    kit_check_runs(test, 2 + 2, 2 * 20);
    kit_check_waits(test, 90, 90 + 80 + 1 + WAIT_S + 2 * 80 + 70);
}

static void check_one_sound_machine(ctest_t *test, uint32_t count, uint32_t sound, uint32_t silent) {
    machines(count, LANDWORLD_SOUND, LANDWORLD_SOUND);
    for (uint32_t machine = 0; machine < count; machine++) {
        kit_plan.config.faults.machines[machine] = (silent >> machine & 1u) != 0 ? LANDWORLD_SILENT : LANDWORLD_FAILING;
    }
    kit_plan.config.faults.machines[sound] = LANDWORLD_SOUND;
    kit_plan.changes[1].effect = LANDWORLD_BREAKS;
    for (uint32_t elsewhere = 0; elsewhere < 2; elsewhere++) {
        const landplain_rule rule = rule_of(1, elsewhere != 0);
        CHECK(test, kit_run(&rule));
        kit_check_fates(test, 2, 1, 0);
        CHECK_EQ_U64(test, kit_score.left_over, 0);
    }
}

static void t_one_sound_machine_is_enough_at_every_place(ctest_t *test) {
    for (uint32_t count = 1; count <= MACHINES; count++) {
        for (uint32_t sound = 0; sound < count; sound++) {
            for (uint32_t silent = 0; silent < 1u << count; silent++) check_one_sound_machine(test, count, sound, silent);
        }
    }
}

static void many_checks(uint16_t count) {
    machines(2, LANDWORLD_SICK, LANDWORLD_SOUND);
    kit_plan.config.checks = count;
    for (uint32_t check = 0; check < count; check++) kit_plan.checks[check] = (landworld_check){.run_s = 1};
}

static void t_more_reds_than_are_named_are_built_again(ctest_t *test) {
    const landplain_rule rule = rule_of(LANDPLAIN_BATCH, true);
    many_checks(LANDWORLD_REDS);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 1, LANDWORLD_REDS);
    kit_check_runs(test, LANDWORLD_REDS, LANDWORLD_REDS);
    many_checks(LANDWORLD_REDS + 1);
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 2, 2 * (LANDWORLD_REDS + 1));
    kit_check_runs(test, LANDWORLD_REDS, LANDWORLD_REDS);
}

static void t_the_seventeenth_red_is_not_landed(ctest_t *test) {
    const landplain_rule rule = rule_of(LANDPLAIN_BATCH, true);
    many_checks(MANY);
    kit_plan.changes[1] = (landworld_change){.edits = 1, .arrives_s = KIT_ARRIVES_S, .effect = LANDWORLD_BREAKS, .check = MANY - 1};
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 2, 1, 0);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
}

CTEST_SUITE("landplain_machine",
            {"one_build_uses_the_slots_of_all_machines", t_one_build_uses_the_slots_of_all_machines},
            {"repeats_use_the_slots_of_all_machines", t_repeats_use_the_slots_of_all_machines},
            {"a_sick_machine_blames_only_its_own_repeats", t_a_sick_machine_blames_only_its_own_repeats},
            {"one_machine_repeats_on_itself", t_one_machine_repeats_on_itself},
            {"a_failed_build_starts_again_on_the_next_machine", t_a_failed_build_starts_again_on_the_next_machine},
            {"a_silent_build_starts_again_after_an_hour", t_a_silent_build_starts_again_after_an_hour},
            {"a_build_of_more_than_an_hour_has_no_end", t_a_build_of_more_than_an_hour_has_no_end},
            {"a_repeat_without_an_answer_goes_to_the_next_machine", t_a_repeat_without_an_answer_goes_to_the_next_machine},
            {"the_repeats_leave_a_machine_that_the_builds_moved_to", t_the_repeats_leave_a_machine_that_the_builds_moved_to},
            {"repeats_come_home_when_the_only_other_machine_is_bad", t_repeats_come_home_when_the_only_other_machine_is_bad},
            {"repeats_come_home_when_both_other_machines_are_bad", t_repeats_come_home_when_both_other_machines_are_bad},
            {"one_sound_machine_is_enough_at_every_place", t_one_sound_machine_is_enough_at_every_place},
            {"more_reds_than_are_named_are_built_again", t_more_reds_than_are_named_are_built_again},
            {"the_seventeenth_red_is_not_landed", t_the_seventeenth_red_is_not_landed})
