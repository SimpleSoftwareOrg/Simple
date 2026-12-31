#include "lib/drv/outstore/tests/outstore_kit.h"

#include <errno.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum {
    STORAGE_SPARE = 65536,
    OUTSTORE_KIT_LOCKS = 4,
    START_MS = 1000,
    FILE_MODE = 0600,
    LETTER_LEN = 40,
    HOUR_S = 3600
};

typedef struct kit_lock {
    bool held;
    size_t program;
    size_t bytes;
    char path[OUTINDEX_PATH_BYTES];
} kit_lock;

typedef struct kit_opener_ctx {
    size_t program;
} kit_opener_ctx;

typedef struct kit_hook {
    bool armed;
    size_t program;
    uint32_t target;
    uint32_t seen;
    const outstore_kit_hook_ops *hook_ops;
    void *context;
} kit_hook;

static const char folder_path[] = "/made/up/index";
static const char lock_suffix[] = "index.lock";
static _Alignas(16) uint8_t memory_storage[OUTSTORE_KIT_STORE_BYTES + STORAGE_SPARE * 16];
static _Alignas(16) uint8_t disk_storage[OUTSTORE_KIT_STORE_BYTES + STORAGE_SPARE * 16];
static _Alignas(16) uint8_t index_storage[OUTSTORE_KIT_INDEX_BYTES + STORAGE_SPARE];
static simfs_t disks[OUTSTORE_KIT_FOLDERS];
static bool die_armed[OUTSTORE_KIT_FOLDERS];
static uint64_t die_target[OUTSTORE_KIT_FOLDERS];
static bool all_dead;
static outindex indexes[OUTSTORE_KIT_PROGRAMS];
static outstore stores[OUTSTORE_KIT_PROGRAMS];
static uint8_t rooms[OUTSTORE_KIT_PROGRAMS][OUTSTORE_KIT_ROOM_BYTES];
static kit_lock locks[OUTSTORE_KIT_PROGRAMS][OUTSTORE_KIT_LOCKS];
static kit_opener_ctx opener_ctxs[OUTSTORE_KIT_PROGRAMS];
static uint64_t now_ms;
static kit_hook io_hook;
static kit_hook lock_hook;
static bool hook_ran;
static outstore_kit_event events[OUTSTORE_KIT_EVENTS];
static uint32_t event_count;
static ports_kfs_ops_t wrap_ops;

static uint64_t tell_time(void *context) {
    (void)context;
    return now_ms;
}

static void fire_hook(kit_hook *hook) {
    const outstore_kit_hook_ops *hook_ops = hook->hook_ops;
    void *context = hook->context;
    hook->armed = false;
    hook->hook_ops = NULL;
    hook->context = NULL;
    hook_ran = true;
    hook_ops->run(context);
}

static void maybe_hook(kit_hook *hook, size_t program) {
    if (!hook->armed || hook->program != program) return;
    hook->seen++;
    if (hook->seen == hook->target) fire_hook(hook);
}

static bool ends_with_index_lock(core_str_t path) {
    const size_t suffix_len = sizeof lock_suffix - 1u;
    if (path.len < suffix_len) return false;
    return memcmp(path.ptr + path.len - suffix_len, lock_suffix, suffix_len) == 0;
}

static bool lock_holds(const kit_lock *lock, core_str_t path) {
    return lock->held && lock->bytes == path.len && memcmp(lock->path, path.ptr, path.len) == 0;
}

static bool is_locked(core_str_t path) {
    for (size_t spot = 0; spot < (size_t)OUTSTORE_KIT_PROGRAMS * OUTSTORE_KIT_LOCKS; spot++) {
        if (lock_holds(&locks[spot / OUTSTORE_KIT_LOCKS][spot % OUTSTORE_KIT_LOCKS], path)) return true;
    }
    return false;
}

static ports_lock_err_t lock_acquire(void *context, core_str_t path, uint64_t deadline_ms) {
    kit_lock *lock = context;
    if (lock->held) return PORTS_LOCK_E_HELD;
    if (path.len > sizeof lock->path) return PORTS_LOCK_E_ARG;
    if (ends_with_index_lock(path)) maybe_hook(&lock_hook, lock->program);
    if (is_locked(path)) {
        if (deadline_ms > now_ms) now_ms = deadline_ms;
        return PORTS_LOCK_E_BUSY;
    }
    memcpy(lock->path, path.ptr, path.len);
    lock->bytes = path.len;
    lock->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    kit_lock *lock = context;
    if (!lock->held) return PORTS_LOCK_E_NOT_HELD;
    lock->held = false;
    now_ms++;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const kit_lock *lock = context;
    return lock->held;
}

