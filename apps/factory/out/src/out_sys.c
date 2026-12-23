#include <bits/types/siginfo_t.h>
#include <bits/types/sigset_t.h>
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "apps/factory/out/src/out_internal.h"

extern int32_t sigemptyset(sigset_t *set);
extern int32_t sigaddset(sigset_t *set, int32_t signo);
extern int32_t sigprocmask(int32_t how, const sigset_t *set, sigset_t *oldset);
extern int32_t sigtimedwait(const sigset_t *set, siginfo_t *info, const struct timespec *timeout);

enum { FOUT_SIG_BLOCK = 0 };

static const char fout_usage[] =
    "usage: factory-out --socket S --hosts H --log L --proxy P -- PROGRAM ARGUMENT...\n";
static fout_state_t fout_main_state;

static int64_t fout_sys_block(void *ctx) {
    (void)ctx;
    sigset_t mask;
    if (sigemptyset(&mask) != 0) {
        return -(int64_t)errno;
    }
    if (sigaddset(&mask, SIGTERM) != 0 || sigaddset(&mask, SIGINT) != 0) {
        return -(int64_t)errno;
    }
    return sigprocmask(FOUT_SIG_BLOCK, &mask, NULL) == 0 ? 0 : -(int64_t)errno;
}

static int64_t fout_sys_poll(void *ctx) {
    (void)ctx;
    sigset_t mask;
    struct timespec zero = {0, 0};
    siginfo_t info;
    if (sigemptyset(&mask) != 0) {
        return -(int64_t)errno;
    }
    if (sigaddset(&mask, SIGTERM) != 0 || sigaddset(&mask, SIGINT) != 0) {
        return -(int64_t)errno;
    }
    int32_t got = sigtimedwait(&mask, &info, &zero);
    if (got < 0) {
        return errno == EAGAIN ? 0 : -(int64_t)errno;
    }
    return (int64_t)got;
}

const out_sys_t fout_sys_libc = {fout_sys_block, fout_sys_poll};

int32_t fout_main(int32_t argc, char *const *argv, char *const *envp) {
    fout_world_t world = {&pproc_sys_libc, NULL, &punix_sys_libc, NULL, &fout_sys_libc, NULL, envp};
    fout_options_t options;
    if (!fout_options_read(argc, argv, &options)) {
        (void)fout_write_all(&world, 2, fout_usage, strlen(fout_usage));
        return FOUT_EXIT_USAGE;
    }
    int64_t code = fout_run(&fout_main_state, &world, &options);
    int32_t exit_code = 0;
    return pproc_int32_of(code, &exit_code) ? exit_code : FOUT_EXIT_FAIL;
}
