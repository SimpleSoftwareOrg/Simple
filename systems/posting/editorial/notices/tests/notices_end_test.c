#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"

enum { END_SENT = NOTICES_BENCH_NOON + 200, END_EVENING = NOTICES_BENCH_NOON + 11 * 3600, END_MORNING = NOTICES_BENCH_NOON + 22 * 3600 };

static const char END_LINE[] = "may not have arrived";

static notices_bench end_bench;

static bool end_warns(void) { return strstr(end_bench.sent, END_LINE) != NULL; }

static void end_open(uint32_t alerts) {
    notices_bench_open(&end_bench);
    end_bench.is_silent = 1u;
    for (uint32_t index = 0; index < alerts; index++) {
        (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
        (void)notice_bench_event(index + 1u, "Winter ball");
    }
    notices_bench_switch(&end_bench, 1u, NOTICES_BENCH_NOON);
}

static void t_notices_not_sent_is_told_again_after_an_hour(ctest_t *test) {
    end_open(2u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_NOT_SENT, END_SENT + 5);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 0u);
    CHECK(test, !notices_bench_tick(&end_bench, END_SENT + 5 + NOTICES_RETRY_S - 1));
    CHECK_EQ_U64(test, end_bench.wake_s, 1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + 5 + NOTICES_RETRY_S));
    CHECK_EQ_U64(test, end_bench.wanted.alerts, 2u);
    CHECK(test, !end_warns());
}

static void t_notices_not_sent_keeps_what_was_told_before(ctest_t *test) {
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_SENT + 5);
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, END_SENT);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + NOTICES_GAP_S));
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 2u);
    notices_bench_end(&end_bench, CHANNELS_NOTICE_NOT_SENT, END_SENT + NOTICES_GAP_S);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + NOTICES_GAP_S + NOTICES_RETRY_S));
    CHECK_EQ_U64(test, end_bench.wanted.alerts, 1u);
}

static void t_notices_do_not_try_for_ever(ctest_t *test) {
    int64_t utc = END_SENT;
    uint32_t tries = 0u;
    end_open(1u);
    while (utc < END_MORNING + 3 * 3600) {
        bool sent = notices_bench_tick(&end_bench, utc);
        if (sent) notices_bench_end(&end_bench, CHANNELS_NOTICE_NOT_SENT, utc);
        tries += sent ? 1u : 0u;
        CHECK(test, !sent || utc < END_EVENING || utc >= END_MORNING - 3600);
        utc += 1200;
    }
    CHECK(test, tries >= NOTICES_TRIES_MAX && tries <= NOTICES_TRIES_MAX + 4u);
}

static void t_notices_a_locked_key_uses_up_no_try(ctest_t *test) {
    const ev_head head = {.time_us = (int64_t)END_SENT * 1000000};
    static notices_state state;
    channels_notice_ended ended = {.number = 1u, .result = CHANNELS_NOTICE_NOT_SENT, .why = CHANNELS_NOTICE_WHY_KEY_WAITS};
    memset(&state, 0, sizeof state);
    state.number = 1u;
    state.is_waiting = 1u;
    state.tries = 1u;
    notices_state_on_notice_ended(&state, &head, &ended);
    CHECK_EQ_U64(test, state.tries, 1u);
    CHECK_EQ_I64(test, state.hold_us, head.time_us);
    CHECK_EQ_U64(test, state.is_waiting, 0u);
    state.is_waiting = 1u;
    ended.why = CHANNELS_NOTICE_WHY_NOT_REACHED;
    notices_state_on_notice_ended(&state, &head, &ended);
    CHECK_EQ_U64(test, state.tries, 2u);
}

static void t_notices_a_set_ends_the_wait_for_a_retry(ctest_t *test) {
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_NOT_SENT, END_SENT);
    notices_bench_switch(&end_bench, 1u, END_SENT + 60);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + NOTICES_GAP_S));
}

