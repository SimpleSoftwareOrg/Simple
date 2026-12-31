#include "lib/drv/boxkeep/tests/keepkit.h"
#include "lib/sim/testfit/testfit.h"

#include <errno.h>
#include <string.h>

enum { KEEPKIT_FILES = 16, KEEPKIT_STORAGE_BYTES = KEEPKIT_DISK_BYTES + 65536, KEEPKIT_TURNS = 600, KEEPKIT_PIECE = 65536 };

const attemptfile_key keepkit_key = {7, 1, 1};

static keepkit kit;
static _Alignas(16) unsigned char kit_storage[KEEPKIT_STORAGE_BYTES];
static char kit_flood_bytes[KEEPKIT_FLOOD_BYTES];
static char kit_copy[KEEPKIT_DISK_BYTES];
static pproc_sys_t kit_sys;
static uint8_t kit_digest[SHA256_BYTES];

static const simproc_chunk kit_talk[] = {{0, "first\n", 6, PPROC_STDOUT}, {100, "warn\n", 5, PPROC_STDERR}, {3000, "last\n", 5, PPROC_STDOUT}};
static const simproc_chunk kit_steps[] = {{0, "first\n", 6, PPROC_STDOUT}, {1000, "more\n", 5, PPROC_STDOUT}};
static const simproc_chunk kit_flood[] = {
    {0, kit_flood_bytes, KEEPKIT_PIECE, PPROC_STDOUT},
    {0, kit_flood_bytes + KEEPKIT_PIECE, KEEPKIT_PIECE, PPROC_STDOUT},
    {0, kit_flood_bytes + 2 * KEEPKIT_PIECE, KEEPKIT_PIECE, PPROC_STDOUT},
    {0, kit_flood_bytes + 3 * KEEPKIT_PIECE, KEEPKIT_PIECE, PPROC_STDOUT},
    {0, kit_flood_bytes + 4 * KEEPKIT_PIECE, KEEPKIT_PIECE, PPROC_STDOUT},
    {0, kit_flood_bytes + 5 * KEEPKIT_PIECE, KEEPKIT_PIECE, PPROC_STDOUT},
};

static const simproc_program kit_programs[] = {
    {.path = "/sim/talk", .chunks = kit_talk, .chunk_count = 3, .code = 7, .end_ms = KEEPKIT_LAST_MS, .user_us = 1500500, .system_us = 2700,
     .rss_bytes = 4194304, .ignores_term = true},
    {.path = "/sim/killed", .chunks = kit_talk, .chunk_count = 1, .end = SIMPROC_DIES, .code = 9},
    {.path = "/sim/flood", .chunks = kit_flood, .chunk_count = 6, .end = SIMPROC_EXITS},
    {.path = "/sim/brim", .chunks = kit_flood, .chunk_count = 5, .end = SIMPROC_EXITS, .code = 4},
    {.path = "/sim/held", .chunks = kit_talk, .chunk_count = 1, .end = SIMPROC_EXITS, .code = 3, .hold_ms = 600000},
    {.path = "/sim/deaf", .chunks = kit_talk, .chunk_count = 1, .end = SIMPROC_HANGS, .ignores_term = true},
    {.path = "/sim/hangs", .chunks = kit_talk, .chunk_count = 1, .end = SIMPROC_HANGS},
    {.path = "/sim/slow", .chunks = kit_steps, .chunk_count = 2, .code = 5, .end_ms = 4000, .ignores_term = true},
    {.path = "/sim/broken", .exec_error = ENOEXEC},
};

static const simproc_program kit_clears[] = {
    {.path = "/sim/clear", .chunks = kit_flood, .chunk_count = 2, .end = SIMPROC_EXITS, .end_ms = 40},
    {.path = "/sim/clear-fails", .end = SIMPROC_EXITS, .code = 1},
    {.path = "/sim/clear-dies", .end = SIMPROC_DIES, .code = 9},
    {.path = "/sim/clear-late", .end = SIMPROC_EXITS, .end_ms = KEEPKIT_CLEAR_LIMIT_MS + 2000, .ignores_term = true},
    {.path = "/sim/clear-hangs", .end = SIMPROC_HANGS, .ignores_term = true},
};

