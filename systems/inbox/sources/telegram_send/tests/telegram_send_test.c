#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_bench.h"

static telegram_send_book tg_send_snapshot;

static const telegram_send_item *tg_send_start_one(ctest_t *test, uint8_t tag, uint64_t seq) {
    sources_send_wanted wanted;
    const telegram_send_item *item;
    telegram_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK(test, telegram_send_bench_go_for(item));
    return telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
}

static bool tg_send_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool tg_send_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static bool tg_send_finish_from_res(const telegram_send_item *item, const outcall_result *res) {
    telegram_send_done_arg done_arg;
    telegram_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                    .status = res->http_status, .outcome = res->outcome,
                                    .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return telegram_send_bench_done(&spec);
}

static void tg_send_check_blob_meta(ctest_t *test, const telegram_send_req_parts *parts) {
    uint8_t expect_chat[32];
    uint8_t expect_text[32];
    CHECK_EQ_U64(test, parts->fixed.to_blob, 1);
    CHECK_EQ_U64(test, parts->fixed.blob_count, 2);
    CHECK_EQ_U64(test, parts->fixed.blob_encoding[0], 1);
    CHECK_EQ_U64(test, parts->fixed.blob_encoding[1], 1);
    CHECK_EQ_U64(test, parts->fixed.blob_bytes[0], 11);
    CHECK_EQ_U64(test, parts->fixed.blob_bytes[1], 42);
    memset(expect_chat, 0x31, 32);
    memset(expect_text, 0x51, 32);
    CHECK_EQ_MEM(test, parts->fixed.blob_hash, 32, expect_chat, 32);
    CHECK_EQ_MEM(test, parts->fixed.blob_hash + 32, 32, expect_text, 32);
    CHECK_EQ_MEM(test, parts->body.ptr, parts->body.len,
                 "\x01\x00\x0c\x00{\"chat_id\":\"\x01\x00\x0a\x00\",\"text\":\"\x01\x00\x02\x00\"}", 36);
    CHECK_EQ_U64(test, parts->fixed.blob_place[0], 16);
    CHECK_EQ_U64(test, parts->fixed.blob_place[1], 30);
}

static void t_tg_send_request_blobs_shape_pinned(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    telegram_send_req_parts parts;
    CHECK(test, telegram_send_bench_open());
    CHECK(test, tg_send_start_one(test, 0x11U, 7U) != NULL);
    CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 1);
    CHECK(test, telegram_send_bench_find_kind(SOURCES_OUTCALL_REQUEST_BLOBS, 0U, &head, &payload));
    CHECK(test, telegram_send_bench_unpack_req(payload, head.len, &parts));
    CHECK_EQ_MEM(test, parts.method.ptr, parts.method.len, "POST", 4);
    CHECK_EQ_MEM(test, parts.host.ptr, parts.host.len, "api.telegram.org", 16);
    CHECK_EQ_MEM(test, parts.content_type.ptr, parts.content_type.len, "application/json", 16);
    CHECK(test, telegram_send_bench_all_outputs_lack("parse_mode"));
    CHECK(test, telegram_send_bench_all_outputs_lack("FAKE_SECRET"));
    tg_send_check_blob_meta(test, &parts);
}

static void t_tg_send_200_ok_emits_sent_with_far_id_hash(ctest_t *test) {
    const telegram_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    uint8_t expect_hash[32];
    CHECK(test, telegram_send_bench_open());
    item = tg_send_start_one(test, 0x22U, 10U);
    CHECK(test, telegram_send_bench_answer_inline(
                    200, "{\"ok\":true,\"result\":{\"message_id\":987654,\"text\":\"echoed\"}}", 0U, item->go_seq));
    CHECK(test, tg_send_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, telegram_send_bench_all_outputs_lack("987654"));
    CHECK(test, telegram_send_bench_all_outputs_lack("echoed"));
    CHECK(test, tg_send_finish_from_res(item, &res));
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 1);
    CHECK(test, sha256_of("tg:sent:987654", 14, expect_hash));
    CHECK_EQ_MEM(test, ended.far_id_hash, 32, expect_hash, 32);
    CHECK_EQ_U64(test, telegram_send_pending_count(telegram_send_bench_book()), 0);
}

