#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/sim/tillsim/tests/tillsim_kit.h"

enum { SILENCE = 255 };

static void begin_with_fault(ctest_t *test, tillsim_fault fault) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_kit_filled(), 1);
    tillsim_kit_till.next_fault = (uint8_t)fault;
}

static void t_a_slow_answer_comes_after_3_to_10_seconds(ctest_t *test) {
    begin_with_fault(test, TILLSIM_SLOW);
    CHECK_EQ_U64(test, tillsim_kit_look(1).result, SILENCE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 2600), 0);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 7000), 1);
    CHECK_EQ_U64(test, tillsim_kit_look(1).result, TILLSIM_DONE);
}

static void t_a_late_answer_comes_after_20_to_41_seconds(ctest_t *test) {
    begin_with_fault(test, TILLSIM_LATE_ANSWER);
    CHECK_EQ_U64(test, tillsim_kit_look(1).result, SILENCE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 19600), 0);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 21000), 1);
}

static void t_a_lost_call_does_nothing(ctest_t *test) {
    begin_with_fault(test, TILLSIM_LOST_CALL);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CARD).result, SILENCE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 120000), 0);
    CHECK_EQ_U64(test, tillsim_kit_look(1).state, TILLSIM_TEMP);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 0);
}

static void t_a_lost_answer_hides_what_was_done(ctest_t *test) {
    begin_with_fault(test, TILLSIM_LOST_ANSWER);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CARD).result, SILENCE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 120000), 0);
    CHECK_EQ_U64(test, tillsim_kit_look(1).receipt, 1);
}

static void t_a_doubled_answer_comes_twice_and_the_work_is_done_once(ctest_t *test) {
    begin_with_fault(test, TILLSIM_DOUBLED_ANSWER);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 10000), 1);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 1);
}

static void t_a_waiting_job_prints_a_minute_later(ctest_t *test) {
    begin_with_fault(test, TILLSIM_PRINTS_LATE);
    CHECK_EQ_U64(test, tillsim_kit_look(1).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 60000), 0);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 0);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 3000), 0);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 1);
}

static void t_a_print_time_can_come_without_a_receipt_number(ctest_t *test) {
    tillsim_answer seen = {0};
    begin_with_fault(test, TILLSIM_NO_NUMBER);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    tillsim_kit_now_ms += 3000;
    seen = tillsim_kit_look(1);
    CHECK(test, seen.printed_ms > 0);
    CHECK_EQ_U64(test, seen.receipt, 0);
    CHECK_EQ_U64(test, seen.fiscal_device, 0);
    tillsim_kit_till.sales[0].hides_number = false;
    CHECK_EQ_U64(test, tillsim_kit_look(1).receipt, 1);
}

static void t_a_refused_card_leaves_the_sale_open(ctest_t *test) {
    begin_with_fault(test, TILLSIM_CARD_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CARD).result, TILLSIM_REFUSED);
    CHECK_EQ_U64(test, tillsim_kit_look(1).state, TILLSIM_TEMP);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
}

static void t_a_till_that_is_off_prints_when_it_comes_back(ctest_t *test) {
    begin_with_fault(test, TILLSIM_NO_FAULT);
    tillsim_switch(&tillsim_kit_till, tillsim_kit_now_ms, false);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 120000), 0);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 0);
    tillsim_switch(&tillsim_kit_till, tillsim_kit_now_ms, true);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 1);
}

static void t_a_waiting_job_of_a_deleted_sale_never_prints(ctest_t *test) {
    begin_with_fault(test, TILLSIM_PRINTS_LATE);
    CHECK_EQ_U64(test, tillsim_kit_close(1, TILLSIM_CASH).result, TILLSIM_DONE);
    CHECK(test, tillsim_set_state(&tillsim_kit_till, 1, TILLSIM_DELETED));
    CHECK_EQ_U64(test, tillsim_kit_answers_until(tillsim_kit_now_ms + 120000), 0);
    CHECK_EQ_U64(test, tillsim_kit_till.counts.printed, 0);
}

static void t_a_printed_sale_cannot_be_deleted(ctest_t *test) {
    tillsim_kit_begin();
    CHECK_EQ_U64(test, tillsim_old_sale(&tillsim_kit_till, 5, 100, 9), 1);
    CHECK(test, !tillsim_set_state(&tillsim_kit_till, 1, TILLSIM_DELETED));
    CHECK(test, tillsim_set_state(&tillsim_kit_till, 1, TILLSIM_POS_OPEN));
}

static void t_random_faults_come_about_as_often_as_asked(ctest_t *test) {
    tillsim_call call = {.act = TILLSIM_LOOK, .sale = 1};
    tillsim_kit_begin();
    tillsim_kit_till.one_in[TILLSIM_LOST_CALL] = 10;
    for (uint32_t index = 0; index < 1000; index++) {
        tillsim_kit_now_ms += 1000;
        CHECK(test, tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, &call) != 0);
        (void)tillsim_kit_answers_until(tillsim_kit_now_ms + 1000);
    }
    CHECK(test, tillsim_kit_till.counts.faults[TILLSIM_LOST_CALL] > 70);
    CHECK(test, tillsim_kit_till.counts.faults[TILLSIM_LOST_CALL] < 130);
}

CTEST_SUITE("tillsim_fault", {"a_slow_answer_comes_after_3_to_10_seconds", t_a_slow_answer_comes_after_3_to_10_seconds},
            {"a_late_answer_comes_after_20_to_41_seconds", t_a_late_answer_comes_after_20_to_41_seconds},
            {"a_lost_call_does_nothing", t_a_lost_call_does_nothing},
            {"a_lost_answer_hides_what_was_done", t_a_lost_answer_hides_what_was_done},
            {"a_doubled_answer_comes_twice_and_the_work_is_done_once", t_a_doubled_answer_comes_twice_and_the_work_is_done_once},
            {"a_waiting_job_prints_a_minute_later", t_a_waiting_job_prints_a_minute_later},
            {"a_print_time_can_come_without_a_receipt_number", t_a_print_time_can_come_without_a_receipt_number},
            {"a_refused_card_leaves_the_sale_open", t_a_refused_card_leaves_the_sale_open},
            {"a_till_that_is_off_prints_when_it_comes_back", t_a_till_that_is_off_prints_when_it_comes_back},
            {"a_waiting_job_of_a_deleted_sale_never_prints", t_a_waiting_job_of_a_deleted_sale_never_prints},
            {"a_printed_sale_cannot_be_deleted", t_a_printed_sale_cannot_be_deleted},
            {"random_faults_come_about_as_often_as_asked", t_random_faults_come_about_as_often_as_asked})