static ports_lock_err_t kit_acquire(void *ctx, core_str_t path, uint64_t deadline_ms) {
    const keepkit_lock *lock = ctx;
    if (path.len >= sizeof kit.lock_path) {
        return PORTS_LOCK_E_ARG;
    }
    if (kit.holder >= 0) {
        simclock_advance(&kit.clock, deadline_ms - keepkit_time());
        return PORTS_LOCK_E_BUSY;
    }
    memcpy(kit.lock_path, path.ptr, path.len);
    kit.lock_path[path.len] = '\0';
    kit.holder = lock->who;
    return PORTS_LOCK_OK;
}

static bool kit_held(void *ctx) {
    const keepkit_lock *lock = ctx;
    return kit.holder == lock->who;
}

static ports_lock_err_t kit_release(void *ctx) {
    if (!kit_held(ctx)) {
        return PORTS_LOCK_E_NOT_HELD;
    }
    kit.holder = -1;
    return PORTS_LOCK_OK;
}

static const ports_lock_ops_t kit_lock_ops = {kit_acquire, kit_release, kit_held};

static int64_t kit_open(void *ctx, const char *path, int32_t flags, int32_t mode) {
    const simproc *world = ctx;
    (void)flags;
    (void)mode;
    if (world->building >= 0) {
        return SIMPROC_NULL_FD;
    }
    if (strcmp(path, "/work/box") != 0) {
        return -ENOENT;
    }
    kit.opened_folders++;
    return KEEPKIT_CWD_FD;
}

bool keepkit_box_is_there(void) {
    return kit.box.there || (kit.box.appears_ms > 0u && keepkit_time() >= kit.box.appears_ms);
}

static bool kit_only(char *const words[], const char *word) {
    return words[0] != NULL && strcmp(words[0], word) == 0 && words[1] == NULL;
}

static int64_t kit_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    keepkit_box *box = &kit.box;
    if (box->command == NULL || strcmp(path, box->command) != 0) {
        return simproc_sys_execve(ctx, path, argv, envp);
    }
    if (box->clears < KEEPKIT_CLEARS) {
        box->at_ms[box->clears] = keepkit_time();
    }
    box->clears++;
    box->strange += kit_only(argv, box->command) && kit_only(envp, "HOME=/work") ? 0u : 1u;
    if (box->clears <= box->fails) {
        return simproc_sys_execve(ctx, "/sim/clear-fails", argv, envp);
    }
    if (keepkit_box_is_there()) {
        box->there = false;
        box->appears_ms = 0;
    }
    return simproc_sys_execve(ctx, path, argv, envp);
}

keepkit *keepkit_now(void) {
    return &kit;
}

uint64_t keepkit_time(void) {
    ports_clock_t clock = simclock_port(&kit.clock);
    return clock.ops->now_ms(clock.ctx);
}

core_str_t keepkit_flood(void) {
    return (core_str_t){kit_flood_bytes, sizeof kit_flood_bytes};
}

void keepkit_put(const char *name, const void *bytes, size_t count) {
    ports_kfs_t disk = simfs_port(&kit.disk);
    (void)disk.ops->replace(disk.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, 0600);
}

void keepkit_remove(const char *name) {
    const ports_kfs_err_t said = simfs_remove(&kit.disk, core_str_from_cstr(name));
    testfit_sure(said == PORTS_KFS_OK || said == PORTS_KFS_E_NOT_FOUND);
}

void keepkit_order(const char *cwd, const char *program) {
    static char words[4][64];
    static char text[BOXORDER_TEXT_BYTES];
    static boxorder order;
    size_t len;
    (void)strncpy(words[0], cwd, sizeof words[0] - 1u);
    (void)strncpy(words[1], program, sizeof words[1] - 1u);
    memcpy(words[2], "HOME=/work", sizeof "HOME=/work");
    order = (boxorder){.cwd = words[0], .environment = {words[2]}, .arguments = {words[1], words[1]}};
    if (kit.box.command != NULL) {
        (void)strncpy(words[3], kit.box.command, sizeof words[3] - 1u);
        order.clear[0] = words[3];
    }
    len = boxorder_write(text, &order);
    sha256_must(text, len, kit_digest);
    keepkit_put("c1-e1-a7.order", text, len);
    keepkit_wall(KEEPKIT_WALL_MS);
}

