#include <stdint.h>
#include <string.h>

#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simfs/src/simfs_internal.h"
#include "lib/sim/simfs/src/simfs_watch.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

typedef struct loc_t {
    fs_t *f;
    uint32_t i;
    bool found;
} loc_t;

typedef struct io_slice {
    const void *ptr;
    size_t len;
} io_slice;

typedef struct list_out {
    ports_kfs_dirent_t *entries;
    uint32_t cap;
    uint32_t *count;
    bool *more;
} list_out;

static fs_t *lookup(void *p) {
    fs_t *f = p;
    return (f != NULL && f->magic == SIMFS_MAGIC) ? f : NULL;
}

static bool is_dead(void *ctx) {
    const fs_t *state = lookup(ctx);
    return state != NULL && state->dead;
}

static fs_t *lookup_alive(void *ctx) {
    fs_t *state = lookup(ctx);
    return (state != NULL && !state->dead) ? state : NULL;
}

static ports_kfs_err_t locate(void *ctx, core_str_t name, io_slice data, loc_t *l) {
    ports_kfs_err_t e;
    if (is_dead(ctx)) return PORTS_KFS_E_IO;
    l->f = lookup(ctx);
    if (l->f == NULL || data.len > SIMFS_MAX_IO || (data.ptr == NULL && data.len > 0)) return PORTS_KFS_E_ARG;
    e = simtab_name_err(name);
    if (e != PORTS_KFS_OK) return e;
    l->i = simtab_first_ge(&l->f->tab, name);
    l->found = simtab_is_at(&l->f->tab, l->i, name);
    return PORTS_KFS_OK;
}

static ports_kfs_err_t read_locate(void *ctx, core_str_t name, io_slice slice, loc_t *loc) {
    ports_kfs_err_t err = locate(ctx, name, slice, loc);
    if (err != PORTS_KFS_OK) return err;
    return loc->found ? PORTS_KFS_OK : PORTS_KFS_E_NOT_FOUND;
}

static bool no_room(const fs_t *f, bool create, size_t n) {
    return (create && f->tab.count >= f->tab.nfiles) || simtab_used(&f->tab) + n > f->limit;
}

typedef enum { K_PLAIN, K_FSYNC, K_RENAME, K_END } kind_t;
typedef enum { V_OK, V_FAIL, V_CRASH } verdict_t;

static const kind_t k_replace[] = {K_PLAIN, K_FSYNC, K_RENAME, K_FSYNC, K_END};
static const kind_t k_append[] = {K_PLAIN, K_FSYNC, K_END};
static const kind_t k_create[] = {K_PLAIN, K_FSYNC, K_FSYNC, K_END};
static const kind_t k_remove[] = {K_PLAIN, K_FSYNC, K_END};

static bool tick(uint64_t *left) {
    if (*left == 0) return false;
    *left -= 1u;
    return *left == 0;
}

static void advance_die(fs_t *state) {
    if (tick(&state->die_left)) state->dead = true;
}

static void count_torn_step(fs_t *state) {
    state->steps++;
    if (state->crash_left > 0) state->crash_left -= 1u;
    advance_die(state);
}

static verdict_t step(fs_t *f, kind_t k) {
    bool fail = false;
    bool crash;
    f->steps++;
    if (k == K_FSYNC) {
        f->fsyncs++;
        fail = tick(&f->fsync_left);
    } else if (k == K_RENAME) {
        fail = tick(&f->rename_left);
    }
    crash = tick(&f->crash_left);
    advance_die(f);
    if (fail) return V_FAIL;
    return (f->dead || crash) ? V_CRASH : V_OK;
}

static ports_kfs_err_t run(fs_t *f, const kind_t *plan, bool *apply) {
    for (uint32_t i = 0; plan[i] != K_END; i++) {
        verdict_t v = step(f, plan[i]);
        if (v == V_FAIL) {
            *apply = false;
            return PORTS_KFS_E_IO;
        }
        if (v == V_CRASH) {
            *apply = plan[i + 1u] == K_END;
            return PORTS_KFS_E_IO;
        }
    }
    *apply = true;
    return PORTS_KFS_OK;
}

