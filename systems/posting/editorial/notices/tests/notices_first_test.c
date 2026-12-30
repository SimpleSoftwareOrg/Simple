#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"

enum { FIRST_NIGHT = NOTICES_BENCH_NOON + 12 * 3600, FIRST_MORNING = NOTICES_BENCH_NOON + 21 * 3600 };

static const char FIRST_WORDS[] = "Simple will write here from now on. If this is not your staff group, switch it off.";
static const int64_t FIRST_OTHER = -1009876543210;

static notices_bench first_bench;

static void first_open(int64_t utc) {
    notices_bench_open(&first_bench);
    first_bench.is_silent = 1u;
    (void)notices_bench_alert(&first_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON - 7200);
    (void)notice_bench_event(1u, "Winter ball");
    notices_bench_choose(&first_bench, NOTICES_BENCH_CHAT, 1u, utc);
}

static void first_stop(uint8_t why, int64_t new_chat_id, int64_t utc) {
    const channels_notice_ended ended = {.new_chat_id = new_chat_id, .number = first_bench.wanted.number,
                                         .result = CHANNELS_NOTICE_UNSURE, .why = why, .stopped = 1u};
    notices_bench_ended(&first_bench, &ended, utc);
}

static uint32_t first_days(int64_t utc) { return notices_bench_run(&first_bench, utc, utc + 3 * NOTICES_BENCH_DAY); }

static void t_notices_first_message_is_harmless(ctest_t *test) {
    first_open(NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    CHECK_EQ_STR(test, first_bench.sent, FIRST_WORDS);
    CHECK_EQ_STR(test, notices_first_text(), FIRST_WORDS);
    CHECK_EQ_U64(test, first_bench.wanted.text_bytes, strlen(FIRST_WORDS));
    CHECK_EQ_U64(test, first_bench.wanted.is_first, 1u);
    CHECK_EQ_U64(test, first_bench.wanted.alerts, 0u);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 0u);
    CHECK_EQ_U64(test, notices_bench_state()->is_started, 0u);
}

static void t_notices_alerts_follow_only_after_it_arrived(ctest_t *test) {
    int64_t sent = NOTICES_BENCH_NOON + 120;
    first_open(NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, sent));
    notices_bench_end(&first_bench, CHANNELS_NOTICE_ARRIVED, sent + 2);
    CHECK_EQ_U64(test, notices_bench_state()->is_started, 1u);
    CHECK(test, !notices_bench_tick(&first_bench, sent + NOTICES_GAP_S - 1));
    CHECK(test, notices_bench_tick(&first_bench, sent + NOTICES_GAP_S));
    CHECK_EQ_U64(test, first_bench.wanted.is_first, 0u);
    CHECK_EQ_U64(test, first_bench.wanted.alerts, 1u);
}

static void t_notices_no_second_try_while_the_answer_is_out(ctest_t *test) {
    first_open(NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    CHECK_EQ_U64(test, first_days(NOTICES_BENCH_NOON + 180), 0u);
}

static void t_notices_no_second_try_after_a_stop(ctest_t *test) {
    first_open(NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    first_stop(CHANNELS_NOTICE_WHY_NO_ANSWER, 0, NOTICES_BENCH_NOON + 4 * NOTICES_BENCH_DAY);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
    CHECK_EQ_U64(test, notices_bench_state()->stop_why, CHANNELS_NOTICE_WHY_NO_ANSWER);
    CHECK_EQ_U64(test, first_days(NOTICES_BENCH_NOON + 4 * NOTICES_BENCH_DAY), 0u);
    notices_bench_choose(&first_bench, NOTICES_BENCH_CHAT, 1u, NOTICES_BENCH_NOON + 8 * NOTICES_BENCH_DAY);
    CHECK_EQ_U64(test, notices_bench_state()->stop_why, 0u);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 8 * NOTICES_BENCH_DAY + 120));
    CHECK_EQ_STR(test, first_bench.sent, FIRST_WORDS);
}

static void t_notices_first_message_waits_for_the_morning(ctest_t *test) {
    first_open(FIRST_NIGHT);
    CHECK(test, !notices_bench_tick(&first_bench, FIRST_NIGHT + 120));
    CHECK(test, first_bench.wake_s > 0u && first_bench.wake_s <= FIRST_MORNING - FIRST_NIGHT);
    CHECK(test, !notices_bench_tick(&first_bench, FIRST_MORNING - 1));
    CHECK(test, notices_bench_tick(&first_bench, FIRST_MORNING));
    CHECK_EQ_STR(test, first_bench.sent, FIRST_WORDS);
}

