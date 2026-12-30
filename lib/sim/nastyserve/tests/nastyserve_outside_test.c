#include "ctest/ctest.h"
#include "lib/sim/nastyserve/tests/nastyserve_toy.h"

enum { SECOND_US = 1000000, LATE_MS = 8000, HOUR_MS = 3600000 };

static bool run_with(const nastytoy_plan *plan, const nastyserve_order *orders, uint32_t count) {
    nastyserve_config config = nastykit_config(orders, count);
    return nastytoy_open(plan, &config) && nastytoy_run();
}

static int64_t good_time_us(void) {
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 1};
    nastytoy_answer answer;
    if (!run_with(&plan, NULL, 0) || !nastytoy_told(1, &answer)) return 0;
    return answer.time_us;
}

static void t_without_an_order_the_good_answer_passes(ctest_t *test) {
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 3};
    nastytoy_answer answer;
    CHECK(test, run_with(&plan, NULL, 0));
    CHECK_EQ_U64(test, nastytoy_book_of()->paid, 3);
    CHECK(test, nastytoy_told(3, &answer));
    CHECK_EQ_U64(test, answer.fixed.status, 200);
    CHECK(test, core_str_eq(answer.body, nastykit_shop.answer));
    CHECK_EQ_U64(test, nastykit_nasty.counts.exchanges, 3);
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, 0);
    CHECK_EQ_U64(test, hostsim_exchanges(&nastytoy_sim), 3);
    CHECK(test, nastytoy_replays_same());
}

static void t_a_late_answer_comes_after_its_time(ctest_t *test) {
    const int64_t good_us = good_time_us();
    nastytoy_answer answer;
    CHECK(test, good_us > 0);
    CHECK(test, nastytoy_one(NASTYSERVE_LATE, LATE_MS, &answer));
    CHECK_EQ_I64(test, answer.time_us - good_us, LATE_MS / 1000 * SECOND_US);
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_ANSWERED);
    CHECK(test, core_str_eq(answer.body, nastykit_shop.answer));
}

static void t_an_answer_later_than_the_app_waits_is_a_time_out(ctest_t *test) {
    const int64_t good_us = good_time_us();
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_LATE, NASTYTOY_BUDGET_MS + 1, &answer));
    CHECK_EQ_I64(test, answer.time_us - good_us, NASTYTOY_BUDGET_MS / 1000 * SECOND_US);
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_TIMEOUT);
    CHECK_EQ_U64(test, answer.fixed.exchanged, 1);
    CHECK_EQ_U64(test, nastykit_shop.done, 1);
}

static void t_the_work_was_done_and_the_answer_was_lost(ctest_t *test) {
    const int64_t good_us = good_time_us();
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_LOST, 0, &answer));
    CHECK_EQ_U64(test, nastykit_shop.done, 1);
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_TIMEOUT);
    CHECK_EQ_U64(test, answer.fixed.exchanged, 1);
    CHECK_EQ_U64(test, answer.fixed.status, 0);
    CHECK_EQ_U64(test, answer.body.len, 0);
    CHECK_EQ_I64(test, answer.time_us - good_us, NASTYTOY_BUDGET_MS / 1000 * SECOND_US);
}

static void t_a_request_that_never_reaches_the_service(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_NOT_REACHED, 0, &answer));
    CHECK_EQ_U64(test, nastykit_shop.done, 0);
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, answer.fixed.exchanged, 0);
    CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 0);
}

static void t_a_busy_service_with_and_without_a_time(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_BUSY, 0, &answer));
    CHECK_EQ_U64(test, answer.fixed.status, 429);
    CHECK_EQ_U64(test, answer.fixed.retry_after_s, 0);
    CHECK_EQ_U64(test, nastykit_shop.done, 0);
    CHECK(test, nastytoy_one(NASTYSERVE_BUSY_WAIT, 30, &answer));
    CHECK_EQ_U64(test, answer.fixed.status, 429);
    CHECK_EQ_U64(test, answer.fixed.retry_after_s, 30);
    CHECK_EQ_U64(test, nastykit_shop.done, 0);
}

static void t_a_server_error(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_SERVER_ERROR, 503, &answer));
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_ANSWERED);
    CHECK_EQ_U64(test, answer.fixed.status, 503);
    CHECK_EQ_U64(test, answer.fixed.exchanged, 1);
    CHECK_EQ_U64(test, nastykit_shop.done, 0);
}

static void t_an_answer_that_is_too_large(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_TOO_LARGE, 0, &answer));
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_TOO_LARGE);
    CHECK_EQ_U64(test, answer.fixed.exchanged, 1);
    CHECK_EQ_U64(test, nastykit_shop.done, 1);
}

static void t_an_app_that_repeats_blindly_is_named(ctest_t *test) {
    const nastyserve_order lost = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = 2};
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 3, .repeats = true};
    const nastyserve_work *work;
    CHECK(test, run_with(&plan, &lost, 1));
    CHECK_EQ_U64(test, nastytoy_book_of()->placed, 3);
    CHECK_EQ_U64(test, nastytoy_book_of()->timed_out, 1);
    CHECK_EQ_U64(test, nastykit_shop.done, 4);
    work = nastyserve_done_twice(&nastykit_nasty, 0);
    CHECK(test, work != NULL);
    if (work == NULL) return;
    CHECK_EQ_STR(test, work->name, "POST " NASTYKIT_SHOP "/orders");
    CHECK_EQ_U64(test, work->times, 2);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 1) == NULL);
}

