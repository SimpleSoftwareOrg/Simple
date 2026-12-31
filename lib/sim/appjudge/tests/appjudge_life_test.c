#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"

enum { POINTS_MOST = 16, WAIT_MS = 83000, DUE_S = 60, DOWN_MS = 90000, SECOND_US = 1000000, MS_US = 1000,
       VISIT_US = 300000, BIG_ADDS = 3, WAKE_S = 50,
       BEFORE_MS = 100, TURNS_MOST = 1500 };

static const judgetoy_plan good = {0};

static const appjudge_row *restarts(void) {
    return judgetoy_row(APPJUDGE_OTHER_AFTER_RESTART);
}

static bool noted(const judgetoy_plan *plan) {
    if (!judgetoy_open(plan, NULL, 0) || judgetoy_step("add\n") != HOSTSIM_RUNNING) return false;
    return judgetoy_note();
}

static bool back(void) {
    return judgetoy_back(judgetoy_visit);
}

static bool dies_in_a_press(const judgetoy_plan *plan, uint64_t point) {
    const simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = point};
    if (!noted(plan) || !hostsim_fault(&judgetoy_sim, HOSTSIM_PLACE_DATA, &fault)) return false;
    (void)judgetoy_step("add\n");
    if (hostsim_running(&judgetoy_sim)) return false;
    return judgetoy_crash() && judgetoy_start();
}

static void t_a_crash_at_every_file_step_of_a_press_is_explained(ctest_t *test) {
    uint32_t judged = 0;
    uint32_t passed_over = 0;
    uint64_t point = 1;
    while (point < POINTS_MOST && dies_in_a_press(&good, point)) {
        if (back()) judged++;
        CHECK(test, restarts()->state != APPJUDGE_BROKEN);
        CHECK_EQ_U64(test, restarts()->looked + restarts()->passed_over, 1);
        passed_over += restarts()->passed_over == 1;
        point++;
    }
    CHECK(test, judged > 0);
    CHECK(test, passed_over > 0);
    CHECK(test, point < POINTS_MOST);
}

static void t_a_lost_press_does_not_excuse_another_screen(ctest_t *test) {
    CHECK(test, dies_in_a_press(&(judgetoy_plan){.odd_screen = true}, 1));
    CHECK(test, back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_BROKEN);
}

static void crashed_before_due(ctest_t *test, int64_t due_us, uint64_t down_ms) {
    CHECK(test, noted(&(judgetoy_plan){.due_us = due_us}));
    CHECK_EQ_U64(test, judgetoy_view_of()->due, 0);
    CHECK(test, judgetoy_crash());
    hostsim_advance(&judgetoy_sim, down_ms);
    CHECK(test, judgetoy_start());
    CHECK(test, !back());
    CHECK_EQ_U64(test, judgetoy_view_of()->due, 1);
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_U64(test, restarts()->passed_over, 1);
}

static void t_what_falls_due_while_the_host_is_down_may_change_the_screen(ctest_t *test) {
    const int64_t due_us = ((int64_t)HOSTSIM_WALL_START + DUE_S) * SECOND_US;
    crashed_before_due(test, due_us, DOWN_MS);
    CHECK(test, judgetoy_note());
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_HOLDS);
}

static void t_what_the_first_tick_finds_due_may_change_the_screen(ctest_t *test) {
    CHECK(test, noted(&good));
    crashed_before_due(test, hostsim_wall_ms(&judgetoy_sim) * MS_US - VISIT_US, 0);
}

static bool shortly_before(int64_t due_us) {
    const judgetoy_plan plan = {.due_us = due_us, .wake_s = WAKE_S};
    int64_t left_ms;
    if (!judgetoy_open(&plan, NULL, 0) || judgetoy_step("add\n") != HOSTSIM_RUNNING) return false;
    left_ms = due_us / MS_US - BEFORE_MS - hostsim_wall_ms(&judgetoy_sim);
    return left_ms > 0 && hostsim_run_for(&judgetoy_sim, left_ms & INT64_MAX) == HOSTSIM_RUNNING;
}

static bool falls_due(void) {
    for (uint32_t turn = 0; turn < TURNS_MOST && judgetoy_view_of()->due == 0; turn++) {
        (void)hostsim_run_for(&judgetoy_sim, 1);
    }
    return judgetoy_view_of()->due == 1;
}