static void disarm(fs_t *f) {
    f->limit = f->cap;
    f->fsync_left = 0;
    f->rename_left = 0;
    f->crash_left = 0;
    f->die_left = 0;
    f->torn_on = false;
}

static bool arm_count(uint64_t *left, uint64_t k) {
    if (k == 0) return false;
    *left = k;
    return true;
}

static bool arm_mode(fs_t *state, const simfs_fault_t *fault) {
    if (fault->kind == SIMFS_FAULT_NONE) {
        disarm(state);
    } else if (fault->kind == SIMFS_FAULT_NO_SPACE) {
        state->limit = fault->arg < state->cap ? fault->arg : state->cap;
    } else if (fault->kind == SIMFS_FAULT_TORN_APPEND) {
        state->torn_on = true;
        state->torn_j = fault->arg;
    } else {
        return false;
    }
    return true;
}

static uint64_t *countdown_of(fs_t *state, simfs_fault_kind_t kind) {
    if (kind == SIMFS_FAULT_FSYNC_IO) return &state->fsync_left;
    if (kind == SIMFS_FAULT_RENAME_IO) return &state->rename_left;
    if (kind == SIMFS_FAULT_CRASH) return &state->crash_left;
    return kind == SIMFS_FAULT_DIE ? &state->die_left : NULL;
}

