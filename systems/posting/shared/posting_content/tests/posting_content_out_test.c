#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/editorial_follow/editorial_follow.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { COUT_START = 1800007200, COUT_DUE = 1800003600, COUT_CHANNEL = 3, COUT_OLD = 1, COUT_NEW = 2 };

static posting_content_state cout_state;
static const uint8_t cout_post[EDITORIAL_ID_BYTES] = {9};

static void cout_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&cout_state, &head, payload);
    }
}

static void cout_text(ctest_t *test, uint32_t revision) {
    editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = COUT_START, .revision = revision,
                                   .text_bytes = 4, .channel = COUT_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    CHECK(test, posting_content_kit_post(&cout_state, &fact, "Text"));
}

static void cout_due(uint8_t number, uint32_t revision, int64_t due_utc) {
    editorial_pub_due due = {.pub_id = {number}, .post_id = {9}, .due_utc = due_utc, .revision = revision, .channel = COUT_CHANNEL,
                             .mode = EDITORIAL_MODE_API};
    cout_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void cout_open(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES] = {7};
    memset(&cout_state, 0, sizeof cout_state);
    CHECK(test, posting_content_kit_event(&cout_state, event_id, COUT_START));
    cout_text(test, COUT_OLD);
    CHECK(test, posting_content_kit_approve(&cout_state, cout_post));
    cout_due(COUT_OLD, COUT_OLD, COUT_DUE);
}

static void cout_can(uint16_t flags) {
    cout_state.channels[COUT_CHANNEL - 1u].has_desc = 1;
    cout_state.channels[COUT_CHANNEL - 1u].desc.flags = flags;
}

static void cout_live(uint8_t number) {
    editorial_pub_live event = {.pub_id = {number}, .channel = COUT_CHANNEL, .confirmed = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    cout_fold(EDITORIAL_PUB_LIVE, &event, sizeof event);
}

static void cout_started(uint8_t number, uint16_t operation) {
    channels_started event = {.pub_id = {number}, .channel = COUT_CHANNEL, .operation = operation, .call = 1, .attempt = 1};
    cout_fold(CHANNELS_STARTED, &event, sizeof event);
}

static void cout_ended(uint8_t number, uint16_t operation, uint8_t result) {
    channels_ended event = {.pub_id = {number}, .channel = COUT_CHANNEL, .operation = operation, .result = result, .call = 1};
    cout_fold(CHANNELS_ENDED, &event, sizeof event);
}

static void cout_follow(uint8_t number, uint8_t operation) {
    editorial_pub_follow_op event = {.pub_id = {number}, .old_pub_id = {COUT_OLD}, .post_id = {9}, .revision = number,
                                     .operation = operation, .channel = COUT_CHANNEL};
    cout_fold(EDITORIAL_PUB_FOLLOW_OP, &event, sizeof event);
}

static void cout_closed(uint8_t number, uint8_t reason) {
    editorial_pub_follow_closed event = {.pub_id = {number}, .post_id = {9}, .channel = COUT_CHANNEL, .reason = reason};
    cout_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &event, sizeof event);
}

static void cout_alert(uint8_t number, uint8_t reason) {
    editorial_pub_follow_alert event = {.pub_id = {number}, .post_id = {9}, .event_id = {7}, .channel = COUT_CHANNEL, .reason = reason};
    cout_fold(EDITORIAL_PUB_FOLLOW_ALERT, &event, sizeof event);
}

static void cout_approve(ctest_t *test, uint32_t revision) {
    static posting_content_approval found;
    editorial_post_approved event = {.post_id = {9}, .revision = revision, .person = 9};
    CHECK(test, posting_content_approval_of(&cout_state, cout_post, &found));
    memcpy(event.content_hash, found.hash, sizeof event.content_hash);
    cout_fold(EDITORIAL_POST_APPROVED, &event, sizeof event);
}

static posting_book_answer cout_ask(void) {
    return posting_content_out_of_post(&cout_state, cout_post);
}

