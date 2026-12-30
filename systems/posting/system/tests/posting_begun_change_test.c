#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { BEGUN_SOON = POSTING_BENCH_START_UTC + 50, BEGUN_MOVE_S = 3600, BEGUN_LONG_S = 7200, BEGUN_SERVICES = 4, BEGUN_PUBLISHED = 1, BEGUN_HASH = 65,
       BEGUN_CANCELLED = 3, BEGUN_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct begun_change {
    void (*make)(ctest_t *test);
    const char *alerts;
    uint8_t state;
    uint8_t reserved[7];
} begun_change;

static const uint8_t begun_services[BEGUN_SERVICES] = {1, 3, 4, 5};

typedef struct begun_online {
    const char *body;
    uint8_t channel;
    uint8_t reserved[7];
} begun_online;

static const begun_online begun_onlines[] = {
    {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", 4, {0}},
};

static void begun_rename(ctest_t *test) {
    approval_kit_name(test, "Summer Show");
}

static void begun_move(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + BEGUN_MOVE_S, BEGUN_PUBLISHED);
}

static void begun_cancel(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START, BEGUN_CANCELLED);
}

static void begun_lengthen(ctest_t *test) {
    calendar_event_set event = {.start_utc = APPROVAL_KIT_START, .end_utc = APPROVAL_KIT_START + BEGUN_LONG_S + BEGUN_MOVE_S, .brand = 1,
                                .status = BEGUN_PUBLISHED};
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVSTEP_DONE);
}

static void begun_same_name(ctest_t *test) {
    approval_kit_name(test, "Winter Show");
}

static const begun_change begun_changes[] = {
    {begun_rename, "the event's title or its end is no longer the approved one", EDITORIAL_POST_STALE_STATE, {0}},
    {begun_lengthen, "the event's title or its end is no longer the approved one", EDITORIAL_POST_STALE_STATE, {0}},
    {begun_move, "the event was moved from", EDITORIAL_POST_STALE_STATE, {0}},
    {approval_kit_move_place, "the place this post goes to was changed", EDITORIAL_POST_STALE_STATE, {0}},
    {begun_cancel, "alerts: 0 ", EDITORIAL_POST_WITHDRAWN_STATE, {0}},
};

static void begun_due(ctest_t *test, uint8_t channel) {
    approval_kit_open(test, channel, BEGUN_CAN_BOTH);
    approval_kit_schedule(test, channel, BEGUN_SOON);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void begun_stops(ctest_t *test, const begun_change *change, bool restarts) {
    change->make(test);
    if (restarts) approval_kit_restart(test);
    for (uint32_t round = 0; round < 4u; round++) approval_kit_run_to_call(test);
    approval_kit_no_send_leaves(test);
    CHECK_EQ_U64(test, approval_kit_post()->state, change->state);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(change->alerts));
}

static void t_begun_a_changed_event_stops_the_call(ctest_t *test) {
    const uint32_t changes = sizeof begun_changes / sizeof begun_changes[0];
    for (uint32_t index = 0; index < 2u * BEGUN_SERVICES * changes; index++) {
        begun_due(test, begun_services[index / 2u % BEGUN_SERVICES]);
        begun_stops(test, &begun_changes[index / 2u / BEGUN_SERVICES], index % 2u != 0);
    }
}

static void t_begun_the_same_name_again_stops_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < BEGUN_SERVICES; index++) {
        begun_due(test, begun_services[index]);
        begun_same_name(test);
        approval_kit_restart(test);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        approval_kit_one_send_leaves(test);
    }
}

static void t_begun_a_stopped_post_goes_out_after_a_new_approval(ctest_t *test) {
    begun_due(test, begun_services[0]);
    begun_stops(test, &begun_changes[0], true);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Summer Show, come and dance\"") && approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    for (uint32_t round = 0; round < 2u; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Summer Show, come and dance"));
}

static bool begun_show(ctest_t *test, char hash[BEGUN_HASH]) {
    static const char label[] = "content_hash: ";
    const char *found;
    (void)approval_kit_post_tool(test, POSTING_TOOL_SHOW, "");
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return false;
    (void)snprintf(hash, BEGUN_HASH, "%.64s", found + strlen(label));
    return true;
}

