#ifndef LIB_DRV_REQTIME_TESTS_REQTIME_KIT_H
#define LIB_DRV_REQTIME_TESTS_REQTIME_KIT_H

#include "lib/drv/reqtime/reqtime.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { REQTIME_KIT_FIRST_FD = 20, REQTIME_KIT_WALL_S = 1800000000, REQTIME_KIT_FILES = 12, REQTIME_KIT_BYTES = 256 * 1024 };

typedef struct reqtime_kit_net {
    uint32_t waiting;
    int32_t next;
    const char *given;
    uint64_t send_us;
    int64_t takes;
    uint32_t closed;
} reqtime_kit_net;

extern reqtime reqtime_kit_times;
extern plis_t reqtime_kit_listener;
extern reqtime_kit_net reqtime_kit_wire;
extern simfs_t reqtime_kit_disk;

__attribute__((warn_unused_result)) bool reqtime_kit_start(timerow_kind kind);
__attribute__((warn_unused_result)) bool reqtime_kit_limits(uint64_t day_bytes, uint64_t folder_bytes);
__attribute__((warn_unused_result)) reqtime_line *reqtime_kit_line(void);
void reqtime_kit_pass(uint64_t micros);
void reqtime_kit_day(uint32_t days);
__attribute__((warn_unused_result)) uint32_t reqtime_kit_connect(void);
__attribute__((warn_unused_result)) bool reqtime_kit_take(uint32_t conn, const char *bytes);
__attribute__((warn_unused_result)) bool reqtime_kit_send(uint32_t conn, const char *bytes);
__attribute__((warn_unused_result)) const timerow *reqtime_kit_close(uint32_t conn);
void reqtime_kit_row(void);
__attribute__((warn_unused_result)) uint64_t reqtime_kit_size(const char *name);
__attribute__((warn_unused_result)) uint32_t reqtime_kit_count(void);

#endif
