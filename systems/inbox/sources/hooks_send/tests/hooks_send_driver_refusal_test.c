#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

typedef struct hooks_send_driver_refusal_case {
    uint8_t driver;
    uint8_t exchanged;
    uint8_t outcome;
    uint8_t expect_exchanged;
    uint8_t ended_outcome;
    uint8_t reason;
    uint8_t reserved[2];
} hooks_send_driver_refusal_case;

static bool hooks_send_driver_refusal_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_driver_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static const hooks_send_item *hooks_send_driver_refusal_start_go(ctest_t *test, uint8_t tag,
                                                                 uint64_t seq) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    return hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
}

static bool hooks_send_driver_refusal_finish_from_res(const hooks_send_item *item,
                                                      const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static bool hooks_send_driver_refusal_zero_hash(const uint8_t *bytes) {
    for (uint32_t index = 0U; index < SOURCES_HASH_BYTES; index++) {
        if (bytes[index] != 0U) return false;
    }
    return true;
}

static void hooks_send_driver_refusal_expect_driver(ctest_t *test,
                                                    const hooks_send_driver_refusal_case *expected) {
    const hooks_send_item *item;
    hooks_send_answer_spec spec = {0};
    outcall_result result;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_driver_refusal_start_go(test, 0x22U, 11U);
    CHECK(test, item != NULL);
    spec.driver_outcome = expected->driver;
    spec.exchanged = expected->exchanged;
    CHECK(test, hooks_send_bench_answer(&spec, item->go_seq));
    CHECK(test, hooks_send_driver_refusal_last_result(&result));
    CHECK_EQ_U64(test, result.outcome, expected->outcome);
    CHECK_EQ_U64(test, result.exchanged, expected->expect_exchanged);
    CHECK(test, hooks_send_driver_refusal_zero_hash(result.done_arg));
    CHECK(test, hooks_send_driver_refusal_finish_from_res(item, &result));
    CHECK(test, hooks_send_driver_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, expected->ended_outcome);
    CHECK_EQ_U64(test, ended.reason, expected->reason);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void hooks_send_driver_refusal_raw_case(ctest_t *test, const outcall_answered_blobs *answer,
                                               const unsigned char *tail, uint32_t tail_len) {
    const hooks_send_item *item;
    static outcall_answered_blobs event;
    outcall_result result;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_driver_refusal_start_go(test, 0x23U, 12U);
    CHECK(test, item != NULL);
    memcpy(&event, answer, sizeof event);
    event.go_seq = item->go_seq;
    CHECK(test, hooks_send_bench_answer_raw(&event, tail, tail_len));
    CHECK(test, hooks_send_driver_refusal_last_result(&result));
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK(test, hooks_send_driver_refusal_zero_hash(result.done_arg));
    CHECK(test, hooks_send_driver_refusal_finish_from_res(item, &result));
    CHECK(test, hooks_send_driver_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void hooks_send_driver_refusal_raw_rejected(ctest_t *test,
                                                   const outcall_answered_blobs *answer,
                                                   const unsigned char *tail, uint32_t tail_len) {
    const hooks_send_item *item;
    outcall_answered_blobs event;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_driver_refusal_start_go(test, 0x24U, 13U);
    CHECK(test, item != NULL);
    memcpy(&event, answer, sizeof event);
    event.go_seq = item->go_seq;
    CHECK(test, !hooks_send_bench_answer_raw(&event, tail, tail_len));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
}

static void t_hooks_send_driver_refusal_tls_presend(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 2U, .exchanged = 0U, .outcome = 2, .expect_exchanged = 0, .ended_outcome = 2, .reason = 2};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_unreachable_exchanged(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 1U, .exchanged = 1U, .outcome = 2, .expect_exchanged = 1, .ended_outcome = 3, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_tls_exchanged(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 2U, .exchanged = 1U, .outcome = 2, .expect_exchanged = 1, .ended_outcome = 3, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_no_secret(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 6U, .exchanged = 1U, .outcome = 8, .expect_exchanged = 0, .ended_outcome = 2, .reason = 3};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_bad_blob(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 10U, .exchanged = 1U, .outcome = 1, .expect_exchanged = 0, .ended_outcome = 2, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_busy(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 7U, .exchanged = 1U, .outcome = 1, .expect_exchanged = 0, .ended_outcome = 2, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_again(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 9U, .exchanged = 1U, .outcome = 9, .expect_exchanged = 1, .ended_outcome = 3, .reason = 1};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_too_large(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 4U, .exchanged = 1U, .outcome = 5, .expect_exchanged = 1, .ended_outcome = 3, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_no_room(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 8U, .exchanged = 1U, .outcome = 5, .expect_exchanged = 1, .ended_outcome = 3, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_bad_answer(ctest_t *test) {
    static const hooks_send_driver_refusal_case expected = {
        .driver = 5U, .exchanged = 1U, .outcome = 4, .expect_exchanged = 1, .ended_outcome = 3, .reason = 4};
    hooks_send_driver_refusal_expect_driver(test, &expected);
}

static void t_hooks_send_driver_refusal_body_missing_blob(ctest_t *test) {
    outcall_answered_blobs answer = {.status = 200U, .outcome = 0U, .in_blob = 1U, .exchanged = 1U};
    hooks_send_driver_refusal_raw_case(test, &answer, NULL, 0U);
}

static void t_hooks_send_driver_refusal_body_missing_tail(ctest_t *test) {
    outcall_answered_blobs answer = {.status = 200U, .outcome = 0U, .body_bytes = 1U, .exchanged = 1U};
    hooks_send_driver_refusal_raw_rejected(test, &answer, NULL, 0U);
}

static void t_hooks_send_driver_refusal_body_plain_sum_past_tail(ctest_t *test) {
    static const unsigned char tail[1] = {'x'};
    outcall_answered_blobs answer = {.status = 200U, .outcome = 0U, .body_bytes = 1U,
                                     .exchanged = 1U, .plain_bytes_1 = 2U};
    hooks_send_driver_refusal_raw_rejected(test, &answer, tail, sizeof tail);
}

static void t_hooks_send_driver_refusal_body_past_tail(ctest_t *test) {
    static const unsigned char tail[5] = {'a', 'b', 'c', 'd', 'e'};
    outcall_answered_blobs answer = {.status = 200U, .outcome = 0U, .body_bytes = 4U,
                                     .exchanged = 1U, .plain_bytes_1 = 2U};
    hooks_send_driver_refusal_raw_rejected(test, &answer, tail, sizeof tail);
}

static void t_hooks_send_driver_refusal_body_empty(ctest_t *test) {
    outcall_answered_blobs answer = {.status = 200U, .outcome = 0U, .exchanged = 1U};
    hooks_send_driver_refusal_raw_case(test, &answer, NULL, 0U);
}

CTEST_SUITE("hooks_send_driver_refusal",
            {"tls_presend", t_hooks_send_driver_refusal_tls_presend},
            {"unreachable_exchanged", t_hooks_send_driver_refusal_unreachable_exchanged},
            {"tls_exchanged", t_hooks_send_driver_refusal_tls_exchanged},
            {"no_secret", t_hooks_send_driver_refusal_no_secret},
            {"bad_blob", t_hooks_send_driver_refusal_bad_blob},
            {"busy", t_hooks_send_driver_refusal_busy},
            {"again", t_hooks_send_driver_refusal_again},
            {"too_large", t_hooks_send_driver_refusal_too_large},
            {"no_room", t_hooks_send_driver_refusal_no_room},
            {"bad_answer", t_hooks_send_driver_refusal_bad_answer},
            {"body_missing_blob", t_hooks_send_driver_refusal_body_missing_blob},
            {"body_missing_tail", t_hooks_send_driver_refusal_body_missing_tail},
            {"body_plain_sum_past_tail", t_hooks_send_driver_refusal_body_plain_sum_past_tail},
            {"body_past_tail", t_hooks_send_driver_refusal_body_past_tail},
            {"body_empty", t_hooks_send_driver_refusal_body_empty})
