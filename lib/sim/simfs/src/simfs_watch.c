#include "lib/sim/simfs/src/simfs_watch.h"

#include "lib/sim/simfs/src/simfs_internal.h"

static fs_t *watch_state(void *context) {
    fs_t *state = context;
    return state != NULL && state->magic == SIMFS_MAGIC ? state : NULL;
}

static bool watch_is_due(const simfs_watch *watch) {
    if (watch->fail_at == 0 || watch->seen < watch->fail_at) return false;
    return watch->lasting || watch->seen == watch->fail_at;
}

static bool should_fail(simfs_watch *watch, simfs_watch_call call) {
    if (watch->name_len != 0 && call.name_len != watch->name_len) return false;
    if (watch->probe_only && !call.is_probe) return false;
    if (watch->fail_kind != SIMFS_WATCH_ANY && watch->fail_kind != call.kind) return false;
    watch->seen++;
    if (watch_is_due(watch)) {
        watch->hit = true;
        return true;
    }
    return false;
}

static simfs_watch_hit hit_kind(const simfs_watch *watch) {
    return watch->after ? SIMFS_WATCH_AFTER : SIMFS_WATCH_FAIL;
}

static bool list_empty_more(uint32_t *count, bool *more, ports_kfs_err_t *result) {
    if (count == NULL || more == NULL) {
        *result = PORTS_KFS_E_ARG;
        return true;
    }
    *count = 0;
    *more = true;
    *result = PORTS_KFS_OK;
    return true;
}

void simfs_watch_set(simfs_t *disk, simfs_watch *watch) {
    fs_t *state = watch_state(disk);
    if (state != NULL) state->watch = watch;
}

bool simfs_watch_stop(void *context, simfs_watch_call call) {
    fs_t *state = watch_state(context);
    if (state == NULL) return false;
    if (state->dead) return true;
    if (state->watch == NULL) return false;
    return should_fail(state->watch, call);
}

simfs_watch_hit simfs_watch_ask(void *context, simfs_watch_call call) {
    fs_t *state = watch_state(context);
    if (state == NULL || state->dead || state->watch == NULL) return SIMFS_WATCH_PASS;
    return should_fail(state->watch, call) ? hit_kind(state->watch) : SIMFS_WATCH_PASS;
}

simfs_watch_hit simfs_watch_remove(void *context, size_t name_len) {
    fs_t *state = watch_state(context);
    simfs_watch_call call = {.kind = SIMFS_WATCH_REMOVE, .name_len = name_len};
    if (state == NULL || state->dead || state->watch == NULL) return SIMFS_WATCH_PASS;
    state->watch->removes++;
    if (state->watch->fail_removes && (state->watch->name_len == 0 || name_len == state->watch->name_len)) {
        return SIMFS_WATCH_FAIL;
    }
    return should_fail(state->watch, call) ? hit_kind(state->watch) : SIMFS_WATCH_PASS;
}

bool simfs_watch_list(void *context, uint32_t *count, bool *more, ports_kfs_err_t *result) {
    fs_t *state = watch_state(context);
    if (state == NULL) return false;
    if (state->dead) {
        *result = PORTS_KFS_E_IO;
        return true;
    }
    if (state->watch == NULL) return false;
    state->watch->lists++;
    if (state->watch->fail_lists) {
        *result = PORTS_KFS_E_IO;
        return true;
    }
    if (state->watch->empty_more) return list_empty_more(count, more, result);
    if (should_fail(state->watch, (simfs_watch_call){.kind = SIMFS_WATCH_LIST})) {
        *result = PORTS_KFS_E_IO;
        return true;
    }
    return false;
}

ports_kfs_err_t simfs_watch_replace_err(void *context) {
    fs_t *state = watch_state(context);
    return state != NULL && state->watch != NULL && state->watch->no_space ? PORTS_KFS_E_NO_SPACE : PORTS_KFS_E_IO;
}
