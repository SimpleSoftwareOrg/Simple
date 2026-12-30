#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

enum { LATER = KIT_DAY + 3 };

static uint32_t a_door_line(void) {
    uint32_t line;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 4000, 0);
    (void)kit_position(line, KIT_DOORMAN);
    kit_event(1, KIT_DAY, 1);
    return line;
}

static void t_a_moved_event_takes_its_entry_along(ctest_t *test) {
    uint32_t line = a_door_line();
    (void)kit_entry((kit_said){line, KIT_DAY, 1, 0, MONEY_COSTS_ENTRY_REAL, 6000});
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(KIT_DAY), line)->cents, 6000);
    kit_move(1, LATER);
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(LATER), line)->cents, 6000);
    CHECK_EQ_U64(test, kit_reckon(KIT_DAY)->n_rows, 0);
}

static void t_a_moved_event_takes_its_share_along(ctest_t *test) {
    uint32_t line = a_door_line();
    (void)kit_bill((kit_said){line, KIT_DAY, 1, 0, 0, 2500});
    kit_move(1, LATER);
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(LATER), line)->cents, 2500);
    CHECK_EQ_U64(test, kit_reckon(KIT_DAY)->n_rows, 0);
}

static void t_an_event_gone_from_the_calendar_keeps_the_stored_day(ctest_t *test) {
    uint32_t line = a_door_line();
    const costs_night_row *row;
    (void)kit_entry((kit_said){line, KIT_DAY, 1, 0, MONEY_COSTS_ENTRY_REAL, 6000});
    kit_drop(1);
    row = costs_night_kit_row(kit_reckon(KIT_DAY), line);
    CHECK_EQ_I64(test, row->cents, 6000);
    CHECK(test, (row->flags & COSTS_FLAG_GONE) != 0);
    CHECK_EQ_U64(test, kit_reckon(LATER)->n_rows, 0);
}

static void t_two_events_are_two_places(ctest_t *test) {
    uint32_t line = a_door_line();
    costs_night_place places[4];
    kit_event(2, KIT_DAY, 2);
    kit_shift(1, KIT_DOORMAN, 3, 4000);
    kit_shift(2, KIT_DOORMAN, 4, 4000);
    (void)kit_entry((kit_said){line, KIT_DAY, 2, 0, MONEY_COSTS_ENTRY_REAL, 100});
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(KIT_DAY), line)->cents, 4100);
    CHECK_EQ_U64(test, kit_places(KIT_DAY, line, places, 4), 2);
    CHECK_EQ_U64(test, places[0].event[0], 1);
    CHECK_EQ_U64(test, places[0].source.from, COSTS_FROM_SHIFTS);
    CHECK_EQ_U64(test, places[1].source.from, COSTS_FROM_ENTRY);
}

static void t_a_cancelled_event_counts_what_is_real_and_no_estimate(ctest_t *test) {
    uint32_t line = a_door_line();
    uint32_t night_line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    const costs_night *night;
    kit_shift(1, KIT_DOORMAN, 3, 4000);
    kit_shift(1, KIT_UNNAMED, 7, 4000);
    (void)kit_entry((kit_said){night_line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 900});
    kit_cancel(1);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_I64(test, costs_night_kit_row(night, line)->cents, 0);
    CHECK(test, (costs_night_kit_row(night, line)->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0);
    CHECK_EQ_I64(test, costs_night_kit_row(night, night_line)->cents, 0);
    CHECK_EQ_U64(test, night->n_loose, 0);
    CHECK_EQ_I64(test, night->cost_cents, 0);
    (void)kit_entry((kit_said){night_line, KIT_DAY, 0, 1, MONEY_COSTS_ENTRY_REAL, 250});
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_I64(test, costs_night_kit_row(night, night_line)->cents, 250);
    CHECK(test, (costs_night_kit_row(night, night_line)->flags & COSTS_FLAG_GONE) != 0);
}

static void t_a_cancelled_event_beside_a_live_one_brings_nothing(ctest_t *test) {
    uint32_t line;
    a_door_line();
    line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 1000, 0);
    (void)kit_position(line, KIT_BAR);
    kit_event(2, KIT_DAY, 2);
    kit_shift(1, KIT_BAR, 1, 1000);
    kit_shift(2, KIT_BAR, 2, 1000);
    kit_cancel(2);
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(KIT_DAY), line)->cents, 1000);
}

