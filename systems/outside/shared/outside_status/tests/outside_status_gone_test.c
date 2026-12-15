#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 4, START_S = BENCH_NOW_S, END_S = BENCH_NOW_S + 20, RESTART_S = BENCH_NOW_S + 100 };

static outside_status_bench_result receipt_answer(uint32_t call, uint8_t status, uint32_t skipped) {
    outside_status_bench_result end = outside_status_bench_done(call, OUTCALL_OUTCOME_OK, END_S);
    end.operation = ICASH_OP_RECEIPT;
    end.answer = ICASH_ANSWER_DATA;
    end.status = status;
    end.skipped = skipped;
    return end;
}

static bool answered(uint8_t status, uint32_t skipped) {
    outside_status_bench_result end = receipt_answer(CALL, status, skipped);
    if (!outside_status_bench_reset()) return false;
    if (!outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S)) return false;
    return outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end);
}

static void t_a_receipt_voided_as_gone_is_counted_with_its_time(ctest_t *test) {
    CHECK(test, answered(MONEY_RECEIPT_VOID, 1));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.count, 1);
    CHECK_EQ_I64(test, outside_status_bench_state()->gone.last_s, END_S);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->skipped, 1);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_ok_s, END_S);
}

static void t_an_absent_receipt_answer_is_not_counted_as_gone(ctest_t *test) {
    CHECK(test, answered(0, 1));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.count, 0);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->skipped, 1);
}

static void t_a_fetched_void_receipt_is_not_counted_as_gone(ctest_t *test) {
    CHECK(test, answered(MONEY_RECEIPT_VOID, 0));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.count, 0);
}

static void t_a_gone_answer_for_a_call_not_open_is_not_counted(ctest_t *test) {
    outside_status_bench_result end = receipt_answer(CALL + 1, MONEY_RECEIPT_VOID, 1);
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.count, 0);
}

static void t_the_gone_count_survives_a_restart(ctest_t *test) {
    CHECK(test, answered(MONEY_RECEIPT_VOID, 1));
    CHECK(test, outside_status_bench_restart(RESTART_S));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.count, 1);
    CHECK_EQ_I64(test, outside_status_bench_state()->gone.last_s, END_S);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_ok_s, 0);
}

static void t_only_the_icash_line_carries_the_gone_count(ctest_t *test) {
    outside_status_line line;
    CHECK(test, answered(MONEY_RECEIPT_VOID, 1));
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_ICASH, &line));
    CHECK_EQ_U64(test, line.gone_count, 1);
    CHECK_EQ_I64(test, line.gone_last_utc, END_S);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_VIVA, &line));
    CHECK_EQ_U64(test, line.gone_count, 0);
    CHECK_EQ_I64(test, line.gone_last_utc, 0);
}

static bool given_up(uint32_t call, uint8_t flags) {
    outside_status_bench_result end = receipt_answer(call, MONEY_RECEIPT_OPEN, 1);
    end.flags = flags;
    if (!outside_status_bench_reset() || !outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S)) return false;
    return outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end);
}

static void t_a_given_up_void_is_counted_as_refused_over_restarts(ctest_t *test) {
    outside_status_line line;
    CHECK(test, given_up(CALL, ICASH_DONE_NO_SUCH) && outside_status_bench_restart(RESTART_S));
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_ICASH, &line));
    CHECK_EQ_U64(test, line.void_refused, 1);
    CHECK_EQ_U64(test, line.gone_count, 0);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_VIVA, &line));
    CHECK_EQ_U64(test, line.void_refused, 0);
}

static void t_an_open_receipt_without_the_mark_is_not_refused(ctest_t *test) {
    CHECK(test, given_up(CALL, 0));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.refused, 0);
    CHECK(test, given_up(CALL + 1, ICASH_DONE_NO_SUCH));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.refused, 0);
    CHECK(test, answered(MONEY_RECEIPT_VOID, 1));
    CHECK_EQ_U64(test, outside_status_bench_state()->gone.refused, 0);
}

CTEST_SUITE("outside_status_gone",
            {"a_receipt_voided_as_gone_is_counted_with_its_time", t_a_receipt_voided_as_gone_is_counted_with_its_time},
            {"an_absent_receipt_answer_is_not_counted_as_gone", t_an_absent_receipt_answer_is_not_counted_as_gone},
            {"a_fetched_void_receipt_is_not_counted_as_gone", t_a_fetched_void_receipt_is_not_counted_as_gone},
            {"a_gone_answer_for_a_call_not_open_is_not_counted", t_a_gone_answer_for_a_call_not_open_is_not_counted},
            {"the_gone_count_survives_a_restart", t_the_gone_count_survives_a_restart},
            {"only_the_icash_line_carries_the_gone_count", t_only_the_icash_line_carries_the_gone_count},
            {"a_given_up_void_is_counted_as_refused_over_restarts", t_a_given_up_void_is_counted_as_refused_over_restarts},
            {"an_open_receipt_without_the_mark_is_not_refused", t_an_open_receipt_without_the_mark_is_not_refused})
