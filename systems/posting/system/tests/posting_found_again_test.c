#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    FOUND_GOOGLE = 3,
    FOUND_FLAGS = 3,
    FOUND_DAY_S = 86400,
    FOUND_START = APPROVAL_KIT_START + 5 * FOUND_DAY_S,
    FOUND_LOOKS_MAX = 20,
    FOUND_LATER_S = 700,
    FOUND_NAME_BYTES = 49,
    FOUND_QUIET_DAYS = 4
};

typedef struct found_report {
    editorial_pub_live_report fact;
    char name[FOUND_NAME_BYTES];
} found_report;

static const char FOUND_NAME[] = "accounts/100001/locations/200002/localPosts/old41";
static const char FOUND_NEW[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/new42\",\"state\":\"LIVE\"}";
static const char FOUND_LIST_NEW[] =
    "{\"localPosts\":[{\"name\":\"accounts/100001/locations/200002/localPosts/new42\",\"state\":\"LIVE\","
    "\"createTime\":\"2027-01-15T11:05:00Z\",\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
    "\"startDate\":{\"year\":2027,\"month\":1,\"day\":21},\"startTime\":{\"hours\":12}}}}]}";
static const char FOUND_OLD[] =
    "{\"localPosts\":[{\"name\":\"accounts/100001/locations/200002/localPosts/old41\",\"state\":\"LIVE\","
    "\"createTime\":\"2027-01-15T10:30:00Z\",\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
    "\"startDate\":{\"year\":2027,\"month\":1,\"day\":20},\"startTime\":{\"hours\":12}}}}]}";

static void found_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void found_hex(char hex[33]) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, 1u, FOUND_GOOGLE, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
}

static bool found_resolve(ctest_t *test, const char *more) {
    char args[160];
    char hex[33];
    found_hex(hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void found_moved(ctest_t *test, int64_t start_utc) {
    approval_kit_event(test, start_utc, 1);
    approval_kit_run_to_call(test);
}

static void found_sent(ctest_t *test) {
    e2e_post_spec spec = {.num = APPROVAL_KIT_EVENT, .channel = FOUND_GOOGLE, .mode = 1, .text = "Come and dance",
                          .due_utc = POSTING_BENCH_START_UTC + 50, .event_after_s = 7200u + 5u * FOUND_DAY_S};
    approval_kit_open(test, FOUND_GOOGLE, FOUND_FLAGS);
    approval_kit_event(test, FOUND_START, 1);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    found_answer(test, 503, "{}");
}

static void found_unclear(ctest_t *test, const char *settled) {
    found_sent(test);
    for (uint32_t look = 0; look < FOUND_LOOKS_MAX && !found_resolve(test, settled); look++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 900), EVSTEP_DONE);
        found_answer(test, 503, "{}");
    }
}

static void found_closed(ctest_t *test) {
    found_unclear(test, ",\"outcome\":\"online\"");
    found_moved(test, FOUND_START + FOUND_DAY_S);
    CHECK(test, found_resolve(test, ",\"outcome\":\"not_online\""));
    CHECK(test, approval_kit_says("Noted, on your word: the old post is no longer online. Simple has not looked."));
}

static void found_confirmed(ctest_t *test) {
    found_report report = {.fact = {.live_utc = POSTING_BENCH_START_UTC + 9000, .remote_id_bytes = FOUND_NAME_BYTES, .confirmed = 1u,
                                    .channel = FOUND_GOOGLE, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .sender = EDITORIAL_PUB_ACTOR_SYSTEM}};
    uint32_t bytes = (uint32_t)(offsetof(found_report, name) + FOUND_NAME_BYTES);
    (void)publications_key(approval_kit_post()->post_id, 1u, FOUND_GOOGLE, report.fact.pub_id);
    memcpy(report.name, FOUND_NAME, FOUND_NAME_BYTES);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, bytes), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void found_look(ctest_t *test, const char *body) {
    uint32_t looks = approval_kit_count(CHANNELS_WATCH_STARTED);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), FOUND_LATER_S), EVSTEP_DONE);
    CHECK(test, approval_kit_count(CHANNELS_WATCH_STARTED) > looks);
    found_answer(test, 200, body);
}

static void found_started_again(ctest_t *test) {
    ev_started started = {.starts = 1u};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
}