static ports_kfs_err_t kfs_read_all(void *ctx, core_str_t name, void *buf, size_t cap, size_t *n) {
    loc_t loc;
    const simtab_ent_t *entry;
    ports_kfs_err_t err;
    if (simfs_watch_stop(ctx, (simfs_watch_call){SIMFS_WATCH_READ_ALL, name.len, buf == NULL})) return PORTS_KFS_E_IO;
    if (n == NULL) return PORTS_KFS_E_ARG;
    err = read_locate(ctx, name, (io_slice){buf, cap}, &loc);
    if (err != PORTS_KFS_OK) return err;
    entry = &loc.f->tab.ents[loc.i];
    *n = entry->size;
    if (entry->size > cap) return PORTS_KFS_E_TOO_BIG;
    if (buf == NULL) return PORTS_KFS_OK;
    loc.f->bytes_read += entry->size;
    memcpy(buf, loc.f->tab.data + simtab_off(&loc.f->tab, loc.i), entry->size);
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_replace(void *ctx, core_str_t name, const void *p, size_t n, uint16_t mode) {
    loc_t loc;
    bool apply;
    ports_kfs_err_t err;
    simfs_watch_hit hit = simfs_watch_ask(ctx, (simfs_watch_call){SIMFS_WATCH_REPLACE, name.len, false});
    if (hit == SIMFS_WATCH_FAIL) return simfs_watch_replace_err(ctx);
    err = locate(ctx, name, (io_slice){p, n}, &loc);
    if (err != PORTS_KFS_OK) return err;
    if (no_room(loc.f, !loc.found, n)) return PORTS_KFS_E_NO_SPACE;
    err = run(loc.f, k_replace, &apply);
    if (apply) {
        if (!loc.found) simtab_insert(&loc.f->tab, loc.i, name);
        simtab_set_data(&loc.f->tab, loc.i, (simtab_edit_t){0, p, n});
        loc.f->tab.ents[loc.i].mode = mode & SIMFS_MODE_MASK;
    }
    return err == PORTS_KFS_OK && hit == SIMFS_WATCH_AFTER ? simfs_watch_replace_err(ctx) : err;
}

static void append_apply(const loc_t *loc, core_str_t name, const void *p, size_t n) {
    if (!loc->found) {
        simtab_insert(&loc->f->tab, loc->i, name);
        loc->f->tab.ents[loc->i].mode = SIMFS_MODE_NEW;
    }
    simtab_set_data(&loc->f->tab, loc->i, (simtab_edit_t){loc->f->tab.ents[loc->i].size, p, n});
}

static ports_kfs_err_t torn_append(const loc_t *loc, core_str_t name, const void *p) {
    size_t keep = (size_t)loc->f->torn_j;
    loc->f->torn_on = false;
    count_torn_step(loc->f);
    append_apply(loc, name, p, keep);
    return PORTS_KFS_E_IO;
}

static ports_kfs_err_t kfs_append(void *ctx, core_str_t name, const void *p, size_t n) {
    loc_t loc;
    bool apply;
    ports_kfs_err_t err = locate(ctx, name, (io_slice){p, n}, &loc);
    if (err != PORTS_KFS_OK) return err;
    if (loc.found && n == 0) return PORTS_KFS_OK;
    if (no_room(loc.f, !loc.found, n)) return PORTS_KFS_E_NO_SPACE;
    if (loc.f->torn_on && n > loc.f->torn_j) return torn_append(&loc, name, p);
    err = run(loc.f, loc.found ? k_append : k_create, &apply);
    if (apply) append_apply(&loc, name, p, n);
    return err;
}

static bool list_args_bad(const fs_t *state, core_str_t after, const list_out *out) {
    return state == NULL || out->entries == NULL || out->count == NULL || out->more == NULL || out->cap == 0 ||
           simtab_str_bad(after);
}

static void fill_dirent(ports_kfs_dirent_t *entry, const simtab_ent_t *row) {
    memcpy(entry->name, row->name, row->len);
    entry->name[row->len] = 0;
    entry->name_len = row->len;
    entry->size = row->size;
}

static ports_kfs_err_t kfs_list(void *ctx, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *n,
                                bool *more) {
    const fs_t *state = lookup(ctx);
    const list_out result = {out, cap, n, more};
    uint32_t index;
    uint32_t written = 0;
    ports_kfs_err_t err;
    if (simfs_watch_list(ctx, n, more, &err)) return err;
    if (list_args_bad(state, after, &result)) return PORTS_KFS_E_ARG;
    index = simtab_first_ge(&state->tab, after);
    if (simtab_is_at(&state->tab, index, after)) index++;
    for (; index < state->tab.count && written < cap; index++) {
        fill_dirent(&out[written], &state->tab.ents[index]);
        written++;
    }
    *n = written;
    *more = index < state->tab.count;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_remove(void *ctx, core_str_t name) {
    loc_t loc;
    bool apply;
    ports_kfs_err_t err;
    simfs_watch_hit hit = simfs_watch_remove(ctx, name.len);
    if (hit == SIMFS_WATCH_FAIL) return PORTS_KFS_E_IO;
    err = locate(ctx, name, (io_slice){NULL, 0}, &loc);
    if (err == PORTS_KFS_OK && !loc.found) err = PORTS_KFS_E_NOT_FOUND;
    if (err != PORTS_KFS_OK) return hit == SIMFS_WATCH_AFTER ? PORTS_KFS_E_IO : err;
    err = run(loc.f, k_remove, &apply);
    if (apply) simtab_erase(&loc.f->tab, loc.i);
    return hit == SIMFS_WATCH_AFTER ? PORTS_KFS_E_IO : err;
}

static ports_kfs_err_t kfs_free(void *ctx, uint64_t *out) {
    const fs_t *state = lookup(ctx);
    uint64_t used;
    if (simfs_watch_stop(ctx, (simfs_watch_call){SIMFS_WATCH_FREE, 0, false})) return PORTS_KFS_E_IO;
    if (state == NULL || out == NULL) return PORTS_KFS_E_ARG;
    used = simtab_used(&state->tab);
    *out = used < state->limit ? state->limit - used : 0;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n) {
    loc_t loc;
    const simtab_ent_t *entry;
    size_t got = 0;
    ports_kfs_err_t err;
    if (simfs_watch_stop(ctx, (simfs_watch_call){SIMFS_WATCH_READ_AT, name.len, false})) return PORTS_KFS_E_IO;
    if (n == NULL) return PORTS_KFS_E_ARG;
    err = read_locate(ctx, name, (io_slice){buf, cap}, &loc);
    if (err != PORTS_KFS_OK) return err;
    entry = &loc.f->tab.ents[loc.i];
    if (offset < entry->size) {
        size_t left = entry->size - (size_t)offset;
        got = left < cap ? left : cap;
    }
    if (got > 0) memcpy(buf, loc.f->tab.data + simtab_off(&loc.f->tab, loc.i) + (size_t)offset, got);
    loc.f->bytes_read += got;
    *n = got;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_truncate(void *ctx, core_str_t name, uint64_t size) {
    loc_t loc;
    bool apply;
    ports_kfs_err_t err = locate(ctx, name, (io_slice){NULL, 0}, &loc);
    if (err != PORTS_KFS_OK) return err;
    if (!loc.found) return PORTS_KFS_E_NOT_FOUND;
    if (size > loc.f->tab.ents[loc.i].size) return PORTS_KFS_E_ARG;
    err = run(loc.f, k_append, &apply);
    if (apply) simtab_set_data(&loc.f->tab, loc.i, (simtab_edit_t){(size_t)size, NULL, 0});
    return err;
}

static const ports_kfs_ops_t k_ops = {kfs_read_all, kfs_read_at, kfs_truncate, kfs_replace,
                                      kfs_append,   kfs_list,    kfs_remove,   kfs_free};

size_t simfs_storage_bytes(uint32_t nfiles, size_t data_cap) {
    if (nfiles == 0 || nfiles > SIMFS_MAX_FILES || data_cap > SIMFS_MAX_IO) return 0;
    return (size_t)nfiles * sizeof(simtab_ent_t) + data_cap;
}

bool simfs_init(simfs_t *fs, simfs_storage storage, uint32_t nfiles, size_t data_cap) {
    size_t need = simfs_storage_bytes(nfiles, data_cap);
    fs_t *state;
    if (fs == NULL || storage.data == NULL || need == 0 || storage.bytes < need ||
        (uintptr_t)storage.data % SIMFS_ALIGN != 0) {
        return false;
    }
    state = (void *)fs;
    memset(state, 0, sizeof *state);
    state->magic = SIMFS_MAGIC;
    simtab_init(&state->tab, storage.data, nfiles);
    state->cap = data_cap;
    disarm(state);
    return true;
}

ports_kfs_t simfs_port(simfs_t *fs) {
    ports_kfs_t port = {&k_ops, fs};
    return port;
}

ports_kfs_err_t simfs_read_all(simfs_t *fs, core_str_t name, const simfs_read *read) {
    if (read == NULL) return PORTS_KFS_E_ARG;
    return kfs_read_all(fs, name, read->buffer, read->capacity, read->bytes);
}

ports_kfs_err_t simfs_append_sync(simfs_t *fs, core_str_t name, const void *bytes, size_t count) {
    return kfs_append(fs, name, bytes, count);
}

ports_kfs_err_t simfs_truncate(simfs_t *fs, core_str_t name, uint64_t size) {
    return kfs_truncate(fs, name, size);
}

ports_kfs_err_t simfs_remove(simfs_t *fs, core_str_t name) {
    return kfs_remove(fs, name);
}

ports_kfs_err_t simfs_free_bytes(simfs_t *fs, uint64_t *free_bytes) {
    return kfs_free(fs, free_bytes);
}

bool simfs_fault(simfs_t *fs, const simfs_fault_t *fault) {
    fs_t *state = lookup_alive(fs);
    uint64_t *left;
    if (state == NULL || fault == NULL) return false;
    if (arm_mode(state, fault)) return true;
    left = countdown_of(state, fault->kind);
    return left != NULL && arm_count(left, fault->arg);
}

bool simfs_revive(simfs_t *fs) {
    fs_t *state = lookup(fs);
    if (state == NULL) return false;
    state->dead = false;
    disarm(state);
    return true;
}

uint64_t simfs_steps(const simfs_t *fs) {
    const fs_t *state = (const void *)fs;
    return state == NULL ? 0 : state->steps;
}

uint64_t simfs_bytes_read(const simfs_t *fs) {
    const fs_t *state = (const void *)fs;
    return state == NULL ? 0 : state->bytes_read;
}

uint64_t simfs_fsyncs(const simfs_t *fs) {
    const fs_t *state = (const void *)fs;
    return state == NULL ? 0 : state->fsyncs;
}

bool simfs_mode(const simfs_t *fs, core_str_t name, uint16_t *mode) {
    const fs_t *state = (const void *)fs;
    uint32_t index;
    if (state == NULL || mode == NULL || simtab_name_err(name) != PORTS_KFS_OK) return false;
    index = simtab_first_ge(&state->tab, name);
    if (!simtab_is_at(&state->tab, index, name)) return false;
    *mode = state->tab.ents[index].mode;
    return true;
}
