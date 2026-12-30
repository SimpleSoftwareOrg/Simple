#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simproc/src/simproc_internal.h"

uint64_t simproc_now(const simproc *world) {
    return world->clock.ops->now_ms(world->clock.ctx);
}

void simproc_note(simproc *world, uint32_t call, int64_t target, int64_t result) {
    if (world->log_count < SIMPROC_LOG) {
        world->log[world->log_count] = (simproc_entry){simproc_now(world), target, result, call, 0u};
    }
    world->log_count++;
}

bool simproc_faulted(simproc *world, uint32_t call, int64_t *result) {
    if (world->fault.call == SIMPROC_CALL_NONE || world->fault.call != call) {
        return false;
    }
    if (world->fault.skip > 0u) {
        world->fault.skip--;
        return false;
    }
    *result = -(int64_t)world->fault.error;
    world->fault = (simproc_fault){0};
    return true;
}

int32_t simproc_slot_of(const simproc *world, int64_t pid) {
    for (int32_t index = 0; index < SIMPROC_CHILDREN; index++) {
        const simproc_child *child = &world->children[index];
        if (child->state != SIMPROC_FREE && child->pid == pid) {
            return index;
        }
    }
    return -1;
}

simproc_child *simproc_find(simproc *world, int64_t pid) {
    int32_t slot = simproc_slot_of(world, pid);
    return slot < 0 ? NULL : &world->children[slot];
}

simproc_child *simproc_builder(simproc *world) {
    return world->building >= 0 ? &world->children[world->building] : NULL;
}

void simproc_end(simproc_child *child, int32_t status, int32_t signal_number, uint64_t now) {
    child->state = SIMPROC_ENDED;
    child->status = status;
    child->signal_number = signal_number;
    child->ended_ms = now;
}

bool simproc_writer_live(const simproc *world, const simproc_child *child) {
    if (child->state == SIMPROC_RUNNING || child->state == SIMPROC_BUILDING) {
        return true;
    }
    if (child->program < 0) {
        return false;
    }
    return simproc_now(world) < child->ended_ms + world->programs[child->program].hold_ms;
}

static void child_write_due(const simproc *world, simproc_child *child, uint64_t now) {
    const simproc_program *program = &world->programs[child->program];
    while (child->written < program->chunk_count) {
        const simproc_chunk *chunk = &program->chunks[child->written];
        if (child->started_ms + chunk->at_ms > now) {
            return;
        }
        if (child->buffered[chunk->stream] + chunk->len > SIMPROC_PIPE_BYTES) {
            return;
        }
        child->buffered[chunk->stream] += chunk->len;
        child->written++;
    }
}

static void child_end_due(const simproc *world, simproc_child *child, uint64_t now) {
    const simproc_program *program = &world->programs[child->program];
    if (program->end == SIMPROC_HANGS || child->written < program->chunk_count) {
        return;
    }
    if (program->reads_input && child->input && !child->input_ended) {
        return;
    }
    if (child->started_ms + program->end_ms > now) {
        return;
    }
    bool dies = program->end == SIMPROC_DIES;
    simproc_end(child, dies ? 0 : program->code, dies ? program->code : 0, now);
}

void simproc_settle(simproc *world) {
    if (world == NULL) {
        return;
    }
    uint64_t now = simproc_now(world);
    for (uint32_t index = 0; index < SIMPROC_CHILDREN; index++) {
        simproc_child *child = &world->children[index];
        if (child->state == SIMPROC_RUNNING && child->program >= 0) {
            if (world->programs[child->program].reads_input) {
                child->input_waiting = 0;
            }
            child_write_due(world, child, now);
            child_end_due(world, child, now);
        }
    }
}

static void pipes_clear(simproc *world) {
    for (uint32_t index = 0; index < SIMPROC_PIPES; index++) {
        world->pipes[index] = (simproc_pipe){.child = -1};
    }
}

bool simproc_init(simproc *world, ports_clock_t clock, uint64_t seed) {
    if (world == NULL || clock.ops == NULL || clock.ops->now_ms == NULL) {
        return false;
    }
    memset(world, 0, sizeof *world);
    world->clock = clock;
    world->seed = seed;
    simrng_seed(&world->random, seed);
    world->parent_pid = SIMPROC_FIRST_PARENT;
    world->next_pid = SIMPROC_FIRST_PID;
    world->building = -1;
    pipes_clear(world);
    return true;
}

static bool chunk_valid(const simproc_chunk *chunk, uint64_t earliest) {
    return chunk->bytes != NULL && chunk->len > 0u && chunk->len <= SIMPROC_PIPE_BYTES &&
           chunk->stream < SIMPROC_STREAMS && chunk->at_ms >= earliest;
}

