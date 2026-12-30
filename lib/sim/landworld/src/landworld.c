#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/landworld/src/landworld_inside.h"

enum { HOUR_S = 3600, DAYS_S = 8640000, EDITS_MOST = 3, NEAR_PLACES = 16, CHANGES_OF_A_BREAK = 2, HALF_WAIT = 2 };
enum { STREAM_GRAPH = 1, STREAM_CHECKS, STREAM_CHANGES, STREAM_ARRIVALS };
enum { STREAM_EFFECTS = 10, STREAM_LEAVING, STREAM_UNSTEADY, STREAM_MAIN };

static bool is_faults(const landworld_config *config) {
    const landworld_faults *faults = &config->faults;
    uint64_t shares = (uint64_t)faults->breaks_permille + faults->breaks_with_permille + faults->unsteadies_permille;
    if (shares > LANDWORLD_PERMILLE) return false;
    if (faults->unsteady_reds != 0 && faults->unsteady_reds >= faults->unsteady_runs) return false;
    if (faults->main_breaks > LANDWORLD_MAIN_BREAKS || faults->main_breaks > config->checks) return false;
    if (faults->repair_of_nothing && faults->main_breaks == 0) return false;
    return faults->main_breaks_at_s <= DAYS_S && faults->main_mended_after_s <= DAYS_S && faults->taken_back_within_s <= DAYS_S;
}

static bool is_timing(const landworld_config *config) {
    if (config->check_least_s > config->check_most_s || config->check_most_s > UINT16_MAX) return false;
    return config->build_fixed_s <= HOUR_S && config->changes_an_hour > 0 && config->changes_an_hour <= HOUR_S;
}

static bool is_config(const landworld_config *config) {
    if (config->packages == 0 || config->packages > LANDWORLD_PACKAGES || config->uses_most > LANDWORLD_PACKAGES) return false;
    if (config->checks > LANDWORLD_CHECKS || config->changes > LANDWORLD_CHANGES) return false;
    if (config->machines == 0 || config->machines > LANDWORLD_MACHINES) return false;
    return is_timing(config) && is_faults(config);
}

static simrng_t stream_of(const landworld_plan *plan, uint64_t label) {
    simrng_t stream;
    simrng_seed(&stream, plan->config.seed);
    simrng_split(&stream, label, &stream);
    return stream;
}

static uint64_t some_packages(simrng_t *stream, uint64_t draws, uint32_t below) {
    uint64_t packages = 0;
    for (uint64_t draw = 0; draw < draws; draw++) packages |= 1ull << simrng_below(stream, below);
    return packages;
}

static void invent_graph(landworld_plan *plan) {
    simrng_t stream = stream_of(plan, STREAM_GRAPH);
    for (uint32_t package = 1; package < plan->config.packages; package++) {
        uint64_t draws = simrng_below(&stream, plan->config.uses_most + 1ull);
        plan->uses[package] = some_packages(&stream, draws, package);
    }
}

static void invent_checks(landworld_plan *plan) {
    simrng_t stream = stream_of(plan, STREAM_CHECKS);
    simrng_t unsteady = stream_of(plan, STREAM_UNSTEADY);
    uint32_t range_s = plan->config.check_most_s - plan->config.check_least_s + 1u;
    for (uint32_t check = 0; check < plan->config.checks; check++) {
        plan->checks[check].package = landworld_index(simrng_below(&stream, plan->config.packages), plan->config.packages);
        plan->checks[check].run_s = core_at_most_u16(plan->config.check_least_s + simrng_below(&stream, range_s), UINT16_MAX);
        plan->checks[check].unsteady = simrng_below(&unsteady, LANDWORLD_PERMILLE) < plan->config.faults.unsteady_checks_permille;
    }
}

