#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

enum {
    BENCH_AREA = 262144,
    BENCH_STEP = 131072,
    BENCH_JOURNAL = 4194304,
    BENCH_FILL = 0x44,
    BENCH_WALL_MS = 3900000,
    BENCH_POSTERS = 2,
    BENCH_SCRATCH = 49152
};

typedef struct disk_bench_blob {
    uint32_t offset;
    uint32_t len;
} disk_bench_blob;

const int64_t disk_bench_t0 = 1700000000000000;

static evtest_kit bench_kit;
static run_table bench_runs;
static run_disk_state bench_disk;
static run_ledger_state bench_ledger;
static disk_bench_blob bench_blobs[DISK_BENCH_BLOBS];
static unsigned char bench_pool[DISK_BENCH_POOL_BYTES];
static uint32_t bench_pool_used;
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_runs, .state_bytes = sizeof bench_runs},
    {.module = &run_disk_module, .state = &bench_disk, .state_bytes = sizeof bench_disk},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_DISK_WATCH, &run_disk_watch_entry},
    {RUN_WANTED, &run_wanted_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_REFUSED, &run_refused_entry},
    {RUN_LOST, &run_lost_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
};

static void bench_hash(uint32_t blob, uint8_t *hash) {
    memset(hash, BENCH_FILL, PROC_HASH_BYTES);
    memcpy(hash, &blob, sizeof blob);
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    uint8_t want[PROC_HASH_BYTES];
    (void)context;
    *bytes = 0u;
    for (uint32_t blob = 0u; blob < bench_blob_count; blob++) {
        bench_hash(blob, want);
        if (memcmp(want, hash, sizeof want) != 0) continue;
        *bytes = bench_blobs[blob].len;
        return bench_pool + bench_blobs[blob].offset;
    }
    return NULL;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = clockwake_least(run_disk_need(&bench_disk), run_keep_need(&bench_runs));
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config bench_clock = {
    .need = bench_need,
    .wake_selector = "run.disk",
    .wake_offset = offsetof(run_disk_state, look) + offsetof(run_disk_look, wake_s),
    .tick_kind = RUN_CLOCK_TICK,
    .wake_kind = RUN_CLOCK_WAKE,
    .posters = BENCH_POSTERS};

const evtest *disk_bench_view(void) {
    return &bench_kit.bench;
}

bool disk_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.disk",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of,
                               .need = &bench_clock};
    memset(&bench_runs, 0, sizeof bench_runs);
    memset(&bench_disk, 0, sizeof bench_disk);
    memset(&bench_ledger, 0, sizeof bench_ledger);
    bench_pool_used = 0u;
    bench_blob_count = 0u;
    bench_starts = 1u;
    bench_now = disk_bench_t0;
    if (evtest_kit_open(&bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now) == EVTEST_OK;
}

void disk_bench_advance(uint64_t seconds) {
    bench_now += (int64_t)(seconds * DISK_BENCH_SEC_US);
}

