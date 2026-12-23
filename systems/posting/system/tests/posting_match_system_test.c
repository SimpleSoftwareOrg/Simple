#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    MATCH_GOOGLE = 3,
    MATCH_FACEBOOK = 4,
    MATCH_INSTAGRAM = 5,
    MATCH_PICTURE_FLAGS = 40,
    MATCH_LOST = 3,
    MATCH_FLAGS = 3,
    MATCH_DAY_S = 86400,
    MATCH_START = APPROVAL_KIT_START + 5 * MATCH_DAY_S,
    MATCH_LOOKS_MAX = 20,
    MATCH_WAIT_S = 900,
    MATCH_LATER_LOOKS = 6,
    MATCH_LATER_S = 700,
    MATCH_HOUR_S = 3600,
    MATCH_STEPS = 20,
    MATCH_STEP_S = 300
};

static const char MATCH_ROW[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/%s\",\"state\":\"LIVE\",\"createTime\":\"2027-01-15T%s:00Z\","
    "\"event\":{\"title\":\"Winter Show\",\"schedule\":{\"startDate\":{\"year\":2027,\"month\":1,\"day\":20},\"startTime\":{\"hours\":12}}}}";
static const char MATCH_NEW[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/new42\",\"state\":\"LIVE\"}";
static const char MATCH_ASKED[] = "reason=a look found a message that may be this post; ";
static const char MATCH_SAID[] = "so it neither changes nor deletes it message=old41 begins=\"Come and dance\" found=";
static const char MATCH_WALL[] =
    "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Come and dance\",\"created_time\":\"2027-01-15T10:30:00+0000\"}]}";
static const char MATCH_PICTURES[] =
    "{\"data\":[{\"id\":\"17900000000000041\",\"caption\":\"Come and dance\",\"timestamp\":\"2027-01-15T10:30:00+0000\"}]}";
static const char MATCH_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static char match_list[900];

static void match_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static const char *match_row(const char *number, const char *created) {
    static char row[400];
    (void)snprintf(row, sizeof row, MATCH_ROW, number, created);
    return row;
}

static const char *match_one(void) {
    (void)snprintf(match_list, sizeof match_list, "{\"localPosts\":[%s]}", match_row("old41", "10:30"));
    return match_list;
}

static const char *match_two(void) {
    int used = snprintf(match_list, sizeof match_list, "{\"localPosts\":[%s,", match_row("old41", "10:30"));
    (void)snprintf(match_list + used, sizeof match_list - (size_t)used, "%s]}", match_row("old40", "10:20"));
    return match_list;
}

static bool match_resolve_on(ctest_t *test, uint8_t channel, const char *more) {
    char args[200];
    char hex[33];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, 1u, channel, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool match_resolve(ctest_t *test, const char *more) {
    return match_resolve_on(test, MATCH_GOOGLE, more);
}

static void match_sent_on(ctest_t *test, uint8_t channel) {
    e2e_post_spec spec = {.num = APPROVAL_KIT_EVENT, .channel = channel, .mode = 1, .text = "Come and dance",
                          .due_utc = POSTING_BENCH_START_UTC + 50, .event_after_s = 7200u + 5u * MATCH_DAY_S};
    approval_kit_open(test, channel, MATCH_FLAGS);
    approval_kit_event(test, MATCH_START, 1);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    match_answer(test, 503, "{}");
}

static void match_sent(ctest_t *test) {
    match_sent_on(test, MATCH_GOOGLE);
}

static void match_look(ctest_t *test, const char *body) {
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), MATCH_WAIT_S), EVSTEP_DONE);
    match_answer(test, 200, body);
}

static void match_look_until_found(ctest_t *test, const char *body) {
    for (uint32_t look = 0; look < MATCH_LOOKS_MAX && approval_kit_count(EDITORIAL_PUB_LIVE) == 0; look++) match_look(test, body);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void match_found(ctest_t *test) {
    match_sent(test);
    match_look_until_found(test, match_one());
}

static bool match_alerts(ctest_t *test, const char *count, const char *said) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    if (approval_kit_says(count) && approval_kit_says(said)) return true;
    printf("%s\n", approval_kit_reply());
    return false;
}

static bool match_told(ctest_t *test) {
    return match_alerts(test, "alerts: 1 ", MATCH_SAID);
}

static bool match_quiet(ctest_t *test) {
    return match_alerts(test, "alerts: 0 ", "alerts: 0 ");
}