static void cout_next(ctest_t *test) {
    cout_text(test, COUT_NEW);
    cout_approve(test, COUT_NEW);
}

static void t_cout_a_due_message_counts_from_its_call_on(ctest_t *test) {
    cout_open(test);
    cout_next(test);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
    CHECK(test, !posting_content_is_held(&cout_state, cout_post));
    cout_started(COUT_OLD, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_MAYBE);
    cout_ended(COUT_OLD, CHANNELS_OP_SEND, CHANNELS_RESULT_LIVE);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_MAYBE);
    CHECK(test, posting_content_is_held(&cout_state, cout_post));
    cout_live(COUT_OLD);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_ONLINE);
}

static void t_cout_any_message_counts_that_of_the_present_text_too(ctest_t *test) {
    cout_open(test);
    CHECK_EQ_U64(test, posting_content_out_of_any(&cout_state, cout_post).out, POSTING_BOOK_OUT_NONE);
    cout_started(COUT_OLD, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, posting_content_out_of_any(&cout_state, cout_post).out, POSTING_BOOK_OUT_MAYBE);
    cout_live(COUT_OLD);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
    CHECK_EQ_U64(test, posting_content_out_of_any(&cout_state, cout_post).out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, posting_content_out_of_any(&cout_state, NULL).out, POSTING_BOOK_OUT_NONE);
}

static void cout_no_second_one(ctest_t *test) {
    static const uint8_t next_pub[EDITORIAL_ID_BYTES] = {COUT_NEW};
    CHECK_EQ_U64(test, posting_content_out_of_pub(&cout_state, next_pub).out, POSTING_BOOK_OUT_MAYBE);
    cout_ended(COUT_OLD, CHANNELS_OP_SEND, CHANNELS_RESULT_LIVE);
    CHECK_EQ_U64(test, posting_content_out_of_pub(&cout_state, next_pub).out, POSTING_BOOK_OUT_MAYBE);
    cout_live(COUT_OLD);
    CHECK_EQ_U64(test, posting_content_out_of_pub(&cout_state, next_pub).out, POSTING_BOOK_OUT_ONLINE);
}

static void t_cout_in_both_orders_of_a_tick_no_second_one_goes_out(ctest_t *test) {
    cout_open(test);
    cout_next(test);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
    cout_due(COUT_NEW, COUT_NEW, COUT_DUE);
    cout_started(COUT_OLD, CHANNELS_OP_SEND);
    cout_no_second_one(test);
    cout_open(test);
    cout_next(test);
    cout_started(COUT_OLD, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_MAYBE);
    cout_due(COUT_NEW, COUT_NEW, COUT_DUE);
    cout_no_second_one(test);
}

static void t_cout_a_call_that_left_nothing_frees_the_post(ctest_t *test) {
    static const uint8_t results[] = {CHANNELS_RESULT_RETRY, CHANNELS_RESULT_RATE_LIMITED, CHANNELS_RESULT_QUEUE_BUSY,
                                      CHANNELS_RESULT_AUTH_REFUSED, CHANNELS_RESULT_CONTENT_REFUSED, CHANNELS_RESULT_CONTAINER_READY};
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_PUBLISH_STEP};
    for (size_t index = 0; index < 2 * sizeof results; index++) {
        const uint16_t operation = operations[index % 2];
        cout_open(test);
        cout_next(test);
        cout_started(COUT_OLD, operation);
        CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_MAYBE);
        cout_ended(COUT_OLD, operation, results[index / 2]);
        CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
    }
}

