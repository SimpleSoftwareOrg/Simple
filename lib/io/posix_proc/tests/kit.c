#include <errno.h>
#include <linux/wait.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>

#include "lib/io/posix_proc/tests/kit.h"

enum { KIT_INT64_MAX = 2147483647 };

typedef struct kit_default_t {
    int kind;
    int64_t value;
} kit_default_t;

static const kit_default_t KIT_DEFAULTS[] = {
    {K_GETPID, K_PARENT_PID}, {K_GETPPID, K_PARENT_PID}, {K_PIPE2, 0}, {K_FORK, K_CHILD_PID},
    {K_EXECVE, -ENOENT}, {K_EXIT, 0}, {K_CLOSE, 0}, {K_CLOSE_RANGE, 0}, {K_GETRLIMIT, 0},
    {K_SETRLIMIT, 0}, {K_FCNTL, 0}, {K_READ, 0}, {K_WRITE, INT64_MAX}, {K_OPEN, K_OPEN_FD},
    {K_DUP2, 0}, {K_FCHDIR, 0}, {K_SETPGID, 0}, {K_PRCTL, 0}, {K_SIGPROCMASK_RESET, 0},
    {K_SIGACTION_DEFAULT, 0}, {K_KILL, 0}, {K_WAIT4, K_CHILD_PID}, {K_WAITID, 0}, {K_PIDFD_OPEN, K_PIDFD}
};

static kit_state_t kit_storage;

kit_state_t *pproc_kit_state(void) { return &kit_storage; }

static int kit_token_storage;

int *pproc_kit_token_ptr(void) { return &kit_token_storage; }

static void add_event(int kind, int64_t first, int64_t second, int64_t third) {
    if (kit_storage.event_count < K_EVENT_MAX) {
        kit_storage.events[kit_storage.event_count] = (kit_event_t){kind, first, second, third};
        kit_storage.event_count++;
    }
}

static void copy_text(char *target, size_t capacity, const char *source) {
    size_t count = strlen(source);
    if (count >= capacity) {
        count = capacity - 1u;
    }
    memcpy(target, source, count);
    target[count] = '\0';
}

static int check_context(kit_state_t *state, void *ctx) {
    if (ctx != pproc_kit_token_ptr()) {
        state->bad_context++;
        return 0;
    }
    return 1;
}

static int64_t next_value(kit_script_t *script) {
    size_t position = script->calls < script->count ? script->calls : script->count - 1u;
    script->calls++;
    return script->count == 0u ? 0 : script->values[position];
}

static int64_t k_getpid(void *ctx) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_GETPID, 0, 0, 0);
    return next_value(&state->scripts[K_GETPID]);
}

static int64_t k_getppid(void *ctx) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_GETPPID, 0, 0, 0);
    return next_value(&state->scripts[K_GETPPID]);
}

static int64_t k_pipe2(void *ctx, int32_t fds[2], int32_t flags) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    int64_t result = next_value(&state->scripts[K_PIPE2]);
    if (result < 0) {
        add_event(K_PIPE2, -1, -1, flags);
        return result;
    }
    fds[0] = state->next_fd;
    fds[1] = state->next_fd + 1;
    state->next_fd += 2;
    add_event(K_PIPE2, fds[0], fds[1], flags);
    return 0;
}

static int64_t k_fork(void *ctx) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    int64_t result = next_value(&state->scripts[K_FORK]);
    add_event(K_FORK, result, 0, 0);
    return result;
}

static int64_t k_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    copy_text(state->exec_path, sizeof state->exec_path, path);
    state->exec_argv = argv;
    state->exec_environment = envp;
    add_event(K_EXECVE, argv != NULL && argv[0] != NULL ? 1 : 0, envp != NULL ? 1 : 0, 0);
    return next_value(&state->scripts[K_EXECVE]);
}

static int64_t k_exit(void *ctx, int32_t code) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_EXIT, code, 0, 0);
    return next_value(&state->scripts[K_EXIT]);
}