static bool found_one_alert(ctest_t *test, const char *said) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    if (approval_kit_says(said) && approval_kit_says("alerts: 1 ")) return true;
    printf("%s\n", approval_kit_reply());
    return false;
}

static bool found_still_online(ctest_t *test) {
    return found_one_alert(test, "reason=Simple has changed nothing: the old post is still online, so the new text was not sent old_message=old41 ");
}

static bool found_two_online(ctest_t *test) {
    return found_one_alert(test, "reason=two posts are online: this old one and the new one old_message=old41 ");
}

static bool found_nothing_open(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    if (approval_kit_says("alerts: 0 ")) return true;
    printf("%s\n", approval_kit_reply());
    return false;
}

static void found_no_new_send(ctest_t *test) {
    uint32_t calls = approval_kit_calls();
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, FOUND_DAY_S), EVSTEP_DONE);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, found_still_online(test));
}

static void found_replaced(ctest_t *test) {
    uint32_t calls = approval_kit_calls();
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("; it changes the post that is live"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "PATCH"));
    found_answer(test, 200, "{\"name\":\"accounts/100001/locations/200002/localPosts/old41\",\"state\":\"LIVE\"}");
    CHECK(test, found_nothing_open(test));
}

static void found_edited(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\""));
    found_replaced(test);
}

static void found_new_goes(ctest_t *test) {
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
}

static void t_found_again_a_draft_is_told_and_replaces_it(ctest_t *test) {
    found_closed(test);
    found_confirmed(test);
    CHECK(test, found_still_online(test));
    CHECK(test, approval_kit_says("then approve it; it replaces the old text there; or call withdraw to take the old post down"));
    approval_kit_restart(test);
    CHECK(test, found_still_online(test));
    found_replaced(test);
}

static void t_found_again_an_approved_text_does_not_go_out(ctest_t *test) {
    found_closed(test);
    CHECK(test, approval_kit_approve(test));
    found_confirmed(test);
    CHECK(test, found_still_online(test));
    found_no_new_send(test);
    found_edited(test);
}

static void t_found_again_a_planned_send_stops(ctest_t *test) {
    found_closed(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"2027-01-16 10:00\""));
    found_confirmed(test);
    CHECK(test, found_still_online(test));
    approval_kit_restart(test);
    found_no_new_send(test);
    found_edited(test);
}

static void t_found_again_withdraw_takes_it_down(ctest_t *test) {
    found_closed(test);
    CHECK(test, approval_kit_approve(test));
    found_confirmed(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "DELETE"));
    found_answer(test, 200, "{}");
    CHECK(test, found_nothing_open(test));
}

static void found_settle_double(ctest_t *test) {
    CHECK(test, found_two_online(test));
    CHECK(test, approval_kit_says(" action=resolve pub_id="));
    CHECK(test, found_resolve(test, "") && approval_kit_says("Two posts are online: this old one and the new one. Delete the old one by hand"));
    CHECK(test, !found_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, found_two_online(test));
    CHECK(test, found_resolve(test, ",\"outcome\":\"not_online\"") && approval_kit_says("The new post stays online."));
    CHECK(test, found_nothing_open(test));
}

static void t_found_again_beside_the_new_one(ctest_t *test) {
    uint32_t calls;
    found_closed(test);
    found_new_goes(test);
    found_answer(test, 200, FOUND_NEW);
    calls = approval_kit_calls();
    CHECK(test, found_nothing_open(test));
    found_confirmed(test);
    found_settle_double(test);
    found_confirmed(test);
    approval_kit_restart(test);
    found_settle_double(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_found_again_both_are_withdrawn(ctest_t *test) {
    const e2e_chan_spec chan = {.channel = FOUND_GOOGLE, .mode = 1, .service = FOUND_GOOGLE, .flags = EDITORIAL_CHAN_CAN_EDIT, .image_max = 4,
                                .outcome_class = 1};
    found_closed(test);
    found_new_goes(test);
    found_answer(test, 200, FOUND_NEW);
    found_confirmed(test);
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("reason=two posts are online: this old one and the new one old_message=old41 "));
    CHECK(test, found_resolve(test, ""));
    CHECK(test, approval_kit_says("Two posts are online: this old one and the new one. Delete the old one by hand"));
    CHECK(test, found_resolve(test, ",\"outcome\":\"not_online\""));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 "));
    CHECK(test, !approval_kit_says("two posts are online"));
}

static void t_found_again_while_the_new_one_is_on_its_way(ctest_t *test) {
    found_closed(test);
    found_new_goes(test);
    found_confirmed(test);
    CHECK(test, found_two_online(test));
    found_answer(test, 200, FOUND_NEW);
    found_settle_double(test);
}

static void t_found_again_and_the_new_one_was_refused(ctest_t *test) {
    found_closed(test);
    found_new_goes(test);
    found_confirmed(test);
    found_answer(test, 400, "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"no\"}}");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("reason=Simple has changed nothing: the old post is still online"));
    found_edited(test);
}

