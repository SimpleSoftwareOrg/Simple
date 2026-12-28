#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum {
    QUIET_BY_WEEKDAY = 0,
    QUIET_BY_DATE = 1,
    QUIET_WAYS = 2,
    QUIET_ALL_WEEKDAYS = 127,
    QUIET_LIMIT_S = 1800,
    QUIET_WEEK_S = 7 * 86400
};

static const char QUIET_ROW[] = " state=scheduled reason=its day became a quiet day after its time was set, so it does not go out on that day";
static const char QUIET_FAILED[] = " severity=person reason=not sent: its day was made a quiet day while it waited to leave ";
static const char QUIET_STEP[] = " action=withdraw post_id=";
static const char QUIET_DO[] = " do=withdraw it; every day left before the event is a quiet day";

static int64_t quiet_due(void) {
    return POSTING_BENCH_START_UTC + WALK_LATER_S;
}

static void quiet_step(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, payload, len), EVSTEP_DONE);
}

static void quiet_date_is(ctest_t *test, bool is_on) {
    const editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, quiet_due())};
    quiet_step(test, is_on ? EDITORIAL_RULE_QUIET_DATE_SET : EDITORIAL_RULE_QUIET_DATE_REMOVED, &date, sizeof date);
}

static void quiet_weekdays_are(ctest_t *test, bool is_on) {
    const editorial_rule_cadence_set rhythm = {.max_per_day = 9, .channel = 1, .pref_hour = 12, .quiet_weekdays = is_on ? QUIET_ALL_WEEKDAYS : 0,
                                               .order_rank = 1};
    quiet_step(test, EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm);
}

static void quiet_is(ctest_t *test, int way, bool is_on) {
    if (way == QUIET_BY_DATE) quiet_date_is(test, is_on);
    else quiet_weekdays_are(test, is_on);
}

static void quiet_pass_to(int64_t when) {
    while (walk_clock() < when && walk_now()->call.is_open == 0) walk_pass(when - walk_clock() > 60 ? 60u : 1u);
}

static void quiet_limit(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = QUIET_LIMIT_S};
    quiet_step(test, EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit);
}

static void quiet_planned(ctest_t *test) {
    CHECK(test, walk_play(test, "Z"));
    quiet_limit(test);
}

static bool quiet_waiting_says(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    return approval_kit_says("waiting: 1\n") && approval_kit_says(words);
}

static void quiet_has_its_row(ctest_t *test) {
    CHECK(test, quiet_waiting_says(test, QUIET_ROW));
    CHECK(test, approval_kit_says(QUIET_STEP) && approval_kit_says(QUIET_DO));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}") && approval_kit_says("quiet_days count=1 "));
}

static void quiet_plan_all_the_same(ctest_t *test) {
    char more[48];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)quiet_due() + 60);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SCHEDULE, more));
}

static void quiet_is_sent(ctest_t *test) {
    walk_run();
    CHECK(test, walk_now()->call.is_open != 0);
    CHECK(test, walk_act(test, 'l'));
    CHECK_EQ_U64(test, walk_online(), 1);
}

static void t_a_day_made_quiet_later_holds_the_post(ctest_t *test) {
    for (int way = 0; way < QUIET_WAYS; way++) {
        quiet_planned(test);
        quiet_is(test, way, true);
        quiet_has_its_row(test);
        quiet_pass_to(quiet_due() + 60);
        quiet_has_its_row(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        quiet_pass_to(quiet_due() + QUIET_LIMIT_S);
        CHECK(test, quiet_waiting_says(test, QUIET_ROW));
        quiet_pass_to(quiet_due() + QUIET_LIMIT_S + 60);
        CHECK(test, quiet_waiting_says(test, "not sent: its day is a quiet day; it was more than 30 min late"));
        CHECK(test, approval_kit_says(" action=schedule post_id="));
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
    }
}

static void t_taken_back_in_time_it_goes_out(ctest_t *test) {
    static const int64_t WHEN[] = {-60, 60, QUIET_LIMIT_S - 60};
    for (size_t index = 0; index < 2u * sizeof WHEN / sizeof WHEN[0]; index++) {
        const int way = index % 2u == 0 ? QUIET_BY_WEEKDAY : QUIET_BY_DATE;
        quiet_planned(test);
        quiet_is(test, way, true);
        quiet_pass_to(quiet_due() + WHEN[index / 2u]);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        quiet_is(test, way, false);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
        quiet_pass_to(quiet_due() + QUIET_LIMIT_S);
        quiet_is_sent(test);
    }
}

static void t_a_quiet_day_chosen_on_purpose_goes_out(ctest_t *test) {
    for (int way = 0; way < QUIET_WAYS; way++) {
        quiet_planned(test);
        quiet_is(test, way, true);
        quiet_plan_all_the_same(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}") && !approval_kit_says("quiet_days"));
        quiet_is(test, QUIET_BY_WEEKDAY, way == QUIET_BY_WEEKDAY);
        quiet_pass_to(quiet_due() + 120);
        quiet_is_sent(test);
    }
}

static void t_made_quiet_again_it_waits_again(ctest_t *test) {
    quiet_planned(test);
    quiet_is(test, QUIET_BY_DATE, true);
    quiet_is(test, QUIET_BY_DATE, false);
    quiet_is(test, QUIET_BY_DATE, true);
    approval_kit_restart(test);
    quiet_pass_to(quiet_due() + 60);
    quiet_has_its_row(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, walk_act(test, 'w'));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
    quiet_is(test, QUIET_BY_DATE, false);
    quiet_pass_to(quiet_due() + QUIET_LIMIT_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void quiet_channel_is(ctest_t *test, uint8_t enabled) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set channel = {.channel = 1, .mode = EDITORIAL_MODE_API, .enabled = enabled, .lang_count = 1, .name_bytes = 4};
    memcpy(room, &channel, sizeof channel);
    memcpy(room + sizeof channel, "chan", 4);
    quiet_step(test, EDITORIAL_CHANNEL_SET, room, sizeof room);
    if (enabled != 0u) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 1u), EVSTEP_DONE);
}

