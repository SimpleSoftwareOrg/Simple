#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static bool hooks_send_event_refusal_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static const hooks_send_item *hooks_send_event_refusal_start(ctest_t *test, uint8_t tag, uint64_t seq) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    return item;
}

static uint16_t hooks_send_event_refusal_service(uint16_t operation) {
    if (operation == SOURCES_OP_REPLY_COMMENT || operation == SOURCES_OP_REPLY_MESSAGE) {
        return SOURCES_SERVICE_PAGE_SEND;
    }
    return SOURCES_SERVICE_INSTAGRAM_SEND;
}

static void hooks_send_event_refusal_make_go(outcall_go *event, const hooks_send_item *item,
                                             uint64_t send_seq) {
    hooks_send_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.send_seq = send_seq;
    memcpy(arg.reply_id, item->reply_id, 16U);
    memset(event, 0, sizeof *event);
    event->starts = 1U;
    event->call = item->call;
    event->service = hooks_send_event_refusal_service(item->operation);
    event->operation = item->operation;
    event->budget_ms = HOOKS_SEND_BUDGET_MS;
    event->attempt = item->attempts;
    memcpy(event->arg, &arg, sizeof arg);
}

static void hooks_send_event_refusal_make_want(outcall_want *event, const hooks_send_item *item,
                                               uint64_t send_seq, uint32_t call) {
    hooks_send_arg arg;
    memset(event, 0, sizeof *event);
    event->call = call;
    event->service = SOURCES_SERVICE_PAGE_SEND;
    event->operation = SOURCES_OP_REPLY_COMMENT;
    event->budget_ms = HOOKS_SEND_BUDGET_MS;
    event->attempts_max = 1U;
    memset(&arg, 0, sizeof arg);
    arg.send_seq = send_seq;
    memcpy(arg.reply_id, item->reply_id, 16U);
    memcpy(event->arg, &arg, sizeof arg);
}

static void hooks_send_event_refusal_check_refused_go(ctest_t *test) {
    outcall_result res;
    hooks_send_done_arg arg;
    CHECK(test, hooks_send_event_refusal_last_result(&res));
    memcpy(&arg, res.done_arg, sizeof arg);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, arg.fail_reason, 4);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static void t_hooks_send_event_refusal_go_invalid_operation(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x11U, 10U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    event.operation = 0U;
    CHECK(test, hooks_send_bench_go_raw(&event));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->go_seq == 0U);
}

static void t_hooks_send_event_refusal_go_service_mismatch(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x12U, 11U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    event.service = SOURCES_SERVICE_INSTAGRAM_SEND;
    CHECK(test, hooks_send_bench_go_raw(&event));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->go_seq == 0U);
}

static void t_hooks_send_event_refusal_go_call_zero(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x13U, 12U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    event.call = 0U;
    CHECK(test, hooks_send_bench_go_raw(&event));
    hooks_send_event_refusal_check_refused_go(test);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->go_seq == 0U);
}

static void t_hooks_send_event_refusal_go_call_unknown(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x14U, 13U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    event.call = 999U;
    CHECK(test, hooks_send_bench_go_raw(&event));
    hooks_send_event_refusal_check_refused_go(test);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->go_seq == 0U);
}

static void t_hooks_send_event_refusal_go_operation_mismatch(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x15U, 14U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    event.operation = SOURCES_OP_REPLY_MESSAGE;
    CHECK(test, hooks_send_bench_go_raw(&event));
    hooks_send_event_refusal_check_refused_go(test);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->go_seq == 0U);
}

static void t_hooks_send_event_refusal_go_arg_reserved_state_in_flight(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    hooks_send_arg arg;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x16U, 15U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    memcpy(&arg, event.arg, sizeof arg);
    arg.reserved[0] = 1U;
    memcpy(event.arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_go_raw(&event));
    hooks_send_event_refusal_check_refused_go(test);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 3U && item->has_go == 1U);
}

static void t_hooks_send_event_refusal_go_send_seq_mismatch_state_in_flight(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x17U, 16U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq + 1U);
    CHECK(test, hooks_send_bench_go_raw(&event));
    hooks_send_event_refusal_check_refused_go(test);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 3U && item->has_go == 1U);
}

static void t_hooks_send_event_refusal_go_reply_id_mismatch_state_in_flight(ctest_t *test) {
    const hooks_send_item *item;
    outcall_go event;
    hooks_send_arg arg;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x18U, 17U);
    hooks_send_event_refusal_make_go(&event, item, item->send_seq);
    memcpy(&arg, event.arg, sizeof arg);
    memset(arg.reply_id, 0x71, sizeof arg.reply_id);
    memcpy(event.arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_go_raw(&event));
    hooks_send_event_refusal_check_refused_go(test);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 3U && item->has_go == 1U);
}

