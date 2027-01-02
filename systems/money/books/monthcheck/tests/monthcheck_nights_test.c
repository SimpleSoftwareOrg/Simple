#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"
#include "systems/money/foreign/money_foreign.h"

enum { HOUR_S = 3600, POSITION = 1, EVENTS_A_NIGHT = 4, SHIFTS_AN_EVENT = 12 };
enum { SERIES = 3, DEFAULT_SHIFTS = 12, POSITION_PAY = 7000, EVENTS_LEFT = 3 };

static monthcheck_list list;
static books_month_figures figures;

static const monthcheck_item *shifts_item(void) {
    return &list.items[BOOKS_ITEM_SHIFTS - 1u];
}

static bool check_november(void) {
    return world_check("2026-11-01", "2026-12-05", &list);
}

static bool event_at(uint8_t mark, int64_t start_utc) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    event.event_id[0] = mark;
    event.start_utc = start_utc;
    event.end_utc = start_utc + HOUR_S;
    event.brand = 1;
    event.status = 1;
    event.kind = 1;
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static bool shift_at(uint8_t mark, uint8_t slot, uint32_t person, int32_t pay) {
    staff_shift_row row;
    memset(&row, 0, sizeof row);
    row.event[0] = mark;
    row.position = POSITION;
    row.slot = slot;
    row.flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED;
    row.person = person;
    row.pay_cents = pay;
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

static bool position_pays(void) {
    staff_position position = {.position = POSITION, .pay_cents = POSITION_PAY, .name = "barman"};
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &position, sizeof position);
}

static bool default_shifts(uint8_t mark, uint8_t count) {
    unsigned char payload[sizeof(staff_defaults) + sizeof(money_venue_line)];
    staff_defaults defaults = {.series = {SERIES}, .line_count = 1};
    money_venue_line line = {.position = POSITION, .count = count};
    calendar_put_event_series link = {.event_id = {mark}, .series_id = {SERIES}};
    memcpy(payload, &defaults, sizeof defaults);
    memcpy(payload + sizeof defaults, &line, sizeof line);
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, payload, sizeof payload) &&
           world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link);
}

static bool takes_default_shift(uint8_t mark, uint32_t person) {
    staff_shift_row row = {.event = {mark}, .position = POSITION, .slot = 1, .person = person,
                           .pay_cents = MONEY_VENUE_NO_PAY};
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

static bool event_starts(uint8_t mark, int64_t start_utc) {
    staff_frozen frozen = {.event = {mark}, .start_utc = start_utc, .end_utc = start_utc + HOUR_S};
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen);
}

static bool event_leaves(uint8_t mark) {
    calendar_drop_event left = {.event_id = {mark}};
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &left, sizeof left);
}

static int64_t night_begins(const char *night) {
    return world_utc(night, WORLD_NOON);
}

static int64_t shift_pay(const char *month) {
    return world_figures(month, &figures) ? figures.shift_pay_cents : -1;
}

static void t_every_event_of_a_night_counts_its_shifts(ctest_t *test) {
    world_reset();
    for (uint8_t mark = 1; mark <= EVENTS_A_NIGHT; mark++) {
        CHECK(test, event_at(mark, night_begins("2026-11-14") + mark * HOUR_S));
        CHECK(test, shift_at(mark, 1, WORLD_PERSON, 1000 * mark));
    }
    CHECK_EQ_I64(test, shift_pay("2026-11-01"), 1000 + 2000 + 3000 + 4000);
}

static void t_every_shift_of_an_event_counts(ctest_t *test) {
    int64_t expected = 0;
    world_reset();
    CHECK(test, event_at(1, night_begins("2026-11-14")));
    for (uint8_t slot = 1; slot <= SHIFTS_AN_EVENT; slot++) {
        CHECK(test, shift_at(1, slot, WORLD_PERSON + slot, 100 + slot));
        expected += 100 + slot;
        CHECK_EQ_I64(test, shift_pay("2026-11-01"), expected);
    }
}

static void t_a_night_belongs_to_the_month_it_begins_in(ctest_t *test) {
    world_reset();
    CHECK(test, event_at(1, night_begins("2026-11-01") - 1) && shift_at(1, 1, WORLD_PERSON, 1));
    CHECK(test, event_at(2, night_begins("2026-11-01")) && shift_at(2, 1, WORLD_PERSON, 20));
    CHECK(test, event_at(3, night_begins("2026-12-01") - 1) && shift_at(3, 1, WORLD_PERSON, 300));
    CHECK(test, event_at(4, night_begins("2026-12-01")) && shift_at(4, 1, WORLD_PERSON, 4000));
    CHECK_EQ_I64(test, shift_pay("2026-10-01"), 1);
    CHECK_EQ_I64(test, shift_pay("2026-11-01"), 320);
    CHECK_EQ_I64(test, shift_pay("2026-12-01"), 4000);
}