static bool chunks_valid(const simproc_program *program) {
    if (program->chunk_count > 0u && program->chunks == NULL) {
        return false;
    }
    uint64_t earliest = 0;
    for (uint32_t index = 0; index < program->chunk_count; index++) {
        if (!chunk_valid(&program->chunks[index], earliest)) {
            return false;
        }
        earliest = program->chunks[index].at_ms;
    }
    return true;
}

static bool has_word(const simproc_child *child, const char *word) {
    size_t length = strlen(word);
    for (uint64_t place = 0; place < child->args_len; place += strlen(child->args + place) + 1u) {
        if (strncmp(child->args + place, word, length) == 0) {
            return true;
        }
    }
    return false;
}

int32_t simproc_program_find(const simproc *world, const char *path, const simproc_child *child) {
    for (int32_t index = 0; index < world->program_count; index++) {
        const simproc_program *program = &world->programs[index];
        if (strcmp(program->path, path) == 0 && (program->word == NULL || has_word(child, program->word))) {
            return index;
        }
    }
    return -1;
}

static bool same_word(const char *left, const char *right) {
    if (left == NULL || right == NULL) {
        return left == right;
    }
    return strcmp(left, right) == 0;
}

static bool declared(const simproc *world, const simproc_program *program) {
    for (int32_t index = 0; index < world->program_count; index++) {
        const simproc_program *known = &world->programs[index];
        if (strcmp(known->path, program->path) == 0 && same_word(known->word, program->word)) {
            return true;
        }
    }
    return false;
}

bool simproc_program_add(simproc *world, const simproc_program *program) {
    if (world == NULL || program == NULL || program->path == NULL || program->path[0] != '/') {
        return false;
    }
    if (world->program_count >= SIMPROC_PROGRAMS || program->end > SIMPROC_HANGS || !chunks_valid(program)) {
        return false;
    }
    if (declared(world, program)) {
        return false;
    }
    world->programs[world->program_count] = *program;
    world->program_count++;
    return true;
}

void simproc_fault_arm(simproc *world, const simproc_fault *fault) {
    if (world != NULL && fault != NULL) {
        world->fault = *fault;
    }
}

uint32_t simproc_starts(const simproc *world, const char *path) {
    uint32_t starts = 0;
    if (world == NULL || path == NULL) {
        return 0;
    }
    for (int32_t index = 0; index < world->program_count; index++) {
        if (strcmp(world->programs[index].path, path) == 0) {
            starts += world->starts[index];
        }
    }
    return starts;
}

uint32_t simproc_starts_with(const simproc *world, const char *path, const char *word) {
    if (world == NULL || path == NULL) {
        return 0;
    }
    for (int32_t index = 0; index < world->program_count; index++) {
        const simproc_program *program = &world->programs[index];
        if (strcmp(program->path, path) == 0 && same_word(program->word, word)) {
            return world->starts[index];
        }
    }
    return 0;
}

const simproc_child *simproc_child_of(const simproc *world, int64_t pid) {
    if (world == NULL) {
        return NULL;
    }
    int32_t slot = simproc_slot_of(world, pid);
    return slot < 0 ? NULL : &world->children[slot];
}

uint32_t simproc_open_fds(const simproc *world) {
    uint32_t count = 0;
    if (world == NULL) {
        return 0;
    }
    for (uint32_t index = 0; index < SIMPROC_FDS; index++) {
        count += world->fds[index].kind != SIMPROC_FD_FREE ? 1u : 0u;
    }
    return count;
}

static void child_orphaned(simproc *world, const simproc_child *child) {
    if (child->state != SIMPROC_RUNNING && child->state != SIMPROC_BUILDING) {
        return;
    }
    if (child->deathsig) {
        world->death_kills++;
    } else {
        world->orphans++;
    }
}

static void child_left(simproc *world, simproc_child *child) {
    bool stays = child->state == SIMPROC_ORPHAN;
    if (child->state == SIMPROC_RUNNING && world->programs[child->program].leaves_orphan) {
        child->state = SIMPROC_ORPHAN;
        stays = true;
    }
    if (!stays) {
        memset(child, 0, sizeof *child);
    }
}

void simproc_parent_died(simproc *world) {
    if (world == NULL) {
        return;
    }
    simproc_settle(world);
    for (uint32_t index = 0; index < SIMPROC_CHILDREN; index++) {
        child_orphaned(world, &world->children[index]);
        child_left(world, &world->children[index]);
    }
    memset(world->fds, 0, sizeof world->fds);
    pipes_clear(world);
    world->building = -1;
    world->parent_pid++;
    world->parent_deaths++;
}