static uint32_t end_night(ctest_t *test) {
    uint32_t sent = 0u;
    for (int64_t utc = END_SENT + 60; utc < END_MORNING; utc += 1800) sent += notices_bench_tick(&end_bench, utc) ? 1u : 0u;
    CHECK_EQ_U64(test, sent, 0u);
    return sent;
}

static void t_notices_a_lost_answer_sends_nothing_at_night(ctest_t *test) {
    end_open(3u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_UNSURE, END_SENT + 30);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 3u);
    (void)end_night(test);
    CHECK(test, notices_bench_tick(&end_bench, END_MORNING));
    CHECK(test, end_warns() && strstr(end_bench.sent, "(alerts: 3)") != NULL);
    CHECK_EQ_U64(test, end_bench.wanted.alerts, 0u);
    CHECK_EQ_U64(test, end_bench.wanted.is_daily, 1u);
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_MORNING + 5);
    CHECK_EQ_U64(test, notices_bench_state()->unsure, 0u);
    CHECK_EQ_U64(test, notices_bench_run(&end_bench, END_MORNING + 5, END_MORNING + 3 * NOTICES_BENCH_DAY), 0u);
}

static void t_notices_an_end_that_never_came_is_a_lost_answer(ctest_t *test) {
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    (void)end_night(test);
    notices_bench_restart(&end_bench);
    CHECK(test, notices_bench_tick(&end_bench, END_MORNING));
    CHECK(test, end_warns());
}

static void t_notices_one_message_at_a_time(ctest_t *test) {
    int64_t sent = END_MORNING - 100;
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_SENT);
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, sent - NOTICES_GAP_S);
    CHECK(test, notices_bench_tick(&end_bench, sent));
    CHECK_EQ_U64(test, end_bench.wanted.is_daily, 0u);
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_DRAFT_WAIT, sent);
    CHECK(test, !notices_bench_tick(&end_bench, sent + 100));
    CHECK_EQ_U64(test, end_bench.wake_s, NOTICES_FLIGHT_S - 100u);
    CHECK(test, notices_bench_tick(&end_bench, sent + NOTICES_FLIGHT_S));
    CHECK(test, end_warns());
}

static void t_notices_an_urgent_message_leaves_the_line_to_the_daily_one(ctest_t *test) {
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_SENT);
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, END_SENT);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + NOTICES_GAP_S));
    CHECK_EQ_U64(test, end_bench.wanted.is_daily, 0u);
    notices_bench_end(&end_bench, CHANNELS_NOTICE_UNSURE, END_SENT + NOTICES_GAP_S);
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, END_SENT + NOTICES_GAP_S);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + 2 * NOTICES_GAP_S));
    CHECK(test, !end_warns());
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_SENT + 2 * NOTICES_GAP_S);
    CHECK_EQ_U64(test, notices_bench_state()->unsure, 1u);
}

static void t_notices_an_end_that_never_came_outlives_the_next_message(ctest_t *test) {
    int64_t second = END_SENT + 2 * NOTICES_GAP_S;
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_SENT);
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, END_SENT);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT + NOTICES_GAP_S));
    (void)notices_bench_alert(&end_bench, POSTING_ALERT_POST_FAILED, END_SENT + NOTICES_GAP_S);
    CHECK(test, notices_bench_tick(&end_bench, second));
    CHECK_EQ_U64(test, end_bench.wanted.is_daily, 0u);
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, second);
    CHECK_EQ_U64(test, notices_bench_state()->unsure, 1u);
    CHECK(test, notices_bench_tick(&end_bench, END_MORNING));
    CHECK(test, end_warns());
}