static void t_hooks_send_event_refusal_page_window_closed_marks_in_flight(ctest_t *test) {
    sources_send_wanted_page wanted;
    const hooks_send_item *item;
    outcall_result res;
    int64_t closed_us = ((int64_t)HOOKS_SEND_BENCH_BASE_S + 3600LL) * 1000000LL;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_page_wanted(0x19U, 18U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && hooks_send_bench_go_for_at(item, closed_us));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && item->state == 3U && item->has_go == 1U);
    CHECK(test, hooks_send_bench_answer_inline(200U, "{\"message_id\":\"m_window_fake\"}", 0U,
                                               item->go_seq));
    CHECK(test, hooks_send_event_refusal_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, 0);
}

static void t_hooks_send_event_refusal_want_route_invalid(ctest_t *test) {
    outcall_want want = {.call = 1U, .service = SOURCES_SERVICE_PAGE_SEND, .operation = 0U,
                         .budget_ms = HOOKS_SEND_BUDGET_MS, .attempts_max = 1U};
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_event_refusal_want_service_mismatch(ctest_t *test) {
    outcall_want want = {.call = 1U, .service = SOURCES_SERVICE_INSTAGRAM_SEND,
                         .operation = SOURCES_OP_REPLY_COMMENT,
                         .budget_ms = HOOKS_SEND_BUDGET_MS, .attempts_max = 1U};
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_event_refusal_want_unknown_reply(ctest_t *test) {
    hooks_send_arg arg = {.send_seq = 1U};
    outcall_want want = {.call = 1U, .service = SOURCES_SERVICE_PAGE_SEND,
                         .operation = SOURCES_OP_REPLY_COMMENT,
                         .budget_ms = HOOKS_SEND_BUDGET_MS, .attempts_max = 1U};
    memset(arg.reply_id, 0x55, sizeof arg.reply_id);
    memcpy(want.arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_event_refusal_want_operation_mismatch(ctest_t *test) {
    const hooks_send_item *item;
    hooks_send_arg arg;
    outcall_want want = {.call = 77U, .service = SOURCES_SERVICE_PAGE_SEND,
                         .operation = SOURCES_OP_REPLY_MESSAGE,
                         .budget_ms = HOOKS_SEND_BUDGET_MS, .attempts_max = 1U};
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x1aU, 19U);
    memset(&arg, 0, sizeof arg);
    arg.send_seq = item->send_seq;
    memcpy(arg.reply_id, item->reply_id, 16U);
    memcpy(want.arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->call == 1U);
}

static void t_hooks_send_event_refusal_want_send_seq_mismatch_accepted(ctest_t *test) {
    const hooks_send_item *item;
    outcall_want want;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x25U, 30U);
    hooks_send_event_refusal_make_want(&want, item, item->send_seq + 1U, 9U);
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->call == 9U && item->attempts == 2U);
}

static void t_hooks_send_event_refusal_want_arg_reserved_accepted(ctest_t *test) {
    const hooks_send_item *item;
    outcall_want want;
    hooks_send_arg arg;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x26U, 31U);
    hooks_send_event_refusal_make_want(&want, item, item->send_seq, 8U);
    memcpy(&arg, want.arg, sizeof arg);
    arg.reserved[0] = 1U;
    memcpy(want.arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->call == 8U && item->attempts == 2U);
}

static void t_hooks_send_event_refusal_want_call_zero_accepted(ctest_t *test) {
    const hooks_send_item *item;
    outcall_want want;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_event_refusal_start(test, 0x27U, 32U);
    hooks_send_event_refusal_make_want(&want, item, item->send_seq, 0U);
    CHECK(test, hooks_send_bench_want_event(&want));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U && item->call == 0U && item->attempts == 2U);
}

CTEST_SUITE("hooks_send_event_refusal",
            {"go_invalid_operation", t_hooks_send_event_refusal_go_invalid_operation},
            {"go_service_mismatch", t_hooks_send_event_refusal_go_service_mismatch},
            {"go_call_zero", t_hooks_send_event_refusal_go_call_zero},
            {"go_call_unknown", t_hooks_send_event_refusal_go_call_unknown},
            {"go_operation_mismatch", t_hooks_send_event_refusal_go_operation_mismatch},
            {"go_arg_reserved_state_in_flight",
             t_hooks_send_event_refusal_go_arg_reserved_state_in_flight},
            {"go_send_seq_mismatch_state_in_flight",
             t_hooks_send_event_refusal_go_send_seq_mismatch_state_in_flight},
            {"go_reply_id_mismatch_state_in_flight",
             t_hooks_send_event_refusal_go_reply_id_mismatch_state_in_flight},
            {"page_window_closed_marks_in_flight",
             t_hooks_send_event_refusal_page_window_closed_marks_in_flight},
            {"want_route_invalid", t_hooks_send_event_refusal_want_route_invalid},
            {"want_service_mismatch", t_hooks_send_event_refusal_want_service_mismatch},
            {"want_unknown_reply", t_hooks_send_event_refusal_want_unknown_reply},
            {"want_operation_mismatch", t_hooks_send_event_refusal_want_operation_mismatch},
            {"want_send_seq_mismatch_accepted",
             t_hooks_send_event_refusal_want_send_seq_mismatch_accepted},
            {"want_arg_reserved_accepted", t_hooks_send_event_refusal_want_arg_reserved_accepted},
            {"want_call_zero_accepted", t_hooks_send_event_refusal_want_call_zero_accepted})
