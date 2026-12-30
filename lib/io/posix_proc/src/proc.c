#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <linux/wait.h>
#include <sys/wait.h>

#include "lib/io/posix_proc/src/internal.h"

enum { STATUS_OF_STOPPED = 0x7F };

static bool seam_group_one(const pproc_sys_t *sys) {
    return sys->getpid != NULL && sys->getppid != NULL && sys->pipe2 != NULL && sys->fork != NULL &&
           sys->execve != NULL && sys->exit != NULL && sys->close != NULL && sys->close_range != NULL;
}

static bool seam_group_two(const pproc_sys_t *sys) {
    return sys->getrlimit != NULL && sys->setrlimit != NULL && sys->fcntl != NULL && sys->read != NULL &&
           sys->write != NULL && sys->open != NULL && sys->dup2 != NULL && sys->fchdir != NULL;
}

static bool seam_group_three(const pproc_sys_t *sys) {
    return sys->setpgid != NULL && sys->prctl != NULL && sys->sigprocmask_reset != NULL &&
           sys->sigaction_default != NULL && sys->kill != NULL && sys->wait4 != NULL && sys->waitid != NULL &&
           sys->pidfd_open != NULL;
}

static bool seam_complete(const pproc_sys_t *sys) {
    return seam_group_one(sys) && seam_group_two(sys) && seam_group_three(sys);
}

int64_t pproc_error_of(int64_t result) { return result < 0 ? -result : 0; }

void pproc_reset(pproc_t *proc) {
    proc->pid = -1;
    proc->pidfd = -1;
    proc->out_fd = -1;
    proc->err_fd = -1;
    proc->error_fd = -1;
    proc->kill_phase = PPROC_KILL_NOT_ASKED;
    proc->error_number = 0;
    proc->exit_recorded = false;
    proc->in_fd = -1;
    proc->kill_started_ms = 0u;
    proc->exit_info = (pproc_exit_t){0};
}

void pproc_close_fd(const pproc_sys_t *sys, void *sys_ctx, int32_t *descriptor) {
    if (*descriptor >= 0) {
        (void)sys->close(sys_ctx, *descriptor);
        *descriptor = -1;
    }
}

void pproc_close_fd64(const pproc_sys_t *sys, void *sys_ctx, int64_t *descriptor) {
    if (*descriptor >= 0) {
        (void)sys->close(sys_ctx, *descriptor);
        *descriptor = -1;
    }
}

bool pproc_init(pproc_t *proc, const pproc_sys_t *sys, void *sys_ctx) {
    if (proc == NULL || sys == NULL || !seam_complete(sys)) {
        return false;
    }
    proc->sys = sys;
    proc->sys_ctx = sys_ctx;
    pproc_reset(proc);
    return true;
}

bool pproc_init_real(pproc_t *proc) { return pproc_init(proc, &pproc_sys_libc, NULL); }

int64_t pproc_pid(const pproc_t *proc) { return proc != NULL && proc->pid >= 0 ? proc->pid : -1; }

int64_t pproc_error(const pproc_t *proc) { return proc != NULL ? proc->error_number : 0; }

static int32_t read_descriptor(const pproc_t *proc, pproc_stream_t stream) {
    if (stream == PPROC_STDOUT) return proc->out_fd;
    if (stream == PPROC_STDERR) return proc->err_fd;
    return -1;
}

static pproc_rc_t read_failed(pproc_t *proc, int64_t error) {
    if (error == EAGAIN || error == EWOULDBLOCK || error == EINTR) return PPROC_AGAIN;
    proc->error_number = error;
    return PPROC_ERR;
}

pproc_rc_t pproc_read(pproc_t *proc, pproc_stream_t stream, pproc_buffer_t buffer, size_t *out_len) {
    if (proc == NULL || proc->sys == NULL || proc->pid < 0 || buffer.memory == NULL ||
        buffer.capacity == 0u || out_len == NULL) return PPROC_ARG;
    int32_t descriptor = read_descriptor(proc, stream);
    if (descriptor < 0) return PPROC_ARG;
    proc->error_number = 0;
    int64_t result = proc->sys->read(proc->sys_ctx, descriptor, buffer.memory, buffer.capacity);
    if (result < 0) return read_failed(proc, pproc_error_of(result));
    if ((uint64_t)result > buffer.capacity) {
        proc->error_number = EIO;
        return PPROC_ERR;
    }
    *out_len = (size_t)result;
    return PPROC_OK;
}

static int64_t poll_kill_group(pproc_t *proc) {
    int64_t signalled = proc->sys->kill(proc->sys_ctx, -proc->pid, SIGKILL);
    int64_t error = signalled < 0 ? pproc_error_of(signalled) : 0;
    return error != 0 && error != ESRCH ? error : 0;
}

static int64_t poll_observe(pproc_t *proc, pproc_wait_t *waited, int32_t *outcome) {
    int64_t id_type = proc->pidfd >= 0 ? P_PIDFD : P_PID;
    int64_t identifier = proc->pidfd >= 0 ? proc->pidfd : proc->pid;
    int64_t observed = proc->sys->waitid(proc->sys_ctx, id_type, identifier, WEXITED | WNOHANG | WNOWAIT);
    if (observed < 0) return pproc_error_of(observed);
    if (observed == 0) {
        *outcome = 0;
        return 0;
    }
    int64_t error = poll_kill_group(proc);
    if (error != 0) return error;
    int64_t result = proc->sys->wait4(proc->sys_ctx, proc->pid, WNOHANG, waited);
    if (result < 0) return pproc_error_of(result);
    *outcome = result > 0 ? 1 : 0;
    return 0;
}

