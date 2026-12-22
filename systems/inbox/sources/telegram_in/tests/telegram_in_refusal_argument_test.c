#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static void telegram_in_refusal_argument_build(outcall_go *event, uint16_t service, uint16_t operation,
                                               const telegram_in_arg *arg) {
    memset(event, 0, sizeof *event);
    event->call = 1;
    event->service = service;
    event->operation = operation;
    event->budget_ms = TELEGRAM_IN_REQUEST_BUDGET_MS;
    event->attempt = 1;
    memcpy(event->arg, arg, sizeof *arg);
}

static void telegram_in_refusal_argument_check_no_request(ctest_t *test, const outcall_go *event) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_go(event));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
    CHECK_EQ_U64(test, telegram_in_bench_outputs(), 0);
}

static void t_telegram_in_argument_service_wrong_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 20, .timeout_s = 0};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_REVIEWS, SOURCES_OP_GET_UPDATES, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_operation_wrong_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 20, .timeout_s = 0};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_LIST_REVIEWS, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_reserved_nonzero_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 20, .timeout_s = 0};
    outcall_go event;
    arg.reserved[0] = 1;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_GET_UPDATES, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_offset_negative_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = -1, .limit = 20, .timeout_s = 0};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_GET_UPDATES, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_limit_below_min_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 0, .timeout_s = 0};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_GET_UPDATES, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_limit_above_max_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 65, .timeout_s = 0};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_GET_UPDATES, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_timeout_above_max_refused(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 20, .timeout_s = 61};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_GET_UPDATES, &arg);
    telegram_in_refusal_argument_check_no_request(test, &event);
}

static void t_telegram_in_argument_at_limits_accepted(ctest_t *test) {
    telegram_in_arg arg = {.offset = 0, .limit = 64, .timeout_s = 60};
    outcall_go event;
    telegram_in_refusal_argument_build(&event, SOURCES_SERVICE_TELEGRAM, SOURCES_OP_GET_UPDATES, &arg);
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_go(&event));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 1);
}

CTEST_SUITE("telegram_in_refusal_argument",
            {"argument_service_wrong_refused", t_telegram_in_argument_service_wrong_refused},
            {"argument_operation_wrong_refused", t_telegram_in_argument_operation_wrong_refused},
            {"argument_reserved_nonzero_refused", t_telegram_in_argument_reserved_nonzero_refused},
            {"argument_offset_negative_refused", t_telegram_in_argument_offset_negative_refused},
            {"argument_limit_below_min_refused", t_telegram_in_argument_limit_below_min_refused},
            {"argument_limit_above_max_refused", t_telegram_in_argument_limit_above_max_refused},
            {"argument_timeout_above_max_refused", t_telegram_in_argument_timeout_above_max_refused},
            {"argument_at_limits_accepted", t_telegram_in_argument_at_limits_accepted})
