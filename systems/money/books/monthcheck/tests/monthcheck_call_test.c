#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static books_answered answered;

static books_monthend_close largest_request(void) {
    books_monthend_close request;
    memset(&request, 0, sizeof request);
    request.call.ticket.conn = 3;
    request.call.ticket.person = WORLD_PERSON;
    request.call.ticket.tool = 159;
    request.call.ticket.caller = 3;
    request.call.address.system = 16;
    request.call.address.slot = 5;
    request.call.args_bytes = 65472;
    request.month_day = world_day("2026-11-01");
    return request;
}

static uint32_t send_at(const books_monthend_close *request, int64_t time_s) {
    world_time(time_s);
    return world_send(BOOKS_MONTHEND_CLOSE, request, sizeof *request);
}

static uint32_t sent(const books_monthend_close *request) {
    return send_at(request, world_utc("2026-12-09", WORLD_NOON));
}

static bool answer_is(uint8_t outcome, uint8_t reason) {
    const world_output *output = world_output_at(1);
    if (output == NULL || output->kind != BOOKS_ANSWERED_STATUS || output->length != sizeof answered) return false;
    memcpy(&answered, output->bytes, sizeof answered);
    return answered.outcome == outcome && answered.reason == reason;
}

static bool refused(const books_monthend_close *request, int64_t time_s, uint8_t reason) {
    return send_at(request, time_s) == 2 && answer_is(BOOKS_OUTCOME_REFUSED, reason);
}

static void t_the_largest_call_is_answered(ctest_t *test) {
    books_monthend_close request = largest_request();
    CHECK(test, world_clean_month());
    CHECK_EQ_U64(test, sent(&request), 2);
    CHECK(test, answer_is(BOOKS_OUTCOME_DONE, 0));
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &request.call, sizeof request.call);
}

static void t_the_smallest_call_is_answered(ctest_t *test) {
    books_monthend_close request = largest_request();
    request.call.ticket.tool = 0;
    request.call.ticket.caller = 1;
    request.call.address.system = 1;
    request.call.address.slot = 1;
    request.call.args_bytes = 0;
    CHECK(test, world_clean_month());
    CHECK_EQ_U64(test, sent(&request), 2);
    CHECK(test, answer_is(BOOKS_OUTCOME_DONE, 0));
}

static void t_a_call_one_beyond_a_limit_gets_no_answer(ctest_t *test) {
    books_monthend_close request = largest_request();
    CHECK(test, world_clean_month());
    request.call.ticket.tool = 160;
    CHECK_EQ_U64(test, sent(&request), 0);
    request = largest_request();
    request.call.ticket.caller = 4;
    CHECK_EQ_U64(test, sent(&request), 0);
    request.call.ticket.caller = 0;
    CHECK_EQ_U64(test, sent(&request), 0);
    request = largest_request();
    request.call.args_bytes = 65473;
    CHECK_EQ_U64(test, sent(&request), 0);
}

static void t_a_call_from_no_address_gets_no_answer(ctest_t *test) {
    books_monthend_close request = largest_request();
    CHECK(test, world_clean_month());
    request.call.address.system = 17;
    CHECK_EQ_U64(test, sent(&request), 0);
    request.call.address.system = 0;
    CHECK_EQ_U64(test, sent(&request), 0);
    request = largest_request();
    request.call.address.slot = 6;
    CHECK_EQ_U64(test, sent(&request), 0);
    request.call.address.slot = 0;
    CHECK_EQ_U64(test, sent(&request), 0);
}

static void t_the_month_can_be_closed_from_midnight_of_the_eighth(ctest_t *test) {
    books_monthend_close request = largest_request();
    int64_t midnight = world_utc("2026-12-08", 0);
    CHECK(test, world_clean_month());
    CHECK(test, refused(&request, midnight - 1, BOOKS_MONTHEND_REJECT_TOO_EARLY));
    CHECK_EQ_U64(test, send_at(&request, midnight), 2);
    CHECK(test, answer_is(BOOKS_OUTCOME_DONE, 0));
}