static void t_tg_send_refusals_fail_without_far_text(ctest_t *test) {
    uint16_t codes[4] = {400, 401, 403, 413};
    uint8_t reasons[4] = {1, 3, 3, 1};
    for (uint32_t index = 0U; index < 4U; index++) {
        const telegram_send_item *item;
        outcall_result res;
        sources_send_ended ended;
        CHECK(test, telegram_send_bench_open());
        item = tg_send_start_one(test, (uint8_t)(0x30U + index), 20U + index);
        CHECK(test, telegram_send_bench_answer_inline(
                        codes[index], "{\"ok\":false,\"description\":\"secret-far-text\"}", 0U, item->go_seq));
        CHECK(test, tg_send_last_result(&res));
        CHECK(test, telegram_send_bench_all_outputs_lack("secret-far-text"));
        CHECK(test, tg_send_finish_from_res(item, &res));
        CHECK(test, tg_send_last_ended(&ended));
        CHECK_EQ_U64(test, ended.outcome, 2);
        CHECK_EQ_U64(test, ended.reason, reasons[index]);
        CHECK_EQ_U64(test, ended.http_status, codes[index]);
    }
}

static void tg_send_run_429_attempt(ctest_t *test, const uint8_t reply_id[16], uint32_t attempt) {
    const telegram_send_item *item = telegram_send_find_reply(telegram_send_bench_book(), reply_id);
    outcall_result res;
    CHECK(test, item != NULL && telegram_send_bench_go_for(item));
    CHECK(test, telegram_send_bench_answer_inline(
                    429, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":9999}}",
                    0U, item->go_seq));
    CHECK(test, tg_send_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, res.retry_after_s, 3600);
    CHECK(test, tg_send_finish_from_res(item, &res));
    if (attempt < 3U) {
        CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
        CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S + attempt * 3600U));
    }
}

static void t_tg_send_429_retries_bounded_to_3_and_clamps_wait(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    CHECK(test, telegram_send_bench_open());
    CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    telegram_send_bench_make_wanted(0x44U, 30U, 12U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    for (uint32_t attempt = 1U; attempt <= 3U; attempt++) tg_send_run_429_attempt(test, wanted.reply_id, attempt);
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 1);
}

static void t_tg_send_429_without_retry_after_fails_at_once(ctest_t *test) {
    const telegram_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, telegram_send_bench_open());
    item = tg_send_start_one(test, 0x49U, 31U);
    CHECK(test, telegram_send_bench_answer_inline(429, "{\"ok\":false,\"error_code\":429}", 0U, item->go_seq));
    CHECK(test, tg_send_last_result(&res));
    CHECK_EQ_U64(test, res.retry_after_s, 0);
    CHECK(test, tg_send_finish_from_res(item, &res));
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 1);
}

static void tg_send_expect_unknown_body(ctest_t *test, uint8_t tag, uint16_t status, const char *body) {
    const telegram_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, telegram_send_bench_open());
    item = tg_send_start_one(test, tag, tag);
    CHECK(test, telegram_send_bench_answer_inline(status, body, 0U, item->go_seq));
    CHECK(test, tg_send_last_result(&res));
    CHECK(test, tg_send_finish_from_res(item, &res));
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
}

static void t_tg_send_500_and_bad_json_end_unknown(ctest_t *test) {
    tg_send_expect_unknown_body(test, 0x51U, 500, "{\"ok\":false,\"error_code\":500}");
    tg_send_expect_unknown_body(test, 0x52U, 200, "{broken");
}

static void t_tg_send_exchanged_timeout_ends_unknown(ctest_t *test) {
    const telegram_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    telegram_send_answer_spec bad_timeout = {.status = 0, .driver_outcome = 3, .exchanged = 1U};
    CHECK(test, telegram_send_bench_open());
    item = tg_send_start_one(test, 0x53U, 42U);
    CHECK(test, telegram_send_bench_answer(&bad_timeout, item->go_seq));
    CHECK(test, tg_send_last_result(&res));
    CHECK(test, tg_send_finish_from_res(item, &res));
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 3);
}