static ports_kfs_err_t note_result(uint32_t folder, ports_kfs_err_t err) {
    if (err == PORTS_KFS_E_IO && die_armed[folder] && simfs_steps(&disks[folder]) >= die_target[folder]) {
        all_dead = true;
    }
    return err;
}

static bool kit_hex_value(uint8_t symbol, uint8_t *out) {
    if (symbol >= '0' && symbol <= '9') { *out = symbol - (uint8_t)'0'; return true; }
    if (symbol >= 'a' && symbol <= 'f') { *out = symbol - (uint8_t)'a' + 10u; return true; }
    return false;
}

static bool parse_digest(core_str_t name, outindex_digest *digest) {
    if (name.len != 64u) return false;
    for (size_t spot = 0; spot < OUTINDEX_DIGEST_BYTES; spot++) {
        uint8_t high = 0u;
        uint8_t low = 0u;
        if (!kit_hex_value((uint8_t)name.ptr[spot * 2u], &high)) return false;
        if (!kit_hex_value((uint8_t)name.ptr[spot * 2u + 1u], &low)) return false;
        digest->bytes[spot] = (((uint32_t)high << 4u) | (uint32_t)low) & 255u;
    }
    return true;
}

static bool disk_has_file(core_str_t name) {
    size_t len = 0u;
    const simfs_read probe = {NULL, 0u, &len};
    const ports_kfs_err_t err = simfs_read_all(&disks[OUTBOOK_DISK], name, &probe);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG;
}

static void record_remove(uint32_t folder, core_str_t name, bool on_disk) {
    outindex_digest digest;
    if (folder > OUTBOOK_DISK || event_count >= OUTSTORE_KIT_EVENTS) return;
    if (!parse_digest(name, &digest)) return;
    events[event_count] = (outstore_kit_event){OUTSTORE_KIT_EV_REMOVE, folder == 0u ? OUTBOOK_MEMORY : OUTBOOK_DISK, digest, on_disk};
    event_count++;
}

static uint32_t folder_of(const void *context) {
    for (uint32_t folder = 0; folder < OUTSTORE_KIT_FOLDERS; folder++) {
        if (context == &disks[folder]) return folder;
    }
    return OUTSTORE_KIT_FOLDERS;
}

static ports_kfs_err_t wrap_truncate(void *context, core_str_t name, uint64_t size) {
    const uint32_t folder = folder_of(context);
    if (folder >= OUTSTORE_KIT_FOLDERS) return PORTS_KFS_E_ARG;
    if (all_dead) return PORTS_KFS_E_IO;
    return note_result(folder, simfs_truncate(&disks[folder], name, size));
}

static ports_kfs_err_t wrap_append(void *context, core_str_t name, const void *bytes, size_t len) {
    const uint32_t folder = folder_of(context);
    if (folder >= OUTSTORE_KIT_FOLDERS) return PORTS_KFS_E_ARG;
    if (all_dead) return PORTS_KFS_E_IO;
    return note_result(folder, simfs_append_sync(&disks[folder], name, bytes, len));
}

static ports_kfs_err_t wrap_remove(void *context, core_str_t name) {
    const uint32_t folder = folder_of(context);
    if (folder >= OUTSTORE_KIT_FOLDERS) return PORTS_KFS_E_ARG;
    if (all_dead) return PORTS_KFS_E_IO;
    const bool on_disk = folder == OUTBOOK_MEMORY ? disk_has_file(name) : false;
    const ports_kfs_err_t err = note_result(folder, simfs_remove(&disks[folder], name));
    if (err == PORTS_KFS_OK) record_remove(folder, name, on_disk);
    return err;
}

static ports_kfs_err_t wrap_free_bytes(void *context, uint64_t *out) {
    const uint32_t folder = folder_of(context);
    if (folder >= OUTSTORE_KIT_FOLDERS) return PORTS_KFS_E_ARG;
    if (all_dead) return PORTS_KFS_E_IO;
    return note_result(folder, simfs_free_bytes(&disks[folder], out));
}