static void match_day_passes(ctest_t *test) {
    uint32_t calls = approval_kit_calls();
    for (uint32_t look = 0; look < 3u; look++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 60), EVSTEP_DONE);
        approval_kit_run_to_call(test);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "DELETE") && !e2e_area_has_request_text(approval_kit_bench(), "PATCH"));
}

static void t_match_one_that_fits_is_told_once_and_not_sent_again(ctest_t *test) {
    match_found(test);
    CHECK(test, match_told(test));
    CHECK(test, approval_kit_says("reason=a look found a message that may be this post; Simple does not know whether it is its own post, "));
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && approval_kit_says("call resolve with outcome \"not_online\""));
    match_day_passes(test);
    approval_kit_restart(test);
    match_day_passes(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_ALERT), 1);
    CHECK(test, match_told(test));
}

static void t_match_a_withdrawal_deletes_nothing(ctest_t *test) {
    match_found(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("message old41") && approval_kit_says("delete it there by hand"));
    match_day_passes(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", "message old41"));
}

static void t_match_a_new_text_changes_nothing(ctest_t *test) {
    match_found(test);
    approval_kit_event(test, MATCH_START + MATCH_DAY_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, match_alerts(test, "alerts: 2 ", MATCH_ASKED) && approval_kit_says("; this post has changed since message=old41 "));
    CHECK(test, approval_kit_says("if it is, correct it there by hand") && approval_kit_says("call resolve with outcome \"not_online\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("; it waits for one question and does not go out before that: a look found a message that may be this post"));
    match_day_passes(test);
    approval_kit_restart(test);
    match_day_passes(test);
}

static void t_match_a_cancelled_event_is_told_and_nothing_is_deleted(ctest_t *test) {
    match_found(test);
    approval_kit_event(test, MATCH_START, POSTING_CONTENT_STATUS_CANCELLED);
    approval_kit_run_to_call(test);
    match_day_passes(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", MATCH_SAID) && approval_kit_says("it was withdrawn, so if the message is this post"));
    CHECK(test, match_resolve(test, ",\"outcome\":\"not_online\"") && match_quiet(test));
}

static bool match_is_unclear(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says("alerts: 1 ");
}

static void t_match_two_that_fit_stay_unclear_and_are_not_sent_again(ctest_t *test) {
    const char *list = match_two();
    match_sent(test);
    for (uint32_t look = 0; look < MATCH_LOOKS_MAX && !match_is_unclear(test); look++) match_look(test, list);
    CHECK(test, match_resolve(test, ""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 0);
    CHECK(test, approval_kit_says("It is not known whether this post is online."));
    match_day_passes(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", "the channel's answer was lost"));
}

static void t_match_that_is_this_post_is_taken_on_a_persons_word(ctest_t *test) {
    match_found(test);
    CHECK(test, match_resolve(test, "") && approval_kit_says("a look found message old41") && approval_kit_says("\"not_online\""));
    CHECK(test, !match_resolve(test, ",\"outcome\":\"send_again\""));
    CHECK(test, match_resolve(test, ",\"outcome\":\"online\"") && approval_kit_says("It is noted as message old41."));
    CHECK(test, match_quiet(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    match_day_passes(test);
}

static void t_match_that_is_not_this_post_stays_refused(ctest_t *test) {
    match_found(test);
    CHECK(test, match_resolve(test, ",\"outcome\":\"not_online\"") && approval_kit_says("Simple leaves message old41 alone"));
    CHECK(test, match_quiet(test));
    match_day_passes(test);
    approval_kit_restart(test);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), MATCH_WAIT_S), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_ALERT), 1);
    CHECK(test, match_quiet(test));
}

static void t_match_that_is_refused_lets_a_new_post_go(ctest_t *test) {
    match_found(test);
    CHECK(test, match_resolve(test, ",\"outcome\":\"not_online\""));
    CHECK(test, approval_kit_says("call withdraw, then edit, approve and schedule it: it goes out as a new post."));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    uint32_t calls = approval_kit_calls();
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    match_answer(test, 200, MATCH_NEW);
    CHECK(test, match_quiet(test));
}

static void match_new_text_is_held(ctest_t *test) {
    match_found(test);
    approval_kit_event(test, MATCH_START + MATCH_DAY_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\"") && approval_kit_approve(test));
    match_day_passes(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", MATCH_ASKED) && approval_kit_says("and the new text was not sent message=old41 "));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_says("Not planned: a look found a message that may be this post") && approval_kit_says("Call resolve with pub_id="));
}

static void match_sends_the_new_text(ctest_t *test, const char *more) {
    const uint32_t calls = approval_kit_calls();
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

static void t_match_a_held_text_is_never_lost_in_silence(ctest_t *test) {
    match_new_text_is_held(test);
    CHECK(test, match_resolve(test, ",\"outcome\":\"not_online\"") && approval_kit_says("To post the new text, call schedule: it goes out"));
    CHECK(test, match_alerts(test, "alerts: 1 ", " action=schedule post_id="));
    match_sends_the_new_text(test, ",\"at\":\"now\"");
    match_answer(test, 200, MATCH_NEW);
    CHECK(test, match_quiet(test));
}

static void match_change_resolved(ctest_t *test, const char *more) {
    char args[200];
    char hex[33];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, approval_kit_post()->revision, MATCH_GOOGLE, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void t_match_a_held_text_is_corrected_by_hand(ctest_t *test) {
    match_new_text_is_held(test);
    CHECK(test, match_resolve(test, ",\"outcome\":\"online\""));
    match_day_passes(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", "Then correct the text there by hand (also the date and time, if the channel shows them), then call"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    match_change_resolved(test, ",\"outcome\":\"online\"");
    CHECK(test, match_quiet(test));
    match_day_passes(test);
}

static void t_match_that_changed_and_changed_back_is_still_told(ctest_t *test) {
    match_found(test);
    approval_kit_event(test, MATCH_START + MATCH_DAY_S, 1);
    approval_kit_run_to_call(test);
    approval_kit_event(test, MATCH_START, 1);
    approval_kit_run_to_call(test);
    CHECK(test, match_alerts(test, "alerts: ", MATCH_ASKED));
    CHECK(test, match_resolve(test, ",\"outcome\":\"not_online\""));
}

static void t_match_on_facebook_is_told_and_not_deleted(ctest_t *test) {
    match_sent_on(test, MATCH_FACEBOOK);
    match_look_until_found(test, MATCH_WALL);
    CHECK(test, match_alerts(test, "alerts: 1 ", "so it neither changes nor deletes it message=100000000001_222 "));
    match_day_passes(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("delete it there by hand"));
    match_day_passes(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", "100000000001_222"));
}

static void match_sent_on_instagram(ctest_t *test) {
    const e2e_answer_spec lost = {.outcome = MATCH_LOST, .exchanged = 1u, .body = ""};
    approval_kit_open(test, MATCH_INSTAGRAM, MATCH_PICTURE_FLAGS);
    approval_kit_schedule(test, MATCH_INSTAGRAM, POSTING_BENCH_START_UTC + 50);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    match_answer(test, 200, MATCH_QUOTA);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    match_answer(test, 200, "{\"id\":\"ctr_1\"}");
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
}

static void t_match_on_instagram_is_told_and_not_sent_again(ctest_t *test) {
    match_sent_on_instagram(test);
    match_look_until_found(test, MATCH_PICTURES);
    CHECK(test, match_alerts(test, "alerts: 1 ", "so it neither changes nor deletes it message=17900000000000041 "));
    match_day_passes(test);
}

static const char *match_list_of(uint8_t channel) {
    if (channel == MATCH_INSTAGRAM) return MATCH_PICTURES;
    return channel == MATCH_FACEBOOK ? MATCH_WALL : match_one();
}

static void match_found_on(ctest_t *test, uint8_t channel) {
    if (channel == MATCH_INSTAGRAM) match_sent_on_instagram(test);
    else match_sent_on(test, channel);
    match_look_until_found(test, match_list_of(channel));
}

static uint32_t match_looks_again(ctest_t *test, const char *body) {
    uint32_t answered = 0;
    for (uint32_t look = 0; look < MATCH_LATER_LOOKS; look++) {
        const uint32_t calls = approval_kit_calls();
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), MATCH_LATER_S), EVSTEP_DONE);
        if (approval_kit_calls() == calls) continue;
        match_answer(test, 200, body);
        answered += 1u;
    }
    return answered;
}

static void match_new_text_waits_on(ctest_t *test, uint8_t channel) {
    match_found_on(test, channel);
    approval_kit_event(test, (channel == MATCH_INSTAGRAM ? APPROVAL_KIT_START : MATCH_START) + MATCH_DAY_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\"") && approval_kit_approve(test));
    match_day_passes(test);
}

static void match_refused_message_stays_up(ctest_t *test, uint8_t channel) {
    match_new_text_waits_on(test, channel);
    CHECK(test, match_resolve_on(test, channel, ",\"outcome\":\"not_online\""));
    CHECK(test, match_alerts(test, "alerts: 1 ", " action="));
    CHECK(test, match_looks_again(test, match_list_of(channel)) > 0u);
    CHECK(test, match_alerts(test, "alerts: 1 ", " action="));
    approval_kit_restart(test);
    CHECK(test, match_alerts(test, "alerts: 1 ", " action="));
}

static void t_match_a_held_text_is_told_while_the_refused_message_stays(ctest_t *test) {
    match_refused_message_stays_up(test, MATCH_GOOGLE);
    match_refused_message_stays_up(test, MATCH_FACEBOOK);
    match_refused_message_stays_up(test, MATCH_INSTAGRAM);
}

static void t_match_that_is_open_stops_a_plan(ctest_t *test) {
    static const uint8_t channels[] = {MATCH_GOOGLE, MATCH_FACEBOOK, MATCH_INSTAGRAM};
    for (uint32_t index = 0; index < sizeof channels; index++) {
        match_new_text_waits_on(test, channels[index]);
        const uint32_t calls = approval_kit_calls();
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        CHECK(test, approval_kit_says("Not planned: a look found a message that may be this post") && approval_kit_says("Call resolve with pub_id="));
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ""));
        approval_kit_restart(test);
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), calls);
        CHECK(test, match_resolve_on(test, channels[index], ",\"outcome\":\"not_online\""));
        CHECK(test, match_looks_again(test, match_list_of(channels[index])) > 0u);
        match_sends_the_new_text(test, ",\"at\":\"now\"");
    }
}

