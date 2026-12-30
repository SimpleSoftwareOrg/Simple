#ifndef LIB_SIM_SIMPROC_SRC_SIMPROC_INTERNAL_H
#define LIB_SIM_SIMPROC_SRC_SIMPROC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/resource.h>

#include "lib/sim/simproc/simproc.h"

enum {
    SIMPROC_ENDS = 2,
    SIMPROC_STDIN_FD = 0,
    SIMPROC_STDOUT_FD = 1,
    SIMPROC_STDERR_FD = 2,
    SIMPROC_INIT_PID = 1,
    SIMPROC_SECOND_MS = 1000,
    SIMPROC_STATUS_MASK = 0xff,
    SIMPROC_STATUS_SHIFT = 8,
    SIMPROC_SMALL_BYTES = 4096
};

__attribute__((warn_unused_result)) uint64_t simproc_now(const simproc *world);
void simproc_note(simproc *world, uint32_t call, int64_t target, int64_t result);
__attribute__((warn_unused_result)) bool simproc_faulted(simproc *world, uint32_t call, int64_t *result);
__attribute__((warn_unused_result)) int32_t simproc_slot_of(const simproc *world, int64_t pid);
__attribute__((warn_unused_result)) simproc_child *simproc_find(simproc *world, int64_t pid);
__attribute__((warn_unused_result)) simproc_child *simproc_builder(simproc *world);
void simproc_end(simproc_child *child, int32_t status, int32_t signal_number, uint64_t now);
__attribute__((warn_unused_result)) bool simproc_writer_live(const simproc *world, const simproc_child *child);
__attribute__((warn_unused_result)) int32_t simproc_program_find(const simproc *world, const char *path, const simproc_child *child);
__attribute__((warn_unused_result)) simproc_fd *simproc_entry_of(simproc *world, int64_t descriptor);
__attribute__((warn_unused_result)) int32_t simproc_descriptor_new(simproc *world, uint32_t kind, int32_t pipe_index, int64_t pid);
void simproc_orphan_signal(simproc *world, simproc_child *child, int32_t signal_number);
void simproc_input_attach(simproc *world, int64_t old_fd);
__attribute__((warn_unused_result)) int64_t simproc_input_write(simproc *world, int32_t descriptor, const void *memory, size_t length);

__attribute__((warn_unused_result)) int64_t simproc_sys_getpid(void *ctx);
__attribute__((warn_unused_result)) int64_t simproc_sys_getppid(void *ctx);
__attribute__((warn_unused_result)) int64_t simproc_sys_pipe2(void *ctx, int32_t fds[2], int32_t flags);
__attribute__((warn_unused_result)) int64_t simproc_sys_fork(void *ctx);
__attribute__((warn_unused_result)) int64_t simproc_sys_exit(void *ctx, int32_t code);
__attribute__((warn_unused_result)) int64_t simproc_sys_close(void *ctx, int64_t descriptor);
__attribute__((warn_unused_result)) int64_t simproc_sys_close_range(void *ctx, uint32_t first, uint32_t last, int32_t flags);
__attribute__((warn_unused_result)) int64_t simproc_sys_getrlimit(void *ctx, int32_t resource, struct rlimit *limit);
__attribute__((warn_unused_result)) int64_t simproc_sys_setrlimit(void *ctx, int32_t resource, const struct rlimit *limit);
__attribute__((warn_unused_result)) int64_t simproc_sys_fcntl(void *ctx, int32_t descriptor, int32_t command, int32_t argument);
__attribute__((warn_unused_result)) int64_t simproc_sys_read(void *ctx, int32_t descriptor, void *memory, size_t capacity);
__attribute__((warn_unused_result)) int64_t simproc_sys_write(void *ctx, int32_t descriptor, const void *memory, size_t length);
__attribute__((warn_unused_result)) int64_t simproc_sys_open(void *ctx, const char *path, int32_t flags, int32_t mode);
__attribute__((warn_unused_result)) int64_t simproc_sys_dup2(void *ctx, int64_t old_fd, int64_t new_fd);
__attribute__((warn_unused_result)) int64_t simproc_sys_fchdir(void *ctx, int32_t descriptor);
__attribute__((warn_unused_result)) int64_t simproc_sys_setpgid(void *ctx, int64_t pid, int64_t pgid);
__attribute__((warn_unused_result)) int64_t simproc_sys_prctl(void *ctx, int32_t option, int64_t argument);
__attribute__((warn_unused_result)) int64_t simproc_sys_sigprocmask_reset(void *ctx);
__attribute__((warn_unused_result)) int64_t simproc_sys_sigaction_default(void *ctx, int32_t signal_number);
__attribute__((warn_unused_result)) int64_t simproc_sys_kill(void *ctx, int64_t pid, int32_t signal_number);
__attribute__((warn_unused_result)) int64_t simproc_sys_wait4(void *ctx, int64_t pid, int32_t options, pproc_wait_t *out);
__attribute__((warn_unused_result)) int64_t simproc_sys_waitid(void *ctx, int64_t id_type, int64_t identifier, int32_t options);
__attribute__((warn_unused_result)) int64_t simproc_sys_pidfd_open(void *ctx, int64_t pid, int32_t flags);

#endif
