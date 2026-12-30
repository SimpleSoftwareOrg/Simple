#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"

static notices_bench send_bench;

static void send_open(uint32_t alerts, uint8_t kind) {
    notices_bench_open(&send_bench);
    for (uint32_t index = 0; index < alerts; index++) {
        (void)notices_bench_alert(&send_bench, kind, NOTICES_BENCH_NOON);
        (void)notice_bench_event(index + 1u, "Winter ball");
    }
}

static void t_notices_say_nothing_until_switched_on(ctest_t *test) {
    send_open(3u, POSTING_ALERT_POST_FAILED);
    CHECK_EQ_U64(test, notices_bench_run(&send_bench, NOTICES_BENCH_NOON, NOTICES_BENCH_NOON + 3 * NOTICES_BENCH_DAY), 0u);
    notices_bench_switch(&send_bench, 0u, NOTICES_BENCH_NOON);
    CHECK_EQ_U64(test, notices_bench_run(&send_bench, NOTICES_BENCH_NOON, NOTICES_BENCH_NOON + 3 * NOTICES_BENCH_DAY), 0u);
    CHECK_EQ_U64(test, notices_bench_state()->number, 0u);
}

static void t_notices_many_drafts_are_one_message(ctest_t *test) {
    send_open(23u, POSTING_ALERT_DRAFT_WAIT);
    notices_bench_switch(&send_bench, 1u, NOTICES_BENCH_NOON);
    CHECK_EQ_U64(test, send_bench.wake_s, NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_run(&send_bench, NOTICES_BENCH_NOON + 120, NOTICES_BENCH_NOON + 3 * NOTICES_BENCH_DAY), 1u);
    CHECK_EQ_U64(test, send_bench.wanted.alerts, 23u);
    CHECK(test, strstr(send_bench.sent, "Open in all: 23.") != NULL);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 23u);
}

static void t_notices_settled_while_gathering_is_not_told(ctest_t *test) {
    posting_alert_record *record;
    send_open(0u, POSTING_ALERT_POST_FAILED);
    notices_bench_switch(&send_bench, 1u, NOTICES_BENCH_NOON - 60);
    record = notices_bench_alert(&send_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 119));
    CHECK_EQ_U64(test, send_bench.wake_s, 1u);
    record->active = 0u;
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 120));
    record->active = 1u;
    CHECK(test, notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 121));
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 122));
}

static void t_notices_keep_a_gap_and_a_daily_limit(ctest_t *test) {
    int64_t utc = NOTICES_BENCH_NOON + 200;
    send_open(1u, POSTING_ALERT_POST_FAILED);
    notices_bench_switch(&send_bench, 1u, NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&send_bench, utc));
    for (uint32_t index = 0; index < NOTICES_PER_DAY_MAX; index++) {
        (void)notices_bench_alert(&send_bench, POSTING_ALERT_POST_FAILED, utc);
        CHECK(test, !notices_bench_tick(&send_bench, utc + NOTICES_GAP_S - 1));
        CHECK(test, notices_bench_tick(&send_bench, utc + NOTICES_GAP_S));
        CHECK_EQ_U64(test, send_bench.wanted.is_daily, 0u);
        utc += NOTICES_GAP_S;
    }
    (void)notices_bench_alert(&send_bench, POSTING_ALERT_POST_FAILED, utc);
    CHECK_EQ_U64(test, notices_bench_run(&send_bench, utc + NOTICES_GAP_S, NOTICES_BENCH_NOON + 11 * 3600), 0u);
    CHECK_EQ_U64(test, notices_bench_run(&send_bench, NOTICES_BENCH_NOON + 11 * 3600, NOTICES_BENCH_NOON + 22 * 3600), 1u);
}

static void t_notices_need_an_approver_and_a_zone(ctest_t *test) {
    send_open(1u, POSTING_ALERT_POST_FAILED);
    notices_bench_switch(&send_bench, 1u, NOTICES_BENCH_NOON);
    notices_bench_access()->approvers[0].enabled = 0u;
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 200));
    CHECK_EQ_U64(test, send_bench.wake_s, 3600u);
    notices_bench_access()->approvers[0].enabled = 1u;
    posting_view_bench_rules()->zone_set = 0u;
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 200));
    posting_view_bench_rules()->zone_set = 1u;
    CHECK(test, notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 200));
}

static void t_notices_survive_a_restart(ctest_t *test) {
    static notices_state before;
    send_open(5u, POSTING_ALERT_POST_FAILED);
    notices_bench_switch(&send_bench, 1u, NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 200));
    before = *notices_bench_state();
    notices_bench_restart(&send_bench);
    CHECK_EQ_I64(test, memcmp(&before, notices_bench_state(), sizeof before), 0);
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 2000));
    (void)notices_bench_alert(&send_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON + 1000);
    CHECK(test, notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 2001));
    CHECK_EQ_U64(test, send_bench.wanted.alerts, 1u);
}

static void t_notices_a_full_book_is_still_one_message(ctest_t *test) {
    send_open(0u, POSTING_ALERT_POST_FAILED);
    for (uint32_t index = 0; index < POSTING_ALERTS_CAP; index++) {
        (void)notices_bench_alert(&send_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    }
    notices_bench_switch(&send_bench, 1u, NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 200));
    CHECK_EQ_U64(test, send_bench.wanted.alerts, POSTING_ALERTS_CAP);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, POSTING_ALERTS_CAP);
    CHECK_EQ_U64(test, notices_bench_state()->unapplied, 0u);
    CHECK(test, !notices_bench_tick(&send_bench, NOTICES_BENCH_NOON + 2 * NOTICES_BENCH_DAY));
}

static void t_notices_wake_for_every_event_that_raises(ctest_t *test) {
    uint32_t raised = 0u;
    for (uint8_t enabled = 0u; enabled < 2u; enabled++) {
        for (uint16_t index = 0; index < notices_module.handler_count; index++) {
            const ev_handler *handler = &notices_module.handlers[index];
            uint16_t kind = handler->kind;
            if (kind == EDITORIAL_CLOCK_TICK || kind == EDITORIAL_NOTICES_SET || handler->entry == &channels_store_seen_entry) continue;
            if (kind / EV_SCOPE_KINDS == EV_SCOPE_SLOT) kind = (uint16_t)(NOTICES_BENCH_FOREIGN + kind % EV_SCOPE_KINDS);
            send_open(0u, POSTING_ALERT_POST_FAILED);
            notices_bench_edit()->settings.enabled = enabled;
            CHECK_EQ_U64(test, notices_bench_raise(&send_bench, handler, kind), enabled != 0u ? NOTICES_GATHER_S : 0u);
            raised += 1u;
        }
    }
    CHECK_EQ_U64(test, raised, 28u);
}

CTEST_SUITE("notices_send",
            {"say_nothing_until_switched_on", t_notices_say_nothing_until_switched_on},
            {"many_drafts_are_one_message", t_notices_many_drafts_are_one_message},
            {"settled_while_gathering_is_not_told", t_notices_settled_while_gathering_is_not_told},
            {"keep_a_gap_and_a_daily_limit", t_notices_keep_a_gap_and_a_daily_limit},
            {"need_an_approver_and_a_zone", t_notices_need_an_approver_and_a_zone},
            {"survive_a_restart", t_notices_survive_a_restart},
            {"a_full_book_is_still_one_message", t_notices_a_full_book_is_still_one_message},
            {"wake_for_every_event_that_raises", t_notices_wake_for_every_event_that_raises})
