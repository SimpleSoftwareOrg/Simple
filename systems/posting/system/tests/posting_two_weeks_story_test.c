#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

static char story_week_one[TWO_WEEKS_HEX_MAX];
static char story_week_two[TWO_WEEKS_HEX_MAX];

static void two_weeks_story_run_day(ctest_t *test, int32_t day_index, const char *show_post) {
    two_weeks_advance_to(test, two_weeks_local_utc(day_index, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(day_index, 9, 0));
    two_weeks_morning(test, show_post);
    two_weeks_advance_to(test, two_weeks_local_utc(day_index + 1, 0, 0));
}

static void two_weeks_story_cutover(ctest_t *test) {
    CHECK(test, !two_weeks_set_test_bot(test, false));
    CHECK(test, strstr(two_weeks_state()->reply, "A channel keeps its bot") != NULL);
    CHECK(test, two_weeks_withdraw(test, story_week_one));
    two_weeks_drain_now(test);
    CHECK(test, two_weeks_switch(test, false));
    two_weeks_set_key(test, TWO_WEEKS_KEY_LIVE, CHANNELS_KEY_SET);
    CHECK(test, two_weeks_set_test_bot(test, false));
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_REAL_CHAT));
    CHECK(test, two_weeks_switch(test, true));
}

static void two_weeks_story_plan_week_one(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-2027-01-04", .start_utc = two_weeks_local_utc(0, 0, 0),
                                  .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(story_week_one, two_weeks_state()->last_post, sizeof story_week_one);
    CHECK(test, two_weeks_approve(test, story_week_one, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, strstr(two_weeks_state()->show_reply, "with the TEST bot") != NULL);
    CHECK(test, two_weeks_schedule_utc(test, story_week_one, two_weeks_local_utc(1, 18, 0)));
}

static void two_weeks_story_plan_week_two(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-2027-01-11", .start_utc = two_weeks_local_utc(7, 0, 0),
                                  .text = TWO_WEEKS_WEEK_TWO_TEXT, .pic = TWO_WEEKS_PIC_TWO};
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(story_week_two, two_weeks_state()->last_post, sizeof story_week_two);
    CHECK(test, two_weeks_approve(test, story_week_two, TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY));
    CHECK(test, strstr(two_weeks_state()->show_reply, "with the TEST bot") == NULL);
    CHECK(test, two_weeks_schedule_utc(test, story_week_two, two_weeks_local_utc(8, 18, 0)));
}