static void t_tg_send_presend_errors_fail_not_sent(ctest_t *test) {
    uint8_t drvs[4] = {1, 3, 6, 10};
    uint8_t expect_reasons[4] = {2, 4, 3, 4};
    for (uint32_t index = 0U; index < 4U; index++) {
        const telegram_send_item *item;
        telegram_send_answer_spec spec = {.driver_outcome = drvs[index], .exchanged = 0U};
        outcall_result res;
        sources_send_ended ended;
        CHECK(test, telegram_send_bench_open());
        item = tg_send_start_one(test, (uint8_t)(0x60U + index), 50U + index);
        CHECK(test, telegram_send_bench_answer(&spec, item->go_seq));
        CHECK(test, tg_send_last_result(&res));
        CHECK_EQ_U64(test, res.exchanged, 0);
        CHECK(test, tg_send_finish_from_res(item, &res));
        CHECK(test, tg_send_last_ended(&ended));
        CHECK_EQ_U64(test, ended.outcome, 2);
        CHECK_EQ_U64(test, ended.reason, expect_reasons[index]);
    }
}

static void t_tg_send_cancel_and_restart_never_send_twice(ctest_t *test) {
    sources_send_wanted wanted;
    const telegram_send_item *item;
    sources_send_ended ended;
    outcall_go stale_go = {.starts = 1U, .call = 1U, .service = 3U, .operation = 4U,
                           .budget_ms = TELEGRAM_SEND_BUDGET_MS, .attempt = 1U};
    CHECK(test, telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x71U, 60U, 10U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, telegram_send_bench_send_cancel(wanted.reply_id, 1U));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && telegram_send_bench_go_for(item));
    CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK(test, telegram_send_bench_open());
    item = tg_send_start_one(test, 0x72U, 61U);
    CHECK(test, telegram_send_bench_started());
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 1);
    CHECK(test, telegram_send_bench_go_raw(&stale_go));
    CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, telegram_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
}

static void t_tg_send_queue_cap_16_and_refold_identical(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    CHECK(test, telegram_send_bench_open());
    for (uint8_t idx = 1U; idx <= 16U; idx++) {
        telegram_send_bench_make_wanted(idx, idx, 10U, &wanted);
        CHECK(test, telegram_send_bench_send_wanted(&wanted));
    }
    CHECK_EQ_U64(test, telegram_send_pending_count(telegram_send_bench_book()), 16);
    CHECK(test, telegram_send_busy(telegram_send_bench_book()));
    telegram_send_bench_make_wanted(17U, 17U, 10U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, tg_send_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    memcpy(&tg_send_snapshot, telegram_send_bench_book(), sizeof tg_send_snapshot);
    CHECK(test, telegram_send_bench_refold());
    CHECK_EQ_MEM(test, telegram_send_bench_book(), sizeof tg_send_snapshot,
                 &tg_send_snapshot, sizeof tg_send_snapshot);
}

CTEST_SUITE("telegram_send",
            {"request_blobs_shape_pinned", t_tg_send_request_blobs_shape_pinned},
            {"200_ok_emits_sent_with_far_id_hash", t_tg_send_200_ok_emits_sent_with_far_id_hash},
            {"refusals_fail_without_far_text", t_tg_send_refusals_fail_without_far_text},
            {"429_retries_bounded_to_3_and_clamps_wait", t_tg_send_429_retries_bounded_to_3_and_clamps_wait},
            {"429_without_retry_after_fails_at_once", t_tg_send_429_without_retry_after_fails_at_once},
            {"500_and_bad_json_end_unknown", t_tg_send_500_and_bad_json_end_unknown},
            {"exchanged_timeout_ends_unknown", t_tg_send_exchanged_timeout_ends_unknown},
            {"presend_errors_fail_not_sent", t_tg_send_presend_errors_fail_not_sent},
            {"cancel_and_restart_never_send_twice", t_tg_send_cancel_and_restart_never_send_twice},
            {"queue_cap_16_and_refold_identical", t_tg_send_queue_cap_16_and_refold_identical})
