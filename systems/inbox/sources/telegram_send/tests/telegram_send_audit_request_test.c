#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static void telegram_send_audit_request_case(ctest_t *test, const sources_send_wanted *wanted,
                                             uint32_t chat_bytes, uint32_t text_bytes) {
    const telegram_send_item *item;
    telegram_send_req_parts parts;
    CHECK(test, telegram_send_bench_open());
    CHECK(test, telegram_send_bench_send_wanted(wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted->reply_id);
    CHECK(test, item != NULL);
    CHECK(test, (item->recipient_blob_bytes == chat_bytes) & (item->text_bytes == text_bytes));
    CHECK(test, telegram_send_bench_go_for(item));
    CHECK(test, (telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS) == 1U) &
               (telegram_send_bench_count_kind(SOURCES_OUTCALL_RESULT) == 0U));
    CHECK(test, telegram_send_audit_find_request(&parts));
    CHECK(test, (parts.fixed.blob_bytes[0] == chat_bytes) & (parts.fixed.blob_bytes[1] == text_bytes));
}

static void telegram_send_audit_go_event_for(const telegram_send_item *item, outcall_go *out_go) {
    telegram_send_arg arg = {.send_seq = item->send_seq};
    memset(out_go, 0, sizeof *out_go);
    out_go->starts = 1U;
    out_go->call = item->call;
    out_go->service = SOURCES_SERVICE_TELEGRAM_SEND;
    out_go->operation = SOURCES_OP_SEND_MESSAGE;
    out_go->budget_ms = TELEGRAM_SEND_BUDGET_MS;
    out_go->attempt = item->attempts;
    memcpy(arg.reply_id, item->reply_id, 16U);
    memcpy(out_go->arg, &arg, sizeof arg);
}

static void telegram_send_audit_expect_go_refused_result(ctest_t *test, const outcall_go *go_event) {
    outcall_result result;
    telegram_send_done_arg done_arg;
    CHECK(test, telegram_send_bench_go_raw(go_event));
    CHECK(test, telegram_send_audit_last_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK(test, (result.outcome == 1U) & (result.exchanged == 0U) & (done_arg.fail_reason == 4U) &
               (done_arg.has_far_id == 0U) & (telegram_send_audit_output_count() == 1U) &
               (telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS) == 0U));
}

static void telegram_send_audit_expect_go_refused(ctest_t *test, const outcall_go *go_event) {
    telegram_send_audit_mark_state();
    telegram_send_audit_expect_go_refused_result(test, go_event);
    CHECK(test, telegram_send_audit_state_unchanged());
}

static void telegram_send_audit_go_ignored_case(ctest_t *test, uint16_t service, uint16_t operation) {
    telegram_send_item item;
    outcall_go go_event;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    go_event.service = service;
    go_event.operation = operation;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_bench_go_raw(&go_event));
    CHECK(test, (telegram_send_audit_output_count() == 0U) &
               (telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS) == 0U) &
               telegram_send_audit_state_unchanged());
}

static void telegram_send_audit_fill_queue(ctest_t *test) {
    sources_send_wanted wanted;
    CHECK(test, telegram_send_bench_open());
    for (uint32_t index = 1U; index <= 16U; index++) {
        telegram_send_bench_make_wanted((uint8_t)index, index, 10U, &wanted);
        CHECK(test, telegram_send_bench_send_wanted(&wanted));
    }
}

static void telegram_send_audit_make_boundary(uint8_t tag, uint32_t chat_bytes, uint32_t text_bytes,
                                              sources_send_wanted *out_wanted) {
    telegram_send_bench_make_wanted(tag, 11U, text_bytes, out_wanted);
    out_wanted->recipient_blob_bytes = chat_bytes;
}

static void t_tg_send_audit_chat_id_blob_0_request_build_refused(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x31U, 0U, 42U, &wanted);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_chat_id_blob_1_request_build_accepted(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x32U, 1U, 42U, &wanted);
    telegram_send_audit_request_case(test, &wanted, 1U, 42U);
}

static void t_tg_send_audit_chat_id_blob_20_request_build_accepted(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x33U, 20U, 42U, &wanted);
    telegram_send_audit_request_case(test, &wanted, 20U, 42U);
}

static void t_tg_send_audit_chat_id_blob_21_request_build_refused(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x34U, 21U, 42U, &wanted);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_text_blob_0_request_build_refused(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x35U, 11U, 0U, &wanted);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_text_blob_1_request_build_accepted(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x36U, 11U, 1U, &wanted);
    telegram_send_audit_request_case(test, &wanted, 11U, 1U);
}

