#ifndef POSIX_PROC_SRC_INTERNAL_H
#define POSIX_PROC_SRC_INTERNAL_H

#include <stdint.h>

#include "lib/io/posix_proc/posix_proc.h"

enum { PPROC_KILL_NOT_ASKED = 0, PPROC_KILL_ASKED = 1, PPROC_KILL_FORCED = 2 };

typedef struct pproc_child_args_t {
    const pproc_sys_t *sys;
    void *sys_ctx;
    const pproc_start_t *spec;
    int64_t parent_pid;
    int32_t out_write;
    int32_t err_write;
    int32_t error_write;
    int32_t in_read;
} pproc_child_args_t;

void pproc_reset(pproc_t *proc);
__attribute__((warn_unused_result)) int64_t pproc_error_of(int64_t result);
void pproc_close_fd(const pproc_sys_t *sys, void *sys_ctx, int32_t *descriptor);
void pproc_close_fd64(const pproc_sys_t *sys, void *sys_ctx, int64_t *descriptor);
__attribute__((warn_unused_result)) int64_t pproc_child_run(pproc_child_args_t *args);

#endif
