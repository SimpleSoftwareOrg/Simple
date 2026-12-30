#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

typedef struct collect_state {
    contracts_found *found;
    size_t count;
    size_t repeats;
} collect_state;

bool contracts_finding_before(const contracts_finding *left, const contracts_finding *right) {
    if (left->night != right->night) return left->night < right->night;
    if (left->person != right->person) return left->person < right->person;
    if (left->rule != right->rule) return left->rule < right->rule;
    if (left->event_first != right->event_first) return left->event_first < right->event_first;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return left->value < right->value;
}

static bool on_an_earlier_page(collect_state *state, const contracts_finding *finding) {
    const contracts_found *found = state->found;
    if (found->repeats == 0 || contracts_finding_before(&found->last, finding)) return false;
    if (contracts_finding_before(finding, &found->last)) return true;
    state->repeats++;
    return state->repeats <= found->repeats;
}

static void collect(void *context, const contracts_finding *finding) {
    collect_state *state = context;
    contracts_finding *items = state->found->items;
    size_t cap = state->found->cap;
    size_t place = state->count < cap ? state->count : cap;
    if (on_an_earlier_page(state, finding)) return;
    while (place > 0 && contracts_finding_before(finding, &items[place - 1])) {
        if (place < cap) items[place] = items[place - 1];
        place--;
    }
    if (place < cap) items[place] = *finding;
    if (state->count < SIZE_MAX) state->count++;
}

static void end_page(contracts_found *found, size_t written) {
    size_t same = 0;
    if (written == 0) return;
    while (same < written && !contracts_finding_before(&found->items[written - 1 - same], &found->items[written - 1])) same++;
    if (same == written && found->repeats > 0 && !contracts_finding_before(&found->last, &found->items[0])) same += found->repeats;
    found->last = found->items[written - 1];
    found->repeats = same;
}

static bool range_ok(const worktime_range *range) {
    return worktime_day_ok(range->from_day) && worktime_day_ok(range->to_day) && range->from_day <= range->to_day;
}

bool contracts_world_ok(const contracts_world *world) {
    if (world == NULL || world->book == NULL || world->reader == NULL) return false;
    return world->reader->roster != NULL && world->reader->calendar != NULL;
}

static uint32_t next_walked(const contracts_walk *walk, uint32_t after) {
    if (walk->person == 0) return contracts_next_person(walk->world->reader->roster, after);
    return after == 0 ? walk->person : 0;
}

void contracts_walk_all(const contracts_walk *walk) {
    uint32_t person;
    if (!contracts_world_ok(walk->world) || !range_ok(&walk->range)) return;
    person = next_walked(walk, 0);
    while (person != 0) {
        contracts_walk_shifts(walk, person);
        contracts_walk_weeks(walk, person);
        person = next_walked(walk, person);
    }
    contracts_walk_periods(walk);
    contracts_walk_months(walk);
}

size_t contracts_findings_next(const contracts_walk *wanted, contracts_found *found) {
    collect_state state = {.found = found, .count = 0, .repeats = 0};
    contracts_walk walk = *wanted;
    size_t written;
    if (found == NULL) return 0;
    found->matched = 0;
    if (found->items == NULL && found->cap != 0) return 0;
    walk.visit = collect;
    walk.context = &state;
    contracts_walk_all(&walk);
    found->matched = state.count;
    written = state.count < found->cap ? state.count : found->cap;
    end_page(found, written);
    return written;
}

size_t contracts_findings(const contracts_world *world, const worktime_range *range, contracts_found *found) {
    contracts_walk wanted = {.world = world};
    if (range != NULL) wanted.range = *range;
    if (found != NULL) found->repeats = 0;
    return contracts_findings_next(&wanted, found);
}

typedef struct break_count {
    contracts_breaks breaks;
    uint32_t seen;
} break_count;

static void count_break(void *context, const contracts_finding *finding) {
    break_count *count = context;
    uint32_t bit = 1u << finding->rule;
    count->breaks.findings++;
    if ((count->seen & bit) == 0u) count->breaks.rules++;
    count->seen |= bit;
}

contracts_breaks contracts_breaks_of(const contracts_world *world, int32_t month_day) {
    break_count count = {.breaks = {.findings = 0, .rules = 0}, .seen = 0};
    contracts_walk walk = {.world = world, .range = {.from_day = month_day, .to_day = eutime_month_next(month_day) - 1},
                           .blocking_only = true, .visit = count_break, .context = &count};
    contracts_walk_all(&walk);
    return count.breaks;
}
