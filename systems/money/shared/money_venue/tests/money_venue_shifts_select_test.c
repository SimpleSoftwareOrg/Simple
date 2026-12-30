#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

enum { FOUND_CAP = 8 };

static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];
static money_venue_shifts_shift walked[MONEY_VENUE_PER_EVENT];
static money_venue_shifts_event found[FOUND_CAP];

static unsigned place(const money_venue_shifts_shift *shift) {
    return shift->position * 10u + shift->slot;
}

static bool add_row(unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    return money_venue_bench_row(event, (money_venue_bench_place){position, slot}, STAFF_ROW_ADDED, person);
}

static void t_view_orders_by_position_then_slot_with_times_and_pay(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, add_row(1, 4, 1, 0));
    CHECK(test, add_row(1, BENCH_BARMAN, 3, 0));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), 5);
    CHECK_EQ_U64(test, place(&shown[0]), 11);
    CHECK_EQ_U64(test, place(&shown[1]), 12);
    CHECK_EQ_U64(test, place(&shown[2]), 13);
    CHECK_EQ_U64(test, place(&shown[3]), 21);
    CHECK_EQ_U64(test, place(&shown[4]), 41);
    CHECK_EQ_U64(test, shown[0].source, MONEY_VENUE_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shown[2].source, MONEY_VENUE_ADDED);
    CHECK_EQ_U64(test, shown[2].flags, STAFF_ROW_ADDED);
    CHECK_EQ_I64(test, shown[0].start_utc, money_venue_bench_start(1) - 3600);
    CHECK_EQ_I64(test, shown[0].end_utc, money_venue_bench_start(1) + 8 * BENCH_HOUR);
    CHECK_EQ_I64(test, shown[3].start_utc, money_venue_bench_start(1) - 1800);
    CHECK_EQ_I64(test, shown[0].pay_cents, 7000);
    CHECK_EQ_I64(test, shown[4].pay_cents, MONEY_VENUE_NO_PAY);
    CHECK_EQ_I64(test, shown[4].start_utc, money_venue_bench_start(1));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, 2), 2);
    CHECK_EQ_U64(test, shown[1].slot, 2);
}

static void t_view_cuts_at_16_and_keeps_the_row_backed_shifts(ctest_t *test) {
    money_venue_line many[1] = {{BENCH_BARMAN, 12, 0, 0}};
    CHECK(test, money_venue_bench_scene());
    for (uint8_t slot = 1; slot <= 5; slot++) CHECK(test, add_row(1, BENCH_DOOR, slot, 0));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), 8);
    CHECK(test, money_venue_bench_defaults(3, many, 1));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), MONEY_VENUE_PER_EVENT);
    CHECK_EQ_U64(test, shown[10].position * 100u + shown[10].slot, 111);
    CHECK_EQ_U64(test, shown[11].position * 100u + shown[11].slot, 301);
    CHECK_EQ_U64(test, shown[15].position * 100u + shown[15].slot, 305);
}

static void t_event_tells_planned_from_unknown(ctest_t *test) {
    money_venue_shifts_event event;
    uint8_t series[MONEY_VENUE_ID_BYTES];
    CHECK(test, money_venue_bench_scene());
    money_venue_bench_series_id(series, 3);
    CHECK(test, money_venue_bench_shifts_event(1, &event));
    CHECK_EQ_U64(test, event.state, MONEY_VENUE_STATE_PLANNED);
    CHECK_EQ_MEM(test, event.series, MONEY_VENUE_ID_BYTES, series, MONEY_VENUE_ID_BYTES);
    CHECK(test, event.calendar != NULL);
    CHECK_EQ_I64(test, event.start_utc, money_venue_bench_start(1));
    CHECK(test, !money_venue_bench_shifts_event(9, &event));
    CHECK(test, money_venue_bench_draft(8));
    CHECK(test, !money_venue_bench_shifts_event(8, &event));
}