static void t_cout_a_lost_call_is_not_cleared_by_a_look_or_a_refusal(ctest_t *test) {
    static const uint8_t results[] = {CHANNELS_RESULT_RATE_LIMITED, CHANNELS_RESULT_AUTH_REFUSED, CHANNELS_RESULT_QUEUE_BUSY};
    editorial_pub_failed failed = {.pub_id = {COUT_OLD}, .channel = COUT_CHANNEL};
    for (size_t index = 0; index < sizeof results; index++) {
        cout_open(test);
        cout_next(test);
        cout_started(COUT_OLD, CHANNELS_OP_SEND);
        cout_ended(COUT_OLD, CHANNELS_OP_SEND, CHANNELS_RESULT_UNKNOWN);
        cout_started(COUT_OLD, CHANNELS_OP_CHECK);
        cout_ended(COUT_OLD, CHANNELS_OP_CHECK, results[index]);
        cout_ended(COUT_OLD, CHANNELS_OP_SEND, CHANNELS_RESULT_CONTENT_REFUSED);
        CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_MAYBE);
        cout_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
        CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
    }
}

static void t_cout_a_deletion_goes_through_its_lines(ctest_t *test) {
    cout_open(test);
    cout_live(COUT_OLD);
    cout_next(test);
    cout_follow(COUT_OLD, EDITORIAL_FOLLOW_OP_DELETE);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_LEAVING);
    cout_ended(COUT_OLD, CHANNELS_OP_DELETE, CHANNELS_RESULT_RATE_LIMITED);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_LEAVING);
    cout_ended(COUT_OLD, CHANNELS_OP_DELETE, CHANNELS_RESULT_UNKNOWN);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_LEAVING);
    cout_ended(COUT_OLD, CHANNELS_OP_DELETE, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, cout_ask().is_unwanted, 1);
    cout_closed(COUT_OLD, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
    CHECK(test, posting_content_is_held(&cout_state, cout_post));
}

static void t_cout_a_deletion_left_to_a_person_is_unwanted(ctest_t *test) {
    for (uint8_t reason = EDITORIAL_FOLLOW_ALERT_CHANGED; reason <= EDITORIAL_FOLLOW_ALERT_MAX; reason++) {
        const bool ends = reason == EDITORIAL_FOLLOW_ALERT_PERSON || reason >= EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
        cout_open(test);
        cout_can(EDITORIAL_CHAN_CAN_DELETE);
        cout_live(COUT_OLD);
        cout_text(test, COUT_NEW);
        cout_alert(COUT_OLD, reason);
        CHECK_EQ_U64(test, cout_ask().is_unwanted, ends ? 1 : 0);
        cout_approve(test, COUT_NEW);
        CHECK_EQ_U64(test, cout_ask().is_unwanted, ends ? 1 : 0);
        cout_approve(test, COUT_NEW);
        CHECK_EQ_U64(test, cout_ask().is_unwanted, ends ? 1 : 0);
        CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_ONLINE);
    }
}

static void t_cout_without_the_right_only_a_change_makes_it_wanted(ctest_t *test) {
    cout_open(test);
    cout_can(0);
    cout_live(COUT_OLD);
    cout_text(test, COUT_NEW);
    cout_alert(COUT_OLD, EDITORIAL_FOLLOW_ALERT_PERSON);
    cout_approve(test, COUT_NEW);
    cout_approve(test, COUT_NEW);
    CHECK_EQ_U64(test, cout_ask().is_unwanted, 1);
    cout_can(EDITORIAL_CHAN_CAN_EDIT);
    cout_approve(test, COUT_NEW);
    CHECK_EQ_U64(test, cout_ask().is_unwanted, 0);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_ONLINE);
}