int64_t disk_bench_now(void) {
    return bench_now;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_now += DISK_BENCH_SEC_US;
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc disk_bench_watch(uint8_t value) {
    run_disk_watch watch = {.watch = value};
    return bench_step(RUN_DISK_WATCH, &watch, sizeof watch);
}

evtest_rc disk_bench_tick(uint32_t missed, uint32_t at_s) {
    clock_tick tick = {.missed = missed, .at_s = at_s, .asked_s = at_s};
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

bool disk_bench_next_look(uint32_t at_s) {
    for (uint32_t tries = 0u; tries < 3u; tries++) {
        uint32_t need_s = run_disk_need(&bench_disk).seconds;
        if (need_s == 0u || disk_bench_tick(need_s - 1u, at_s) != EVTEST_OK) return false;
        if (disk_bench_kinds(RUN_WANTED) == 1u) return true;
    }
    return false;
}

evtest_rc disk_bench_output(uint64_t step_id, uint8_t stream, uint32_t index, core_str_t data) {
    proc_output_stored stored = {.run_id = step_id, .index = index, .stream = stream, .length = testfit_u32(data.len)};
    if (bench_blob_count >= DISK_BENCH_BLOBS || data.len > DISK_BENCH_POOL_BYTES - bench_pool_used) return EVTEST_ARG;
    if (data.len > 0u) memcpy(bench_pool + bench_pool_used, data.ptr, data.len);
    bench_blobs[bench_blob_count] = (disk_bench_blob){.offset = bench_pool_used, .len = testfit_u32(data.len)};
    bench_pool_used += testfit_u32(data.len);
    bench_hash(bench_blob_count, stored.hash);
    bench_blob_count++;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc disk_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks) {
    proc_exited exited = {.run_id = step_id, .stdout_chunks = chunks, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

static evtest_rc disk_end_killed(uint64_t step_id) {
    proc_killed killed = {.run_id = step_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    return bench_step(RUN_PROC_KILLED, &killed, sizeof killed);
}

static evtest_rc disk_end_timed(uint64_t step_id) {
    proc_timed_out timed = {.run_id = step_id, .wall_limit_ms = BENCH_WALL_MS, .signal = 9};
    return bench_step(RUN_PROC_TIMED_OUT, &timed, sizeof timed);
}

static evtest_rc disk_end_unknown(uint64_t step_id) {
    proc_unknown unknown = {.run_id = step_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    return bench_step(RUN_PROC_UNKNOWN, &unknown, sizeof unknown);
}

static evtest_rc disk_end_start_refused(uint64_t step_id) {
    proc_start_refused refused = {.run_id = step_id, .reason = PROC_REFUSED_BAD_CWD};
    return bench_step(RUN_PROC_START_REFUSED, &refused, sizeof refused);
}

static evtest_rc disk_end_refused(uint64_t step_id) {
    run_refused stop = {.run_id = step_id, .reason = RUN_REFUSED_AT_CAPACITY};
    return bench_step(RUN_REFUSED, &stop, sizeof stop);
}

static evtest_rc disk_end_lost(uint64_t step_id) {
    run_lost lost = {.run_id = step_id, .request_seq = 1u, .starts = bench_starts,
                     .request_kind = RUN_PROC_START_WANTED, .reason = RUN_LOST_RESTARTED};
    return bench_step(RUN_LOST, &lost, sizeof lost);
}

evtest_rc disk_bench_end(uint16_t kind, uint64_t step_id) {
    if (kind == RUN_PROC_EXITED) return disk_bench_exit(step_id, 1, 1u);
    if (kind == RUN_PROC_KILLED) return disk_end_killed(step_id);
    if (kind == RUN_PROC_TIMED_OUT) return disk_end_timed(step_id);
    if (kind == RUN_PROC_UNKNOWN) return disk_end_unknown(step_id);
    if (kind == RUN_PROC_START_REFUSED) return disk_end_start_refused(step_id);
    if (kind == RUN_REFUSED) return disk_end_refused(step_id);
    if (kind == RUN_LOST) return disk_end_lost(step_id);
    return EVTEST_ARG;
}

evtest_rc disk_bench_other_run(uint64_t run_id) {
    static const char tail[] = "gitgh";
    unsigned char bytes[sizeof(run_wanted) + sizeof tail];
    run_wanted want = {.run_id = run_id, .wall_limit_ms = BENCH_WALL_MS, .program_bytes = 3u, .cwd_bytes = 2u, .stream_mask = 3u};
    memcpy(bytes, &want, sizeof want);
    memcpy(bytes + sizeof want, tail, sizeof tail);
    return bench_step(RUN_WANTED, bytes, sizeof want + sizeof tail - 1u);
}

evtest_rc disk_bench_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    return evtest_kit_fold(&bench_kit, &event);
}

evtest_rc disk_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

evtest_rc disk_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

uint32_t disk_bench_odd(void) {
    return bench_disk.book.odd;
}

const run_disk_state *disk_bench_state(void) {
    return &bench_disk;
}

uint64_t disk_bench_step_id(void) {
    if (bench_disk.look.step_run == 0u) return 0u;
    return steps_id(bench_disk.look.step_run, STEPS_DISK);
}

uint32_t disk_bench_kinds(uint16_t kind) {
    uint32_t found = 0u;
    for (uint32_t index = 0u; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

uint32_t disk_bench_wakes(void) {
    return evtest_wake_count(&bench_kit.bench);
}

bool disk_bench_last_wanted(run_wanted *fixed, unsigned char *tail, uint32_t cap, uint32_t *tail_len) {
    bool found = false;
    uint32_t fixed_len = testfit_u32(sizeof *fixed);
    for (uint32_t index = 0u; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != RUN_WANTED) continue;
        if (head.len < fixed_len || head.len - fixed_len > cap) return false;
        memcpy(fixed, payload, fixed_len);
        *tail_len = head.len - fixed_len;
        memcpy(tail, payload + fixed_len, *tail_len);
        found = true;
    }
    return found;
}

bool disk_bench_nth_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0u;
    for (uint32_t index = 0u; index < evtest_output_count(&bench_kit.bench); index++) {
        if (!evtest_output(&bench_kit.bench, index, head, payload) || head->kind != kind) continue;
        if (seen == nth) return true;
        seen++;
    }
    return false;
}

bool disk_bench_put_free(core_buf_t *buf, uint8_t root, uint64_t free_bytes, const char *path) {
    size_t len = strlen(path);
    diskline line = {.kind = DISKLINE_FREE, .root = root, .state = DISKLINE_STATE_WHOLE,
                     .free_bytes = free_bytes, .size_bytes = free_bytes + UINT64_C(50) * DISK_BENCH_GIB,
                     .floor_bytes = UINT64_C(10) * DISK_BENCH_GIB, .path_len = testfit_u8(len)};
    if (len == 0u || len > DISKLINE_PATH_MAX) return false;
    memcpy(line.path, path, len);
    return diskline_write(buf, &line);
}

static bool bench_put_answer(core_buf_t *buf, diskline *line, const char *name) {
    size_t len = strlen(name);
    if (len > DISKLINE_NAME_MAX) return false;
    if (len > 0u) memcpy(line->name, name, len);
    line->name_len = testfit_u8(len);
    line->kind = DISKLINE_SIZE;
    line->state = DISKLINE_STATE_WHOLE;
    line->entries = 10u;
    line->newest_us = disk_bench_t0;
    line->took_ms = 5000u;
    return diskline_write(buf, line);
}

bool disk_bench_put_size(core_buf_t *buf, uint64_t number, uint64_t bytes, const char *name) {
    diskline line = {.number = number, .bytes = bytes};
    return bench_put_answer(buf, &line, name);
}

bool disk_bench_put_size_at(core_buf_t *buf, uint8_t root, uint64_t number, uint64_t bytes) {
    diskline line = {.root = root, .number = number, .bytes = bytes};
    return bench_put_answer(buf, &line, "dir");
}

bool disk_bench_put_found(core_buf_t *buf, uint64_t number, uint8_t hidden, const char *name) {
    size_t len = hidden != 0u ? 0u : strlen(name);
    diskline line = {.kind = DISKLINE_FOUND, .root = 0u, .number = number, .hidden = hidden,
                     .name_len = testfit_u8(len)};
    if (len > DISKLINE_NAME_MAX) return false;
    if (len > 0u) memcpy(line.name, name, len);
    return diskline_write(buf, &line);
}

bool disk_bench_put_gone(core_buf_t *buf, uint8_t root, uint64_t number) {
    diskline line = {.kind = DISKLINE_GONE, .root = root, .number = number};
    return diskline_write(buf, &line);
}

bool disk_bench_put_end(core_buf_t *buf, uint8_t last_root, uint32_t folders) {
    diskline line = {.kind = DISKLINE_END, .root = last_root, .folders = folders, .done = 1u};
    return diskline_write(buf, &line);
}

bool disk_bench_asked(core_str_t *life, core_str_t *list) {
    static unsigned char tail[DISK_BENCH_TAIL_MAX];
    run_wanted want = {0};
    uint32_t len = 0u;
    uint32_t start;
    if (!disk_bench_last_wanted(&want, tail, sizeof tail, &len) || want.arg_count != 2u) return false;
    start = (uint32_t)want.program_bytes + want.cwd_bytes;
    if (len != start + want.args_bytes || len == start || tail[len - 1u] != 0u) return false;
    *life = core_str_from_cstr((const char *)tail + start);
    if (start + life->len + 1u >= len) return false;
    *list = core_str_from_cstr((const char *)tail + start + life->len + 1u);
    return start + life->len + list->len + 2u == len;
}

uint32_t disk_bench_items(core_str_t list, const char *mark) {
    size_t len = strlen(mark);
    uint32_t seen = 0u;
    for (size_t idx = 0u; idx + len <= list.len; idx++) {
        if (memcmp(list.ptr + idx, mark, len) == 0) seen++;
    }
    return seen;
}