static void t_notices_an_unsure_first_message_starts_nothing(ctest_t *test) {
    first_open(NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    notices_bench_end(&first_bench, CHANNELS_NOTICE_UNSURE, NOTICES_BENCH_NOON + 121);
    CHECK_EQ_U64(test, notices_bench_state()->is_started, 0u);
}

static void t_notices_another_chat_starts_again_and_hears_all(ctest_t *test) {
    int64_t moved = NOTICES_BENCH_NOON + 3600;
    first_open(NOTICES_BENCH_NOON);
    notices_bench_switch(&first_bench, 1u, NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    notices_bench_end(&first_bench, CHANNELS_NOTICE_UNSURE, NOTICES_BENCH_NOON + 121);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 1u);
    notices_bench_choose(&first_bench, FIRST_OTHER, 1u, moved);
    CHECK_EQ_U64(test, notices_bench_state()->told_count, 0u);
    CHECK_EQ_U64(test, notices_bench_state()->unsure, 0u);
    CHECK(test, notices_bench_tick(&first_bench, moved + 120));
    CHECK_EQ_STR(test, first_bench.sent, FIRST_WORDS);
    notices_bench_end(&first_bench, CHANNELS_NOTICE_ARRIVED, moved + 121);
    CHECK(test, notices_bench_tick(&first_bench, moved + 120 + NOTICES_GAP_S));
    CHECK_EQ_U64(test, first_bench.wanted.alerts, 1u);
    CHECK(test, strstr(first_bench.sent, "may not have arrived") == NULL);
}

static void t_notices_a_stop_ends_all_and_keeps_the_new_number(ctest_t *test) {
    first_open(NOTICES_BENCH_NOON);
    notices_bench_switch(&first_bench, 1u, NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    first_stop(CHANNELS_NOTICE_WHY_MOVED, FIRST_OTHER, NOTICES_BENCH_NOON + 121);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
    CHECK_EQ_I64(test, notices_bench_state()->settings.chat_id, NOTICES_BENCH_CHAT);
    CHECK_EQ_I64(test, notices_bench_state()->new_chat_id, FIRST_OTHER);
    notices_bench_restart(&first_bench);
    CHECK_EQ_I64(test, notices_bench_state()->new_chat_id, FIRST_OTHER);
    CHECK_EQ_U64(test, first_days(NOTICES_BENCH_NOON + 300), 0u);
}

static void t_notices_an_end_of_the_old_chat_starts_nothing(ctest_t *test) {
    channels_notice_ended old = {.result = CHANNELS_NOTICE_ARRIVED};
    first_open(NOTICES_BENCH_NOON);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 120));
    old.number = first_bench.wanted.number;
    notices_bench_choose(&first_bench, FIRST_OTHER, 1u, NOTICES_BENCH_NOON + 121);
    notices_bench_ended(&first_bench, &old, NOTICES_BENCH_NOON + 122);
    CHECK_EQ_U64(test, notices_bench_state()->is_started, 0u);
    CHECK(test, notices_bench_tick(&first_bench, NOTICES_BENCH_NOON + 300));
    CHECK_EQ_U64(test, first_bench.wanted.is_first, 1u);
}

CTEST_SUITE("notices_first",
            {"message_is_harmless", t_notices_first_message_is_harmless},
            {"alerts_follow_only_after_it_arrived", t_notices_alerts_follow_only_after_it_arrived},
            {"no_second_try_while_the_answer_is_out", t_notices_no_second_try_while_the_answer_is_out},
            {"no_second_try_after_a_stop", t_notices_no_second_try_after_a_stop},
            {"an_unsure_first_message_starts_nothing", t_notices_an_unsure_first_message_starts_nothing},
            {"message_waits_for_the_morning", t_notices_first_message_waits_for_the_morning},
            {"another_chat_starts_again_and_hears_all", t_notices_another_chat_starts_again_and_hears_all},
            {"a_stop_ends_all_and_keeps_the_new_number", t_notices_a_stop_ends_all_and_keeps_the_new_number},
            {"an_end_of_the_old_chat_starts_nothing", t_notices_an_end_of_the_old_chat_starts_nothing})
