#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { OWN_FLAGS = 3, OWN_DAY_S = 86400, OWN_SERVICES = 3, OWN_LOOKS_MAX = 20, OWN_LOOK_S = 900, OWN_GOOGLE = 1,
       OWN_INSTAGRAM = 5, OWN_PICTURE_FLAGS = 40, OWN_LOST = 3 };

typedef struct own_service {
    const char *online;
    const char *changed;
    const char *deleted;
    uint8_t channel;
    uint8_t reserved[7];
} own_service;

static const own_service own_services[OWN_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}",
     "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", "{\"ok\":true,\"result\":true}", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}",
     "{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}", "{}", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_77\"}", "{\"success\":true}", "{\"success\":true}", 4, {0}},
};
static const char OWN_LIST[] =
    "{\"localPosts\":[{\"name\":\"accounts/100001/locations/200002/localPosts/old41\",\"state\":\"LIVE\",\"createTime\":\"2027-01-15T10:30:00Z\","
    "\"event\":{\"title\":\"Winter Show\",\"schedule\":{\"startDate\":{\"year\":2027,\"month\":1,\"day\":15},\"startTime\":{\"hours\":12}}}}]}";

static void own_goes_out(ctest_t *test, const own_service *service) {
    approval_kit_open(test, service->channel, OWN_FLAGS);
    approval_kit_schedule(test, service->channel, POSTING_BENCH_START_UTC + 50);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void own_makes_a_call(ctest_t *test, const char *answer) {
    const uint32_t calls = approval_kit_calls();
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 60), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    approval_kit_answer(test, answer);
}

static void own_new_text(ctest_t *test, const char *text) {
    char args[80];
    (void)snprintf(args, sizeof args, ",\"text\":\"%s\"", text);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, args));
    CHECK(test, approval_kit_approve(test));
}

static void own_is_corrected(ctest_t *test, const own_service *service) {
    own_goes_out(test, service);
    approval_kit_answer(test, service->online);
    approval_kit_event(test, APPROVAL_KIT_START + OWN_DAY_S, 1);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
    own_new_text(test, "Second words");
    own_makes_a_call(test, service->changed);
}

static void own_week_rule(ctest_t *test, uint8_t channel) {
    const editorial_rule_cadence_set rhythm = {.lead_s = 3600, .max_per_day = 4, .channel = channel, .pref_hour = 11};
    const editorial_rule_week_batch rule = {.channel = channel, .enabled = 1};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static void t_own_a_corrected_post_is_no_question(ctest_t *test) {
    for (uint32_t index = 0; index < 2u * OWN_SERVICES; index++) {
        const own_service *service = &own_services[index % OWN_SERVICES];
        own_is_corrected(test, service);
        if (index >= OWN_SERVICES) approval_kit_restart(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("waits for one question"));
        own_new_text(test, "Third words");
        CHECK(test, approval_kit_says("it changes the post that is live") && !approval_kit_says("waits for one question"));
        own_makes_a_call(test, service->changed);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    }
}

static void t_own_a_corrected_post_is_planned_again_by_the_week_rule(ctest_t *test) {
    for (uint32_t index = 0; index < OWN_SERVICES; index++) {
        const own_service *service = &own_services[index];
        own_is_corrected(test, service);
        own_week_rule(test, service->channel);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        own_makes_a_call(test, service->deleted);
        own_new_text(test, "Third words");
        CHECK(test, approval_kit_says("planned for ") && !approval_kit_says("call schedule"));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: scheduled"));
    }
}

static const char OWN_WALL[] =
    "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Come and dance\",\"created_time\":\"2027-01-15T10:30:00+0000\"}]}";
static const char OWN_PICTURES[] =
    "{\"data\":[{\"id\":\"17900000000000041\",\"caption\":\"Come and dance\",\"timestamp\":\"2027-01-15T10:30:00+0000\"}]}";
static const char OWN_SAID[] = "; the week's batch does not plan this post: call schedule";

static const char *own_list_of(uint8_t channel) {
    if (channel == OWN_INSTAGRAM) return OWN_PICTURES;
    return channel == own_services[OWN_GOOGLE].channel ? OWN_LIST : OWN_WALL;
}

static uint32_t own_writes(void) {
    const posting_bench *bench = approval_kit_bench();
    uint32_t offset = 0;
    uint32_t found = 0;
    outcall_go item;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        offset += rec.size;
        if (rec.head.kind != CHANNELS_OUTCALL_GO || rec.head.len != sizeof item) continue;
        memcpy(&item, rec.payload, sizeof item);
        if (item.operation != CHANNELS_OP_CHECK && item.operation != CHANNELS_OP_TOKEN_REFRESH) found += 1u;
    }
    return found;
}

static void own_look(ctest_t *test, uint8_t channel) {
    const uint32_t calls = approval_kit_calls();
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), OWN_LOOK_S), EVSTEP_DONE);
    if (approval_kit_calls() != calls) approval_kit_answer(test, own_list_of(channel));
}

