#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/resilience/watch/outside/tests/outside_kit.h"

static outside_kit_run test_run;
static outside_state test_state;
static outside_rule test_rules[OUTSIDE_MAX_SETS + 1];

static int64_t outside_us(int64_t sec) {
    return sec * OUTSIDE_MICROS_PER_S;
}

static void t_a_copy_that_stopped_is_a_warning_after_two_hours(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 50, 1000);
    seen.restored_us = outside_us(50);
    seen.equal = RESILIENCE_RESTORE_EQUAL;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &seen), EVTEST_OK);
    CHECK(test, outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(60)));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7249), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7250), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_OUTSIDE_LATE, 50));
    CHECK(test, !outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(7250)));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7300), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    seen.taken_us = outside_us(7310);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 7315, &seen), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_OUTSIDE_LATE, RESILIENCE_OVER_WELL_AGAIN));
}

static void t_a_restore_that_is_not_equal_is_a_warning_at_once(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 50, 1000);
    seen.restored_us = outside_us(100);
    seen.equal = RESILIENCE_RESTORE_DIFFERS;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 120, &seen), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_RESTORE_DIFFERS, 100));
    CHECK(test, !outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(120)));
    seen.restored_us = outside_us(200);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 210, &seen), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    seen.equal = RESILIENCE_RESTORE_EQUAL;
    seen.restored_us = outside_us(300);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 310, &seen), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_RESTORE_DIFFERS, RESILIENCE_OVER_WELL_AGAIN));
}

static void t_a_set_that_never_spoke_is_a_warning(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("papers", 7200, 691200, 0)};
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7199), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7200), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "papers", RESILIENCE_WARNS_OUTSIDE_LATE, 0));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 691200), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "papers", RESILIENCE_WARNS_RESTORE_LATE, 0));
}

static void t_a_start_does_not_excuse_a_silent_set(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("papers", 7200, 691200, 0)};
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 2, 7000), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7299), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7300), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "papers", RESILIENCE_WARNS_OUTSIDE_LATE, 0));
}

static void t_an_open_set_is_shown_and_never_good(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("keys", 7200, 691200, 0)};
    resilience_outside_seen seen = outside_kit_seen("keys", RESILIENCE_OUTSIDE_OPEN, 0, 0);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &seen), EVTEST_OK);
    CHECK(test, outside_is_open(outside_kit_row(&test_run, "keys")));
    CHECK(test, !outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "keys"), 60 * OUTSIDE_MICROS_PER_S));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 700000), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK(test, outside_is_open(outside_kit_row(&test_run, "keys")));
    CHECK(test, !outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "keys"), outside_us(700000)));
}

static void t_story_eight_copy_and_fail_steps(ctest_t *test) {
    outside_rule rules[3] = {
        outside_kit_rule("factory", 7200, 691200, 2592000),
        outside_kit_rule("papers", 7200, 691200, 0),
        outside_kit_rule("keys", 7200, 691200, 0),
    };
    resilience_outside_seen keys = outside_kit_seen("keys", RESILIENCE_OUTSIDE_OPEN, 0, 0);
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 50, 1000000);
    fac.oldest_us = outside_us(50);
    CHECK(test, outside_kit_open(&test_run, rules, 3));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &keys), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &fac), EVTEST_OK);
    fac.taken_us = outside_us(3650);
    fac.bytes = 1001000;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 3660, &fac), EVTEST_OK);
    fac.restored_us = outside_us(6900);
    fac.equal = RESILIENCE_RESTORE_EQUAL;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 7000, &fac), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 2, 7100), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7201), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "papers", RESILIENCE_WARNS_OUTSIDE_LATE, 0));
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 1);
    fac.outcome = RESILIENCE_OUTSIDE_FAILED;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 7260, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_OUTSIDE_FAILED, 7260));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 10851), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_OUTSIDE_LATE, 3650));
}

static void t_story_eight_smaller_and_history_steps(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 2592000)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 50, 1001000);
    fac.oldest_us = outside_us(50);
    fac.restored_us = outside_us(6900);
    fac.equal = RESILIENCE_RESTORE_EQUAL;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &fac), EVTEST_OK);
    fac.taken_us = outside_us(10855);
    fac.bytes = 800000;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 10860, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, 10855));
    fac.taken_us = outside_us(14455);
    fac.bytes = 1002000;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 14460, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, RESILIENCE_OVER_WELL_AGAIN));
    fac.taken_us = outside_us(695990);
    fac.oldest_us = outside_us(436800);
    fac.restored_us = outside_us(695000);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 696000, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, 696000));
    fac.taken_us = outside_us(699590);
    fac.oldest_us = outside_us(436900);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 699600, &fac), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 1390000), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 0);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 1390800), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, RESILIENCE_OVER_WELL_AGAIN));
}

