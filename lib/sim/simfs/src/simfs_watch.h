#ifndef LIB_SIM_SIMFS_SRC_SIMFS_WATCH_H
#define LIB_SIM_SIMFS_SRC_SIMFS_WATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/simfs/simfs.h"

typedef enum simfs_watch_hit {
    SIMFS_WATCH_PASS = 0,
    SIMFS_WATCH_FAIL,
    SIMFS_WATCH_AFTER
} simfs_watch_hit;

typedef struct simfs_watch_call {
    uint32_t kind;
    size_t name_len;
    bool is_probe;
} simfs_watch_call;

__attribute__((warn_unused_result)) bool simfs_watch_stop(void *context, simfs_watch_call call);
__attribute__((warn_unused_result)) simfs_watch_hit simfs_watch_ask(void *context, simfs_watch_call call);
__attribute__((warn_unused_result)) simfs_watch_hit simfs_watch_remove(void *context, size_t name_len);
__attribute__((warn_unused_result)) bool simfs_watch_list(void *context, uint32_t *count, bool *more, ports_kfs_err_t *result);
__attribute__((warn_unused_result)) ports_kfs_err_t simfs_watch_replace_err(void *context);

#endif