static void t_the_first_failure_is_the_reason(ctest_t *test) {
    books_monthend_close request = largest_request();
    int64_t early = world_utc("2026-12-04", WORLD_NOON);
    CHECK(test, world_clean_month());
    CHECK(test, monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 300) != 0);
    CHECK(test, refused(&request, early, BOOKS_MONTHEND_REJECT_NOT_MARKED));
    request.month_day = world_day("2026-11-02");
    CHECK(test, refused(&request, early, BOOKS_MONTHEND_REJECT_BAD_MONTH));
    request.month_day = world_day("2026-11-01");
    request.call.ticket.person = 0;
    CHECK(test, refused(&request, early, BOOKS_MONTHEND_REJECT_BAD_FIELD));
    request = largest_request();
    request.month_day = world_day("2026-11-02");
    request.reserved = 1;
    CHECK(test, refused(&request, early, BOOKS_MONTHEND_REJECT_BAD_FIELD));
}

static bool withdraw_review(void) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_UNDOCUMENTED_REVIEWED,
                                         .action = BOOKS_MARK_WITHDRAW,
                                         .decided_s = world_utc("2026-12-05", WORLD_NOON)});
}

static void t_the_missing_review_is_bit_seven(ctest_t *test) {
    books_monthend_close request = largest_request();
    CHECK(test, world_clean_month() && withdraw_review());
    CHECK(test, refused(&request, world_utc("2026-12-09", WORLD_NOON), BOOKS_MONTHEND_REJECT_NOT_MARKED));
    CHECK_EQ_U64(test, answered.not_ready, 128);
}

static void t_a_month_before_the_books_names_no_items(ctest_t *test) {
    books_monthend_close request = largest_request();
    CHECK(test, world_clean_month());
    request.month_day = world_day("2026-09-01");
    CHECK(test, refused(&request, world_utc("2026-12-09", WORLD_NOON), BOOKS_MONTHEND_REJECT_BAD_MONTH));
    CHECK_EQ_U64(test, answered.not_ready, 0);
    CHECK_EQ_I64(test, answered.ready_day, world_day("2026-10-08"));
}

static int32_t answered_month(int32_t month_day) {
    books_monthend_close request = largest_request();
    request.month_day = month_day;
    if (!refused(&request, world_utc("2026-12-09", WORLD_NOON), BOOKS_MONTHEND_REJECT_BAD_MONTH)) return -1;
    return answered.month_day;
}

static void t_an_answer_names_only_a_day_the_catalog_allows(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK_EQ_I64(test, answered_month(47481), 47481);
    CHECK_EQ_I64(test, answered_month(47482), 0);
    CHECK_EQ_I64(test, answered_month(1), 1);
    CHECK_EQ_I64(test, answered_month(-1), 0);
}

CTEST_SUITE("monthcheck_call",
            {"the_largest_call_is_answered", t_the_largest_call_is_answered},
            {"the_smallest_call_is_answered", t_the_smallest_call_is_answered},
            {"a_call_one_beyond_a_limit_gets_no_answer", t_a_call_one_beyond_a_limit_gets_no_answer},
            {"a_call_from_no_address_gets_no_answer", t_a_call_from_no_address_gets_no_answer},
            {"the_month_can_be_closed_from_midnight_of_the_eighth",
             t_the_month_can_be_closed_from_midnight_of_the_eighth},
            {"the_first_failure_is_the_reason", t_the_first_failure_is_the_reason},
            {"the_missing_review_is_bit_seven", t_the_missing_review_is_bit_seven},
            {"a_month_before_the_books_names_no_items", t_a_month_before_the_books_names_no_items},
            {"an_answer_names_only_a_day_the_catalog_allows", t_an_answer_names_only_a_day_the_catalog_allows})
