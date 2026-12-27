#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { PROMISE_SERVICES = 3, PROMISE_ROUNDS = 5, PROMISE_MORE = 96, PROMISE_HASH_LABEL = 14,
       PROMISE_DELETES = EDITORIAL_CHAN_CAN_DELETE, PROMISE_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct promise_online {
    const char *body;
    const char *change;
    uint8_t channel;
    uint8_t reserved[7];
} promise_online;

static const promise_online promise_onlines[PROMISE_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", "/editMessage", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", "PATCH", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", "100000000001_42", 4, {0}},
};

static void promise_rounds(ctest_t *test) {
    for (uint32_t round = 0; round < PROMISE_ROUNDS; round++) approval_kit_run_to_call(test);
}

static void promise_flags(ctest_t *test, uint8_t channel, uint16_t flags) {
    const e2e_chan_spec chan = {.channel = channel, .mode = 1, .service = channel, .flags = flags, .image_max = 4};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
}

static void promise_waits(ctest_t *test, const promise_online *online, uint16_t flags) {
    approval_kit_open(test, online->channel, PROMISE_BOTH);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online->body);
    promise_rounds(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""));
    promise_flags(test, online->channel, flags);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void promise_show(ctest_t *test, const char *place, char more[PROMISE_MORE]) {
    const char *hash;
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(place));
    hash = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, hash != NULL);
    if (hash != NULL) (void)snprintf(more, PROMISE_MORE, ",\"content_hash\":\"%.64s\"", hash + PROMISE_HASH_LABEL);
}

static void promise_is_refused(ctest_t *test, const char *more) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more));
    CHECK(test, approval_kit_says("Call show, read it, and approve with the hash it gives."));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    promise_rounds(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_promise_a_lost_edit_ends_the_hash(ctest_t *test) {
    for (uint32_t row = 0; row < PROMISE_SERVICES * 2u; row++) {
        const promise_online *online = &promise_onlines[row / 2u];
        char more[PROMISE_MORE] = "";
        promise_waits(test, online, PROMISE_BOTH);
        promise_show(test, "place: changes the post that is live\n", more);
        promise_flags(test, online->channel, PROMISE_DELETES);
        if ((row & 1u) != 0) approval_kit_restart(test);
        promise_is_refused(test, more);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("place: changes the post that is live"));
    }
}

static void t_promise_the_edit_that_comes_back_holds_it_again(ctest_t *test) {
    for (uint32_t row = 0; row < PROMISE_SERVICES; row++) {
        const promise_online *online = &promise_onlines[row];
        char more[PROMISE_MORE] = "";
        promise_waits(test, online, PROMISE_BOTH);
        promise_show(test, "place: changes the post that is live\n", more);
        promise_flags(test, online->channel, PROMISE_DELETES);
        promise_flags(test, online->channel, PROMISE_BOTH);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        CHECK(test, e2e_area_has_request_text(approval_kit_bench(), online->change));
    }
}

static void t_promise_a_new_post_never_becomes_a_correction(ctest_t *test) {
    for (uint32_t row = 0; row < PROMISE_SERVICES; row++) {
        const promise_online *online = &promise_onlines[row];
        char more[PROMISE_MORE] = "";
        promise_waits(test, online, PROMISE_DELETES);
        promise_show(test, "place: is not sent while the old post is online", more);
        promise_flags(test, online->channel, PROMISE_BOTH);
        promise_is_refused(test, more);
    }
}

CTEST_SUITE("posting_shown_promise", {"a_lost_edit_ends_the_hash", t_promise_a_lost_edit_ends_the_hash},
            {"the_edit_that_comes_back_holds_it_again", t_promise_the_edit_that_comes_back_holds_it_again},
            {"a_new_post_never_becomes_a_correction", t_promise_a_new_post_never_becomes_a_correction})
