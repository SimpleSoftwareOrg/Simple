#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

static const char answer_expired[] = "{\"error\":{\"code\":401,\"message\":\"expired\"}}";
static const char answer_taken[] = "{\"comment\":\"thanks\",\"updateTime\":\"2026-02-01T08:00:00Z\"}";
static sources_send_wanted asked_reply;
static outcall_result last_result;

typedef struct token_failure {
    uint16_t status;
    uint8_t outcome;
    uint8_t reason;
} token_failure;

static const reviews_send_item *asked(void) {
    return reviews_send_find_reply(reviews_send_bench_book(), asked_reply.reply_id);
}

static uint16_t wanted_operation(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_want want;
    if (reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT) != 1U) return 0U;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_WANT, 0U, &head, &payload)) return 0U;
    memcpy(&want, payload, sizeof want);
    return want.operation;
}

static bool keep_result(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    memcpy(&last_result, payload, sizeof last_result);
    return true;
}

static bool done_of(uint32_t call) {
    reviews_send_done_arg done_arg;
    reviews_send_done_spec spec = {.call = call, .status = last_result.http_status, .outcome = last_result.outcome,
                                   .retry_s = last_result.retry_after_s, .done_arg = &done_arg};
    memcpy(&done_arg, last_result.done_arg, sizeof done_arg);
    return reviews_send_bench_done(&spec);
}

static uint8_t ended_reason(uint8_t outcome) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_send_ended ended;
    if (!reviews_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return UINT8_MAX;
    memcpy(&ended, payload, sizeof ended);
    return ended.outcome == outcome ? ended.reason : UINT8_MAX;
}

static bool token_answered(uint16_t status, uint8_t outcome, uint32_t captured) {
    outcall_answered event = {.go_seq = asked()->go_seq, .captured = captured, .status = status,
                              .outcome = outcome, .exchanged = status != 0U ? 1U : 0U};
    return reviews_send_bench_answer_token(&event);
}

static void start(ctest_t *test) {
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0x21U, 9U, 42U, &asked_reply);
    CHECK(test, reviews_send_bench_send_wanted(&asked_reply));
    CHECK_EQ_U64(test, wanted_operation(), SOURCES_OP_REPLY_REVIEW);
    CHECK(test, reviews_send_bench_go_for(asked()));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 1U);
}

static void refuse_and_ask(ctest_t *test, bool without_key) {
    reviews_send_answer_spec none = {.driver_outcome = REVIEWS_SEND_DRIVER_NO_SECRET};
    uint32_t call = asked()->call;
    if (without_key) CHECK(test, reviews_send_bench_answer(&none, asked()->go_seq));
    else CHECK(test, reviews_send_bench_answer_inline(401U, answer_expired, 0U, asked()->go_seq));
    CHECK_EQ_U64(test, wanted_operation(), SOURCES_OP_REFRESH_TOKEN);
    CHECK(test, keep_result());
    CHECK(test, asked()->call != call);
    CHECK(test, done_of(call));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0U);
    CHECK(test, reviews_send_bench_go_for(asked()));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST), 1U);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0U);
}

static void take_key_and_go(ctest_t *test) {
    uint32_t call = asked()->call;
    CHECK(test, token_answered(200U, REVIEWS_SEND_DRIVER_ANSWERED, 1U));
    CHECK_EQ_U64(test, wanted_operation(), SOURCES_OP_REPLY_REVIEW);
    CHECK(test, keep_result() && done_of(call));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0U);
    CHECK(test, reviews_send_bench_go_for(asked()));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 1U);
}

static void reply_after_a_key(ctest_t *test, bool without_key) {
    start(test);
    refuse_and_ask(test, without_key);
    take_key_and_go(test);
    CHECK(test, reviews_send_bench_answer_inline(200U, answer_taken, 0U, asked()->go_seq));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
    CHECK(test, keep_result() && done_of(asked()->call));
    CHECK_EQ_U64(test, ended_reason(SOURCES_SEND_OUTCOME_SENT), 0U);
}

static void t_a_reply_without_a_key_fetches_one_and_is_sent(ctest_t *test) { reply_after_a_key(test, true); }

static void t_a_reply_with_an_old_key_fetches_one_and_is_sent(ctest_t *test) { reply_after_a_key(test, false); }

static void second_refusal_ends(ctest_t *test, bool without_key) {
    reviews_send_answer_spec none = {.driver_outcome = REVIEWS_SEND_DRIVER_NO_SECRET};
    start(test);
    refuse_and_ask(test, without_key);
    take_key_and_go(test);
    if (without_key) CHECK(test, reviews_send_bench_answer(&none, asked()->go_seq));
    else CHECK(test, reviews_send_bench_answer_inline(401U, answer_expired, 0U, asked()->go_seq));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
    CHECK(test, keep_result() && done_of(asked()->call));
    CHECK_EQ_U64(test, ended_reason(SOURCES_SEND_OUTCOME_FAILED), SOURCES_SEND_FAIL_BAD_CONFIG);
}

static void t_one_reply_asks_for_one_key_only(ctest_t *test) {
    second_refusal_ends(test, true);
    second_refusal_ends(test, false);
}