static void invent_changes(landworld_plan *plan) {
    simrng_t stream = stream_of(plan, STREAM_CHANGES);
    simrng_t arrivals = stream_of(plan, STREAM_ARRIVALS);
    uint32_t now_s = 0;
    for (uint32_t change = 0; change < plan->config.changes; change++) {
        uint64_t draws = 1u + simrng_below(&stream, EDITS_MOST);
        plan->changes[change].edits = some_packages(&stream, draws, plan->config.packages);
        do now_s++;
        while (simrng_below(&arrivals, HOUR_S) >= plan->config.changes_an_hour);
        plan->changes[change].arrives_s = now_s;
    }
}

static uint64_t touched_by(const landworld_plan *plan, uint64_t edits) {
    for (uint32_t package = 0; package < plan->config.packages; package++) {
        if ((plan->uses[package] & edits) != 0) edits |= 1ull << package;
    }
    return edits;
}

static bool pick_check(const landworld_plan *plan, uint64_t packages, uint64_t draw, uint16_t *picked) {
    for (uint32_t step = 0; step < plan->config.checks; step++) {
        uint64_t next = (draw % plan->config.checks + step) % plan->config.checks;
        uint16_t index = 0;
        if (next >= plan->config.checks || !core_narrow_u16(next, &index)) return false;
        *picked = index;
        if ((packages >> plan->checks[*picked].package & 1u) != 0) return true;
    }
    return false;
}

static void plant_pair(landworld_plan *plan, uint32_t change, uint64_t draw) {
    landworld_change *row = &plan->changes[change];
    uint64_t touched = touched_by(plan, row->edits);
    for (uint32_t back = 1; back <= NEAR_PLACES && back <= change; back++) {
        uint64_t common = touched & touched_by(plan, plan->changes[change - back].edits);
        if (!pick_check(plan, common, draw, &row->check)) continue;
        row->partner = landworld_index(change - back, plan->config.changes);
        row->effect = LANDWORLD_BREAKS_WITH;
        return;
    }
}

static void plant_effect(landworld_plan *plan, uint32_t change, uint64_t share, uint64_t draw) {
    const landworld_faults *faults = &plan->config.faults;
    landworld_change *row = &plan->changes[change];
    uint32_t alone = faults->breaks_permille + faults->unsteadies_permille;
    if (share < alone) {
        if (!pick_check(plan, touched_by(plan, row->edits), draw, &row->check)) return;
        row->effect = share < faults->breaks_permille ? LANDWORLD_BREAKS : LANDWORLD_UNSTEADIES;
    } else if (share < alone + faults->breaks_with_permille) {
        plant_pair(plan, change, draw);
    }
}

static void plant_changes(landworld_plan *plan) {
    const landworld_faults *faults = &plan->config.faults;
    simrng_t effects = stream_of(plan, STREAM_EFFECTS);
    simrng_t leaving = stream_of(plan, STREAM_LEAVING);
    for (uint32_t change = 0; change < plan->config.changes; change++) {
        uint64_t share = simrng_below(&effects, LANDWORLD_PERMILLE);
        uint64_t after_s = 1u + simrng_below(&leaving, faults->taken_back_within_s);
        plant_effect(plan, change, share, simrng_u64(&effects));
        if (simrng_below(&leaving, LANDWORLD_PERMILLE) >= faults->taken_back_permille) continue;
        plan->changes[change].leaves_s = plan->changes[change].arrives_s + core_at_most_u32(after_s, faults->taken_back_within_s);
    }
}

static void plant_main_row(landworld_plan *plan, uint32_t index, uint16_t check) {
    const landworld_faults *faults = &plan->config.faults;
    uint32_t mended_s = faults->main_breaks_at_s + faults->main_mended_after_s;
    landworld_change *rows = &plan->changes[plan->config.changes];
    landworld_change row = {.arrives_s = faults->main_breaks_at_s, .effect = LANDWORLD_BREAKS_UNTIL, .check = check, .outside = true};
    row.edits = 1ull << plan->checks[check].package;
    row.partner = landworld_index(plan->config.changes + faults->main_breaks + index, LANDWORLD_ROWS);
    rows[index] = row;
    row = (landworld_change){.edits = row.edits, .arrives_s = mended_s, .outside = faults->main_mended_outside};
    row.repair = !row.outside;
    rows[faults->main_breaks + index] = row;
}

