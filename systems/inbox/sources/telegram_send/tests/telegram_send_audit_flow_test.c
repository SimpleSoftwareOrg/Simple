#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"


static bool telegram_send_audit_queue_retry_wanted(ctest_t *test, sources_send_wanted *out_wanted,
                                                   telegram_send_item *out_item) {
    const telegram_send_item *item;
    CHECK(test, telegram_send_bench_open());
    CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    telegram_send_bench_make_wanted(0x46U, 2U, 12U, out_wanted);
    CHECK(test, telegram_send_bench_send_wanted(out_wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), out_wanted->reply_id);
    CHECK(test, item != NULL);
    if (item == NULL) return false;
    CHECK(test, telegram_send_bench_go_for(item));
    item = telegram_send_find_reply(telegram_send_bench_book(), out_wanted->reply_id);
    CHECK(test, item != NULL);
    if (item == NULL) return false;
    memcpy(out_item, item, sizeof *out_item);
    return true;
}

static void telegram_send_audit_setup_retry_wait(ctest_t *test, sources_send_wanted *out_wanted) {
    telegram_send_item item;
    outcall_result result;
    const telegram_send_item *after;
    if (!telegram_send_audit_queue_retry_wanted(test, out_wanted, &item)) return;
    CHECK(test, telegram_send_bench_answer_inline(
                    429U, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":10}}",
                    0U, item.go_seq));
    CHECK(test, telegram_send_audit_last_result(&result));
    (void)telegram_send_audit_send_done(&item, &result);
    after = telegram_send_find_reply(telegram_send_bench_book(), out_wanted->reply_id);
    CHECK(test, (after != NULL) & (after->state == 4U));
}

