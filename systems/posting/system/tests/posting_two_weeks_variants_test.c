#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

static char var_post_hex[TWO_WEEKS_HEX_MAX];
static char var_pub_hex[TWO_WEEKS_HEX_MAX];

static void two_weeks_var_run_day(ctest_t *test, int32_t day_index, const char *show_post) {
    two_weeks_advance_to(test, two_weeks_local_utc(day_index, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(day_index, 9, 0));
    two_weeks_morning(test, show_post);
    two_weeks_advance_to(test, two_weeks_local_utc(day_index + 1, 0, 0));
}

static void two_weeks_var_plan_post(ctest_t *test, const char *key, int64_t due_utc) {
    two_weeks_draft_spec draft = {.key = key, .start_utc = two_weeks_local_utc(0, 0, 0),
                                  .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(var_post_hex, two_weeks_state()->last_post, sizeof var_post_hex);
    CHECK(test, two_weeks_approve(test, var_post_hex, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, var_post_hex, due_utc));
}

static void t_two_weeks_lost_answer_online(ctest_t *test) {
    const two_weeks_expected_call expected[1] = {
        {two_weeks_local_utc(1, 18, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_state()->check_alerts_once = 1u;
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_LOST;
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    two_weeks_var_plan_post(test, "week-lost-online", two_weeks_local_utc(1, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(2, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(2, 9, 0));
    two_weeks_morning(test, var_post_hex);
    CHECK(test, strstr(two_weeks_state()->alerts_reply, "action=resolve") != NULL);
    CHECK(test, two_weeks_find_pub_in_alerts(var_pub_hex));
    two_weeks_advance_to(test, two_weeks_local_utc(2, 10, 0));
    CHECK(test, two_weeks_resolve(test, var_pub_hex, "online", "101"));
    two_weeks_var_run_day(test, 3, var_post_hex);
    CHECK(test, strstr(two_weeks_state()->show_reply, "live") != NULL);
    two_weeks_expect_calls(test, expected, 1u);
    CHECK_EQ_U64(test, two_weeks_state()->told_count, 2u);
    two_weeks_check_replay(test, var_post_hex);
}

static void t_two_weeks_lost_answer_not_online_resend(ctest_t *test) {
    const two_weeks_expected_call expected[2] = {
        {two_weeks_local_utc(1, 18, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT},
        {two_weeks_local_utc(2, 12, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_LOST;
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    two_weeks_var_plan_post(test, "week-lost-not-online", two_weeks_local_utc(1, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(2, 9, 0));
    two_weeks_morning(test, var_post_hex);
    CHECK(test, two_weeks_find_pub_in_alerts(var_pub_hex));
    two_weeks_advance_to(test, two_weeks_local_utc(2, 10, 0));
    CHECK(test, two_weeks_resolve(test, var_pub_hex, "not_online", NULL));
    two_weeks_advance_to(test, two_weeks_local_utc(2, 12, 0));
    CHECK(test, two_weeks_withdraw(test, var_post_hex));
    CHECK(test, two_weeks_edit(test, var_post_hex, TWO_WEEKS_WEEK_ONE_TEXT));
    CHECK(test, two_weeks_approve(test, var_post_hex, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_OK;
    two_weeks_state()->allow_resend = 1u;
    CHECK(test, two_weeks_schedule_at(test, var_post_hex, "now"));
    two_weeks_drain_now(test);
    two_weeks_expect_calls(test, expected, 2u);
    two_weeks_check_replay(test, var_post_hex);
}

static void t_two_weeks_lost_answer_send_again(ctest_t *test) {
    const two_weeks_expected_call expected[2] = {
        {two_weeks_local_utc(1, 18, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT},
        {two_weeks_local_utc(1, 19, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_LOST;
    two_weeks_state()->allow_resend = 1u;
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    two_weeks_var_plan_post(test, "week-lost-again", two_weeks_local_utc(1, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 19, 0));
    two_weeks_morning(test, var_post_hex);
    CHECK(test, two_weeks_find_pub_in_alerts(var_pub_hex));
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_OK;
    CHECK(test, two_weeks_resolve(test, var_pub_hex, "send_again", NULL));
    two_weeks_drain_now(test);
    two_weeks_expect_calls(test, expected, 2u);
    two_weeks_check_replay(test, var_post_hex);
}

static void t_two_weeks_pause_40_min_across_restart(ctest_t *test) {
    const two_weeks_expected_call expected[2] = {
        {two_weeks_local_utc(1, 18, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT},
        {two_weeks_local_utc(1, 18, 40), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_PAUSE_40;
    two_weeks_state()->allow_resend = 1u;
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    two_weeks_var_plan_post(test, "week-pause-40", two_weeks_local_utc(1, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 15));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 1u);
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 35));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 1u);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 40));
    two_weeks_drain_now(test);
    two_weeks_expect_calls(test, expected, 2u);
    two_weeks_check_replay(test, var_post_hex);
}

static void t_two_weeks_late_approval_and_no_approval(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-no-approval", .start_utc = two_weeks_local_utc(0, 0, 0),
                                  .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    two_weeks_draft_spec late = {.key = "week-late-approval", .start_utc = two_weeks_local_utc(0, 0, 0),
                                 .text = TWO_WEEKS_WEEK_TWO_TEXT, .pic = TWO_WEEKS_PIC_TWO};
    const two_weeks_expected_call expected[1] = {
        {two_weeks_local_utc(1, 18, 20), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_TWO_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    CHECK(test, two_weeks_compose(test, &late));
    memcpy(var_post_hex, two_weeks_state()->last_post, sizeof var_post_hex);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 20));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    CHECK(test, two_weeks_approve(test, var_post_hex, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_at(test, var_post_hex, "now"));
    two_weeks_drain_now(test);
    two_weeks_var_run_day(test, 2, var_post_hex);
    two_weeks_expect_calls(test, expected, 1u);
    two_weeks_check_replay(test, var_post_hex);
}

static void t_two_weeks_alert_told_once_across_restarts(ctest_t *test) {
    uint32_t staff_after_first;
    two_weeks_open_sunday(test, true);
    two_weeks_state()->check_alerts_once = 1u;
    two_weeks_state()->answer_mode = TWO_WEEKS_ANSWER_LOST;
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    two_weeks_var_plan_post(test, "week-alert-once", two_weeks_local_utc(1, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 20, 0));
    CHECK(test, two_weeks_state()->staff_count >= 2u);
    staff_after_first = two_weeks_state()->staff_count;
    two_weeks_var_run_day(test, 2, var_post_hex);
    two_weeks_var_run_day(test, 3, var_post_hex);
    two_weeks_var_run_day(test, 4, var_post_hex);
    CHECK_EQ_U64(test, two_weeks_state()->staff_count, staff_after_first);
    CHECK_EQ_U64(test, two_weeks_state()->told_count, 2u);
    two_weeks_check_replay(test, var_post_hex);
}

CTEST_SUITE("posting_two_weeks_variants",
            {"lost_answer_online", t_two_weeks_lost_answer_online},
            {"lost_answer_not_online_resend", t_two_weeks_lost_answer_not_online_resend},
            {"lost_answer_send_again", t_two_weeks_lost_answer_send_again},
            {"pause_40_min_across_restart", t_two_weeks_pause_40_min_across_restart},
            {"late_approval_and_no_approval", t_two_weeks_late_approval_and_no_approval},
            {"alert_told_once_across_restarts", t_two_weeks_alert_told_once_across_restarts})
