#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static const unsigned char hooks_send_expect_body[12] = {
    0x01, 0x00, 0x08, 0x00, 'm', 'e', 's', 's', 'a', 'g', 'e', '='
};

static hooks_send_book hooks_send_test_snapshot;

static core_str_t hooks_send_test_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    (void)name;
    (void)taken;
    return (core_str_t){NULL, 0};
}

static bool hooks_send_test_fill(core_str_t tpl, char *room, size_t cap, core_str_t *out_str) {
    static core_buf_t buf;
    static cred_filled filled;
    cred_source source = {.lookup = hooks_send_test_lookup, .identity = NULL};
    memset(&filled, 0, sizeof filled);
    if (!core_buf_init(&buf, room, cap)) return false;
    filled.out = &buf;
    filled.most = (uint32_t)cap;
    if (cred_fill(tpl, &source, &filled) != CRED_OK) return false;
    *out_str = core_buf_str(&buf);
    return true;
}

static const hooks_send_item *hooks_send_start_one(ctest_t *test, uint8_t tag, uint64_t seq,
                                                   sources_send_wanted *out_wanted) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK(test, hooks_send_bench_go_for(item));
    if (out_wanted != NULL) *out_wanted = wanted;
    return hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
}

static bool hooks_send_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static bool hooks_send_finish_from_res(const hooks_send_item *item, const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static void hooks_send_check_blob_meta(ctest_t *test, const hooks_send_req_parts *parts) {
    uint8_t expect_name[32];
    uint8_t expect_text[32];
    CHECK_EQ_U64(test, parts->fixed.to_blob, 1);
    CHECK_EQ_U64(test, parts->fixed.blob_count, 2);
    CHECK_EQ_U64(test, parts->fixed.blob_encoding[0], 4);
    CHECK_EQ_U64(test, parts->fixed.blob_encoding[1], 3);
    CHECK_EQ_U64(test, parts->fixed.blob_bytes[0], 10);
    CHECK_EQ_U64(test, parts->fixed.blob_bytes[1], 42);
    memset(expect_name, 0x31, 32);
    memset(expect_text, 0x51, 32);
    CHECK_EQ_MEM(test, parts->fixed.blob_hash, 32, expect_name, 32);
    CHECK_EQ_MEM(test, parts->fixed.blob_hash + 32, 32, expect_text, 32);
    CHECK_EQ_MEM(test, parts->body.ptr, parts->body.len, hooks_send_expect_body, 12);
    CHECK_EQ_U64(test, parts->fixed.blob_place[1], 12);
}

static void hooks_send_check_path(ctest_t *test, const hooks_send_req_parts *parts) {
    static char path_room[CRED_PATH_MAX];
    core_str_t prefix;
    core_str_t suffix;
    uint32_t place = parts->fixed.blob_place[0];
    CHECK(test, place > 0U && place < parts->path.len);
    CHECK(test, hooks_send_test_fill((core_str_t){parts->path.ptr, place}, path_room,
                                     sizeof path_room, &prefix));
    CHECK(test, core_str_eq(prefix, core_str_from_cstr("/v26.0/")));
    CHECK(test, hooks_send_test_fill((core_str_t){parts->path.ptr + place, parts->path.len - place},
                                     path_room, sizeof path_room, &suffix));
    CHECK(test, core_str_eq(suffix, core_str_from_cstr("/comments")));
}

static void hooks_send_check_auth_template(ctest_t *test, const hooks_send_req_parts *parts) {
    static const char secret_name[] = "FACEBOOK_PAGE_TOKEN";
    bool found = false;
    for (size_t pos = 0U; pos + sizeof secret_name - 1U <= parts->auth.len; pos++) {
        if (memcmp(parts->auth.ptr + pos, secret_name, sizeof secret_name - 1U) == 0) found = true;
    }
    CHECK(test, found);
    CHECK_EQ_I64(test, cred_check(parts->auth), CRED_OK);
}

static void t_hooks_send_request_blobs_shape_pinned(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    static hooks_send_req_parts parts;
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_start_one(test, 0x11U, 7U, NULL) != NULL);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 1);
    CHECK(test, hooks_send_bench_find_kind(SOURCES_OUTCALL_REQUEST_BLOBS, 0U, &head, &payload));
    CHECK(test, hooks_send_bench_unpack_req(payload, head.len, &parts));
    CHECK_EQ_MEM(test, parts.method.ptr, parts.method.len, "POST", 4);
    CHECK_EQ_MEM(test, parts.host.ptr, parts.host.len, "graph.facebook.com", 18);
    CHECK_EQ_MEM(test, parts.content_type.ptr, parts.content_type.len,
                 "application/x-www-form-urlencoded", 33);
    CHECK_EQ_I64(test, cred_check(parts.path), CRED_OK);
    hooks_send_check_auth_template(test, &parts);
    hooks_send_check_path(test, &parts);
    hooks_send_check_blob_meta(test, &parts);
}

