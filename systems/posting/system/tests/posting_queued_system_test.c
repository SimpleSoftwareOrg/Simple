#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { QUEUED_SOON = POSTING_BENCH_START_UTC + 50, QUEUED_MOVE_S = 3600, QUEUED_CASES = 3,
       QUEUED_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct queued_case {
    const char *online;
    uint8_t channel;
    uint8_t service;
    uint8_t outcome_class;
    uint8_t reserved[5];
} queued_case;

static const queued_case queued_cases[QUEUED_CASES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", 1, 1, 2, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", 3, 3, 1, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", 4, 4, 1, {0}},
};

static int32_t queued_weight(const rawfile_record *rec) {
    channels_started started;
    channels_ended ended;
    if (rec->head.kind == CHANNELS_STARTED && rec->head.len == sizeof started) {
        memcpy(&started, rec->payload, sizeof started);
        return started.operation != CHANNELS_OP_CHECK && started.operation != CHANNELS_OP_TOKEN_REFRESH ? 1 : 0;
    }
    if (rec->head.kind != CHANNELS_ENDED || rec->head.len < sizeof ended) return 0;
    memcpy(&ended, rec->payload, sizeof ended);
    return ended.result == CHANNELS_RESULT_CONTENT_REFUSED && ended.call != 0 ? -1 : 0;
}

static int32_t queued_left(void) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    int32_t count = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        count += queued_weight(&rec);
        offset += rec.size;
    }
    return count;
}

static void queued_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
}

static void queued_switch(ctest_t *test, const queued_case *item, uint8_t enabled) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), item->channel, enabled), EVSTEP_DONE);
}

static void queued_rights(ctest_t *test, const queued_case *item, uint16_t flags) {
    const e2e_chan_spec spec = {.flags = flags, .channel = item->channel, .mode = EDITORIAL_MODE_API,
                                .outcome_class = item->outcome_class, .service = item->service};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE);
}

static void queued_live_and_stopped(ctest_t *test, const queued_case *item) {
    approval_kit_open(test, item->channel, QUEUED_CAN_BOTH);
    approval_kit_schedule(test, item->channel, QUEUED_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, item->online);
    queued_wait(test);
    CHECK_EQ_I64(test, queued_left(), 1);
    queued_switch(test, item, 0);
}

static void queued_deletion(ctest_t *test, const queued_case *item) {
    queued_live_and_stopped(test, item);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !approval_kit_says("Simple has deleted nothing"));
    queued_wait(test);
}

static void queued_runs_again(ctest_t *test, const queued_case *item, int32_t left) {
    approval_kit_restart(test);
    queued_switch(test, item, 1);
    queued_wait(test);
    CHECK_EQ_I64(test, queued_left(), left);
}

static bool queued_alert(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(words);
}

static void t_queued_deletion_with_its_right_leaves(ctest_t *test) {
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        queued_deletion(test, &queued_cases[index]);
        queued_runs_again(test, &queued_cases[index], 2);
    }
}

static void t_queued_deletion_does_not_leave_without_the_right(ctest_t *test) {
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        queued_deletion(test, &queued_cases[index]);
        queued_rights(test, &queued_cases[index], EDITORIAL_CHAN_CAN_EDIT);
        queued_runs_again(test, &queued_cases[index], 1);
        CHECK(test, queued_alert(test, "alerts: 1 ") && approval_kit_says("by hand"));
    }
}

static void t_queued_deletion_does_not_leave_once_it_was_denied(ctest_t *test) {
    for (uint32_t index = 0; index < 2u * QUEUED_CASES; index++) {
        const queued_case *item = &queued_cases[index / 2u];
        queued_deletion(test, item);
        if (index % 2u == 0) queued_rights(test, item, EDITORIAL_CHAN_CAN_EDIT);
        else approval_kit_move_place(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Simple has deleted nothing"));
        if (index % 2u == 0) queued_rights(test, item, QUEUED_CAN_BOTH);
        queued_runs_again(test, item, 1);
        CHECK(test, queued_alert(test, "alerts: 1 "));
    }
}

static void t_queued_deletion_keeps_the_number_of_the_answer(ctest_t *test) {
    static const char *const typed[QUEUED_CASES] = {"43", "live98", "100000000001_43"};
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        const queued_case *item = &queued_cases[index];
        char args[160] = "{\"pub_id\":\"";
        uint32_t used = 11;
        uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
        queued_deletion(test, item);
        CHECK(test, publications_key(approval_kit_post()->post_id, 1u, item->channel, pub_id));
        for (uint32_t byte = 0; byte < EDITORIAL_ID_BYTES; byte++) (void)snprintf(args + used + 2u * byte, 3u, "%02x", (unsigned)pub_id[byte]);
        used += 2u * EDITORIAL_ID_BYTES;
        (void)snprintf(args + used, sizeof args - used, "\",\"outcome\":\"online\",\"message\":\"%s\"}", typed[index]);
        CHECK(test, !approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
        queued_runs_again(test, item, 2);
        CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), typed[index]));
    }
}

