#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static bool hooks_send_done_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static const hooks_send_item *hooks_send_done_refusal_start(ctest_t *test, uint8_t tag, uint64_t seq) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    return item;
}

static const hooks_send_item *hooks_send_done_refusal_start_go(ctest_t *test, uint8_t tag, uint64_t seq) {
    const hooks_send_item *item = hooks_send_done_refusal_start(test, tag, seq);
    CHECK(test, hooks_send_bench_go_for(item));
    return hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
}

static void hooks_send_done_refusal_make_done(outcall_done *event, const hooks_send_item *item,
                                              uint8_t outcome, uint8_t attempts) {
    memset(event, 0, sizeof *event);
    event->call = item->call;
    event->service = SOURCES_SERVICE_PAGE_SEND;
    event->operation = SOURCES_OP_REPLY_COMMENT;
    event->attempts = attempts;
    event->outcome = outcome;
}

static void t_hooks_send_done_refusal_done_unknown_call(ctest_t *test) {
    outcall_done done = {.call = 999U, .service = SOURCES_SERVICE_PAGE_SEND,
                         .operation = SOURCES_OP_REPLY_COMMENT, .attempts = 1U};
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_done_refusal_done_service_mismatch(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x1bU, 20U);
    hooks_send_done_refusal_make_done(&done, item, 0U, 1U);
    done.service = SOURCES_SERVICE_INSTAGRAM_SEND;
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 3U);
}

static void t_hooks_send_done_refusal_done_limited_attempts_zero(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x1cU, 21U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_LIMITED, 0U);
    done.http_status = 429U;
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_done_refusal_done_lost(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x1dU, 22U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_LOST, 1U);
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 2);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_done_refusal_done_unk_reason_lease(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    hooks_send_done_arg arg = {.unk_reason = SOURCES_SEND_UNK_LEASE};
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x1eU, 23U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_UNKNOWN, 1U);
    memcpy(done.done_arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 5);
}

static void t_hooks_send_done_refusal_done_unk_reason_range(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    hooks_send_done_arg arg = {.unk_reason = 6U};
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x1fU, 24U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_UNKNOWN, 1U);
    memcpy(done.done_arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
}

static void t_hooks_send_done_refusal_done_fail_reason_range(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    hooks_send_done_arg arg = {.fail_reason = 6U};
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x20U, 25U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_REFUSED, 1U);
    memcpy(done.done_arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
}

static void t_hooks_send_done_refusal_done_ok_without_far_id(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x21U, 26U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_OK, 1U);
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
}

static void t_hooks_send_done_refusal_done_ok_zero_far_hash(ctest_t *test) {
    const hooks_send_item *item;
    outcall_done done;
    hooks_send_done_arg arg = {.has_far_id = 1U};
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x22U, 27U);
    hooks_send_done_refusal_make_done(&done, item, OUTCALL_OUTCOME_OK, 1U);
    memcpy(done.done_arg, &arg, sizeof arg);
    CHECK(test, hooks_send_bench_done_event(&done));
    CHECK(test, hooks_send_done_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
}

static void t_hooks_send_done_refusal_answer_zero_go_seq(ctest_t *test) {
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start(test, 0x23U, 28U);
    CHECK(test, hooks_send_bench_answer_inline(200U, "{\"id\":\"fake_reply_zero_go\"}", 0U, 0U));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 2U);
}

static void t_hooks_send_done_refusal_answer_unknown_go_seq(ctest_t *test) {
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_done_refusal_start_go(test, 0x24U, 29U);
    CHECK(test, hooks_send_bench_answer_inline(200U, "{\"id\":\"fake_reply_unknown_go\"}", 0U,
                                               999U));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 3U);
}

CTEST_SUITE("hooks_send_done_refusal",
            {"done_unknown_call", t_hooks_send_done_refusal_done_unknown_call},
            {"done_service_mismatch", t_hooks_send_done_refusal_done_service_mismatch},
            {"done_limited_attempts_zero", t_hooks_send_done_refusal_done_limited_attempts_zero},
            {"done_lost", t_hooks_send_done_refusal_done_lost},
            {"done_unk_reason_lease", t_hooks_send_done_refusal_done_unk_reason_lease},
            {"done_unk_reason_range", t_hooks_send_done_refusal_done_unk_reason_range},
            {"done_fail_reason_range", t_hooks_send_done_refusal_done_fail_reason_range},
            {"done_ok_without_far_id", t_hooks_send_done_refusal_done_ok_without_far_id},
            {"done_ok_zero_far_hash", t_hooks_send_done_refusal_done_ok_zero_far_hash},
            {"answer_zero_go_seq", t_hooks_send_done_refusal_answer_zero_go_seq},
            {"answer_unknown_go_seq", t_hooks_send_done_refusal_answer_unknown_go_seq})