static void plant_main(landworld_plan *plan) {
    const landworld_faults *faults = &plan->config.faults;
    simrng_t stream = stream_of(plan, STREAM_MAIN);
    uint32_t mended_s = faults->main_breaks_at_s + faults->main_mended_after_s;
    landworld_change *rows = &plan->changes[plan->config.changes];
    if (faults->main_breaks == 0) return;
    uint16_t check = landworld_index(simrng_below(&stream, plan->config.checks), plan->config.checks);
    for (uint32_t index = 0; index < faults->main_breaks; index++) {
        plant_main_row(plan, index, check);
        check = landworld_index((check + 1u) % plan->config.checks, plan->config.checks);
    }
    plan->added = CHANGES_OF_A_BREAK * faults->main_breaks + (faults->repair_of_nothing ? 1u : 0);
    if (!faults->repair_of_nothing) return;
    rows[plan->added - 1u] = (landworld_change){.edits = rows[0].edits, .arrives_s = mended_s - faults->main_mended_after_s / HALF_WAIT, .repair = true};
}

bool landworld_invent(landworld_plan *plan, const landworld_config *config) {
    memset(plan, 0, sizeof *plan);
    if (!is_config(config)) return false;
    plan->config = *config;
    invent_graph(plan);
    invent_checks(plan);
    invent_changes(plan);
    plant_changes(plan);
    plant_main(plan);
    return true;
}

uint32_t landworld_overlap_permille(const landworld *world) {
    uint16_t check;
    uint32_t pairs = 0;
    uint32_t common = 0;
    for (uint32_t later = 1; later < world->plan->config.changes; later++) {
        uint32_t first = later > NEAR_PLACES ? later - NEAR_PLACES : 0;
        for (uint32_t earlier = first; earlier < later; earlier++) {
            pairs++;
            if (pick_check(world->plan, world->touched[earlier] & world->touched[later], 0, &check)) common++;
        }
    }
    return pairs == 0 ? 0 : common * LANDWORLD_PERMILLE / pairs;
}

uint32_t landworld_guilty_permille(const landworld *world) {
    uint32_t guilty = 0;
    for (uint32_t change = 0; change < world->plan->config.changes; change++) {
        landworld_effect effect = world->plan->changes[change].effect;
        if (effect == LANDWORLD_BREAKS || effect == LANDWORLD_BREAKS_WITH) guilty++;
    }
    return guilty == 0 ? 0 : guilty * LANDWORLD_PERMILLE / world->plan->config.changes;
}

static uint32_t rows_of(const landworld_plan *plan) {
    return plan->config.changes + plan->added;
}

static bool does_touch(const landworld_plan *plan, const landworld_change *row, uint32_t check) {
    return (touched_by(plan, row->edits) >> plan->checks[check].package & 1u) != 0;
}

static bool is_change(const landworld_plan *plan, const landworld_change *row) {
    if (row->edits >> (plan->config.packages - 1u) > 1u || row->partner >= LANDWORLD_ROWS) return false;
    if (row->effect == LANDWORLD_HARMLESS) return true;
    if (row->check >= plan->config.checks || !does_touch(plan, row, row->check)) return false;
    if (row->effect != LANDWORLD_BREAKS_WITH && row->effect != LANDWORLD_BREAKS_UNTIL) return true;
    return row->partner < rows_of(plan) && does_touch(plan, &plan->changes[row->partner], row->check);
}

