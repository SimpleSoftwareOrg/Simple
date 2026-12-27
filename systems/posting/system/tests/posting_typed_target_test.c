#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { TARGET_SOON = POSTING_BENCH_START_UTC + 50, TARGET_DAY_S = 86400, TARGET_LOOK_S = 601, TARGET_LOOKS = 6, TARGET_SERVICES = 3,
       TARGET_NUMBER_BYTES = 64, TARGET_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct target_service {
    const char *online;
    const char *changed;
    const char *deleted;
    const char *empty;
    const char *wrong;
    const char *right;
    const char *seen;
    const char *refused;
    uint8_t channel;
    uint8_t reserved[7];
} target_service;

typedef struct target_report {
    editorial_pub_live_report fact;
    char number[TARGET_NUMBER_BYTES];
} target_report;

typedef void (*target_way)(ctest_t *test);

typedef struct target_row {
    target_way way;
    uint32_t calls;
    uint32_t is_look;
} target_row;

static const target_service target_services[TARGET_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}",
     "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", "{\"ok\":true,\"result\":true}",
     "{\"ok\":true,\"result\":[]}", "42", "43", "-1009998887776:",
     "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be edited\"}", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}",
     "{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}", "{}", "{\"localPosts\":[]}", "live42", "live43",
     "accounts/100001/locations/200002/localPosts/",
     "{\"error\":{\"code\":400,\"message\":\"Invalid argument\",\"status\":\"INVALID_ARGUMENT\"}}", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_77\"}", "{\"success\":true}", "{\"success\":true}", "{\"data\":[]}", "100000000001_42", "100000000001_43", "",
     "{\"error\":{\"message\":\"Invalid parameter\",\"type\":\"OAuthException\",\"code\":100}}", 4, {0}},
};
static const target_service *target;

static uint32_t target_started(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t count = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        channels_started started;
        if (rec.head.kind == CHANNELS_STARTED && rec.head.len == sizeof started) {
            memcpy(&started, rec.payload, sizeof started);
            if (started.operation == operation) count += 1u;
        }
        offset += rec.size;
    }
    return count;
}

static void target_calls(ctest_t *test, uint32_t sends, uint32_t edits, uint32_t deletions) {
    CHECK_EQ_U64(test, target_started(CHANNELS_OP_SEND), sends);
    CHECK_EQ_U64(test, target_started(CHANNELS_OP_EDIT), edits);
    CHECK_EQ_U64(test, target_started(CHANNELS_OP_DELETE), deletions);
}

static void target_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
}

static void target_look(ctest_t *test) {
    const e2e_answer_spec empty = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = target->empty};
    for (uint32_t round = 0; round < TARGET_LOOKS; round++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), TARGET_LOOK_S), EVSTEP_DONE);
        (void)e2e_answer_latest_go(approval_kit_bench(), &empty);
        e2e_drain_editorial(approval_kit_bench(), 3u);
    }
}

static void target_type(ctest_t *test, const char *number) {
    char args[200];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    CHECK(test, publications_key(approval_kit_post()->post_id, approval_kit_post()->revision, target->channel, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"online\",\"message\":\"%s\"}", hex, number);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
    e2e_drain_editorial(approval_kit_bench(), 3u);
}

static void target_lost(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3u);
    target_look(test);
}

static void target_send(ctest_t *test) {
    approval_kit_open(test, target->channel, TARGET_CAN_BOTH);
    approval_kit_schedule(test, target->channel, TARGET_SOON);
    approval_kit_run_to_call(test);
}

static void target_send_again(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A new post\"") && approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    target_wait(test);
    target_calls(test, 2u, 0u, target_started(CHANNELS_OP_DELETE));
}

static void target_change(ctest_t *test, uint32_t days) {
    approval_kit_event(test, APPROVAL_KIT_START + (int64_t)days * TARGET_DAY_S, 1);
    target_wait(test);
    if (approval_kit_post()->state == EDITORIAL_POST_STALE_STATE) {
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A newer text\""));
    }
    CHECK(test, approval_kit_approve(test) || approval_kit_says("because its number is not known"));
    target_wait(test);
}

static void target_typed(ctest_t *test) {
    target_send(test);
    target_lost(test);
    target_type(test, target->wrong);
}

static void target_typed_twice(ctest_t *test) {
    target_typed(test);
    target_change(test, 1u);
    target_type(test, target->right);
}

