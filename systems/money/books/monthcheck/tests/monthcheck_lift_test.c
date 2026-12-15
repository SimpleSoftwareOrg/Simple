#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

enum { HOUR_S = 3600, MICROS = 1000000 };

typedef struct batch_answer {
    books_answered_batch head;
    books_line_result line;
} batch_answer;

static uint8_t november[BOOKS_SUBJECT_BYTES];

static int64_t waiting_us(void) {
    return monthcheck_bench_at("2026-12-09") * MICROS;
}

static bool raised_and_waiting(void) {
    bench_month_subject(november, "2026-11-01", 0);
    return monthcheck_bench_open() && monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")) == EVTEST_OK &&
           monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november) &&
           monthcheck_bench_raises()->wake_s == HOUR_S;
}

static void t_every_lifted_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (uint16_t index = 0; index < monthcheck_bench_lift_count(); index++) {
        CHECK(test, raised_and_waiting());
        CHECK_EQ_I64(test, monthcheck_bench_lift(index, waiting_us()), EVTEST_OK);
        CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, 1);
    }
}

static void t_a_second_lifted_input_asks_nothing_more(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, monthcheck_bench_lift(0, waiting_us()), EVTEST_OK);
    for (uint16_t index = 1; index < monthcheck_bench_lift_count(); index++) {
        CHECK_EQ_I64(test, monthcheck_bench_lift(index, waiting_us()), EVTEST_OK);
        CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, 1);
    }
}

static void t_a_batch_answer_keeps_the_hourly_wake(ctest_t *test) {
    batch_answer answered;
    evtest_event event = {.kind = BOOKS_ANSWERED_BATCH, .len = sizeof answered, .payload = &answered,
                          .time_us = 0, .stored = false};
    memset(&answered, 0, sizeof answered);
    answered.head.call.ticket.caller = CALL_CALLER_PERSON;
    answered.head.call.address.system = 1;
    answered.head.call.address.slot = 1;
    answered.head.statement = 1;
    answered.head.line_count = 1;
    answered.head.outcome = BOOKS_OUTCOME_READ;
    answered.line.outcome = BOOKS_LINE_RECORDED;
    event.time_us = waiting_us();
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, monthcheck_bench_step(&event), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, HOUR_S);
}

CTEST_SUITE("monthcheck_lift",
            {"every_lifted_input_asks_a_wake_in_a_second", t_every_lifted_input_asks_a_wake_in_a_second},
            {"a_second_lifted_input_asks_nothing_more", t_a_second_lifted_input_asks_nothing_more},
            {"a_batch_answer_keeps_the_hourly_wake", t_a_batch_answer_keeps_the_hourly_wake})