static void t_tg_send_audit_text_blob_8192_request_build_accepted(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x37U, 11U, 8192U, &wanted);
    telegram_send_audit_request_case(test, &wanted, 11U, 8192U);
}

static void t_tg_send_audit_text_blob_8193_request_build_refused(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x38U, 11U, 8193U, &wanted);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 5U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_wanted_send_seq_zero_dropped(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x39U, 11U, 42U, &wanted);
    wanted.send_seq = 0U;
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_wanted_reserved_nonzero_rejected(ctest_t *test) {
    sources_send_wanted wanted;
    CHECK(test, telegram_send_bench_open());
    telegram_send_audit_make_boundary(0x3AU, 11U, 42U, &wanted);
    wanted.reserved[0] = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, !telegram_send_bench_send_wanted(&wanted));
    CHECK(test, (telegram_send_audit_output_count() == 0U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U) &
               telegram_send_audit_state_unchanged());
}

static void t_tg_send_audit_wanted_reply_id_zero_dropped(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x3BU, 11U, 42U, &wanted);
    memset(wanted.reply_id, 0, sizeof wanted.reply_id);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_wanted_recipient_hash_zero_dropped(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x3CU, 11U, 42U, &wanted);
    memset(wanted.recipient_blob_hash, 0, sizeof wanted.recipient_blob_hash);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_wanted_text_hash_zero_dropped(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_make_boundary(0x3DU, 11U, 42U, &wanted);
    memset(wanted.text_hash, 0, sizeof wanted.text_hash);
    CHECK(test, telegram_send_audit_expect_wanted_refused(&wanted, 4U));
    CHECK(test, telegram_send_audit_expect_dropped_go_refused(&wanted));
}

static void t_tg_send_audit_queue_accepts_16_items(ctest_t *test) {
    const telegram_send_book *book;
    telegram_send_audit_fill_queue(test);
    book = telegram_send_bench_book();
    CHECK(test, (telegram_send_pending_count(book) == 16U) & telegram_send_busy(book));
    CHECK(test, telegram_send_find_reply(book, (const uint8_t[16]){1, 1, 1, 1, 1, 1, 1, 1,
                                                                  1, 1, 1, 1, 1, 1, 1, 1}) != NULL);
    CHECK(test, telegram_send_find_reply(book, (const uint8_t[16]){16, 16, 16, 16, 16, 16, 16, 16,
                                                                  16, 16, 16, 16, 16, 16, 16, 16}) != NULL);
}

static void t_tg_send_audit_queue_17th_refused_failed_not_sent(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    const telegram_send_book *book;
    telegram_send_audit_fill_queue(test);
    telegram_send_bench_make_wanted(17U, 17U, 10U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, telegram_send_audit_last_ended(&ended));
    book = telegram_send_bench_book();
    CHECK(test, (ended.outcome == 2U) & (ended.reason == 4U) & (ended.http_status == 0U) &
               (memcmp(ended.reply_id, wanted.reply_id, 16U) == 0));
    CHECK(test, (telegram_send_audit_output_count() == 1U) & (telegram_send_pending_count(book) == 16U) &
               (telegram_send_find_reply(book, wanted.reply_id) == NULL) & (book->failed_count == 1U));
    CHECK(test, telegram_send_bench_refold());
    CHECK(test, (telegram_send_pending_count(telegram_send_bench_book()) == 16U) &
               (telegram_send_bench_book()->failed_count == 1U));
}

static void t_tg_send_audit_fold_17th_wanted_dropped_silently(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_audit_fill_queue(test);
    telegram_send_bench_make_wanted(17U, 17U, 10U, &wanted);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_fold(SOURCES_SEND_WANTED, &wanted, sizeof wanted, true));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}

static void t_tg_send_audit_go_wrong_service_ignored(ctest_t *test) {
    telegram_send_audit_go_ignored_case(test, 1U, SOURCES_OP_SEND_MESSAGE);
}

static void t_tg_send_audit_go_wrong_operation_ignored(ctest_t *test) {
    telegram_send_audit_go_ignored_case(test, SOURCES_SERVICE_TELEGRAM_SEND, 1U);
}

static void t_tg_send_audit_go_zero_call_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    go_event.call = 0U;
    telegram_send_audit_expect_go_refused(test, &go_event);
}

static void t_tg_send_audit_go_unknown_call_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    go_event.call = item.call + 1U;
    telegram_send_audit_expect_go_refused(test, &go_event);
}

