#include <asm/fcntl.h>
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/boxrun/src/boxrun_parts.h"

enum { BOXRUN_STREAMS = 3, BOXRUN_ANSWER = 3, BOXRUN_HEARING = 4, BOXRUN_FIRST_FOREIGN = 5, BOXRUN_ENDS = 2 };

extern char **environ;

static const pproc_sys_t *const boxrun_sys = &pproc_sys_libc;
static void *(*const volatile wipe_with)(void *, int, size_t) = memset;

void boxrun_forget_environment(void) {
    static char *none[] = {NULL};
    for (char **entry = environ; entry != NULL && *entry != NULL; entry++) {
        (void)wipe_with(*entry, 0, strlen(*entry));
    }
    environ = none;
}

static bool boxrun_move(int64_t from, int32_t target) {
    return boxrun_sys->dup2(NULL, from, target) >= 0 && boxrun_sys->fcntl(NULL, target, F_SETFD, FD_CLOEXEC) >= 0;
}

static bool boxrun_keep_both_ends(const int32_t ends[BOXRUN_ENDS]) {
    int64_t spare = BOXRUN_FIRST_FOREIGN;
    for (int32_t end = 0; end < BOXRUN_ENDS; end++) {
        spare = ends[end] >= spare ? (int64_t)ends[end] + 1 : spare;
    }
    return boxrun_sys->dup2(NULL, ends[0], spare) >= 0 && boxrun_sys->dup2(NULL, ends[1], spare + 1) >= 0
           && boxrun_move(spare, BOXRUN_HEARING) && boxrun_move(spare + 1, BOXRUN_ANSWER);
}

static bool boxrun_own_streams(void) {
    int64_t null = boxrun_sys->open(NULL, "/dev/null", O_RDWR, 0);
    for (int64_t stream = 0; stream < BOXRUN_STREAMS && null >= 0; stream++) {
        null = boxrun_sys->dup2(NULL, null, stream) < 0 ? -1 : null;
    }
    return null >= 0 && boxrun_sys->close_range(NULL, BOXRUN_FIRST_FOREIGN, UINT32_MAX, 0) >= 0;
}

bool boxrun_own_signals(void) {
    return boxrun_sys->sigaction_default(NULL, SIGCHLD) >= 0 && boxrun_sys->sigprocmask_reset(NULL) >= 0;
}

static bool boxrun_alone(const int32_t ends[BOXRUN_ENDS]) {
    return boxrun_sys->setpgid(NULL, 0, 0) >= 0 && boxrun_own_signals() && boxrun_keep_both_ends(ends) && boxrun_own_streams() && chdir("/") == 0;
}

static int32_t boxrun_child(boxrun *run, const int32_t ends[BOXRUN_ENDS]) {
    int32_t code;
    uint8_t byte;
    if (!boxrun_alone(ends)) {
        return BOXRUN_NO_ANSWER;
    }
    boxrun_forget_environment();
    code = boxrun_begin(run);
    byte = BOXRUN_NO_ANSWER;
    if (code >= 0 && !core_narrow_u8((uint64_t)code, &byte)) byte = BOXRUN_NO_ANSWER;
    (void)boxrun_sys->write(NULL, BOXRUN_ANSWER, &byte, sizeof byte);
    (void)boxrun_sys->close(NULL, BOXRUN_ANSWER);
    return code == BOXRUN_OK ? boxrun_turns(run) : code;
}

static int32_t boxrun_hear(int32_t answer) {
    uint8_t byte = 0;
    int64_t bytes;
    do {
        bytes = boxrun_sys->read(NULL, answer, &byte, sizeof byte);
    } while (bytes == -(int64_t)EINTR);
    (void)boxrun_sys->close(NULL, answer);
    return bytes == (int64_t)sizeof byte ? byte : BOXRUN_NO_ANSWER;
}

int32_t boxrun_detach(boxrun *run) {
    int32_t ends[2];
    int64_t child;
    if (boxrun_sys->pipe2(NULL, ends, O_CLOEXEC) < 0) {
        return BOXRUN_NO_ANSWER;
    }
    child = boxrun_sys->fork(NULL);
    if (child == 0) {
        (void)boxrun_sys->exit(NULL, boxrun_child(run, ends));
    }
    (void)boxrun_sys->close(NULL, ends[1]);
    return boxrun_hear(ends[0]);
}