static void t_event_tells_an_orphan_when_the_calendar_dropped_it(ctest_t *test) {
    money_venue_shifts_event event;
    CHECK(test, money_venue_bench_scene());
    CHECK(test, add_row(2, BENCH_DOOR, 1, 0));
    CHECK(test, money_venue_bench_remove_event(2));
    CHECK(test, money_venue_bench_shifts_event(2, &event));
    CHECK_EQ_U64(test, event.state, MONEY_VENUE_STATE_ORPHAN);
    CHECK(test, event.calendar == NULL);
    CHECK_EQ_I64(test, event.start_utc, 0);
    CHECK_EQ_I64(test, event.end_utc, 0);
}

static void t_a_started_event_keeps_the_times_it_started_with(ctest_t *test) {
    money_venue_shifts_event event;
    uint8_t series[MONEY_VENUE_ID_BYTES];
    CHECK(test, money_venue_bench_scene());
    money_venue_bench_series_id(series, 3);
    CHECK(test, money_venue_bench_frozen(1, 3, money_venue_bench_start(1), money_venue_bench_start(1) + 7 * BENCH_HOUR));
    CHECK(test, money_venue_bench_event(1, money_venue_bench_start(1) + BENCH_HOUR,
                                        money_venue_bench_start(1) + 9 * BENCH_HOUR));
    CHECK(test, money_venue_bench_shifts_event(1, &event));
    CHECK_EQ_U64(test, event.state, MONEY_VENUE_STATE_STARTED);
    CHECK_EQ_I64(test, event.start_utc, money_venue_bench_start(1));
    CHECK_EQ_I64(test, event.end_utc, money_venue_bench_start(1) + 7 * BENCH_HOUR);
    CHECK_EQ_MEM(test, event.series, MONEY_VENUE_ID_BYTES, series, MONEY_VENUE_ID_BYTES);
}

static size_t left_between(int64_t from, int64_t until) {
    money_venue_span span = {.from_utc = from, .to_utc = until};
    uint32_t place = 0;
    size_t count = 0;
    while (count < FOUND_CAP && money_venue_shifts_left_next(money_venue_bench_state(), &span, &place, &found[count])) count++;
    return count;
}

static void t_only_started_events_the_calendar_dropped_are_left(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_frozen(1, 3, money_venue_bench_start(1), money_venue_bench_start(1) + 7 * BENCH_HOUR));
    CHECK_EQ_U64(test, left_between(INT64_MIN, INT64_MAX), 0);
    CHECK(test, money_venue_bench_remove_event(1));
    CHECK_EQ_U64(test, left_between(money_venue_bench_start(1), money_venue_bench_start(2)), 1);
    CHECK_EQ_U64(test, found[0].state, MONEY_VENUE_STATE_STARTED);
    CHECK(test, found[0].calendar == NULL);
    CHECK_EQ_U64(test, left_between(money_venue_bench_start(1) + 1, money_venue_bench_start(2)), 0);
    CHECK_EQ_U64(test, left_between(money_venue_bench_start(0), money_venue_bench_start(1)), 0);
}

static void t_every_event_left_is_read(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    for (unsigned number = 100; number < 100 + FOUND_CAP; number++) {
        CHECK(test, money_venue_bench_frozen(number, 3, money_venue_bench_start(1), money_venue_bench_start(1) + BENCH_HOUR));
    }
    CHECK_EQ_U64(test, left_between(money_venue_bench_start(1), money_venue_bench_start(2)), FOUND_CAP);
    CHECK_EQ_U64(test, found[0].identity[15], 100);
    CHECK_EQ_U64(test, found[FOUND_CAP - 1].identity[15], 100 + FOUND_CAP - 1);
}

