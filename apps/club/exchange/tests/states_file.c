#include "apps/club/exchange/tests/states_file.h"

#include <string.h>

#include "apps/club/app/club_life_before_log.h"
#include "lib/fmt/inflate/inflate.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum { FILE_ROOM = 16777216, FILES = 4, DATA_ROOM = 167772160, SLACK = 65536, WALL_SECONDS = 1800000900, SEED = 13, OWNER_ONLY = 0600 };

typedef struct whole_file {
    size_t used;
    simclock_t clock;
    simrng_t random;
    unsigned char bytes[FILE_ROOM];
} whole_file;

static const char FILE_NAME[] = "events.raw";
static const char LOCK_KEY[] = "/srv/made-up/events.raw.lock";

static whole_file kept[STATES_FILES];
static inflate_state inflating;
static simfs_t disk;
static simclock_t now;
static simrng_t generator;
static rawfile_guard guard;
static bool lock_is_held;
static _Alignas(16) unsigned char storage[DATA_ROOM + SLACK];

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    (void)context;
    (void)key;
    (void)deadline_ms;
    if (lock_is_held) return PORTS_LOCK_E_BUSY;
    lock_is_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    if (!lock_is_held) return PORTS_LOCK_E_NOT_HELD;
    lock_is_held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return lock_is_held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static core_str_t name(void) {
    return (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
}

static bool grow(void *context, const uint8_t *bytes, size_t length) {
    whole_file *file = context;
    if (length > sizeof file->bytes - file->used) return false;
    memcpy(file->bytes + file->used, bytes, length);
    file->used += length;
    return true;
}

bool states_file_old(void) {
    whole_file *file = &kept[STATES_FILE_SWITCH];
    const inflate_request request = {.input = club_life_before_log, .input_length = club_life_before_log_len, .output_limit = FILE_ROOM,
                                     .sink = grow, .context = file};
    file->used = 0;
    if (inflate_stream(&inflating, &request) != INFLATE_OK || file->used == 0) return false;
    simclock_init(&file->clock, 1);
    simclock_wall_set(&file->clock, WALL_SECONDS, 0);
    simrng_seed(&file->random, SEED);
    return states_file_back(STATES_FILE_SWITCH);
}

bool states_file_keep(states_file place) {
    whole_file *file = &kept[place];
    const simfs_read read = {.buffer = file->bytes, .capacity = sizeof file->bytes, .bytes = &file->used};
    file->clock = now;
    file->random = generator;
    return simfs_read_all(&disk, name(), &read) == PORTS_KFS_OK;
}

bool states_file_back(states_file place) {
    const whole_file *file = &kept[place];
    ports_kfs_t files;
    now = file->clock;
    generator = file->random;
    guard.poisoned = false;
    lock_is_held = false;
    if (!simfs_init(&disk, storage, sizeof storage, FILES, DATA_ROOM)) return false;
    files = simfs_port(&disk);
    return files.ops->replace(files.ctx, name(), file->bytes, file->used, OWNER_ONLY) == PORTS_KFS_OK;
}

bool states_file_same(states_file left, states_file right) {
    return kept[left].used == kept[right].used && memcmp(kept[left].bytes, kept[right].bytes, kept[left].used) == 0;
}

void states_file_later(void) { simclock_advance(&now, 1); }

void states_file_ports(evhost_config *config) {
    config->files = simfs_port(&disk);
    config->file_name = name();
    config->lock = (ports_lock_t){.ops = &lock_ops};
    config->lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config->wall = simclock_wall_port(&now);
    config->random = simrng_port(&generator);
    config->guard = &guard;
}