static int64_t kit_open_file(void *context, outbook_place place, const char *name) {
    const kit_opener_ctx *info = context;
    maybe_hook(&io_hook, info->program);
    if (all_dead) return -(int64_t)EIO;
    const ports_kfs_t base = simfs_port(&disks[place]);
    size_t count = 0u;
    const ports_kfs_err_t err = base.ops->read_at(base.ctx, core_str_from_cstr(name), (ports_kfs_window_t){0u, NULL, 0u}, &count);
    if (err == PORTS_KFS_E_NOT_FOUND) return -(int64_t)ENOENT;
    if (err != PORTS_KFS_OK) return -(int64_t)EIO;
    return 100 + (int64_t)place;
}

static const ports_clock_ops_t clock_ops = {.now_ms = tell_time};
static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static const outstore_opener_ops kit_opener_ops = {kit_open_file};

static ports_kfs_t port_for(uint32_t folder) {
    return (ports_kfs_t){&wrap_ops, &disks[folder]};
}

static void init_locks(size_t program) {
    memset(locks[program], 0, sizeof locks[program]);
    for (size_t spot = 0; spot < OUTSTORE_KIT_LOCKS; spot++) locks[program][spot].program = program;
}

static void reset_disks(void) {
    memset(die_armed, 0, sizeof die_armed);
    memset(die_target, 0, sizeof die_target);
    testfit_sure(simfs_init(&disks[OUTBOOK_MEMORY], 
        (simfs_storage){memory_storage, sizeof memory_storage}, OUTSTORE_KIT_STORE_FILES, OUTSTORE_KIT_STORE_BYTES));
    testfit_sure(simfs_init(&disks[OUTBOOK_DISK], (simfs_storage){disk_storage, sizeof disk_storage}, OUTSTORE_KIT_STORE_FILES, OUTSTORE_KIT_STORE_BYTES));
    testfit_sure(simfs_init(&disks[OUTSTORE_KIT_INDEX], 
        (simfs_storage){index_storage, sizeof index_storage}, OUTSTORE_KIT_INDEX_FILES, OUTSTORE_KIT_INDEX_BYTES));
    wrap_ops = *simfs_port(&disks[0]).ops;
    wrap_ops.truncate = wrap_truncate;
    wrap_ops.append_sync = wrap_append;
    wrap_ops.remove = wrap_remove;
    wrap_ops.free_bytes = wrap_free_bytes;
}

void outstore_kit_reset(void) {
    now_ms = START_MS;
    all_dead = false;
    hook_ran = false;
    event_count = 0u;
    io_hook = (kit_hook){0};
    lock_hook = (kit_hook){0};
    reset_disks();
    for (size_t program = 0; program < OUTSTORE_KIT_PROGRAMS; program++) {
        init_locks(program);
        opener_ctxs[program].program = program;
        indexes[program].ready = false;
    }
    testfit_sure(outstore_kit_open_index(0) == OUTINDEX_OK);
    testfit_sure(outstore_kit_open_index(1) == OUTINDEX_OK);
    testfit_sure(outstore_kit_init_store(0, 1000u, 1000u));
    testfit_sure(outstore_kit_init_store(1, 1000u, 1000u));
}

outindex_rc outstore_kit_open_index(size_t program) {
    kit_lock *mine = locks[program];
    const outindex_ports ports = {
        port_for(OUTSTORE_KIT_INDEX), {&clock_ops, NULL}, core_str_from_cstr(folder_path),
        {&lock_ops, &mine[0]}, {&lock_ops, &mine[1]}, {&lock_ops, &mine[2]}, {&lock_ops, &mine[3]}};
    return outindex_open(&indexes[program], &ports);
}

bool outstore_kit_init_store(size_t program, uint64_t memory_limit, uint64_t disk_limit) {
    opener_ctxs[program].program = program;
    const outstore_config config = {
        {port_for(OUTBOOK_MEMORY), port_for(OUTBOOK_DISK)},
        {&opener_ctxs[program], &kit_opener_ops},
        &indexes[program],
        {memory_limit, disk_limit},
        (uint64_t)OUTSTORE_KIT_HOUR * HOUR_S,
        rooms[program],
        OUTSTORE_KIT_ROOM_BYTES,
    };
    return outstore_init(&stores[program], &config);
}

