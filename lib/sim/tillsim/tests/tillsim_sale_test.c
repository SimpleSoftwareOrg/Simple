#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/sim/tillsim/tests/tillsim_kit.h"

static void t_a_sale_opens_fills_closes_and_prints_by_itself(ctest_t *test) {
    tillsim_answer seen = {0};
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_open(), 1);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 800, 2, 0).line, 1);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 50, 1, 0).line, 2);
    CHECK_EQ_U64(test, tillsim_kit_look(1).state, TILLSIM_TEMP);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CARD).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_look(1).state, TILLSIM_FOR_DOWNLOAD);
    tillsim_kit_now_ms += 3000;
    seen = tillsim_kit_look(1);
    CHECK_EQ_U64(test, seen.state, TILLSIM_NORMAL);
    CHECK_EQ_I64(test, seen.total_cents, 1650);
    CHECK_EQ_U64(test, seen.receipt, 1);
    CHECK_EQ_U64(test, seen.fiscal_device, 10000001);
    CHECK_EQ_U64(test, seen.seller, 7);
    CHECK(test, seen.printed_ms > 1000000 && seen.printed_ms <= tillsim_kit_now_ms);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.opened, 1);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 1);
    CHECK_EQ_I64(test, tillsim_kit_till.counts.charged_cents, 1650);
}

static void t_cash_is_printed_and_not_charged(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_filled(), 1);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 3000), 0);
    CHECK_EQ_I64(test, tillsim_kit_till.counts.printed_cents, 800);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.charged, 0);
}

static void t_a_second_close_prints_a_second_receipt(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_filled(), 1);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 3000), 0);
    CHECK_EQ_U64(test, tillsim_find(&tillsim_kit_till, 1)->receipts, 2);
    CHECK_EQ_U64(test, tillsim_kit_look(1).receipt, 2);
}

static void t_a_line_taken_away_is_not_paid(ctest_t *test) {
    tillsim_call call = {.act = TILLSIM_REMOVE, .sale = 1, .line = 1};
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_filled(), 1);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 300, 1, 0).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_call(&call).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_call(&call).result, TILLSIM_REFUSED);
    CHECK_EQ_I64(test, tillsim_kit_look(1).total_cents, 300);
}

static void t_a_closed_or_deleted_sale_takes_no_line(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_filled(), 1);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 300, 1, 0).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_filled(), 2);
    CHECK(test, tillsim_set_state(&tillsim_kit_till, 2, TILLSIM_DELETED));
    CHECK_EQ_U64(test, tillsim_kit_add(2, 300, 1, 0).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_close(2, TILLSIM_CASH).result, TILLSIM_REFUSED);
}

static void t_a_price_ends_below_a_million_and_is_never_nothing(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_open(), 1);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 0, 1, 0).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 100000000, 1, 0).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 99999999, 1, 0).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 100, 0, 0).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 100, 1, 100).result, TILLSIM_REFUSED);
}

static void t_an_empty_sale_and_an_unknown_way_are_not_closed(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_open(), 1);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_filled(), 2);
    CHECK_EQ_U64(test, tillsim_kit_close(2, 3).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_close(3, TILLSIM_CASH).result, TILLSIM_REFUSED);
}

static void t_a_search_by_our_number_needs_all_states_to_see_an_open_sale(ctest_t *test) {
    static const uint8_t states[] = {TILLSIM_TEMP,         TILLSIM_NORMAL,     TILLSIM_EDITED,  TILLSIM_DELETED,
                                     TILLSIM_FOR_DOWNLOAD, TILLSIM_DOWNLOADED, TILLSIM_POS_OPEN};
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_open(), 1);
    for (uint32_t index = 0; index < 7; index++) {
        CHECK(test, tillsim_set_state(&tillsim_kit_till, 1, states[index]));
        CHECK_EQ_U64(test, tillsim_kit_search(101, true).state, index + 1);
        CHECK_EQ_U64(test, tillsim_kit_search(101, false).result, index == 1 ? TILLSIM_DONE : TILLSIM_NOT_FOUND);
    }
    CHECK(test, !tillsim_set_state(&tillsim_kit_till, 1, 8));
    CHECK(test, !tillsim_set_state(&tillsim_kit_till, 1, 0));
    CHECK_EQ_U64(test, tillsim_kit_search(102, true).result, TILLSIM_NOT_FOUND);
}

static void t_an_old_sale_and_two_sales_under_one_number_are_told_by_the_hits(ctest_t *test) {
    tillsim_answer seen = {0};
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_old_sale(&tillsim_kit_till, 101, 300, 5000), 1);
    CHECK_EQ_U64(test, tillsim_kit_open(), 2);
    seen = tillsim_kit_search(101, true);
    CHECK_EQ_U64(test, seen.hits, 2);
    CHECK_EQ_U64(test, seen.sale, 1);
    CHECK_EQ_I64(test, seen.printed_ms, 5000);
    CHECK_EQ_I64(test, seen.total_cents, 300);
}

