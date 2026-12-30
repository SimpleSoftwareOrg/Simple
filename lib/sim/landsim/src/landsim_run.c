#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/landsim/src/landsim_internal.h"
#include "rt/require.h"

enum { ROOM_FOR_REPAIRS = LANDLINE_REPAIR_STACK };

static bool stops_at(const landsim *sim, uint32_t record, landsim_moment moment) {
    const landsim_stop *stop = &sim->setup->stop;
    return sim->stops == 0 && stop->record == record && stop->moment == moment;
}

void landsim_note(landsim *sim) {
    const bool is_before = stops_at(sim, sim->records + 1u, LANDSIM_BEFORE_THE_RECORD);
    if (sim->records == sim->setup->capacity) sim->stuck = true;
    sim->may_act = false;
    if (sim->stuck || sim->stopped) return;
    if (is_before) landsim_keep_lost(sim);
    sim->next.time_s = sim->world->now_s;
    sim->setup->log[sim->records] = sim->next;
    if (!landsim_fold(&sim->state, &sim->next)) return;
    sim->stopped = is_before;
    if (is_before) return;
    sim->records++;
    sim->stopped = stops_at(sim, sim->records, LANDSIM_BEFORE_THE_ACTION) || stops_at(sim, sim->records, LANDSIM_AFTER_THE_ACTION);
    sim->may_act = !stops_at(sim, sim->records, LANDSIM_BEFORE_THE_ACTION);
}

bool landsim_put(landsim *sim) {
    landsim_note(sim);
    return sim->may_act;
}

void landsim_note_fact(landsim *sim, const landline_fact *fact) {
    sim->next = (landsim_record){.kind = LANDSIM_FACT, .fact = *fact};
    landsim_note(sim);
}

bool landsim_put_fact(landsim *sim, const landline_fact *fact) {
    landsim_note_fact(sim, fact);
    return sim->may_act;
}

landworld_stack landsim_stack(const landline *line, uint32_t depth) {
    landworld_stack stack = {.count = depth < LANDWORLD_STACK ? depth : LANDWORLD_STACK};
    for (uint32_t place = 0; place < stack.count; place++) {
        uint16_t change = 0;
        rigor_require(line->changes[place].change < LANDWORLD_ROWS && core_narrow_u16(line->changes[place].change, &change));
        stack.changes[place] = change;
    }
    return stack;
}

static bool is_open(const landsim *sim, uint32_t count, uint32_t change) {
    for (uint32_t index = 0; index < count; index++) {
        if (sim->open[index] == change) return true;
    }
    return false;
}

static bool is_held_repair(const landline *line, uint32_t index) {
    return line->mark_count > 0 && index >= landline_waiting(line) && line->changes[index].repair != 0;
}

static void follow_changes(landsim *sim) {
    const landline *line = &sim->state.line;
    const uint32_t count = landworld_open(sim->world, sim->open, LANDWORLD_ROWS);
    rigor_require(count <= LANDWORLD_ROWS);
    for (uint32_t index = 0; index < line->count;) {
        const landline_fact fact = {.kind = LANDLINE_LEFT, .seat = line->changes[index].seat, .why = LANDLINE_WITHDRAWN};
        const bool stays = is_open(sim, count, line->changes[index].change) && !is_held_repair(line, index);
        if (stays || !landsim_put_fact(sim, &fact)) index++;
        else index = 0;
    }
    for (uint32_t index = 0; index < count; index++) {
        landline_fact fact = {.kind = LANDLINE_JOINED, .seat = line->newest_seat + 1u, .change = sim->open[index]};
        fact.repair = sim->world->plan->changes[fact.change].repair;
        if (fact.repair || line->count + ROOM_FOR_REPAIRS < LANDLINE_CHANGES) landsim_note_fact(sim, &fact);
    }
}

static void land(landsim *sim) {
    const landline *line = &sim->state.line;
    const uint32_t depth = sim->setup->may_land(line).depth;
    const landline_fact fact = {.kind = LANDLINE_LANDING, .digest = landline_digest(line, depth)};
    if (depth > 0 && landsim_put_fact(sim, &fact)) landsim_finish_landing(sim);
}

