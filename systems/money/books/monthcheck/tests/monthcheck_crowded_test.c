#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { CROWDED_FIXED = STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, CROWDED_PAY = 1000, CROWDED_CLEAN_PAY = 8000, CROWDED_FULL = 16 };

static const char night[] = "2026-11-21";
static monthcheck_list list;

static bool works(uint8_t event, uint8_t slot, uint8_t flags) {
    return world_shift(&(world_shift_spec){.night = night, .event = event, .slot = slot, .person = WORLD_PERSON + slot,
                                           .flags = flags, .pay = CROWDED_PAY});
}

static bool nobody(uint8_t event) {
    return world_shift(&(world_shift_spec){.night = night, .event = event, .slot = 1, .flags = STAFF_ROW_TIMES_FIXED});
}

static int64_t pay_of_the_month(void) {
    books_month_figures figures;
    return world_figures("2026-11-01", &figures) ? figures.shift_pay_cents : -1;
}

static const monthcheck_item *shifts_item(void) {
    if (!world_check("2026-11-01", "2026-12-05", &list)) return &list.items[0];
    return &list.items[BOOKS_ITEM_SHIFTS - 1u];
}

static bool events_work(uint8_t events) {
    for (uint8_t event = 0; event < events; event++) {
        if (!works(event, 1, CROWDED_FIXED)) return false;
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
    for (uint8_t slot = 14; slot <= CROWDED_FULL; slot++) CHECK(test, works(0, slot, CROWDED_FIXED));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + CROWDED_FULL * CROWDED_PAY);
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
    for (uint8_t slot = 2; slot <= 12; slot++) CHECK(test, works(0, slot, CROWDED_FIXED));
    CHECK(test, works(0, 13, STAFF_ROW_PAY_FIXED));
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, shifts_item()->count, 2);
    CHECK_EQ_I64(test, shifts_item()->day, world_day(night));
}

static void t_a_started_event_that_left_the_calendar_is_paid_once(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, events_work(5));
    CHECK(test, world_event_starts_and_leaves(night, 4));
    CHECK_EQ_I64(test, pay_of_the_month(), CROWDED_CLEAN_PAY + 5 * CROWDED_PAY);
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
}

CTEST_SUITE("monthcheck_crowded",
            {"a_night_of_one_event_pays_what_it_paid", t_a_night_of_one_event_pays_what_it_paid},
            {"the_fifth_event_of_a_night_is_paid", t_the_fifth_event_of_a_night_is_paid},
            {"every_event_of_a_crowded_night_is_paid", t_every_event_of_a_crowded_night_is_paid},
            {"the_thirteenth_shift_of_an_event_is_paid", t_the_thirteenth_shift_of_an_event_is_paid},
            {"the_fifth_event_staffs_the_night", t_the_fifth_event_staffs_the_night},
            {"the_fifth_event_and_the_thirteenth_shift_tell_times_not_fixed",
             t_the_fifth_event_and_the_thirteenth_shift_tell_times_not_fixed},
            {"a_started_event_that_left_the_calendar_is_paid_once", t_a_started_event_that_left_the_calendar_is_paid_once})
