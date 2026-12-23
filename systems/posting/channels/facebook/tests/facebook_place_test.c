#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

enum { PLACE_OK = 200, PLACE_ASIDE = 302, PLACE_BAD = 400, PLACE_DOWN = 500, PLACE_TEXT_BYTES = 160 };

typedef struct error_row {
    uint32_t code;
    uint32_t subcode;
    uint8_t when_sent;
    uint8_t when_changed;
} error_row;

static facebook_parse_work place_work;
static facebook_parse_output place_out;

static const facebook_parse_output *place_answer(uint16_t operation, uint16_t status, const char *body, bool is_moved) {
    facebook_parse_input input;
    memset(&input, 0, sizeof input);
    input.go_seq = 77;
    input.operation = operation;
    input.http_status = status;
    input.driver_outcome = FACEBOOK_DRIVER_ANSWERED;
    input.exchanged = 1;
    input.page = core_str_from_cstr(FX_PAGE_ID);
    input.is_moved = is_moved;
    memcpy(input.prefix, "Winter", 6);
    input.prefix_bytes = 6u;
    input.body = core_str_from_cstr(body);
    facebook_parse_answer(&input, &place_work, &place_out);
    return &place_out;
}

static void t_facebook_place_a_send_is_ours_only_on_our_page(ctest_t *test) {
    static const char *const elsewhere[] = {"{\"id\":\"100000000009_1\"}", "{\"id\":\"1000000000012_1\"}", "{\"id\":\"10000000000_1\"}"};
    CHECK_EQ_U64(test, place_answer(CHANNELS_OP_SEND, PLACE_OK, "{\"id\":\"100000000001_1\"}", false)->result.outcome,
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, place_out.done_arg.remote_id_bytes, 14);
    for (size_t index = 0; index < sizeof elsewhere / sizeof elsewhere[0]; index++) {
        const facebook_parse_output *reply = place_answer(CHANNELS_OP_SEND, PLACE_OK, elsewhere[index], false);
        CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, reply->result.exchanged, 1);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    }
}