static void t_an_entry_on_a_cancelled_event_beside_a_live_one(ctest_t *test) {
    uint32_t line = a_door_line();
    const costs_night_row *row;
    kit_event(2, KIT_DAY, 2);
    kit_shift(1, KIT_DOORMAN, 3, 4000);
    (void)kit_entry((kit_said){line, KIT_DAY, 2, 0, MONEY_COSTS_ENTRY_REAL, 300});
    (void)kit_entry((kit_said){line, KIT_DAY, 2, 1, MONEY_COSTS_ENTRY_ESTIMATED, 70});
    kit_cancel(2);
    row = costs_night_kit_row(kit_reckon(KIT_DAY), line);
    CHECK_EQ_I64(test, row->cents, 4300);
    CHECK(test, row->known);
    CHECK(test, (row->flags & COSTS_FLAG_GONE) != 0);
    CHECK(test, (row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0);
}

static void t_a_frozen_event_without_calendar_is_on_its_night(ctest_t *test) {
    uint32_t line = a_door_line();
    money_venue_held *held;
    kit_shift(1, KIT_DOORMAN, 3, 4000);
    held = &kit_venue.roster.event[0];
    held->state = MONEY_VENUE_ENTRY_FROZEN;
    held->start_utc = kit_venue.calendar.events[0].core.start_utc;
    held->end_utc = kit_venue.calendar.events[0].core.end_utc;
    (void)kit_entry((kit_said){line, LATER, 1, 0, MONEY_COSTS_ENTRY_REAL, 50});
    kit_drop(1);
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(KIT_DAY), line)->cents, 50);
    CHECK_EQ_U64(test, kit_reckon(LATER)->n_rows, 0);
}

static int64_t whole_week(uint32_t line) {
    int64_t sum = 0;
    for (int32_t day = KIT_DAY - 1; day < KIT_DAY + 6; day++) sum += costs_night_kit_row(kit_reckon(day), line)->cents;
    return sum;
}

static void t_a_left_event_said_on_two_days_stands_on_one_night(ctest_t *test) {
    uint32_t line = a_door_line();
    (void)kit_entry((kit_said){line, KIT_DAY, 1, 0, MONEY_COSTS_ENTRY_REAL, 600});
    kit_move(1, KIT_DAY + 1);
    (void)kit_entry((kit_said){line, KIT_DAY + 1, 1, 1, MONEY_COSTS_ENTRY_REAL, 70});
    kit_drop(1);
    CHECK_EQ_I64(test, whole_week(line), 670);
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(KIT_DAY + 1), line)->cents, 670);
}

static void t_a_left_event_with_an_entry_and_a_later_share_stands_on_one_night(ctest_t *test) {
    uint32_t line = a_door_line();
    (void)kit_entry((kit_said){line, KIT_DAY, 1, 0, MONEY_COSTS_ENTRY_REAL, 600});
    kit_move(1, KIT_DAY + 1);
    (void)kit_bill((kit_said){line, KIT_DAY + 1, 1, 1, 0, 70});
    kit_drop(1);
    CHECK_EQ_I64(test, whole_week(line), 670);
    CHECK_EQ_I64(test, costs_night_kit_row(kit_reckon(KIT_DAY + 1), line)->cents, 670);
}

static void t_a_day_without_event_and_sales_counts_only_what_is_real(ctest_t *test) {
    uint32_t line;
    const costs_night *night;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 500, 0);
    CHECK_EQ_U64(test, kit_reckon(KIT_DAY)->n_rows, 0);
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 900});
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_I64(test, night->cost_cents, 0);
    CHECK(test, (costs_night_kit_row(night, line)->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0);
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 1, MONEY_COSTS_ENTRY_REAL, 250});
    CHECK_EQ_I64(test, kit_reckon(KIT_DAY)->cost_cents, 250);
}

static void t_a_day_with_sales_and_no_event_is_a_night(ctest_t *test) {
    uint32_t line;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 500, 0);
    kit_sales(KIT_DAY, 0, 0, 0);
    CHECK_EQ_I64(test, kit_reckon(KIT_DAY)->cost_cents, 500);
}

CTEST_SUITE("costs_night_events",
            {"a_moved_event_takes_its_entry_along", t_a_moved_event_takes_its_entry_along},
            {"a_moved_event_takes_its_share_along", t_a_moved_event_takes_its_share_along},
            {"an_event_gone_from_the_calendar_keeps_the_stored_day", t_an_event_gone_from_the_calendar_keeps_the_stored_day},
            {"two_events_are_two_places", t_two_events_are_two_places},
            {"a_cancelled_event_counts_what_is_real_and_no_estimate",
             t_a_cancelled_event_counts_what_is_real_and_no_estimate},
            {"a_cancelled_event_beside_a_live_one_brings_nothing", t_a_cancelled_event_beside_a_live_one_brings_nothing},
            {"an_entry_on_a_cancelled_event_beside_a_live_one", t_an_entry_on_a_cancelled_event_beside_a_live_one},
            {"a_left_event_said_on_two_days_stands_on_one_night", t_a_left_event_said_on_two_days_stands_on_one_night},
            {"a_left_event_with_an_entry_and_a_later_share_stands_on_one_night",
             t_a_left_event_with_an_entry_and_a_later_share_stands_on_one_night},
            {"a_day_without_event_and_sales_counts_only_what_is_real",
             t_a_day_without_event_and_sales_counts_only_what_is_real},
            {"a_day_with_sales_and_no_event_is_a_night", t_a_day_with_sales_and_no_event_is_a_night},
            {"a_frozen_event_without_calendar_is_on_its_night", t_a_frozen_event_without_calendar_is_on_its_night})
