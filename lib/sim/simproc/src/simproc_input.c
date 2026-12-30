#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simproc/src/simproc_internal.h"

void simproc_input_attach(simproc *world, int64_t old_fd) {
    simproc_fd *entry = simproc_entry_of(world, old_fd);
    if (entry == NULL || entry->kind != SIMPROC_FD_READ) {
        return;
    }
    world->pipes[entry->pipe_index].child = world->building;
    world->pipes[entry->pipe_index].input = true;
    world->children[world->building].input = true;
}

static uint64_t input_split(simproc *world, uint64_t count) {
    if (world->seed == 0u || count <= SIMPROC_SMALL_BYTES) {
        return count;
    }
    return SIMPROC_SMALL_BYTES + simrng_below(&world->random, count - SIMPROC_SMALL_BYTES + 1u);
}

static void input_keep(simproc_child *child, const char *bytes, uint64_t count) {
    if (child->input_len < SIMPROC_TEXT_BYTES) {
        uint64_t room = SIMPROC_TEXT_BYTES - child->input_len;
        memcpy(child->input_text + child->input_len, bytes, count < room ? count : room);
    }
    child->input_len += count;
    child->input_waiting += count;
}

static int64_t input_take(simproc *world, simproc_child *child, const void *memory, size_t length) {
    if (!simproc_writer_live(world, child)) {
        return -(int64_t)EPIPE;
    }
    uint64_t room = SIMPROC_PIPE_BYTES - child->input_waiting;
    if (room == 0u || (length <= SIMPROC_SMALL_BYTES && length > room)) {
        return -(int64_t)EAGAIN;
    }
    uint64_t count = input_split(world, length < room ? length : room);
    input_keep(child, memory, count);
    return (int64_t)count;
}

int64_t simproc_input_write(simproc *world, int32_t descriptor, const void *memory, size_t length) {
    int64_t result = 0;
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_WRITE, &result)) {
        simproc_fd *entry = simproc_entry_of(world, descriptor);
        simproc_child *child = &world->children[world->pipes[entry->pipe_index].child];
        result = input_take(world, child, memory, length);
    }
    simproc_note(world, SIMPROC_CALL_WRITE, descriptor, result);
    return result;
}
