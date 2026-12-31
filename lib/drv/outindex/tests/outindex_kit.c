#include "lib/drv/outindex/tests/outindex_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/sim/testfit/testfit.h"

enum { STORAGE_SPARE = 65536, START_MS = 1000, FILE_MODE = 0600, DIGEST_WORDS = 4, HALF_WORD = 32, OWNERS = 7, FIRST_HOUR = 496000, STRANGER_BYTES = 64 };

typedef struct outkit_lock {
    bool held;
    size_t bytes;
    char path[OUTINDEX_PATH_BYTES];
} outkit_lock;

static const uint64_t spread = 11400714819323198485u;
static const uint64_t digest_factor = 13787848793156543929u;
static const uint64_t sum_start = 14695981039346656037u;
static const char head_mark[] = "outindex rows, form 1\n";
static const char folder[] = "/made/up/folder";

static _Alignas(16) uint8_t storage[OUTKIT_CONTENT + STORAGE_SPARE];
static simfs_t disk;
static outindex indexes[OUTKIT_PROCESSES];
static outkit_lock locks[OUTKIT_PROCESSES][OUTKIT_LOCKS];
static outkit_lock strangers[OUTKIT_STRANGERS];
static uint64_t now_ms;
static bool clock_stands;

static uint64_t tell_time(void *context) {
    (void)context;
    return now_ms;
}

static bool holds(const outkit_lock *lock, core_str_t path) {
    return lock->held && lock->bytes == path.len && memcmp(lock->path, path.ptr, path.len) == 0;
}

static bool is_taken(core_str_t path) {
    for (size_t place = 0; place < (size_t)OUTKIT_PROCESSES * OUTKIT_LOCKS; place++) {
        if (holds(&locks[place / OUTKIT_LOCKS][place % OUTKIT_LOCKS], path)) return true;
    }
    for (size_t stranger = 0; stranger < OUTKIT_STRANGERS; stranger++) {
        if (holds(&strangers[stranger], path)) return true;
    }
    return false;
}

