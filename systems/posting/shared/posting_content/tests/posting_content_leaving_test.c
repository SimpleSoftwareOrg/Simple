#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { LEAVING_START = 1800007200, LEAVING_CHANNEL = 3 };

static posting_content_state leaving_state;
static posting_content_approval leaving_found;
static const uint8_t leaving_post[EDITORIAL_ID_BYTES] = {9};

static void leaving_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&leaving_state, &head, payload);
    }
}

static void leaving_draft(ctest_t *test, uint32_t revision) {
    editorial_post_drafted fact = {.post_id = {9}, .event_start_utc = LEAVING_START, .revision = revision, .text_bytes = 4, .channel = LEAVING_CHANNEL,
                                   .brand = 1, .lang = {'e', 'n'}, .origin = 1, .images = "square"};
    posting_approval_mark_no_event(fact.event_id);
    CHECK(test, posting_content_kit_post(&leaving_state, &fact, "Text"));
}

static bool leaving_look(void) {
    return posting_content_approval_of(&leaving_state, leaving_post, &leaving_found);
}

static void leaving_call(uint16_t kind, uint16_t operation, uint8_t result) {
    const channels_started started = {.pub_id = {1}, .operation = operation, .channel = LEAVING_CHANNEL};
    const channels_ended ended = {.pub_id = {1}, .operation = operation, .channel = LEAVING_CHANNEL, .result = result};
    if (kind == CHANNELS_STARTED) leaving_fold(kind, &started, sizeof started);
    else leaving_fold(kind, &ended, sizeof ended);
}

static void leaving_plan_and_withdraw(ctest_t *test) {
    const editorial_pub_due due = {.pub_id = {1}, .post_id = {9}, .due_utc = 1800000060, .revision = 1, .channel = LEAVING_CHANNEL, .mode = 1};
    const editorial_post_withdrawn withdrawn = {.post_id = {9}, .revision = 1, .reason = EDITORIAL_WITHDRAW_PERSON, .person = 9};
    memset(&leaving_state, 0, sizeof leaving_state);
    leaving_state.channels[LEAVING_CHANNEL - 1] = (posting_content_channel){.has_desc = 1, .desc = {.service = 1, .image_max = 1}};
    leaving_state.channels[LEAVING_CHANNEL - 1].desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    leaving_draft(test, 1);
    leaving_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    leaving_fold(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn);
    leaving_draft(test, 2);
    CHECK(test, posting_content_kit_approve(&leaving_state, leaving_post));
}

static void t_a_new_text_waits_for_a_withdrawn_send_on_its_way(ctest_t *test) {
    const editorial_pub_failed failed = {.pub_id = {1}};
    leaving_plan_and_withdraw(test);
    leaving_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    CHECK(test, leaving_look());
    CHECK_EQ_U64(test, leaving_found.older_live, POSTING_CONTENT_LIVE_LEAVING);
    CHECK_EQ_U64(test, leaving_found.edits_live, 0);
    CHECK_EQ_U64(test, leaving_found.send_why, POSTING_APPROVAL_OLD_ONLINE);
    leaving_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
    CHECK(test, leaving_look());
    CHECK_EQ_U64(test, leaving_found.older_live, 0);
    CHECK_EQ_U64(test, leaving_found.send_why, POSTING_APPROVAL_OK);
}

static void t_a_withdrawn_send_without_an_open_call_holds_nothing_back(ctest_t *test) {
    leaving_plan_and_withdraw(test);
    CHECK(test, leaving_look() && leaving_found.send_why == POSTING_APPROVAL_OK);
    leaving_call(CHANNELS_STARTED, CHANNELS_OP_EDIT, 0);
    CHECK(test, leaving_look() && leaving_found.send_why == POSTING_APPROVAL_OK);
    leaving_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    leaving_call(CHANNELS_ENDED, CHANNELS_OP_SEND, CHANNELS_RESULT_AUTH_REFUSED);
    CHECK(test, leaving_look() && leaving_found.send_why == POSTING_APPROVAL_OK);
    leaving_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    leaving_call(CHANNELS_ENDED, CHANNELS_OP_SEND, CHANNELS_RESULT_LIVE);
    CHECK(test, leaving_look() && leaving_found.send_why == POSTING_APPROVAL_OLD_ONLINE);
}

static void t_a_withdrawal_sees_the_step_that_publishes(ctest_t *test) {
    leaving_plan_and_withdraw(test);
    leaving_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    leaving_call(CHANNELS_ENDED, CHANNELS_OP_SEND, CHANNELS_RESULT_CONTAINER_READY);
    CHECK(test, leaving_look() && leaving_found.send_why == POSTING_APPROVAL_OK);
    leaving_call(CHANNELS_STARTED, CHANNELS_OP_PUBLISH_STEP, 0);
    CHECK(test, leaving_look() && leaving_found.send_why == POSTING_APPROVAL_OLD_ONLINE);
}

CTEST_SUITE("posting_content_leaving",
            {"a_withdrawal_sees_the_step_that_publishes", t_a_withdrawal_sees_the_step_that_publishes},
            {"a_withdrawn_send_without_an_open_call_holds_nothing_back", t_a_withdrawn_send_without_an_open_call_holds_nothing_back},
            {"a_new_text_waits_for_a_withdrawn_send_on_its_way", t_a_new_text_waits_for_a_withdrawn_send_on_its_way})
