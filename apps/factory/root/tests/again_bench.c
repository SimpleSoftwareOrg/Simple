#include "apps/factory/root/tests/again_bench.h"

#include <stddef.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum {
    SIM_STDOUT = 0,
    SIM_STDERR = 1,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    AGENT_END_MS = 3000,
    RUN_MS = 15000,
    MOST_TURNS = 4000,
    TOOLS = 15, AGENT_TOOL = 1,
    TOOL_HARVEST = 0,
    TOOL_PLAIN = 13,
    TOOL_SCAN = 14,
    CALL_BYTES = 512,
    BLOB_LIST = 32,
    BLOB_READ_BYTES = 65536,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

const char again_bench_secret[] = "zebra-quartz-7";

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":\"";
static const char NOTE[] = ",\"note\":\"README.md:2 says two, it must say three (zebra-quartz-7)\"";
static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char LIST[] = "576\tSay it\n648\tDraw it\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char NO_PULL[] = "0\n";
static const char PULL[] = "812\n";
static const char CHECKS[] = "OPEN 31 28 3 MERGEABLE\n";
static const char LINES[] = "working\n";
static const char OLDER[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";
static const char NEWER[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..3333333333333333333333333333333333333333 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,3 @@\n one\n+two\n+three\n";

static const char REPORT[] = "{\"files_changed\":[\"README.md\"],\"checks\":[{\"command\":\"grep zebra-quartz-7 README.md\","
                             "\"result\":\"passed\"}],\"open_questions\":[]}\n";

static simproc_chunk harvest_chunks[] = {
    {.at_ms = TOOL_MS, .bytes = OLDER, .len = sizeof OLDER - 1u, .stream = SIM_STDOUT},
    {.at_ms = TOOL_MS, .bytes = REPORT, .len = sizeof REPORT - 1u, .stream = SIM_STDERR}};
static simproc_chunk publish_chunk = {.at_ms = TOOL_MS, .bytes = OLDER, .len = sizeof OLDER - 1u, .stream = SIM_STDOUT};
static simproc_chunk applied_chunk = {.at_ms = TOOL_MS, .bytes = OLDER, .len = sizeof OLDER - 1u, .stream = SIM_STDOUT};
static const simproc_chunk agent_chunk = {.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u, .stream = SIM_STDERR};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u, .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk checks_chunk = {.at_ms = TOOL_MS, .bytes = CHECKS, .len = sizeof CHECKS - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = harvest_chunks, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "run", .chunks = &agent_chunk, .chunk_count = 1, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/docker", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "list", .chunks = &list_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "GET", .chunks = &find_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "POST", .chunks = &make_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .chunks = &checks_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "ls-remote", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &publish_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "--cached", .chunks = &applied_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = again_scan_file, .word = "--plain", .end_ms = TOOL_END_MS},
    {.path = again_scan_file, .end_ms = TOOL_END_MS}};
static const simproc_program placer = {.path = "/usr/bin/install", .end_ms = TOOL_END_MS};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static char hash_room[AGAIN_NAME_BYTES];
static unsigned char blob_bytes[BLOB_READ_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

typedef struct record_count {
    uint32_t kind;
    uint32_t found;
} record_count;

static void give(simproc_chunk *chunk, bool newer) {
    chunk->bytes = newer ? NEWER : OLDER;
    chunk->len = newer ? sizeof NEWER - 1u : sizeof OLDER - 1u;
}

void again_bench_agent(int32_t code, int32_t exec_error) {
    procs_world.programs[AGENT_TOOL].code = code;
    procs_world.programs[AGENT_TOOL].exec_error = exec_error;
}

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(void) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return simproc_program_add(&procs_world, &placer);
}

static const hostsim_process_ops parent_died_ops = {.ended = parent_died};

static bool host_made(uint8_t engine) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &parent_died_ops, .process_context = &procs_world};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    given.credentials = again_files_settings(sim_host.credentials, engine);
    return given.credentials != NULL && hostsim_init(&sim_host, &given);
}

bool again_bench_waited(void) {
    return hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING;
}

bool again_bench_open(uint8_t engine) {
    again_bench_newer(false, false);
    give(&applied_chunk, false);
    again_watch_reset(again_bench_secret);
    if (!again_files_make() || !host_made(engine)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use_table(&procs_world, &sim_host.clock, again_watch_table()) || !add_tools()) return false;
    if (hostsim_serve_keys(&sim_host) != 1 || hostsim_start(&sim_host) != HOSTSIM_RUNNING) return false;
    return again_bench_waited();
}

bool again_bench_stop(void) {
    bool stopped = hostsim_stop(&sim_host) == ROOT_EXIT_OK;
    again_files_remove();
    return stopped;
}

