#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/fleetsim/src/fleetsim_internal.h"
#include "lib/sim/testfit/testfit.h"

typedef struct fault_range {
    int32_t amount_least;
    int32_t amount_most;
    uint32_t lasts_least_ms;
    uint32_t lasts_most_ms;
} fault_range;

static const fault_range ranges[FLEETSIM_FAULT_KINDS] = {
    [FLEETSIM_LINK_CUT] = {0, 0, 1, UINT32_MAX},
    [FLEETSIM_LINK_LOSS] = {1, NETSIM_MILLION, 1, UINT32_MAX},
    [FLEETSIM_LINK_DOUBLING] = {1, NETSIM_MILLION, 1, UINT32_MAX},
    [FLEETSIM_LINK_DELAY] = {1, FLEETSIM_DELAY_MOST_MS, 1, UINT32_MAX},
    [FLEETSIM_LINK_STALL] = {0, 0, 1, UINT32_MAX},
    [FLEETSIM_PROCESS_KILL] = {0, FLEETSIM_STEPS_MOST, 1, UINT32_MAX},
    [FLEETSIM_MACHINE_CRASH] = {0, FLEETSIM_STEPS_MOST, 1, UINT32_MAX},
    [FLEETSIM_MACHINE_STALL] = {0, 0, FLEETSIM_STALL_LEAST_MS, FLEETSIM_STALL_MOST_MS},
    [FLEETSIM_WALL_JUMP] = {-INT32_MAX, INT32_MAX, 0, 0},
};

static bool is_link(const fleetsim_fault *fault) {
    return fault->kind <= FLEETSIM_LINK_STALL;
}

static bool is_fault(const fleetsim_setup *setup, const fleetsim_fault *fault) {
    const fault_range *range;
    if (fault->kind < FLEETSIM_LINK_CUT || fault->kind >= FLEETSIM_FAULT_KINDS || fault->host >= setup->hosts) return false;
    if (is_link(fault) && (fault->other >= setup->hosts || (fault->host == FLEETSIM_HEAD) == (fault->other == FLEETSIM_HEAD))) return false;
    range = &ranges[fault->kind];
    return fault->amount >= range->amount_least && fault->amount <= range->amount_most && fault->lasts_ms >= range->lasts_least_ms &&
           fault->lasts_ms <= range->lasts_most_ms;
}

bool fleetsim_faults_init(fleetsim *fleet) {
    const fleetsim_setup *setup = &fleet->setup;
    if (setup->fault_count > FLEETSIM_FAULTS) return false;
    for (uint32_t index = 0; index < setup->fault_count; index++) {
        if (!is_fault(setup, &setup->faults[index])) return false;
        fleet->script.rows[index].fault = setup->faults[index];
    }
    fleet->script.count = setup->fault_count;
    return true;
}

static uint32_t larger(uint32_t figure, int32_t amount) {
    return (uint32_t)amount > figure ? (uint32_t)amount : figure;
}

static void worsen(netsim_link *link, const fleetsim_fault *fault, uint32_t most_ms) {
    if (fault->kind == FLEETSIM_LINK_CUT) link->cut = true;
    if (fault->kind == FLEETSIM_LINK_STALL) link->stalled = true;
    if (fault->kind == FLEETSIM_LINK_LOSS) link->lost_ppm = larger(link->lost_ppm, fault->amount);
    if (fault->kind == FLEETSIM_LINK_DOUBLING) link->doubled_ppm = larger(link->doubled_ppm, fault->amount);
    if (fault->kind == FLEETSIM_LINK_DELAY) {
        link->most_ms = most_ms + larger(link->most_ms - most_ms, fault->amount);
        link->ordered = false;
    }
}

static void forget_delays(fleetsim *fleet, const fleetsim_fault *changed) {
    netsim_way *way = &fleet->net.ways[changed->host][changed->other];
    const uint64_t usual_ms = fleet->world_ms + fleet->setup.link.most_ms;
    if (way->last_due_ms > usual_ms) way->last_due_ms = usual_ms;
}