static void t_tg_send_audit_go_reserved_nonzero_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    telegram_send_arg arg;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    memcpy(&arg, go_event.arg, sizeof arg);
    arg.reserved[0] = 1U;
    memcpy(go_event.arg, &arg, sizeof arg);
    telegram_send_audit_expect_go_refused(test, &go_event);
}

static void t_tg_send_audit_go_send_seq_mismatch_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    telegram_send_arg arg;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    memcpy(&arg, go_event.arg, sizeof arg);
    arg.send_seq = item.send_seq + 1U;
    memcpy(go_event.arg, &arg, sizeof arg);
    telegram_send_audit_expect_go_refused(test, &go_event);
}

static void t_tg_send_audit_go_reply_id_mismatch_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    telegram_send_arg arg;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    memcpy(&arg, go_event.arg, sizeof arg);
    arg.reply_id[0] = 0x99U;
    memcpy(go_event.arg, &arg, sizeof arg);
    telegram_send_audit_expect_go_refused(test, &go_event);
}

static void t_tg_send_audit_go_while_in_flight_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_go_event_for(&item, &go_event);
    telegram_send_audit_expect_go_refused(test, &go_event);
}

static void t_tg_send_audit_go_when_cancelled_refused(ctest_t *test) {
    telegram_send_item item;
    outcall_go go_event;
    CHECK(test, telegram_send_audit_queue_default(&item));
    CHECK(test, telegram_send_bench_send_cancel(item.reply_id, 1U));
    telegram_send_audit_go_event_for(&item, &go_event);
    telegram_send_audit_expect_go_refused(test, &go_event);
}

CTEST_SUITE("telegram_send_audit_request",
            {"chat_id_blob_0_request_build_refused", t_tg_send_audit_chat_id_blob_0_request_build_refused},
            {"chat_id_blob_1_request_build_accepted", t_tg_send_audit_chat_id_blob_1_request_build_accepted},
            {"chat_id_blob_20_request_build_accepted", t_tg_send_audit_chat_id_blob_20_request_build_accepted},
            {"chat_id_blob_21_request_build_refused", t_tg_send_audit_chat_id_blob_21_request_build_refused},
            {"text_blob_0_request_build_refused", t_tg_send_audit_text_blob_0_request_build_refused},
            {"text_blob_1_request_build_accepted", t_tg_send_audit_text_blob_1_request_build_accepted},
            {"text_blob_8192_request_build_accepted", t_tg_send_audit_text_blob_8192_request_build_accepted},
            {"text_blob_8193_request_build_refused", t_tg_send_audit_text_blob_8193_request_build_refused},
            {"wanted_send_seq_zero_dropped", t_tg_send_audit_wanted_send_seq_zero_dropped},
            {"wanted_reserved_nonzero_rejected", t_tg_send_audit_wanted_reserved_nonzero_rejected},
            {"wanted_reply_id_zero_dropped", t_tg_send_audit_wanted_reply_id_zero_dropped},
            {"wanted_recipient_hash_zero_dropped", t_tg_send_audit_wanted_recipient_hash_zero_dropped},
            {"wanted_text_hash_zero_dropped", t_tg_send_audit_wanted_text_hash_zero_dropped},
            {"queue_accepts_16_items", t_tg_send_audit_queue_accepts_16_items},
            {"queue_17th_refused_failed_not_sent", t_tg_send_audit_queue_17th_refused_failed_not_sent},
            {"fold_17th_wanted_dropped_silently", t_tg_send_audit_fold_17th_wanted_dropped_silently},
            {"go_wrong_service_ignored", t_tg_send_audit_go_wrong_service_ignored},
            {"go_wrong_operation_ignored", t_tg_send_audit_go_wrong_operation_ignored},
            {"go_zero_call_refused", t_tg_send_audit_go_zero_call_refused},
            {"go_unknown_call_refused", t_tg_send_audit_go_unknown_call_refused},
            {"go_reserved_nonzero_refused", t_tg_send_audit_go_reserved_nonzero_refused},
            {"go_send_seq_mismatch_refused", t_tg_send_audit_go_send_seq_mismatch_refused},
            {"go_reply_id_mismatch_refused", t_tg_send_audit_go_reply_id_mismatch_refused},
            {"go_while_in_flight_refused", t_tg_send_audit_go_while_in_flight_refused},
            {"go_when_cancelled_refused", t_tg_send_audit_go_when_cancelled_refused})