static void match_week_rule(ctest_t *test, uint8_t channel) {
    const editorial_rule_cadence_set rhythm = {.lead_s = 3600, .max_per_day = 4, .channel = channel, .pref_hour = 11};
    const editorial_rule_week_batch rule = {.channel = channel, .enabled = 1};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static const char *match_body_for(uint8_t channel) {
    return e2e_area_has_request_text(approval_kit_bench(), "content_publishing_limit") ? MATCH_QUOTA : match_list_of(channel);
}

static void match_planned_time_passes(ctest_t *test, uint8_t channel) {
    const uint32_t days = channel == MATCH_INSTAGRAM ? 0u : 5u;
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, days * MATCH_DAY_S + MATCH_DAY_S - MATCH_HOUR_S), EVSTEP_DONE);
    for (uint32_t step = 0; step < MATCH_STEPS; step++) {
        const uint32_t calls = approval_kit_calls();
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), MATCH_STEP_S), EVSTEP_DONE);
        CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Rewritten"));
        if (approval_kit_calls() != calls) match_answer(test, 200, match_body_for(channel));
    }
}

static void match_waits_with_the_week_rule(ctest_t *test, uint8_t channel, bool is_late) {
    match_found_on(test, channel);
    if (!is_late) match_week_rule(test, channel);
    approval_kit_event(test, (channel == MATCH_INSTAGRAM ? APPROVAL_KIT_START : MATCH_START) + MATCH_DAY_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Rewritten\"") && approval_kit_approve(test));
    if (is_late) {
        approval_kit_restart(test);
        match_week_rule(test, channel);
    }
}

