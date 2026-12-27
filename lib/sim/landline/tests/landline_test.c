#include "ctest/ctest.h"
#include "lib/sim/landline/landline_sim.h"

enum { SILENT_STEPS = 400, STEPS = 3000, MANY_STEPS = 12000, MANY = 200, SOME = 60 };

static bool begins(const order_sim_faults *faults, uint32_t changes, uint32_t breaks) {
    landworld_config config = {.seed = 11, .packages = 16, .uses_most = 1, .checks = 60, .check_least_s = 1, .check_most_s = 20,
                               .changes = changes, .changes_an_hour = 30, .machines = 1, .build_fixed_s = 30,
                               .faults = {.breaks_permille = breaks}};
    return order_sim_open(&config, faults);
}

static bool plays(const order_sim_faults *faults, uint32_t changes) {
    return begins(faults, changes, 0) && order_sim_run(STEPS);
}

static bool is_clean(void) {
    return order_sim_seen()->strange == 0 && order_world_refused() == 0;
}

static uint32_t landed(void) {
    return order_sim_count(ORDER_WORLD_LANDED, 0);
}

static uint32_t left(uint8_t why) {
    return order_sim_count(ORDER_WORLD_LEFT, why);
}

static void t_one_change_goes_the_whole_way(ctest_t *test) {
    order_sim_faults none = {0};
    CHECK_EQ_U64(test, plays(&none, 1) && is_clean(), true);
    CHECK_EQ_U64(test, landed(), 1);
    CHECK_EQ_U64(test, order_sim_seen()->lists, 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 1);
    CHECK_EQ_U64(test, order_sim_seen()->hosted, 1);
    CHECK_EQ_U64(test, order_sim_seen()->moves, 1);
    CHECK_EQ_U64(test, order_sim_last(ORDER_WORLD_LANDED)->number, 2);
    CHECK_EQ_U64(test, order_line_of(order_world_order(), ORDER_SIM_PROJECT)->landing, 2);
    CHECK_EQ_U64(test, order_line_of(order_world_order(), ORDER_SIM_PROJECT)->now.stage, ORDER_RESTS);
}

static bool all_in_order(void) {
    uint32_t before = 0;
    for (uint32_t index = 0; index < order_world_count(); index++) {
        const order_world_record *record = order_world_at(index);
        if (record->kind != ORDER_WORLD_OPENED) continue;
        if (record->change <= before || order_sim_is_guilty(record->change)) return false;
        before = record->change;
    }
    return true;
}

static bool each_red_one_is_guilty(void) {
    for (uint32_t index = 0; index < order_world_count(); index++) {
        const order_world_record *record = order_world_at(index);
        if (record->kind != ORDER_WORLD_LEFT) continue;
        if (record->what != LANDING_LEFT_RED || !order_sim_is_guilty(record->change) || record->number == 0) return false;
        if (order_sim_is_in_main(record->change)) return false;
    }
    return true;
}

static void t_two_hundred_changes_land_in_order(ctest_t *test) {
    order_sim_faults none = {0};
    CHECK_EQ_U64(test, begins(&none, MANY, 100) && order_sim_run(MANY_STEPS) && is_clean(), true);
    CHECK_EQ_U64(test, landed() + left(LANDING_LEFT_RED), MANY);
    CHECK(test, left(LANDING_LEFT_RED) > 10);
    CHECK_EQ_U64(test, all_in_order(), true);
    CHECK_EQ_U64(test, each_red_one_is_guilty(), true);
    CHECK_EQ_U64(test, order_sim_main_count(), landed());
}

static void t_starts_in_between_change_nothing(ctest_t *test) {
    order_sim_faults none = {0};
    order_sim_faults starts = {.restart_every = 41};
    CHECK_EQ_U64(test, begins(&none, SOME, 100) && order_sim_run(MANY_STEPS) && is_clean(), true);
    uint32_t before = landed();
    CHECK_EQ_U64(test, begins(&starts, SOME, 100) && order_sim_run(MANY_STEPS) && is_clean(), true);
    CHECK(test, order_sim_seen()->restarts > 10);
    CHECK_EQ_U64(test, landed(), before);
    CHECK_EQ_U64(test, landed() + left(LANDING_LEFT_RED), SOME);
    CHECK_EQ_U64(test, all_in_order() && each_red_one_is_guilty(), true);
}