static void target_typed_and_restarted(ctest_t *test) {
    target_typed(test);
    approval_kit_restart(test);
}

static void target_look_finds(ctest_t *test, uint32_t revision, const char *number) {
    target_report report = {.fact = {.live_utc = TARGET_SOON, .confirmed = 1u, .channel = target->channel,
                                     .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .sender = EDITORIAL_PUB_ACTOR_SYSTEM}};
    (void)snprintf(report.number, sizeof report.number, "%s%s", target->seen, number);
    report.fact.remote_id_bytes = (uint16_t)strlen(report.number);
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, target->channel, report.fact.pub_id));
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report,
                                          (uint32_t)sizeof report.fact + report.fact.remote_id_bytes), EVSTEP_DONE);
    target_wait(test);
}

static void target_typed_and_seen(ctest_t *test) {
    target_typed(test);
    target_look_finds(test, 1u, target->wrong);
}

static void target_own_then_typed(ctest_t *test) {
    target_send(test);
    approval_kit_answer(test, target->online);
    target_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, target->deleted);
    target_wait(test);
    approval_kit_event(test, APPROVAL_KIT_START + TARGET_DAY_S, 1);
    target_send_again(test);
    target_lost(test);
    target_type(test, target->right);
}

static void target_stays(ctest_t *test, target_way way, bool changes) {
    way(test);
    const uint32_t sends = target_started(CHANNELS_OP_SEND);
    const uint32_t deletions = target_started(CHANNELS_OP_DELETE);
    CHECK_EQ_U64(test, deletions, way == target_own_then_typed ? 1u : 0u);
    if (changes) target_change(test, 3u);
    CHECK(test, approval_kit_says("Simple has changed nothing") == changes);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Simple has deleted nothing"));
    target_wait(test);
    approval_kit_restart(test);
    target_wait(test);
    target_calls(test, sends, 0u, deletions);
}

static void t_target_a_typed_number_is_never_changed_or_deleted(ctest_t *test) {
    static const target_way ways[] = {target_typed, target_typed_twice, target_typed_and_restarted, target_typed_and_seen, target_own_then_typed};
    for (uint32_t index = 0; index < 2u * TARGET_SERVICES * (sizeof ways / sizeof ways[0]); index++) {
        target = &target_services[index / 2u % TARGET_SERVICES];
        target_stays(test, ways[index / 2u / TARGET_SERVICES], index % 2u != 0);
    }
}

static void target_own_again(ctest_t *test) {
    target_typed_twice(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_deleted_by_hand(test));
    target_send_again(test);
    approval_kit_answer(test, target->online);
    target_wait(test);
    approval_kit_restart(test);
}

static void t_target_an_own_number_after_a_typed_one_is_simples(ctest_t *test) {
    for (uint32_t index = 0; index < TARGET_SERVICES; index++) {
        target = &target_services[index];
        target_own_again(test);
        target_change(test, 2u);
        target_calls(test, 2u, 1u, 0u);
        CHECK(test, e2e_area_has_request_text(approval_kit_bench(), index == 0 ? "/editMessage" : "77"));
        approval_kit_answer(test, target->changed);
        target_wait(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !approval_kit_says("Simple has deleted nothing"));
        target_wait(test);
        target_calls(test, 2u, 1u, 1u);
    }
}

static void target_rights(ctest_t *test, uint16_t flags) {
    const e2e_chan_spec spec = {.flags = flags, .channel = target->channel, .mode = EDITORIAL_MODE_API,
                                .outcome_class = target->channel == 1u ? 2u : 1u, .service = target->channel, .image_max = 4u};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE);
    target_wait(test);
}

static bool target_settle(ctest_t *test, uint32_t revision, const char *more) {
    char args[200];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, target->channel, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    const bool is_done = approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
    const bool is_blamed = approval_kit_says("typed by hand");
    target_wait(test);
    return is_done && !is_blamed;
}

static void target_refused(ctest_t *test) {
    const e2e_answer_spec refused = {.status = 400u, .exchanged = 1u, .body = target->refused};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &refused), EVSTEP_DONE);
    target_wait(test);
}

static bool target_types_again(ctest_t *test) {
    char more[100];
    (void)snprintf(more, sizeof more, ",\"outcome\":\"online\",\"message\":\"%s\"", target->right);
    return target_settle(test, approval_kit_post()->revision, more);
}