static void t_cout_a_chain_of_changes_is_one_message(ctest_t *test) {
    cout_open(test);
    cout_live(COUT_OLD);
    cout_next(test);
    cout_due(COUT_NEW, COUT_NEW, 0);
    cout_follow(COUT_NEW, EDITORIAL_FOLLOW_OP_EDIT);
    cout_live(COUT_NEW);
    cout_closed(COUT_OLD, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    cout_text(test, COUT_NEW + 1);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, cout_ask().pub->revision, COUT_NEW);
    cout_closed(COUT_NEW, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK_EQ_U64(test, cout_ask().out, POSTING_BOOK_OUT_NONE);
}

static void t_cout_the_mark_goes_with_a_plan_a_text_or_a_free_approval(ctest_t *test) {
    editorial_post_scheduled plan = {.post_id = {9}, .revision = COUT_NEW, .due_utc = COUT_DUE};
    cout_open(test);
    cout_live(COUT_OLD);
    cout_next(test);
    CHECK(test, posting_content_is_held(&cout_state, cout_post));
    cout_closed(COUT_OLD, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, posting_content_is_held(&cout_state, cout_post));
    cout_fold(EDITORIAL_POST_SCHEDULED, &plan, sizeof plan);
    CHECK(test, !posting_content_is_held(&cout_state, cout_post));
    cout_open(test);
    cout_live(COUT_OLD);
    cout_next(test);
    cout_text(test, COUT_NEW + 1);
    CHECK(test, !posting_content_is_held(&cout_state, cout_post));
    cout_closed(COUT_OLD, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    cout_approve(test, COUT_NEW + 1);
    CHECK(test, !posting_content_is_held(&cout_state, cout_post));
}

static void cout_open_change(ctest_t *test) {
    cout_open(test);
    cout_live(COUT_OLD);
    cout_due(COUT_NEW, COUT_NEW, 0);
}

static uint8_t cout_change_after(uint8_t result, uint8_t outcome, uint16_t http_status) {
    channels_ended event = {.pub_id = {COUT_NEW}, .channel = COUT_CHANNEL, .operation = CHANNELS_OP_EDIT, .result = result,
                            .outcall_outcome = outcome, .http_status = http_status, .call = 1};
    cout_started(COUT_NEW, CHANNELS_OP_EDIT);
    cout_fold(CHANNELS_ENDED, &event, sizeof event);
    return cout_state.pubs[posting_book_find_pub(cout_state.pubs, event.pub_id)].change;
}

static void t_cout_a_change_is_unsent_only_when_no_request_went_out(ctest_t *test) {
    cout_open_change(test);
    CHECK_EQ_U64(test, cout_change_after(CHANNELS_RESULT_QUEUE_BUSY, OUTCALL_OUTCOME_NOT_CONFIGURED, 0), POSTING_BOOK_CHANGE_NONE);
    CHECK_EQ_U64(test, cout_change_after(CHANNELS_RESULT_CONTENT_REFUSED, OUTCALL_OUTCOME_REFUSED, 0), POSTING_BOOK_CHANGE_UNSENT);
    CHECK_EQ_U64(test, cout_change_after(CHANNELS_RESULT_CONTENT_REFUSED, OUTCALL_OUTCOME_OK, 0), POSTING_BOOK_CHANGE_UNSENT);
    CHECK_EQ_U64(test, cout_change_after(CHANNELS_RESULT_CONTENT_REFUSED, OUTCALL_OUTCOME_TOO_LARGE, 0), POSTING_BOOK_CHANGE_SENT);
    CHECK_EQ_U64(test, cout_change_after(CHANNELS_RESULT_CONTENT_REFUSED, OUTCALL_OUTCOME_REFUSED, 0), POSTING_BOOK_CHANGE_SENT);
    cout_open_change(test);
    CHECK_EQ_U64(test, cout_change_after(CHANNELS_RESULT_CONTENT_REFUSED, OUTCALL_OUTCOME_REFUSED, 400), POSTING_BOOK_CHANGE_SENT);
}

static uint8_t cout_change_given_up(uint8_t actor) {
    const editorial_pub_failed event = {.pub_id = {COUT_NEW}, .channel = COUT_CHANNEL, .actor = actor};
    cout_fold(EDITORIAL_PUB_FAILED, &event, sizeof event);
    return cout_state.pubs[posting_book_find_pub(cout_state.pubs, event.pub_id)].change;
}

static void t_cout_a_change_given_up_is_unsent_before_its_call_or_on_a_word(ctest_t *test) {
    cout_open_change(test);
    CHECK_EQ_U64(test, cout_change_given_up(EDITORIAL_PUB_ACTOR_SYSTEM), POSTING_BOOK_CHANGE_UNSENT);
    cout_open_change(test);
    cout_started(COUT_NEW, CHANNELS_OP_EDIT);
    CHECK_EQ_U64(test, cout_change_given_up(EDITORIAL_PUB_ACTOR_SYSTEM), POSTING_BOOK_CHANGE_CALL_OUT);
    CHECK_EQ_U64(test, cout_change_given_up(EDITORIAL_PUB_ACTOR_PERSON), POSTING_BOOK_CHANGE_UNSENT);
    cout_open(test);
    CHECK_EQ_U64(test, cout_state.pubs[0].change, POSTING_BOOK_CHANGE_NONE);
    cout_due(COUT_NEW, COUT_NEW, COUT_DUE);
    CHECK_EQ_U64(test, cout_change_given_up(EDITORIAL_PUB_ACTOR_SYSTEM), POSTING_BOOK_CHANGE_NONE);
    CHECK_EQ_U64(test, cout_change_given_up(EDITORIAL_PUB_ACTOR_PERSON), POSTING_BOOK_CHANGE_NONE);
}

static void t_cout_the_sender_asks_for_its_own_message(ctest_t *test) {
    static const uint8_t next_pub[EDITORIAL_ID_BYTES] = {COUT_NEW};
    posting_book_answer answer;
    cout_open(test);
    cout_live(COUT_OLD);
    cout_next(test);
    answer = posting_content_out_of_pub(&cout_state, next_pub);
    CHECK_EQ_U64(test, answer.has_own_row, 0);
    cout_due(COUT_NEW, COUT_NEW, COUT_DUE);
    answer = posting_content_out_of_pub(&cout_state, next_pub);
    CHECK_EQ_U64(test, answer.has_own_row, 1);
    CHECK_EQ_U64(test, answer.out, POSTING_BOOK_OUT_ONLINE);
    cout_closed(COUT_OLD, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK_EQ_U64(test, posting_content_out_of_pub(&cout_state, next_pub).out, POSTING_BOOK_OUT_NONE);
}

CTEST_SUITE("posting_content_out",
            {"any_message_counts_that_of_the_present_text_too", t_cout_any_message_counts_that_of_the_present_text_too},
            {"a_due_message_counts_from_its_call_on", t_cout_a_due_message_counts_from_its_call_on},
            {"in_both_orders_of_a_tick_no_second_one_goes_out", t_cout_in_both_orders_of_a_tick_no_second_one_goes_out},
            {"a_call_that_left_nothing_frees_the_post", t_cout_a_call_that_left_nothing_frees_the_post},
            {"a_lost_call_is_not_cleared_by_a_look_or_a_refusal", t_cout_a_lost_call_is_not_cleared_by_a_look_or_a_refusal},
            {"a_deletion_goes_through_its_lines", t_cout_a_deletion_goes_through_its_lines},
            {"a_deletion_left_to_a_person_is_unwanted", t_cout_a_deletion_left_to_a_person_is_unwanted},
            {"without_the_right_only_a_change_makes_it_wanted", t_cout_without_the_right_only_a_change_makes_it_wanted},
            {"a_chain_of_changes_is_one_message", t_cout_a_chain_of_changes_is_one_message},
            {"the_mark_goes_with_a_plan_a_text_or_a_free_approval", t_cout_the_mark_goes_with_a_plan_a_text_or_a_free_approval},
            {"a_change_is_unsent_only_when_no_request_went_out", t_cout_a_change_is_unsent_only_when_no_request_went_out},
            {"a_change_given_up_is_unsent_before_its_call_or_on_a_word", t_cout_a_change_given_up_is_unsent_before_its_call_or_on_a_word},
            {"the_sender_asks_for_its_own_message", t_cout_the_sender_asks_for_its_own_message})
