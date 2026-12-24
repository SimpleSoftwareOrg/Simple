#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/guardhost/tests/guardhost.h"

enum { MINUTE_S = 60 };

static guardhost_log stored;

static evhost_rc refuse_once_a_minute(uint32_t minutes) {
    evhost_rc result = EVHOST_IDLE;
    for (uint32_t minute = 0; minute < minutes && result == EVHOST_IDLE; minute++) {
        if (!guardhost_ask_push()) return EVHOST_ARG;
        result = guardhost_seconds(MINUTE_S);
    }
    return result;
}

static bool refuse_eight_at_once(void) {
    for (uint32_t index = 0; index < GUARDHOST_REFUSAL_LIMIT; index++) {
        if (!guardhost_ask_push()) return false;
    }
    return guardhost_drain() == EVHOST_REFUSALS;
}

static void t_reported_before_the_host_stops(ctest_t *test) {
    CHECK(test, guardhost_new());
    CHECK_EQ_I64(test, refuse_once_a_minute(2), EVHOST_IDLE);
    CHECK(test, guardhost_read(&stored));
    CHECK_EQ_U64(test, stored.many, 0);
    CHECK_EQ_I64(test, refuse_once_a_minute(1), EVHOST_IDLE);
    CHECK(test, guardhost_read(&stored) && guardhost_is_open());
    CHECK_EQ_U64(test, stored.many, 1);
    CHECK_EQ_U64(test, stored.last_many.count, 3);
    CHECK_EQ_U64(test, stored.last_many.of_kind, 3);
    CHECK_EQ_U64(test, stored.last_many.system, 1);
    CHECK_EQ_U64(test, stored.last_many.kind, GUARDHOST_ASK);
    CHECK_EQ_U64(test, stored.last_many.module, GUARDHOST_REFUSER);
    CHECK_EQ_U64(test, stored.last_many.reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_U64(test, stored.last_many.emit_kind, GUARDHOST_WAKE);
    CHECK_EQ_I64(test, refuse_once_a_minute(4), EVHOST_IDLE);
    CHECK_EQ_I64(test, refuse_once_a_minute(1), EVHOST_REFUSALS);
    CHECK(test, guardhost_read(&stored) && !guardhost_is_open());
    CHECK_EQ_U64(test, stored.refused, GUARDHOST_REFUSAL_LIMIT);
    CHECK_EQ_U64(test, stored.many, 1);
    CHECK_EQ_U64(test, stored.refused_before_many, 3);
}

static void t_eight_at_once_are_reported_after_the_next_start(ctest_t *test) {
    CHECK(test, guardhost_new() && guardhost_seconds(1) == EVHOST_IDLE && refuse_eight_at_once());
    CHECK(test, guardhost_read(&stored) && !guardhost_is_open());
    CHECK_EQ_U64(test, stored.refused, GUARDHOST_REFUSAL_LIMIT);
    CHECK_EQ_U64(test, stored.many, 0);
    CHECK(test, guardhost_open() && guardhost_read(&stored));
    CHECK_EQ_U64(test, stored.started, 2);
    CHECK_EQ_U64(test, stored.many, 1);
    CHECK_EQ_U64(test, stored.many_cause, stored.start_seq);
    CHECK_EQ_U64(test, stored.last_many.count, GUARDHOST_REFUSAL_LIMIT);
    CHECK_EQ_I64(test, guardhost_seconds(5 * MINUTE_S), EVHOST_IDLE);
    CHECK(test, guardhost_read(&stored));
    CHECK_EQ_U64(test, stored.many, 1);
}

static void t_when_every_tick_is_refused_the_next_start_reports_it(ctest_t *test) {
    CHECK(test, guardhost_new() && guardhost_seconds(1) == EVHOST_IDLE);
    guardhost_refuse_ticks(true);
    CHECK_EQ_I64(test, guardhost_seconds(3 * MINUTE_S), EVHOST_REFUSALS);
    CHECK(test, guardhost_read(&stored));
    CHECK_EQ_U64(test, stored.many, 0);
    CHECK(test, guardhost_open() && guardhost_read(&stored));
    CHECK_EQ_U64(test, stored.many, 1);
    CHECK_EQ_U64(test, stored.last_many.kind, GUARDHOST_TICK);
}

static void t_the_quiet_is_stored_and_a_replay_gives_the_same_state(ctest_t *test) {
    CHECK(test, guardhost_new());
    CHECK_EQ_I64(test, refuse_once_a_minute(4), EVHOST_IDLE);
    CHECK_EQ_I64(test, guardhost_seconds(12 * MINUTE_S), EVHOST_IDLE);
    CHECK(test, guardhost_ask_push());
    CHECK_EQ_I64(test, guardhost_seconds(MINUTE_S), EVHOST_IDLE);
    CHECK(test, guardhost_read(&stored));
    CHECK_EQ_U64(test, stored.many, 1);
    CHECK_EQ_U64(test, stored.quiet, 1);
    CHECK_EQ_U64(test, guardhost_guard.counts.rows[0].total, 5);
    CHECK_EQ_U64(test, guardhost_guard.counts.episode, 1);
    CHECK(test, guardhost_replay_is_same());
}

CTEST_SUITE("guardhost",
            {"reported_before_the_host_stops", t_reported_before_the_host_stops},
            {"eight_at_once_are_reported_after_the_next_start", t_eight_at_once_are_reported_after_the_next_start},
            {"when_every_tick_is_refused_the_next_start_reports_it", t_when_every_tick_is_refused_the_next_start_reports_it},
            {"the_quiet_is_stored_and_a_replay_gives_the_same_state",
             t_the_quiet_is_stored_and_a_replay_gives_the_same_state})