static void t_hooks_send_200_ok_emits_sent_with_far_id_hash(ctest_t *test) {
    const hooks_send_item *item;
    sources_send_wanted wanted;
    outcall_result res;
    sources_send_ended ended;
    uint8_t expect_hash[32];
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_start_one(test, 0x22U, 10U, &wanted);
    CHECK(test, hooks_send_bench_answer_inline(200, "{\"id\":\"fb_reply_7001\"}", 0U, item->go_seq));
    CHECK(test, hooks_send_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, hooks_send_bench_all_outputs_lack("fb_reply_7001"));
    CHECK(test, hooks_send_finish_from_res(item, &res));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 1);
    CHECK(test, sha256_of("fb:sent:fb_reply_7001", 21, expect_hash));
    CHECK_EQ_MEM(test, ended.far_id_hash, 32, expect_hash, 32);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void hooks_send_expect_failed(ctest_t *test, uint8_t tag, uint16_t code, const char *body) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_start_one(test, tag, 20U + tag, NULL);
    CHECK(test, hooks_send_bench_answer_inline(code, body, 0U, item->go_seq));
    CHECK(test, hooks_send_last_result(&res));
    CHECK(test, hooks_send_finish_from_res(item, &res));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 1);
    CHECK_EQ_U64(test, ended.http_status, code);
    CHECK(test, hooks_send_bench_tick(HOOKS_SEND_BENCH_BASE_S + 60U));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static void t_hooks_send_refusals_fail_without_far_text(ctest_t *test) {
    static const char error_body[] = "{\"error\":{\"code\":100,\"message\":\"secret-far-text\"}}";
    uint16_t codes[5] = {400, 404, 413, 418, 422};
    for (uint32_t index = 0U; index < 5U; index++) {
        hooks_send_expect_failed(test, (uint8_t)(0x30U + index), codes[index], error_body);
        CHECK(test, hooks_send_bench_all_outputs_lack("secret-far-text"));
    }
}

static void t_hooks_send_unauthorized_fails_bad_config_without_retry(ctest_t *test) {
    static const char error_body[] = "{\"error\":{\"code\":190,\"message\":\"token expired\"}}";
    uint16_t codes[3] = {401, 403, 400};
    for (uint32_t index = 0U; index < 3U; index++) {
        const hooks_send_item *item;
        outcall_result res;
        sources_send_ended ended;
        CHECK(test, hooks_send_bench_open());
        item = hooks_send_start_one(test, (uint8_t)(0x3aU + index), 25U + index, NULL);
        CHECK(test, hooks_send_bench_answer_inline(codes[index], error_body, 0U, item->go_seq));
        CHECK(test, hooks_send_last_result(&res));
        CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
        CHECK(test, hooks_send_finish_from_res(item, &res));
        CHECK(test, hooks_send_last_ended(&ended));
        CHECK_EQ_U64(test, ended.outcome, 2);
        CHECK_EQ_U64(test, ended.reason, 3);
        CHECK(test, hooks_send_bench_tick(HOOKS_SEND_BENCH_BASE_S + 60U));
        CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
        CHECK(test, hooks_send_bench_all_outputs_lack("token expired"));
    }
}