static void t_target_a_refused_change_keeps_the_own_number(ctest_t *test) {
    for (uint32_t index = 0; index < TARGET_SERVICES; index++) {
        target = &target_services[index];
        target_own_again(test);
        target_change(test, 2u);
        target_refused(test);
        CHECK(test, target_settle(test, approval_kit_post()->revision, ""));
        CHECK(test, !target_types_again(test));
        CHECK(test, target_settle(test, approval_kit_post()->revision, ",\"outcome\":\"online\""));
        target_change(test, 3u);
        target_calls(test, 2u, 2u, 0u);
        approval_kit_answer(test, target->changed);
        target_wait(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !approval_kit_says("Simple has deleted nothing"));
        target_wait(test);
        target_calls(test, 2u, 2u, 1u);
    }
}

static uint32_t target_plans_new(ctest_t *test, uint32_t days) {
    const uint32_t old_revision = approval_kit_post()->revision;
    target_rights(test, 0u);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_deleted_by_hand(test));
    (void)approval_kit_deleted_by_hand(test);
    approval_kit_event(test, APPROVAL_KIT_START + (int64_t)days * TARGET_DAY_S, 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A newer text\"") && approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    return old_revision;
}

static void target_beside(ctest_t *test, uint32_t days, const char *number) {
    const uint32_t old_revision = target_plans_new(test, days);
    target_wait(test);
    approval_kit_answer(test, target->online);
    target_wait(test);
    target_look_finds(test, old_revision, number);
    target_rights(test, TARGET_CAN_BOTH);
}

static void target_alert_asks_for_the_look(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("so the new text was not sent"));
    CHECK(test, approval_kit_says("action=resolve ") && approval_kit_says("do=look first whether message "));
}

static void t_target_a_plan_ends_when_the_old_post_is_found(ctest_t *test) {
    for (uint32_t index = 0; index < TARGET_SERVICES; index++) {
        target = &target_services[index];
        target_typed(test);
        target_look_finds(test, target_plans_new(test, 1u), target->wrong);
        target_wait(test);
        target_calls(test, 1u, 0u, 0u);
        target_alert_asks_for_the_look(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("action=resolve "));
        CHECK(test, approval_kit_deleted_by_hand(test));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 ") && approval_kit_says(" action=edit "));
    }
}

static void t_target_a_number_given_to_a_refused_change_is_never_deleted(ctest_t *test) {
    for (uint32_t index = 0; index < TARGET_SERVICES; index++) {
        target = &target_services[index];
        target_typed(test);
        target_beside(test, 1u, target->wrong);
        target_change(test, 2u);
        target_refused(test);
        (void)target_types_again(test);
        target_beside(test, 3u, target->right);
        (void)target_settle(test, 1u, ",\"outcome\":\"not_online\"");
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        target_wait(test);
        CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), target->right + strlen(target->right) - 2u));
    }
}

static void target_answered(ctest_t *test) {
    target_send(test);
    approval_kit_answer(test, target->online);
    target_wait(test);
}

static void target_found(ctest_t *test, uint32_t day, const char *text) {
    static const char google[] = "{\"localPosts\":[{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\","
                                 "\"createTime\":\"2027-01-15T15:05:00Z\",\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
                                 "\"startDate\":{\"year\":2027,\"month\":1,\"day\":%u},\"startTime\":{\"hours\":12}}}}]}";
    static const char feed[] = "{\"data\":[{\"id\":\"100000000001_77\",\"message\":\"%s\",\"created_time\":\"2027-01-15T15:05:00+0000\"}]}";
    static const e2e_answer_spec lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};
    char body[400];
    const e2e_answer_spec found = {.status = 200u, .exchanged = 1u, .body = body};
    (void)(target->channel == 3u ? snprintf(body, sizeof body, google, day) : snprintf(body, sizeof body, feed, text));
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3u);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), TARGET_LOOK_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &found), EVSTEP_DONE);
    target_wait(test);
}

static void target_seen(ctest_t *test) {
    target_send(test);
    target_found(test, 15u, "Come and dance");
}

static void target_no_number(ctest_t *test) {
    target_send(test);
    target_lost(test);
    CHECK(test, target_settle(test, 1u, ",\"outcome\":\"online\""));
}

static void target_seen_again(ctest_t *test) {
    target_typed_twice(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_deleted_by_hand(test));
    target_send_again(test);
    target_found(test, 16u, "A new post");
}

