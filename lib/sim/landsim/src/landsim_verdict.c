#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/landsim/src/landsim_internal.h"

typedef struct red_check {
    uint32_t check;
    uint32_t depth;
    uint32_t build;
    uint32_t depths[LANDBLAME_STEPS];
    landblame_question asked;
} red_check;

landblame_seen landsim_seen(const landsim *sim, const landworld_stack *stack, uint32_t check) {
    const landbook_key key = {landworld_key(sim->world, stack, check), check};
    const landbook_seen seen = landbook_look(sim->state.book, LANDSIM_ROWS, &key);
    landblame_seen known = {.reds = core_at_most_u8(seen.reds, LANDBOOK_REDS),
                            .red_machines = core_at_most_u8(seen.red_machines, LANDWORLD_MACHINES), .green = seen.green};
    if (seen.reds == LANDBOOK_REDS) known.red_machines = LANDBOOK_REDS;
    else if (seen.red_machines == 1 && !seen.green && seen.reds + 1u >= LANDBLAME_FEWEST_REDS) {
        known.red_machines = core_at_most_u8(landsim_witnesses(sim, &key), LANDWORLD_MACHINES);
    }
    return known;
}

static uint32_t needed_reds(const landsim_state *state, uint32_t depth, uint32_t check) {
    bool shaky = landbook_unsteady(state->book, LANDSIM_ROWS, check);
    for (uint32_t place = 0; place < depth; place++) shaky = shaky || state->line.changes[place].blocker != 0;
    return shaky ? LANDBLAME_MOST_REDS : LANDBLAME_FEWEST_REDS;
}

static void ask_question(const landsim *sim, red_check *red) {
    landworld_stack stack = landsim_stack(&sim->state.line, red->depth);
    uint64_t before = 0;
    red->asked.machines = sim->world->plan->config.machines;
    red->asked.needed_reds = needed_reds(&sim->state, red->depth, red->check);
    for (stack.count = 0; stack.count <= red->depth; stack.count++) {
        uint64_t tree = landworld_key(sim->world, &stack, red->check);
        if (stack.count > 0 && tree == before) continue;
        before = tree;
        red->depths[red->asked.count] = stack.count;
        red->asked.steps[red->asked.count] = landsim_seen(sim, &stack, red->check);
        red->asked.count++;
    }
}

static landworld_stack tree_of(const landsim *sim, const red_check *red, const landblame_answer *answer) {
    landworld_stack stack = landsim_stack(&sim->state.line, red->depths[answer->step]);
    if (answer->kind != LANDBLAME_RUN_ALONE) return stack;
    return (landworld_stack){.changes = {stack.changes[stack.count - 1u]}, .count = 1};
}

static bool is_usable(const red_check *red, const landblame_answer *answer) {
    static const uint32_t least_steps[] = {[LANDBLAME_RUN_ALONE] = 1, [LANDBLAME_CHANGE] = 1, [LANDBLAME_TOGETHER] = 2, [LANDBLAME_MAIN] = 0};
    if (answer->kind == LANDBLAME_NO_QUESTION || answer->kind > LANDBLAME_MAIN) return false;
    return answer->step < red->asked.count && answer->step >= least_steps[answer->kind];
}

static bool blame(landsim *sim, red_check *red, landblame_answer *answer) {
    *answer = sim->setup->blame(&red->asked);
    if (is_usable(red, answer) && answer->kind == LANDBLAME_RUN_ALONE) {
        const landworld_stack one = tree_of(sim, red, answer);
        red->asked.alone_step = answer->step;
        red->asked.alone = landsim_seen(sim, &one, red->check);
        *answer = sim->setup->blame(&red->asked);
    }
    if (!is_usable(red, answer)) sim->stuck = true;
    return !sim->stuck;
}

static bool is_between_repairs(const landline *line, const red_check *red, const landblame_answer *answer) {
    return answer->kind == LANDBLAME_TOGETHER && line->mark_count > 0 && line->changes[red->depths[answer->step] - 1u].repair != 0;
}