static void hooks_send_run_429_attempt(ctest_t *test, const uint8_t reply_id[16], uint32_t attempt) {
    const hooks_send_item *item = hooks_send_find_reply(hooks_send_bench_book(), reply_id);
    outcall_result res;
    CHECK(test, item != NULL && hooks_send_bench_go_for(item));
    CHECK(test, hooks_send_bench_answer_inline(429, "{\"error\":{\"code\":4}}", 9999U, item->go_seq));
    CHECK(test, hooks_send_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, res.retry_after_s, 3600);
    CHECK(test, hooks_send_finish_from_res(item, &res));
    if (attempt < 3U) {
        CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
        CHECK(test, hooks_send_bench_tick(HOOKS_SEND_BENCH_BASE_S + attempt * 3600U));
    }
}

static void t_hooks_send_429_retries_bounded_to_3_and_clamps_wait(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_tick(HOOKS_SEND_BENCH_BASE_S));
    hooks_send_bench_make_wanted(0x44U, 30U, 12U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    for (uint32_t attempt = 1U; attempt <= 3U; attempt++) {
        hooks_send_run_429_attempt(test, wanted.reply_id, attempt);
    }
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 1);
}

static void t_hooks_send_429_without_retry_after_fails_at_once(ctest_t *test) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_start_one(test, 0x49U, 31U, NULL);
    CHECK(test, hooks_send_bench_answer_inline(429, "{\"error\":{\"code\":4}}", 0U, item->go_seq));
    CHECK(test, hooks_send_last_result(&res));
    CHECK_EQ_U64(test, res.retry_after_s, 0);
    CHECK(test, hooks_send_finish_from_res(item, &res));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 1);
}

static void hooks_send_expect_unknown_body(ctest_t *test, uint8_t tag, uint16_t status, const char *body) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_start_one(test, tag, tag, NULL);
    CHECK(test, hooks_send_bench_answer_inline(status, body, 0U, item->go_seq));
    CHECK(test, hooks_send_last_result(&res));
    CHECK(test, hooks_send_finish_from_res(item, &res));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK(test, hooks_send_bench_tick(HOOKS_SEND_BENCH_BASE_S + 60U));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
}

static void t_hooks_send_500_bad_json_and_missing_id_end_unknown(ctest_t *test) {
    hooks_send_expect_unknown_body(test, 0x51U, 500, "{\"error\":{\"code\":500}}");
    hooks_send_expect_unknown_body(test, 0x52U, 200, "{broken");
    hooks_send_expect_unknown_body(test, 0x53U, 200, "{\"comment\":\"ok\"}");
    hooks_send_expect_unknown_body(test, 0x54U, 200, "{\"id\":\"bad/id\"}");
}

static void t_hooks_send_exchanged_timeout_ends_unknown(ctest_t *test) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    hooks_send_answer_spec bad_timeout = {.status = 0, .driver_outcome = HOOKS_SEND_DRIVER_TIMEOUT,
                                          .exchanged = 1U};
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_start_one(test, 0x55U, 42U, NULL);
    CHECK(test, hooks_send_bench_answer(&bad_timeout, item->go_seq));
    CHECK(test, hooks_send_last_result(&res));
    CHECK(test, hooks_send_finish_from_res(item, &res));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 3);
}

static void t_hooks_send_presend_errors_fail_not_sent(ctest_t *test) {
    uint8_t drvs[4] = {1, 3, 6, 10};
    uint8_t expect_reasons[4] = {2, 4, 3, 4};
    for (uint32_t index = 0U; index < 4U; index++) {
        const hooks_send_item *item;
        hooks_send_answer_spec spec = {.driver_outcome = drvs[index], .exchanged = 0U};
        outcall_result res;
        sources_send_ended ended;
        CHECK(test, hooks_send_bench_open());
        item = hooks_send_start_one(test, (uint8_t)(0x60U + index), 50U + index, NULL);
        CHECK(test, hooks_send_bench_answer(&spec, item->go_seq));
        CHECK(test, hooks_send_last_result(&res));
        CHECK_EQ_U64(test, res.exchanged, 0);
        CHECK(test, hooks_send_finish_from_res(item, &res));
        CHECK(test, hooks_send_last_ended(&ended));
        CHECK_EQ_U64(test, ended.outcome, 2);
        CHECK_EQ_U64(test, ended.reason, expect_reasons[index]);
    }
}

