#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/fleetsim/src/fleetsim_internal.h"
#include "lib/sim/testfit/testfit.h"

static bool counts_for(const fleetsim_row *row, uint16_t host, fleetsim_writer writer) {
    const bool crash = row->fault.kind == FLEETSIM_MACHINE_CRASH;
    const bool kill = row->fault.kind == FLEETSIM_PROCESS_KILL;
    return row->phase == FLEETSIM_ACTS && row->fault.host == host && row->steps_left != 0 &&
           ((crash && writer != FLEETSIM_NOBODY) || (kill && writer == FLEETSIM_PROGRAM));
}

static bool strikes(const fleetsim_row *row) {
    const bool stops = row->fault.kind == FLEETSIM_PROCESS_KILL || row->fault.kind == FLEETSIM_MACHINE_CRASH;
    return stops && row->phase == FLEETSIM_ACTS && row->steps_left == 0 && !row->struck;
}

static void count_steps(fleetsim_script *script, uint16_t host, uint64_t steps) {
    for (uint32_t index = 0; index < script->count; index++) {
        fleetsim_row *row = &script->rows[index];
        if (counts_for(row, host, script->writer)) row->steps_left -= steps < row->steps_left ? steps : row->steps_left;
    }
}

static uint64_t steps_to_the_next(const fleetsim_script *script, uint16_t host) {
    uint64_t least = UINT64_MAX;
    for (uint32_t index = 0; index < script->count; index++) {
        const fleetsim_row *row = &script->rows[index];
        if (counts_for(row, host, script->writer) && row->steps_left < least) least = row->steps_left;
    }
    return least;
}

void fleetsim_now_writes(fleetsim *fleet, uint16_t host, fleetsim_writer writer) {
    fleetsim_script *script = &fleet->script;
    simfs_t *disk = &fleet->machines[host].disk;
    uint64_t steps;
    count_steps(script, host, simfs_steps(disk) - script->steps_before);
    if (script->armed && machinesim_is_up(&fleet->machines[host])) testfit_sure(simfs_fault(disk, &(simfs_fault_t){.kind = SIMFS_FAULT_NONE}));
    script->steps_before = simfs_steps(disk);
    script->writer = writer;
    steps = steps_to_the_next(script, host);
    script->armed = steps != UINT64_MAX && simfs_fault(disk, &(simfs_fault_t){SIMFS_FAULT_DIE, steps});
}

fleetsim_writer fleetsim_writes(fleetsim *fleet, uint16_t host, fleetsim_writer writer) {
    const fleetsim_writer before = fleet->script.writer;
    fleetsim_now_writes(fleet, host, writer);
    return before;
}

bool fleetsim_is_hit(fleetsim *fleet, uint16_t host) {
    const fleetsim_script *script = &fleet->script;
    bool hit = false;
    fleetsim_now_writes(fleet, host, script->writer);
    for (uint32_t index = 0; index < script->count; index++) {
        hit = hit || (script->rows[index].fault.host == host && strikes(&script->rows[index]));
    }
    return hit;
}

static void end_stalls(fleetsim *fleet, uint16_t host) {
    for (uint32_t index = 0; index < fleet->script.count; index++) {
        fleetsim_row *row = &fleet->script.rows[index];
        const bool stall = row->phase == FLEETSIM_ACTS && row->fault.kind == FLEETSIM_MACHINE_STALL;
        if (stall && row->fault.host == host && row->fault.at_ms < fleet->world_ms) row->phase = FLEETSIM_OVER;
    }
}

static void stop_host(fleetsim *fleet, const fleetsim_fault *fault) {
    machinesim *machine = &fleet->machines[fault->host];
    if (fault->amount != 0) testfit_sure(simfs_revive(&machine->disk));
    fleetsim_kill(fleet, fault->host);
    if (fault->kind != FLEETSIM_MACHINE_CRASH) return;
    boxsim_crash(&fleet->nodes[fault->host].boxes);
    testfit_sure(machinesim_crash(machine));
    end_stalls(fleet, fault->host);
}

void fleetsim_strike(fleetsim *fleet) {
    fleetsim_script *script = &fleet->script;
    for (uint32_t index = 0; index < script->count; index++) {
        fleetsim_row *row = &script->rows[index];
        if (!strikes(row)) continue;
        row->struck = true;
        script->down[row->fault.host] = true;
        fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_FAULTED, .host = row->fault.host, .number = row->fault.kind});
        stop_host(fleet, &row->fault);
    }
}

void fleetsim_enter(fleetsim *fleet, uint16_t host) {
    fleetsim_now_writes(fleet, host, FLEETSIM_PROGRAM);
}

void fleetsim_leave(fleetsim *fleet, uint16_t host) {
    fleetsim_now_writes(fleet, host, FLEETSIM_NOBODY);
    fleetsim_strike(fleet);
}
