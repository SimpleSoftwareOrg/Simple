#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simproc/src/simproc_internal.h"

simproc_fd *simproc_entry_of(simproc *world, int64_t descriptor) {
    if (descriptor < SIMPROC_FIRST_FD || descriptor >= SIMPROC_FIRST_FD + SIMPROC_FDS) {
        return NULL;
    }
    simproc_fd *entry = &world->fds[descriptor - SIMPROC_FIRST_FD];
    return entry->kind == SIMPROC_FD_FREE ? NULL : entry;
}

int32_t simproc_descriptor_new(simproc *world, uint32_t kind, int32_t pipe_index, int64_t pid) {
    for (int32_t index = 0; index < SIMPROC_FDS; index++) {
        if (world->fds[index].kind == SIMPROC_FD_FREE) {
            world->fds[index] = (simproc_fd){kind, pipe_index, pid};
            return SIMPROC_FIRST_FD + index;
        }
    }
    return -EMFILE;
}

static int32_t pipe_free_slot(const simproc *world) {
    for (int32_t index = 0; index < SIMPROC_PIPES; index++) {
        if (!world->pipes[index].used) {
            return index;
        }
    }
    return -1;
}

static int64_t pipe_open(simproc *world, int32_t fds[2]) {
    int32_t slot = pipe_free_slot(world);
    if (slot < 0 || simproc_open_fds(world) + SIMPROC_ENDS > SIMPROC_FDS) {
        return -(int64_t)EMFILE;
    }
    world->pipes[slot] = (simproc_pipe){.child = -1, .used = true, .read_open = true, .write_open = true};
    fds[0] = simproc_descriptor_new(world, SIMPROC_FD_READ, slot, 0);
    fds[1] = simproc_descriptor_new(world, SIMPROC_FD_WRITE, slot, 0);
    return 0;
}

int64_t simproc_sys_pipe2(void *ctx, int32_t fds[2], int32_t flags) {
    simproc *world = ctx;
    int64_t result = 0;
    (void)flags;
    if (world == NULL || fds == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_PIPE2, &result)) {
        result = pipe_open(world, fds);
    }
    simproc_note(world, SIMPROC_CALL_PIPE2, result < 0 ? -1 : fds[0], result);
    return result;
}

static void pipe_release(simproc *world, int32_t pipe_index, uint32_t kind) {
    simproc_pipe *pipe_entry = &world->pipes[pipe_index];
    if (kind == SIMPROC_FD_READ) {
        pipe_entry->read_open = false;
    }
    if (kind == SIMPROC_FD_WRITE) {
        pipe_entry->write_open = false;
        if (pipe_entry->input) {
            world->children[pipe_entry->child].input_ended = true;
        }
    }
    if (!pipe_entry->read_open && !pipe_entry->write_open) {
        *pipe_entry = (simproc_pipe){.child = -1};
    }
}

int64_t simproc_sys_close(void *ctx, int64_t descriptor) {
    simproc *world = ctx;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    if (world->building >= 0) {
        return 0;
    }
    simproc_fd *entry = simproc_entry_of(world, descriptor);
    int64_t result = entry == NULL ? -(int64_t)EBADF : 0;
    if (entry != NULL && entry->kind != SIMPROC_FD_PIDFD) {
        pipe_release(world, entry->pipe_index, entry->kind);
    }
    if (entry != NULL) {
        *entry = (simproc_fd){0};
    }
    simproc_note(world, SIMPROC_CALL_CLOSE, descriptor, result);
    return result;
}

int64_t simproc_sys_fcntl(void *ctx, int32_t descriptor, int32_t command, int32_t argument) {
    simproc *world = ctx;
    (void)command;
    (void)argument;
    if (world == NULL) {
        return -(int64_t)EINVAL;
    }
    return simproc_entry_of(world, descriptor) == NULL ? -(int64_t)EBADF : 0;
}

static uint64_t read_size(simproc *world, uint64_t available) {
    if (world->seed == 0u || available <= 1u) {
        return available;
    }
    return 1u + simrng_below(&world->random, available);
}

static const simproc_chunk *stream_next(const simproc *world, simproc_child *child, uint32_t stream) {
    const simproc_program *program = &world->programs[child->program];
    while (child->read_chunk[stream] < child->written) {
        const simproc_chunk *chunk = &program->chunks[child->read_chunk[stream]];
        if (chunk->stream == stream && child->read_offset[stream] < chunk->len) {
            return chunk;
        }
        child->read_chunk[stream]++;
        child->read_offset[stream] = 0;
    }
    return NULL;
}