static ports_lock_err_t acquire(void *context, core_str_t path, uint64_t deadline_ms) {
    outkit_lock *lock = context;
    if (lock->held) return PORTS_LOCK_E_HELD;
    if (path.len > sizeof lock->path) return PORTS_LOCK_E_ARG;
    if (is_taken(path)) {
        if (deadline_ms > now_ms) now_ms = deadline_ms;
        return PORTS_LOCK_E_BUSY;
    }
    memcpy(lock->path, path.ptr, path.len);
    lock->bytes = path.len;
    lock->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t release(void *context) {
    outkit_lock *lock = context;
    if (!lock->held) return PORTS_LOCK_E_NOT_HELD;
    lock->held = false;
    if (!clock_stands) now_ms++;
    return PORTS_LOCK_OK;
}

static bool held(void *context) {
    const outkit_lock *lock = context;
    return lock->held;
}

static const ports_clock_ops_t clock_ops = {.now_ms = tell_time};
static const ports_lock_ops_t lock_ops = {.acquire = acquire, .release = release, .held = held};

void outkit_reset(void) {
    now_ms = START_MS;
    clock_stands = false;
    memset(locks, 0, sizeof locks);
    memset(strangers, 0, sizeof strangers);
    for (size_t process = 0; process < OUTKIT_PROCESSES; process++) indexes[process].ready = false;
    testfit_sure(simfs_init(&disk, (simfs_storage){storage, sizeof storage}, OUTKIT_FILES, OUTKIT_CONTENT));
}

outindex_rc outkit_open(size_t process) {
    outkit_lock *mine = locks[process];
    const outindex_ports ports = {.files = simfs_port(&disk),
                                  .clock = {&clock_ops, NULL},
                                  .folder = core_str_from_cstr(folder),
                                  .file_lock = {&lock_ops, &mine[0]},
                                  .slot_lock = {&lock_ops, &mine[1]},
                                  .pins_lock = {&lock_ops, &mine[2]},
                                  .probe_lock = {&lock_ops, &mine[3]}};
    return outindex_open(&indexes[process], &ports);
}

void outkit_die(size_t process) {
    memset(locks[process], 0, sizeof locks[process]);
    indexes[process].ready = false;
}

outindex *outkit_index(size_t process) {
    return &indexes[process];
}

uint64_t outkit_now(void) {
    return now_ms;
}

void outkit_stop_clock(void) {
    clock_stands = true;
}

bool outkit_occupy(size_t stranger, const char *name) {
    char path[STRANGER_BYTES];
    const int32_t bytes = snprintf(path, sizeof path, "%s/%s", folder, name);
    if (bytes <= 0 || bytes >= STRANGER_BYTES) return false;
    return acquire(&strangers[stranger], core_str_from_cstr(path), 0) == PORTS_LOCK_OK;
}

outindex_digest outkit_digest(uint64_t number) {
    outindex_digest digest;
    uint64_t words[DIGEST_WORDS];
    for (size_t place = 0; place < DIGEST_WORDS; place++) {
        const uint64_t word = (number + 1u) * (digest_factor + 2u * place);
        words[place] = word ^ (word >> HALF_WORD);
    }
    memcpy(digest.bytes, words, sizeof words);
    return digest;
}

outindex_result outkit_result(uint64_t number) {
    return (outindex_result){.key = outkit_digest(number),
                             .digest = outkit_digest(~number),
                             .workspace = number % OWNERS,
                             .edit = number,
                             .hour = FIRST_HOUR};
}

outindex_rc outkit_add(size_t process, uint64_t number) {
    const outindex_result result = outkit_result(number);
    return outindex_add(&indexes[process], &result, 1);
}

bool outkit_finds(size_t process, uint64_t number) {
    const outindex_result wanted = outkit_result(number);
    outindex_result found;
    if (!outindex_find(&indexes[process], &wanted.key, &found)) return false;
    return memcmp(&found.digest, &wanted.digest, sizeof found.digest) == 0 && found.workspace == wanted.workspace && found.edit == wanted.edit;
}

simfs_t *outkit_disk(void) {
    return &disk;
}

bool outkit_fault(simfs_fault_kind_t kind, uint64_t arg) {
    return simfs_fault(&disk, &(simfs_fault_t){kind, arg});
}

size_t outkit_size(const char *name) {
    size_t bytes = 0;
    const simfs_read probe = {NULL, 0, &bytes};
    return simfs_read_all(&disk, core_str_from_cstr(name), &probe) == PORTS_KFS_E_NOT_FOUND ? 0 : bytes;
}

size_t outkit_read(const char *name, uint8_t *bytes, size_t capacity) {
    size_t count = 0;
    const simfs_read into = {bytes, capacity, &count};
    return simfs_read_all(&disk, core_str_from_cstr(name), &into) == PORTS_KFS_OK ? count : 0u;
}

bool outkit_write(const char *name, const uint8_t *bytes, size_t count) {
    const ports_kfs_t files = simfs_port(&disk);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, FILE_MODE) == PORTS_KFS_OK;
}

uint64_t outkit_sum(const uint8_t *bytes, size_t count) {
    uint64_t sum = sum_start;
    for (size_t place = 0; place < count; place += sizeof sum) {
        uint64_t word;
        memcpy(&word, bytes + place, sizeof word);
        sum = (sum ^ word) * spread;
        sum ^= sum >> 32;
    }
    return sum;
}

void outkit_seal(outindex_row *row) {
    uint8_t bytes[OUTKIT_ROW_BYTES];
    memcpy(bytes, row, sizeof bytes);
    row->sum = outkit_sum(bytes + sizeof row->sum, sizeof bytes - sizeof row->sum);
}

outindex_row outkit_head(uint64_t generation) {
    outindex_row head = {.kind = 1, .first = generation};
    memcpy(head.name.bytes, head_mark, sizeof head_mark);
    outkit_seal(&head);
    return head;
}
