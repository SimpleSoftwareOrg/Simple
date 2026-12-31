#include "apps/demo/host/tests/steps.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/reg.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/host/tests/life.h"

extern int32_t kill(pid_t process, int32_t signal_number);

enum { CALL_STOP = SIGTRAP | 0x80, REGISTER_BYTES = 8, SAID_FILES = 2 };

typedef struct walk {
    int32_t process;
    int32_t signal_number;
    steps_order order;
    steps_seen seen;
    uint32_t left;
    uint32_t runs_on;
    uint32_t rests_on;
    bool exchanged;
    bool rests;
} walk;

static walk followed;

static const int64_t leaving_a_trace[] = {SYS_write,     SYS_pwrite64, SYS_writev,  SYS_fsync, SYS_fdatasync, SYS_rename, SYS_renameat,
                                          SYS_renameat2, SYS_unlinkat, SYS_openat,  SYS_mkdirat, SYS_ftruncate, SYS_sendto, SYS_sendmsg,
                                          SYS_accept4,   SYS_shutdown, SYS_close,   SYS_munmap, SYS_madvise};
static const int64_t sleeping[] = {SYS_nanosleep, SYS_clock_nanosleep};
static const int64_t writing_files[] = {SYS_write, SYS_pwrite64, SYS_fsync, SYS_fdatasync, SYS_rename, SYS_renameat, SYS_renameat2, SYS_ftruncate};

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

static bool goes_to_rest(int32_t process, int64_t call) {
    if (is_one_of(call, sleeping, sizeof sleeping / sizeof sleeping[0])) return true;
    return call == SYS_poll && ptrace(PTRACE_PEEKUSER, process, REGISTER_BYTES * RDX, NULL) > 0;
}

static bool goes_on_to_a_stop(const walk *now) {
    return ptrace(PTRACE_SYSCALL, now->process, NULL, (intptr_t)now->signal_number) == 0;
}

static bool take_status(walk *now, int32_t status) {
    now->seen.by_itself = !WIFSTOPPED(status);
    if (now->seen.by_itself) now->seen.code = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
    now->signal_number = now->seen.by_itself ? 0 : WSTOPSIG(status);
    return !now->seen.by_itself;
}

static bool next_stop(walk *now) {
    int status = 0;
    if (!goes_on_to_a_stop(now) || waitpid(now->process, &status, __WALL) != now->process) return false;
    return take_status(now, status);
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
    if (ptrace(PTRACE_POKEUSER, now->process, REGISTER_BYTES * RAX, failure) != 0) now->runs_on = 0;
}

static void harm(walk *now, int64_t call) {
    const steps_harm how = now->order.harm;
    bool first = !now->seen.harmed;
    now->seen.harmed = true;
    if (first) now->runs_on = now->order.runs_on;
    if (first) now->rests_on = now->order.rests_on;
    if (how == STEPS_STOP && first && kill(now->process, SIGTERM) != 0) now->runs_on = 0;
    if (how == STEPS_FAIL && first) refuse_call(now, -EIO);
    if (how == STEPS_FULL && call != SYS_ftruncate) refuse_call(now, -ENOSPC);
}

static void tell(const walk *now, char what) {
    if (now->order.told > 0 && write(now->order.told, &what, 1) != 1) errno = 0;
}

static bool waited_for_nothing(const walk *now) {
    return now->rests && ptrace(PTRACE_PEEKUSER, now->process, REGISTER_BYTES * RAX, NULL) == 0;
}

static bool takes_a_call(walk *now, int64_t *call) {
    if (now->signal_number != CALL_STOP) return false;
    now->signal_number = 0;
    if (begins_a_call(now->process, call)) {
        now->rests = goes_to_rest(now->process, *call);
        if (now->rests) tell(now, STEPS_TOLD_REST);
        return true;
    }
    if (*call == SYS_listen) tell(now, STEPS_TOLD_REST);
    if (now->rests_on > 0 && waited_for_nothing(now)) now->rests_on--;
    return false;
}

static void count_call(walk *now) {
    now->seen.calls++;
    if (now->order.counted != NULL) *now->order.counted = now->seen.calls;
    tell(now, STEPS_TOLD_STEP);
}

static void take_stop(walk *now) {
    int64_t call = 0;
    if (!takes_a_call(now, &call)) return;
    if (now->runs_on > 0) now->runs_on--;
    if (!is_counted(now, call)) return;
    count_call(now);
    if (!now->seen.harmed) now->exchanged = is_exchanged(now, call);
    if (now->exchanged && !now->seen.harmed) now->left--;
    if (now->seen.calls >= now->order.harm_at) harm(now, call);
}

static bool goes_on(const walk *now) {
    return now->seen.harmed ? now->runs_on > 0 && now->rests_on > 0 : now->left > 0;
}

steps_seen steps_follow(int32_t process, steps_order order) {
    walk *now = &followed;
    *now = (walk){.process = process, .order = order, .left = order.after_exchange};
    if (!begin(process)) return now->seen;
    while (goes_on(now) && next_stop(now)) take_stop(now);
    now->seen.ended = now->seen.by_itself || (kill(process, SIGKILL) == 0 && waitpid(process, NULL, __WALL) == process);
    return now->seen;
}

bool steps_begin(int32_t process) {
    followed = (walk){.process = process};
    return begin(process);
}

bool steps_until_said(const char *text) {
    int64_t call = 0;
    while (strstr(life_words(), text) == NULL) {
        if (!next_stop(&followed)) return false;
        if (takes_a_call(&followed, &call)) continue;
    }
    return true;
}

bool steps_until_rested(uint32_t times) {
    int64_t call = 0;
    while (times > 0) {
        if (!next_stop(&followed)) return false;
        if (takes_a_call(&followed, &call) && followed.rests) times--;
    }
    return true;
}

static void count_owed(walk *now, steps_owed *owed, bool *in_debt) {
    int64_t call = 0;
    const bool rested = now->signal_number == CALL_STOP;
    if (takes_a_call(now, &call)) {
        owed->answered += call == SYS_sendto;
        *in_debt = owed->counting && owed->answered < owed->asked;
        return;
    }
    if (rested && *in_debt && waited_for_nothing(now)) owed->rested++;
}

bool steps_until_over(int32_t client, steps_owed *owed) {
    walk *now = &followed;
    bool in_debt = false;
    int status = 0;
    int32_t who = client;
    owed->code = STEPS_NO_CODE;
    while (goes_on_to_a_stop(now)) {
        who = waitpid(-1, &status, __WALL);
        if (who == client) {
            owed->code = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
            who = waitpid(now->process, &status, __WALL);
        }
        if (who != now->process || !take_status(now, status)) return false;
        if (owed->code != STEPS_NO_CODE) return true;
        count_owed(now, owed, &in_debt);
    }
    return false;
}

bool steps_let_go(void) {
    return ptrace(PTRACE_DETACH, followed.process, NULL, NULL) == 0;
}