static bool shift_before(const money_venue_shifts_shift *left, const money_venue_shifts_shift *right) {
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static void sort_shifts(money_venue_shifts_shift *list, size_t count) {
    for (size_t index = 1; index < count; index++) {
        money_venue_shifts_shift moved = list[index];
        size_t place = index;
        while (place > 0 && shift_before(&moved, &list[place - 1u])) {
            list[place] = list[place - 1u];
            place--;
        }
        list[place] = moved;
    }
}

static void t_the_walk_gives_the_shifts_of_the_view(ctest_t *test) {
    money_venue_shifts_event event;
    money_venue_shifts_walk walk;
    money_venue_shifts_shift shift;
    size_t count = 0;
    CHECK(test, money_venue_bench_scene());
    CHECK(test, add_row(1, BENCH_DOOR, 9, 0));
    CHECK(test, money_venue_bench_shifts_event(1, &event));
    memset(walked, 0, sizeof walked);
    memset(shown, 0, sizeof shown);
    for (money_venue_shifts_open(money_venue_bench_state(), &event, &walk); money_venue_shifts_next(&walk, &shift);) {
        if (count < MONEY_VENUE_PER_EVENT) walked[count] = shift;
        count++;
    }
    CHECK(test, count > 1 && count <= MONEY_VENUE_PER_EVENT);
    sort_shifts(walked, count);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), &event, shown, MONEY_VENUE_PER_EVENT), count);
    CHECK_EQ_MEM(test, walked, count * sizeof walked[0], shown, count * sizeof shown[0]);
    money_venue_shifts_open(NULL, &event, &walk);
    CHECK(test, !money_venue_shifts_next(&walk, &shift));
}

static void t_position_and_defaults_answer_null_input_with_nothing(ctest_t *test) {
    uint8_t identity[MONEY_VENUE_ID_BYTES] = {0};
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_position_of(NULL, 1) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 0) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 33) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 9) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), BENCH_DOOR) != NULL);
    CHECK(test, money_venue_defaults_of(NULL, identity) == NULL);
    CHECK(test, money_venue_defaults_of(money_venue_bench_state(), NULL) == NULL);
}

static void t_event_and_view_answer_null_input_with_nothing(ctest_t *test) {
    money_venue_shifts_event event = {0};
    uint8_t identity[MONEY_VENUE_ID_BYTES] = {0};
    CHECK(test, money_venue_bench_scene());
    CHECK(test, !money_venue_shifts_event_of(NULL, identity, &event));
    CHECK(test, !money_venue_shifts_event_of(money_venue_bench_state(), NULL, &event));
    CHECK(test, !money_venue_shifts_event_of(money_venue_bench_state(), identity, NULL));
    CHECK_EQ_U64(test, money_venue_shifts_view(NULL, &event, shown, 4), 0);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), NULL, shown, 4), 0);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), &event, NULL, 4), 0);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), &event, shown, 0), 0);
    CHECK(test, !money_venue_shifts_left_next(NULL, &(money_venue_span){0, 9}, &(uint32_t){0}, &event));
}

CTEST_SUITE("money_venue_shifts_select",
    {"view_orders_by_position_then_slot_with_times_and_pay", t_view_orders_by_position_then_slot_with_times_and_pay},
    {"view_cuts_at_16_and_keeps_the_row_backed_shifts", t_view_cuts_at_16_and_keeps_the_row_backed_shifts},
    {"event_tells_planned_from_unknown", t_event_tells_planned_from_unknown},
    {"event_tells_an_orphan_when_the_calendar_dropped_it", t_event_tells_an_orphan_when_the_calendar_dropped_it},
    {"a_started_event_keeps_the_times_it_started_with", t_a_started_event_keeps_the_times_it_started_with},
    {"only_started_events_the_calendar_dropped_are_left", t_only_started_events_the_calendar_dropped_are_left},
    {"every_event_left_is_read", t_every_event_left_is_read},
    {"the_walk_gives_the_shifts_of_the_view", t_the_walk_gives_the_shifts_of_the_view},
    {"position_and_defaults_answer_null_input_with_nothing", t_position_and_defaults_answer_null_input_with_nothing},
    {"event_and_view_answer_null_input_with_nothing", t_event_and_view_answer_null_input_with_nothing})