static void t_a_shift_without_a_person_or_without_pay_costs_nothing(ctest_t *test) {
    world_reset();
    CHECK(test, event_at(1, night_begins("2026-11-14")));
    CHECK(test, shift_at(1, 1, WORLD_PERSON, 5000) && shift_at(1, 2, 0, 900));
    CHECK(test, shift_at(1, 3, WORLD_PERSON + 1u, MONEY_VENUE_NO_PAY) && shift_at(1, 4, WORLD_PERSON + 2u, 0));
    CHECK_EQ_I64(test, shift_pay("2026-11-01"), 5000);
}

static void t_the_default_shifts_of_a_planned_event_keep_the_month_open(ctest_t *test) {
    CHECK(test, world_clean_month() && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
    CHECK(test, event_at(1, night_begins("2026-11-21")));
    world_time(night_begins("2026-11-20"));
    CHECK(test, default_shifts(1, DEFAULT_SHIFTS) && check_november());
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, shifts_item()->count, DEFAULT_SHIFTS);
    CHECK_EQ_I64(test, shifts_item()->day, world_day("2026-11-21"));
    CHECK_EQ_U64(test, list.ready, 0);
}

static void t_a_person_on_a_default_shift_is_paid_as_the_position(ctest_t *test) {
    world_reset();
    world_time(night_begins("2026-11-13"));
    CHECK(test, position_pays() && event_at(1, night_begins("2026-11-14")) && default_shifts(1, 2));
    CHECK_EQ_I64(test, shift_pay("2026-11-01"), 0);
    CHECK(test, takes_default_shift(1, WORLD_PERSON));
    CHECK_EQ_I64(test, shift_pay("2026-11-01"), POSITION_PAY);
}

static void t_every_started_event_that_left_the_calendar_is_paid(ctest_t *test) {
    int64_t start = night_begins("2026-11-14");
    world_reset();
    for (uint8_t mark = 1; mark <= EVENTS_LEFT; mark++) {
        CHECK(test, event_at(mark, start) && shift_at(mark, 1, WORLD_PERSON, 100 * mark));
        CHECK(test, event_starts(mark, start) && event_leaves(mark));
    }
    CHECK_EQ_I64(test, shift_pay("2026-11-01"), 100 + 200 + 300);
}

static void t_nights_without_staff_are_counted_and_the_first_is_named(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_receipt("2026-11-28", BOOKS_REGISTER_BAR, 0, 1));
    CHECK(test, world_receipt("2026-11-21", BOOKS_REGISTER_DOOR, 1, 0));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK_EQ_U64(test, shifts_item()->count, 2);
    CHECK_EQ_U64(test, shifts_item()->subject, 0);
    CHECK_EQ_I64(test, shifts_item()->day, world_day("2026-11-21"));
}

static bool totals_of(const char *night, int32_t bar, int32_t door) {
    money_sales_night_totals totals;
    memset(&totals, 0, sizeof totals);
    totals.night = world_day(night);
    totals.bar_cents = bar;
    totals.door_cents = door;
    return world_fold(WORLD_TO_SALES, MONEY_SALES_NIGHT_TOTALS_SET, &totals, sizeof totals) &&
           money_sales_shared_night_of(&world_now()->sales.sales, totals.night) != NULL;
}

static bool unstaffed_with(int32_t bar, int32_t door) {
    return world_clean_month() && totals_of("2026-11-21", bar, door) && check_november() &&
           shifts_item()->code == MONTHCHECK_CODE_NIGHT_UNSTAFFED;
}

static void t_a_night_known_only_by_its_totals_needs_staff_too(ctest_t *test) {
    CHECK(test, unstaffed_with(1, 0));
    CHECK(test, unstaffed_with(0, 1));
}

static void t_a_night_that_sold_nothing_needs_nobody(ctest_t *test) {
    CHECK(test, world_clean_month() && totals_of("2026-11-21", 0, 0) && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
}

static void t_shifts_not_fixed_name_the_first_night(ctest_t *test) {
    const world_shift_spec later = {.night = "2026-11-28", .slot = 1, .person = WORLD_PERSON, .pay = 1};
    const world_shift_spec sooner = {.night = "2026-11-21", .slot = 1, .person = 0, .pay = 0};
    CHECK(test, world_clean_month() && world_shift(&later) && world_shift(&sooner) && check_november());
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, shifts_item()->count, 2);
    CHECK_EQ_U64(test, shifts_item()->subject, 0);
    CHECK_EQ_I64(test, shifts_item()->day, world_day("2026-11-21"));
}

