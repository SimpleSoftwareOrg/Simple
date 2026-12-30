#define _GNU_SOURCE
#include <asm/unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "lib/base/core/units.h"
#include "lib/io/posix_proc/posix_proc.h"

static int64_t s_getpid(void *ctx) {
    (void)ctx;
    return (int64_t)getpid();
}

static int64_t s_getppid(void *ctx) {
    (void)ctx;
    return (int64_t)getppid();
}

static int64_t s_pipe2(void *ctx, int32_t fds[2], int32_t flags) {
    (void)ctx;
    return pipe2(fds, flags) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_fork(void *ctx) {
    (void)ctx;
    pid_t result = fork();
    return result < 0 ? -(int64_t)errno : (int64_t)result;
}

static int64_t s_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    (void)ctx;
    return execve(path, argv, envp) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_exit(void *ctx, int32_t code) {
    (void)ctx;
    _exit(code);
    return 0;
}

static int64_t s_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    int32_t number = 0;
    if (!pproc_int32_of(descriptor, &number)) {
        return -(int64_t)EINVAL;
    }
    return close(number) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_close_range(void *ctx, uint32_t first, uint32_t last, int32_t flags) {
    (void)ctx;
    long result = syscall(__NR_close_range, (long)first, (long)last, (long)flags);
    return result < 0 ? -(int64_t)errno : 0;
}

static int64_t s_getrlimit(void *ctx, int32_t resource, struct rlimit *limit) {
    (void)ctx;
    return getrlimit((unsigned int)resource, limit) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_setrlimit(void *ctx, int32_t resource, const struct rlimit *limit) {
    (void)ctx;
    return setrlimit((unsigned int)resource, limit) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_fcntl(void *ctx, int32_t descriptor, int32_t command, int32_t argument) {
    (void)ctx;
    return fcntl(descriptor, command, argument) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_read(void *ctx, int32_t descriptor, void *buffer, size_t capacity) {
    (void)ctx;
    ssize_t count = read(descriptor, buffer, capacity);
    return count < 0 ? -(int64_t)errno : (int64_t)count;
}

static bool pipe_signal_waits(void) {
    sigset_t waiting;
    memset(&waiting, 0, sizeof waiting);
    return sigpending(&waiting) == 0 && sigismember(&waiting, SIGPIPE) == 1;
}

static void pipe_signal_take(const sigset_t *only_pipe) {
    const struct timespec no_time = {0, 0};
    while (sigtimedwait(only_pipe, NULL, &no_time) < 0 && errno == EINTR) {
    }
}

static int64_t s_write(void *ctx, int32_t descriptor, const void *buffer, size_t length) {
    (void)ctx;
    sigset_t only_pipe;
    sigset_t before;
    memset(&only_pipe, 0, sizeof only_pipe);
    if (sigaddset(&only_pipe, SIGPIPE) < 0) return -(int64_t)errno;
    if (sigprocmask(SIG_BLOCK, &only_pipe, &before) < 0) return -(int64_t)errno;
    bool waited = pipe_signal_waits();
    ssize_t count = write(descriptor, buffer, length);
    int64_t result = count < 0 ? -(int64_t)errno : (int64_t)count;
    if (result == -(int64_t)EPIPE && !waited) pipe_signal_take(&only_pipe);
    (void)sigprocmask(SIG_SETMASK, &before, NULL);
    return result;
}

static int64_t s_open(void *ctx, const char *path, int32_t flags, int32_t mode) {
    (void)ctx;
    int result = open(path, flags, mode);
    return result < 0 ? -(int64_t)errno : (int64_t)result;
}

static int64_t s_dup2(void *ctx, int64_t old_fd, int64_t new_fd) {
    (void)ctx;
    int32_t from = 0;
    int32_t onto = 0;
    if (!pproc_int32_of(old_fd, &from)) {
        return -(int64_t)EINVAL;
    }
    if (!pproc_int32_of(new_fd, &onto)) {
        return -(int64_t)EINVAL;
    }
    return dup2(from, onto) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_fchdir(void *ctx, int32_t descriptor) {
    (void)ctx;
    return fchdir(descriptor) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_setpgid(void *ctx, int64_t pid, int64_t pgid) {
    (void)ctx;
    int32_t child = 0;
    int32_t group = 0;
    if (!pproc_int32_of(pid, &child)) {
        return -(int64_t)EINVAL;
    }
    if (!pproc_int32_of(pgid, &group)) {
        return -(int64_t)EINVAL;
    }
    return setpgid(child, group) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_prctl(void *ctx, int32_t option, int64_t argument) {
    (void)ctx;
    return prctl(option, (unsigned long)argument, 0UL, 0UL, 0UL) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_sigprocmask_reset(void *ctx) {
    (void)ctx;
    sigset_t empty;
    memset(&empty, 0, sizeof empty);
    return sigprocmask(SIG_SETMASK, &empty, NULL) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_sigaction_default(void *ctx, int32_t signal_number) {
    (void)ctx;
    struct sigaction action = {.sa_handler = SIG_DFL};
    return sigaction(signal_number, &action, NULL) < 0 ? -(int64_t)errno : 0;
}

static int64_t s_kill(void *ctx, int64_t pid, int32_t signal_number) {
    (void)ctx;
    int32_t target = 0;
    if (!pproc_int32_of(pid, &target)) {
        return -(int64_t)EINVAL;
    }
    return kill(target, signal_number) < 0 ? -(int64_t)errno : 0;
}

static uint64_t timeval_us(long seconds, long microseconds) {
    return (uint64_t)seconds * CORE_MICROS_PER_SECOND + (uint64_t)microseconds;
}

static void fill_wait(pproc_wait_t *out, int32_t status, const struct rusage *usage) {
    out->status = status;
    out->user_time_us = timeval_us(usage->ru_utime.tv_sec, usage->ru_utime.tv_usec);
    out->system_time_us = timeval_us(usage->ru_stime.tv_sec, usage->ru_stime.tv_usec);
    out->max_rss_bytes = (uint64_t)usage->ru_maxrss * CORE_BYTES_PER_KIB;
}

static int64_t s_wait4(void *ctx, int64_t pid, int32_t options, pproc_wait_t *out) {
    (void)ctx;
    int32_t child = 0;
    if (!pproc_int32_of(pid, &child)) {
        return -(int64_t)EINVAL;
    }
    int32_t status = 0;
    struct rusage usage;
    memset(&usage, 0, sizeof usage);
    pid_t result = wait4(child, &status, options, &usage);
    if (result < 0) {
        return -(int64_t)errno;
    }
    if (result > 0) {
        fill_wait(out, status, &usage);
    }
    return (int64_t)result;
}

static int64_t s_waitid(void *ctx, int64_t id_type, int64_t identifier, int32_t options) {
    (void)ctx;
    int32_t kind = 0;
    int32_t number = 0;
    if (!pproc_int32_of(id_type, &kind)) {
        return -(int64_t)EINVAL;
    }
    if (!pproc_int32_of(identifier, &number)) {
        return -(int64_t)EINVAL;
    }
    siginfo_t info;
    memset(&info, 0, sizeof info);
    int result = waitid((unsigned int)kind, (id_t)number, &info, options);
    if (result < 0) {
        return -(int64_t)errno;
    }
    return info.si_pid != 0 ? 1 : 0;
}

static int64_t s_pidfd_open(void *ctx, int64_t pid, int32_t flags) {
    (void)ctx;
    int32_t child = 0;
    if (!pproc_int32_of(pid, &child)) {
        return -(int64_t)EINVAL;
    }
    long result = syscall(__NR_pidfd_open, (long)child, (long)flags);
    return result < 0 ? -(int64_t)errno : (int64_t)result;
}

const pproc_sys_t pproc_sys_libc = {
    s_getpid, s_getppid, s_pipe2, s_fork, s_execve, s_exit, s_close, s_close_range,
    s_getrlimit, s_setrlimit, s_fcntl, s_read, s_write, s_open, s_dup2, s_fchdir,
    s_setpgid, s_prctl, s_sigprocmask_reset, s_sigaction_default, s_kill, s_wait4,
    s_waitid, s_pidfd_open
};