static void set_link(fleetsim *fleet, const fleetsim_fault *changed) {
    netsim_link link = fleet->setup.link;
    for (uint32_t index = 0; index < fleet->script.count; index++) {
        const fleetsim_row *row = &fleet->script.rows[index];
        const bool same_way = row->fault.host == changed->host && row->fault.other == changed->other;
        if (row->phase == FLEETSIM_ACTS && is_link(&row->fault) && same_way) worsen(&link, &row->fault, fleet->setup.link.most_ms);
    }
    testfit_sure(netsim_link_set(&fleet->net, (netsim_path){changed->host, changed->other}, &link, fleet->world_ms));
    forget_delays(fleet, changed);
}

static uint64_t end_ms(const fleetsim_row *row) {
    return (uint64_t)row->fault.at_ms + row->fault.lasts_ms;
}

static void begin(fleetsim *fleet, fleetsim_row *row) {
    const fleetsim_fault *fault = &row->fault;
    row->phase = fault->kind == FLEETSIM_WALL_JUMP ? FLEETSIM_OVER : FLEETSIM_ACTS;
    if (fault->kind == FLEETSIM_PROCESS_KILL || fault->kind == FLEETSIM_MACHINE_CRASH) {
        row->steps_left = (uint32_t)fault->amount;
        return;
    }
    fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_FAULTED, .host = fault->host, .number = fault->kind});
    if (fault->kind == FLEETSIM_WALL_JUMP) machinesim_wall_jump(&fleet->machines[fault->host], fault->amount);
}

static bool is_held(const fleetsim_script *script, uint16_t host) {
    bool held = false;
    for (uint32_t index = 0; index < script->count; index++) {
        const fleetsim_row *row = &script->rows[index];
        held = held || (row->struck && row->phase == FLEETSIM_ACTS && row->fault.host == host);
    }
    return held;
}

static void stall(fleetsim *fleet, uint16_t host) {
    for (uint32_t index = 0; index < fleet->script.count; index++) {
        const fleetsim_row *row = &fleet->script.rows[index];
        const bool acts = row->phase == FLEETSIM_ACTS && row->fault.kind == FLEETSIM_MACHINE_STALL;
        if (acts && row->fault.host == host) machinesim_stall(&fleet->machines[host], end_ms(row));
    }
}

static void bring_up(fleetsim *fleet, uint16_t host) {
    const bool returns = fleet->script.down[host] && !is_held(&fleet->script, host);
    if (returns && !machinesim_is_up(&fleet->machines[host])) testfit_sure(machinesim_start(&fleet->machines[host]));
    stall(fleet, host);
    if (!returns || !machinesim_runs(&fleet->machines[host])) return;
    fleet->script.down[host] = false;
    if (!fleetsim_start(fleet, host)) return;
}

uint64_t fleetsim_faults_due(const fleetsim *fleet) {
    uint64_t next_ms = NETSIM_NEVER;
    for (uint32_t index = 0; index < fleet->script.count; index++) {
        const fleetsim_row *row = &fleet->script.rows[index];
        const uint64_t due_ms = row->phase == FLEETSIM_WAITS ? row->fault.at_ms : end_ms(row);
        if (row->phase != FLEETSIM_OVER && due_ms < next_ms) next_ms = due_ms;
    }
    return next_ms;
}

static bool change_phase(fleetsim *fleet, fleetsim_row *row) {
    const bool ends = row->phase == FLEETSIM_ACTS && end_ms(row) <= fleet->world_ms;
    const bool begins = row->phase == FLEETSIM_WAITS && row->fault.at_ms <= fleet->world_ms;
    if (ends) row->phase = FLEETSIM_OVER;
    if (begins) begin(fleet, row);
    return ends || begins;
}

void fleetsim_faults_turn(fleetsim *fleet) {
    bool changed[FLEETSIM_FAULTS] = {false};
    for (uint32_t index = 0; index < fleet->script.count; index++) changed[index] = change_phase(fleet, &fleet->script.rows[index]);
    for (uint32_t index = 0; index < fleet->script.count; index++) {
        const fleetsim_fault *fault = &fleet->script.rows[index].fault;
        if (changed[index] && is_link(fault)) set_link(fleet, fault);
    }
    fleetsim_strike(fleet);
    for (uint16_t host = 0; host < fleet->setup.hosts; host++) bring_up(fleet, host);
}