static void match_week_rule_sends_once(ctest_t *test, uint8_t channel, bool is_late) {
    match_waits_with_the_week_rule(test, channel, is_late);
    match_planned_time_passes(test, channel);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    match_waits_with_the_week_rule(test, channel, is_late);
    match_day_passes(test);
    CHECK(test, match_resolve_on(test, channel, ",\"outcome\":\"not_online\"") && approval_kit_says("To post the new text, call schedule"));
    CHECK(test, match_alerts(test, "alerts: 1 ", " action=schedule post_id="));
    CHECK(test, match_looks_again(test, match_list_of(channel)) > 0u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    match_sends_the_new_text(test, ",\"at\":\"now\"");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 2);
    match_answer(test, 200, MATCH_QUOTA);
    if (channel == MATCH_INSTAGRAM) approval_kit_run_to_call(test);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Rewritten"));
}

static void t_match_that_is_open_stops_the_week_rule(ctest_t *test) {
    for (uint8_t channel = MATCH_GOOGLE; channel <= MATCH_INSTAGRAM; channel++) {
        match_week_rule_sends_once(test, channel, false);
        match_week_rule_sends_once(test, channel, true);
    }
}

static void t_match_that_is_ours_stops_the_week_rule(ctest_t *test) {
    for (uint8_t channel = MATCH_GOOGLE; channel <= MATCH_INSTAGRAM; channel++) {
        match_waits_with_the_week_rule(test, channel, false);
        CHECK(test, match_resolve_on(test, channel, ",\"outcome\":\"online\""));
        CHECK(test, match_alerts(test, "alerts: 1 ", "Simple has changed nothing: the old post is still online"));
        CHECK(test, !approval_kit_says("the other posts of the week"));
        match_planned_time_passes(test, channel);
        CHECK(test, match_alerts(test, "alerts: ", "kind=pub_attention ") && !approval_kit_says("kind=post_failed "));
    }
}

