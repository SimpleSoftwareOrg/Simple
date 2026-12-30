#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { CROWDED_FIXED = STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, CROWDED_PAY = 1000, CROWDED_CLEAN_PAY = 8000, CROWDED_OLD_SHIFTS = 12 };

static const char night[] = "2026-11-21";
static monthcheck_list list;

static bool works_on(const char *on_night, uint8_t event, uint8_t slot, uint8_t flags) {
    return world_shift(&(world_shift_spec){.night = on_night, .event = event, .slot = slot, .person = WORLD_PERSON + slot,
                                           .flags = flags, .pay = CROWDED_PAY});
}

static bool works(uint8_t event, uint8_t slot, uint8_t flags) {
    return works_on(night, event, slot, flags);
}

static bool nobody(uint8_t event) {
    return world_shift(&(world_shift_spec){.night = night, .event = event, .slot = 1, .flags = STAFF_ROW_TIMES_FIXED});
}

static int64_t pay_of(const char *month) {
    books_month_figures figures;
    return world_figures(month, &figures) ? figures.shift_pay_cents : -1;
}

static int64_t pay_of_the_month(void) {
    return pay_of("2026-11-01");
}

static const monthcheck_item *shifts_item(void) {
    if (!world_check("2026-11-01", "2026-12-05", &list)) return &list.items[0];
    return &list.items[BOOKS_ITEM_SHIFTS - 1u];
}

static bool november_changed(void) {
    return world_check("2026-11-01", "2026-12-10", &list) && list.closed != 0 && list.changed != 0;
}

static bool events_work(uint8_t events) {
    for (uint8_t event = 0; event < events; event++) {
        if (!works(event, 1, CROWDED_FIXED)) return false;
    }
    return true;
}

static bool full_event(uint8_t fixed_shifts) {
    for (uint8_t slot = 1; slot <= MONEY_VENUE_PER_EVENT; slot++) {
        uint8_t flags = slot <= fixed_shifts ? CROWDED_FIXED : STAFF_ROW_PAY_FIXED;
        if (!works(0, slot, flags)) return false;
    }
    return true;
}

static void t_a_night_of_one_event_pays_what_it_paid(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY);
    CHECK(test, events_work(1));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + CROWDED_PAY);
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
}

static void t_the_fifth_event_of_a_night_is_paid(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(5));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + 5 * CROWDED_PAY);
}

static void t_every_event_of_a_crowded_night_is_paid(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(100));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + 100 * CROWDED_PAY);
}

static void t_the_thirteenth_shift_of_an_event_is_paid(ctest_t *test) {
    CHECK(test, world_clean_month());
    for (uint8_t slot = 1; slot <= 13; slot++) CHECK(test, works(0, slot, CROWDED_FIXED));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + 13 * CROWDED_PAY);
    for (uint8_t slot = 14; slot <= MONEY_VENUE_PER_EVENT; slot++) CHECK(test, works(0, slot, CROWDED_FIXED));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + MONEY_VENUE_PER_EVENT * CROWDED_PAY);
}

static void t_the_fifth_event_staffs_the_night(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_receipt(night, BOOKS_REGISTER_DOOR, 1500, 0));
    for (uint8_t event = 0; event < 5; event++) CHECK(test, nobody(event));
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK(test, works(4, 2, CROWDED_FIXED));
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
}

static void t_the_fifth_event_and_the_thirteenth_shift_tell_times_not_fixed(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(4));
    CHECK(test, works(4, 1, STAFF_ROW_PAY_FIXED));
    for (uint8_t slot = 2; slot <= CROWDED_OLD_SHIFTS; slot++) CHECK(test, works(0, slot, CROWDED_FIXED));
    CHECK(test, works(0, CROWDED_OLD_SHIFTS + 1, STAFF_ROW_PAY_FIXED));
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, shifts_item()->count, 2);
    CHECK_EQ_I64(test, shifts_item()->day, world_day(night));
}

static void t_a_fifth_event_with_a_missing_time_keeps_the_month_open(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(4));
    CHECK(test, works(4, 1, STAFF_ROW_PAY_FIXED));
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, shifts_item()->count, 1);
    CHECK_EQ_U64(test, list.ready, 0);
}

