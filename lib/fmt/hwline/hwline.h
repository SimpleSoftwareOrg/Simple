#ifndef LIB_FMT_HWLINE_HWLINE_H
#define LIB_FMT_HWLINE_HWLINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { HWLINE_UNKNOWN = -1, HWLINE_LONGEST = 1280, HWLINE_MACHINE_MAX = 32 };

typedef enum hwline_fold {
    HWLINE_FOLD_NONE = 0,
    HWLINE_FOLD_ONE = 1,
    HWLINE_FOLD_MEAN = 2,
    HWLINE_FOLD_MIN = 3,
    HWLINE_FOLD_MAX = 4
} hwline_fold;

typedef enum hwline_column {
    HWLINE_CPU_SIZE = 0,
    HWLINE_CPU_OURS,
    HWLINE_CPU_OTHERS,
    HWLINE_CPU_FREE,
    HWLINE_CPU_OURS_LIMIT,
    HWLINE_CPU_OURS_HELD,
    HWLINE_MEM_SIZE,
    HWLINE_MEM_OURS,
    HWLINE_MEM_OTHERS,
    HWLINE_MEM_FREE,
    HWLINE_MEM_OURS_LIMIT,
    HWLINE_MEM_CACHE,
    HWLINE_MEM_TMPFS,
    HWLINE_MEM_TMPFS_OURS,
    HWLINE_SWAP_SIZE,
    HWLINE_SWAP_OURS,
    HWLINE_SWAP_OTHERS,
    HWLINE_SWAP_FREE,
    HWLINE_CPU_WAIT,
    HWLINE_CPU_WAIT_OURS,
    HWLINE_MEM_WAIT,
    HWLINE_MEM_WAIT_OURS,
    HWLINE_IO_WAIT,
    HWLINE_IO_WAIT_OURS,
    HWLINE_READ_OPS,
    HWLINE_READ_OPS_OURS,
    HWLINE_WRITE_OPS,
    HWLINE_WRITE_OPS_OURS,
    HWLINE_READ_KIB,
    HWLINE_READ_KIB_OURS,
    HWLINE_WRITE_KIB,
    HWLINE_WRITE_KIB_OURS,
    HWLINE_NET_SIZE_KIB,
    HWLINE_NET_IN_KIB,
    HWLINE_NET_OUT_KIB,
    HWLINE_CPU_HEAT,
    HWLINE_SELF_CPU_US,
    HWLINE_LOST,
    HWLINE_BENT,
    HWLINE_DISK0_SIZE_KIB,
    HWLINE_DISK0_FREE_KIB,
    HWLINE_DISK0_BUSY,
    HWLINE_DISK0_WRITE_WAIT_US,
    HWLINE_DISK0_READ_KIB,
    HWLINE_DISK0_WRITE_KIB,
    HWLINE_DISK0_HEAT,
    HWLINE_DISK1_SIZE_KIB,
    HWLINE_DISK1_FREE_KIB,
    HWLINE_DISK1_BUSY,
    HWLINE_DISK1_WRITE_WAIT_US,
    HWLINE_DISK1_READ_KIB,
    HWLINE_DISK1_WRITE_KIB,
    HWLINE_DISK1_HEAT,
    HWLINE_VALUES
} hwline_column;

enum {
    HWLINE_HEAD_COLUMNS = 5,
    HWLINE_COLUMNS = HWLINE_HEAD_COLUMNS + HWLINE_VALUES + 1,
    HWLINE_WORST = 20 + 11 + 5 + 11 + HWLINE_MACHINE_MAX + 1 + HWLINE_VALUES * 20 + 2
};

typedef struct hwline {
    int64_t at_ms;
    uint32_t span_ms;
    uint32_t seen;
    hwline_fold fold;
    uint8_t machine_len;
    char machine[HWLINE_MACHINE_MAX];
    int64_t value[HWLINE_VALUES];
} hwline;

_Static_assert(HWLINE_COLUMNS == 59, "a line has 59 columns");
_Static_assert(HWLINE_WORST == 1142, "the longest line is 1,142 bytes with its line feed");
_Static_assert(HWLINE_WORST < HWLINE_LONGEST, "the longest line and a closing NUL fit into HWLINE_LONGEST");

__attribute__((warn_unused_result)) bool hwline_write_header(core_buf_t *into);
__attribute__((warn_unused_result)) bool hwline_write(core_buf_t *into, const hwline *line);
__attribute__((warn_unused_result)) bool hwline_read(core_str_t text, hwline *line);

#endif