static void t_match_that_is_ours_is_taken_on_every_channel(ctest_t *test) {
    static const char *const same[] = {"old41", "100000000001_222", "17900000000000041"};
    static const char *const other[] = {"old77", "100000000001_777", "17900000000000077"};
    const char *const *const given[] = {NULL, same, other};
    char args[100] = ",\"outcome\":\"online\"";
    char noted[80];
    for (uint32_t row = 0; row < 9u; row++) {
        const uint8_t channel = (uint8_t)(MATCH_GOOGLE + row % 3u);
        const char *const number = given[row / 3u] == NULL ? same[row % 3u] : given[row / 3u][row % 3u];
        if (row >= 3u) (void)snprintf(args, sizeof args, ",\"outcome\":\"online\",\"message\":\"%s\"", number);
        (void)snprintf(noted, sizeof noted, "It is noted as message %s.", number);
        match_found_on(test, channel);
        CHECK(test, match_resolve_on(test, channel, args) && approval_kit_says(noted));
        CHECK(test, match_quiet(test));
        (void)match_looks_again(test, match_list_of(channel));
        CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
        approval_kit_restart(test);
        CHECK(test, row >= 6u || match_quiet(test));
    }
}

static void t_match_the_steps_work_after_the_start(ctest_t *test) {
    match_found(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 6 * MATCH_DAY_S), EVSTEP_DONE);
    CHECK(test, match_told(test));
    CHECK(test, match_resolve(test, ",\"outcome\":\"not_online\"") && approval_kit_says("The event has begun, so nothing more has to be done."));
    CHECK(test, match_quiet(test));
    match_found(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 6 * MATCH_DAY_S), EVSTEP_DONE);
    CHECK(test, match_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, match_quiet(test));
}

CTEST_SUITE("posting_match_system",
            {"one_that_fits_is_told_once_and_not_sent_again", t_match_one_that_fits_is_told_once_and_not_sent_again},
            {"a_withdrawal_deletes_nothing", t_match_a_withdrawal_deletes_nothing},
            {"a_new_text_changes_nothing", t_match_a_new_text_changes_nothing},
            {"a_cancelled_event_is_told_and_nothing_is_deleted", t_match_a_cancelled_event_is_told_and_nothing_is_deleted},
            {"two_that_fit_stay_unclear_and_are_not_sent_again", t_match_two_that_fit_stay_unclear_and_are_not_sent_again},
            {"that_is_this_post_is_taken_on_a_persons_word", t_match_that_is_this_post_is_taken_on_a_persons_word},
            {"that_is_not_this_post_stays_refused", t_match_that_is_not_this_post_stays_refused},
            {"that_is_refused_lets_a_new_post_go", t_match_that_is_refused_lets_a_new_post_go},
            {"a_held_text_is_never_lost_in_silence", t_match_a_held_text_is_never_lost_in_silence},
            {"a_held_text_is_corrected_by_hand", t_match_a_held_text_is_corrected_by_hand},
            {"that_changed_and_changed_back_is_still_told", t_match_that_changed_and_changed_back_is_still_told},
            {"on_facebook_is_told_and_not_deleted", t_match_on_facebook_is_told_and_not_deleted},
            {"on_instagram_is_told_and_not_sent_again", t_match_on_instagram_is_told_and_not_sent_again},
            {"a_held_text_is_told_while_the_refused_message_stays", t_match_a_held_text_is_told_while_the_refused_message_stays},
            {"that_is_open_stops_a_plan", t_match_that_is_open_stops_a_plan},
            {"that_is_open_stops_the_week_rule", t_match_that_is_open_stops_the_week_rule},
            {"that_is_ours_stops_the_week_rule", t_match_that_is_ours_stops_the_week_rule},
            {"that_is_ours_is_taken_on_every_channel", t_match_that_is_ours_is_taken_on_every_channel},
            {"the_steps_work_after_the_start", t_match_the_steps_work_after_the_start})
