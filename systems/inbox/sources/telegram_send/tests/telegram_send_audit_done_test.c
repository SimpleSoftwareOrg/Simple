#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static void telegram_send_audit_done_event_for(const telegram_send_item *item, outcall_done *out_event) {
    memset(out_event, 0, sizeof *out_event);
    out_event->call = item->call;
    out_event->service = SOURCES_SERVICE_TELEGRAM_SEND;
    out_event->operation = SOURCES_OP_SEND_MESSAGE;
    out_event->attempts = item->attempts;
}

static void telegram_send_audit_done_ends_case(ctest_t *test, const outcall_done *event,
                                               uint8_t expect_outcome, uint8_t expect_reason) {
    sources_send_ended ended;
    CHECK(test, telegram_send_audit_step(SOURCES_OUTCALL_DONE, event, sizeof *event, false));
    CHECK(test, telegram_send_audit_last_ended(&ended));
    CHECK(test, (ended.outcome == expect_outcome) & (ended.reason == expect_reason) &
               (ended.http_status == event->http_status) &
               (telegram_send_audit_output_count() == 1U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U));
}

static void telegram_send_audit_done_unknown_reason_case(ctest_t *test, uint8_t input_reason,
                                                         uint8_t expect_reason) {
    telegram_send_item item;
    outcall_done event;
    telegram_send_done_arg done_arg;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.unk_reason = input_reason;
    memcpy(event.done_arg, &done_arg, sizeof done_arg);
    telegram_send_audit_done_ends_case(test, &event, 3U, expect_reason);
}

static void t_tg_send_audit_done_wrong_service_ignored(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.service = 1U;
    event.outcome = OUTCALL_OUTCOME_OK;
    event.http_status = 200U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step(SOURCES_OUTCALL_DONE, &event, sizeof event, false));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_done_call_zero_ignored(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.call = 0U;
    event.http_status = 200U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step(SOURCES_OUTCALL_DONE, &event, sizeof event, false));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_done_unknown_call_ignored(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.call = item.call + 10U;
    event.http_status = 200U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step(SOURCES_OUTCALL_DONE, &event, sizeof event, false));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_done_limited_attempts_zero_fails_not_sent(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_LIMITED;
    event.attempts = 0U;
    event.http_status = 429U;
    telegram_send_audit_done_ends_case(test, &event, 2U, 4U);
}
static void t_tg_send_audit_done_lost_ends_unknown_lost(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_LOST;
    telegram_send_audit_done_ends_case(test, &event, 3U, 2U);
}
static void t_tg_send_audit_done_ok_without_far_id_ends_unknown(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_OK;
    event.http_status = 200U;
    telegram_send_audit_done_ends_case(test, &event, 3U, 4U);
}
static void t_tg_send_audit_done_ok_with_zero_hash_ends_unknown(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    telegram_send_done_arg done_arg;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_OK;
    event.http_status = 200U;
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.has_far_id = 1U;
    memcpy(event.done_arg, &done_arg, sizeof done_arg);
    telegram_send_audit_done_ends_case(test, &event, 3U, 4U);
}
static void t_tg_send_audit_done_fail_reason_out_of_range_ends_unknown(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    telegram_send_done_arg done_arg;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_REFUSED;
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.fail_reason = 5U;
    memcpy(event.done_arg, &done_arg, sizeof done_arg);
    telegram_send_audit_done_ends_case(test, &event, 3U, 4U);
}
static void t_tg_send_audit_done_unknown_reason_zero_bad_answer(ctest_t *test) {
    telegram_send_audit_done_unknown_reason_case(test, 0U, 4U);
}
static void t_tg_send_audit_done_unknown_reason_above_range_bad_answer(ctest_t *test) {
    telegram_send_audit_done_unknown_reason_case(test, 6U, 4U);
}
static void t_tg_send_audit_done_unknown_reason_in_range_kept(ctest_t *test) {
    telegram_send_audit_done_unknown_reason_case(test, 5U, 5U);
}
static void t_tg_send_audit_done_http_status_above_599_clamped_zero(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    sources_send_ended ended;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    event.http_status = 600U;
    CHECK(test, telegram_send_audit_step(SOURCES_OUTCALL_DONE, &event, sizeof event, true));
    CHECK(test, telegram_send_audit_last_ended(&ended));
    CHECK(test, (ended.outcome == 3U) & (ended.reason == 4U) & (ended.http_status == 0U) &
               (telegram_send_audit_output_count() == 1U));
}
static void t_tg_send_audit_done_limited_with_retry_schedules_wake(ctest_t *test) {
    telegram_send_item item;
    outcall_done event;
    telegram_send_done_arg done_arg;
    const telegram_send_item *after;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_done_event_for(&item, &event);
    event.outcome = OUTCALL_OUTCOME_LIMITED;
    event.retry_after_s = 10U;
    event.http_status = 429U;
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.fail_reason = 1U;
    memcpy(event.done_arg, &done_arg, sizeof done_arg);
    CHECK(test, telegram_send_audit_step(SOURCES_OUTCALL_DONE, &event, sizeof event, false));
    after = telegram_send_find_reply(telegram_send_bench_book(), item.reply_id);
    CHECK(test, (telegram_send_audit_output_count() == 1U) &
               (telegram_send_bench_count_kind(SOURCES_CLOCK_WAKE) == 1U) &
               (telegram_send_bench_count_kind(SOURCES_SEND_ENDED) == 0U) & (after != NULL) &
               (after->state == 4U) & (after->left_s == 10U) & (after->call == 0U));
}

CTEST_SUITE("telegram_send_audit_done",
            {"done_wrong_service_ignored", t_tg_send_audit_done_wrong_service_ignored},
            {"done_call_zero_ignored", t_tg_send_audit_done_call_zero_ignored},
            {"done_unknown_call_ignored", t_tg_send_audit_done_unknown_call_ignored},
            {"done_limited_attempts_zero_fails_not_sent", t_tg_send_audit_done_limited_attempts_zero_fails_not_sent},
            {"done_lost_ends_unknown_lost", t_tg_send_audit_done_lost_ends_unknown_lost},
            {"done_ok_without_far_id_ends_unknown", t_tg_send_audit_done_ok_without_far_id_ends_unknown},
            {"done_ok_with_zero_hash_ends_unknown", t_tg_send_audit_done_ok_with_zero_hash_ends_unknown},
            {"done_fail_reason_out_of_range_ends_unknown", t_tg_send_audit_done_fail_reason_out_of_range_ends_unknown},
            {"done_unknown_reason_zero_bad_answer", t_tg_send_audit_done_unknown_reason_zero_bad_answer},
            {"done_unknown_reason_above_range_bad_answer", t_tg_send_audit_done_unknown_reason_above_range_bad_answer},
            {"done_unknown_reason_in_range_kept", t_tg_send_audit_done_unknown_reason_in_range_kept},
            {"done_http_status_above_599_clamped_zero", t_tg_send_audit_done_http_status_above_599_clamped_zero},
            {"done_limited_with_retry_schedules_wake", t_tg_send_audit_done_limited_with_retry_schedules_wake}
)