static void t_a_tick_between_the_screen_and_its_note_may_change_the_screen(ctest_t *test) {
    static char bytes[JUDGETOY_SCREEN_BYTES];
    core_str_t screen;
    CHECK(test, shortly_before(((int64_t)HOSTSIM_WALL_START + WAKE_S) * SECOND_US));
    CHECK(test, appjudge_visit(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_U64(test, judgetoy_view_of()->due, 0);
    screen = judgetoy_drawn();
    memcpy(bytes, screen.ptr, screen.len);
    CHECK(test, falls_due());
    CHECK(test, appjudge_screen(&judgetoy_judge, &judgetoy_sim, (core_str_t){bytes, screen.len}));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK_EQ_U64(test, judgetoy_view_of()->due, 1);
    CHECK(test, !back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_U64(test, restarts()->passed_over, 1);
}

static void t_a_tick_before_the_visit_excuses_nothing(ctest_t *test) {
    CHECK(test, shortly_before(((int64_t)HOSTSIM_WALL_START + WAKE_S) * SECOND_US));
    CHECK(test, falls_due());
    judgetoy_given.odd_screen = true;
    CHECK(test, judgetoy_note());
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_BROKEN);
}

static void t_a_screen_needs_a_visit_of_its_own(ctest_t *test) {
    CHECK(test, judgetoy_open(&good, NULL, 0));
    CHECK(test, !appjudge_screen(&judgetoy_judge, &judgetoy_sim, judgetoy_visit()));
    CHECK(test, judgetoy_note());
    CHECK(test, !appjudge_screen(&judgetoy_judge, &judgetoy_sim, judgetoy_visit()));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, !back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
}

static void t_a_press_after_the_start_may_change_the_screen(ctest_t *test) {
    CHECK(test, noted(&good));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK_EQ_I64(test, judgetoy_step("add\n"), HOSTSIM_RUNNING);
    CHECK(test, !back());
    CHECK_EQ_U64(test, restarts()->passed_over, 1);
}

static void t_what_a_record_of_the_start_changes_is_no_loss(ctest_t *test) {
    CHECK(test, noted(&(judgetoy_plan){.start_loses = true}));
    CHECK_EQ_U64(test, judgetoy_view_of()->count, 1);
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK_EQ_U64(test, judgetoy_view_of()->count, 0);
    CHECK(test, !back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_STR(test, restarts()->why, "toy.view");
}

static void t_what_no_record_changed_is_a_loss(ctest_t *test) {
    CHECK(test, noted(&(judgetoy_plan){.forgets = true}));
    CHECK_EQ_U64(test, judgetoy_view_of()->count, 1);
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_BROKEN);
    CHECK_EQ_STR(test, restarts()->first.what, "toy.view");
    CHECK_EQ_U64(test, restarts()->first.system, 0);
}

static void t_one_excuse_holds_for_one_restart(ctest_t *test) {
    const int64_t due_us = ((int64_t)HOSTSIM_WALL_START + DUE_S) * SECOND_US;
    CHECK(test, noted(&(judgetoy_plan){.due_us = due_us, .forgets = true}));
    CHECK(test, judgetoy_crash());
    hostsim_advance(&judgetoy_sim, DOWN_MS);
    CHECK(test, judgetoy_start() && !back());
    CHECK_EQ_U64(test, restarts()->passed_over, 1);
    CHECK_EQ_I64(test, judgetoy_step("add\n"), HOSTSIM_RUNNING);
    CHECK(test, judgetoy_note());
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_BROKEN);
}

static void t_a_step_larger_than_the_window_is_counted_whole(ctest_t *test) {
    uint64_t from;
    CHECK(test, judgetoy_open(&(judgetoy_plan){.chains = JUDGETOY_CHAINS}, NULL, 0));
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    from = judgetoy_judge.offset;
    (void)judgetoy_press("add\nadd\nadd\n");
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK(test, judgetoy_judge.offset - from > APPJUDGE_WINDOW_BYTES);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->most,
                 BIG_ADDS * (2 + JUDGETOY_CHAINS + JUDGETOY_CHAINS * JUDGETOY_LINKS));
}

static void t_a_screen_without_a_restart_is_not_judged(ctest_t *test) {
    CHECK(test, noted(&good));
    CHECK(test, !appjudge_back(&judgetoy_judge, &judgetoy_sim, judgetoy_visit()));
    CHECK_EQ_U64(test, restarts()->passed_over, 0);
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, back());
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_HOLDS);
}

static void t_one_note_is_judged_once(ctest_t *test) {
    CHECK(test, noted(&good));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, back());
    CHECK(test, !back());
    CHECK_EQ_U64(test, restarts()->looked, 1);
    CHECK_EQ_U64(test, restarts()->passed_over, 0);
}

static void t_a_call_under_way_may_change_the_screen(ctest_t *test) {
    CHECK(test, judgetoy_open(&(judgetoy_plan){.answer_after_s = 500, .odd_screen = true}, NULL, 0));
    CHECK_EQ_I64(test, judgetoy_step("add\n"), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, judgetoy_step("call\n"), HOSTSIM_RUNNING);
    CHECK(test, judgetoy_note());
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, !back());
    CHECK_EQ_U64(test, restarts()->passed_over, 1);
    CHECK_EQ_STR(test, restarts()->why, "call");
}

