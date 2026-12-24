#include <string.h>

#include "lib/sim/landsim/src/landsim_internal.h"

typedef struct red_check {
    uint32_t check;
    uint32_t depths[LANDBLAME_STEPS];
    landblame_question asked;
} red_check;

landblame_seen landsim_seen(const landsim *sim, const landworld_stack *stack, uint32_t check) {
    const landbook_key key = {landworld_key(sim->world, stack, check), check};
    const landbook_seen seen = landbook_look(sim->state.book, LANDSIM_ROWS, &key);
    return (landblame_seen){.reds = seen.reds & UINT8_MAX, .red_machines = seen.red_machines & UINT8_MAX, .green = seen.green};
}

static uint32_t needed_reds(const landsim_state *state, uint32_t depth, uint32_t check) {
    bool shaky = landbook_unsteady(state->book, LANDSIM_ROWS, check);
    for (uint32_t place = 0; place < depth; place++) shaky = shaky || state->line.changes[place].blocker != 0;
    return shaky ? LANDBLAME_MOST_REDS : LANDBLAME_FEWEST_REDS;
}

static void ask_question(const landsim *sim, uint32_t depth, red_check *red) {
    landworld_stack stack = landsim_stack(&sim->state.line, depth);
    uint64_t before = 0;
    red->asked.machines = sim->world->plan->config.machines;
    red->asked.needed_reds = needed_reds(&sim->state, depth, red->check);
    for (stack.count = 0; stack.count <= depth; stack.count++) {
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

static void do_answer(landsim *sim, const red_check *red, const landblame_answer *answer, uint32_t build) {
    static const landline_kind facts[] = {[LANDBLAME_CHANGE] = LANDLINE_LEFT, [LANDBLAME_TOGETHER] = LANDLINE_HELD,
                                          [LANDBLAME_UNSTEADY] = LANDLINE_RED_CLEARED, [LANDBLAME_MAIN] = LANDLINE_MAIN_RED};
    const landworld_stack tree = tree_of(sim, red, answer);
    const landline_change *changes = sim->state.line.changes;
    landline_fact *fact = &sim->next.fact;
    if (facts[answer->kind] == LANDLINE_NO_FACT) {
        landsim_ask_run(sim, &tree, red->check, answer->other_machine ? LANDSIM_OTHER_MACHINE : LANDSIM_ANY_MACHINE);
        return;
    }
    sim->next = (landsim_record){.kind = LANDSIM_FACT, .fact = {.kind = facts[answer->kind], .check = red->check, .build = build}};
    fact->time_s = sim->world->now_s;
    fact->why = LANDLINE_SENT_BACK;
    fact->seat = tree.count == 0 ? 0 : changes[tree.count - 1u].seat;
    fact->other_seat = tree.count == 0 ? 0 : changes[tree.count - 1u].blocker;
    if (fact->kind == LANDLINE_HELD) fact->other_seat = changes[red->depths[answer->step - 1u] - 1u].seat;
    if (!landsim_put(sim) || fact->kind != LANDLINE_LEFT) return;
    landscore_sent_back(sim->score, sim->world, tree.changes[tree.count - 1u]);
    landworld_send_back(sim->world, tree.changes[tree.count - 1u]);
}

static bool is_marked(const landline *line, uint32_t check) {
    for (uint32_t index = 0; index < line->mark_count; index++) {
        if (line->marks[index].check == check) return true;
    }
    return false;
}

static bool is_all_repairs(const landline *line, uint32_t depth) {
    if (line->changes[depth - 1u].repair == 0) return false;
    return depth == LANDLINE_REPAIR_STACK || depth == landline_waiting(line) || line->changes[depth].repair == 0;
}

static void look_at_repairs(landsim *sim, uint32_t depth, uint32_t check, uint32_t build) {
    const landworld_stack stack = landsim_stack(&sim->state.line, depth);
    const landline_fact fact = {.kind = LANDLINE_RED_CLEARED, .check = check, .build = build};
    if (!is_all_repairs(&sim->state.line, depth)) return;
    if (landsim_seen(sim, &stack, check).green) landsim_put_fact(sim, &fact);
    else if (sim->state.repairs_looked_s[check] + LANDSIM_LOOK_S <= sim->world->now_s) landsim_ask_run(sim, &stack, check, LANDSIM_LOOK_AT_REPAIRS);
}

static void ask_whose_fault(landsim *sim, uint32_t depth, uint32_t check, uint32_t build) {
    red_check red = {.check = check};
    landblame_answer answer;
    ask_question(sim, depth, &red);
    if (blame(sim, &red, &answer)) do_answer(sim, &red, &answer, build);
}

static void judge_build(landsim *sim, const landline_build *build, uint32_t depth) {
    const uint32_t records = sim->records;
    for (uint32_t index = 0; index < build->reds && index < LANDLINE_NAMED_REDS && sim->records == records; index++) {
        const uint32_t check = build->named_reds[index];
        if ((build->cleared >> index & 1u) != 0 || sim->is_judged[check]) continue;
        if (is_marked(&sim->state.line, check)) {
            look_at_repairs(sim, depth, check, build->number);
            continue;
        }
        sim->is_judged[check] = true;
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
