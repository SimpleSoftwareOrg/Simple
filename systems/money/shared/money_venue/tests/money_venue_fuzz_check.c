#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/money/shared/money_venue/tests/money_venue_fuzz.h"

static const money_venue_event *events[MONEY_VENUE_EVENTS_CAP];
static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];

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

static void check_shifts(const uint8_t *bytes) {
    money_venue_shifts_event event;
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    size_t count;
    money_venue_bench_id(identity, bytes[0] % 6u);
    if (!money_venue_shifts_event_of(money_venue_bench_state(), identity, &event)) return;
    count = money_venue_shifts_view(money_venue_bench_state(), &event, shown, MONEY_VENUE_PER_EVENT);
    money_venue_fuzz_require(count <= MONEY_VENUE_PER_EVENT);
    for (size_t index = 1; index < count; index++) {
        money_venue_fuzz_require(shown[index - 1u].position < shown[index].position ||
                     (shown[index - 1u].position == shown[index].position && shown[index - 1u].slot < shown[index].slot));
    }
    money_venue_fuzz_require(money_venue_shifts_view(money_venue_bench_state(), &event, shown, 1) <= 1);
}

static void check_left(const uint8_t *bytes) {
    money_venue_span span = {.from_utc = money_venue_fuzz_extreme(bytes[0]), .to_utc = money_venue_fuzz_extreme(bytes[1])};
    money_venue_shifts_event left;
    uint32_t place = 0;
    while (money_venue_shifts_left_next(money_venue_bench_state(), &span, &place, &left)) {
        const money_venue_event *known = money_venue_event_of(money_venue_bench_state(), left.identity);
        money_venue_fuzz_require(left.start_utc >= span.from_utc && left.start_utc < span.to_utc);
        money_venue_fuzz_require(left.state == MONEY_VENUE_STATE_STARTED && (known == NULL || known->core.brand == 0));
    }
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
    check_left(bytes);
    check_positions(model);
}