static bool begun_approve(ctest_t *test, const char *hash) {
    char more[2 * BEGUN_HASH];
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", hash);
    return approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more);
}

static void begun_draft(ctest_t *test, uint8_t channel, char hash[BEGUN_HASH]) {
    approval_kit_open(test, channel, BEGUN_CAN_BOTH);
    approval_kit_draft(test, channel);
    CHECK(test, begun_show(test, hash));
}

static void t_begun_only_what_was_shown_is_approved(ctest_t *test) {
    static void (*const changes[])(ctest_t *test) = {begun_rename, begun_lengthen, begun_move};
    char hash[BEGUN_HASH] = "";
    for (uint32_t index = 0; index < BEGUN_SERVICES * 3u; index++) {
        begun_draft(test, begun_services[index % BEGUN_SERVICES], hash);
        changes[index / BEGUN_SERVICES](test);
        CHECK(test, !begun_approve(test, hash));
        CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
    }
}

static void t_begun_shown_again_it_is_approved(ctest_t *test) {
    char hash[BEGUN_HASH] = "";
    for (uint32_t index = 0; index < BEGUN_SERVICES; index++) {
        begun_draft(test, begun_services[index], hash);
        begun_rename(test);
        CHECK(test, !begun_approve(test, hash) && begun_show(test, hash) && approval_kit_says("Summer Show"));
        approval_kit_restart(test);
        CHECK(test, begun_approve(test, hash));
        CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_APPROVED_STATE);
    }
}

static void begun_is_decided_in_its_step(ctest_t *test) {
    const posting_bench_record *wanted = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_APPROVE_WANTED);
    const posting_bench_record *approved = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_POST_APPROVED);
    CHECK(test, wanted != NULL && approved != NULL);
    if (wanted == NULL || approved == NULL) return;
    CHECK_EQ_U64(test, approved->head.cause, wanted->head.seq);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_APPROVED_STATE);
}

static void t_begun_a_change_comes_before_or_after_an_approval_never_inside(ctest_t *test) {
    static const begun_change changes[] = {{begun_rename, "the event's title or its end is no longer the approved one", 0, {0}},
                                           {begun_lengthen, "the event's title or its end is no longer the approved one", 0, {0}},
                                           {begun_move, "the event was moved from", 0, {0}}};
    char hash[BEGUN_HASH] = "";
    for (uint32_t index = 0; index < BEGUN_SERVICES * 3u; index++) {
        begun_draft(test, begun_services[index % BEGUN_SERVICES], hash);
        CHECK(test, begun_approve(test, hash));
        begun_is_decided_in_its_step(test);
        changes[index / BEGUN_SERVICES].make(test);
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        CHECK(test, approval_kit_says(changes[index / BEGUN_SERVICES].alerts));
        for (uint32_t round = 0; round < 2u; round++) approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
    }
}

static void begun_change_waits(ctest_t *test, const begun_online *online) {
    begun_due(test, online->channel);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online->body);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), online->channel, 0), EVSTEP_DONE);
    begun_move(test);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
}

static void t_begun_a_changed_event_stops_a_waiting_correction(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof begun_onlines / sizeof begun_onlines[0]; index++) {
        begun_change_waits(test, &begun_onlines[index]);
        begun_rename(test);
        approval_kit_restart(test);
        CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), begun_onlines[index].channel, 1), EVSTEP_DONE);
        for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
        CHECK(test, approval_kit_says("the old text is still online"));
    }
}

CTEST_SUITE("posting_begun_change",
            {"a_changed_event_stops_the_call", t_begun_a_changed_event_stops_the_call},
            {"a_changed_event_stops_a_waiting_correction", t_begun_a_changed_event_stops_a_waiting_correction},
            {"only_what_was_shown_is_approved", t_begun_only_what_was_shown_is_approved},
            {"a_change_comes_before_or_after_an_approval_never_inside", t_begun_a_change_comes_before_or_after_an_approval_never_inside},
            {"shown_again_it_is_approved", t_begun_shown_again_it_is_approved},
            {"the_same_name_again_stops_nothing", t_begun_the_same_name_again_stops_nothing},
            {"a_stopped_post_goes_out_after_a_new_approval", t_begun_a_stopped_post_goes_out_after_a_new_approval})
