#include <string.h>

#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static telegram_send_book telegram_send_audit_saved_book;
static _Alignas(8) unsigned char telegram_send_audit_answer_buffer[sizeof(outcall_answered_blobs) +
                                                                    OUTCALL_ANSWERED_TAIL_MAX];

static uint32_t telegram_send_audit_u32(size_t value) {
    uint32_t result = 0U;
    if (value > UINT32_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

void telegram_send_audit_mark_state(void) {
    memcpy(&telegram_send_audit_saved_book, telegram_send_bench_book(), sizeof telegram_send_audit_saved_book);
}

bool telegram_send_audit_state_unchanged(void) {
    if (memcmp(telegram_send_bench_book(), &telegram_send_audit_saved_book,
               sizeof telegram_send_audit_saved_book) != 0) {
        return false;
    }
    if (!telegram_send_bench_refold()) return false;
    return memcmp(telegram_send_bench_book(), &telegram_send_audit_saved_book,
                  sizeof telegram_send_audit_saved_book) == 0;
}

uint32_t telegram_send_audit_output_count(void) {
    evtest_kit *kit = telegram_send_audit_kit();
    return evtest_output_count(&kit->bench);
}

bool telegram_send_audit_last_result(outcall_result *out_result) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_result) return false;
    memcpy(out_result, payload, sizeof *out_result);
    return true;
}

bool telegram_send_audit_last_ended(sources_send_ended *out_ended) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_ended) return false;
    memcpy(out_ended, payload, sizeof *out_ended);
    return true;
}

bool telegram_send_audit_find_want(outcall_want *out_want) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_send_bench_find_kind(SOURCES_OUTCALL_WANT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_want) return false;
    memcpy(out_want, payload, sizeof *out_want);
    return true;
}

bool telegram_send_audit_find_request(telegram_send_req_parts *out_parts) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_send_bench_find_kind(SOURCES_OUTCALL_REQUEST_BLOBS, 0U, &head, &payload)) return false;
    return telegram_send_bench_unpack_req(payload, head.len, out_parts);
}

bool telegram_send_audit_step(uint16_t kind, const void *payload, uint32_t len, bool stored) {
    evtest_event wrapped = {.kind = kind, .len = len, .payload = payload,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = stored};
    return evtest_kit_step(telegram_send_audit_kit(), &wrapped) == EVTEST_OK;
}

bool telegram_send_audit_fold(uint16_t kind, const void *payload, uint32_t len, bool stored) {
    evtest_event wrapped = {.kind = kind, .len = len, .payload = payload,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = stored};
    return evtest_kit_fold(telegram_send_audit_kit(), &wrapped) == EVTEST_OK;
}

bool telegram_send_audit_step_answered(const outcall_answered_blobs *head, const unsigned char *tail,
                                       uint32_t tail_len, bool stored) {
    uint32_t total;
    if (tail_len > OUTCALL_ANSWERED_TAIL_MAX) return false;
    if (tail_len > 0U && tail == NULL) return false;
    if (sizeof *head + tail_len > UINT32_MAX) return false;
    total = telegram_send_audit_u32(sizeof *head + tail_len);
    if (total == 0U || total > sizeof telegram_send_audit_answer_buffer) return false;
    memcpy(telegram_send_audit_answer_buffer, head, sizeof *head);
    if (tail_len > 0U) memcpy(telegram_send_audit_answer_buffer + sizeof *head, tail, tail_len);
    return telegram_send_audit_step(SOURCES_OUTCALL_ANSWERED_BLOBS, telegram_send_audit_answer_buffer, total,
                                    stored);
}

void telegram_send_audit_inline_spec(telegram_send_answer_spec *spec, uint16_t status, const char *json,
                                     uint32_t retry_header) {
    memset(spec, 0, sizeof *spec);
    if (json != NULL) {
        size_t length = strlen(json);
        if (length > UINT32_MAX) return;
        spec->body = (const unsigned char *)json;
        spec->body_len = telegram_send_audit_u32(length);
    }
    spec->status = status;
    spec->driver_outcome = TELEGRAM_SEND_DRIVER_ANSWERED;
    spec->exchanged = 1U;
    spec->retry_after_s = retry_header;
}

bool telegram_send_audit_queue_default(telegram_send_item *out_item) {
    sources_send_wanted wanted;
    const telegram_send_item *item;
    if (!telegram_send_bench_open()) return false;
    telegram_send_bench_make_wanted(0x22U, 1U, 42U, &wanted);
    if (!telegram_send_bench_send_wanted(&wanted)) return false;
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    if (item == NULL) return false;
    memcpy(out_item, item, sizeof *out_item);
    return true;
}

