#ifndef LIB_SIM_SIMFS_SRC_SIMFS_INTERNAL_H
#define LIB_SIM_SIMFS_SRC_SIMFS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

enum { SIMFS_MAGIC = 0x53494d46, SIMFS_MAX_FILES = 65535, SIMFS_MODE_MASK = 0777, SIMFS_MODE_NEW = 0600, SIMFS_ALIGN = 16 };

typedef struct fs_t {
    uint32_t magic;
    simtab_t tab;
    bool torn_on;
    uint64_t cap;
    uint64_t limit;
    uint64_t steps;
    uint64_t fsyncs;
    uint64_t bytes_read;
    uint64_t fsync_left;
    uint64_t rename_left;
    uint64_t crash_left;
    uint64_t torn_j;
    uint64_t die_left;
    bool dead;
    simfs_watch *watch;
} fs_t;

_Static_assert(sizeof(fs_t) <= SIMFS_STATE_SIZE, "simfs state fits the opaque block");
_Static_assert(_Alignof(fs_t) <= 16, "simfs state alignment");

#endif