static void t_an_app_that_does_not_repeat_is_not_named(ctest_t *test) {
    const nastyserve_order lost = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = 2};
    const nastyserve_order missed = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_NOT_REACHED, .number = 2};
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 3};
    const nastytoy_plan again = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 3, .repeats = true};
    CHECK(test, run_with(&plan, &lost, 1));
    CHECK_EQ_U64(test, nastykit_shop.done, 3);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
    CHECK(test, run_with(&again, &missed, 1));
    CHECK_EQ_U64(test, nastytoy_book_of()->asked, 4);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
}

static void t_a_service_that_allows_repeats_names_nobody(ctest_t *test) {
    const nastyserve_order lost = {.host = NASTYKIT_BANK, .kind = NASTYSERVE_LOST, .number = 1};
    const nastytoy_plan plan = {.host = NASTYKIT_BANK, .path = "/orders", .orders = 1, .repeats = true};
    CHECK(test, run_with(&plan, &lost, 1));
    CHECK_EQ_U64(test, nastykit_bank.done, 2);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
}

static void t_r12_a_request_without_a_fake_is_told_and_never_answered(ctest_t *test) {
    const nastyserve_order busy = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_BUSY, .number = 1};
    const nastytoy_plan strange_path = {.host = NASTYKIT_SHOP, .path = "/refunds", .orders = 1};
    const nastytoy_plan strange_host = {.host = "else.example", .path = "/orders", .orders = 2};
    nastytoy_answer answer;
    CHECK(test, run_with(&strange_path, &busy, 1));
    CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 1);
    CHECK_EQ_STR(test, nastyserve_unknown(&nastykit_nasty), "POST " NASTYKIT_SHOP "/refunds");
    CHECK_EQ_U64(test, nastykit_shop.done, 0);
    CHECK(test, nastytoy_told(1, &answer));
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, answer.fixed.status, 0);
    CHECK(test, run_with(&strange_host, NULL, 0));
    CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 2);
    CHECK_EQ_STR(test, nastyserve_unknown(&nastykit_nasty), "POST else.example/orders");
    CHECK(test, nastytoy_told(2, &answer));
    CHECK_EQ_U64(test, answer.fixed.outcome, HTTPS_UNREACHABLE);
}

static bool hand_over(core_str_t host) {
    nastyserve_delivery delivery;
    if (!nastyserve_message(&nastykit_nasty, host, &delivery)) return false;
    for (uint32_t index = 0; index < delivery.times; index++) {
        if (hostsim_post(&nastytoy_sim, delivery.at_ms[index], &(hostsim_request){.body = host}) == 0) return false;
    }
    return hostsim_run_for(&nastytoy_sim, HOUR_MS) == HOSTSIM_RUNNING;
}

static void t_a_message_comes_twice(ctest_t *test) {
    const nastyserve_order twice = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_MESSAGE_TWICE, .number = 2, .value = 60000};
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders"};
    int64_t before_us;
    CHECK(test, run_with(&plan, &twice, 1));
    CHECK(test, hand_over(core_str_from_cstr(NASTYKIT_SHOP)));
    CHECK_EQ_U64(test, nastytoy_book_of()->messages, 1);
    before_us = hostsim_wall_ms(&nastytoy_sim) * 1000;
    CHECK(test, hand_over(core_str_from_cstr(NASTYKIT_SHOP)));
    CHECK_EQ_U64(test, nastytoy_book_of()->messages, 3);
    CHECK_EQ_I64(test, nastytoy_book_of()->message_us - before_us, 60 * SECOND_US);
}

static void t_a_message_comes_late(ctest_t *test) {
    const nastyserve_order late = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_MESSAGE_LATE, .number = 1, .value = 90000};
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders"};
    int64_t before_us;
    CHECK(test, run_with(&plan, &late, 1));
    before_us = hostsim_wall_ms(&nastytoy_sim) * 1000;
    CHECK(test, hand_over(core_str_from_cstr(NASTYKIT_SHOP)));
    CHECK_EQ_U64(test, nastytoy_book_of()->messages, 1);
    CHECK_EQ_I64(test, nastytoy_book_of()->message_us - before_us, 90 * SECOND_US);
}

CTEST_SUITE("nastyserve_outside",
            {"without_an_order_the_good_answer_passes", t_without_an_order_the_good_answer_passes},
            {"a_late_answer_comes_after_its_time", t_a_late_answer_comes_after_its_time},
            {"an_answer_later_than_the_app_waits_is_a_time_out", t_an_answer_later_than_the_app_waits_is_a_time_out},
            {"the_work_was_done_and_the_answer_was_lost", t_the_work_was_done_and_the_answer_was_lost},
            {"a_request_that_never_reaches_the_service", t_a_request_that_never_reaches_the_service},
            {"a_busy_service_with_and_without_a_time", t_a_busy_service_with_and_without_a_time},
            {"a_server_error", t_a_server_error}, {"an_answer_that_is_too_large", t_an_answer_that_is_too_large},
            {"an_app_that_repeats_blindly_is_named", t_an_app_that_repeats_blindly_is_named},
            {"an_app_that_does_not_repeat_is_not_named", t_an_app_that_does_not_repeat_is_not_named},
            {"a_service_that_allows_repeats_names_nobody", t_a_service_that_allows_repeats_names_nobody},
            {"r12_a_request_without_a_fake_is_told_and_never_answered",
             t_r12_a_request_without_a_fake_is_told_and_never_answered},
            {"a_message_comes_twice", t_a_message_comes_twice}, {"a_message_comes_late", t_a_message_comes_late})