static void record_wait(pproc_t *proc, const pproc_wait_t *waited) {
    pproc_exit_t *exit_info = &proc->exit_info;
    int32_t raw_status = waited->status;
    int32_t end_signal = WTERMSIG(raw_status);
    exit_info->status = 0;
    exit_info->signal_number = 0;
    if (WIFEXITED(raw_status)) {
        exit_info->status = WEXITSTATUS(raw_status);
    } else if (end_signal != STATUS_OF_STOPPED) {
        exit_info->signal_number = end_signal;
    }
    exit_info->user_time_us = waited->user_time_us;
    exit_info->system_time_us = waited->system_time_us;
    exit_info->max_rss_bytes = waited->max_rss_bytes;
    proc->exit_recorded = true;
}

static pproc_rc_t poll_failed(pproc_t *proc, int64_t error) {
    if (error == EINTR) return PPROC_AGAIN;
    proc->error_number = error;
    return PPROC_ERR;
}

pproc_rc_t pproc_poll_exit(pproc_t *proc, pproc_exit_t *out) {
    if (proc == NULL || proc->sys == NULL || proc->pid < 0 || out == NULL) return PPROC_ARG;
    proc->error_number = 0;
    if (proc->exit_recorded) {
        *out = proc->exit_info;
        return PPROC_OK;
    }
    pproc_wait_t waited;
    int32_t outcome = 0;
    int64_t error = poll_observe(proc, &waited, &outcome);
    if (error != 0) return poll_failed(proc, error);
    if (outcome == 0) return PPROC_AGAIN;
    record_wait(proc, &waited);
    *out = proc->exit_info;
    return PPROC_OK;
}

static bool grace_passed(uint64_t now_ms, uint64_t start_ms, uint64_t grace_ms) {
    return now_ms >= start_ms && now_ms - start_ms >= grace_ms;
}

static int32_t kill_due_signal(const pproc_t *proc, uint64_t now_ms, uint64_t grace_ms) {
    if (proc->kill_phase == PPROC_KILL_NOT_ASKED) return SIGTERM;
    if (proc->kill_phase == PPROC_KILL_ASKED && grace_passed(now_ms, proc->kill_started_ms, grace_ms)) return SIGKILL;
    return 0;
}

static int64_t kill_observe_exit(pproc_t *proc, bool *exited) {
    int64_t id_type = proc->pidfd >= 0 ? P_PIDFD : P_PID;
    int64_t identifier = proc->pidfd >= 0 ? proc->pidfd : proc->pid;
    int64_t observed = proc->sys->waitid(proc->sys_ctx, id_type, identifier, WEXITED | WNOHANG | WNOWAIT);
    if (observed < 0) {
        return pproc_error_of(observed);
    }
    *exited = observed > 0;
    return 0;
}

static int64_t kill_reap(pproc_t *proc) {
    pproc_wait_t waited;
    int64_t result = proc->sys->wait4(proc->sys_ctx, proc->pid, WNOHANG, &waited);
    if (result < 0) return pproc_error_of(result);
    if (result > 0) record_wait(proc, &waited);
    return 0;
}

static void kill_mark(pproc_t *proc, int32_t signal_number, uint64_t now_ms) {
    if (signal_number == SIGTERM) {
        proc->kill_phase = PPROC_KILL_ASKED;
        proc->kill_started_ms = now_ms;
    } else {
        proc->kill_phase = PPROC_KILL_FORCED;
    }
}

static int64_t kill_signal(pproc_t *proc, int32_t signal_number) {
    int64_t result = proc->sys->kill(proc->sys_ctx, -proc->pid, signal_number);
    if (result < 0 && pproc_error_of(result) == ESRCH) {
        result = proc->sys->kill(proc->sys_ctx, proc->pid, signal_number);
    }
    return result < 0 ? pproc_error_of(result) : 0;
}

static int64_t kill_send(pproc_t *proc, int32_t signal_number, uint64_t now_ms) {
    bool exited = false;
    int64_t error = kill_observe_exit(proc, &exited);
    if (error == 0) error = kill_signal(proc, signal_number);
    if (error != 0) return error;
    kill_mark(proc, signal_number, now_ms);
    return exited ? kill_reap(proc) : 0;
}

static bool is_started(const pproc_t *proc) { return proc != NULL && proc->sys != NULL && proc->pid >= 0; }

void pproc_kill_ask(pproc_t *proc, uint64_t now_ms, uint64_t grace_ms) {
    if (!is_started(proc)) return;
    proc->error_number = 0;
    if (proc->exit_recorded) return;
    int32_t signal_number = kill_due_signal(proc, now_ms, grace_ms);
    if (signal_number != 0) proc->error_number = kill_send(proc, signal_number, now_ms);
}

void pproc_kill_now(pproc_t *proc, uint64_t now_ms) {
    pproc_kill_ask(proc, now_ms, 0u);
    pproc_kill_ask(proc, now_ms, 0u);
}

pproc_rc_t pproc_kill_step(pproc_t *proc, uint64_t now_ms, uint64_t grace_ms) {
    if (!is_started(proc)) return PPROC_ARG;
    pproc_kill_ask(proc, now_ms, grace_ms);
    return proc->error_number == 0 ? PPROC_OK : PPROC_ERR;
}

static bool is_over(const pproc_t *proc) { return is_started(proc) && proc->exit_recorded; }

pproc_rc_t pproc_close(pproc_t *proc) {
    if (!is_over(proc)) return PPROC_ARG;
    pproc_drop(proc);
    return PPROC_OK;
}

void pproc_drop(pproc_t *proc) {
    if (!is_over(proc)) return;
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->out_fd);
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->err_fd);
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->error_fd);
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->in_fd);
    pproc_close_fd64(proc->sys, proc->sys_ctx, &proc->pidfd);
    pproc_reset(proc);
}
