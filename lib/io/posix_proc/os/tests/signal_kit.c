#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "lib/io/posix_proc/os/tests/signal_kit.h"

static volatile sig_atomic_t pipe_signals;
static struct sigaction saved_action;
static sigset_t outer_mask;
static sigset_t inner_mask;

static void count_pipe_signal(int signal_number) {
    (void)signal_number;
    pipe_signals++;
}

static int32_t make_pipe_set(sigset_t *set) {
    if (sigemptyset(set) != 0) {
        return -1;
    }
    return sigaddset(set, SIGPIPE);
}

int32_t pproc_sigkit_install_counter(void) {
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = count_pipe_signal;
    pipe_signals = 0;
    return sigaction(SIGPIPE, &action, &saved_action);
}

int32_t pproc_sigkit_set_default(void) {
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = SIG_DFL;
    return sigaction(SIGPIPE, &action, NULL);
}

int32_t pproc_sigkit_drain_pending(void) {
    sigset_t only_pipe;
    const struct timespec no_time = {0, 0};
    if (make_pipe_set(&only_pipe) != 0) {
        return -1;
    }
    while (sigtimedwait(&only_pipe, NULL, &no_time) < 0 && errno == EINTR) {
    }
    return 0;
}

int32_t pproc_sigkit_restore_action(void) {
    return sigaction(SIGPIPE, &saved_action, NULL);
}

int32_t pproc_sigkit_count(void) {
    return (int32_t)pipe_signals;
}

void pproc_sigkit_reset_count(void) {
    pipe_signals = 0;
}

int32_t pproc_sigkit_unblock_outer(void) {
    sigset_t only_pipe;
    if (make_pipe_set(&only_pipe) != 0) {
        return -1;
    }
    return sigprocmask(SIG_UNBLOCK, &only_pipe, &outer_mask);
}

int32_t pproc_sigkit_restore_outer(void) {
    return sigprocmask(SIG_SETMASK, &outer_mask, NULL);
}

int32_t pproc_sigkit_block_inner(void) {
    sigset_t only_pipe;
    if (make_pipe_set(&only_pipe) != 0) {
        return -1;
    }
    return sigprocmask(SIG_BLOCK, &only_pipe, &inner_mask);
}

int32_t pproc_sigkit_restore_inner(void) {
    return sigprocmask(SIG_SETMASK, &inner_mask, NULL);
}

int32_t pproc_sigkit_is_pending(void) {
    sigset_t waiting;
    memset(&waiting, 0, sizeof waiting);
    if (sigpending(&waiting) != 0) {
        return -1;
    }
    return sigismember(&waiting, SIGPIPE);
}

int32_t pproc_sigkit_is_blocked(void) {
    sigset_t current;
    memset(&current, 0, sizeof current);
    if (sigprocmask(SIG_BLOCK, NULL, &current) != 0) {
        return -1;
    }
    return sigismember(&current, SIGPIPE);
}
