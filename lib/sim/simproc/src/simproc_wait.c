#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <linux/wait.h>
#include <sys/wait.h>

#include "lib/sim/simproc/src/simproc_internal.h"

int64_t simproc_sys_getpid(void *ctx) {
    simproc *world = ctx;
    return world == NULL ? -(int64_t)EINVAL : world->parent_pid;
}

static void signal_child(simproc *world, simproc_child *child, int32_t signal_number) {
    if (child->state == SIMPROC_ORPHAN) {
        simproc_orphan_signal(world, child, signal_number);
        return;
    }
    if (child->state != SIMPROC_RUNNING) {
        return;
    }
    bool ignored = signal_number == SIGTERM && world->programs[child->program].ignores_term;
    if (signal_number == SIGKILL || (signal_number == SIGTERM && !ignored)) {
        simproc_end(child, 0, signal_number, simproc_now(world));
    }
}

static int64_t kill_target(simproc *world, int64_t pid, int32_t signal_number) {
    simproc_child *child = simproc_find(world, pid < 0 ? -pid : pid);
    if (child == NULL || child->state == SIMPROC_REAPED || child->state == SIMPROC_BUILDING) {
        return -(int64_t)ESRCH;
    }
    signal_child(world, child, signal_number);
    return 0;
}

int64_t simproc_sys_kill(void *ctx, int64_t pid, int32_t signal_number) {
    simproc *world = ctx;
    int64_t result = 0;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_KILL, &result)) {
        result = kill_target(world, pid, signal_number);
    }
    simproc_note(world, SIMPROC_CALL_KILL, pid, result);
    return result;
}

static void fill_wait(const simproc *world, const simproc_child *child, pproc_wait_t *out) {
    const simproc_program *program = child->program < 0 ? NULL : &world->programs[child->program];
    int32_t exited = (child->status & SIMPROC_STATUS_MASK) << SIMPROC_STATUS_SHIFT;
    out->status = child->signal_number != 0 ? child->signal_number : exited;
    out->user_time_us = program == NULL ? 0u : program->user_us;
    out->system_time_us = program == NULL ? 0u : program->system_us;
    out->max_rss_bytes = program == NULL ? 0u : program->rss_bytes;
}

static int64_t reap(simproc *world, int64_t pid, int32_t options, pproc_wait_t *out) {
    simproc_child *child = simproc_find(world, pid);
    if (child == NULL || child->state == SIMPROC_REAPED || child->state == SIMPROC_BUILDING ||
        child->state == SIMPROC_ORPHAN) {
        return -(int64_t)ECHILD;
    }
    if (child->state == SIMPROC_RUNNING) {
        return (options & WNOHANG) != 0 ? 0 : -(int64_t)ECHILD;
    }
    if (out != NULL) {
        fill_wait(world, child, out);
    }
    child->state = SIMPROC_REAPED;
    return child->pid;
}

int64_t simproc_sys_wait4(void *ctx, int64_t pid, int32_t options, pproc_wait_t *out) {
    simproc *world = ctx;
    int64_t result = 0;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_WAIT4, &result)) {
        result = reap(world, pid, options, out);
    }
    simproc_note(world, SIMPROC_CALL_WAIT4, pid, result);
    return result;
}

static int64_t pid_of(simproc *world, int64_t id_type, int64_t identifier) {
    if (id_type == P_PID) {
        return identifier;
    }
    if (id_type != P_PIDFD) {
        return -1;
    }
    const simproc_fd *entry = simproc_entry_of(world, identifier);
    return entry != NULL && entry->kind == SIMPROC_FD_PIDFD ? entry->pid : -1;
}

static int64_t observe(simproc *world, int64_t id_type, int64_t identifier) {
    simproc_child *child = simproc_find(world, pid_of(world, id_type, identifier));
    if (child == NULL || child->state == SIMPROC_REAPED || child->state == SIMPROC_BUILDING ||
        child->state == SIMPROC_ORPHAN) {
        return -(int64_t)ECHILD;
    }
    return child->state == SIMPROC_ENDED ? 1 : 0;
}

int64_t simproc_sys_waitid(void *ctx, int64_t id_type, int64_t identifier, int32_t options) {
    simproc *world = ctx;
    int64_t result = 0;
    (void)options;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_WAITID, &result)) {
        result = observe(world, id_type, identifier);
    }
    simproc_note(world, SIMPROC_CALL_WAITID, identifier, result);
    return result;
}

static int64_t pidfd_new(simproc *world, int64_t pid) {
    if (world->no_pidfd) {
        return -(int64_t)ENOSYS;
    }
    const simproc_child *child = simproc_find(world, pid);
    if (child == NULL || child->state == SIMPROC_REAPED) {
        return -(int64_t)ESRCH;
    }
    return simproc_descriptor_new(world, SIMPROC_FD_PIDFD, -1, pid);
}

int64_t simproc_sys_pidfd_open(void *ctx, int64_t pid, int32_t flags) {
    simproc *world = ctx;
    int64_t result = 0;
    (void)flags;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    if (!simproc_faulted(world, SIMPROC_CALL_PIDFD_OPEN, &result)) {
        result = pidfd_new(world, pid);
    }
    simproc_note(world, SIMPROC_CALL_PIDFD_OPEN, pid, result);
    return result;
}

static const pproc_sys_t simproc_sys_table = {
    .getpid = simproc_sys_getpid,
    .getppid = simproc_sys_getppid,
    .pipe2 = simproc_sys_pipe2,
    .fork = simproc_sys_fork,
    .execve = simproc_sys_execve,
    .exit = simproc_sys_exit,
    .close = simproc_sys_close,
    .close_range = simproc_sys_close_range,
    .getrlimit = simproc_sys_getrlimit,
    .setrlimit = simproc_sys_setrlimit,
    .fcntl = simproc_sys_fcntl,
    .read = simproc_sys_read,
    .write = simproc_sys_write,
    .open = simproc_sys_open,
    .dup2 = simproc_sys_dup2,
    .fchdir = simproc_sys_fchdir,
    .setpgid = simproc_sys_setpgid,
    .prctl = simproc_sys_prctl,
    .sigprocmask_reset = simproc_sys_sigprocmask_reset,
    .sigaction_default = simproc_sys_sigaction_default,
    .kill = simproc_sys_kill,
    .wait4 = simproc_sys_wait4,
    .waitid = simproc_sys_waitid,
    .pidfd_open = simproc_sys_pidfd_open,
};

const pproc_sys_t *simproc_table(void) {
    return &simproc_sys_table;
}