static void t_found_again_the_event_is_back_the_step_works(ctest_t *test) {
    found_closed(test);
    found_moved(test, FOUND_START);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, found_one_alert(test, " action=edit "));
    CHECK(test, approval_kit_says("was moved from Thursday, 21 January 2027 at 12:00 to Wednesday, 20 January 2027 at 12:00 after"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\""));
    CHECK(test, approval_kit_approve(test));
}

static void t_found_again_a_look_knows_only_the_newest_version(ctest_t *test) {
    found_closed(test);
    found_moved(test, FOUND_START);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New words\""));
    CHECK(test, approval_kit_approve(test));
    found_started_again(test);
    found_look(test, FOUND_OLD);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_CONFIRMED), 0);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

static void t_found_again_not_there_stays_quiet(ctest_t *test) {
    found_closed(test);
    found_new_goes(test);
    found_answer(test, 200, FOUND_NEW);
    found_confirmed(test);
    CHECK(test, found_resolve(test, ",\"outcome\":\"not_online\""));
    found_started_again(test);
    for (uint32_t look = 0; look < 6u; look++) found_look(test, FOUND_LIST_NEW);
    CHECK(test, found_nothing_open(test));
}

static void found_nobody_looks(ctest_t *test) {
    uint32_t looks = approval_kit_count(CHANNELS_WATCH_STARTED);
    uint32_t started = approval_kit_count(CHANNELS_STARTED);
    for (uint32_t day = 0; day < FOUND_QUIET_DAYS; day++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, FOUND_DAY_S), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), FOUND_LATER_S), EVSTEP_DONE);
        e2e_drain_editorial(approval_kit_bench(), 3);
    }
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), looks);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_STARTED), started);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 0);
}

static void t_found_again_no_look_after_not_online(ctest_t *test) {
    found_unclear(test, "");
    found_nobody_looks(test);
    CHECK(test, found_resolve(test, ",\"outcome\":\"not_online\""));
    found_nobody_looks(test);
    found_started_again(test);
    found_nobody_looks(test);
}

static void t_found_again_no_answer_is_taken_while_a_look_is_under_way(ctest_t *test) {
    found_sent(test);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 900), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_STARTED), 2);
    CHECK(test, !found_resolve(test, ",\"outcome\":\"not_online\""));
    CHECK(test, approval_kit_says("Nothing changed: Simple is still looking whether this post is online."));
}

CTEST_SUITE("posting_found_again",
            {"no_answer_is_taken_while_a_look_is_under_way", t_found_again_no_answer_is_taken_while_a_look_is_under_way},
            {"no_look_after_not_online", t_found_again_no_look_after_not_online},
            {"a_draft_is_told_and_replaces_it", t_found_again_a_draft_is_told_and_replaces_it},
            {"an_approved_text_does_not_go_out", t_found_again_an_approved_text_does_not_go_out},
            {"a_planned_send_stops", t_found_again_a_planned_send_stops},
            {"withdraw_takes_it_down", t_found_again_withdraw_takes_it_down},
            {"both_are_withdrawn", t_found_again_both_are_withdrawn},
            {"beside_the_new_one", t_found_again_beside_the_new_one},
            {"while_the_new_one_is_on_its_way", t_found_again_while_the_new_one_is_on_its_way},
            {"and_the_new_one_was_refused", t_found_again_and_the_new_one_was_refused},
            {"the_event_is_back_the_step_works", t_found_again_the_event_is_back_the_step_works},
            {"a_look_knows_only_the_newest_version", t_found_again_a_look_knows_only_the_newest_version},
            {"not_there_stays_quiet", t_found_again_not_there_stays_quiet})
