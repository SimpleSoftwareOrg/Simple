#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

static char chg_post_hex[TWO_WEEKS_HEX_MAX];

static void two_weeks_chg_run_day(ctest_t *test, int32_t day_index, const char *show_post) {
    two_weeks_advance_to(test, two_weeks_local_utc(day_index, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(day_index, 9, 0));
    two_weeks_morning(test, show_post);
    two_weeks_advance_to(test, two_weeks_local_utc(day_index + 1, 0, 0));
}

static void two_weeks_chg_plan_real(ctest_t *test, const char *key, int64_t due_utc) {
    two_weeks_draft_spec draft = {.key = key, .start_utc = two_weeks_local_utc(7, 0, 0),
                                  .text = TWO_WEEKS_WEEK_TWO_TEXT, .pic = TWO_WEEKS_PIC_TWO};
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(chg_post_hex, two_weeks_state()->last_post, sizeof chg_post_hex);
    CHECK(test, two_weeks_approve(test, chg_post_hex, TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY));
    CHECK(test, two_weeks_schedule_utc(test, chg_post_hex, due_utc));
}

static void t_two_weeks_real_key_missing_until_tuesday(ctest_t *test) {
    const two_weeks_expected_call expected[2] = {
        {two_weeks_local_utc(8, 18, 0), "sendPhoto", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY, TWO_WEEKS_WEEK_TWO_TEXT},
        {two_weeks_local_utc(8, 19, 5), "sendPhoto", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY, TWO_WEEKS_WEEK_TWO_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(6, 12, 0));
    CHECK(test, two_weeks_switch(test, false));
    CHECK(test, two_weeks_set_test_bot(test, false));
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_REAL_CHAT));
    CHECK(test, two_weeks_switch(test, true));
    two_weeks_advance_to(test, two_weeks_local_utc(7, 11, 0));
    two_weeks_chg_plan_real(test, "week-missing-key", two_weeks_local_utc(8, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(8, 9, 0));
    two_weeks_morning(test, chg_post_hex);
    CHECK(test, strstr(two_weeks_state()->show_reply, "state: scheduled") != NULL);
    two_weeks_advance_to(test, two_weeks_local_utc(8, 18, 10));
    two_weeks_morning(test, chg_post_hex);
    CHECK(test, strstr(two_weeks_state()->alerts_reply, "channel_halted") != NULL);
    two_weeks_advance_to(test, two_weeks_local_utc(8, 19, 0));
    two_weeks_set_key(test, TWO_WEEKS_KEY_LIVE, CHANNELS_KEY_SET);
    two_weeks_advance_to(test, two_weeks_local_utc(8, 19, 5));
    CHECK(test, two_weeks_switch(test, true));
    two_weeks_drain_now(test);
    two_weeks_expect_calls(test, expected, 2u);
    two_weeks_check_replay(test, chg_post_hex);
}

static void t_two_weeks_channel_switched_off_over_send(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-switch-off", .start_utc = two_weeks_local_utc(0, 0, 0),
                                  .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    const two_weeks_expected_call expected[1] = {
        {two_weeks_local_utc(2, 9, 5), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(chg_post_hex, two_weeks_state()->last_post, sizeof chg_post_hex);
    CHECK(test, two_weeks_approve(test, chg_post_hex, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, chg_post_hex, two_weeks_local_utc(1, 18, 0)));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 17, 0));
    CHECK(test, two_weeks_switch(test, false));
    two_weeks_advance_to(test, two_weeks_local_utc(2, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(2, 9, 0));
    two_weeks_morning(test, chg_post_hex);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    two_weeks_advance_to(test, two_weeks_local_utc(2, 9, 5));
    CHECK(test, two_weeks_switch(test, true));
    two_weeks_drain_now(test);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    CHECK(test, two_weeks_schedule_at(test, chg_post_hex, "now"));
    two_weeks_drain_now(test);
    two_weeks_expect_calls(test, expected, 1u);
    two_weeks_check_replay(test, chg_post_hex);
}

static void t_two_weeks_clock_stalled_three_hours(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-clock-stall", .start_utc = two_weeks_local_utc(0, 0, 0),
                                  .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    const two_weeks_expected_call expected[1] = {
        {two_weeks_local_utc(1, 20, 55), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(chg_post_hex, two_weeks_state()->last_post, sizeof chg_post_hex);
    CHECK(test, two_weeks_approve(test, chg_post_hex, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, chg_post_hex, two_weeks_local_utc(1, 18, 0)));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 17, 55));
    two_weeks_stall_to(test, two_weeks_local_utc(1, 20, 55));
    two_weeks_drain_now(test);
    two_weeks_expect_calls(test, expected, 1u);
    two_weeks_chg_run_day(test, 2, chg_post_hex);
    two_weeks_check_replay(test, chg_post_hex);
}

static void two_weeks_chg_undo_redo_dest(ctest_t *test) {
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_REAL_CHAT));
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT));
    two_weeks_drain_now(test);
    two_weeks_morning(test, chg_post_hex);
    CHECK(test, strstr(two_weeks_state()->alerts_reply, "approval_lost") != NULL);
    CHECK(test, strstr(two_weeks_state()->show_reply, "plan lost") != NULL);
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_REAL_CHAT));
}

static void t_two_weeks_change_undone_and_redone(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-undo-redo", .start_utc = two_weeks_local_utc(7, 0, 0),
                                  .text = TWO_WEEKS_WEEK_TWO_TEXT, .pic = TWO_WEEKS_PIC_TWO};
    const two_weeks_expected_call expected[1] = {
        {two_weeks_local_utc(9, 18, 0), "sendPhoto", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_TWO_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(5, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(chg_post_hex, two_weeks_state()->last_post, sizeof chg_post_hex);
    CHECK(test, two_weeks_approve(test, chg_post_hex, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, chg_post_hex, two_weeks_local_utc(8, 18, 0)));
    two_weeks_advance_to(test, two_weeks_local_utc(6, 12, 0));
    two_weeks_chg_undo_redo_dest(test);
    two_weeks_chg_run_day(test, 7, chg_post_hex);
    two_weeks_chg_run_day(test, 8, chg_post_hex);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    two_weeks_advance_to(test, two_weeks_local_utc(9, 10, 0));
    CHECK(test, two_weeks_approve(test, chg_post_hex, TWO_WEEKS_REAL_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, chg_post_hex, two_weeks_local_utc(9, 18, 0)));
    two_weeks_advance_to(test, two_weeks_local_utc(10, 0, 0));
    two_weeks_expect_calls(test, expected, 1u);
    CHECK_EQ_U64(test, two_weeks_count_calls_to(TWO_WEEKS_TEST_CHAT), 0u);
    two_weeks_check_replay(test, chg_post_hex);
}

CTEST_SUITE("posting_two_weeks_changes",
            {"real_key_missing_until_tuesday", t_two_weeks_real_key_missing_until_tuesday},
            {"channel_switched_off_over_send", t_two_weeks_channel_switched_off_over_send},
            {"clock_stalled_three_hours", t_two_weeks_clock_stalled_three_hours},
            {"change_undone_and_redone", t_two_weeks_change_undone_and_redone})