static void t_a_call_under_way_ends_after_a_restart(ctest_t *test) {
    const appjudge_limit limit = {APPJUDGE_NO_END, 5, "a quick service"};
    CHECK(test, judgetoy_open(&(judgetoy_plan){.answer_after_s = 3}, &limit, 1));
    CHECK_EQ_I64(test, judgetoy_step("call\n"), HOSTSIM_RUNNING);
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK_EQ_I64(test, hostsim_run_for(&judgetoy_sim, WAIT_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, judgetoy_step("add\n"), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->looked, 1);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_HOLDS);
}

static void t_a_group_without_its_end_is_not_read(ctest_t *test) {
    static unsigned char bytes[RAWFILE_MAX_RECORD_BYTES];
    const core_str_t name = core_str_from_cstr("events.raw");
    ports_kfs_t files;
    rawfile_record record;
    uint64_t offset;
    size_t held = 0;
    CHECK(test, noted(&good));
    offset = judgetoy_judge.offset;
    files = hostsim_files(&judgetoy_sim, HOSTSIM_PLACE_DATA);
    CHECK_EQ_I64(test, files.ops->read_at(files.ctx, name, (ports_kfs_window_t){RAWFILE_HEADER_BYTES, bytes, sizeof bytes}, &held),
                 PORTS_KFS_OK);
    CHECK(test, rawfile_parse(bytes, held & UINT32_MAX, RAWFILE_HEADER_BYTES, &record));
    CHECK_EQ_I64(test, files.ops->append_sync(files.ctx, name, bytes, record.size), PORTS_KFS_OK);
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_U64(test, judgetoy_judge.offset, offset);
}

static void t_a_replay_needs_a_stopped_app(ctest_t *test) {
    const appjudge_row *replay;
    CHECK(test, noted(&good));
    CHECK(test, !appjudge_replay(&judgetoy_judge, &judgetoy_sim));
    replay = judgetoy_row(APPJUDGE_OTHER_REPLAY);
    CHECK_EQ_I64(test, replay->state, APPJUDGE_NEVER_LOOKED);
    CHECK(test, judgetoy_crash());
    CHECK(test, appjudge_replay(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_I64(test, replay->state, APPJUDGE_HOLDS);
}

static void t_a_log_that_cannot_be_read_is_passed_over(ctest_t *test) {
    ports_kfs_t files;
    CHECK(test, noted(&good));
    CHECK(test, judgetoy_stop());
    files = hostsim_files(&judgetoy_sim, HOSTSIM_PLACE_DATA);
    CHECK_EQ_I64(test, files.ops->remove(files.ctx, core_str_from_cstr("events.raw")), PORTS_KFS_OK);
    CHECK(test, !appjudge_replay(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->passed_over, 1);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->state, APPJUDGE_NEVER_LOOKED);
}

static void t_a_replay_after_a_crash_still_compares_the_records(ctest_t *test) {
    CHECK(test, noted(&(judgetoy_plan){.odd_record = true}));
    CHECK(test, judgetoy_crash());
    CHECK(test, appjudge_replay(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->state, APPJUDGE_BROKEN);
}

static void t_a_clock_that_stands_still_is_never_quiet(ctest_t *test) {
    const appjudge_row *quiet;
    CHECK(test, judgetoy_open(&good, NULL, 0));
    quiet = judgetoy_row(APPJUDGE_NEVER_QUIET);
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    judgetoy_given.spins = true;
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_STUCK);
    CHECK_EQ_U64(test, quiet->broken, 1);
    CHECK_EQ_I64(test, appjudge_rest(&judgetoy_judge, &judgetoy_sim), HOSTSIM_STUCK);
    CHECK_EQ_U64(test, quiet->broken, 2);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->state, APPJUDGE_NEVER_LOOKED);
}

static void t_an_app_that_is_not_there_is_not_judged(ctest_t *test) {
    CHECK(test, judgetoy_open(&good, NULL, 0));
    CHECK(test, judgetoy_crash());
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_CRASHED);
    CHECK_EQ_I64(test, appjudge_rest(&judgetoy_judge, &judgetoy_sim), HOSTSIM_CRASHED);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NEVER_QUIET)->state, APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->state, APPJUDGE_NEVER_LOOKED);
}

static bool stored_unanswered(void) {
    if (!judgetoy_open(&good, NULL, 0) || !appjudge_begin(&judgetoy_judge, &judgetoy_sim)) return false;
    judgetoy_send("away\n");
    for (uint32_t turn = 0; turn < WAIT_MS && judgetoy_view_of()->away == 0; turn++) {
        (void)hostsim_run_for(&judgetoy_sim, 1);
    }
    return judgetoy_view_of()->away == 1 && judgetoy_crash();
}