static void t_the_last_shifts_of_a_full_event_are_paid_and_checked(ctest_t *test) {
    CHECK(test, world_clean_month() && full_event(CROWDED_OLD_SHIFTS));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + MONEY_VENUE_PER_EVENT * CROWDED_PAY);
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, shifts_item()->count, MONEY_VENUE_PER_EVENT - CROWDED_OLD_SHIFTS);
    CHECK_EQ_U64(test, list.ready, 0);
}

static void t_a_new_pay_of_any_of_the_last_shifts_changes_a_closed_month(ctest_t *test) {
    CHECK(test, world_clean_month() && full_event(MONEY_VENUE_PER_EVENT));
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, !november_changed());
    for (uint8_t slot = CROWDED_OLD_SHIFTS + 1; slot <= MONEY_VENUE_PER_EVENT; slot++) {
        CHECK(test, world_shift(&(world_shift_spec){.night = night, .event = 0, .slot = slot, .person = WORLD_PERSON + slot,
                                                    .flags = CROWDED_FIXED, .pay = CROWDED_PAY + 1}));
        CHECK(test, november_changed());
        CHECK(test, works(0, slot, CROWDED_FIXED) && !november_changed());
    }
}

static void t_a_month_closed_on_part_of_its_shifts_shows_as_changed(ctest_t *test) {
    books_monthend_closed closed;
    const monthend_month_row *row;
    CHECK(test, world_clean_month() && full_event(MONEY_VENUE_PER_EVENT));
    memset(&closed, 0, sizeof closed);
    CHECK(test, world_figures("2026-11-01", &closed.figures));
    closed.month_day = world_day("2026-11-01");
    closed.person = WORLD_PERSON;
    world_time(world_utc("2026-12-09", WORLD_NOON));
    closed.figures.shift_pay_cents -= (MONEY_VENUE_PER_EVENT - CROWDED_OLD_SHIFTS) * CROWDED_PAY;
    CHECK(test, world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_CLOSED, &closed, sizeof closed));
    CHECK(test, november_changed());
    row = monthend_month_of(&world_now()->monthend.months, closed.month_day);
    CHECK_EQ_I64(test, row != NULL ? row->figures.shift_pay_cents : -1,
                 CROWDED_CLEAN_PAY + CROWDED_OLD_SHIFTS * CROWDED_PAY);
}

static void t_a_started_event_that_left_the_calendar_is_paid_once(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(5));
    CHECK(test, world_event_starts_and_leaves(night, 4));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + 5 * CROWDED_PAY);
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
}

static void t_a_started_event_moved_to_another_month_is_paid_in_that_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, works_on("2026-11-30", 7, 1, CROWDED_FIXED));
    CHECK(test, world_event_starts_and_moves("2026-11-30", "2026-12-01", 7));
    CHECK_EQ_I64(test, pay_of("2026-11-01"), CROWDED_CLEAN_PAY);
    CHECK_EQ_I64(test, pay_of("2026-12-01"), CROWDED_PAY);
}

static void t_an_event_moved_before_its_start_is_paid_in_its_new_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, works_on("2026-11-30", 7, 1, CROWDED_FIXED));
    CHECK(test, world_event_moves("2026-11-30", "2026-12-01", 7));
    CHECK_EQ_I64(test, pay_of("2026-11-01"), CROWDED_CLEAN_PAY);
    CHECK_EQ_I64(test, pay_of("2026-12-01"), CROWDED_PAY);
}

static void t_an_event_moved_and_then_deleted_is_paid_where_it_started(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, works_on("2026-11-30", 7, 1, CROWDED_FIXED));
    CHECK(test, world_event_starts_and_moves("2026-11-30", "2026-12-01", 7));
    CHECK(test, world_event_starts_and_leaves("2026-11-30", 7));
    CHECK_EQ_I64(test, pay_of("2026-11-01"), CROWDED_CLEAN_PAY + CROWDED_PAY);
    CHECK_EQ_I64(test, pay_of("2026-12-01"), 0);
}

static void t_the_last_of_twelve_events_of_a_night_move_with_their_pay(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(12));
    CHECK(test, world_event_moves(night, "2026-12-01", 9));
    CHECK(test, world_event_starts_and_moves(night, "2026-12-02", 10));
    CHECK(test, world_event_starts_and_leaves(night, 11));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + 10 * CROWDED_PAY);
    CHECK_EQ_I64(test, pay_of("2026-12-01"), 2 * CROWDED_PAY);
}