static void t_facebook_place_a_look_at_another_page_is_unsure(ctest_t *test) {
    static const char ours[] =
        "{\"data\":[{\"id\":\"100000000001_1\",\"message\":\"Winter show\",\"created_time\":\"2026-01-31T20:00:05+0000\"}]}";
    static const char theirs[] =
        "{\"data\":[{\"id\":\"100000000009_1\",\"message\":\"Winter show\",\"created_time\":\"2026-01-31T20:00:05+0000\"}]}";
    static const char nothing[] = "{\"data\":[]}";
    CHECK_EQ_U64(test, place_answer(CHANNELS_OP_CHECK, PLACE_OK, ours, false)->done_arg.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, place_answer(CHANNELS_OP_CHECK, PLACE_OK, theirs, false)->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, place_out.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, place_out.done_arg.remote_id_bytes, 0);
    CHECK_EQ_U64(test, place_answer(CHANNELS_OP_CHECK, PLACE_OK, ours, true)->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, place_out.done_arg.remote_id_bytes, 0);
    CHECK_EQ_U64(test, place_answer(CHANNELS_OP_CHECK, PLACE_OK, nothing, false)->done_arg.check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, place_answer(CHANNELS_OP_CHECK, PLACE_OK, nothing, true)->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void t_facebook_place_a_call_sent_aside_is_unclear(ctest_t *test) {
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE, CHANNELS_OP_CHECK};
    for (size_t index = 0; index < sizeof operations / sizeof operations[0]; index++) {
        const facebook_parse_output *reply = place_answer(operations[index], PLACE_ASIDE, "{\"id\":\"100000000001_1\"}", false);
        CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    }
}

static bool place_builds(uint16_t operation, core_str_t post_id, bool own_page) {
    static facebook_request_work work;
    static facebook_request_result built;
    facebook_request_input input;
    memset(&input, 0, sizeof input);
    input.starts = 1u;
    input.go_seq = 9u;
    input.service = FACEBOOK_SERVICE;
    input.operation = operation;
    input.page_id = core_str_from_cstr(own_page ? FX_PAGE_ID : "");
    input.use_identity_template = !own_page;
    input.post_id = post_id;
    input.message = core_str_from_cstr("Winter show");
    return facebook_request_build(&input, NULL, &work, &built);
}

static void t_facebook_place_a_post_of_another_page_is_not_touched(ctest_t *test) {
    static const char odd[][16] = {"1_2\t", "1_2\n", "1_2%2e", "1_2 ", "../1_2", "1_\0002"};
    static const uint16_t operations[] = {CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    for (size_t index = 0; index < 2u; index++) {
        uint16_t operation = operations[index];
        CHECK(test, place_builds(operation, core_str_from_cstr(FX_POST_ID), true));
        CHECK(test, !place_builds(operation, core_str_from_cstr("100000000009_7"), true));
        CHECK(test, !place_builds(operation, core_str_from_cstr("1000000000011_7"), true));
        CHECK(test, place_builds(operation, core_str_from_cstr("100000000009_7"), false));
        for (size_t row = 0; row < sizeof odd / sizeof odd[0]; row++) {
            size_t length = row + 1u == sizeof odd / sizeof odd[0] ? 4u : strlen(odd[row]);
            CHECK(test, !place_builds(operation, (core_str_t){odd[row], length}, false));
        }
    }
}

static uint8_t error_outcome(ctest_t *test, uint16_t operation, uint16_t status, const error_row *row) {
    char body[PLACE_TEXT_BYTES];
    int written = snprintf(body, sizeof body, "{\"error\":{\"message\":\"No\",\"code\":%u,\"error_subcode\":%u}}", (unsigned)row->code,
                           (unsigned)row->subcode);
    CHECK(test, written > 0 && (size_t)written < sizeof body);
    CHECK_EQ_U64(test, place_answer(operation, status, body, false)->done_arg.error_code, row->code);
    return place_out.result.outcome;
}

static void t_facebook_place_only_a_listed_error_is_a_clear_no(ctest_t *test) {
    static const uint8_t REFUSED = OUTCALL_OUTCOME_REFUSED, KEY = OUTCALL_OUTCOME_UNAUTHORIZED, LIMIT = OUTCALL_OUTCOME_LIMITED,
                         LOST = OUTCALL_OUTCOME_UNKNOWN;
    const error_row rows[] = {
        {3, 0, KEY, REFUSED}, {10, 0, KEY, REFUSED}, {200, 0, KEY, REFUSED}, {299, 0, KEY, REFUSED}, {1, 2853006, KEY, REFUSED},
        {102, 0, KEY, KEY}, {104, 0, KEY, KEY}, {190, 2069032, KEY, KEY}, {100, 0, REFUSED, REFUSED}, {324, 0, REFUSED, REFUSED},
        {368, 0, REFUSED, REFUSED}, {506, 0, REFUSED, REFUSED}, {1609005, 0, REFUSED, REFUSED}, {4, 0, LIMIT, LIMIT},
        {17, 0, LIMIT, LIMIT}, {32, 0, LIMIT, LIMIT}, {613, 0, LIMIT, LIMIT}, {80001, 0, LIMIT, LIMIT},
        {0, 0, LOST, LOST}, {1, 0, LOST, LOST}, {1, 99, LOST, LOST}, {2, 0, LOST, LOST}, {2, 2853006, LOST, LOST}, {5, 0, LOST, LOST},
        {101, 0, LOST, LOST}, {103, 0, LOST, LOST}, {199, 0, LOST, LOST}, {300, 0, LOST, LOST}, {323, 0, LOST, LOST},
        {341, 0, LOST, LOST}, {459, 0, LOST, LOST}, {505, 0, LOST, LOST}, {507, 0, LOST, LOST}, {1609004, 0, LOST, LOST}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_U64(test, error_outcome(test, CHANNELS_OP_SEND, PLACE_BAD, &rows[index]), rows[index].when_sent);
        CHECK_EQ_U64(test, error_outcome(test, CHANNELS_OP_EDIT, PLACE_BAD, &rows[index]), rows[index].when_changed);
        CHECK_EQ_U64(test, error_outcome(test, CHANNELS_OP_DELETE, PLACE_BAD, &rows[index]), rows[index].when_changed);
        CHECK_EQ_U64(test, error_outcome(test, CHANNELS_OP_SEND, PLACE_DOWN, &rows[index]), LOST);
    }
}

static void t_facebook_place_a_subcode_that_cannot_be_read_decides_nothing(ctest_t *test) {
    static const char *const bodies[] = {"{\"error\":{\"code\":100,\"error_subcode\":\"7\"}}",
                                         "{\"error\":{\"code\":100,\"error_subcode\":7,\"error_subcode\":7}}",
                                         "{\"error\":{\"code\":100,\"error_subcode\":-1}}"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK_EQ_U64(test, place_answer(CHANNELS_OP_SEND, PLACE_BAD, bodies[index], false)->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    }
}

CTEST_SUITE("facebook_place",
            {"a_send_is_ours_only_on_our_page", t_facebook_place_a_send_is_ours_only_on_our_page},
            {"a_look_at_another_page_is_unsure", t_facebook_place_a_look_at_another_page_is_unsure},
            {"a_call_sent_aside_is_unclear", t_facebook_place_a_call_sent_aside_is_unclear},
            {"a_post_of_another_page_is_not_touched", t_facebook_place_a_post_of_another_page_is_not_touched},
            {"only_a_listed_error_is_a_clear_no", t_facebook_place_only_a_listed_error_is_a_clear_no},
            {"a_subcode_that_cannot_be_read_decides_nothing", t_facebook_place_a_subcode_that_cannot_be_read_decides_nothing})
