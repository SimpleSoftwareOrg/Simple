#include <asm/fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>

#include "lib/io/posix_proc/src/internal.h"

typedef struct pproc_ends_t {
    int32_t out_read;
    int32_t out_write;
    int32_t err_read;
    int32_t err_write;
    int32_t error_read;
    int32_t error_write;
    int32_t in_read;
    int32_t in_write;
    int64_t pidfd;
} pproc_ends_t;

static void ends_init(pproc_ends_t *ends) {
    ends->out_read = -1;
    ends->out_write = -1;
    ends->err_read = -1;
    ends->err_write = -1;
    ends->error_read = -1;
    ends->error_write = -1;
    ends->in_read = -1;
    ends->in_write = -1;
    ends->pidfd = -1;
}

static int64_t end_connect(const pproc_sys_t *sys, void *sys_ctx, int32_t *read_end, int32_t *write_end) {
    int32_t fds[2];
    int64_t result = sys->pipe2(sys_ctx, fds, O_CLOEXEC);
    if (result < 0) {
        return pproc_error_of(result);
    }
    *read_end = fds[0];
    *write_end = fds[1];
    return 0;
}

static void ends_close(const pproc_sys_t *sys, void *sys_ctx, pproc_ends_t *ends) {
    pproc_close_fd(sys, sys_ctx, &ends->out_read);
    pproc_close_fd(sys, sys_ctx, &ends->out_write);
    pproc_close_fd(sys, sys_ctx, &ends->err_read);
    pproc_close_fd(sys, sys_ctx, &ends->err_write);
    pproc_close_fd(sys, sys_ctx, &ends->error_read);
    pproc_close_fd(sys, sys_ctx, &ends->error_write);
    pproc_close_fd(sys, sys_ctx, &ends->in_read);
    pproc_close_fd(sys, sys_ctx, &ends->in_write);
    pproc_close_fd64(sys, sys_ctx, &ends->pidfd);
}

static int64_t ends_open(const pproc_t *proc, pproc_ends_t *ends, bool input) {
    ends_init(ends);
    int64_t error = end_connect(proc->sys, proc->sys_ctx, &ends->out_read, &ends->out_write);
    if (error == 0) {
        error = end_connect(proc->sys, proc->sys_ctx, &ends->err_read, &ends->err_write);
    }
    if (error == 0) {
        error = end_connect(proc->sys, proc->sys_ctx, &ends->error_read, &ends->error_write);
    }
    if (error == 0 && input) {
        error = end_connect(proc->sys, proc->sys_ctx, &ends->in_read, &ends->in_write);
    }
    if (error != 0) {
        ends_close(proc->sys, proc->sys_ctx, ends);
    }
    return error;
}

static bool start_valid(const pproc_t *proc, const pproc_start_t *spec) {
    if (proc == NULL || proc->sys == NULL || proc->pid >= 0 || spec == NULL) {
        return false;
    }
    if (spec->program == NULL || spec->program[0] != '/' || spec->argv == NULL || spec->argv[0] == NULL) {
        return false;
    }
    return spec->environment != NULL && spec->cwd_fd >= 0;
}

static void fill_child_args(pproc_child_args_t *args, const pproc_t *proc, const pproc_start_t *spec,
                            const pproc_ends_t *ends) {
    args->sys = proc->sys;
    args->sys_ctx = proc->sys_ctx;
    args->spec = spec;
    args->parent_pid = 0;
    args->out_write = ends->out_write;
    args->err_write = ends->err_write;
    args->error_write = ends->error_write;
    args->in_read = ends->in_read;
}

static pproc_rc_t start_fail(pproc_t *proc, int64_t error_number) {
    pproc_reset(proc);
    proc->error_number = error_number;
    return PPROC_ERR;
}

static int64_t parent_join_group(pproc_t *proc, int64_t child_pid) {
    int64_t error = pproc_error_of(proc->sys->setpgid(proc->sys_ctx, child_pid, child_pid));
    return error == EACCES || error == ESRCH ? 0 : error;
}

static int64_t parent_nonblock(pproc_t *proc, int32_t descriptor) {
    return pproc_error_of(proc->sys->fcntl(proc->sys_ctx, descriptor, F_SETFL, O_NONBLOCK));
}

static int64_t parent_setup(pproc_t *proc, pproc_ends_t *ends, int64_t child_pid) {
    int64_t error = parent_join_group(proc, child_pid);
    if (error == 0) error = parent_nonblock(proc, ends->out_read);
    if (error == 0) error = parent_nonblock(proc, ends->err_read);
    if (error == 0) error = parent_nonblock(proc, ends->error_read);
    if (error == 0 && ends->in_write >= 0) error = parent_nonblock(proc, ends->in_write);
    if (error != 0) return error;
    int64_t result = proc->sys->pidfd_open(proc->sys_ctx, child_pid, 0);
    ends->pidfd = result >= 0 ? result : -1;
    return 0;
}