static void t_notices_a_daily_message_that_failed_keeps_its_line(ctest_t *test) {
    end_open(2u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_UNSURE, END_SENT);
    CHECK(test, notices_bench_tick(&end_bench, END_MORNING));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_NOT_SENT, END_MORNING);
    CHECK_EQ_U64(test, notices_bench_state()->unsure, 2u);
    CHECK(test, !notices_bench_tick(&end_bench, END_MORNING + NOTICES_RETRY_S - 1));
    CHECK(test, notices_bench_tick(&end_bench, END_MORNING + NOTICES_RETRY_S));
    CHECK(test, end_warns() && end_bench.wanted.is_daily == 1u);
    notices_bench_end(&end_bench, CHANNELS_NOTICE_UNSURE, END_MORNING + NOTICES_RETRY_S);
    CHECK_EQ_U64(test, notices_bench_state()->unsure, 2u);
    CHECK(test, !notices_bench_tick(&end_bench, END_MORNING + 2 * NOTICES_RETRY_S));
}

static void t_notices_an_old_end_changes_nothing(ctest_t *test) {
    static notices_state before;
    end_open(1u);
    CHECK(test, notices_bench_tick(&end_bench, END_SENT));
    notices_bench_end(&end_bench, CHANNELS_NOTICE_ARRIVED, END_SENT);
    before = *notices_bench_state();
    notices_bench_end(&end_bench, CHANNELS_NOTICE_NOT_SENT, END_SENT + 1);
    CHECK_EQ_I64(test, memcmp(before.told, notices_bench_state()->told, sizeof before.told), 0);
    CHECK_EQ_U64(test, notices_bench_state()->last_result, CHANNELS_NOTICE_ARRIVED);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 1u);
}

static void t_notices_a_channel_in_the_staff_chat_stops_all(ctest_t *test) {
    posting_route_ids *ids = &posting_view_bench_content()->places.route_slot_ids[4];
    static const char *const places[] = {"-1001234567890", "@winter_ball"};
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        size_t len = strlen(places[index]);
        end_open(1u);
        *ids = (posting_route_ids){.present = 1u, .count = 1u, .channel = 1u, .route_id = 5u};
        ids->items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
        memcpy(&ids->items[0].len, &len, sizeof ids->items[0].len);
        memcpy(ids->items[0].value, places[index], len);
        CHECK(test, !notices_bench_tick(&end_bench, END_SENT));
        memset(ids, 0, sizeof *ids);
        CHECK(test, notices_bench_tick(&end_bench, END_SENT + 1));
    }
    end_open(1u);
    notices_bench_edit()->settings.chat_id = 0;
    CHECK(test, !notices_bench_tick(&end_bench, END_SENT));
}

CTEST_SUITE("notices_end",
            {"a_locked_key_uses_up_no_try", t_notices_a_locked_key_uses_up_no_try},
            {"not_sent_is_told_again_after_an_hour", t_notices_not_sent_is_told_again_after_an_hour},
            {"not_sent_keeps_what_was_told_before", t_notices_not_sent_keeps_what_was_told_before},
            {"do_not_try_for_ever", t_notices_do_not_try_for_ever},
            {"a_set_ends_the_wait_for_a_retry", t_notices_a_set_ends_the_wait_for_a_retry},
            {"a_lost_answer_sends_nothing_at_night", t_notices_a_lost_answer_sends_nothing_at_night},
            {"an_end_that_never_came_is_a_lost_answer", t_notices_an_end_that_never_came_is_a_lost_answer},
            {"one_message_at_a_time", t_notices_one_message_at_a_time},
            {"an_urgent_message_leaves_the_line_to_the_daily_one", t_notices_an_urgent_message_leaves_the_line_to_the_daily_one},
            {"an_end_that_never_came_outlives_the_next_message", t_notices_an_end_that_never_came_outlives_the_next_message},
            {"a_daily_message_that_failed_keeps_its_line", t_notices_a_daily_message_that_failed_keeps_its_line},
            {"an_old_end_changes_nothing", t_notices_an_old_end_changes_nothing},
            {"a_channel_in_the_staff_chat_stops_all", t_notices_a_channel_in_the_staff_chat_stops_all})