static void t_a_key_that_is_not_given_ends_the_reply_as_failed(ctest_t *test) {
    static const token_failure rows[] = {
        {400U, REVIEWS_SEND_DRIVER_ANSWERED, SOURCES_SEND_FAIL_BAD_CONFIG},
        {401U, REVIEWS_SEND_DRIVER_ANSWERED, SOURCES_SEND_FAIL_BAD_CONFIG},
        {403U, REVIEWS_SEND_DRIVER_ANSWERED, SOURCES_SEND_FAIL_BAD_CONFIG},
        {200U, REVIEWS_SEND_DRIVER_ANSWERED, SOURCES_SEND_FAIL_BAD_CONFIG},
        {0U, REVIEWS_SEND_DRIVER_NO_SECRET, SOURCES_SEND_FAIL_BAD_CONFIG},
        {429U, REVIEWS_SEND_DRIVER_ANSWERED, SOURCES_SEND_FAIL_NOT_SENT},
        {503U, REVIEWS_SEND_DRIVER_ANSWERED, SOURCES_SEND_FAIL_NOT_SENT},
        {0U, REVIEWS_SEND_DRIVER_TIMEOUT, SOURCES_SEND_FAIL_NOT_SENT},
        {0U, REVIEWS_SEND_DRIVER_UNREACHABLE, SOURCES_SEND_FAIL_UNREACHABLE},
        {0U, REVIEWS_SEND_DRIVER_TLS, SOURCES_SEND_FAIL_UNREACHABLE}};
    for (size_t index = 0U; index < sizeof rows / sizeof rows[0]; index++) {
        start(test);
        refuse_and_ask(test, true);
        CHECK(test, token_answered(rows[index].status, rows[index].outcome, 0U));
        CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
        CHECK(test, keep_result() && done_of(asked()->call));
        CHECK_EQ_U64(test, ended_reason(SOURCES_SEND_OUTCOME_FAILED), rows[index].reason);
    }
}

static void t_a_lost_call_for_a_key_is_no_unknown_reply(ctest_t *test) {
    static const uint8_t outcomes[] = {OUTCALL_OUTCOME_LOST, OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LIMITED};
    for (size_t index = 0U; index < sizeof outcomes; index++) {
        start(test);
        refuse_and_ask(test, true);
        last_result = (outcall_result){.outcome = outcomes[index], .retry_after_s = 5U};
        CHECK(test, done_of(asked()->call));
        CHECK_EQ_U64(test, ended_reason(SOURCES_SEND_OUTCOME_FAILED), SOURCES_SEND_FAIL_NOT_SENT);
    }
}

static void t_a_reply_taken_back_while_the_key_is_fetched_is_not_sent(ctest_t *test) {
    start(test);
    refuse_and_ask(test, true);
    CHECK(test, reviews_send_bench_send_cancel(asked_reply.reply_id, 1U));
    CHECK(test, token_answered(200U, REVIEWS_SEND_DRIVER_ANSWERED, 1U));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
    CHECK(test, keep_result() && done_of(asked()->call));
    CHECK_EQ_U64(test, ended_reason(SOURCES_SEND_OUTCOME_FAILED), SOURCES_SEND_FAIL_NOT_SENT);
}

static void t_without_the_two_numbers_nothing_is_called(ctest_t *test) {
    CHECK(test, reviews_send_bench_open_bare());
    reviews_send_bench_make_wanted(0x22U, 9U, 42U, &asked_reply);
    CHECK(test, reviews_send_bench_send_wanted(&asked_reply));
    CHECK(test, reviews_send_bench_go_for(asked()));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0U);
    CHECK(test, keep_result());
    CHECK_EQ_U64(test, last_result.exchanged, 0U);
    CHECK(test, done_of(asked()->call));
    CHECK_EQ_U64(test, ended_reason(SOURCES_SEND_OUTCOME_FAILED), SOURCES_SEND_FAIL_BAD_CONFIG);
}

static void t_a_go_for_the_other_kind_of_call_is_refused(ctest_t *test) {
    outcall_go event = {.starts = 1U, .service = SOURCES_SERVICE_REVIEWS_SEND, .operation = SOURCES_OP_REFRESH_TOKEN,
                        .budget_ms = REVIEWS_SEND_BUDGET_MS, .attempt = 1U};
    reviews_send_arg arg = {.send_seq = 9U};
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0x23U, 9U, 42U, &asked_reply);
    CHECK(test, reviews_send_bench_send_wanted(&asked_reply));
    event.call = asked()->call;
    memcpy(arg.reply_id, asked_reply.reply_id, sizeof arg.reply_id);
    memcpy(event.arg, &arg, sizeof arg);
    CHECK(test, reviews_send_bench_go_raw(&event));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0U);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0U);
}

static void t_the_same_steps_come_out_of_the_log(ctest_t *test) {
    reviews_send_item before;
    start(test);
    refuse_and_ask(test, false);
    before = *asked();
    CHECK_EQ_U64(test, before.token_step, REVIEWS_SEND_TOKEN_ASKED);
    CHECK_EQ_U64(test, before.attempts, 1U);
    CHECK(test, reviews_send_bench_refold());
    CHECK_EQ_MEM(test, asked(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("reviews_send_token",
            {"a_reply_without_a_key_fetches_one_and_is_sent", t_a_reply_without_a_key_fetches_one_and_is_sent},
            {"a_reply_with_an_old_key_fetches_one_and_is_sent", t_a_reply_with_an_old_key_fetches_one_and_is_sent},
            {"one_reply_asks_for_one_key_only", t_one_reply_asks_for_one_key_only},
            {"a_key_that_is_not_given_ends_the_reply_as_failed", t_a_key_that_is_not_given_ends_the_reply_as_failed},
            {"a_lost_call_for_a_key_is_no_unknown_reply", t_a_lost_call_for_a_key_is_no_unknown_reply},
            {"a_reply_taken_back_while_the_key_is_fetched_is_not_sent",
             t_a_reply_taken_back_while_the_key_is_fetched_is_not_sent},
            {"without_the_two_numbers_nothing_is_called", t_without_the_two_numbers_nothing_is_called},
            {"a_go_for_the_other_kind_of_call_is_refused", t_a_go_for_the_other_kind_of_call_is_refused},
            {"the_same_steps_come_out_of_the_log", t_the_same_steps_come_out_of_the_log})
