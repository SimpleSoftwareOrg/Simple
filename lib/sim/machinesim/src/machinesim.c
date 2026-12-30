#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/machinesim/machinesim.h"
#include "lib/sim/testfit/testfit.h"

static const uint64_t BEGIN_SPAN_MS = 0x100000000u;

enum { SECOND_MS = 1000 };

static bool die_at(machinesim *machine, uint64_t file_step) {
    return simfs_fault(&machine->disk, &(simfs_fault_t){SIMFS_FAULT_DIE, file_step});
}

static void boot(machinesim *machine) {
    ports_wall_time_t wall = {0};
    testfit_sure(simclock_wall_now(&machine->clock, &wall) == PORTS_WALL_OK);
    simclock_init(&machine->clock, machine->begin_ms);
    simclock_wall_set(&machine->clock, wall.sec, wall.ms);
    machine->boot = simrng_u64(&machine->random);
    machine->stalled_until_ms = 0;
    machine->crashed = false;
}

bool machinesim_init(machinesim *machine, const machinesim_setup *setup) {
    memset(machine, 0, sizeof *machine);
    if (!simfs_init(&machine->disk, (simfs_storage){setup->storage, setup->storage_bytes}, setup->files, setup->content_bytes)) {
        return false;
    }
    machine->profile = *setup->profile;
    machine->random = *setup->random;
    machine->world_ms = setup->world_ms;
    machine->begin_ms = 1u + simrng_u64(&machine->random) % BEGIN_SPAN_MS;
    simclock_wall_set(&machine->clock, setup->wall_sec, 0);
    boot(machine);
    return true;
}

void machinesim_advance(machinesim *machine, uint64_t world_ms) {
    if (world_ms > machine->world_ms) {
        simclock_advance(&machine->clock, world_ms - machine->world_ms);
        machine->world_ms = world_ms;
    }
}

void machinesim_wall_jump(machinesim *machine, int64_t by_ms) {
    simclock_t jumped = machine->clock;
    ports_wall_time_t wall = {0};
    int64_t seconds = by_ms / SECOND_MS;
    int64_t rest_ms = by_ms % SECOND_MS;
    if (rest_ms < 0) {
        seconds--;
        rest_ms += SECOND_MS;
    }
    testfit_sure(simclock_wall_now(&jumped, &wall) == PORTS_WALL_OK);
    simclock_wall_set(&jumped, wall.sec + seconds, wall.ms);
    simclock_advance(&jumped, (uint64_t)rest_ms);
    testfit_sure(simclock_wall_now(&jumped, &wall) == PORTS_WALL_OK);
    simclock_wall_set(&machine->clock, wall.sec, wall.ms);
}

void machinesim_stall(machinesim *machine, uint64_t until_world_ms) {
    if (until_world_ms > machine->stalled_until_ms) {
        machine->stalled_until_ms = until_world_ms;
    }
}

bool machinesim_crash(machinesim *machine) {
    if (!machinesim_crash_at(machine, 1)) {
        return false;
    }
    machine->crashed = true;
    return true;
}

bool machinesim_crash_at(machinesim *machine, uint64_t file_step) {
    return machinesim_is_up(machine) && die_at(machine, file_step);
}

bool machinesim_start(machinesim *machine) {
    if (machinesim_is_up(machine) || !simfs_revive(&machine->disk)) {
        return false;
    }
    boot(machine);
    return true;
}

bool machinesim_is_up(machinesim *machine) {
    uint64_t free_bytes = 0;
    return !machine->crashed && simfs_free_bytes(&machine->disk, &free_bytes) == PORTS_KFS_OK;
}

bool machinesim_runs(machinesim *machine) {
    return machinesim_is_up(machine) && machine->world_ms >= machine->stalled_until_ms;
}