static void t_set_smaller_edge_and_expiry(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 100, 1001);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 100, &fac), EVTEST_OK);
    fac.taken_us = outside_us(200);
    fac.bytes = 901;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 200, &fac), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    fac.taken_us = outside_us(300);
    fac.bytes = 900;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 300, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, 300));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 100 + 691200), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, RESILIENCE_OVER_WELL_AGAIN));
}

static void t_history_missing_on_good_copy_warns(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 2592000)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 100, 1000);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 100, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, 100));
    fac.oldest_us = outside_us(100);
    fac.taken_us = outside_us(2592100);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 2592100, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, RESILIENCE_OVER_WELL_AGAIN));
}

static void t_refold_gives_the_same_bytes(ctest_t *test) {
    outside_rule rules[2] = {
        outside_kit_rule("factory", 7200, 691200, 2592000),
        outside_kit_rule("papers", 7200, 691200, 0),
    };
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 50, 1000);
    fac.oldest_us = 50 * OUTSIDE_MICROS_PER_S;
    fac.restored_us = 50 * OUTSIDE_MICROS_PER_S;
    fac.equal = RESILIENCE_RESTORE_DIFFERS;
    CHECK(test, outside_kit_open(&test_run, rules, 2));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &fac), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7200), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refold(&test_run.kit), EVTEST_OK);
}

static void t_taken_out_set_ends_its_warnings(ctest_t *test) {
    resilience_warned warned;
    evtest_event event;
    CHECK(test, outside_kit_open(&test_run, NULL, 0));
    memset(&warned, 0, sizeof warned);
    memcpy(warned.set, "oldset", 6);
    warned.what = RESILIENCE_WARNS_OUTSIDE_LATE;
    warned.since_us = 50 * OUTSIDE_MICROS_PER_S;
    memset(&event, 0, sizeof event);
    event.kind = RESILIENCE_WATCH_WARNED;
    event.len = sizeof warned;
    event.payload = &warned;
    event.time_us = 100 * OUTSIDE_MICROS_PER_S;
    CHECK_EQ_I64(test, evtest_kit_fold(&test_run.kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 200), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "oldset", RESILIENCE_WARNS_OUTSIDE_LATE, RESILIENCE_OVER_TAKEN_OUT));
}

static void t_set_limit_is_thirty_two(ctest_t *test) {
    char name[16];
    for (uint32_t index = 0; index <= OUTSIDE_MAX_SETS; index++) {
        (void)snprintf(name, sizeof name, "set-%u", index);
        test_rules[index] = outside_kit_rule(name, 0, 0, 0);
    }
    CHECK(test, outside_state_init(&test_state, test_rules, OUTSIDE_MAX_SETS));
    CHECK(test, !outside_state_init(&test_state, test_rules, OUTSIDE_MAX_SETS + 1u));
    CHECK_EQ_U64(test, test_state.book.rows[0].copy_limit_s, OUTSIDE_COPY_LIMIT_S);
    CHECK_EQ_U64(test, test_state.book.rows[0].restore_limit_s, OUTSIDE_RESTORE_LIMIT_S);
}

static void t_unknown_outcome_or_equal_is_never_good(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen seen = outside_kit_seen("factory", 200, 50, 1000);
    outside_row *row = NULL;
    seen.restored_us = outside_us(50);
    seen.equal = 200;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &seen), EVTEST_INVALID);
    CHECK(test, outside_state_init(&test_state, rules, 1));
    row = &test_state.book.rows[0];
    row->seen = 1;
    row->outcome = 200;
    row->taken_us = outside_us(50);
    row->equal_us = outside_us(50);
    row->equal = 200;
    CHECK(test, !outside_is_good(&test_state.book, row, outside_us(60)));
}

static void t_clock_rollback_and_unknown_time_are_safe(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 500, 1000);
    evtest_event tick;
    clock_tick body;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 100, &seen), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 200), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    memset(&body, 0, sizeof body);
    memset(&tick, 0, sizeof tick);
    tick.kind = RESILIENCE_WATCH_CLOCK_TICK;
    tick.len = sizeof body;
    tick.payload = &body;
    tick.time_us = INT64_MIN;
    CHECK_EQ_I64(test, evtest_kit_step(&test_run.kit, &tick), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
}

static void t_unknown_set_event_is_ignored(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen seen = outside_kit_seen("stranger", RESILIENCE_OUTSIDE_FAILED, 50, 1000);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 60, &seen), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK(test, outside_kit_row(&test_run, "stranger") == NULL);
}