static void t_a_start_at_any_record(ctest_t *test) {
    order_sim_faults faults = {.red_hosted = 1};
    CHECK_EQ_U64(test, plays(&faults, 2) && is_clean(), true);
    uint32_t pushes = order_world_pushes();
    CHECK_EQ_U64(test, landed() == 1 && left(LANDING_LEFT_RED) == 1, true);
    for (uint32_t push = 1; push < pushes; push++) {
        faults.restart_at = push;
        CHECK_EQ_U64(test, plays(&faults, 2) && is_clean(), true);
        CHECK_EQ_U64(test, landed() == 1 && left(LANDING_LEFT_RED) == 1 && order_sim_seen()->moved == 1, true);
    }
}

static void t_a_silent_build_is_asked_again(ctest_t *test) {
    order_sim_faults faults = {.silent_build = 1};
    CHECK_EQ_U64(test, plays(&faults, 1) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_TOLD, LANDING_VERDICT_NO_ANSWER), 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 2);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_a_broken_machine_costs_no_change(ctest_t *test) {
    order_sim_faults faults = {.failed_build = 1};
    CHECK_EQ_U64(test, plays(&faults, 1) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_TOLD, LANDING_VERDICT_MACHINE_FAULT), 1);
    CHECK_EQ_U64(test, order_sim_seen()->lists, 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 2);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_two_losses_in_a_row_shut_the_door(ctest_t *test) {
    order_sim_faults faults = {.always_fails = true};
    CHECK_EQ_U64(test, plays(&faults, 3) && is_clean(), true);
    CHECK_EQ_U64(test, left(LANDING_LEFT_NO_ANSWER), 1);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_LEFT, 0), 1);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, LANDING_REASON_STOPPED), 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 6);
    CHECK_EQ_U64(test, order_world_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED) && order_world_pass(4000), true);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 12);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, LANDING_REASON_STOPPED), 3);
    CHECK_EQ_U64(test, left(LANDING_LEFT_NO_ANSWER), 2);
}

static void t_a_red_hosted_run_sends_back(ctest_t *test) {
    order_sim_faults faults = {.red_hosted = 1};
    CHECK_EQ_U64(test, plays(&faults, 2) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_last(ORDER_WORLD_LEFT)->change, 1);
    CHECK_EQ_U64(test, order_sim_last(ORDER_WORLD_LEFT)->what, LANDING_LEFT_RED);
    CHECK_EQ_U64(test, landed(), 1);
    CHECK_EQ_U64(test, order_sim_is_in_main(1), false);
    CHECK_EQ_U64(test, order_sim_is_in_main(2), true);
}

static void t_only_the_owner_leaves_the_hosted_run_out(ctest_t *test) {
    order_sim_faults faults = {.without_hosted = true};
    CHECK_EQ_U64(test, plays(&faults, 1) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_seen()->hosted, 0);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_a_move_that_was_lost_lands_once(ctest_t *test) {
    order_sim_faults faults = {.lost_move = 1};
    CHECK_EQ_U64(test, plays(&faults, 1) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_SAID, LANDING_SAID_NOT_KNOWN), 1);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_SAID, LANDING_SAID_WAS_DONE), 1);
    CHECK_EQ_U64(test, order_sim_seen()->moved, 1);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_OPENED, 0), 1);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_another_writer_shuts_the_door(ctest_t *test) {
    order_sim_faults faults = {.other_writer = 1};
    CHECK_EQ_U64(test, plays(&faults, 2) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, LANDING_REASON_OTHER_WRITER), 1);
    CHECK_EQ_U64(test, order_sim_seen()->moves, 1);
    CHECK_EQ_U64(test, landed(), 0);
    CHECK_EQ_U64(test, order_line_of(order_world_order(), ORDER_SIM_PROJECT)->doors, 1u << LANDING_REASON_OTHER_WRITER);
}

static void t_what_is_not_covered_goes_elsewhere(ctest_t *test) {
    order_sim_faults faults = {.not_covered = 1};
    CHECK_EQ_U64(test, plays(&faults, 2) && is_clean(), true);
    CHECK_EQ_U64(test, left(LANDING_LEFT_NO_PROOF), 1);
    CHECK_EQ_U64(test, order_sim_last(ORDER_WORLD_LEFT)->change, 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 2);
    CHECK_EQ_U64(test, order_sim_seen()->hosted, 1);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_a_sealed_file_goes_elsewhere_unbuilt(ctest_t *test) {
    order_sim_faults faults = {.sealed_change = 1};
    CHECK_EQ_U64(test, begins(&faults, 2, 0) && order_sim_run(100) && left(0) == 0, true);
    CHECK_EQ_U64(test, order_world_agree(1, 777) && order_sim_run(STEPS) && is_clean(), true);
    CHECK_EQ_U64(test, left(LANDING_LEFT_PROTECTED), 1);
    CHECK_EQ_U64(test, order_sim_last(ORDER_WORLD_LEFT)->change, 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 1);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_an_answer_from_the_store_proves_nothing(ctest_t *test) {
    order_sim_faults faults = {.stored = 1};
    CHECK_EQ_U64(test, plays(&faults, 1) && is_clean(), true);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_TOLD, LANDING_VERDICT_NOT_PROVEN), 1);
    CHECK_EQ_U64(test, order_sim_seen()->builds, 2);
    CHECK_EQ_U64(test, landed(), 1);
}