static void quiet_due_is_held(ctest_t *test, int way) {
    static const char WARNING[] = " do=today became a quiet day, so it does not go out unless that is taken back: withdraw it; "
                                  "every day left before the event is a quiet day";
    quiet_planned(test);
    quiet_channel_is(test, 0);
    quiet_pass_to(quiet_due() + 60);
    CHECK(test, quiet_waiting_says(test, " state=waits, the channel is disabled") && !approval_kit_says(WARNING));
    quiet_is(test, way, true);
    CHECK(test, quiet_waiting_says(test, " state=waits, the channel is disabled") && approval_kit_says(WARNING));
}

static void t_a_due_post_is_held_and_its_row_says_so(ctest_t *test) {
    for (int way = 0; way < QUIET_WAYS; way++) {
        quiet_due_is_held(test, way);
        quiet_channel_is(test, 1);
        walk_run();
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        CHECK(test, quiet_waiting_says(test, " state=failed action=show "));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(QUIET_FAILED));
        CHECK(test, walk_act(test, 'w') && walk_act(test, 'e') && walk_act(test, 'a'));
        quiet_plan_all_the_same(test);
        quiet_pass_to(quiet_due() + 600);
        quiet_is_sent(test);
        quiet_due_is_held(test, way);
        quiet_is(test, way, false);
        quiet_channel_is(test, 1);
        quiet_is_sent(test);
    }
}

static bool quiet_waiting_never_asks_to_withdraw(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    return !approval_kit_says("action=withdraw") && !approval_kit_says("quiet day");
}

static void quiet_names_another_day(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("action=withdraw"));
    CHECK(test, approval_kit_says("waiting: 1\n") && approval_kit_says(" state=approved"));
    CHECK(test, approval_kit_says(" action=schedule do=schedule it for another day, today is a quiet day "));
}

static void t_an_approved_post_may_go_another_day(ctest_t *test) {
    quiet_planned(test);
    CHECK(test, walk_act(test, 'w'));
    approval_kit_event(test, APPROVAL_KIT_START + QUIET_WEEK_S, WALK_PUBLISHED);
    CHECK(test, walk_act(test, 'e') && walk_act(test, 'a'));
    quiet_is(test, QUIET_BY_DATE, true);
    quiet_names_another_day(test);
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"") && approval_kit_says(" is a quiet day for "));
    quiet_is(test, QUIET_BY_WEEKDAY, true);
    CHECK(test, quiet_waiting_says(test, " state=approved reason=every day until its event starts is a quiet day action=withdraw "));
    CHECK(test, approval_kit_says(" do=withdraw it; every day left before the event is a quiet day"));
}

static void quiet_online_asks_for_nothing(ctest_t *test, const char *story, int way) {
    CHECK(test, walk_play(test, story));
    quiet_is(test, way, true);
    CHECK(test, quiet_waiting_never_asks_to_withdraw(test) && approval_kit_says("waiting: 0\n"));
    CHECK(test, walk_act(test, 'e') && walk_act(test, 'a'));
    CHECK(test, quiet_waiting_never_asks_to_withdraw(test));
    quiet_is_sent(test);
    CHECK(test, quiet_waiting_never_asks_to_withdraw(test) && approval_kit_says("waiting: 0\n"));
}

static void t_what_is_online_is_never_to_be_withdrawn_for_a_quiet_day(ctest_t *test) {
    static const char *const STORIES[] = {"l", "leal", "Zpl"};
    for (size_t index = 0; index < 2u * sizeof STORIES / sizeof STORIES[0]; index++) {
        quiet_online_asks_for_nothing(test, STORIES[index / 2u], index % 2u == 0 ? QUIET_BY_WEEKDAY : QUIET_BY_DATE);
    }
}

CTEST_SUITE("posting_quiet_system",
            {"an_approved_post_may_go_another_day", t_an_approved_post_may_go_another_day},
            {"what_is_online_is_never_to_be_withdrawn_for_a_quiet_day", t_what_is_online_is_never_to_be_withdrawn_for_a_quiet_day},
            {"a_day_made_quiet_later_holds_the_post", t_a_day_made_quiet_later_holds_the_post},
            {"taken_back_in_time_it_goes_out", t_taken_back_in_time_it_goes_out},
            {"a_quiet_day_chosen_on_purpose_goes_out", t_a_quiet_day_chosen_on_purpose_goes_out},
            {"made_quiet_again_it_waits_again", t_made_quiet_again_it_waits_again},
            {"a_due_post_is_held_and_its_row_says_so", t_a_due_post_is_held_and_its_row_says_so})