static void t_history_missing_survives_tick_at_real_time(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 2592000)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 1766678450, 1000);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 1766678400), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 1766678460, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, 1766678460));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 1766678461), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 0);
}

static evtest_rc send_restore(int64_t sec, uint8_t outcome, uint8_t equal) {
    resilience_outside_seen fac = outside_kit_seen("factory", outcome, sec, 1000);
    fac.restored_us = equal == RESILIENCE_RESTORE_NEVER ? 0 : outside_us(sec);
    fac.equal = equal;
    return outside_kit_send(&test_run, sec, &fac);
}

static evtest_rc fold_over_at(const char *name, uint8_t what, int64_t since_s, int64_t at_s) {
    resilience_over over;
    evtest_event event;
    memset(&over, 0, sizeof over);
    memcpy(over.set, name, strlen(name));
    over.what = what;
    over.since_us = outside_us(since_s);
    over.how = RESILIENCE_OVER_WELL_AGAIN;
    memset(&event, 0, sizeof event);
    event.kind = RESILIENCE_WATCH_OVER;
    event.len = sizeof over;
    event.payload = &over;
    event.time_us = outside_us(at_s);
    return evtest_kit_fold(&test_run.kit, &event);
}

static void t_equal_none_keeps_restore_differs_open(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, send_restore(100, RESILIENCE_OUTSIDE_FAILED, RESILIENCE_RESTORE_DIFFERS), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_RESTORE_DIFFERS, 100));
    CHECK_EQ_I64(test, send_restore(200, RESILIENCE_OUTSIDE_OK, RESILIENCE_RESTORE_NEVER), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 1);
    CHECK(test, !outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_RESTORE_DIFFERS, RESILIENCE_OVER_WELL_AGAIN));
    CHECK(test, !outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(200)));
    CHECK_EQ_I64(test, send_restore(300, RESILIENCE_OUTSIDE_OK, RESILIENCE_RESTORE_DIFFERS), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK_EQ_I64(test, send_restore(400, RESILIENCE_OUTSIDE_OK, RESILIENCE_RESTORE_EQUAL), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_RESTORE_DIFFERS, RESILIENCE_OVER_WELL_AGAIN));
    CHECK_EQ_I64(test, send_restore(500, RESILIENCE_OUTSIDE_OK, RESILIENCE_RESTORE_DIFFERS), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_RESTORE_DIFFERS, 500));
}

static void t_failed_zero_keeps_last_good_copy_and_smaller(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 2592000)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 100, 1000);
    const outside_row *row = NULL;
    fac.oldest_us = outside_us(100);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 100, &fac), EVTEST_OK);
    fac.taken_us = outside_us(200);
    fac.bytes = 800;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 200, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, 200));
    fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_FAILED, 0, 0);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 300, &fac), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 0);
    row = outside_kit_row(&test_run, "factory");
    CHECK_EQ_I64(test, row->taken_us, outside_us(200));
    CHECK_EQ_U64(test, row->bytes, 800);
    CHECK_EQ_I64(test, row->oldest_us, outside_us(100));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 7400), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_OUTSIDE_LATE, 200));
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 1);
}

static void t_equal_peak_keeps_newest_day_timestamp(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 100, 1000);
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 100, &fac), EVTEST_OK);
    fac.taken_us = outside_us(82800);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 82800, &fac), EVTEST_OK);
    fac.taken_us = outside_us(691300);
    fac.bytes = 500;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 691300, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, 691300));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 773999), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 0);
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 774000), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, RESILIENCE_OVER_WELL_AGAIN));
}

static void t_sixty_five_retired_rows_reclaimed(ctest_t *test) {
    resilience_warned warned;
    evtest_event event;
    char name[16];
    CHECK(test, outside_kit_open(&test_run, NULL, 0));
    for (uint32_t index = 0; index < 65u; index++) {
        memset(&warned, 0, sizeof warned);
        (void)snprintf(name, sizeof name, "old-%u", index);
        memcpy(warned.set, name, strlen(name));
        warned.what = RESILIENCE_WARNS_OUTSIDE_LATE;
        warned.since_us = outside_us(50);
        memset(&event, 0, sizeof event);
        event.kind = RESILIENCE_WATCH_WARNED;
        event.len = sizeof warned;
        event.payload = &warned;
        event.time_us = outside_us(100 + index);
        CHECK_EQ_I64(test, evtest_kit_fold(&test_run.kit, &event), EVTEST_OK);
        CHECK_EQ_I64(test, outside_kit_tick(&test_run, 200u + index), EVTEST_OK);
        CHECK(test, outside_kit_has_over(&test_run, name, RESILIENCE_WARNS_OUTSIDE_LATE, RESILIENCE_OVER_TAKEN_OUT));
        CHECK(test, outside_kit_row(&test_run, name) == NULL);
    }
}