static void two_weeks_story_week_one_days(ctest_t *test) {
    two_weeks_advance_to(test, two_weeks_local_utc(0, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(0, 9, 0));
    two_weeks_morning(test, NULL);
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    two_weeks_story_plan_week_one(test);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 0, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 9, 0));
    two_weeks_morning(test, story_week_one);
    CHECK(test, strstr(two_weeks_state()->show_reply, "state: scheduled") != NULL);
    CHECK(test, strstr(two_weeks_state()->show_reply, "with the TEST bot") != NULL);
    two_weeks_advance_to(test, two_weeks_local_utc(2, 0, 0));
    two_weeks_story_run_day(test, 2, story_week_one);
    two_weeks_advance_to(test, two_weeks_local_utc(3, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(3, 9, 0));
    two_weeks_morning(test, story_week_one);
    two_weeks_advance_to(test, two_weeks_local_utc(3, 12, 0));
    CHECK(test, two_weeks_edit(test, story_week_one, TWO_WEEKS_WEEK_ONE_EDIT));
    CHECK(test, two_weeks_approve(test, story_week_one, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    two_weeks_drain_now(test);
    two_weeks_advance_to(test, two_weeks_local_utc(4, 0, 0));
}

static void two_weeks_story_week_two_days(ctest_t *test) {
    two_weeks_advance_to(test, two_weeks_local_utc(7, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(7, 9, 0));
    two_weeks_morning(test, NULL);
    two_weeks_advance_to(test, two_weeks_local_utc(7, 11, 0));
    two_weeks_story_plan_week_two(test);
    two_weeks_advance_to(test, two_weeks_local_utc(8, 0, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(8, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(8, 9, 0));
    two_weeks_morning(test, story_week_two);
    CHECK(test, strstr(two_weeks_state()->show_reply, "state: scheduled") != NULL);
    CHECK(test, strstr(two_weeks_state()->show_reply, "with the TEST bot") == NULL);
    two_weeks_advance_to(test, two_weeks_local_utc(9, 0, 0));
    two_weeks_story_run_day(test, 9, story_week_two);
    two_weeks_advance_to(test, two_weeks_local_utc(10, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(10, 9, 0));
    two_weeks_morning(test, story_week_two);
    two_weeks_advance_to(test, two_weeks_local_utc(10, 12, 0));
    CHECK(test, two_weeks_edit(test, story_week_two, TWO_WEEKS_WEEK_TWO_EDIT));
    CHECK(test, two_weeks_approve(test, story_week_two, TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY));
    two_weeks_drain_now(test);
    two_weeks_advance_to(test, two_weeks_local_utc(11, 0, 0));
}

static void t_two_weeks_full_story(ctest_t *test) {
    const two_weeks_expected_call expected[5] = {
        {two_weeks_local_utc(1, 18, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT},
        {two_weeks_local_utc(3, 12, 0), "editMessageCaption", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_EDIT},
        {two_weeks_local_utc(6, 12, 0), "deleteMessage", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, ""},
        {two_weeks_local_utc(8, 18, 0), "sendPhoto", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY, TWO_WEEKS_WEEK_TWO_TEXT},
        {two_weeks_local_utc(10, 12, 0), "editMessageCaption", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY, TWO_WEEKS_WEEK_TWO_EDIT}
    };
    two_weeks_open_sunday(test, true);
    CHECK_EQ_U64(test, two_weeks_count_staff_with("Simple will write here"), 1u);
    two_weeks_story_week_one_days(test);
    two_weeks_story_run_day(test, 4, story_week_one);
    two_weeks_story_run_day(test, 5, story_week_one);
    two_weeks_advance_to(test, two_weeks_local_utc(6, 4, 0));
    two_weeks_restart(test);
    two_weeks_advance_to(test, two_weeks_local_utc(6, 9, 0));
    two_weeks_morning(test, story_week_one);
    two_weeks_advance_to(test, two_weeks_local_utc(6, 12, 0));
    two_weeks_story_cutover(test);
    two_weeks_advance_to(test, two_weeks_local_utc(7, 0, 0));
    two_weeks_story_week_two_days(test);
    two_weeks_story_run_day(test, 11, story_week_two);
    two_weeks_story_run_day(test, 12, story_week_two);
    two_weeks_story_run_day(test, 13, story_week_two);
    two_weeks_expect_calls(test, expected, 5u);
    two_weeks_check_replay(test, story_week_two);
}

static void t_two_weeks_planned_before_change(ctest_t *test) {
    two_weeks_draft_spec draft = {.key = "week-2027-01-11", .start_utc = two_weeks_local_utc(7, 0, 0),
                                  .text = TWO_WEEKS_WEEK_TWO_TEXT, .pic = TWO_WEEKS_PIC_TWO};
    const two_weeks_expected_call expected[1] = {
        {two_weeks_local_utc(9, 18, 0), "sendPhoto", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_TWO_TEXT}
    };
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(5, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(story_week_two, two_weeks_state()->last_post, sizeof story_week_two);
    CHECK(test, two_weeks_approve(test, story_week_two, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, story_week_two, two_weeks_local_utc(8, 18, 0)));
    two_weeks_advance_to(test, two_weeks_local_utc(6, 12, 0));
    CHECK(test, !two_weeks_set_test_bot(test, false));
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_REAL_CHAT));
    two_weeks_drain_now(test);
    two_weeks_morning(test, story_week_two);
    CHECK(test, strstr(two_weeks_state()->alerts_reply, "approval_lost") != NULL);
    CHECK(test, strstr(two_weeks_state()->show_reply, "plan lost") != NULL);
    two_weeks_story_run_day(test, 7, story_week_two);
    two_weeks_story_run_day(test, 8, story_week_two);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    two_weeks_advance_to(test, two_weeks_local_utc(9, 10, 0));
    CHECK(test, two_weeks_approve(test, story_week_two, TWO_WEEKS_REAL_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, story_week_two, two_weeks_local_utc(9, 18, 0)));
    two_weeks_advance_to(test, two_weeks_local_utc(10, 0, 0));
    two_weeks_expect_calls(test, expected, 1u);
    CHECK_EQ_U64(test, two_weeks_count_calls_to(TWO_WEEKS_TEST_CHAT), 0u);
    two_weeks_check_replay(test, story_week_two);
}

CTEST_SUITE("posting_two_weeks_story",
            {"full_story", t_two_weeks_full_story},
            {"planned_before_change", t_two_weeks_planned_before_change})
