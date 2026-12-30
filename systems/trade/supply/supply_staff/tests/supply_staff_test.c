#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_staff/tests/supply_staff_kit.h"

enum { NIGHT = 20820, NEXT = 20821 };

static void t_the_module_is_pinned(ctest_t *test) {
    const ev_selector *selector = &supply_staff_module.selectors[0];
    CHECK_EQ_STR(test, supply_staff_module.name, "supply.staff");
    CHECK_EQ_STR(test, selector->name, "supply.staff");
    CHECK_EQ_U64(test, supply_staff_module.state_bytes, 233960);
    CHECK_EQ_U64(test, selector->fold_count, 5);
    CHECK_EQ_U64(test, selector->folds[0].kind, TRADE_FOREIGN_STAFF_SHIFTS_ROW_SET);
    CHECK_EQ_U64(test, selector->folds[4].kind, TRADE_FOREIGN_CALENDAR_EVENT_REMOVED);
}

static void t_shift_pay_adds_up_per_event_night(ctest_t *test) {
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_event(2, NEXT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 2, .slot = 1, .pay_cents = 6500});
    staff_kit_shift_set(&(staff_kit_shift){.event = 2, .position = 1, .slot = 1, .pay_cents = 7000});
    supply_staff_pay pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 14500);
    CHECK_EQ_U64(test, pay.shifts, 2);
    CHECK_EQ_U64(test, pay.events, 1);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NEXT).cents, 7000);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NEXT + 1).cents, 0);
}

static void t_a_row_set_again_replaces_and_a_drop_pays_nothing(ctest_t *test) {
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 5000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 9000});
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 14000);
    staff_kit_shift_dropped(1, 1, 2);
    staff_kit_shift_dropped(1, 3, 3);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 9000);
    CHECK_EQ_U64(test, staff_kit_book()->row_count, 3);
}

static void t_rows_before_their_event_count_once_it_is_placed(ctest_t *test) {
    staff_kit_reset();
    staff_kit_shift_set(&(staff_kit_shift){.event = 4, .position = 1, .slot = 1, .pay_cents = 4000});
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 0);
    staff_kit_frozen(4, NIGHT);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 4000);
    staff_kit_event(4, NEXT);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 0);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NEXT).cents, 4000);
}

static void t_a_removed_event_pays_nothing_until_set_again(ctest_t *test) {
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_removed(1);
    staff_kit_removed(9);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 0);
    CHECK_EQ_U64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).events, 0);
    staff_kit_event(1, NIGHT);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 8000);
}

static void t_rows_without_a_place_and_rows_past_the_caps_are_counted(ctest_t *test) {
    staff_kit_reset();
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 0, .slot = 1, .pay_cents = 100});
    CHECK_EQ_U64(test, staff_kit_book()->unapplied, 1);
    staff_kit_book()->event_count = SUPPLY_STAFF_EVENTS;
    staff_kit_shift_set(&(staff_kit_shift){.event = 2, .position = 1, .slot = 1, .pay_cents = 100});
    CHECK_EQ_U64(test, staff_kit_book()->unapplied, 3);
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_book()->row_count = SUPPLY_STAFF_ROWS;
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 100});
    CHECK_EQ_U64(test, staff_kit_book()->unapplied, 1);
    CHECK_EQ_U64(test, staff_kit_book()->row_count, SUPPLY_STAFF_ROWS);
}

static void t_an_older_fact_after_a_newer_one_changes_nothing(ctest_t *test) {
    staff_kit_reset();
    staff_kit_time(100);
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_time(50);
    staff_kit_event(1, NEXT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 1000});
    staff_kit_shift_dropped(1, 1, 1);
    staff_kit_removed(1);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 8000);
    CHECK_EQ_U64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).events, 1);
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NEXT).cents, 0);
}

static void t_a_newer_drop_and_removal_beat_older_history(ctest_t *test) {
    staff_kit_reset();
    staff_kit_time(200);
    staff_kit_shift_dropped(1, 1, 2);
    staff_kit_removed(2);
    staff_kit_time(100);
    staff_kit_event(1, NIGHT);
    staff_kit_event(2, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 5000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 3000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 2, .position = 1, .slot = 1, .pay_cents = 700});
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 3000);
    CHECK_EQ_U64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).shifts, 1);
    CHECK_EQ_U64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).events, 1);
}

static void t_a_tie_goes_to_the_later_delivery(ctest_t *test) {
    staff_kit_reset();
    staff_kit_time(0);
    staff_kit_event(1, NIGHT);
    staff_kit_time(0);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 100});
    staff_kit_time(0);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 200});
    CHECK_EQ_I64(test, supply_staff_pay_on(staff_kit_book(), NIGHT).cents, 200);
}

static void t_a_night_without_room_for_its_staff_says_so(ctest_t *test) {
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_book()->row_count = SUPPLY_STAFF_ROWS;
    CHECK(test, !supply_staff_pay_on(staff_kit_book(), NIGHT).missed);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 100});
    CHECK(test, supply_staff_pay_on(staff_kit_book(), NIGHT).missed);
    staff_kit_book()->event_count = SUPPLY_STAFF_EVENTS;
    staff_kit_event(2, NEXT);
    CHECK(test, supply_staff_pay_on(staff_kit_book(), NEXT).missed);
    CHECK(test, !supply_staff_pay_on(staff_kit_book(), NEXT + 1).missed && !supply_staff_pay_on(staff_kit_book(), NIGHT - 1).missed);
    CHECK(test, !supply_staff_pay_on(staff_kit_book(), 0).missed && !supply_staff_pay_on(staff_kit_book(), INT32_MAX).missed);
}