bool again_bench_close(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return again_bench_stop() && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static core_str_t call_of(const char *action, uint64_t run_id) {
    core_buf_t call;
    CORE_BUF_START(&call, call_room);
    core_buf_put_str(&call, core_str_from_cstr(CALL_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(action));
    core_buf_put_str(&call, core_str_from_cstr(strcmp(action, "start") == 0 ? "\",\"issue\":" : "\",\"run\":"));
    core_buf_put_u64(&call, run_id);
    if (strcmp(action, "again") == 0) core_buf_put_str(&call, core_str_from_cstr(NOTE));
    core_buf_put_str(&call, core_str_from_cstr("}}}"));
    return core_buf_str(&call);
}

static bool holds(core_str_t text, const char *want) {
    return core_str_find(text, core_str_from_cstr(want)) != CORE_NPOS;
}

static core_str_t asked(core_str_t body) {
    hostsim_request request = {.body = body, .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return core_str_from_cstr("");
    return hostsim_body_of(&sim_host, client);
}

static bool answered(core_str_t body, const char *want, const char *error) {
    core_str_t got = asked(body);
    return holds(got, want) && holds(got, error) && !holds(got, again_bench_secret);
}

bool again_bench_says(const char *action, uint64_t run_id, const char *want) {
    return answered(call_of(action, run_id), want, "\"isError\":false");
}

bool again_bench_refuses(const char *action, uint64_t run_id, const char *want) {
    return answered(call_of(action, run_id), want, "\"isError\":true");
}

const run_ledger_row *again_bench_row(uint64_t run_id) {
    static const run_ledger_row none = {.phase = RUN_PHASE_FREE};
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = NULL;
    if (book != NULL && bytes == sizeof *book) row = run_id == 0u ? run_ledger_newest(book) : run_ledger_find(book, run_id);
    return row == NULL ? &none : row;
}

void again_bench_newer(bool harvest, bool publish) {
    give(&harvest_chunks[0], harvest);
    give(&publish_chunk, publish);
}

void again_bench_report(void) {
    procs_world.programs[TOOL_HARVEST].chunk_count = 2;
}

bool again_bench_shows(const char *action, uint64_t run_id) {
    core_str_t got = asked(call_of(action, run_id));
    return holds(got, again_bench_secret) && holds(got, "\"isError\":false");
}

void again_bench_apply_other(void) {
    give(&applied_chunk, true);
}

void again_bench_scan(char letter, int32_t code) {
    procs_world.programs[letter == 'n' ? TOOL_PLAIN : TOOL_SCAN].code = code;
}

bool again_bench_until(char letter) {
    for (uint32_t turn = 0; turn < MOST_TURNS; turn++) {
        if (again_watch_count(letter) > 0u) return true;
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return false;
}

bool again_bench_crash(void) {
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING && again_bench_waited();
}

uint32_t again_bench_orphans(void) {
    return simproc_orphans_alive(&procs_world);
}

const char *again_bench_hash(const uint8_t *hash) {
    static const char digits[] = "0123456789abcdef";
    memset(hash_room, 0, sizeof hash_room);
    for (uint32_t index = 0; index + 1u < sizeof hash_room; index += 2u) {
        hash_room[index] = digits[hash[index / 2u] >> 4u];
        hash_room[index + 1u] = digits[hash[index / 2u] & 15u];
    }
    return hash_room;
}

bool again_bench_lose(const char *name) {
    ports_kfs_t files = hostsim_files(&sim_host, HOSTSIM_PLACE_BLOBS);
    return files.ops->remove(files.ctx, core_str_from_cstr(name)) == PORTS_KFS_OK;
}

bool again_bench_spoil(const char *name) {
    ports_kfs_t files = hostsim_files(&sim_host, HOSTSIM_PLACE_BLOBS);
    size_t bytes = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr(name), (ports_room_t){blob_bytes, sizeof blob_bytes}, &bytes) != PORTS_KFS_OK) return false;
    if (bytes < 2u) return false;
    blob_bytes[bytes - 2u] ^= 1u;
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){blob_bytes, bytes}, 0600) == PORTS_KFS_OK;
}

static bool blob_holds(ports_kfs_t files, const char *name, const char *text) {
    size_t bytes = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr(name), (ports_room_t){blob_bytes, sizeof blob_bytes}, &bytes) != PORTS_KFS_OK) return true;
    return holds((core_str_t){.ptr = (const char *)blob_bytes, .len = bytes}, text);
}

uint32_t again_bench_blobs(const char *text, char *name) {
    static ports_kfs_dirent_t entries[BLOB_LIST];
    ports_kfs_t files = hostsim_files(&sim_host, HOSTSIM_PLACE_BLOBS);
    uint32_t count = 0;
    uint32_t found = 0;
    bool more = false;
    if (files.ops->list(files.ctx, core_str_from_cstr(""), (ports_kfs_page_t){entries, BLOB_LIST, &count, &more}) != PORTS_KFS_OK || more) return UINT32_MAX;
    for (uint32_t index = 0; index < count; index++) {
        if (!blob_holds(files, entries[index].name, text)) continue;
        memcpy(name, entries[index].name, AGAIN_NAME_BYTES);
        found++;
    }
    return found;
}

static bool count_record(void *context, const rawfile_record *record) {
    record_count *count = context;
    core_str_t text = {.ptr = (const char *)record->bytes, .len = record->size};
    if ((count->kind == 0u || record->head.kind == count->kind) && holds(text, again_bench_secret)) count->found++;
    return true;
}

uint32_t again_bench_records(uint32_t kind) {
    record_count count = {.kind = kind};
    return hostsim_records(&sim_host, count_record, &count) == RAWFILE_OK ? count.found : UINT32_MAX;
}

uint32_t again_bench_lines(void) {
    return hostsim_said(&sim_host, again_bench_secret);
}