static int64_t k_close(void *ctx, int64_t descriptor) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_CLOSE, descriptor, 0, 0);
    return next_value(&state->scripts[K_CLOSE]);
}

static int64_t k_close_range(void *ctx, uint32_t first, uint32_t last, int32_t flags) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_CLOSE_RANGE, (int64_t)first, (int64_t)last, flags);
    return next_value(&state->scripts[K_CLOSE_RANGE]);
}

static int64_t k_getrlimit(void *ctx, int32_t resource, struct rlimit *limit) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    int64_t result = next_value(&state->scripts[K_GETRLIMIT]);
    add_event(K_GETRLIMIT, resource, 0, result);
    if (result < 0) {
        return result;
    }
    limit->rlim_cur = (rlim_t)state->rlimit_value;
    limit->rlim_max = (rlim_t)state->rlimit_value;
    return 0;
}

static int64_t k_setrlimit(void *ctx, int32_t resource, const struct rlimit *limit) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_SETRLIMIT, resource, (int64_t)limit->rlim_cur, (int64_t)limit->rlim_max);
    return next_value(&state->scripts[K_SETRLIMIT]);
}

static int64_t k_fcntl(void *ctx, int32_t descriptor, int32_t command, int32_t argument) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_FCNTL, descriptor, command, argument);
    return next_value(&state->scripts[K_FCNTL]);
}

static int64_t k_read(void *ctx, int32_t descriptor, void *buffer, size_t capacity) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    int64_t result = next_value(&state->scripts[K_READ]);
    add_event(K_READ, descriptor, (int64_t)capacity, result);
    if (result <= 0) {
        return result;
    }
    size_t count = (uint64_t)result < capacity ? (size_t)result : capacity;
    for (size_t index = 0; index < count; index++) {
        size_t source = state->read_data_count == 0u ? 0u : index % state->read_data_count;
        ((unsigned char *)buffer)[index] = state->read_data_count == 0u ? 0u : state->read_data[source];
    }
    return (int64_t)count;
}

static int64_t k_write(void *ctx, int32_t descriptor, const void *buffer, size_t length) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    int64_t written = 0;
    if (length >= sizeof(int64_t)) {
        memcpy(&written, buffer, sizeof(int64_t));
    }
    add_event(K_WRITE, descriptor, (int64_t)length, written);
    int64_t result = next_value(&state->scripts[K_WRITE]);
    if (result < 0) {
        return result;
    }
    return result > (int64_t)length ? (int64_t)length : result;
}

static int64_t k_open(void *ctx, const char *path, int32_t flags, int32_t mode) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    copy_text(state->open_path, sizeof state->open_path, path);
    add_event(K_OPEN, flags, mode, 0);
    return next_value(&state->scripts[K_OPEN]);
}

static int64_t k_dup2(void *ctx, int64_t old_fd, int64_t new_fd) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_DUP2, old_fd, new_fd, 0);
    return next_value(&state->scripts[K_DUP2]);
}

static int64_t k_fchdir(void *ctx, int32_t descriptor) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_FCHDIR, descriptor, 0, 0);
    return next_value(&state->scripts[K_FCHDIR]);
}

static int64_t k_setpgid(void *ctx, int64_t pid, int64_t pgid) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_SETPGID, pid, pgid, 0);
    return next_value(&state->scripts[K_SETPGID]);
}

static int64_t k_prctl(void *ctx, int32_t option, int64_t argument) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_PRCTL, option, argument, 0);
    return next_value(&state->scripts[K_PRCTL]);
}

static int64_t k_sigprocmask_reset(void *ctx) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_SIGPROCMASK_RESET, 0, 0, 0);
    return next_value(&state->scripts[K_SIGPROCMASK_RESET]);
}

static int64_t k_sigaction_default(void *ctx, int32_t signal_number) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_SIGACTION_DEFAULT, signal_number, 0, 0);
    return next_value(&state->scripts[K_SIGACTION_DEFAULT]);
}

static int64_t k_kill(void *ctx, int64_t pid, int32_t signal_number) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_KILL, pid, signal_number, 0);
    return next_value(&state->scripts[K_KILL]);
}

