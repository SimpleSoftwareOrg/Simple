#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/billbook/tests/billbook_kit.h"

static billbook g_before;

static billbook_step line_of(uint32_t device, uint32_t press) {
    billbook_step step = billbook_kit_step(BILLBOOK_LINE, 1);
    step.device = device;
    step.press = press;
    step.product = 11;
    step.line = (billsum_line){.price_cents = 100, .pieces = 1};
    return step;
}

static void check_counts_once(ctest_t *test, const billbook_step *step) {
    CHECK_EQ_I64(test, billbook_kit_apply(step), BILLBOOK_DONE);
    g_before = billbook_kit_book;
    CHECK_EQ_I64(test, billbook_kit_apply(step), BILLBOOK_REPEATED);
    CHECK(test, memcmp(&g_before, &billbook_kit_book, sizeof g_before) == 0);
}

static void t_every_press_that_comes_twice_counts_once(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    step = billbook_kit_step(BILLBOOK_OPEN, 0);
    check_counts_once(test, &step);
    step = line_of(1, 40);
    step.line.pieces = 3;
    check_counts_once(test, &step);
    step = billbook_kit_step(BILLBOOK_TAKE_BACK, 1);
    step.pieces = 1;
    check_counts_once(test, &step);
    step = billbook_kit_step(BILLBOOK_TIP, 1);
    step.cents = 50;
    check_counts_once(test, &step);
    step = billbook_kit_payment(1, BILLBOOK_CASH);
    check_counts_once(test, &step);
    CHECK_EQ_I64(test, billbook_find(&billbook_kit_book, 1)->due_cents, 250);
}

static void t_a_refused_press_is_not_carried_out_later(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 100, 1), BILLBOOK_DONE);
    step = billbook_kit_payment(1, BILLBOOK_CARD);
    billbook_kit_book.moment = BILLBOOK_UNSET;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_MOMENT_UNSET);
    billbook_kit_book.moment = BILLBOOK_AT_PAYMENT;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_REPEATED);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_FILLING);
}

static void t_two_devices_on_one_bill_both_count(ctest_t *test) {
    billbook_step first = {0};
    billbook_step second = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    first = line_of(2, 9);
    second = line_of(3, 9);
    CHECK_EQ_I64(test, billbook_kit_apply(&first), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_apply(&second), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_total(billbook_find(&billbook_kit_book, 1)).turnover_cents, 200);
}

static void t_a_press_that_was_overtaken_by_63_still_counts_and_by_64_not(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    step = line_of(2, 100);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
    step = line_of(2, 37);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_REPEATED);
    step = line_of(2, 36);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_PRESS_OLD);
}

static void t_a_leap_of_63_remembers_the_press_before_and_one_of_64_calls_it_old(ctest_t *test) {
    billbook_step before = {0};
    billbook_step after = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    before = line_of(2, 1);
    CHECK_EQ_I64(test, billbook_kit_apply(&before), BILLBOOK_DONE);
    after = line_of(2, 64);
    CHECK_EQ_I64(test, billbook_kit_apply(&after), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_apply(&before), BILLBOOK_REPEATED);
    after = line_of(2, 65);
    CHECK_EQ_I64(test, billbook_kit_apply(&after), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_apply(&before), BILLBOOK_PRESS_OLD);
    after = line_of(2, UINT32_MAX);
    CHECK_EQ_I64(test, billbook_kit_apply(&after), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_apply(&after), BILLBOOK_REPEATED);
}

static void t_the_33rd_device_waits_until_one_was_quiet_for_12_hours(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    billbook_kit_now_s += 10;
    for (uint32_t device = 2; device <= 32; device++) {
        step = line_of(device, 1);
        CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
    }
    billbook_kit_now_s = 1000000 + 43200;
    step = line_of(33, 1);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DEVICES_FULL);
    billbook_kit_now_s++;
    step = line_of(33, 1);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
    step = line_of(1, 1);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DEVICES_FULL);
}

static void t_a_press_names_its_device_its_number_and_its_person(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    g_before = billbook_kit_book;
    step = line_of(0, 5);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_PRESS);
    step = line_of(1, 0);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_PRESS);
    step = line_of(1, 5);
    step.person = 0;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_PRESS);
    CHECK(test, memcmp(&g_before, &billbook_kit_book, sizeof g_before) == 0);
}

static void t_a_kind_outside_the_list_changes_nothing(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    g_before = billbook_kit_book;
    step = billbook_kit_step(BILLBOOK_OPEN, 0);
    step.kind = 0;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_KIND);
    step.kind = 9;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_KIND);
    CHECK(test, memcmp(&g_before, &billbook_kit_book, sizeof g_before) == 0);
}

static void t_a_time_before_1970_or_after_the_year_9999_changes_nothing(ctest_t *test) {
    static const int64_t beyond[] = {-1, 253402300800, INT64_MIN, INT64_MAX};
    billbook_step step = {0};
    billbook_kit_begin();
    step = billbook_kit_step(BILLBOOK_OPEN, 0);
    for (uint32_t index = 0; index < 4; index++) {
        step.time_s = beyond[index];
        CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_TIME);
        step.time_s = 1;
        step.printed_s = beyond[index];
        CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_TIME);
        step.printed_s = 0;
    }
    step.time_s = 253402300799;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
}

CTEST_SUITE("billbook_press", {"every_press_that_comes_twice_counts_once", t_every_press_that_comes_twice_counts_once},
            {"a_refused_press_is_not_carried_out_later", t_a_refused_press_is_not_carried_out_later},
            {"two_devices_on_one_bill_both_count", t_two_devices_on_one_bill_both_count},
            {"a_press_that_was_overtaken_by_63_still_counts_and_by_64_not",
             t_a_press_that_was_overtaken_by_63_still_counts_and_by_64_not},
            {"a_leap_of_63_remembers_the_press_before_and_one_of_64_calls_it_old",
             t_a_leap_of_63_remembers_the_press_before_and_one_of_64_calls_it_old},
            {"the_33rd_device_waits_until_one_was_quiet_for_12_hours", t_the_33rd_device_waits_until_one_was_quiet_for_12_hours},
            {"a_press_names_its_device_its_number_and_its_person", t_a_press_names_its_device_its_number_and_its_person},
            {"a_time_before_1970_or_after_the_year_9999_changes_nothing", t_a_time_before_1970_or_after_the_year_9999_changes_nothing},
            {"a_kind_outside_the_list_changes_nothing", t_a_kind_outside_the_list_changes_nothing})