static bool is_plan(const landworld_plan *plan) {
    if (!is_config(&plan->config) || plan->added > LANDWORLD_ROWS - LANDWORLD_CHANGES) return false;
    for (uint32_t package = 0; package < plan->config.packages; package++) {
        if (plan->uses[package] >> package != 0) return false;
    }
    for (uint32_t check = 0; check < plan->config.checks; check++) {
        if (plan->checks[check].package >= plan->config.packages) return false;
    }
    for (uint32_t change = 0; change < rows_of(plan); change++) {
        if (!is_change(plan, &plan->changes[change])) return false;
    }
    return true;
}

static void find_touched(landworld *world) {
    for (uint32_t change = 0; change < rows_of(world->plan); change++) {
        world->touched[change] = touched_by(world->plan, world->plan->changes[change].edits);
        world->numbers[change] = simrng_u64(&world->random);
    }
}

static bool add_move(landworld *world, const landworld_stack *stack, landworld_move move) {
    if (world->move_count == LANDWORLD_MOVES) return false;
    for (uint32_t place = 0; place < stack->count; place++) {
        world->main[world->main_count] = stack->changes[place];
        world->main_count++;
        world->in_main[stack->changes[place]] = true;
    }
    move.change_count = world->main_count;
    world->moves[world->move_count] = move;
    world->move_count++;
    return true;
}

bool landworld_start(landworld *world, const landworld_plan *plan) {
    memset(world, 0, sizeof *world);
    if (!is_plan(plan)) return false;
    world->plan = plan;
    simrng_seed(&world->random, plan->config.seed);
    find_touched(world);
    world->moves[0].digest = simrng_u64(&world->random);
    world->move_count = 1;
    return landworld_advance(world, 0);
}

bool landworld_advance(landworld *world, uint32_t now_s) {
    if (now_s < world->now_s) return false;
    for (uint16_t change = 0; change < rows_of(world->plan); change++) {
        const landworld_change *row = &world->plan->changes[change];
        const landworld_stack stack = {.changes = {change}, .count = 1};
        if (!row->outside || world->in_main[change] || row->arrives_s > now_s) continue;
        if (!add_move(world, &stack, (landworld_move){.digest = simrng_u64(&world->random), .at_s = row->arrives_s})) return false;
    }
    world->now_s = now_s;
    return true;
}

static bool is_there(const landworld *world, uint32_t change) {
    if (change >= rows_of(world->plan) || world->in_main[change]) return false;
    return !world->plan->changes[change].outside && world->plan->changes[change].arrives_s <= world->now_s;
}

bool landworld_is_open(const landworld *world, uint32_t change) {
    if (!is_there(world, change) || world->sent_back[change]) return false;
    return world->plan->changes[change].leaves_s == 0 || world->plan->changes[change].leaves_s > world->now_s;
}

uint32_t landworld_open(const landworld *world, uint16_t *changes, uint32_t capacity) {
    uint32_t count = 0;
    for (uint16_t change = 0; change < rows_of(world->plan); change++) {
        if (!landworld_is_open(world, change)) continue;
        if (count < capacity) changes[count] = change;
        count++;
    }
    return count;
}

bool landworld_send_back(landworld *world, uint32_t change) {
    if (!landworld_is_open(world, change)) return false;
    world->sent_back[change] = true;
    return true;
}

bool landworld_is_stack(const landworld *world, const landworld_stack *stack) {
    if (stack->count > LANDWORLD_STACK) return false;
    for (uint32_t place = 0; place < stack->count; place++) {
        if (!is_there(world, stack->changes[place])) return false;
        for (uint32_t before = 0; before < place; before++) {
            if (stack->changes[before] == stack->changes[place]) return false;
        }
    }
    return true;
}

landworld_rc landworld_move_main(landworld *world, const landworld_stack *stack, uint64_t digest) {
    if (!landworld_is_stack(world, stack)) return LANDWORLD_E_STACK;
    return add_move(world, stack, (landworld_move){.digest = digest, .at_s = world->now_s}) ? LANDWORLD_OK : LANDWORLD_E_FULL;
}