static void t_a_started_event_moved_within_the_month_staffs_its_calendar_night(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_receipt("2026-11-22", BOOKS_REGISTER_DOOR, 1500, 0));
    CHECK(test, works_on("2026-11-21", 8, 1, CROWDED_FIXED));
    CHECK(test, world_event_starts_and_moves("2026-11-21", "2026-11-22", 8));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + CROWDED_PAY);
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
    CHECK(test, world_receipt("2026-11-21", BOOKS_REGISTER_DOOR, 1500, 0));
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK_EQ_I64(test, shifts_item()->day, world_day("2026-11-21"));
}

static void t_an_unfixed_shift_on_day_zero_keeps_day_zero(ctest_t *test) {
    static money_venue_venue venue;
    monthcheck_inputs inputs = {.venue = &venue};
    monthcheck_scope scope = {.inputs = &inputs, .month = 0, .last_day = 5};
    monthcheck_staffing staffing = {0};
    memset(&venue, 0, sizeof venue);
    for (uint32_t index = 0; index < 2; index++) {
        money_venue_event *event = &venue.calendar.events[index];
        money_venue_held *held = &venue.roster.event[index];
        event->used = 1;
        event->core.brand = 1;
        event->core.event_id[0] = (uint8_t)(index + 1u);
        event->core.start_utc = eutime_night_start_utc((int32_t)index, MONTHCHECK_UTC_OFFSET_S) + 36000;
        event->core.end_utc = event->core.start_utc + 3600;
        held->state = MONEY_VENUE_ENTRY_OPEN;
        held->identity[0] = (uint8_t)(index + 1u);
        held->n_rows = 1;
        held->row[0] = (money_venue_row){.position = 1, .slot = 1, .flags = STAFF_ROW_ADDED, .person = WORLD_PERSON};
    }
    monthcheck_staff_month(&scope, &staffing);
    CHECK_EQ_U64(test, staffing.unfixed, 2);
    CHECK_EQ_I64(test, staffing.unfixed_day, 0);
}

CTEST_SUITE("monthcheck_crowded",
            {"a_night_of_one_event_pays_what_it_paid", t_a_night_of_one_event_pays_what_it_paid},
            {"the_fifth_event_of_a_night_is_paid", t_the_fifth_event_of_a_night_is_paid},
            {"every_event_of_a_crowded_night_is_paid", t_every_event_of_a_crowded_night_is_paid},
            {"the_thirteenth_shift_of_an_event_is_paid", t_the_thirteenth_shift_of_an_event_is_paid},
            {"the_fifth_event_staffs_the_night", t_the_fifth_event_staffs_the_night},
            {"the_fifth_event_and_the_thirteenth_shift_tell_times_not_fixed",
             t_the_fifth_event_and_the_thirteenth_shift_tell_times_not_fixed},
            {"a_fifth_event_with_a_missing_time_keeps_the_month_open",
             t_a_fifth_event_with_a_missing_time_keeps_the_month_open},
            {"the_last_shifts_of_a_full_event_are_paid_and_checked",
             t_the_last_shifts_of_a_full_event_are_paid_and_checked},
            {"a_new_pay_of_any_of_the_last_shifts_changes_a_closed_month",
             t_a_new_pay_of_any_of_the_last_shifts_changes_a_closed_month},
            {"a_month_closed_on_part_of_its_shifts_shows_as_changed",
             t_a_month_closed_on_part_of_its_shifts_shows_as_changed},
            {"a_started_event_that_left_the_calendar_is_paid_once", t_a_started_event_that_left_the_calendar_is_paid_once},
            {"started_event_moved_to_another_month_is_paid_in_that_month",
             t_a_started_event_moved_to_another_month_is_paid_in_that_month},
            {"an_event_moved_before_its_start_is_paid_in_its_new_month",
             t_an_event_moved_before_its_start_is_paid_in_its_new_month},
            {"an_event_moved_and_then_deleted_is_paid_where_it_started",
             t_an_event_moved_and_then_deleted_is_paid_where_it_started},
            {"the_last_of_twelve_events_of_a_night_move_with_their_pay",
             t_the_last_of_twelve_events_of_a_night_move_with_their_pay},
            {"started_event_moved_in_month_staffs_calendar_night",
             t_a_started_event_moved_within_the_month_staffs_its_calendar_night},
            {"an_unfixed_shift_on_day_zero_keeps_day_zero", t_an_unfixed_shift_on_day_zero_keeps_day_zero})
