#ifndef LIB_DRV_BOXOUT_TESTS_BOXKIT_H
#define LIB_DRV_BOXOUT_TESTS_BOXKIT_H

#include "lib/drv/boxout/boxout.h"
#include "lib/sim/simfs/simfs.h"

enum { BOXKIT_FILES = 4, BOXKIT_DISK_BYTES = 4194304, BOXKIT_WAIT_MS = 2000 };

typedef struct boxkit {
    simfs_t disk;
    boxout out;
    uint64_t kept[BOXOUT_STREAMS];
} boxkit;

boxkit *boxkit_disk(void);
boxkit *boxkit_disk_now(void);
bool boxkit_begin(uint64_t output_limit, uint64_t errors_limit);
core_str_t boxkit_name(boxout_stream stream);
core_str_t boxkit_bytes(boxout_stream stream, uint64_t offset, size_t count);
boxout_took boxkit_add(boxout_stream stream, size_t count, uint64_t now_ms);
uint64_t boxkit_on_disk(boxout_stream stream);
bool boxkit_holds(boxout_stream stream, uint64_t count);
bool boxkit_fault(simfs_fault_kind_t kind, uint64_t amount);

#endif