static void start_reap(pproc_t *proc, int64_t child_pid) {
    pproc_wait_t waited;
    int64_t result;
    do {
        result = proc->sys->wait4(proc->sys_ctx, child_pid, 0, &waited);
    } while (result == -(int64_t)EINTR);
}

static pproc_rc_t parent_fail(pproc_t *proc, pproc_ends_t *ends, int64_t child_pid, int64_t error_number) {
    ends_close(proc->sys, proc->sys_ctx, ends);
    (void)proc->sys->kill(proc->sys_ctx, child_pid, SIGKILL);
    start_reap(proc, child_pid);
    return start_fail(proc, error_number);
}

static void parent_store(pproc_t *proc, pproc_ends_t *ends, int64_t child_pid) {
    proc->pid = child_pid;
    proc->pidfd = ends->pidfd;
    proc->out_fd = ends->out_read;
    proc->err_fd = ends->err_read;
    proc->error_fd = ends->error_read;
    proc->in_fd = ends->in_write;
    ends->error_read = -1;
    proc->kill_phase = PPROC_KILL_NOT_ASKED;
    proc->exit_recorded = false;
    proc->kill_started_ms = 0u;
    proc->exit_info = (pproc_exit_t){0};
}

static pproc_rc_t parent_finish(pproc_t *proc, pproc_ends_t *ends, int64_t child_pid) {
    pproc_close_fd(proc->sys, proc->sys_ctx, &ends->out_write);
    pproc_close_fd(proc->sys, proc->sys_ctx, &ends->err_write);
    pproc_close_fd(proc->sys, proc->sys_ctx, &ends->error_write);
    pproc_close_fd(proc->sys, proc->sys_ctx, &ends->in_read);
    int64_t error = parent_setup(proc, ends, child_pid);
    if (error != 0) return parent_fail(proc, ends, child_pid, error);
    parent_store(proc, ends, child_pid);
    return PPROC_OK;
}

static pproc_rc_t start_launch(pproc_t *proc, const pproc_start_t *spec, int64_t parent_pid, bool input) {
    pproc_ends_t ends;
    int64_t error = ends_open(proc, &ends, input);
    if (error != 0) return start_fail(proc, error);
    pproc_child_args_t args;
    fill_child_args(&args, proc, spec, &ends);
    args.parent_pid = parent_pid;
    int64_t forked = proc->sys->fork(proc->sys_ctx);
    if (forked < 0) {
        ends_close(proc->sys, proc->sys_ctx, &ends);
        return start_fail(proc, pproc_error_of(forked));
    }
    if (forked == 0) {
        int64_t resumed = pproc_child_run(&args);
        if (resumed <= 0) return PPROC_ERR;
        forked = resumed;
    }
    return parent_finish(proc, &ends, forked);
}

static pproc_rc_t start_checked(pproc_t *proc, const pproc_start_t *spec, bool input) {
    if (!start_valid(proc, spec)) return PPROC_ARG;
    proc->error_number = 0;
    int64_t parent_pid = proc->sys->getpid(proc->sys_ctx);
    if (parent_pid < 0) return start_fail(proc, pproc_error_of(parent_pid));
    return start_launch(proc, spec, parent_pid, input);
}

pproc_rc_t pproc_start(pproc_t *proc, const pproc_start_t *spec) {
    return start_checked(proc, spec, false);
}

pproc_rc_t pproc_start_with_input(pproc_t *proc, const pproc_start_t *spec) {
    return start_checked(proc, spec, true);
}

static pproc_rc_t start_poll_fail(pproc_t *proc, int64_t error_number) {
    if (!proc->exit_recorded) {
        (void)proc->sys->kill(proc->sys_ctx, -proc->pid, SIGKILL);
        (void)proc->sys->kill(proc->sys_ctx, proc->pid, SIGKILL);
        start_reap(proc, proc->pid);
    }
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->out_fd);
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->err_fd);
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->error_fd);
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->in_fd);
    pproc_close_fd64(proc->sys, proc->sys_ctx, &proc->pidfd);
    pproc_reset(proc);
    proc->error_number = error_number;
    return PPROC_ERR;
}

pproc_rc_t pproc_start_poll(pproc_t *proc) {
    if (proc == NULL || proc->sys == NULL || proc->pid < 0 || proc->error_fd < 0) return PPROC_ARG;
    proc->error_number = 0;
    int64_t child_error = 0;
    int64_t count = proc->sys->read(proc->sys_ctx, proc->error_fd, &child_error, sizeof child_error);
    if (count < 0) {
        int64_t error = pproc_error_of(count);
        if (error == EAGAIN || error == EINTR) return PPROC_AGAIN;
        return start_poll_fail(proc, error);
    }
    if (count == 0) {
        pproc_close_fd(proc->sys, proc->sys_ctx, &proc->error_fd);
        return PPROC_OK;
    }
    return start_poll_fail(proc, child_error > 0 ? child_error : EIO);
}
