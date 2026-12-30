#include <string.h>

#include "lib/drv/rootserve/rootserve.h"

static const char LOCK_SUFFIX[] = "/events.raw.lock";

enum { LEAST_ROOM_BYTES = 4194304 };

static bool has_room(const root_memory *memory, const ports_kfs_t *data) {
    const uint64_t needed = memory->push_mark > LEAST_ROOM_BYTES ? memory->push_mark : LEAST_ROOM_BYTES;
    uint64_t free_bytes = 0;
    if (data->ops->free_bytes == NULL) return true;
    return data->ops->free_bytes(data->ctx, &free_bytes) == PORTS_KFS_OK && free_bytes >= needed;
}

static bool can_read_credentials(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const root_world *world = crew->world;
    core_str_t name = {NULL, 0};
    ports_kfs_t files;
    ports_kfs_err_t result;
    size_t length = 0;
    if (memory->args.credentials.ptr == NULL) return true;
    if (!root_path_split(memory->path, memory->args.credentials, &name)) return false;
    if (!world->open(world->context, ROOT_PLACE_CREDENTIALS, memory->path, &files)) return false;
    result = files.ops->read_all(files.ctx, name, memory->why, sizeof memory->why, &length);
    root_wipe(memory->why, sizeof memory->why);
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG;
}

static bool can_listen(const root_crew *crew) {
    plis_t *listener = crew->world->listener;
    uint16_t port = crew->memory->args.port;
    return plis_listen(listener, &port) == PLIS_OK && plis_close(listener) == PLIS_OK;
}

static bool noted_under_lock(const root_crew *crew, const ports_kfs_t *data, const root_clear_note *note) {
    const ports_lock_t *lock = &crew->world->lock;
    root_memory *memory = crew->memory;
    bool noted;
    if (!root_path_with(memory->lock_key, memory->args.dir, LOCK_SUFFIX)) return false;
    if (lock->ops->acquire(lock->ctx, core_str_from_cstr(memory->lock_key), ROOT_LOCK_DEADLINE) != PORTS_LOCK_OK) return false;
    noted = note->write(note->context, data);
    return lock->ops->release(lock->ctx) == PORTS_LOCK_OK && noted;
}

bool root_is_clear(const root_crew *crew, const root_clear_note *note) {
    const root_world *world = crew->world;
    const root_args *args = &crew->memory->args;
    ports_kfs_t data;
    if (args->dir == NULL || !world->open(world->context, ROOT_PLACE_DATA, args->dir, &data)) return false;
    if (!has_room(crew->memory, &data) || !can_read_credentials(crew) || !can_listen(crew)) return false;
    return noted_under_lock(crew, &data, note);
}