static int64_t stream_read(simproc *world, simproc_child *child, uint32_t stream, pproc_buffer_t buffer) {
    const simproc_chunk *chunk = child->program < 0 ? NULL : stream_next(world, child, stream);
    if (chunk == NULL) {
        return simproc_writer_live(world, child) ? -(int64_t)EAGAIN : 0;
    }
    uint64_t left = chunk->len - child->read_offset[stream];
    uint64_t count = read_size(world, left < buffer.capacity ? left : buffer.capacity);
    const unsigned char *source = chunk->bytes;
    memcpy(buffer.memory, source + child->read_offset[stream], count);
    child->read_offset[stream] += count;
    child->buffered[stream] -= count;
    return (int64_t)count;
}

static int64_t pipe_read(simproc_pipe *pipe_entry, pproc_buffer_t buffer) {
    if (pipe_entry->error_len == 0u) {
        return pipe_entry->write_open ? -(int64_t)EAGAIN : 0;
    }
    uint64_t count = pipe_entry->error_len < buffer.capacity ? pipe_entry->error_len : buffer.capacity;
    memcpy(buffer.memory, &pipe_entry->error_number, count);
    pipe_entry->error_len = 0;
    return (int64_t)count;
}

static int64_t read_descriptor(simproc *world, int32_t descriptor, pproc_buffer_t buffer) {
    simproc_fd *entry = simproc_entry_of(world, descriptor);
    if (entry == NULL || entry->kind != SIMPROC_FD_READ) {
        return -(int64_t)EBADF;
    }
    simproc_pipe *pipe_entry = &world->pipes[entry->pipe_index];
    if (pipe_entry->input) {
        return -(int64_t)EBADF;
    }
    if (pipe_entry->child < 0) {
        return pipe_read(pipe_entry, buffer);
    }
    return stream_read(world, &world->children[pipe_entry->child], pipe_entry->stream, buffer);
}

int64_t simproc_sys_read(void *ctx, int32_t descriptor, void *memory, size_t capacity) {
    simproc *world = ctx;
    int64_t result = 0;
    if (world == NULL || memory == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_READ, &result)) {
        result = read_descriptor(world, descriptor, (pproc_buffer_t){memory, capacity});
    }
    simproc_note(world, SIMPROC_CALL_READ, descriptor, result);
    return result;
}

int64_t simproc_sys_write(void *ctx, int32_t descriptor, const void *memory, size_t length) {
    simproc *world = ctx;
    if (world == NULL || memory == NULL) {
        return -(int64_t)EINVAL;
    }
    simproc_fd *entry = simproc_entry_of(world, descriptor);
    if (entry == NULL || entry->kind != SIMPROC_FD_WRITE) {
        return -(int64_t)EBADF;
    }
    simproc_pipe *pipe_entry = &world->pipes[entry->pipe_index];
    if (pipe_entry->input) {
        return simproc_input_write(world, descriptor, memory, length);
    }
    uint64_t count = length < sizeof pipe_entry->error_number ? length : sizeof pipe_entry->error_number;
    memcpy(&pipe_entry->error_number, memory, count);
    pipe_entry->error_len = count;
    return (int64_t)count;
}
int64_t simproc_sys_open(void *ctx, const char *path, int32_t flags, int32_t mode) {
    simproc *world = ctx;
    (void)flags;
    (void)mode;
    if (world == NULL || path == NULL || world->building < 0) {
        return -(int64_t)EINVAL;
    }
    return strcmp(path, "/dev/null") == 0 ? SIMPROC_NULL_FD : -(int64_t)ENOENT;
}

static int64_t attach(simproc *world, int64_t old_fd, uint32_t stream) {
    simproc_fd *entry = simproc_entry_of(world, old_fd);
    if (entry == NULL || entry->kind != SIMPROC_FD_WRITE) {
        return -(int64_t)EBADF;
    }
    simproc_pipe *pipe_entry = &world->pipes[entry->pipe_index];
    pipe_entry->child = world->building;
    pipe_entry->stream = stream;
    return 0;
}

int64_t simproc_sys_dup2(void *ctx, int64_t old_fd, int64_t new_fd) {
    simproc *world = ctx;
    if (world == NULL || world->building < 0) {
        return -(int64_t)EINVAL;
    }
    if (new_fd == SIMPROC_STDIN_FD) {
        simproc_input_attach(world, old_fd);
        return 0;
    }
    if (new_fd == SIMPROC_STDOUT_FD) {
        return attach(world, old_fd, PPROC_STDOUT);
    }
    if (new_fd == SIMPROC_STDERR_FD) {
        return attach(world, old_fd, PPROC_STDERR);
    }
    return 0;
}

int64_t simproc_sys_close_range(void *ctx, uint32_t first, uint32_t last, int32_t flags) {
    simproc *world = ctx;
    (void)first;
    (void)last;
    (void)flags;
    return world == NULL || world->building < 0 ? -(int64_t)EINVAL : 0;
}