static int64_t k_wait4(void *ctx, int64_t pid, int32_t options, pproc_wait_t *out) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    int64_t result = next_value(&state->scripts[K_WAIT4]);
    add_event(K_WAIT4, pid, options, result);
    if (result > 0 && out != NULL) {
        out->status = (int32_t)state->wait_status;
        out->user_time_us = state->wait_user_us;
        out->system_time_us = state->wait_sys_us;
        out->max_rss_bytes = state->wait_rss_bytes;
    }
    return result;
}

static int64_t k_waitid(void *ctx, int64_t id_type, int64_t identifier, int32_t options) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_WAITID, id_type, identifier, options);
    return next_value(&state->scripts[K_WAITID]);
}

static int64_t k_pidfd_open(void *ctx, int64_t pid, int32_t flags) {
    kit_state_t *state = pproc_kit_state();
    (void)check_context(state, ctx);
    add_event(K_PIDFD_OPEN, pid, flags, 0);
    return next_value(&state->scripts[K_PIDFD_OPEN]);
}

const pproc_sys_t pproc_kit_sys = {
    k_getpid, k_getppid, k_pipe2, k_fork, k_execve, k_exit, k_close, k_close_range,
    k_getrlimit, k_setrlimit, k_fcntl, k_read, k_write, k_open, k_dup2, k_fchdir,
    k_setpgid, k_prctl, k_sigprocmask_reset, k_sigaction_default, k_kill, k_wait4,
    k_waitid, k_pidfd_open
};

void pproc_kit_set(int kind, const int64_t *values, size_t count) {
    kit_state_t *state = pproc_kit_state();
    if (kind <= 0 || kind >= K_KIND_COUNT) {
        return;
    }
    if (count > K_SCRIPT_MAX) {
        count = K_SCRIPT_MAX;
    }
    memcpy(state->scripts[kind].values, values, count * sizeof *values);
    state->scripts[kind].count = count;
    state->scripts[kind].calls = 0;
}

void pproc_kit_reset(void) {
    memset(&kit_storage, 0, sizeof kit_storage);
    kit_storage.next_fd = K_FIRST_FD;
    kit_storage.wait_user_us = 1000u;
    kit_storage.wait_sys_us = 2000u;
    kit_storage.wait_rss_bytes = 4096u;
    kit_storage.rlimit_value = K_RLIMIT_VALUE;
    for (size_t index = 0; index < sizeof KIT_DEFAULTS / sizeof KIT_DEFAULTS[0]; index++) {
        int64_t value = KIT_DEFAULTS[index].value;
        pproc_kit_set(KIT_DEFAULTS[index].kind, &value, 1u);
    }
}

size_t pproc_kit_count(int kind) {
    size_t count = 0;
    for (size_t index = 0; index < kit_storage.event_count; index++) {
        count += kit_storage.events[index].kind == kind;
    }
    return count;
}

size_t pproc_kit_nth(int kind, size_t target) {
    for (size_t index = 0; index < kit_storage.event_count; index++) {
        if (kit_storage.events[index].kind == kind) {
            if (target == 0u) {
                return index;
            }
            target--;
        }
    }
    return K_EVENT_MAX;
}

int pproc_kit_matches(const int *kinds, size_t count) {
    if (count != kit_storage.event_count) {
        return 0;
    }
    for (size_t index = 0; index < count; index++) {
        if (kit_storage.events[index].kind != kinds[index]) {
            return 0;
        }
    }
    return 1;
}

size_t pproc_kit_closed(int64_t *values, size_t capacity) {
    size_t count = 0;
    for (size_t index = 0; index < kit_storage.event_count && count < capacity; index++) {
        if (kit_storage.events[index].kind == K_CLOSE) {
            values[count++] = kit_storage.events[index].first;
        }
    }
    return count;
}

void pproc_kit_set_read_data(const void *bytes, size_t count) {
    if (count > K_DATA_MAX) {
        count = K_DATA_MAX;
    }
    memcpy(kit_storage.read_data, bytes, count);
    kit_storage.read_data_count = count;
}
