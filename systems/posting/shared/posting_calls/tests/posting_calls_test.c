#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_calls/posting_calls.h"

static posting_book_pub calls_pub;

static const posting_book_pub *calls_after(uint8_t operation, uint8_t result, uint16_t http_status) {
    const posting_calls_end ended = {.operation = operation, .result = result, .http_status = http_status};
    memset(&calls_pub, 0, sizeof calls_pub);
    posting_calls_note_started(&calls_pub, operation);
    posting_calls_note_ended(&calls_pub, &ended);
    return &calls_pub;
}

static void t_calls_of_a_change(ctest_t *test) {
    static const uint8_t open_results[] = {POSTING_CALLS_AUTH_REFUSED, POSTING_CALLS_QUEUE_BUSY, POSTING_CALLS_RATE_LIMITED};
    posting_calls_end large = {.operation = POSTING_CALLS_EDIT, .result = POSTING_CALLS_CONTENT_REFUSED};
    for (size_t index = 0; index < sizeof open_results; index++) {
        CHECK_EQ_U64(test, calls_after(POSTING_CALLS_EDIT, open_results[index], 0)->change, POSTING_BOOK_CHANGE_NONE);
    }
    CHECK_EQ_U64(test, calls_after(POSTING_CALLS_EDIT, POSTING_CALLS_CONTENT_REFUSED, 0)->change, POSTING_BOOK_CHANGE_UNSENT);
    CHECK_EQ_U64(test, calls_after(POSTING_CALLS_EDIT, POSTING_CALLS_CONTENT_REFUSED, 400)->change, POSTING_BOOK_CHANGE_SENT);
    CHECK_EQ_U64(test, calls_after(POSTING_CALLS_EDIT, POSTING_CALLS_UNKNOWN, 0)->change, POSTING_BOOK_CHANGE_SENT);
    memset(&calls_pub, 0, sizeof calls_pub);
    large.outcome = POSTING_CALLS_NOT_SENT + 1;
    posting_calls_note_ended(&calls_pub, &large);
    CHECK_EQ_U64(test, calls_pub.change, POSTING_BOOK_CHANGE_SENT);
}

static void t_calls_of_a_send(ctest_t *test) {
    const posting_book_pub *pub = calls_after(POSTING_CALLS_SEND, POSTING_CALLS_CONTENT_REFUSED, 0);
    CHECK_EQ_U64(test, pub->change, POSTING_BOOK_CHANGE_UNSENT);
    CHECK_EQ_U64(test, pub->is_call_out, 0);
    pub = calls_after(POSTING_CALLS_SEND, POSTING_CALLS_CONTENT_REFUSED, 400);
    CHECK_EQ_U64(test, pub->change, POSTING_BOOK_CHANGE_NONE);
    pub = calls_after(POSTING_CALLS_SEND, POSTING_CALLS_LIVE, 200);
    CHECK_EQ_U64(test, pub->is_call_out, 1);
    CHECK_EQ_U64(test, pub->is_answered, 1);
    pub = calls_after(POSTING_CALLS_SEND, POSTING_CALLS_UNKNOWN, 0);
    CHECK_EQ_U64(test, pub->is_lost, 1);
    CHECK_EQ_U64(test, pub->is_call_out, 0);
}

static void t_calls_a_refusal_after_a_lost_answer(ctest_t *test) {
    const posting_calls_end refused = {.operation = POSTING_CALLS_PUBLISH, .result = POSTING_CALLS_CONTENT_REFUSED};
    const posting_book_pub *pub = calls_after(POSTING_CALLS_PUBLISH, POSTING_CALLS_UNKNOWN, 0);
    posting_calls_note_ended(&calls_pub, &refused);
    CHECK_EQ_U64(test, pub->is_lost, 1);
    CHECK_EQ_U64(test, pub->change, POSTING_BOOK_CHANGE_NONE);
}

static void t_calls_a_send_is_under_way_until_it_ends(ctest_t *test) {
    static const uint16_t MAKES[] = {POSTING_CALLS_SEND, POSTING_CALLS_PUBLISH};
    for (size_t index = 0; index < sizeof MAKES / sizeof MAKES[0]; index++) {
        memset(&calls_pub, 0, sizeof calls_pub);
        posting_calls_note_started(&calls_pub, MAKES[index]);
        CHECK_EQ_U64(test, calls_pub.sent.is_under_way, 1);
        CHECK_EQ_U64(test, calls_pub.sent.has_left, 0);
        posting_calls_note_left(&calls_pub, MAKES[index]);
        CHECK_EQ_U64(test, calls_pub.sent.has_left, 1);
        posting_calls_note_ended(&calls_pub, &(posting_calls_end){.operation = MAKES[index], .result = POSTING_CALLS_LIVE});
        CHECK_EQ_U64(test, calls_pub.sent.has_left, 1);
        posting_calls_note_ended(&calls_pub, &(posting_calls_end){.operation = MAKES[index], .result = POSTING_CALLS_RATE_LIMITED});
        CHECK_EQ_U64(test, calls_pub.sent.is_under_way + calls_pub.sent.has_left, 0);
    }
}

static void t_calls_a_change_or_a_look_is_no_send(ctest_t *test) {
    static const uint16_t OTHERS[] = {POSTING_CALLS_EDIT, POSTING_CALLS_DELETE, 4};
    for (size_t index = 0; index < sizeof OTHERS / sizeof OTHERS[0]; index++) {
        memset(&calls_pub, 0, sizeof calls_pub);
        posting_calls_note_started(&calls_pub, OTHERS[index]);
        posting_calls_note_left(&calls_pub, OTHERS[index]);
        CHECK_EQ_U64(test, calls_pub.sent.is_under_way + calls_pub.sent.has_left, 0);
    }
}

CTEST_SUITE("posting_calls",
            {"a_send_is_under_way_until_it_ends", t_calls_a_send_is_under_way_until_it_ends},
            {"a_change_or_a_look_is_no_send", t_calls_a_change_or_a_look_is_no_send},
            {"of_a_change", t_calls_of_a_change},
            {"of_a_send", t_calls_of_a_send},
            {"a_refusal_after_a_lost_answer", t_calls_a_refusal_after_a_lost_answer})