bool outstore_kit_seed_abc(void) {
    const char letters[] = "abc";
    char bytes[LETTER_LEN];
    outindex_digest digest;
    for (uint32_t spot = 0; spot < 3u; spot++) {
        memset(bytes, letters[spot], sizeof bytes);
        const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR - 10u + spot, .pinned = false};
        if (outstore_put(&stores[0], (core_str_t){bytes, sizeof bytes}, &owner, &digest) != OUTSTORE_OK) return false;
    }
    return outstore_note(&stores[0], NULL, 0u) == OUTSTORE_OK;
}

outstore *outstore_kit_store(size_t program) { return &stores[program]; }
outindex *outstore_kit_index(size_t program) { return &indexes[program]; }
uint8_t *outstore_kit_room(size_t program) { return rooms[program]; }
uint64_t outstore_kit_steps(uint32_t folder) { return simfs_steps(&disks[folder]); }
simfs_t *outstore_kit_disk(uint32_t folder) { return &disks[folder]; }
uint64_t outstore_kit_now(void) { return now_ms; }
bool outstore_kit_hooked(void) { return hook_ran; }
void outstore_kit_clear_events(void) { event_count = 0u; }
uint32_t outstore_kit_event_count(void) { return event_count; }
outstore_kit_event outstore_kit_event_at(uint32_t index) { return events[index]; }

void outstore_kit_revive(size_t dead_program) {
    all_dead = false;
    for (uint32_t folder = 0; folder < OUTSTORE_KIT_FOLDERS; folder++) {
        die_armed[folder] = false;
        testfit_sure(simfs_revive(&disks[folder]));
    }
    init_locks(dead_program);
    indexes[dead_program].ready = false;
    testfit_sure(outstore_kit_open_index(dead_program) == OUTINDEX_OK);
    testfit_sure(outstore_kit_init_store(dead_program, stores[dead_program].config.limits[0], stores[dead_program].config.limits[1]));
}

bool outstore_kit_fault(uint32_t folder, simfs_fault_kind_t kind, uint64_t arg) {
    if (kind == SIMFS_FAULT_NONE) die_armed[folder] = false;
    if (kind == SIMFS_FAULT_DIE && arg > 0u) {
        die_armed[folder] = true;
        die_target[folder] = simfs_steps(&disks[folder]) + arg;
    }
    return simfs_fault(&disks[folder], &(simfs_fault_t){kind, arg});
}


void outstore_kit_hook_io(size_t program, uint32_t call_number, const outstore_kit_hook_ops *hook_ops, void *context) {
    hook_ran = false;
    io_hook = (kit_hook){hook_ops != NULL && hook_ops->run != NULL, program, call_number, 0u, hook_ops, context};
}

void outstore_kit_hook_lock(size_t program, uint32_t call_number, const outstore_kit_hook_ops *hook_ops, void *context) {
    hook_ran = false;
    lock_hook = (kit_hook){hook_ops != NULL && hook_ops->run != NULL, program, call_number, 0u, hook_ops, context};
}

outindex_digest outstore_kit_digest(const void *bytes, size_t len) {
    outindex_digest digest = {{0}};
    sha256_must(len == 0u ? "" : bytes, len, digest.bytes);
    return digest;
}

outindex_digest outstore_kit_letter(char symbol) {
    char bytes[LETTER_LEN];
    memset(bytes, symbol, sizeof bytes);
    return outstore_kit_digest(bytes, sizeof bytes);
}

void outstore_kit_hex(char text[OUTSTORE_NAME_BYTES], const outindex_digest *digest) {
    static const char digits[] = "0123456789abcdef";
    for (size_t spot = 0; spot < OUTINDEX_DIGEST_BYTES; spot++) {
        text[spot * 2u] = digits[digest->bytes[spot] >> 4u];
        text[spot * 2u + 1u] = digits[digest->bytes[spot] & 15u];
    }
    text[64] = '\0';
}

bool outstore_kit_has_name(uint32_t folder, const char *name) {
    const ports_kfs_t base = simfs_port(&disks[folder]);
    size_t count = 0u;
    return base.ops->read_at(base.ctx, core_str_from_cstr(name), (ports_kfs_window_t){0u, NULL, 0u}, &count) == PORTS_KFS_OK;
}

