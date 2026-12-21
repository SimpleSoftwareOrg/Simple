#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static void t_reply_rules_window_closed_ignores_zero_and_negative(ctest_t *test) {
    int64_t closes = 1234;
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, 0, 0, &closes), 0);
    CHECK_EQ_I64(test, closes, 0);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, -5, -1, &closes), 0);
    CHECK_EQ_I64(test, closes, 0);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(99, 100, 0, &closes), 0);
    CHECK_EQ_I64(test, closes, 0);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(99, 0, 100, &closes), 0);
    CHECK_EQ_I64(test, closes, 0);
}

static void t_reply_rules_window_closed_record_edge(ctest_t *test) {
    int64_t closes = 0;
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, 100, 0, &closes), 17);
    CHECK_EQ_I64(test, closes, 100);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(99, 100, 0, &closes), 0);
    CHECK_EQ_I64(test, closes, 0);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, 100, 0, NULL), 17);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(101, 100, 200, &closes), 17);
    CHECK_EQ_I64(test, closes, 100);
}

static void t_reply_rules_window_closed_channel_edge(ctest_t *test) {
    int64_t closes = 0;
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(150, 0, 150, &closes), 12);
    CHECK_EQ_I64(test, closes, 150);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(149, 0, 150, &closes), 0);
    CHECK_EQ_I64(test, closes, 0);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(150, 0, 150, NULL), 12);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(150, 200, 100, &closes), 12);
    CHECK_EQ_I64(test, closes, 100);
}

static void t_reply_rules_window_closed_tie_prefers_record(ctest_t *test) {
    int64_t closes = 0;
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, 100, 100, &closes), 17);
    CHECK_EQ_I64(test, closes, 100);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, 100, 101, &closes), 17);
    CHECK_EQ_I64(test, closes, 100);
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(100, 101, 100, &closes), 12);
    CHECK_EQ_I64(test, closes, 100);
}

static void t_reply_rules_window_effective_close_limits(ctest_t *test) {
    int64_t closes = 1234;
    CHECK(test, !mail_reply_pick_effective_close(0, 0, &closes));
    CHECK_EQ_I64(test, closes, 1234);
    CHECK(test, !mail_reply_pick_effective_close(-5, -1, &closes));
    CHECK_EQ_I64(test, closes, 1234);
    CHECK(test, mail_reply_pick_effective_close(100, 0, &closes));
    CHECK_EQ_I64(test, closes, 100);
    CHECK(test, mail_reply_pick_effective_close(0, 200, &closes));
    CHECK_EQ_I64(test, closes, 200);
    CHECK(test, mail_reply_pick_effective_close(-5, 200, NULL));
}

static void t_reply_rules_window_effective_close_picks_earlier(ctest_t *test) {
    int64_t closes = 0;
    CHECK(test, mail_reply_pick_effective_close(100, 200, &closes));
    CHECK_EQ_I64(test, closes, 100);
    CHECK(test, mail_reply_pick_effective_close(200, 100, &closes));
    CHECK_EQ_I64(test, closes, 100);
    CHECK(test, mail_reply_pick_effective_close(100, 100, &closes));
    CHECK_EQ_I64(test, closes, 100);
    CHECK(test, mail_reply_pick_effective_close(200, 0, &closes));
    CHECK_EQ_I64(test, closes, 200);
}

static void t_reply_rules_window_bump_counter_saturates(ctest_t *test) {
    uint32_t counter = 0;
    mail_reply_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 1);
    counter = 4294967294U;
    mail_reply_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 4294967295U);
    mail_reply_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 4294967295U);
}

CTEST_SUITE("reply_rules_window",
            {"closed_ignores_zero_and_negative", t_reply_rules_window_closed_ignores_zero_and_negative},
            {"closed_record_edge", t_reply_rules_window_closed_record_edge},
            {"closed_channel_edge", t_reply_rules_window_closed_channel_edge},
            {"closed_tie_prefers_record", t_reply_rules_window_closed_tie_prefers_record},
            {"effective_close_limits", t_reply_rules_window_effective_close_limits},
            {"effective_close_picks_earlier", t_reply_rules_window_effective_close_picks_earlier},
            {"bump_counter_saturates", t_reply_rules_window_bump_counter_saturates})
