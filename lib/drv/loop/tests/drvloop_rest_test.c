#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static bool resting;
static const drv_ops *saved_ops;

static bool open_quiet(void) {
    loop_fx_reset();
    return fx_open();
}

static bool rest_take(void *self, const evhost_delivery *delivery) {
    return saved_ops->take(self, delivery);
}

static uint32_t rest_idle(const void *self) {
    return saved_ops->idle_ms(self);
}

static void rest_turn(void *self, const drv_turn *turn) {
    saved_ops->turn(self, turn);
}

static bool rest_busy(const void *self) {
    return saved_ops->busy(self);
}

static bool as_told(const void *self) {
    (void)self;
    return resting;
}

static const drv_ops rest_ops = {.take = rest_take, .idle_ms = rest_idle, .turn = rest_turn,
                                 .busy = rest_busy, .rests = as_told};

static void t_a_shut_loop_lets_no_driver_accept_until_it_is_open_again(ctest_t *test) {
    CHECK(test, open_quiet());
    drvloop_shut(&fx_loop, true);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fake_drivers[0].turns[0].accept && !fake_drivers[1].turns[0].accept);
    drvloop_shut(&fx_loop, false);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fake_drivers[0].turns[1].accept && fake_drivers[1].turns[1].accept);
}

static void t_a_loop_indoors_tells_every_driver(ctest_t *test) {
    CHECK(test, open_quiet());
    drvloop_indoors(&fx_loop, true);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fake_drivers[0].turns[0].indoors && fake_drivers[1].turns[0].indoors);
    drvloop_indoors(&fx_loop, false);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fake_drivers[0].turns[1].indoors && !fake_drivers[1].turns[1].indoors);
}

static void t_a_loop_in_a_hurry_never_waits(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, drvloop_wait_ms(&fx_loop) > 0);
    drvloop_hurry(&fx_loop, true);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 0);
    drvloop_hurry(&fx_loop, false);
    CHECK(test, drvloop_wait_ms(&fx_loop) > 0);
}

static void t_a_loop_rests_only_when_nothing_is_open(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK(test, drain_quiet(8) && drvloop_rests(&fx_loop));
    fake_drivers[1].busy = true;
    CHECK(test, drvloop_is_busy(&fx_loop));
    CHECK(test, !drvloop_rests(&fx_loop));
    fake_drivers[1].busy = false;
    CHECK(test, !drvloop_is_busy(&fx_loop) && drvloop_rests(&fx_loop));
}

static void t_an_input_that_waits_is_no_rest(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK(test, drain_quiet(8));
    CHECK_EQ_I64(test, fx_push(CALM, ACT_QUIET, 1), EVHOST_OK);
    CHECK(test, !drvloop_rests(&fx_loop));
    CHECK(test, drain_quiet(8) && drvloop_rests(&fx_loop));
}

static void t_a_driver_may_say_that_it_does_not_rest(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK(test, drain_quiet(8));
    saved_ops = fx_loop.drivers[0].ops;
    fx_loop.drivers[0].ops = &rest_ops;
    resting = false;
    CHECK(test, !drvloop_rests(&fx_loop));
    resting = true;
    CHECK(test, drvloop_rests(&fx_loop));
}

static void t_low_space_is_no_rest(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK(test, drain_quiet(8));
    fx_space_left(0);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK(test, !drvloop_rests(&fx_loop));
}

CTEST_SUITE("drvloop_rest",
            {"a_shut_loop_lets_no_driver_accept_until_it_is_open_again", t_a_shut_loop_lets_no_driver_accept_until_it_is_open_again},
            {"a_loop_indoors_tells_every_driver", t_a_loop_indoors_tells_every_driver},
            {"a_loop_in_a_hurry_never_waits", t_a_loop_in_a_hurry_never_waits},
            {"a_loop_rests_only_when_nothing_is_open", t_a_loop_rests_only_when_nothing_is_open},
            {"an_input_that_waits_is_no_rest", t_an_input_that_waits_is_no_rest},
            {"a_driver_may_say_that_it_does_not_rest", t_a_driver_may_say_that_it_does_not_rest},
            {"low_space_is_no_rest", t_low_space_is_no_rest})