bool outstore_kit_has(outbook_place place, const outindex_digest *digest) {
    char text[OUTSTORE_NAME_BYTES];
    outstore_kit_hex(text, digest);
    return outstore_kit_has_name((uint32_t)place, text);
}

bool outstore_kit_write_name(uint32_t folder, const char *name, core_str_t bytes) {
    const ports_kfs_t base = simfs_port(&disks[folder]);
    return base.ops->replace(base.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes.ptr, bytes.len}, FILE_MODE) == PORTS_KFS_OK;
}

bool outstore_kit_write_raw(outbook_place place, const outindex_digest *digest, core_str_t bytes) {
    char text[OUTSTORE_NAME_BYTES];
    outstore_kit_hex(text, digest);
    return outstore_kit_write_name((uint32_t)place, text, bytes);
}

bool outstore_kit_remove_raw(outbook_place place, const outindex_digest *digest) {
    char text[OUTSTORE_NAME_BYTES];
    const ports_kfs_t base = simfs_port(&disks[place]);
    outstore_kit_hex(text, digest);
    return base.ops->remove(base.ctx, core_str_from_cstr(text)) == PORTS_KFS_OK;
}

size_t outstore_kit_read_name(uint32_t folder, const char *name, uint8_t *buffer, size_t cap) {
    const ports_kfs_t base = simfs_port(&disks[folder]);
    size_t len = 0u;
    return base.ops->read_all(base.ctx, core_str_from_cstr(name), (ports_room_t){buffer, cap}, &len) == PORTS_KFS_OK ? len : 0u;
}

size_t outstore_kit_read_raw(outbook_place place, const outindex_digest *digest, uint8_t *buffer, size_t cap) {
    char text[OUTSTORE_NAME_BYTES];
    outstore_kit_hex(text, digest);
    return outstore_kit_read_name((uint32_t)place, text, buffer, cap);
}

bool outstore_kit_lock_free(size_t program) {
    if (outindex_hold(&indexes[program]) != OUTINDEX_OK) return false;
    outindex_release(&indexes[program]);
    return true;
}

bool outstore_kit_row_found(size_t program, const outindex_digest *key, outindex_result *result) {
    if (outindex_hold(&indexes[program]) != OUTINDEX_OK) return false;
    const bool found = outindex_find(&indexes[program], key, result);
    outindex_release(&indexes[program]);
    return found;
}

uint32_t outstore_kit_row_count(size_t program) {
    if (outindex_hold(&indexes[program]) != OUTINDEX_OK) return UINT32_MAX;
    const uint32_t count = outindex_count(&indexes[program]);
    outindex_release(&indexes[program]);
    return count;
}

bool outstore_kit_digest_eq(const outindex_digest *first, const outindex_digest *second) {
    return memcmp(first->bytes, second->bytes, OUTINDEX_DIGEST_BYTES) == 0;
}

bool outstore_kit_state_eq(const char *memory_letters, const char *disk_letters) {
    const char all[] = "abcd";
    for (size_t spot = 0; spot < 4u; spot++) {
        const outindex_digest digest = outstore_kit_letter(all[spot]);
        const bool want_memory = strchr(memory_letters, all[spot]) != NULL;
        const bool want_disk = strchr(disk_letters, all[spot]) != NULL;
        if (outstore_kit_has(OUTBOOK_MEMORY, &digest) != want_memory) return false;
        if (outstore_kit_has(OUTBOOK_DISK, &digest) != want_disk) return false;
    }
    return true;
}

bool outstore_kit_rows_eq(size_t program, const char *letters) {
    const char all[] = "abcd";
    outindex_result found;
    if (outindex_hold(&indexes[program]) != OUTINDEX_OK) return false;
    bool matches = outindex_count(&indexes[program]) == strlen(letters);
    for (size_t spot = 0; spot < 4u && matches; spot++) {
        const outindex_digest digest = outstore_kit_letter(all[spot]);
        const bool want = strchr(letters, all[spot]) != NULL;
        if (outindex_find(&indexes[program], &digest, &found) != want) matches = false;
    }
    outindex_release(&indexes[program]);
    return matches;
}
