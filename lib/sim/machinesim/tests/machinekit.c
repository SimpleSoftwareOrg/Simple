#include "lib/sim/machinesim/tests/machinekit.h"

#include <stddef.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/sim/testfit/testfit.h"

enum { FILES = 4, FILE_MODE = 0600 };

bool machinekit_open(machinekit *kit, uint64_t seed) {
    simrng_t random;
    simrng_seed(&random, seed);
    return machinesim_init(&kit->machine, &(machinesim_setup){.profile = &machinesim_profiles[0],
                                                              .random = &random,
                                                              .storage = kit->store,
                                                              .storage_bytes = sizeof kit->store,
                                                              .content_bytes = MACHINEKIT_CONTENT,
                                                              .files = FILES,
                                                              .world_ms = MACHINEKIT_WORLD_MS,
                                                              .wall_sec = MACHINEKIT_WALL_SEC});
}

uint64_t machinekit_mono(machinekit *kit) {
    const ports_clock_t clock = simclock_port(&kit->machine.clock);
    return clock.ops->now_ms(clock.ctx);
}

ports_wall_time_t machinekit_wall(machinekit *kit) {
    ports_wall_time_t wall = {0};
    testfit_sure(simclock_wall_now(&kit->machine.clock, &wall) == PORTS_WALL_OK);
    return wall;
}

ports_kfs_err_t machinekit_replace(machinekit *kit, const char *name, const char *text) {
    const ports_kfs_t disk = simfs_port(&kit->machine.disk);
    return disk.ops->replace(disk.ctx, core_str_from_cstr(name), (ports_bytes_t){text, strlen(text)}, FILE_MODE);
}

ports_kfs_err_t machinekit_append(machinekit *kit, const char *name, const char *text) {
    return simfs_append_sync(&kit->machine.disk, core_str_from_cstr(name), text, strlen(text));
}

bool machinekit_holds(machinekit *kit, const char *name, const char *text) {
    size_t bytes = 0;
    const simfs_read read = {kit->content, sizeof kit->content, &bytes};
    const ports_kfs_err_t said = simfs_read_all(&kit->machine.disk, core_str_from_cstr(name), &read);
    if (text == NULL) {
        return said == PORTS_KFS_E_NOT_FOUND;
    }
    return said == PORTS_KFS_OK && bytes == strlen(text) && memcmp(kit->content, text, bytes) == 0;
}