static void t_hooks_send_cancel_and_restart_never_send_twice(ctest_t *test) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    sources_send_ended ended;
    outcall_go stale_go = {.starts = 1U, .call = 1U, .service = 5U, .operation = 6U,
                           .budget_ms = HOOKS_SEND_BUDGET_MS, .attempt = 1U};
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x71U, 60U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK(test, hooks_send_bench_send_cancel(wanted.reply_id, 1U));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && hooks_send_bench_go_for(item));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_start_one(test, 0x72U, 61U, NULL);
    CHECK(test, hooks_send_bench_started());
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 1);
    CHECK(test, hooks_send_bench_go_raw(&stale_go));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
}

static void t_hooks_send_queue_cap_16_and_refold_identical(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    for (uint8_t idx = 1U; idx <= 16U; idx++) {
        hooks_send_bench_make_wanted(idx, idx, 10U, &wanted);
        CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    }
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 16);
    CHECK(test, hooks_send_busy(hooks_send_bench_book()));
    hooks_send_bench_make_wanted(17U, 17U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    memcpy(&hooks_send_test_snapshot, hooks_send_bench_book(), sizeof hooks_send_test_snapshot);
    CHECK(test, hooks_send_bench_refold());
    CHECK_EQ_MEM(test, hooks_send_bench_book(), sizeof hooks_send_test_snapshot,
                 &hooks_send_test_snapshot, sizeof hooks_send_test_snapshot);
}

static void t_hooks_send_text_over_8192_fails_too_long_before_call(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x81U, 70U, 8193U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK(test, hooks_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 5);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static void t_hooks_send_text_8192_is_sent(ctest_t *test) {
    sources_send_wanted wanted;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x82U, 71U, 8192U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
}

static void t_hooks_send_recipient_lengths_checked_before_call(ctest_t *test) {
    uint32_t lengths[3] = {0U, 129U, 200U};
    for (uint32_t index = 0U; index < 3U; index++) {
        sources_send_wanted wanted;
        sources_send_ended ended;
        CHECK(test, hooks_send_bench_open());
        hooks_send_bench_make_wanted((uint8_t)(0x83U + index), 72U + index, 10U, &wanted);
        wanted.recipient_blob_bytes = lengths[index];
        CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
        CHECK(test, hooks_send_last_ended(&ended));
        CHECK_EQ_U64(test, ended.outcome, 2);
        CHECK_EQ_U64(test, ended.reason, 4);
        CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    }
}

static void t_hooks_send_other_channel_wanted_ignored(ctest_t *test) {
    sources_send_wanted wanted;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x91U, 80U, 10U, &wanted);
    wanted.channel = 2U;
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
}

CTEST_SUITE("hooks_send",
            {"request_blobs_shape_pinned", t_hooks_send_request_blobs_shape_pinned},
            {"200_ok_emits_sent_with_far_id_hash", t_hooks_send_200_ok_emits_sent_with_far_id_hash},
            {"refusals_fail_without_far_text", t_hooks_send_refusals_fail_without_far_text},
            {"unauthorized_fails_bad_config_without_retry",
             t_hooks_send_unauthorized_fails_bad_config_without_retry},
            {"429_retries_bounded_to_3_and_clamps_wait",
             t_hooks_send_429_retries_bounded_to_3_and_clamps_wait},
            {"429_without_retry_after_fails_at_once", t_hooks_send_429_without_retry_after_fails_at_once},
            {"500_bad_json_and_missing_id_end_unknown",
             t_hooks_send_500_bad_json_and_missing_id_end_unknown},
            {"exchanged_timeout_ends_unknown", t_hooks_send_exchanged_timeout_ends_unknown},
            {"presend_errors_fail_not_sent", t_hooks_send_presend_errors_fail_not_sent},
            {"cancel_and_restart_never_send_twice", t_hooks_send_cancel_and_restart_never_send_twice},
            {"queue_cap_16_and_refold_identical", t_hooks_send_queue_cap_16_and_refold_identical},
            {"text_over_8192_fails_too_long_before_call",
             t_hooks_send_text_over_8192_fails_too_long_before_call},
            {"text_8192_is_sent", t_hooks_send_text_8192_is_sent},
            {"recipient_lengths_checked_before_call", t_hooks_send_recipient_lengths_checked_before_call},
            {"other_channel_wanted_ignored", t_hooks_send_other_channel_wanted_ignored})
