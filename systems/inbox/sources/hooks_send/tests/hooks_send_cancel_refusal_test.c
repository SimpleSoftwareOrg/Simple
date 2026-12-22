#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static bool hooks_send_cancel_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static bool hooks_send_cancel_refusal_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_cancel_refusal_finish_from_res(const hooks_send_item *item,
                                                      const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static const hooks_send_item *hooks_send_cancel_refusal_start_go(ctest_t *test, uint8_t tag,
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

static bool hooks_send_cancel_refusal_sentinel(const uint8_t *bytes, size_t count, uint8_t value) {
    for (size_t index = 0U; index < count; index++) {
        if (bytes[index] != value) return false;
    }
    return true;
}

static void t_hooks_send_cancel_refusal_cancel_reserved_nonzero(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_cancel cancel = {.reason = 1U};
    const hooks_send_item *item;
    uint32_t outputs;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x31U, 40U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    outputs = hooks_send_bench_output_count();
    memcpy(cancel.reply_id, wanted.reply_id, 16U);
    cancel.reserved[0] = 1U;
    CHECK(test, !hooks_send_bench_cancel_event(&cancel));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), outputs);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && item->state == 2U);
}

static void t_hooks_send_cancel_refusal_cancel_unknown(ctest_t *test) {
    sources_send_cancel cancel = {.reason = 1U};
    CHECK(test, hooks_send_bench_open());
    memset(cancel.reply_id, 0x51, sizeof cancel.reply_id);
    CHECK(test, hooks_send_bench_cancel_event(&cancel));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_cancel_refusal_cancel_in_flight(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_cancel cancel = {.reason = 1U};
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_cancel_refusal_start_go(test, 0x32U, 41U);
    CHECK(test, item != NULL);
    memcpy(wanted.reply_id, item->reply_id, 16U);
    memcpy(cancel.reply_id, item->reply_id, 16U);
    CHECK(test, hooks_send_bench_cancel_event(&cancel));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && item->state == 3U);
}

static void t_hooks_send_cancel_refusal_cancel_queued(ctest_t *test) {
    sources_send_wanted first;
    sources_send_wanted second;
    sources_send_ended ended;
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x33U, 42U, 10U, &first);
    hooks_send_bench_make_wanted(0x34U, 43U, 10U, &second);
    CHECK(test, hooks_send_bench_send_wanted_long(&first));
    CHECK(test, hooks_send_bench_send_wanted_long(&second));
    item = hooks_send_find_reply(hooks_send_bench_book(), second.reply_id);
    CHECK(test, item != NULL && item->state == 1U);
    CHECK(test, hooks_send_bench_send_cancel(second.reply_id, 1U));
    CHECK(test, hooks_send_cancel_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
}

static void t_hooks_send_cancel_refusal_cancel_retry_wait(ctest_t *test) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_cancel_refusal_start_go(test, 0x35U, 44U);
    CHECK(test, hooks_send_bench_answer_inline(429U, "{\"error\":{\"code\":4}}", 60U, item->go_seq));
    CHECK(test, hooks_send_cancel_refusal_last_result(&res));
    CHECK(test, hooks_send_cancel_refusal_finish_from_res(item, &res));
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, item != NULL && item->state == 4U);
    CHECK(test, hooks_send_bench_send_cancel(item->reply_id, 1U));
    CHECK(test, hooks_send_cancel_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_cancel_refusal_far_id_hash_null_output(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("fake_reply_null_out");
    CHECK(test, !hooks_send_far_id_hash(reply, NULL));
}

static void t_hooks_send_cancel_refusal_far_id_hash_null_reply(ctest_t *test) {
    uint8_t digest[SOURCES_HASH_BYTES];
    core_str_t reply = {NULL, 3};
    memset(digest, 0x5a, sizeof digest);
    CHECK(test, !hooks_send_far_id_hash(reply, digest));
    CHECK(test, hooks_send_cancel_refusal_sentinel(digest, sizeof digest, 0x5a));
}

static void t_hooks_send_cancel_refusal_far_id_hash_empty_reply(ctest_t *test) {
    uint8_t digest[SOURCES_HASH_BYTES];
    core_str_t reply = core_str_from_cstr("fake_reply_empty");
    reply.len = 0;
    memset(digest, 0x5a, sizeof digest);
    CHECK(test, !hooks_send_far_id_hash(reply, digest));
    CHECK(test, hooks_send_cancel_refusal_sentinel(digest, sizeof digest, 0x5a));
}

static void t_hooks_send_cancel_refusal_far_id_hash_over_128_reply(ctest_t *test) {
    uint8_t digest[SOURCES_HASH_BYTES];
    char long_text[129];
    core_str_t reply = {long_text, sizeof long_text};
    memset(long_text, 'a', sizeof long_text);
    memset(digest, 0x5a, sizeof digest);
    CHECK(test, !hooks_send_far_id_hash(reply, digest));
    CHECK(test, hooks_send_cancel_refusal_sentinel(digest, sizeof digest, 0x5a));
}

static void t_hooks_send_cancel_refusal_find_reply_null_arguments(ctest_t *test) {
    uint8_t reply_id[16];
    memset(reply_id, 0x61, sizeof reply_id);
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_find_reply(NULL, reply_id) == NULL);
    CHECK(test, hooks_send_find_reply(hooks_send_bench_book(), NULL) == NULL);
    CHECK(test, hooks_send_find_reply(hooks_send_bench_book(), reply_id) == NULL);
}

static void t_hooks_send_cancel_refusal_busy_pending_null_book(ctest_t *test) {
    CHECK(test, !hooks_send_busy(NULL));
    CHECK_EQ_U64(test, hooks_send_pending_count(NULL), 0);
}

CTEST_SUITE("hooks_send_cancel_refusal",
            {"cancel_reserved_nonzero", t_hooks_send_cancel_refusal_cancel_reserved_nonzero},
            {"cancel_unknown", t_hooks_send_cancel_refusal_cancel_unknown},
            {"cancel_in_flight", t_hooks_send_cancel_refusal_cancel_in_flight},
            {"cancel_queued", t_hooks_send_cancel_refusal_cancel_queued},
            {"cancel_retry_wait", t_hooks_send_cancel_refusal_cancel_retry_wait},
            {"far_id_hash_null_output", t_hooks_send_cancel_refusal_far_id_hash_null_output},
            {"far_id_hash_null_reply", t_hooks_send_cancel_refusal_far_id_hash_null_reply},
            {"far_id_hash_empty_reply", t_hooks_send_cancel_refusal_far_id_hash_empty_reply},
            {"far_id_hash_over_128_reply", t_hooks_send_cancel_refusal_far_id_hash_over_128_reply},
            {"find_reply_null_arguments", t_hooks_send_cancel_refusal_find_reply_null_arguments},
            {"busy_pending_null_book", t_hooks_send_cancel_refusal_busy_pending_null_book})
