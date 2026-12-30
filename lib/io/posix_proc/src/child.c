#include <asm/fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>

#include "lib/base/core/units.h"
#include "lib/io/posix_proc/src/internal.h"

enum {
    PPROC_SIGNAL_MAX = 64,
    PPROC_SIGNAL_RESERVED_FIRST = 32,
    PPROC_SIGNAL_RESERVED_SECOND = 33,
    PPROC_FIRST_BESIDE_STDIO = STDERR_FILENO + 1,
    PPROC_EXIT_NOT_STARTED = 127
};

static bool signal_valid(int32_t signal_number) {
    return signal_number != SIGKILL && signal_number != SIGSTOP &&
           signal_number != PPROC_SIGNAL_RESERVED_FIRST && signal_number != PPROC_SIGNAL_RESERVED_SECOND;
}

static int64_t child_default_signals(const pproc_child_args_t *args) {
    for (int32_t signal_number = 1; signal_number <= PPROC_SIGNAL_MAX; signal_number++) {
        if (!signal_valid(signal_number)) {
            continue;
        }
        int64_t result = args->sys->sigaction_default(args->sys_ctx, signal_number);
        if (result < 0) {
            return pproc_error_of(result);
        }
    }
    return 0;
}

static int64_t child_reset_signals(const pproc_child_args_t *args) {
    int64_t error = pproc_error_of(args->sys->sigprocmask_reset(args->sys_ctx));
    if (error != 0) {
        return error;
    }
    return child_default_signals(args);
}

static int64_t child_pdeathsig(const pproc_child_args_t *args) {
    int64_t error = pproc_error_of(args->sys->prctl(args->sys_ctx, PR_SET_PDEATHSIG, SIGKILL));
    if (error != 0) {
        return error;
    }
    int64_t parent = args->sys->getppid(args->sys_ctx);
    if (parent < 0) {
        return pproc_error_of(parent);
    }
    return parent == args->parent_pid ? 0 : ESRCH;
}

static int64_t child_group_cwd(const pproc_child_args_t *args) {
    int64_t error = pproc_error_of(args->sys->setpgid(args->sys_ctx, 0, 0));
    if (error != 0) {
        return error;
    }
    return pproc_error_of(args->sys->fchdir(args->sys_ctx, args->spec->cwd_fd));
}

static int64_t child_input(const pproc_child_args_t *args) {
    int64_t source = args->in_read;
    if (source < 0) {
        source = args->sys->open(args->sys_ctx, "/dev/null", O_RDONLY, 0);
    }
    if (source < 0) {
        return pproc_error_of(source);
    }
    return pproc_error_of(args->sys->dup2(args->sys_ctx, source, STDIN_FILENO));
}

static int64_t child_stdio(const pproc_child_args_t *args) {
    int64_t error = child_input(args);
    if (error == 0) {
        error = pproc_error_of(args->sys->dup2(args->sys_ctx, args->out_write, STDOUT_FILENO));
    }
    if (error == 0) {
        error = pproc_error_of(args->sys->dup2(args->sys_ctx, args->err_write, STDERR_FILENO));
    }
    return error;
}

static int64_t child_apply_one(const pproc_child_args_t *args, int32_t resource, uint64_t value) {
    struct rlimit limit;
    limit.rlim_cur = (rlim_t)value;
    limit.rlim_max = (rlim_t)value;
    return pproc_error_of(args->sys->setrlimit(args->sys_ctx, resource, &limit));
}

static uint64_t child_cpu_seconds(uint64_t cpu_ms) {
    return cpu_ms / CORE_MILLIS_PER_SECOND + (cpu_ms % CORE_MILLIS_PER_SECOND != 0u ? 1u : 0u);
}

static int64_t child_apply_limits(const pproc_child_args_t *args) {
    const pproc_limits_t *limits = &args->spec->limits;
    int64_t error = 0;
    if (limits->memory_bytes != 0u) {
        error = child_apply_one(args, RLIMIT_AS, limits->memory_bytes);
    }
    if (error == 0 && limits->cpu_ms != 0u) {
        error = child_apply_one(args, RLIMIT_CPU, child_cpu_seconds(limits->cpu_ms));
    }
    if (error == 0 && limits->process_count != 0u) {
        error = child_apply_one(args, RLIMIT_NPROC, limits->process_count);
    }
    if (error == 0) {
        error = child_apply_one(args, RLIMIT_CORE, 0u);
    }
    return error;
}

static int64_t child_close_loop(const pproc_child_args_t *args, uint32_t first, uint32_t last) {
    int64_t end = last;
    if (last == UINT32_MAX) {
        struct rlimit limit;
        int64_t error = pproc_error_of(args->sys->getrlimit(args->sys_ctx, RLIMIT_NOFILE, &limit));
        if (error != 0) return error;
        end = limit.rlim_cur > (rlim_t)UINT32_MAX ? (int64_t)UINT32_MAX : (int64_t)limit.rlim_cur;
    }
    for (int64_t number = first; number <= end; number++) {
        if (number != args->error_write) {
            (void)args->sys->close(args->sys_ctx, number);
        }
    }
    return 0;
}

static int64_t child_close_span(const pproc_child_args_t *args, uint32_t first, uint32_t last) {
    if (first > last) {
        return 0;
    }
    int64_t result = args->sys->close_range(args->sys_ctx, first, last, 0);
    if (result >= 0) {
        return 0;
    }
    if (result != -(int64_t)ENOSYS) {
        return pproc_error_of(result);
    }
    return child_close_loop(args, first, last);
}

static int64_t child_close_others(const pproc_child_args_t *args) {
    int64_t error = 0;
    if (args->error_write > PPROC_FIRST_BESIDE_STDIO) {
        error = child_close_span(args, PPROC_FIRST_BESIDE_STDIO, (uint32_t)args->error_write - 1u);
    }
    if (error == 0) {
        error = child_close_span(args, (uint32_t)args->error_write + 1u, UINT32_MAX);
    }
    return error;
}

static int64_t child_prepare(const pproc_child_args_t *args) {
    int64_t error = child_reset_signals(args);
    if (error == 0) {
        error = child_pdeathsig(args);
    }
    if (error == 0) {
        error = child_group_cwd(args);
    }
    if (error == 0) {
        error = child_stdio(args);
    }
    if (error == 0) {
        error = child_apply_limits(args);
    }
    if (error == 0) {
        error = child_close_others(args);
    }
    return error;
}

static int64_t child_report(const pproc_child_args_t *args, int64_t error_number) {
    int64_t reported = error_number;
    (void)args->sys->write(args->sys_ctx, args->error_write, &reported, sizeof reported);
    return args->sys->exit(args->sys_ctx, PPROC_EXIT_NOT_STARTED);
}

int64_t pproc_child_run(pproc_child_args_t *args) {
    int64_t error = child_prepare(args);
    if (error == 0) {
        int64_t result = args->sys->execve(args->sys_ctx, args->spec->program, args->spec->argv,
                                           args->spec->environment);
        if (result > 0) {
            return result;
        }
        error = result < 0 ? pproc_error_of(result) : EIO;
    }
    return child_report(args, error);
}
