#ifndef LIB_SIM_MACHINESIM_MACHINESIM_H
#define LIB_SIM_MACHINESIM_MACHINESIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum { MACHINESIM_PROFILES = 3 };

typedef struct machinesim_profile {
    const char *name;
    uint64_t cores_milli;
    uint64_t speed_permille;
    uint64_t memory_bytes;
    uint64_t disk_bytes;
    uint64_t disk_ops;
    uint64_t network_bytes;
} machinesim_profile;

typedef struct machinesim_setup {
    const machinesim_profile *profile;
    const simrng_t *random;
    void *storage;
    size_t storage_bytes;
    size_t content_bytes;
    uint32_t files;
    uint64_t world_ms;
    int64_t wall_sec;
} machinesim_setup;

typedef struct machinesim {
    machinesim_profile profile;
    simclock_t clock;
    simfs_t disk;
    simrng_t random;
    uint64_t world_ms;
    uint64_t begin_ms;
    uint64_t stalled_until_ms;
    uint64_t boot;
    bool crashed;
} machinesim;

extern const machinesim_profile machinesim_profiles[MACHINESIM_PROFILES];

__attribute__((warn_unused_result)) machinesim_profile machinesim_vary(const machinesim_profile *shape, simrng_t *random);

__attribute__((warn_unused_result)) bool machinesim_init(machinesim *machine, const machinesim_setup *setup);
void machinesim_advance(machinesim *machine, uint64_t world_ms);
void machinesim_wall_jump(machinesim *machine, int64_t by_ms);
void machinesim_stall(machinesim *machine, uint64_t until_world_ms);
__attribute__((warn_unused_result)) bool machinesim_crash(machinesim *machine);
__attribute__((warn_unused_result)) bool machinesim_crash_at(machinesim *machine, uint64_t file_step);
__attribute__((warn_unused_result)) bool machinesim_start(machinesim *machine);
__attribute__((warn_unused_result)) bool machinesim_is_up(machinesim *machine);
__attribute__((warn_unused_result)) bool machinesim_runs(machinesim *machine);

#endif