static void t_a_stopped_line_begins_nothing(ctest_t *test) {
    order_sim_faults none = {0};
    CHECK_EQ_U64(test, begins(&none, 1, 0) && order_world_wish(LANDING_WISH_STOP, 0) && order_sim_run(50), true);
    CHECK_EQ_U64(test, order_sim_seen()->lists, 0);
    CHECK_EQ_U64(test, order_world_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED) && order_sim_run(STEPS) && is_clean(), true);
    CHECK_EQ_U64(test, landed(), 1);
}

static bool all_at_once(const order_sim_faults *faults, uint32_t changes, uint32_t steps) {
    landworld_config config = {.seed = 11, .packages = 16, .uses_most = 1, .checks = 60, .check_least_s = 1, .check_most_s = 20,
                               .changes = changes, .changes_an_hour = 1000, .machines = 1, .build_fixed_s = 30};
    return order_sim_open(&config, faults) && order_sim_run(steps) && is_clean();
}

static uint32_t doors(void) {
    return order_line_of(order_world_order(), ORDER_SIM_PROJECT)->doors;
}

static void t_a_silence_of_the_trials_costs_nobody(ctest_t *test) {
    static const uint32_t lengths[] = {20, 35, 40, 60, 120, 600, 1800, 40000};
    for (uint32_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        order_sim_faults faults = {.silent_after = 3, .silent_s = lengths[index]};
        CHECK_EQ_U64(test, all_at_once(&faults, 12, STEPS), true);
        CHECK_EQ_U64(test, lengths[index] * 100 + landed(), lengths[index] * 100 + 12);
        CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_HELD, 0) + left(0), 0);
        CHECK_EQ_U64(test, all_in_order() && doors() == 0, true);
        CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, 0), order_sim_count(ORDER_WORLD_DOOR, LANDING_REASON_TRIALS_SILENT));
    }
}

static void t_a_silence_at_a_commit_costs_nobody(ctest_t *test) {
    static const uint32_t lengths[] = {20, 40, 120, 1800, 40000};
    for (uint32_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        for (uint32_t changes = 1; changes < 13; changes += 11) {
            order_sim_faults faults = {.silent_commit = changes / 4 + 1, .silent_s = lengths[index]};
            CHECK_EQ_U64(test, all_at_once(&faults, changes, STEPS), true);
            CHECK_EQ_U64(test, lengths[index] * 100 + landed(), lengths[index] * 100 + changes);
            CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_HELD, 0) + left(0) + doors(), 0);
            CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, 0), order_sim_count(ORDER_WORLD_DOOR, LANDING_REASON_TRIALS_SILENT));
        }
    }
}

static void t_a_silence_from_the_start_is_said_and_ends(ctest_t *test) {
    order_sim_faults faults = {.silent_after = 1, .silent_s = UINT32_MAX};
    CHECK_EQ_U64(test, all_at_once(&faults, 40, SILENT_STEPS), true);
    CHECK_EQ_U64(test, doors(), 1u << LANDING_REASON_TRIALS_SILENT);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, 0) == 1 && order_sim_count(ORDER_WORLD_HELD, 0) == 0, true);
    faults.silent_s = 20000;
    CHECK_EQ_U64(test, all_at_once(&faults, 40, STEPS), true);
    CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, 0), 2);
    CHECK_EQ_U64(test, landed() == 40 && doors() == 0, true);
}

static void t_changes_that_never_answer_stop_nobody(ctest_t *test) {
    static const uint32_t silent[] = {1, 2, 3, 6, 7, 15, 62};
    for (uint32_t index = 0; index < sizeof silent / sizeof silent[0]; index++) {
        order_sim_faults faults = {.silent_changes = silent[index]};
        uint32_t count = 0;
        for (uint32_t bits = silent[index]; bits != 0; bits >>= 1) count += bits & 1u;
        CHECK_EQ_U64(test, all_at_once(&faults, 6, STEPS), true);
        CHECK_EQ_U64(test, silent[index] * 100 + landed(), silent[index] * 100 + 6 - count);
        CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_HELD, LANDING_HELD_NO_ANSWER), count);
        CHECK_EQ_U64(test, doors() == 0 && left(0) == 0, true);
    }
}