static void put_verdict(landsim *sim) {
    const landline_fact *fact = &sim->next.fact;
    const uint32_t records = sim->records;
    const bool may_act = landsim_put(sim);
    if (fact->kind != LANDLINE_LEFT || sim->records == records) return;
    uint16_t change = 0;
    if (!core_narrow_u16(fact->change, &change) || !landscore_sent_back(sim->score, sim->world, change)) sim->stuck = true;
    if (may_act && !landworld_send_back(sim->world, fact->change)) sim->stuck = true;
}

static void do_answer(landsim *sim, const red_check *red, const landblame_answer *answer) {
    static const landline_kind facts[] = {[LANDBLAME_CHANGE] = LANDLINE_LEFT, [LANDBLAME_TOGETHER] = LANDLINE_HELD,
                                          [LANDBLAME_UNSTEADY] = LANDLINE_RED_CLEARED, [LANDBLAME_MAIN] = LANDLINE_MAIN_RED};
    const landworld_stack tree = tree_of(sim, red, answer);
    const landline_change *changes = sim->state.line.changes;
    landline_fact *fact = &sim->next.fact;
    if (facts[answer->kind] == LANDLINE_NO_FACT) {
        landsim_ask_run(sim, &tree, red->check, answer->other_machine ? LANDSIM_OTHER_MACHINE : LANDSIM_ANY_MACHINE);
        return;
    }
    sim->next = (landsim_record){.kind = LANDSIM_FACT, .fact = {.kind = facts[answer->kind], .check = red->check, .build = red->build}};
    fact->time_s = sim->world->now_s;
    fact->why = LANDLINE_SENT_BACK;
    fact->seat = tree.count == 0 ? 0 : changes[tree.count - 1u].seat;
    fact->change = tree.count == 0 ? 0 : tree.changes[tree.count - 1u];
    fact->other_seat = tree.count == 0 ? 0 : changes[tree.count - 1u].blocker;
    if (fact->kind == LANDLINE_HELD) fact->other_seat = changes[red->depths[answer->step - 1u] - 1u].seat;
    put_verdict(sim);
}

static bool is_marked(const landline *line, uint32_t check) {
    for (uint32_t index = 0; index < line->mark_count; index++) {
        if (line->marks[index].check == check) return true;
    }
    return false;
}

static void ask_whose_fault(landsim *sim, uint32_t depth, uint32_t check, uint32_t build) {
    red_check red = {.check = check, .depth = depth, .build = build};
    landblame_answer answer;
    ask_question(sim, &red);
    if (!blame(sim, &red, &answer)) return;
    sim->is_judged[check] = !is_between_repairs(&sim->state.line, &red, &answer);
    if (sim->is_judged[check]) do_answer(sim, &red, &answer);
    else landsim_look_at_repairs(sim, depth, check, build);
}

static void judge_build(landsim *sim, const landline_build *build, uint32_t depth) {
    const uint32_t records = sim->records;
    for (uint32_t index = 0; index < build->reds && index < LANDLINE_NAMED_REDS && sim->records == records; index++) {
        const uint32_t check = build->named_reds[index];
        if ((build->cleared >> index & 1u) != 0 || sim->is_judged[check]) continue;
        if (is_marked(&sim->state.line, check)) {
            landsim_look_at_repairs(sim, depth, check, build->number);
            continue;
        }
        ask_whose_fault(sim, depth, check, build->number);
    }
}

void landsim_judge(landsim *sim) {
    const landline *line = &sim->state.line;
    const uint32_t records = sim->records;
    memset(sim->is_judged, 0, sizeof sim->is_judged);
    for (uint32_t depth = 1; depth <= LANDWORLD_STACK && depth <= landline_waiting(line); depth++) {
        for (uint32_t index = 0; index < LANDLINE_BUILDS && sim->records == records; index++) {
            const landline_build *build = &line->builds[index];
            if (build->number != 0 && build->digest == landline_digest(line, depth)) judge_build(sim, build, depth);
        }
    }
}
