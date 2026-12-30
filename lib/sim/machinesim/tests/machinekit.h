#ifndef LIB_SIM_MACHINESIM_TESTS_MACHINEKIT_H
#define LIB_SIM_MACHINESIM_TESTS_MACHINEKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/sim/machinesim/machinesim.h"

enum { MACHINEKIT_STORE = 8192, MACHINEKIT_WORLD_MS = 5000, MACHINEKIT_WALL_SEC = 1000000, MACHINEKIT_CONTENT = 512 };

typedef struct machinekit {
    _Alignas(16) unsigned char store[MACHINEKIT_STORE];
    unsigned char content[MACHINEKIT_CONTENT];
    machinesim machine;
} machinekit;

__attribute__((warn_unused_result)) bool machinekit_open(machinekit *kit, uint64_t seed);
__attribute__((warn_unused_result)) uint64_t machinekit_mono(machinekit *kit);
__attribute__((warn_unused_result)) ports_wall_time_t machinekit_wall(machinekit *kit);
__attribute__((warn_unused_result)) ports_kfs_err_t machinekit_replace(machinekit *kit, const char *name, const char *text);
__attribute__((warn_unused_result)) ports_kfs_err_t machinekit_append(machinekit *kit, const char *name, const char *text);
__attribute__((warn_unused_result)) bool machinekit_holds(machinekit *kit, const char *name, const char *text);

#endif