static void t_seats_that_fall_silent_stop_nobody(ctest_t *test) {
    static const uint32_t silent[] = {2, 14, 30, 62, 126};
    for (uint32_t index = 0; index < sizeof silent / sizeof silent[0]; index++) {
        for (uint32_t changes = 8; changes < 13; changes += 4) {
            order_sim_faults faults = {.silent_later = silent[index]};
            uint32_t count = 0;
            for (uint32_t bits = silent[index]; bits != 0; bits >>= 1) count += bits & 1u;
            CHECK_EQ_U64(test, all_at_once(&faults, changes, STEPS), true);
            CHECK_EQ_U64(test, silent[index] * 100 + landed(), silent[index] * 100 + changes - count);
            CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_HELD, LANDING_HELD_NO_ANSWER), count);
            CHECK_EQ_U64(test, doors() == 0 && left(0) == 0, true);
        }
    }
}

static void t_a_commit_that_is_never_made_stops_nobody(ctest_t *test) {
    static const uint32_t never[] = {1, 2, 32, 5};
    for (uint32_t index = 0; index < sizeof never / sizeof never[0]; index++) {
        order_sim_faults faults = {.never_made = never[index]};
        uint32_t count = never[index] == 5 ? 2 : 1;
        CHECK_EQ_U64(test, all_at_once(&faults, 6, STEPS), true);
        CHECK_EQ_U64(test, never[index] * 100 + landed(), never[index] * 100 + 6 - count);
        CHECK_EQ_U64(test, left(LANDING_LEFT_NO_ANSWER) == count && left(0) == count && doors() == 0, true);
    }
    order_sim_faults alone = {.never_made = 1};
    CHECK_EQ_U64(test, all_at_once(&alone, 1, STEPS), true);
    CHECK_EQ_U64(test, landed() == 0 && left(LANDING_LEFT_NO_ANSWER) == 1 && doors() == 0, true);
}

static void t_a_gap_in_the_settings_is_said_once(ctest_t *test) {
    for (uint32_t gap = ORDER_SIM_NO_HOME; gap < ORDER_SIM_GAPS; gap++) {
        order_sim_faults faults = {.gap = (order_sim_gap)gap};
        CHECK_EQ_U64(test, all_at_once(&faults, 3, SILENT_STEPS), true);
        CHECK_EQ_U64(test, doors(), 1u << LANDING_REASON_NO_SETTINGS);
        CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_DOOR, 0) == 1 && landed() == 0, true);
        CHECK_EQ_U64(test, order_sim_count(ORDER_WORLD_HELD, 0), 0);
    }
}

CTEST_SUITE("landline", {"one_change_goes_the_whole_way", t_one_change_goes_the_whole_way},
            {"two_hundred_changes_land_in_order", t_two_hundred_changes_land_in_order},
            {"starts_in_between_change_nothing", t_starts_in_between_change_nothing},
            {"a_start_at_any_record", t_a_start_at_any_record},
            {"a_silent_build_is_asked_again", t_a_silent_build_is_asked_again},
            {"a_broken_machine_costs_no_change", t_a_broken_machine_costs_no_change},
            {"two_losses_in_a_row_shut_the_door", t_two_losses_in_a_row_shut_the_door},
            {"a_red_hosted_run_sends_back", t_a_red_hosted_run_sends_back},
            {"only_the_owner_leaves_the_hosted_run_out", t_only_the_owner_leaves_the_hosted_run_out},
            {"a_move_that_was_lost_lands_once", t_a_move_that_was_lost_lands_once},
            {"another_writer_shuts_the_door", t_another_writer_shuts_the_door},
            {"what_is_not_covered_goes_elsewhere", t_what_is_not_covered_goes_elsewhere},
            {"a_sealed_file_goes_elsewhere_unbuilt", t_a_sealed_file_goes_elsewhere_unbuilt},
            {"an_answer_from_the_store_proves_nothing", t_an_answer_from_the_store_proves_nothing},
            {"a_silence_of_the_trials_costs_nobody", t_a_silence_of_the_trials_costs_nobody},
            {"a_silence_at_a_commit_costs_nobody", t_a_silence_at_a_commit_costs_nobody},
            {"a_silence_from_the_start_is_said_and_ends", t_a_silence_from_the_start_is_said_and_ends},
            {"changes_that_never_answer_stop_nobody", t_changes_that_never_answer_stop_nobody},
            {"seats_that_fall_silent_stop_nobody", t_seats_that_fall_silent_stop_nobody},
            {"a_commit_that_is_never_made_stops_nobody", t_a_commit_that_is_never_made_stops_nobody},
            {"a_gap_in_the_settings_is_said_once", t_a_gap_in_the_settings_is_said_once},
            {"a_stopped_line_begins_nothing", t_a_stopped_line_begins_nothing})