static void queued_change(ctest_t *test, const queued_case *item) {
    queued_live_and_stopped(test, item);
    approval_kit_event(test, APPROVAL_KIT_START + QUEUED_MOVE_S, 1);
    queued_wait(test);
    CHECK(test, approval_kit_approve(test));
    queued_wait(test);
}

static void t_queued_request_does_not_leave_for_another_place(ctest_t *test) {
    for (uint32_t index = 0; index < 2u * QUEUED_CASES; index++) {
        const queued_case *item = &queued_cases[index / 2u];
        if (index % 2u == 0) queued_deletion(test, item);
        else queued_change(test, item);
        approval_kit_move_place(test);
        queued_runs_again(test, item, 1);
        CHECK(test, queued_alert(test, "alerts: 1 "));
    }
}

static void t_queued_change_of_a_withdrawn_post_does_not_leave(ctest_t *test) {
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        const queued_case *item = &queued_cases[index];
        queued_change(test, item);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        queued_wait(test);
        queued_runs_again(test, item, 2);
        CHECK(test, queued_alert(test, "alerts: 0 "));
    }
}

static void t_queued_change_does_not_leave_once_the_event_moved_again(ctest_t *test) {
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        const queued_case *item = &queued_cases[index];
        queued_change(test, item);
        approval_kit_event(test, APPROVAL_KIT_START + 6 * QUEUED_MOVE_S, 1);
        queued_wait(test);
        queued_runs_again(test, item, 1);
        CHECK(test, queued_alert(test, "alerts: 1 ") && !approval_kit_says("the channel refused"));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come at two\""));
        CHECK(test, approval_kit_approve(test) && approval_kit_says("it changes the post that is live"));
        queued_wait(test);
        CHECK_EQ_I64(test, queued_left(), 2);
    }
}

static void t_queued_change_leaves_when_all_holds(ctest_t *test) {
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        queued_change(test, &queued_cases[index]);
        queued_runs_again(test, &queued_cases[index], 2);
    }
}

static void t_queued_change_does_not_leave_without_the_right(ctest_t *test) {
    for (uint32_t index = 0; index < QUEUED_CASES; index++) {
        const queued_case *item = &queued_cases[index];
        queued_change(test, item);
        queued_rights(test, item, EDITORIAL_CHAN_CAN_DELETE);
        queued_runs_again(test, item, 1);
        CHECK(test, queued_alert(test, "alerts: 1 "));
    }
}

CTEST_SUITE("posting_queued",
            {"deletion_with_its_right_leaves", t_queued_deletion_with_its_right_leaves},
            {"deletion_keeps_the_number_of_the_answer", t_queued_deletion_keeps_the_number_of_the_answer},
            {"deletion_does_not_leave_without_the_right", t_queued_deletion_does_not_leave_without_the_right},
            {"deletion_does_not_leave_once_it_was_denied", t_queued_deletion_does_not_leave_once_it_was_denied},
            {"request_does_not_leave_for_another_place", t_queued_request_does_not_leave_for_another_place},
            {"change_of_a_withdrawn_post_does_not_leave", t_queued_change_of_a_withdrawn_post_does_not_leave},
            {"change_does_not_leave_once_the_event_moved_again", t_queued_change_does_not_leave_once_the_event_moved_again},
            {"change_leaves_when_all_holds", t_queued_change_leaves_when_all_holds},
            {"change_does_not_leave_without_the_right", t_queued_change_does_not_leave_without_the_right})
