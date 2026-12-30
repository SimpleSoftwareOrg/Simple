#include "apps/demo/host/tests/steps.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/reg.h>
#include <sys/syscall.h>
#include <sys/wait.h>

#include "apps/demo/host/tests/life.h"

extern int kill(pid_t process, int signal_number);

enum { CALL_STOP = SIGTRAP | 0x80, REGISTER_BYTES = 8 };

static const int64_t leaving_a_trace[] = {SYS_write,     SYS_pwrite64, SYS_writev,  SYS_fsync, SYS_fdatasync, SYS_rename, SYS_renameat,
                                          SYS_renameat2, SYS_unlinkat, SYS_openat,  SYS_mkdirat, SYS_ftruncate, SYS_sendto, SYS_sendmsg,
                                          SYS_accept4,   SYS_shutdown, SYS_close,   SYS_munmap, SYS_madvise};

static bool leaves_a_trace(int64_t call) {
    for (size_t index = 0; index < sizeof leaving_a_trace / sizeof leaving_a_trace[0]; index++) {
        if (leaving_a_trace[index] == call) return true;
    }
    return false;
}

static bool begins_a_call(int32_t process, int64_t *call) {
    errno = 0;
    *call = ptrace(PTRACE_PEEKUSER, process, REGISTER_BYTES * ORIG_RAX, NULL);
    return ptrace(PTRACE_PEEKUSER, process, REGISTER_BYTES * RAX, NULL) == -ENOSYS;
}

static bool next_stop(int32_t process, int32_t *signal_number) {
    int status = 0;
    if (ptrace(PTRACE_SYSCALL, process, NULL, (intptr_t)*signal_number) != 0) return false;
    if (waitpid(process, &status, __WALL) != process || !WIFSTOPPED(status)) return false;
    *signal_number = WSTOPSIG(status);
    return true;
}

static bool is_exchanged(int64_t call, bool before) {
    return before || (call == SYS_write && strstr(life_words(), "exchanged; requests waited") != NULL);
}

static bool begin(int32_t process) {
    int status = 0;
    if (process <= 0 || waitpid(process, &status, __WALL) != process || !WIFSTOPPED(status)) return false;
    return ptrace(PTRACE_SETOPTIONS, process, NULL, (intptr_t)(PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL)) == 0;
}

static bool is_counted(int32_t process, steps_order *order, int64_t *call) {
    if (!begins_a_call(process, call)) return false;
    if (*call == SYS_memfd_create && order->files_before > 0) order->files_before--;
    if (*call == SYS_openat && order->files_before == 0) order->from_its_opening = false;
    return order->files_before == 0 && !order->from_its_opening && (order->every_call || leaves_a_trace(*call));
}

steps_seen steps_follow(int32_t process, steps_order order) {
    steps_seen seen = {.calls = 0};
    uint32_t left = order.after_exchange;
    int32_t signal_number = 0;
    bool exchanged = false;
    if (!begin(process)) return seen;
    while (left > 0 && !seen.killed && next_stop(process, &signal_number)) {
        int64_t call = 0;
        if (signal_number != CALL_STOP) continue;
        signal_number = 0;
        if (!is_counted(process, &order, &call)) continue;
        seen.calls++;
        exchanged = is_exchanged(call, exchanged);
        if (exchanged) left--;
        seen.killed = seen.calls == order.kill_at;
    }
    seen.ended = kill(process, SIGKILL) == 0 && waitpid(process, NULL, __WALL) == process;
    return seen;
}
