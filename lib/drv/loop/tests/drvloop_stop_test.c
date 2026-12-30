#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { WAITED = 7, SENT = 5, BAD_ACT = ACT_HIGH + 1 };

static drv_push_rc said_inside;

static bool open_waiting(bool waits) {
    loop_fx_reset();
    fx_settings.calm_waits = waits;
    said_inside = DRV_PUSHED;
    return fx_open();
}

static drv_push_rc push_bad(uint8_t driver) {
    fixture_ask ask;
    evhost_input input = fx_input(TOCK, BAD_ACT, 1, &ask);
    return drv_inlet_push(&fake_drivers[driver].inlet, &input);
}

static void push_bad_inside(void) {
    said_inside = push_bad(0);
}

static void expect_stopped(ctest_t *test) {
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_NOT_OPEN);
    CHECK_EQ_U64(test, fake_drivers[0].inlet.last_rc, EVHOST_INVALID);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
}

static void expect_after_restart(ctest_t *test, uint64_t calm_sum, uint64_t tock_sum) {
    loop_fixture_reset_states();
    CHECK(test, fx_open());
    CHECK_EQ_U64(test, fixture_calm.ask_sum, calm_sum);
    CHECK_EQ_U64(test, fixture_tock.ask_sum, tock_sum);
}

static void t_a_stop_in_a_turn_writes_the_queue_that_a_waiting_input_holds(ctest_t *test) {
    CHECK(test, open_waiting(true));
    fake_script(&fake_drivers[0], CALM, ACT_QUIET, WAITED);
    fake_script(&fake_drivers[0], TOCK, ACT_QUIET, SENT);
    fake_script(&fake_drivers[0], TOCK, BAD_ACT, 1);
    expect_stopped(test);
    CHECK_EQ_I64(test, fake_drivers[0].last_push, DRV_STOPPED);
    CHECK_EQ_U64(test, fake_drivers[1].turn_count, 0);
    expect_after_restart(test, WAITED, SENT);
}

static void t_a_stop_with_a_full_queue_writes_all_of_it(ctest_t *test) {
    uint64_t sum = 0;
    CHECK(test, open_waiting(true));
    fake_script(&fake_drivers[1], CALM, ACT_QUIET, WAITED);
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS + 1u; value++) fake_script(&fake_drivers[1], TOCK, ACT_QUIET, value);
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) sum += value;
    fake_port(&fake_drivers[1]).turn(&fake_drivers[1], &(drv_turn){.starts = 1});
    CHECK(test, drv_inlet_holding(&fake_drivers[1].inlet));
    fake_script(&fake_drivers[0], TOCK, BAD_ACT, 1);
    expect_stopped(test);
    CHECK(test, drv_inlet_holding(&fake_drivers[1].inlet));
    expect_after_restart(test, WAITED, sum);
}

static void t_a_stop_between_two_turns_is_written_by_the_next_turn(ctest_t *test) {
    uint64_t size;
    CHECK(test, open_waiting(true));
    CHECK_EQ_I64(test, fx_push(CALM, ACT_QUIET, WAITED), EVHOST_OK);
    CHECK_EQ_I64(test, fx_push(TOCK, ACT_QUIET, SENT), EVHOST_OK);
    CHECK_EQ_I64(test, push_bad(0), DRV_STOPPED);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    size = fx_file_size();
    expect_stopped(test);
    CHECK(test, fx_file_size() > size);
    CHECK_EQ_U64(test, fake_drivers[0].turn_count, 0);
    expect_after_restart(test, WAITED, SENT);
}

static void t_a_stop_delivers_what_it_writes(ctest_t *test) {
    CHECK(test, open_waiting(true));
    fake_script(&fake_drivers[0], CALM, ACT_BOTH, WAITED);
    fake_script(&fake_drivers[0], TOCK, ACT_RIGHT, SENT);
    fake_script(&fake_drivers[0], TOCK, BAD_ACT, 1);
    expect_stopped(test);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], CALM, CALM_DONE), 1);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], CALM, CALM_NOTE), 1);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], TOCK, TOCK_RIGHT), 1);
}

static void t_a_stop_where_nothing_waits_drops_the_queue_like_a_close(ctest_t *test) {
    for (uint32_t waits = 0; waits < 2; waits++) {
        uint64_t size;
        CHECK(test, open_waiting(waits == 1));
        size = fx_file_size();
        fake_script(&fake_drivers[0], TOCK, ACT_QUIET, SENT);
        fake_script(&fake_drivers[0], TOCK, BAD_ACT, 1);
        expect_stopped(test);
        CHECK_EQ_U64(test, fx_file_size(), size);
        expect_after_restart(test, 0, 0);
    }
}

static void t_a_stop_inside_a_delivery_leaves_the_host_open(ctest_t *test) {
    CHECK(test, open_waiting(true));
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, SENT);
    fake_take_hook = push_bad_inside;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_I64(test, said_inside, DRV_STOPPED);
    CHECK(test, evhost_is_open(&loop_fx_host));
    fake_take_hook = NULL;
    fake_script(&fake_drivers[1], CALM, ACT_QUIET, WAITED);
    fake_script(&fake_drivers[1], TOCK, ACT_QUIET, SENT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    evhost_close(&loop_fx_host);
    expect_after_restart(test, WAITED, 2 * SENT);
}

CTEST_SUITE("drvloop_stop",
            {"a_stop_in_a_turn_writes_the_queue_that_a_waiting_input_holds",
             t_a_stop_in_a_turn_writes_the_queue_that_a_waiting_input_holds},
            {"a_stop_with_a_full_queue_writes_all_of_it", t_a_stop_with_a_full_queue_writes_all_of_it},
            {"a_stop_between_two_turns_is_written_by_the_next_turn", t_a_stop_between_two_turns_is_written_by_the_next_turn},
            {"a_stop_delivers_what_it_writes", t_a_stop_delivers_what_it_writes},
            {"a_stop_where_nothing_waits_drops_the_queue_like_a_close",
             t_a_stop_where_nothing_waits_drops_the_queue_like_a_close},
            {"a_stop_inside_a_delivery_leaves_the_host_open", t_a_stop_inside_a_delivery_leaves_the_host_open})
