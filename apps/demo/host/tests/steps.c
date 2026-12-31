#include "apps/demo/host/tests/steps.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/reg.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>

#include "apps/demo/host/tests/life.h"

extern int32_t kill(pid_t process, int32_t signal_number);

enum { CALL_STOP = SIGTRAP | 0x80, REGISTER_BYTES = 8, SAID_FILES = 2, MS_PER_S = 1000, NS_PER_MS = 1000000 };

typedef struct walk {
    int32_t process;
    int32_t signal_number;
    steps_order order;
    steps_seen seen;
    uint32_t left;
    uint64_t until_ms;
    bool exchanged;
} walk;

static const int64_t leaving_a_trace[] = {SYS_write,     SYS_pwrite64, SYS_writev,  SYS_fsync, SYS_fdatasync, SYS_rename, SYS_renameat,
                                          SYS_renameat2, SYS_unlinkat, SYS_openat,  SYS_mkdirat, SYS_ftruncate, SYS_sendto, SYS_sendmsg,
                                          SYS_accept4,   SYS_shutdown, SYS_close,   SYS_munmap, SYS_madvise};
static const int64_t writing_files[] = {SYS_write, SYS_pwrite64, SYS_fsync, SYS_fdatasync, SYS_rename, SYS_renameat, SYS_renameat2, SYS_ftruncate};

static uint64_t now_ms(void) {
    struct timespec now;
    if (timespec_get(&now, TIME_UTC) != TIME_UTC) return UINT64_MAX;
    return (uint64_t)now.tv_sec * MS_PER_S + (uint64_t)now.tv_nsec / NS_PER_MS;
}

static bool is_one_of(int64_t call, const int64_t *calls, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (calls[index] == call) return true;
    }
    return false;
}

static bool begins_a_call(int32_t process, int64_t *call) {
    errno = 0;
    *call = ptrace(PTRACE_PEEKUSER, process, REGISTER_BYTES * ORIG_RAX, NULL);
    return ptrace(PTRACE_PEEKUSER, process, REGISTER_BYTES * RAX, NULL) == -ENOSYS;
}

static bool writes_a_file(int32_t process, int64_t call) {
    if (!is_one_of(call, writing_files, sizeof writing_files / sizeof writing_files[0])) return false;
    return call != SYS_write || ptrace(PTRACE_PEEKUSER, process, REGISTER_BYTES * RDI, NULL) > SAID_FILES;
}

static bool next_stop(walk *now) {
    int status = 0;
    if (ptrace(PTRACE_SYSCALL, now->process, NULL, (intptr_t)now->signal_number) != 0) return false;
    if (waitpid(now->process, &status, __WALL) != now->process) return false;
    now->seen.by_itself = !WIFSTOPPED(status);
    if (now->seen.by_itself) now->seen.code = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
    now->signal_number = now->seen.by_itself ? 0 : WSTOPSIG(status);
    return !now->seen.by_itself;
}

static bool has_ended(const steps_order *order) {
    const char *words = life_words();
    if (order->until_ready) return strstr(words, "\nready\n") != NULL;
    return strstr(words, "exchanged; requests waited") != NULL || strstr(words, "back to the application before") != NULL;
}

static bool is_exchanged(const walk *now, int64_t call) {
    return now->exchanged || (call == SYS_write && has_ended(&now->order));
}

static bool begin(int32_t process) {
    int status = 0;
    if (process <= 0 || waitpid(process, &status, __WALL) != process || !WIFSTOPPED(status)) return false;
    return ptrace(PTRACE_SETOPTIONS, process, NULL, (intptr_t)(PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL)) == 0;
}

static bool is_counted(walk *now, int64_t call) {
    steps_order *order = &now->order;
    if (call == SYS_memfd_create && order->files_before > 0) order->files_before--;
    if (call == SYS_openat && order->files_before == 0) order->from_its_opening = false;
    if (order->files_before > 0 || order->from_its_opening) return false;
    if (order->harm == STEPS_FAIL || order->harm == STEPS_FULL) return writes_a_file(now->process, call);
    return order->every_call || is_one_of(call, leaving_a_trace, sizeof leaving_a_trace / sizeof leaving_a_trace[0]);
}

static void refuse_call(walk *now, int64_t failure) {
    if (ptrace(PTRACE_POKEUSER, now->process, REGISTER_BYTES * ORIG_RAX, (int64_t)-1) != 0 || !next_stop(now)) return;
    now->signal_number = 0;
    if (ptrace(PTRACE_POKEUSER, now->process, REGISTER_BYTES * RAX, failure) != 0) now->until_ms = 0;
}

static void harm(walk *now, int64_t call) {
    const steps_harm how = now->order.harm;
    bool first = !now->seen.harmed;
    now->seen.harmed = true;
    if (first) now->until_ms = now_ms() + now->order.runs_on_ms;
    if (how == STEPS_STOP && first && kill(now->process, SIGTERM) != 0) now->until_ms = 0;
    if (how == STEPS_FAIL && first) refuse_call(now, -EIO);
    if (how == STEPS_FULL && call != SYS_ftruncate) refuse_call(now, -ENOSPC);
}

static void take_stop(walk *now) {
    int64_t call = 0;
    if (now->signal_number != CALL_STOP) return;
    now->signal_number = 0;
    if (!begins_a_call(now->process, &call) || !is_counted(now, call)) return;
    now->seen.calls++;
    if (now->order.counted != NULL) *now->order.counted = now->seen.calls;
    if (!now->seen.harmed) now->exchanged = is_exchanged(now, call);
    if (now->exchanged && !now->seen.harmed) now->left--;
    if (now->seen.calls >= now->order.harm_at) harm(now, call);
}

static bool goes_on(const walk *now) {
    return now->seen.harmed ? now_ms() < now->until_ms : now->left > 0;
}

steps_seen steps_follow(int32_t process, steps_order order) {
    static walk now;
    now = (walk){.process = process, .order = order, .left = order.after_exchange};
    if (!begin(process)) return now.seen;
    while (goes_on(&now) && next_stop(&now)) take_stop(&now);
    now.seen.ended = now.seen.by_itself || (kill(process, SIGKILL) == 0 && waitpid(process, NULL, __WALL) == process);
    return now.seen;
}