static void t_late_over_does_not_end_newer_warning(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 2592000)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 200, 1000);
    const outside_row *row = NULL;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 200, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, 200));
    CHECK_EQ_I64(test, fold_over_at("factory", RESILIENCE_WARNS_HISTORY_SHORT, 100, 201), EVTEST_OK);
    row = outside_kit_row(&test_run, "factory");
    CHECK(test, row->history_bad != 0);
    CHECK_EQ_I64(test, row->warned_since[5], outside_us(200));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 202), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 0);
    CHECK_EQ_I64(test, fold_over_at("factory", RESILIENCE_WARNS_HISTORY_SHORT, 200, 203), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_row(&test_run, "factory")->history_bad, 0);
    CHECK_EQ_U64(test, outside_kit_row(&test_run, "factory")->warned_mask, 0);
}

static void t_restore_late_after_equal_restore_and_recovery(ctest_t *test) {
    outside_rule rules[1] = {outside_kit_rule("factory", 7200, 691200, 0)};
    resilience_outside_seen fac = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, 50, 1000);
    fac.restored_us = outside_us(50);
    fac.equal = RESILIENCE_RESTORE_EQUAL;
    CHECK(test, outside_kit_open(&test_run, rules, 1));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 50, &fac), EVTEST_OK);
    CHECK(test, outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(50)));
    fac.taken_us = outside_us(691249);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 691249, &fac), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK(test, outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(691249)));
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 691250), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_RESTORE_LATE, 50));
    CHECK(test, !outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(691250)));
    fac.taken_us = outside_us(691260);
    fac.restored_us = outside_us(691260);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, 691260, &fac), EVTEST_OK);
    CHECK(test, outside_kit_has_over(&test_run, "factory", RESILIENCE_WARNS_RESTORE_LATE, RESILIENCE_OVER_WELL_AGAIN));
    CHECK(test, outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), outside_us(691260)));
}

CTEST_SUITE("outside",
            {"a_copy_that_stopped_is_a_warning_after_two_hours", t_a_copy_that_stopped_is_a_warning_after_two_hours},
            {"a_restore_that_is_not_equal_is_a_warning_at_once", t_a_restore_that_is_not_equal_is_a_warning_at_once},
            {"a_set_that_never_spoke_is_a_warning", t_a_set_that_never_spoke_is_a_warning},
            {"a_start_does_not_excuse_a_silent_set", t_a_start_does_not_excuse_a_silent_set},
            {"an_open_set_is_shown_and_never_good", t_an_open_set_is_shown_and_never_good},
            {"story_eight_copy_and_fail_steps", t_story_eight_copy_and_fail_steps},
            {"story_eight_smaller_and_history_steps", t_story_eight_smaller_and_history_steps},
            {"set_smaller_edge_and_expiry", t_set_smaller_edge_and_expiry},
            {"history_missing_on_good_copy_warns", t_history_missing_on_good_copy_warns},
            {"refold_gives_the_same_bytes", t_refold_gives_the_same_bytes},
            {"taken_out_set_ends_its_warnings", t_taken_out_set_ends_its_warnings},
            {"set_limit_is_thirty_two", t_set_limit_is_thirty_two},
            {"unknown_outcome_or_equal_is_never_good", t_unknown_outcome_or_equal_is_never_good},
            {"clock_rollback_and_unknown_time_are_safe", t_clock_rollback_and_unknown_time_are_safe},
            {"unknown_set_event_is_ignored", t_unknown_set_event_is_ignored},
            {"history_missing_survives_tick_at_real_time", t_history_missing_survives_tick_at_real_time},
            {"equal_none_keeps_restore_differs_open", t_equal_none_keeps_restore_differs_open},
            {"failed_zero_keeps_last_good_copy_and_smaller", t_failed_zero_keeps_last_good_copy_and_smaller},
            {"equal_peak_keeps_newest_day_timestamp", t_equal_peak_keeps_newest_day_timestamp},
            {"sixty_five_retired_rows_reclaimed", t_sixty_five_retired_rows_reclaimed},
            {"late_over_does_not_end_newer_warning", t_late_over_does_not_end_newer_warning},
            {"restore_late_after_equal_restore_and_recovery", t_restore_late_after_equal_restore_and_recovery})
