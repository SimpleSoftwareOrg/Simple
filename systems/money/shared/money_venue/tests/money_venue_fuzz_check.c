#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/money/shared/money_venue/tests/money_venue_fuzz.h"

static const money_venue_event *events[MONEY_VENUE_EVENTS_CAP];
static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];
static money_venue_shifts_shift walked[MONEY_VENUE_PER_EVENT];

void money_venue_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void check_events(const money_venue_venue *model, const uint8_t *bytes) {
    money_venue_span span = {.from_utc = money_venue_fuzz_extreme(bytes[0]), .to_utc = money_venue_fuzz_extreme(bytes[1])};
    size_t cap = (bytes[2] & 128u) != 0 ? MONEY_VENUE_EVENTS_CAP : 1u + bytes[2] % 8u;
    size_t expected = money_venue_model_between(&model->calendar, span.from_utc, span.to_utc);
    size_t count = money_venue_events_between(money_venue_bench_state(), &span, events, cap);
    money_venue_fuzz_require(count == (expected < cap ? expected : cap));
    money_venue_fuzz_require(money_venue_events_count(money_venue_bench_state(), &span) == expected);
    for (size_t index = 1; index < count; index++) {
        money_venue_fuzz_require(events[index - 1]->core.start_utc <= events[index]->core.start_utc);
    }
}

static void check_person(const money_venue_venue *model, uint32_t person) {
    const money_venue_venue *state = money_venue_bench_state();
    uint32_t last = model->people.n_people < PEOPLE_CAP ? model->people.n_people : PEOPLE_CAP;
    bool exists = person >= 1 && person <= last;
    money_venue_fuzz_require(money_venue_person_exists(state, person) == exists);
    money_venue_fuzz_require(money_venue_person_active(state, person) == (exists && model->people.person[person - 1u].active != 0));
    money_venue_fuzz_require((money_venue_person_name(state, person).len == 0) || exists);
    money_venue_fuzz_require(money_venue_person_count(state) == model->people.n_people);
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

static void check_walk_matches_view(const money_venue_shifts_event *event, size_t count) {
    money_venue_shifts_walk walk;
    money_venue_shifts_shift shift;
    size_t walk_count = 0;
    memset(walked, 0, sizeof walked);
    money_venue_shifts_open(money_venue_bench_state(), event, &walk);
    while (money_venue_shifts_next(&walk, &shift)) {
        if (walk_count < MONEY_VENUE_PER_EVENT) walked[walk_count] = shift;
        walk_count++;
    }
    money_venue_fuzz_require(walk_count == count);
    sort_shifts(walked, walk_count);
    money_venue_fuzz_require(memcmp(walked, shown, count * sizeof shown[0]) == 0);
}

static void check_shifts(const uint8_t *bytes) {
    money_venue_shifts_event event;
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    size_t count;
    money_venue_bench_id(identity, bytes[0] % 6u);
    if (!money_venue_shifts_event_of(money_venue_bench_state(), identity, &event)) return;
    memset(shown, 0, sizeof shown);
    count = money_venue_shifts_view(money_venue_bench_state(), &event, shown, MONEY_VENUE_PER_EVENT);
    money_venue_fuzz_require(count <= MONEY_VENUE_PER_EVENT);
    for (size_t index = 1; index < count; index++) {
        money_venue_fuzz_require(shift_before(&shown[index - 1u], &shown[index]));
    }
    check_walk_matches_view(&event, count);
    money_venue_fuzz_require(money_venue_shifts_view(money_venue_bench_state(), &event, shown, 1) <= 1);
}

static bool model_known_event(const money_venue_calendar *calendar, const uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *entry = &calendar->events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, MONEY_VENUE_ID_BYTES) == 0) {
            return entry->core.brand != 0;
        }
    }
    return false;
}

static size_t model_left_count(const money_venue_venue *model, const money_venue_span *span) {
    size_t expected = 0;
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *entry = &model->roster.event[index];
        if (entry->state != MONEY_VENUE_ENTRY_FROZEN) continue;
        if (entry->start_utc < span->from_utc || entry->start_utc >= span->to_utc) continue;
        if (!model_known_event(&model->calendar, entry->identity)) expected++;
    }
    return expected;
}

static void check_left(const money_venue_venue *model, const uint8_t *bytes) {
    money_venue_span span = {.from_utc = money_venue_fuzz_extreme(bytes[0]), .to_utc = money_venue_fuzz_extreme(bytes[1])};
    money_venue_shifts_event left;
    uint32_t place = 0;
    size_t found = 0;
    while (money_venue_shifts_left_next(money_venue_bench_state(), &span, &place, &left)) {
        const money_venue_event *known = money_venue_event_of(money_venue_bench_state(), left.identity);
        money_venue_fuzz_require(left.start_utc >= span.from_utc && left.start_utc < span.to_utc);
        money_venue_fuzz_require(left.state == MONEY_VENUE_STATE_STARTED && (known == NULL || known->core.brand == 0));
        found++;
    }
    money_venue_fuzz_require(found == model_left_count(model, &span));
}

static void check_positions(const money_venue_venue *model) {
    for (unsigned number = 0; number <= MONEY_VENUE_POSITIONS_CAP + 1u; number++) {
        const money_venue_position *held = money_venue_position_of(money_venue_bench_state(), testfit_u8(number));
        bool present = number >= 1 && number <= MONEY_VENUE_POSITIONS_CAP && model->roster.position[number - 1u].number == number;
        money_venue_fuzz_require((held != NULL) == present);
    }
}

void money_venue_fuzz_check_reads(const money_venue_venue *model, const uint8_t *bytes) {
    check_events(model, bytes);
    check_person(model, bytes[3] % 4u == 0u ? bytes[4] : bytes[4] % 4u);
    check_person(model, (uint32_t)bytes[5] + 120u);
    check_shifts(bytes + 6);
    check_left(model, bytes);
    check_positions(model);
}
