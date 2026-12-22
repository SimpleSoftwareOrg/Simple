#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>

#include "lib/sim/simproc/src/simproc_internal.h"

static bool slot_has_pipes(const simproc *world, int32_t slot) {
    for (uint32_t index = 0; index < SIMPROC_PIPES; index++) {
        if (world->pipes[index].used && world->pipes[index].child == slot) {
            return true;
        }
    }
    return false;
}

static int32_t child_free_slot(const simproc *world) {
    for (int32_t slot = 0; slot < SIMPROC_CHILDREN; slot++) {
        uint32_t state = world->children[slot].state;
        if (state == SIMPROC_FREE || (state == SIMPROC_REAPED && !slot_has_pipes(world, slot))) {
            return slot;
        }
    }
    return -1;
}

static int64_t fork_child(simproc *world) {
    int32_t slot = child_free_slot(world);
    if (slot < 0) {
        return -(int64_t)EAGAIN;
    }
    simproc_child *child = &world->children[slot];
    memset(child, 0, sizeof *child);
    child->pid = world->next_pid;
    child->program = -1;
    child->cwd_fd = -1;
    child->state = SIMPROC_BUILDING;
    world->next_pid++;
    world->building = slot;
    return 0;
}

int64_t simproc_sys_fork(void *ctx) {
    simproc *world = ctx;
    int64_t result = 0;
    if (world == NULL || world->building >= 0) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_FORK, &result)) {
        result = fork_child(world);
    }
    simproc_child *child = simproc_builder(world);
    simproc_note(world, SIMPROC_CALL_FORK, child == NULL ? -1 : child->pid, result);
    return result;
}

static uint64_t text_put(char *text, uint64_t used, const char *word) {
    uint64_t length = strlen(word) + 1u;
    if (used + length > SIMPROC_TEXT_BYTES) {
        return used;
    }
    memcpy(text + used, word, length);
    return used + length;
}

static uint32_t text_copy(char *text, uint64_t *used, char *const words[]) {
    uint32_t count = 0;
    *used = 0;
    for (uint32_t index = 0; words != NULL && words[index] != NULL; index++) {
        *used = text_put(text, *used, words[index]);
        count++;
    }
    return count;
}

static int64_t exec_program(simproc *world, simproc_child *child, const char *path) {
    int32_t index = simproc_program_find(world, path, child);
    if (index < 0) {
        return -(int64_t)ENOENT;
    }
    world->starts[index]++;
    if (world->programs[index].exec_error != 0) {
        return -(int64_t)world->programs[index].exec_error;
    }
    child->program = index;
    child->state = SIMPROC_RUNNING;
    child->started_ms = simproc_now(world);
    world->building = -1;
    return child->pid;
}

int64_t simproc_sys_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    simproc *world = ctx;
    simproc_child *child = world == NULL ? NULL : simproc_builder(world);
    int64_t result = 0;
    if (child == NULL || path == NULL) {
        return -(int64_t)EINVAL;
    }
    child->arg_count = text_copy(child->args, &child->args_len, argv);
    child->env_count = text_copy(child->env, &child->env_len, envp);
    if (!simproc_faulted(world, SIMPROC_CALL_EXECVE, &result)) {
        result = exec_program(world, child, path);
    }
    simproc_note(world, SIMPROC_CALL_EXECVE, child->pid, result);
    simproc_settle(world);
    return result;
}

int64_t simproc_sys_exit(void *ctx, int32_t code) {
    simproc *world = ctx;
    simproc_child *child = world == NULL ? NULL : simproc_builder(world);
    if (child == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_end(child, code, 0, simproc_now(world));
    world->building = -1;
    simproc_note(world, SIMPROC_CALL_EXIT, child->pid, code);
    return child->pid;
}

int64_t simproc_sys_getppid(void *ctx) {
    simproc *world = ctx;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    return world->building >= 0 ? world->parent_pid : SIMPROC_INIT_PID;
}

int64_t simproc_sys_setpgid(void *ctx, int64_t pid, int64_t pgid) {
    simproc *world = ctx;
    (void)pgid;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    if (world->building >= 0 || pid == 0) {
        return 0;
    }
    return simproc_find(world, pid) == NULL ? -(int64_t)ESRCH : 0;
}

int64_t simproc_sys_fchdir(void *ctx, int32_t descriptor) {
    simproc *world = ctx;
    simproc_child *child = world == NULL ? NULL : simproc_builder(world);
    if (child == NULL) {
        return -(int64_t)EINVAL;
    }
    if (descriptor < 0) {
        return -(int64_t)EBADF;
    }
    child->cwd_fd = descriptor;
    return 0;
}

int64_t simproc_sys_prctl(void *ctx, int32_t option, int64_t argument) {
    simproc *world = ctx;
    simproc_child *child = world == NULL ? NULL : simproc_builder(world);
    if (child == NULL) {
        return -(int64_t)EINVAL;
    }
    if (option == PR_SET_PDEATHSIG) {
        child->deathsig = argument != 0;
    }
    return 0;
}

int64_t simproc_sys_sigprocmask_reset(void *ctx) {
    simproc *world = ctx;
    return world == NULL || world->building < 0 ? -(int64_t)EINVAL : 0;
}

int64_t simproc_sys_sigaction_default(void *ctx, int32_t signal_number) {
    simproc *world = ctx;
    (void)signal_number;
    return world == NULL || world->building < 0 ? -(int64_t)EINVAL : 0;
}

int64_t simproc_sys_getrlimit(void *ctx, int32_t resource, struct rlimit *limit) {
    simproc *world = ctx;
    (void)resource;
    if (world == NULL || limit == NULL) {
        return -(int64_t)EINVAL;
    }
    limit->rlim_cur = SIMPROC_NOFILE;
    limit->rlim_max = SIMPROC_NOFILE;
    return 0;
}

int64_t simproc_sys_setrlimit(void *ctx, int32_t resource, const struct rlimit *limit) {
    simproc *world = ctx;
    simproc_child *child = world == NULL ? NULL : simproc_builder(world);
    if (child == NULL || limit == NULL) {
        return -(int64_t)EINVAL;
    }
    if (resource == RLIMIT_AS) {
        child->limits.memory_bytes = limit->rlim_cur;
    }
    if (resource == RLIMIT_CPU) {
        child->limits.cpu_ms = limit->rlim_cur * SIMPROC_SECOND_MS;
    }
    if (resource == RLIMIT_NPROC) {
        child->limits.process_count = limit->rlim_cur;
    }
    return 0;
}