static void look_at_main(landsim *sim) {
    const landworld_stack nothing = {.count = 0};
    const landline *line = &sim->state.line;
    for (uint32_t index = 0; index < line->mark_count; index++) {
        const landline_fact fact = {.kind = LANDLINE_MAIN_GREEN, .check = line->marks[index].check};
        bool is_due = sim->state.looked_s[fact.check] + LANDSIM_LOOK_S <= sim->world->now_s;
        if (landsim_seen(sim, &nothing, fact.check).green) landsim_note_fact(sim, &fact);
        else if (is_due) landsim_ask_run(sim, &nothing, fact.check, LANDSIM_ANY_MACHINE);
    }
}

static bool is_all_repairs(const landline *line, uint32_t depth) {
    if (line->changes[depth - 1u].repair == 0) return false;
    return depth == LANDLINE_REPAIR_STACK || depth == landline_waiting(line) || line->changes[depth].repair == 0;
}

void landsim_look_at_repairs(landsim *sim, uint32_t depth, uint32_t check, uint32_t build) {
    const landworld_stack stack = landsim_stack(&sim->state.line, depth);
    const landline_fact fact = {.kind = LANDLINE_RED_CLEARED, .check = check, .build = build};
    if (!is_all_repairs(&sim->state.line, depth)) return;
    if (landsim_seen(sim, &stack, check).green) landsim_note_fact(sim, &fact);
    else if (sim->state.repairs_looked_s[check] + LANDSIM_LOOK_S <= sim->world->now_s) landsim_ask_run(sim, &stack, check, LANDSIM_LOOK_AT_REPAIRS);
}

static void do_all_now(landsim *sim) {
    uint32_t records;
    do {
        records = sim->records;
        landsim_take_answers(sim);
        landsim_end_late_jobs(sim);
        landsim_follow_main(sim);
        follow_changes(sim);
        land(sim);
        look_at_main(sim);
        if (sim->records == records) landsim_judge(sim);
        if (sim->records == records) landsim_start_build(sim);
    } while (sim->records != records && !sim->stuck && !sim->stopped);
}

static void take_earlier(const landsim *sim, uint32_t *next_s, uint32_t time_s) {
    if (time_s > sim->world->now_s && time_s < *next_s) *next_s = time_s;
}

static void take_next_answer(const landsim *sim, uint32_t *next_s) {
    for (uint32_t index = 0; index < LANDSIM_JOBS; index++) {
        if (sim->jobs[index].times > 0) take_earlier(sim, next_s, sim->jobs[index].comes_s);
    }
}

static uint32_t next_time(const landsim *sim) {
    const landworld_plan *plan = sim->world->plan;
    const landline *line = &sim->state.line;
    uint32_t next_s = sim->setup->ends_s;
    for (uint32_t change = 0; change < plan->config.changes + plan->added; change++) {
        take_earlier(sim, &next_s, plan->changes[change].arrives_s);
        take_earlier(sim, &next_s, plan->changes[change].leaves_s);
    }
    for (uint32_t machine = 0; machine < LANDWORLD_MACHINES; machine++) {
        take_earlier(sim, &next_s, sim->state.began_s[machine] + LANDSIM_VOID_S);
        take_earlier(sim, &next_s, sim->state.began_s[machine] + LANDRULE_VOID_S);
        take_earlier(sim, &next_s, sim->state.machines[machine].rests_until_s);
    }
    take_next_answer(sim, &next_s);
    for (uint32_t check = 0; check < plan->config.checks && line->mark_count > 0; check++) {
        take_earlier(sim, &next_s, sim->state.looked_s[check] + LANDSIM_LOOK_S);
        take_earlier(sim, &next_s, sim->state.repairs_looked_s[check] + LANDSIM_LOOK_S);
    }
    return next_s;
}

bool landsim_run(landsim *sim, landworld *world, const landsim_setup *setup, landscore *score) {
    memset(sim, 0, sizeof *sim);
    memset(score, 0, sizeof *score);
    sim->setup = setup;
    sim->world = world;
    sim->score = score;
    do_all_now(sim);
    while (!sim->stuck && (sim->stopped || world->now_s < setup->ends_s)) {
        if (sim->stopped) landsim_start_again(sim);
        else sim->stuck = !landworld_advance(world, next_time(sim));
        do_all_now(sim);
    }
    landscore_end(score, world);
    return !sim->stuck;
}