static void t_tg_send_audit_wanted_wrong_channel_dropped(ctest_t *test) {
    sources_send_wanted wanted;
    CHECK(test, telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x41U, 2U, 42U, &wanted);
    wanted.channel = SOURCES_CHANNEL_REVIEWS;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, (telegram_send_audit_output_count() == 0U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U) &
               telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_wanted_duplicate_reply_dropped(ctest_t *test) {
    telegram_send_item item;
    sources_send_wanted wanted;
    CHECK(test, telegram_send_audit_queue_default(&item));
    telegram_send_bench_make_wanted(0x22U, 2U, 42U, &wanted);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, (telegram_send_audit_output_count() == 0U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 1U) &
               telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_wanted_reserved_nonzero_rejected(ctest_t *test) {
    sources_send_wanted wanted;
    CHECK(test, telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x42U, 2U, 42U, &wanted);
    wanted.reserved[0] = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, !telegram_send_bench_send_wanted(&wanted));
    CHECK(test, (telegram_send_audit_output_count() == 0U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U) &
               telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_wanted_while_active_queued_silently(ctest_t *test) {
    telegram_send_item first;
    sources_send_wanted wanted;
    const telegram_send_item *second;
    CHECK(test, telegram_send_audit_queue_default(&first));
    telegram_send_bench_make_wanted(0x43U, 2U, 42U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    second = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    CHECK(test, (telegram_send_audit_output_count() == 0U) & (second != NULL) & (second->state == 1U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 2U));
}
static void t_tg_send_audit_cancel_unknown_reply_dropped(ctest_t *test) {
    sources_send_cancel cancel;
    CHECK(test, telegram_send_bench_open());
    memset(&cancel, 0, sizeof cancel);
    memset(cancel.reply_id, 0x77, sizeof cancel.reply_id);
    cancel.reason = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel, sizeof cancel, true));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_cancel_reserved_nonzero_rejected(ctest_t *test) {
    sources_send_cancel cancel;
    CHECK(test, telegram_send_bench_open());
    memset(&cancel, 0, sizeof cancel);
    memset(cancel.reply_id, 0x22, sizeof cancel.reply_id);
    cancel.reason = 1U;
    cancel.reserved[0] = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, !telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel, sizeof cancel, true));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_cancel_before_go_marks_cancelled_without_ended(ctest_t *test) {
    telegram_send_item item;
    sources_send_cancel cancel;
    const telegram_send_item *after;
    CHECK(test, telegram_send_audit_queue_default(&item));
    memset(&cancel, 0, sizeof cancel);
    memcpy(cancel.reply_id, item.reply_id, 16U);
    cancel.reason = 1U;
    CHECK(test, telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel, sizeof cancel, true));
    after = telegram_send_find_reply(telegram_send_bench_book(), item.reply_id);
    CHECK(test, (telegram_send_audit_output_count() == 0U) &
               (telegram_send_bench_count_kind(SOURCES_SEND_ENDED) == 0U) & (after != NULL) &
               (after->state == 5U) & (after->cancel_reason == 1U));
}
static void t_tg_send_audit_cancel_queued_before_go_emits_failed_not_sent(ctest_t *test) {
    telegram_send_item first;
    sources_send_wanted wanted;
    sources_send_cancel cancel;
    sources_send_ended ended;
    CHECK(test, telegram_send_audit_queue_default(&first));
    telegram_send_bench_make_wanted(0x45U, 2U, 42U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    memset(&cancel, 0, sizeof cancel);
    memcpy(cancel.reply_id, wanted.reply_id, 16U);
    cancel.reason = 2U;
    CHECK(test, telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel, sizeof cancel, true));
    CHECK(test, telegram_send_audit_last_ended(&ended));
    CHECK(test, (ended.outcome == 2U) & (ended.reason == 4U) &
               (memcmp(ended.reply_id, wanted.reply_id, 16U) == 0) &
               (telegram_send_audit_output_count() == 1U) &
               (telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id) == NULL) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 1U));
}
static void t_tg_send_audit_cancel_after_go_ignored(ctest_t *test) {
    telegram_send_item item;
    sources_send_cancel cancel;
    const telegram_send_item *after;
    CHECK(test, telegram_send_audit_start_default(&item));
    memset(&cancel, 0, sizeof cancel);
    memcpy(cancel.reply_id, item.reply_id, 16U);
    cancel.reason = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel, sizeof cancel, true));
    after = telegram_send_find_reply(telegram_send_bench_book(), item.reply_id);
    CHECK(test, (telegram_send_audit_output_count() == 0U) & (after != NULL) & (after->state == 3U) &
               telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_cancel_retry_wait_before_go_emits_failed_not_sent(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_cancel cancel;
    sources_send_ended ended;
    telegram_send_audit_setup_retry_wait(test, &wanted);
    memset(&cancel, 0, sizeof cancel);
    memcpy(cancel.reply_id, wanted.reply_id, 16U);
    cancel.reason = 1U;
    CHECK(test, telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel, sizeof cancel, true));
    CHECK(test, telegram_send_audit_last_ended(&ended));
    CHECK(test, (ended.outcome == 2U) & (ended.reason == 4U) &
               (memcmp(ended.reply_id, wanted.reply_id, 16U) == 0) &
               (telegram_send_audit_output_count() == 1U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U));
}
static void t_tg_send_audit_fold_outcall_want_wrong_service_ignored(ctest_t *test) {
    outcall_want want;
    telegram_send_arg arg;
    CHECK(test, telegram_send_bench_open());
    memset(&want, 0, sizeof want);
    memset(&arg, 0, sizeof arg);
    want.call = 1U;
    want.service = 2U;
    want.operation = 4U;
    want.budget_ms = 15000U;
    want.attempts_max = 1U;
    memcpy(want.arg, &arg, sizeof arg);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_fold(SOURCES_OUTCALL_WANT, &want, sizeof want, true));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_fold_outcall_want_unknown_reply_ignored(ctest_t *test) {
    outcall_want want;
    telegram_send_arg arg;
    CHECK(test, telegram_send_bench_open());
    memset(&want, 0, sizeof want);
    memset(&arg, 0, sizeof arg);
    want.call = 1U;
    want.service = SOURCES_SERVICE_TELEGRAM_SEND;
    want.operation = SOURCES_OP_SEND_MESSAGE;
    want.budget_ms = 15000U;
    want.attempts_max = 1U;
    memcpy(want.arg, &arg, sizeof arg);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_fold(SOURCES_OUTCALL_WANT, &want, sizeof want, true));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_tick_while_active_ignored(ctest_t *test) {
    telegram_send_item item;
    const telegram_send_book *book;
    CHECK(test, telegram_send_audit_queue_default(&item));
    CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    book = telegram_send_bench_book();
    CHECK(test, (telegram_send_audit_output_count() == 0U) & (book->tick_seen == 1U) &
               (book->last_tick_s == 1700000000U) & (telegram_send_pending_count(book) == 1U));
}
static void t_tg_send_audit_tick_queued_when_idle_emits_want(ctest_t *test) {
    static telegram_send_item first;
    static sources_send_wanted wanted;
    static telegram_send_answer_spec spec;
    static outcall_result result;
    static outcall_want want;
    const telegram_send_item *second;
    const telegram_send_item *first_now;
    CHECK(test, telegram_send_audit_queue_default(&first));
    telegram_send_bench_make_wanted(0x47U, 2U, 10U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, telegram_send_bench_go_for(&first));
    first_now = telegram_send_find_reply(telegram_send_bench_book(), first.reply_id);
    telegram_send_audit_inline_spec(&spec, 200U, "{\"ok\":true,\"result\":{\"message_id\":1}}", 0U);
    CHECK(test, first_now != NULL && telegram_send_bench_answer(&spec, first_now->go_seq));
    CHECK(test, telegram_send_audit_last_result(&result));
    (void)telegram_send_audit_send_done(&first, &result);
    CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    CHECK(test, telegram_send_audit_find_want(&want));
    second = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    CHECK(test, (telegram_send_audit_output_count() == 2U) & (want.call == 2U) & (second != NULL) &
               (second->state == 2U));
}
static void t_tg_send_audit_started_ends_in_flight_and_queued_unknown_restart(ctest_t *test) {
    telegram_send_item item;
    sources_send_wanted wanted;
    sources_send_ended ended;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_bench_make_wanted(0x48U, 2U, 10U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    CHECK(test, telegram_send_bench_started());
    CHECK(test, (telegram_send_bench_count_kind(SOURCES_SEND_ENDED) == 2U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U) &
               (telegram_send_bench_book()->unknown_count == 2U));
    CHECK(test, telegram_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK(test, (ended.outcome == 3U) & (ended.reason == 1U) &
               (memcmp(ended.reply_id, item.reply_id, 16U) == 0));
    CHECK(test, telegram_send_bench_find_kind(SOURCES_SEND_ENDED, 1U, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK(test, (ended.outcome == 3U) & (ended.reason == 1U) &
               (memcmp(ended.reply_id, wanted.reply_id, 16U) == 0));
}

CTEST_SUITE("telegram_send_audit_flow",
            {"wanted_wrong_channel_dropped", t_tg_send_audit_wanted_wrong_channel_dropped},
            {"wanted_duplicate_reply_dropped", t_tg_send_audit_wanted_duplicate_reply_dropped},
            {"wanted_reserved_nonzero_rejected", t_tg_send_audit_wanted_reserved_nonzero_rejected},
            {"wanted_while_active_queued_silently", t_tg_send_audit_wanted_while_active_queued_silently},
            {"cancel_unknown_reply_dropped", t_tg_send_audit_cancel_unknown_reply_dropped},
            {"cancel_reserved_nonzero_rejected", t_tg_send_audit_cancel_reserved_nonzero_rejected},
            {"cancel_before_go_marks_cancelled_without_ended", t_tg_send_audit_cancel_before_go_marks_cancelled_without_ended},
            {"cancel_queued_before_go_emits_failed_not_sent", t_tg_send_audit_cancel_queued_before_go_emits_failed_not_sent},
            {"cancel_after_go_ignored", t_tg_send_audit_cancel_after_go_ignored},
            {"cancel_retry_wait_before_go_emits_failed_not_sent", t_tg_send_audit_cancel_retry_wait_before_go_emits_failed_not_sent},
            {"fold_outcall_want_wrong_service_ignored", t_tg_send_audit_fold_outcall_want_wrong_service_ignored},
            {"fold_outcall_want_unknown_reply_ignored", t_tg_send_audit_fold_outcall_want_unknown_reply_ignored},
            {"tick_while_active_ignored", t_tg_send_audit_tick_while_active_ignored},
            {"tick_queued_when_idle_emits_want", t_tg_send_audit_tick_queued_when_idle_emits_want},
            {"started_ends_in_flight_and_queued_unknown_restart", t_tg_send_audit_started_ends_in_flight_and_queued_unknown_restart}
)