bool telegram_send_audit_start_default(telegram_send_item *out_item) {
    const telegram_send_item *item;
    if (!telegram_send_audit_queue_default(out_item)) return false;
    item = telegram_send_find_reply(telegram_send_bench_book(), out_item->reply_id);
    if (item == NULL) return false;
    if (!telegram_send_bench_go_for(item)) return false;
    item = telegram_send_find_reply(telegram_send_bench_book(), out_item->reply_id);
    if (item == NULL) return false;
    memcpy(out_item, item, sizeof *out_item);
    return true;
}

bool telegram_send_audit_answer_default(const telegram_send_answer_spec *spec, telegram_send_item *out_item,
                                        outcall_result *out_result) {
    if (!telegram_send_audit_start_default(out_item)) return false;
    if (!telegram_send_bench_answer(spec, out_item->go_seq)) return false;
    return telegram_send_audit_last_result(out_result);
}

bool telegram_send_audit_send_done(const telegram_send_item *item, const outcall_result *result) {
    telegram_send_done_arg done_arg;
    telegram_send_done_spec done_spec;
    memcpy(&done_arg, result->done_arg, sizeof done_arg);
    done_spec = (telegram_send_done_spec){.call = item->call, .retry_s = result->retry_after_s,
                                          .status = result->http_status, .outcome = result->outcome,
                                          .done_arg = &done_arg};
    return telegram_send_bench_done(&done_spec);
}

bool telegram_send_audit_finish_result(const telegram_send_item *item, const outcall_result *result,
                                       sources_send_ended *out_ended) {
    if (!telegram_send_audit_send_done(item, result)) return false;
    return telegram_send_audit_last_ended(out_ended);
}

bool telegram_send_audit_finish_default(const telegram_send_answer_spec *spec, outcall_result *out_result,
                                        sources_send_ended *out_ended) {
    telegram_send_item item;
    if (!telegram_send_audit_answer_default(spec, &item, out_result)) return false;
    return telegram_send_audit_finish_result(&item, out_result, out_ended);
}

static bool telegram_send_audit_wanted_ended_matches(const sources_send_wanted *wanted,
                                                     const sources_send_ended *ended,
                                                     uint8_t expect_reason) {
    if (ended->outcome != 2U || ended->reason != expect_reason) return false;
    if (ended->http_status != 0U) return false;
    return memcmp(ended->reply_id, wanted->reply_id, 16U) == 0;
}

static bool telegram_send_audit_wanted_outputs_match(void) {
    if (telegram_send_audit_output_count() != 1U) return false;
    if (telegram_send_bench_count_kind(SOURCES_OUTCALL_WANT) != 0U) return false;
    if (telegram_send_bench_count_kind(SOURCES_CLOCK_WAKE) != 0U) return false;
    return telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS) == 0U;
}

bool telegram_send_audit_expect_wanted_refused(const sources_send_wanted *wanted, uint8_t expect_reason) {
    sources_send_ended ended;
    if (!telegram_send_bench_open()) return false;
    if (!telegram_send_bench_send_wanted(wanted)) return false;
    if (!telegram_send_audit_last_ended(&ended)) return false;
    if (!telegram_send_audit_wanted_ended_matches(wanted, &ended, expect_reason)) return false;
    if (!telegram_send_audit_wanted_outputs_match()) return false;
    if (telegram_send_find_reply(telegram_send_bench_book(), wanted->reply_id) != NULL) return false;
    return telegram_send_pending_count(telegram_send_bench_book()) == 0U;
}

bool telegram_send_audit_expect_dropped_go_refused(const sources_send_wanted *wanted) {
    telegram_send_arg arg;
    outcall_go go_event = {.starts = 1U, .call = 1U, .service = 3U, .operation = 4U,
                           .budget_ms = TELEGRAM_SEND_BUDGET_MS, .attempt = 1U};
    outcall_result result;
    telegram_send_done_arg done_arg;
    memset(&arg, 0, sizeof arg);
    arg.send_seq = wanted->send_seq;
    memcpy(arg.reply_id, wanted->reply_id, 16U);
    memcpy(go_event.arg, &arg, sizeof arg);
    telegram_send_audit_mark_state();
    if (!telegram_send_bench_go_raw(&go_event)) return false;
    if (!telegram_send_audit_last_result(&result)) return false;
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    return result.outcome == 1U && result.exchanged == 0U && done_arg.fail_reason == 4U &&
           telegram_send_audit_output_count() == 1U &&
           telegram_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS) == 0U &&
           telegram_send_audit_state_unchanged();
}

bool telegram_send_audit_malformed_case(const char *json) {
    telegram_send_answer_spec spec;
    outcall_result result;
    sources_send_ended ended;
    telegram_send_audit_inline_spec(&spec, 200U, json, 0U);
    if (!telegram_send_audit_finish_default(&spec, &result, &ended)) return false;
    return result.outcome == 4U && result.http_status == 200U && result.exchanged == 1U &&
           ended.outcome == 3U && ended.reason == 4U && ended.http_status == 200U &&
           telegram_send_pending_count(telegram_send_bench_book()) == 0U;
}
