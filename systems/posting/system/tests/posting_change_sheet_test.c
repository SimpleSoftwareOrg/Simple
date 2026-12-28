#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

enum { SHEET_WORDS = 4, SHEET_ARGS = 256, SHEET_TOOL_SETUP = 9, SHEET_TOOL_IDS = 13, SHEET_TOOL_STATUS = 3, SHEET_TOOL_KEYS = 4 };

enum { SHEET_NO_POST = 0, SHEET_TRIAL = 1, SHEET_PLANNED = 2, SHEET_POSTS = 3 };

typedef struct sheet_step {
    const char *args;
    const char *says[SHEET_WORDS];
    uint16_t slot;
    uint16_t tool;
    uint8_t post;
    uint8_t is_refused;
    uint8_t is_owner;
    uint8_t reserved;
} sheet_step;

static char sheet_posts[SHEET_POSTS][TWO_WEEKS_HEX_MAX];

static void sheet_says(ctest_t *test, const char *answer, const char *words) {
    const bool is_said = strstr(answer, words) != NULL;
    if (!is_said) (void)fprintf(stderr, "the sheet quotes \"%s\", the answer is \"%s\"\n", words, answer);
    CHECK(test, is_said);
}

static void sheet_play(ctest_t *test, const sheet_step *step) {
    char args[SHEET_ARGS];
    bool is_taken;
    if (step->post != SHEET_NO_POST) (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", sheet_posts[step->post], step->args);
    else (void)snprintf(args, sizeof args, "{%s}", step->args);
    is_taken = step->is_owner != 0 ? two_weeks_call(test, step->slot, step->tool, args) : two_weeks_call_as(test, TWO_WEEKS_APPROVER, step->tool, args);
    CHECK(test, is_taken == (step->is_refused == 0));
    for (size_t index = 0; index < SHEET_WORDS && step->says[index] != NULL; index++) sheet_says(test, two_weeks_state()->reply, step->says[index]);
}

static void sheet_plan(ctest_t *test, uint8_t post, const two_weeks_draft_spec *draft, int64_t due_utc) {
    CHECK(test, two_weeks_compose(test, draft));
    memcpy(sheet_posts[post], two_weeks_state()->last_post, sizeof sheet_posts[post]);
    CHECK(test, two_weeks_approve(test, sheet_posts[post], TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, sheet_posts[post], due_utc));
}

static void sheet_open(ctest_t *test) {
    const two_weeks_draft_spec trial = {.key = "week-2027-01-04", .start_utc = two_weeks_local_utc(0, 0, 0),
                                        .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    const two_weeks_draft_spec next = {.key = "week-2027-01-11", .start_utc = two_weeks_local_utc(7, 0, 0),
                                       .text = TWO_WEEKS_WEEK_TWO_TEXT, .pic = TWO_WEEKS_PIC_TWO};
    two_weeks_open_sunday(test, true);
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    sheet_plan(test, SHEET_TRIAL, &trial, two_weeks_local_utc(1, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(5, 11, 0));
    sheet_plan(test, SHEET_PLANNED, &next, two_weeks_local_utc(8, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(6, 12, 0));
}

static const sheet_step SHEET_BOT_REFUSED = {
    .args = "\"kind\":\"test_account\",\"channel\":1,\"enabled\":false", .slot = EDITORIAL_SCOPE, .tool = TWO_WEEKS_TOOL_RULE, .is_owner = 1,
    .is_refused = 1,
    .says = {"Refused: nothing was changed. A channel keeps its bot while posts of it are under way.", "The first one: call show with post_id="}};
static const sheet_step SHEET_BOT = {
    .args = "\"kind\":\"test_account\",\"channel\":1,\"enabled\":false", .slot = EDITORIAL_SCOPE, .tool = TWO_WEEKS_TOOL_RULE, .is_owner = 1,
    .says = {"Channel 1 posts with the live bot (key TELEGRAM_BOT_TOKEN). A post approved for the test bot needs a new approval."}};
static const sheet_step SHEET_WITHDRAW_TRIAL = {
    .args = ",\"reason_code\":1", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_WITHDRAW, .post = SHEET_TRIAL, .says = {"Withdrawn post "}};
static const sheet_step SHEET_TRIAL_IS_GONE = {
    .args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_SHOW, .post = SHEET_TRIAL, .says = {"\nstate: withdrawn\n", " state=withdrawn\n"}};
static const sheet_step SHEET_WITHDRAW_PLANNED = {
    .args = ",\"reason_code\":1", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_WITHDRAW, .post = SHEET_PLANNED, .says = {"Withdrawn post "}};
static const sheet_step SHEET_NOTHING_WAITS = {.args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_WAITING, .says = {"waiting: 0"}};
static const sheet_step SHEET_NO_ALERT = {.args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_ALERTS, .says = {"alerts: 0 dropped=0"}};
static const sheet_step SHEET_OFF = {
    .args = "\"channel\":1,\"enabled\":false", .slot = CHANNELS_SCOPE, .tool = TWO_WEEKS_TOOL_SWITCH, .is_owner = 1, .says = {"Updated publish switch."}};
static const sheet_step SHEET_IS_OFF = {
    .args = "", .slot = CHANNELS_SCOPE, .tool = SHEET_TOOL_STATUS, .is_owner = 1, .says = {"ch=1 mode=api switch=off halted=no"}};
static const sheet_step SHEET_KEYS = {
    .args = "", .slot = CHANNELS_SCOPE, .tool = SHEET_TOOL_KEYS, .is_owner = 1,
    .says = {"Values are never shown.", "Not set can also mean that the key stands only in the server's credentials file."}};
static const sheet_step SHEET_PLACE = {
    .args = "\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1002220003331\"}]", .slot = EDITORIAL_SCOPE,
    .tool = SHEET_TOOL_IDS, .is_owner = 1, .says = {"Updated route ids (hash logged)."}};
static const sheet_step SHEET_NO_TEST_BOT = {
    .args = "\"section\":\"channels\"", .slot = EDITORIAL_SCOPE, .tool = SHEET_TOOL_SETUP, .is_owner = 1,
    .says = {"  ch=1 mode=1 enabled=1 desc=1 service=1 ids=1"}};
static const sheet_step SHEET_ON = {
    .args = "\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true", .slot = CHANNELS_SCOPE, .tool = TWO_WEEKS_TOOL_SWITCH, .is_owner = 1,
    .says = {"Updated publish switch."}};
static const sheet_step SHEET_IS_ON = {
    .args = "", .slot = CHANNELS_SCOPE, .tool = SHEET_TOOL_STATUS, .is_owner = 1, .says = {"ch=1 mode=api switch=on halted=no why=none"}};
static const sheet_step SHEET_HELD_BY_THE_STOP = {
    .args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_SHOW, .post = SHEET_PLANNED,
    .says = {"\nstate: scheduled\n",
             "as things stand: nothing goes out while publishing is switched off; when it is switched on in time, it goes out by itself on"}};

static const sheet_step SHEET_IS_LIVE = {
    .args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_SHOW, .post = SHEET_PLANNED, .says = {"\nstate: live\n"}};

static void sheet_play_all(ctest_t *test, const sheet_step *const *steps, size_t count) {
    for (size_t index = 0; index < count; index++) {
        sheet_play(test, steps[index]);
        two_weeks_drain_now(test);
    }
}

static void sheet_change(ctest_t *test) {
    static const sheet_step *const FIRST[] = {&SHEET_BOT_REFUSED, &SHEET_WITHDRAW_TRIAL, &SHEET_TRIAL_IS_GONE, &SHEET_WITHDRAW_PLANNED,
                                              &SHEET_NOTHING_WAITS, &SHEET_NO_ALERT, &SHEET_OFF, &SHEET_IS_OFF};
    static const sheet_step *const THEN[] = {&SHEET_KEYS, &SHEET_BOT, &SHEET_PLACE, &SHEET_NO_TEST_BOT, &SHEET_ON, &SHEET_IS_ON, &SHEET_NO_ALERT};
    sheet_play_all(test, FIRST, sizeof FIRST / sizeof FIRST[0]);
    two_weeks_set_key(test, TWO_WEEKS_KEY_LIVE, CHANNELS_KEY_SET);
    sheet_play_all(test, THEN, sizeof THEN / sizeof THEN[0]);
    CHECK(test, strstr(two_weeks_state()->reply, "account=TEST") == NULL);
}

static void sheet_plan_the_first_real_one(ctest_t *test) {
    static const char place[] = "goes to the channel's main place, no place is set for brand 1 (chat ending in 3331), as a feed post";
    CHECK(test, two_weeks_edit(test, sheet_posts[SHEET_PLANNED], TWO_WEEKS_WEEK_TWO_EDIT));
    CHECK(test, two_weeks_approve(test, sheet_posts[SHEET_PLANNED], TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY));
    sheet_says(test, two_weeks_state()->show_reply, place);
    CHECK(test, strstr(two_weeks_state()->show_reply, "TEST bot") == NULL);
    sheet_says(test, two_weeks_state()->reply, place);
    CHECK(test, strstr(two_weeks_state()->reply, "TEST bot") == NULL);
    CHECK(test, two_weeks_schedule_at(test, sheet_posts[SHEET_PLANNED], "2027-01-12 18:00"));
    sheet_says(test, two_weeks_state()->reply, "This post goes out on weekly_bot: Tuesday, 12 January 2027 at 18:00 venue time");
}

static void t_the_change_to_the_real_channel(ctest_t *test) {
    const two_weeks_expected_call expected[3] = {
        {two_weeks_local_utc(1, 18, 0), "sendPhoto", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, TWO_WEEKS_WEEK_ONE_TEXT},
        {two_weeks_local_utc(6, 12, 0), "deleteMessage", TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY, ""},
        {two_weeks_local_utc(8, 18, 0), "sendPhoto", TWO_WEEKS_REAL_CHAT, TWO_WEEKS_LIVE_KEY, TWO_WEEKS_WEEK_TWO_EDIT}
    };
    sheet_open(test);
    sheet_change(test);
    sheet_plan_the_first_real_one(test);
    two_weeks_advance_to(test, two_weeks_local_utc(8, 18, 0));
    two_weeks_advance_to(test, two_weeks_local_utc(9, 0, 0));
    two_weeks_expect_calls(test, expected, 3u);
    sheet_play(test, &SHEET_IS_LIVE);
}

static void t_the_stop_holds_everything(ctest_t *test) {
    uint32_t before;
    sheet_open(test);
    sheet_change(test);
    sheet_plan_the_first_real_one(test);
    before = two_weeks_state()->call_count;
    sheet_play(test, &SHEET_OFF);
    sheet_play(test, &SHEET_HELD_BY_THE_STOP);
    sheet_play(test, &SHEET_WITHDRAW_PLANNED);
    sheet_play(test, &SHEET_NOTHING_WAITS);
    two_weeks_advance_to(test, two_weeks_local_utc(9, 0, 0));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, before);
    sheet_play(test, &SHEET_ON);
    two_weeks_advance_to(test, two_weeks_local_utc(10, 0, 0));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, before);
}

static void t_a_post_planned_before_has_to_be_approved_again(ctest_t *test) {
    const sheet_step shown = {.args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_SHOW, .post = SHEET_PLANNED,
                              .says = {"\nstate: stale\n", "after this post was approved, the place this post goes to was changed on",
                                       "To post it after all, approve it again, then call schedule."}};
    const sheet_step told = {.args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_ALERTS,
                             .says = {"alerts: 1 dropped=0\nalert kind=approval_lost ",
                                      " do=look at it with show, then approve it and schedule it again; or withdraw it; "
                                      "at the end switch publishing on with switch_set"}};
    static const sheet_step *const FIRST[] = {&SHEET_WITHDRAW_TRIAL, &SHEET_OFF, &SHEET_BOT_REFUSED, &SHEET_PLACE};
    const sheet_step waits = {.args = "", .slot = EDITORIAL_SCOPE, .tool = POSTING_TOOL_WAITING,
                              .says = {"waiting: 1\npost ", " state=stale ", " action=approve "}};
    uint32_t before;
    sheet_open(test);
    sheet_play_all(test, FIRST, sizeof FIRST / sizeof FIRST[0]);
    before = two_weeks_state()->call_count;
    sheet_play(test, &shown);
    sheet_play(test, &told);
    sheet_play(test, &waits);
    sheet_play(test, &SHEET_ON);
    two_weeks_advance_to(test, two_weeks_local_utc(9, 0, 0));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, before);
}

CTEST_SUITE("posting_change_sheet",
            {"the_change_to_the_real_channel", t_the_change_to_the_real_channel},
            {"the_stop_holds_everything", t_the_stop_holds_everything},
            {"a_post_planned_before_has_to_be_approved_again", t_a_post_planned_before_has_to_be_approved_again})