static void target_row_holds(ctest_t *test, const target_row *row) {
    row->way(test);
    target_change(test, 4u);
    CHECK_EQ_U64(test, target_started(CHANNELS_OP_EDIT), row->calls);
    if (row->calls != 0) approval_kit_answer(test, target->changed);
    target_wait(test);
    if (row->calls != 0) target_change(test, 5u);
    CHECK_EQ_U64(test, target_started(CHANNELS_OP_EDIT), 2u * row->calls);
    row->way(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    target_wait(test);
    CHECK_EQ_U64(test, target_started(CHANNELS_OP_DELETE), row->calls);
}

static void t_target_a_call_goes_out_only_for_an_own_number(ctest_t *test) {
    static const target_row rows[] = {{target_answered, 1u, 0u}, {target_seen, 1u, 1u}, {target_seen_again, 1u, 1u}, {target_typed, 0u, 0u},
                                      {target_typed_twice, 0u, 0u}, {target_typed_and_seen, 0u, 0u}, {target_no_number, 0u, 0u}};
    for (uint32_t index = 0; index < TARGET_SERVICES * (sizeof rows / sizeof rows[0]); index++) {
        target = &target_services[index % TARGET_SERVICES];
        if (rows[index / TARGET_SERVICES].is_look == 0 || target->channel != 1u) target_row_holds(test, &rows[index / TARGET_SERVICES]);
    }
}

static void t_target_a_number_typed_after_the_withdrawal_is_not_deleted(ctest_t *test) {
    for (uint32_t index = 0; index < TARGET_SERVICES; index++) {
        target = &target_services[index];
        target_send(test);
        target_lost(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        target_type(test, target->wrong);
        target_wait(test);
        target_calls(test, 1u, 0u, 0u);
    }
}

static void target_says_both(ctest_t *test, const char *before) {
    static const char *const numbers[TARGET_SERVICES][2] = {{"77", "42"}, {"live77", "live42"}, {"100000000001_77", "100000000001_42"}};
    const char *const *said = numbers[target - target_services];
    char words[200];
    (void)snprintf(words, sizeof words, "%schanges the post that is live, message %s; message %s is online too: its number was typed by hand", before,
                   said[0], said[1]);
    CHECK(test, approval_kit_says(words) && !approval_kit_says("Simple has changed nothing") && !approval_kit_says("Look first"));
}

static void target_alerts_say(ctest_t *test, const char *changed, const char *never) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(changed));
    CHECK(test, approval_kit_says("two posts are online"));
    CHECK(test, !approval_kit_says(never));
}

static void target_approves_beside(ctest_t *test) {
    target_typed(test);
    target_beside(test, 1u, target->wrong);
    target_change(test, 2u);
    target_says_both(test, "revision=3; it ");
    target_calls(test, 2u, 1u, 0u);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    target_says_both(test, "place: ");
    target_alerts_say(test, "replaces the old text by itself", "Simple does not change it");
}

static void target_corrects_its_own(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Other\"") && !approval_kit_says("typed by hand"));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
    target_calls(test, 2u, 1u, 0u);
    CHECK(test, approval_kit_approve(test));
    target_says_both(test, "revision=4; it ");
    target_wait(test);
    target_calls(test, 2u, 2u, 0u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Other"));
}

static void t_target_an_approval_names_both_messages(ctest_t *test) {
    for (uint32_t index = 0; index < TARGET_SERVICES; index++) {
        target = &target_services[index];
        target_approves_beside(test);
        target_refused(test);
        target_alerts_say(test, "the channel refused to change it", "Simple has changed nothing");
        target_corrects_its_own(test);
    }
}

CTEST_SUITE("posting_typed_target",
            {"a_plan_ends_when_the_old_post_is_found", t_target_a_plan_ends_when_the_old_post_is_found},
            {"an_approval_names_both_messages", t_target_an_approval_names_both_messages},
            {"a_typed_number_is_never_changed_or_deleted", t_target_a_typed_number_is_never_changed_or_deleted},
            {"a_call_goes_out_only_for_an_own_number", t_target_a_call_goes_out_only_for_an_own_number},
            {"a_number_typed_after_the_withdrawal_is_not_deleted", t_target_a_number_typed_after_the_withdrawal_is_not_deleted},
            {"a_refused_change_keeps_the_own_number", t_target_a_refused_change_keeps_the_own_number},
            {"a_number_given_to_a_refused_change_is_never_deleted", t_target_a_number_given_to_a_refused_change_is_never_deleted},
            {"an_own_number_after_a_typed_one_is_simples", t_target_an_own_number_after_a_typed_one_is_simples})
