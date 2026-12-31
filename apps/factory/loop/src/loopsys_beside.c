#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/syscall.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/src/loopsys_parts.h"

extern int64_t syscall(int64_t number, ...);

enum {
    LOOPSYS_BESIDE_ORDER = 2,
    LOOPSYS_BESIDE_WORDS = 4,
    LOOPSYS_BESIDE_RUN = 3,
    LOOPSYS_ENDED_WITH = 20,
    LOOPSYS_LOWEST = 19,
    LOOPSYS_DISK_OF_PROCESS = 1,
    LOOPSYS_DISK_IDLE = 3 << 13,
    LOOPSYS_NO_GRACE = 0
};

static char loopsys_clears[] = "clears-for-the-loop";

bool loopsys_is_beside(int32_t count, char *const *words) {
    return count == LOOPSYS_BESIDE_WORDS && strcmp(words[LOOPSYS_BESIDE_ORDER], loopsys_clears) == 0;
}

static uint8_t loopsys_go_last(void) {
    uint8_t missed = 0;
    if (setpriority(PRIO_PROCESS, 0, LOOPSYS_LOWEST) != 0) missed |= LOOPSYS_PRIORITY_CPU;
    if (syscall(SYS_ioprio_set, LOOPSYS_DISK_OF_PROCESS, 0, LOOPSYS_DISK_IDLE) != 0) missed |= LOOPSYS_PRIORITY_DISK;
    return missed;
}

int32_t loopsys_clear_here(loopsys *system, char *const *words) {
    core_str_t number = core_str_from_cstr(words[LOOPSYS_BESIDE_RUN]);
    loopworld_output output = {.runs = core_str_from_cstr(words[1])};
    loopworld_tree tree;
    core_buf_t said;
    uint64_t run = 0;
    uint64_t bytes = 0;
    if (!looptext_take_number(&number, &run) || number.len > 0 || run > INT64_MAX) return LOOPSYS_ENDED_WITH + LOOPWORLD_BROKEN;
    output.run = (int64_t)run;
    system->beside.priority_missed = loopsys_go_last();
    tree = loopsys_look(system, &output);
    if (tree == LOOPWORLD_PLAIN) tree = looptree_clear(&system->tree, &output, &bytes);
    CORE_BUF_START(&said, system->other);
    core_buf_put_u64(&said, bytes);
    if (!loopsys_say(system, core_buf_str(&said))) return LOOPSYS_ENDED_WITH + LOOPWORLD_BROKEN;
    return LOOPSYS_ENDED_WITH + (int32_t)tree;
}

static bool loopsys_begin_beside(loopsys *system, const loopworld_output *output) {
    static char name[] = "factory-loop";
    char run[LOOPSYS_NAME_BYTES];
    char *words[] = {name, system->path, loopsys_clears, run, NULL};
    const pproc_start_t start = {.program = system->own, .argv = words, .environment = system->environment, .cwd_fd = system->here};
    (void)snprintf(run, sizeof run, "%llu", (unsigned long long)output->run);
    if (!looptext_copy(system->path, sizeof system->path, output->runs) || !pproc_init_real(&system->beside.process)) return false;
    system->beside.left = false;
    system->beside.at_work = pproc_start(&system->beside.process, &start) == PPROC_OK && loopsys_started(&system->beside.process);
    return system->beside.at_work;
}

static loopworld_tree loopsys_tree_of(const pproc_exit_t *ended) {
    const int32_t tree = ended->status - LOOPSYS_ENDED_WITH;
    if (ended->signal_number == SIGTERM || ended->signal_number == SIGINT) return LOOPWORLD_USED;
    if (ended->signal_number != 0) return LOOPWORLD_BROKEN;
    if (tree == LOOPWORLD_NOTHING) return LOOPWORLD_NOTHING;
    if (tree == LOOPWORLD_REFUSED) return LOOPWORLD_REFUSED;
    if (tree == LOOPWORLD_USED) return LOOPWORLD_USED;
    return tree == LOOPWORLD_TAKEN ? LOOPWORLD_TAKEN : LOOPWORLD_BROKEN;
}

static uint64_t loopsys_bytes_said(pproc_t *process) {
    char text[LOOPSYS_NAME_BYTES];
    size_t length = 0;
    uint64_t bytes = 0;
    core_str_t said;
    if (pproc_read(process, PPROC_STDOUT, (pproc_buffer_t){text, sizeof text}, &length) != PPROC_OK) return 0;
    said = (core_str_t){text, length};
    return looptext_take_number(&said, &bytes) ? bytes : 0;
}

static loopworld_tree loopsys_hear_beside(loopsys *system, uint64_t *bytes) {
    pproc_exit_t ended = {0};
    const pproc_rc_t result = pproc_poll_exit(&system->beside.process, &ended);
    if (result == PPROC_AGAIN) return LOOPWORLD_GOES;
    system->beside.at_work = false;
    if (result != PPROC_OK) return LOOPWORLD_BROKEN;
    *bytes = loopsys_bytes_said(&system->beside.process);
    pproc_drop(&system->beside.process);
    return loopsys_tree_of(&ended);
}

static bool loopsys_is_going_away(loopsys *system) {
    uint64_t bytes;
    if (!system->beside.at_work || !system->beside.left) return false;
    if (loopsys_hear_beside(system, &bytes) != LOOPWORLD_GOES) return false;
    loopsys_leave(system);
    return true;
}

loopworld_tree loopsys_clear(void *context, const loopworld_output *output, uint64_t *bytes) {
    loopsys *system = context;
    *bytes = 0;
    if (loopsys_is_going_away(system)) return LOOPWORLD_USED;
    if (!system->beside.at_work && !loopsys_begin_beside(system, output)) return LOOPWORLD_BROKEN;
    return loopsys_hear_beside(system, bytes);
}

void loopsys_leave(void *context) {
    loopsys *system = context;
    if (!system->beside.at_work) return;
    system->beside.left = true;
    pproc_kill_ask(&system->beside.process, (uint64_t)loopsys_steady_ms(system), LOOPSYS_NO_GRACE);
}