void keepkit_clear(const char *command) {
    kit.box.command = command;
    keepkit_order("/work/box", kit.program);
}

void keepkit_wall(uint64_t wall_limit_ms) {
    attemptfile_spec spec = {.key = keepkit_key, .job = 5, .wall_limit_ms = wall_limit_ms};
    uint8_t bytes[ATTEMPTFILE_SPEC_BYTES];
    memcpy(spec.spec_digest, kit_digest, sizeof kit_digest);
    testfit_sure(attemptfile_spec_write(bytes, &spec));
    keepkit_put("c1-e1-a7.spec", bytes, sizeof bytes);
}

void keepkit_stop(void) {
    keepkit_put("c1-e1-a7.stop", "", 0);
}

static void kit_add_programs(void) {
    for (size_t place = 0; place < sizeof kit_programs / sizeof kit_programs[0]; place++) {
        testfit_sure(simproc_program_add(&kit.world, &kit_programs[place]));
    }
    for (size_t place = 0; place < sizeof kit_clears / sizeof kit_clears[0]; place++) {
        testfit_sure(simproc_program_add(&kit.world, &kit_clears[place]));
    }
}

keepkit *keepkit_begin_world(const char *program, uint64_t seed) {
    memset(&kit, 0, sizeof kit);
    for (size_t place = 0; place < sizeof kit_flood_bytes; place++) {
        kit_flood_bytes[place] = "abcdefghijklmnopqrstuvwxyz"[(place * 31u >> 8) % 26u];
    }
    kit_sys = *simproc_table();
    kit_sys.open = kit_open;
    kit_sys.execve = kit_execve;
    kit.program = program;
    kit.boot = KEEPKIT_BOOT;
    kit.holder = -1;
    testfit_sure(simfs_init(&kit.disk, (simfs_storage){kit_storage, sizeof kit_storage}, KEEPKIT_FILES, KEEPKIT_DISK_BYTES));
    simclock_init(&kit.clock, KEEPKIT_START_MS);
    testfit_sure(simproc_init(&kit.world, simclock_port(&kit.clock), seed));
    kit_add_programs();
    keepkit_order("/work/box", program);
    return &kit;
}

boxkeep_config keepkit_config(int32_t who) {
    kit.locks[who].who = who;
    return (boxkeep_config){.files = simfs_port(&kit.disk), .lock = {&kit_lock_ops, &kit.locks[who]}, .clock = simclock_port(&kit.clock),
                            .sys = &kit_sys, .sys_ctx = &kit.world, .lock_folder = core_str_from_cstr("/keep"), .boot = kit.boot,
                            .limits = {KEEPKIT_DISK_BYTES, KEEPKIT_DISK_BYTES}, .lock_wait_ms = KEEPKIT_LOCK_WAIT_MS, .output_wait_ms = 2000,
                            .start_wait_ms = 10, .turn_wait_ms = KEEPKIT_TURN_MS, .drain_ms = KEEPKIT_DRAIN_MS, .retry_ms = KEEPKIT_RETRY_MS,
                            .stop_look_ms = KEEPKIT_LOOK_MS, .term_wait_ms = KEEPKIT_TERM_MS, .clear_limit_ms = KEEPKIT_CLEAR_LIMIT_MS,
                            .clear_again_ms = KEEPKIT_CLEAR_AGAIN_MS, .clear_retry_ms = KEEPKIT_CLEAR_RETRY_MS,
                            .clear_gap_ms = KEEPKIT_CLEAR_GAP_MS};
}

boxkeep_rc keepkit_start(int32_t who) {
    boxkeep_config config = keepkit_config(who);
    return boxkeep_begin(&kit.keepers[who], &config, &keepkit_key);
}