static void t_a_known_event_in_a_full_book_is_not_missed(ctest_t *test) {
    staff_kit_reset();
    staff_kit_time(100);
    staff_kit_event(1, NIGHT);
    staff_kit_book()->event_count = SUPPLY_STAFF_EVENTS;
    staff_kit_time(50);
    staff_kit_event(1, NEXT);
    CHECK(test, !supply_staff_pay_on(staff_kit_book(), NIGHT).missed && !supply_staff_pay_on(staff_kit_book(), NEXT).missed);
}

static void t_zero_pay_counts_as_paid_shift(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 0});
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 8000);
    CHECK_EQ_U64(test, pay.shifts, 2);
    CHECK_EQ_U64(test, pay.no_pay, 0);
}

static void t_shifts_without_pay_add_nothing_and_are_counted(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 2, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 8000);
    CHECK_EQ_U64(test, pay.shifts, 3);
    CHECK_EQ_U64(test, pay.no_pay, 2);
}

static void t_replacing_or_dropping_a_no_pay_shift_updates_count(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 2, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 6500});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    staff_kit_shift_dropped(1, 2, 1);
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 6500);
    CHECK_EQ_U64(test, pay.shifts, 2);
    CHECK_EQ_U64(test, pay.no_pay, 1);
}

static void t_older_no_pay_fact_changes_nothing(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_time(100);
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 5000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE});
    staff_kit_time(50);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 3000});
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK(test, pay.cents == 5000 && pay.shifts == 2 && pay.no_pay == 1);
}

static void t_removed_and_unassigned_shifts_are_not_counted(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_event(1, NIGHT);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE},
                        STAFF_ROW_REMOVED, 0);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 9000}, STAFF_ROW_REMOVED, 3);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 3, .pay_cents = STAFF_PAY_NONE}, 0, 0);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 4, .pay_cents = 7000}, 0, 0);
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 0);
    CHECK_EQ_U64(test, pay.shifts, 0);
    CHECK_EQ_U64(test, pay.no_pay, 0);
}

static void t_unassigning_or_removing_a_shift_clears_it(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_time(100);
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE});
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 8000}, 0, 0);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE},
                        STAFF_ROW_REMOVED, 0);
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 0);
    CHECK_EQ_U64(test, pay.shifts, 0);
    CHECK_EQ_U64(test, pay.no_pay, 0);
}

static void t_an_open_shift_assigned_later_counts_from_then_on(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_time(100);
    staff_kit_event(1, NIGHT);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE}, 0, 0);
    staff_kit_time(50);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 5000});
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_U64(test, pay.shifts, 0);
    staff_kit_time(200);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 6000});
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 6000);
    CHECK_EQ_U64(test, pay.shifts, 1);
    CHECK_EQ_U64(test, pay.no_pay, 0);
}

static void t_an_older_removal_or_open_row_changes_nothing(ctest_t *test) {
    supply_staff_pay pay;
    staff_kit_reset();
    staff_kit_time(200);
    staff_kit_event(1, NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 4000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE});
    staff_kit_time(100);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 4000}, STAFF_ROW_REMOVED, 0);
    staff_kit_shift_put(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE}, 0, 0);
    pay = supply_staff_pay_on(staff_kit_book(), NIGHT);
    CHECK_EQ_I64(test, pay.cents, 4000);
    CHECK_EQ_U64(test, pay.shifts, 2);
    CHECK_EQ_U64(test, pay.no_pay, 1);
}

CTEST_SUITE("supply_staff", {"the_module_is_pinned", t_the_module_is_pinned},
            {"shift_pay_adds_up_per_event_night", t_shift_pay_adds_up_per_event_night},
            {"a_row_set_again_replaces_and_a_drop_pays_nothing", t_a_row_set_again_replaces_and_a_drop_pays_nothing},
            {"an_older_fact_after_a_newer_one_changes_nothing", t_an_older_fact_after_a_newer_one_changes_nothing},
            {"a_newer_drop_and_removal_beat_older_history", t_a_newer_drop_and_removal_beat_older_history},
            {"a_tie_goes_to_the_later_delivery", t_a_tie_goes_to_the_later_delivery},
            {"rows_before_their_event_count_once_it_is_placed", t_rows_before_their_event_count_once_it_is_placed},
            {"a_removed_event_pays_nothing_until_set_again", t_a_removed_event_pays_nothing_until_set_again},
            {"a_night_without_room_for_its_staff_says_so", t_a_night_without_room_for_its_staff_says_so},
            {"a_known_event_in_a_full_book_is_not_missed", t_a_known_event_in_a_full_book_is_not_missed},
            {"rows_without_a_place_and_rows_past_the_caps_are_counted", t_rows_without_a_place_and_rows_past_the_caps_are_counted},
            {"zero_pay_counts_as_paid_shift", t_zero_pay_counts_as_paid_shift},
            {"shifts_without_pay_add_nothing_and_are_counted", t_shifts_without_pay_add_nothing_and_are_counted},
            {"replacing_or_dropping_a_no_pay_shift_updates_count", t_replacing_or_dropping_a_no_pay_shift_updates_count},
            {"older_no_pay_fact_changes_nothing", t_older_no_pay_fact_changes_nothing},
            {"removed_and_unassigned_shifts_are_not_counted", t_removed_and_unassigned_shifts_are_not_counted},
            {"unassigning_or_removing_a_shift_clears_it", t_unassigning_or_removing_a_shift_clears_it},
            {"an_open_shift_assigned_later_counts_from_then_on", t_an_open_shift_assigned_later_counts_from_then_on},
            {"an_older_removal_or_open_row_changes_nothing", t_an_older_removal_or_open_row_changes_nothing})