static void own_send_is_lost(ctest_t *test, uint8_t channel) {
    e2e_answer_spec lost = {.status = 503, .exchanged = 1u, .body = "{}"};
    approval_kit_open(test, channel, channel == OWN_INSTAGRAM ? OWN_PICTURE_FLAGS : OWN_FLAGS);
    approval_kit_schedule(test, channel, POSTING_BENCH_START_UTC + 50);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    if (channel == OWN_INSTAGRAM) {
        approval_kit_answer(test, "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}");
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        approval_kit_answer(test, "{\"id\":\"ctr_1\"}");
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        lost = (e2e_answer_spec){.outcome = OWN_LOST, .exchanged = 1u, .body = ""};
    }
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void own_answer_match(ctest_t *test, const char *outcome) {
    char args[100];
    const char *named;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    named = strstr(approval_kit_reply(), "pub_id=");
    CHECK(test, named != NULL);
    if (named == NULL) return;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"%s\"}", named + 7, outcome);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void own_match(ctest_t *test, uint8_t channel) {
    own_send_is_lost(test, channel);
    for (uint32_t look = 0; look < OWN_LOOKS_MAX && approval_kit_count(EDITORIAL_PUB_LIVE) == 0; look++) own_look(test, channel);
}

static void own_match_is(ctest_t *test, uint8_t channel, const char *outcome) {
    own_match(test, channel);
    own_answer_match(test, outcome);
    approval_kit_event(test, APPROVAL_KIT_START + OWN_DAY_S, 1);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
}

static void t_own_a_match_at_a_changed_destination_is_never_touched(ctest_t *test) {
    for (uint8_t channel = 3; channel <= 4; channel++) {
        uint32_t calls;
        own_match(test, channel);
        approval_kit_move_place(test);
        own_answer_match(test, "online");
        CHECK(test, approval_kit_says("It is noted as message "));
        calls = approval_kit_calls();
        approval_kit_event(test, APPROVAL_KIT_START + OWN_DAY_S, 1);
        own_new_text(test, "Third words");
        (void)approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "");
        for (uint32_t round = 0; round < 5u; round++) own_look(test, channel);
        CHECK_EQ_U64(test, approval_kit_calls(), calls);
        CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 0);
    }
}

static bool own_asks_whose(ctest_t *test, uint16_t list, const char *row) {
    const char *line;
    CHECK(test, approval_kit_tool(test, list, "{}"));
    line = strstr(approval_kit_reply(), row);
    if (line == NULL) return false;
    line = strstr(line, " action=");
    return line != NULL && strncmp(line, " action=resolve pub_id=", 23) == 0;
}

static void t_own_a_draft_beside_a_match_asks_first_whose_it_is(ctest_t *test) {
    for (uint8_t channel = 3; channel <= 4; channel++) {
        own_match(test, channel);
        approval_kit_event(test, APPROVAL_KIT_START + OWN_DAY_S, 1);
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
        CHECK(test, own_asks_whose(test, POSTING_TOOL_ALERTS, "alert kind=draft_wait "));
        CHECK(test, own_asks_whose(test, POSTING_TOOL_ALERTS, "alert kind=pub_attention "));
        CHECK(test, own_asks_whose(test, POSTING_TOOL_WAITING, "\npost "));
        CHECK(test, !approval_kit_says("withdraw"));
    }
}

static void t_own_after_a_refused_match_the_answer_names_schedule(ctest_t *test) {
    for (uint32_t has_rule = 0; has_rule < 2u; has_rule++) {
        own_match_is(test, own_services[OWN_GOOGLE].channel, "not_online");
        if (has_rule != 0) own_week_rule(test, own_services[OWN_GOOGLE].channel);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        own_new_text(test, "Third words");
        CHECK(test, approval_kit_says(OWN_SAID) == (has_rule != 0) && !approval_kit_says("planned for "));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    }
}

static void t_own_a_confirmed_match_never_names_schedule(ctest_t *test) {
    static const uint8_t channels[] = {3, 4, OWN_INSTAGRAM};
    for (uint32_t index = 0; index < sizeof channels; index++) {
        uint32_t writes;
        own_match_is(test, channels[index], "online");
        own_week_rule(test, channels[index]);
        own_new_text(test, "Third words");
        CHECK(test, !approval_kit_says(OWN_SAID) && !approval_kit_says("planned for "));
        CHECK(test, approval_kit_says("it is not sent while the old post is online") == (channels[index] == OWN_INSTAGRAM));
        writes = own_writes();
        CHECK(test, writes > 0);
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        for (uint32_t round = 0; round < 5u; round++) own_look(test, channels[index]);
        CHECK_EQ_U64(test, own_writes(), writes);
    }
}

CTEST_SUITE("posting_own_corrected",
            {"a_corrected_post_is_no_question", t_own_a_corrected_post_is_no_question},
            {"a_corrected_post_is_planned_again_by_the_week_rule", t_own_a_corrected_post_is_planned_again_by_the_week_rule},
            {"a_match_at_a_changed_destination_is_never_touched", t_own_a_match_at_a_changed_destination_is_never_touched},
            {"a_draft_beside_a_match_asks_first_whose_it_is", t_own_a_draft_beside_a_match_asks_first_whose_it_is},
            {"after_a_refused_match_the_answer_names_schedule", t_own_after_a_refused_match_the_answer_names_schedule},
            {"after_a_confirmed_match_it_never_names_schedule", t_own_a_confirmed_match_never_names_schedule})