boxkeep_rc keepkit_settle(int32_t who) {
    boxkeep_config config = keepkit_config(who);
    return boxkeep_settle(&kit.keepers[who], &config, &keepkit_key);
}

boxkeep_rc keepkit_turn(int32_t who) {
    uint32_t wait_ms = UINT32_MAX;
    boxkeep_rc result = boxkeep_turn(&kit.keepers[who], &wait_ms);
    bool fits = wait_ms <= KEEPKIT_TURN_MS && kit.holder == (result == BOXKEEP_RUNS ? who : -1);
    kit.wrong_turns += fits && (wait_ms > 0u || result != BOXKEEP_RUNS) ? 0u : 1u;
    simclock_advance(&kit.clock, wait_ms);
    return result;
}

boxkeep_rc keepkit_live(int32_t who) {
    boxkeep_rc result = BOXKEEP_RUNS;
    for (uint32_t turn = 0; turn < KEEPKIT_TURNS && result == BOXKEEP_RUNS && !keepkit_dead(); turn++) {
        result = keepkit_turn(who);
    }
    return result;
}

bool keepkit_dead(void) {
    uint64_t free_bytes = 0;
    return simfs_free_bytes(&kit.disk, &free_bytes) != PORTS_KFS_OK;
}

uint64_t keepkit_used(void) {
    uint64_t free_bytes = 0;
    testfit_sure(simfs_free_bytes(&kit.disk, &free_bytes) == PORTS_KFS_OK);
    return KEEPKIT_DISK_BYTES - free_bytes;
}

bool keepkit_fault(simfs_fault_kind_t kind, uint64_t amount) {
    simfs_fault_t fault = {kind, amount};
    return simfs_fault(&kit.disk, &fault);
}

static bool kit_read(const char *name, size_t *count) {
    simfs_read whole = {kit_copy, sizeof kit_copy, count};
    return simfs_read_all(&kit.disk, core_str_from_cstr(name), &whole) == PORTS_KFS_OK;
}

bool keepkit_there(const char *name) {
    size_t count = 0;
    return kit_read(name, &count);
}

bool keepkit_holds(const char *name, core_str_t bytes) {
    size_t count = 0;
    return kit_read(name, &count) && count == bytes.len && memcmp(kit_copy, bytes.ptr, count) == 0;
}

bool keepkit_end(attemptfile_end *end) {
    size_t count = 0;
    return kit_read("c1-e1-a7.end", &count) && attemptfile_end_read((core_str_t){kit_copy, count}, end);
}

uint32_t keepkit_closed_folders(void) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < kit.world.log_count && place < SIMPROC_LOG; place++) {
        count += kit.world.log[place].call == SIMPROC_CALL_CLOSE && kit.world.log[place].target == KEEPKIT_CWD_FD ? 1u : 0u;
    }
    return count;
}

uint32_t keepkit_signals(uint64_t *first_ms) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < kit.world.log_count && place < SIMPROC_LOG; place++) {
        if (kit.world.log[place].call == SIMPROC_CALL_KILL) {
            *first_ms = count == 0u ? kit.world.log[place].at_ms : *first_ms;
            count++;
        }
    }
    return count;
}

uint32_t keepkit_starts(void) {
    uint32_t count = 0;
    for (size_t place = 0; place < sizeof kit_programs / sizeof kit_programs[0]; place++) {
        count += simproc_starts(&kit.world, kit_programs[place].path);
    }
    return count;
}

bool keepkit_digest_fits(const attemptfile_end *end) {
    static boxout again;
    uint8_t digest[SHA256_BYTES] = {0};
    boxout_config config = {simfs_port(&kit.disk),
                            {core_str_from_cstr("c1-e1-a7.out"), core_str_from_cstr("c1-e1-a7.err")},
                            {KEEPKIT_DISK_BYTES, KEEPKIT_DISK_BYTES},
                            1};
    return boxout_init(&again, &config) && boxout_digest(&again, digest) && memcmp(digest, end->result_digest, sizeof digest) == 0;
}