static void press_is_passed_over(ctest_t *test) {
    CHECK_EQ_U64(test, appjudge_press_count(&judgetoy_judge), 1);
    CHECK(test, !appjudge_pressed(&judgetoy_judge, appjudge_press_at(&judgetoy_judge, 0), (core_str_t){NULL, 0}));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->passed_over, 1);
}

static void t_a_step_in_which_the_app_died_is_not_judged(ctest_t *test) {
    CHECK(test, stored_unanswered());
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_CRASHED);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->looked, 0);
    press_is_passed_over(test);
}

static void t_a_press_before_a_restart_in_the_step_is_passed_over(ctest_t *test) {
    CHECK(test, stored_unanswered());
    CHECK(test, judgetoy_start());
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    press_is_passed_over(test);
    CHECK(test, judgetoy_step_answered("add\n"));
}

static void t_a_judge_without_an_app_answers_nothing(ctest_t *test) {
    static appjudge judge;
    CHECK(test, !appjudge_init(&judge, &(appjudge_config){0}));
    CHECK(test, !appjudge_begin(&judge, &judgetoy_sim));
    CHECK_EQ_I64(test, appjudge_end(&judge, &judgetoy_sim), ROOT_EXIT_FAILED);
    CHECK_EQ_I64(test, appjudge_rest(&judge, &judgetoy_sim), ROOT_EXIT_FAILED);
    CHECK(test, !appjudge_visit(&judge, &judgetoy_sim));
    CHECK(test, !appjudge_screen(&judge, &judgetoy_sim, judgetoy_drawn()));
    CHECK(test, !appjudge_back(&judge, &judgetoy_sim, judgetoy_drawn()));
    CHECK(test, !appjudge_round(&judge, judgetoy_drawn()));
    CHECK(test, appjudge_row_of(&judge, APPJUDGE_GROWS) == NULL);
}

CTEST_SUITE("appjudge_life",
            {"a_crash_at_every_file_step_of_a_press_is_explained",
             t_a_crash_at_every_file_step_of_a_press_is_explained},
            {"a_lost_press_does_not_excuse_another_screen", t_a_lost_press_does_not_excuse_another_screen},
            {"what_falls_due_while_the_host_is_down_may_change_the_screen",
             t_what_falls_due_while_the_host_is_down_may_change_the_screen},
            {"what_the_first_tick_finds_due_may_change_the_screen",
             t_what_the_first_tick_finds_due_may_change_the_screen},
            {"a_tick_between_the_screen_and_its_note_may_change_the_screen",
             t_a_tick_between_the_screen_and_its_note_may_change_the_screen},
            {"a_tick_before_the_visit_excuses_nothing", t_a_tick_before_the_visit_excuses_nothing},
            {"a_screen_needs_a_visit_of_its_own", t_a_screen_needs_a_visit_of_its_own},
            {"a_press_after_the_start_may_change_the_screen", t_a_press_after_the_start_may_change_the_screen},
            {"what_a_record_of_the_start_changes_is_no_loss", t_what_a_record_of_the_start_changes_is_no_loss},
            {"what_no_record_changed_is_a_loss", t_what_no_record_changed_is_a_loss},
            {"one_excuse_holds_for_one_restart", t_one_excuse_holds_for_one_restart},
            {"a_step_larger_than_the_window_is_counted_whole", t_a_step_larger_than_the_window_is_counted_whole},
            {"a_step_in_which_the_app_died_is_not_judged", t_a_step_in_which_the_app_died_is_not_judged},
            {"a_press_before_a_restart_in_the_step_is_passed_over",
             t_a_press_before_a_restart_in_the_step_is_passed_over},
            {"a_screen_without_a_restart_is_not_judged", t_a_screen_without_a_restart_is_not_judged},
            {"one_note_is_judged_once", t_one_note_is_judged_once},
            {"a_call_under_way_may_change_the_screen", t_a_call_under_way_may_change_the_screen},
            {"a_call_under_way_ends_after_a_restart", t_a_call_under_way_ends_after_a_restart},
            {"a_group_without_its_end_is_not_read", t_a_group_without_its_end_is_not_read},
            {"a_replay_needs_a_stopped_app", t_a_replay_needs_a_stopped_app},
            {"a_log_that_cannot_be_read_is_passed_over", t_a_log_that_cannot_be_read_is_passed_over},
            {"a_replay_after_a_crash_still_compares_the_records", t_a_replay_after_a_crash_still_compares_the_records},
            {"a_clock_that_stands_still_is_never_quiet", t_a_clock_that_stands_still_is_never_quiet},
            {"an_app_that_is_not_there_is_not_judged", t_an_app_that_is_not_there_is_not_judged},
            {"a_judge_without_an_app_answers_nothing", t_a_judge_without_an_app_answers_nothing})