static bool event_status_at(uint8_t mark, int64_t start_utc, uint8_t status) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    event.event_id[0] = mark;
    event.start_utc = start_utc;
    event.end_utc = start_utc + HOUR_S;
    event.brand = 1;
    event.status = status;
    event.kind = 1;
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void t_a_till_only_day_stays_silent_until_turned_back(ctest_t *test) {
    CHECK(test, world_clean_month() && world_receipt("2026-11-21", BOOKS_REGISTER_DOOR, 100, 0) && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK(test, world_till_day("2026-11-21", MONEY_COSTS_DAY_IS_TILL) && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
    CHECK(test, world_till_day("2026-11-21", MONEY_COSTS_DAY_IS_NIGHT) && check_november());
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
}

static void t_a_live_event_wins_over_a_till_only_mark(ctest_t *test) {
    CHECK(test, world_clean_month() && world_receipt("2026-11-21", BOOKS_REGISTER_BAR, 0, 100));
    CHECK(test, world_till_day("2026-11-21", MONEY_COSTS_DAY_IS_TILL) && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
    CHECK(test, event_at(2, night_begins("2026-11-21")) && check_november());
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK_EQ_I64(test, shifts_item()->day, world_day("2026-11-21"));
}

static void t_a_cancelled_event_does_not_override_a_till_only_mark(ctest_t *test) {
    CHECK(test, world_clean_month() && world_receipt("2026-11-21", BOOKS_REGISTER_BAR, 100, 0));
    CHECK(test, event_status_at(3, night_begins("2026-11-21"), 3) && check_november());
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK(test, world_till_day("2026-11-21", MONEY_COSTS_DAY_IS_TILL) && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
}

static void t_a_started_event_that_left_wins_over_a_till_only_mark(ctest_t *test) {
    int64_t start = night_begins("2026-11-21");
    CHECK(test, world_clean_month() && world_receipt("2026-11-21", BOOKS_REGISTER_BAR, 100, 0));
    CHECK(test, world_till_day("2026-11-21", MONEY_COSTS_DAY_IS_TILL) && check_november());
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_DONE);
    CHECK(test, event_at(4, start) && event_starts(4, start) && event_leaves(4) && check_november());
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK_EQ_I64(test, shifts_item()->day, world_day("2026-11-21"));
}

CTEST_SUITE("monthcheck_nights",
            {"every_event_of_a_night_counts_its_shifts", t_every_event_of_a_night_counts_its_shifts},
            {"every_shift_of_an_event_counts", t_every_shift_of_an_event_counts},
            {"a_night_belongs_to_the_month_it_begins_in", t_a_night_belongs_to_the_month_it_begins_in},
            {"a_shift_without_a_person_or_without_pay_costs_nothing",
             t_a_shift_without_a_person_or_without_pay_costs_nothing},
            {"the_default_shifts_of_a_planned_event_keep_the_month_open",
             t_the_default_shifts_of_a_planned_event_keep_the_month_open},
            {"a_person_on_a_default_shift_is_paid_as_the_position",
             t_a_person_on_a_default_shift_is_paid_as_the_position},
            {"every_started_event_that_left_the_calendar_is_paid",
             t_every_started_event_that_left_the_calendar_is_paid},
            {"nights_without_staff_are_counted_and_the_first_is_named",
             t_nights_without_staff_are_counted_and_the_first_is_named},
            {"a_night_known_only_by_its_totals_needs_staff_too",
             t_a_night_known_only_by_its_totals_needs_staff_too},
            {"a_night_that_sold_nothing_needs_nobody", t_a_night_that_sold_nothing_needs_nobody},
            {"shifts_not_fixed_name_the_first_night", t_shifts_not_fixed_name_the_first_night},
            {"a_till_only_day_stays_silent_until_turned_back", t_a_till_only_day_stays_silent_until_turned_back},
            {"a_live_event_wins_over_a_till_only_mark", t_a_live_event_wins_over_a_till_only_mark},
            {"a_cancelled_event_does_not_override_a_till_only_mark", t_a_cancelled_event_does_not_override_a_till_only_mark},
            {"a_started_event_that_left_wins_over_a_till_only_mark", t_a_started_event_that_left_wins_over_a_till_only_mark})