static void t_the_21st_call_in_5_seconds_is_too_many(ctest_t *test) {
    tillsim_call call = {.act = TILLSIM_LOOK, .sale = 1};
    tillsim_answer answer = {0};
    uint32_t too_many = 0;
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_open(), 1);
    tillsim_kit_now_ms += 6000;
    for (uint32_t index = 0; index < 21; index++) {
        CHECK(test, tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, &call) != 0);
        if (index % 10 == 9) tillsim_kit_now_ms += 500;
    }
    while (tillsim_take(&tillsim_kit_till, tillsim_kit_now_ms + 1000, &answer)) too_many += answer.result == TILLSIM_TOO_MANY;
    CHECK_EQ_U64(test, too_many, 1);
    tillsim_kit_now_ms += 6000;
    CHECK_EQ_U64(test, tillsim_kit_look(1).result, TILLSIM_DONE);
}

static void t_the_line_takes_21_calls_at_once_and_refuses_the_22nd(ctest_t *test) {
    tillsim_call call = {.act = TILLSIM_LOOK, .sale = 1};
    tillsim_kit_begin();
    for (uint32_t index = 0; index < 21; index++) CHECK(test, tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, &call) != 0);
    CHECK_EQ_U64(test, tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, &call), 0);
    call.act = 6;
    tillsim_kit_now_ms += 60000;
    CHECK_EQ_U64(test, tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, &call), 0);
}

static void t_answers_nobody_takes_wait_64_at_most_and_none_is_lost(ctest_t *test) {
    tillsim_call call = {.act = TILLSIM_LOOK, .sale = 1};
    uint32_t accepted = 0;
    tillsim_kit_begin();
    for (uint32_t index = 0; index < 200; index++) {
        accepted += tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, &call) != 0;
        tillsim_kit_now_ms += 1000;
    }
    CHECK_EQ_U64(test, tillsim_kit_till.answer_count, 64);
    CHECK(test, accepted < 200);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms), accepted);
}

static void t_the_till_holds_512_sales_and_80_lines(ctest_t *test) {
    tillsim_kit_begin();
    for (uint32_t index = 0; index < 511; index++) CHECK(test, tillsim_old_sale(&tillsim_kit_till, index, 100, 1) != 0);
    CHECK_EQ_U64(test, tillsim_kit_open(), 512);
    for (uint32_t index = 0; index < 80; index++) CHECK_EQ_U64(test, tillsim_kit_add(512, 100, 1, 0).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_add(512, 100, 1, 0).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_open(), 0);
}

static void t_a_till_that_rounds_once_can_differ_by_a_cent(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_open(), 1);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 333, 1, 50).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_add(1, 333, 1, 50).result, TILLSIM_DONE);
    CHECK_EQ_I64(test, tillsim_kit_look(1).total_cents, 334);
    tillsim_kit_till.rounds_once = true;
    CHECK_EQ_I64(test, tillsim_kit_look(1).total_cents, 333);
}

CTEST_SUITE("tillsim_sale", {"a_sale_opens_fills_closes_and_prints_by_itself", t_a_sale_opens_fills_closes_and_prints_by_itself},
            {"cash_is_printed_and_not_charged", t_cash_is_printed_and_not_charged},
            {"a_second_close_prints_a_second_receipt", t_a_second_close_prints_a_second_receipt},
            {"a_line_taken_away_is_not_paid", t_a_line_taken_away_is_not_paid},
            {"a_closed_or_deleted_sale_takes_no_line", t_a_closed_or_deleted_sale_takes_no_line},
            {"a_price_ends_below_a_million_and_is_never_nothing", t_a_price_ends_below_a_million_and_is_never_nothing},
            {"an_empty_sale_and_an_unknown_way_are_not_closed", t_an_empty_sale_and_an_unknown_way_are_not_closed},
            {"a_search_by_our_number_needs_all_states_to_see_an_open_sale",
             t_a_search_by_our_number_needs_all_states_to_see_an_open_sale},
            {"an_old_sale_and_two_sales_under_one_number_are_told_by_the_hits",
             t_an_old_sale_and_two_sales_under_one_number_are_told_by_the_hits},
            {"the_21st_call_in_5_seconds_is_too_many", t_the_21st_call_in_5_seconds_is_too_many},
            {"the_line_takes_21_calls_at_once_and_refuses_the_22nd", t_the_line_takes_21_calls_at_once_and_refuses_the_22nd},
            {"answers_nobody_takes_wait_64_at_most_and_none_is_lost", t_answers_nobody_takes_wait_64_at_most_and_none_is_lost},
            {"the_till_holds_512_sales_and_80_lines", t_the_till_holds_512_sales_and_80_lines},
            {"a_till_that_rounds_once_can_differ_by_a_cent", t_a_till_that_rounds_once_can_differ_by_a_cent})
