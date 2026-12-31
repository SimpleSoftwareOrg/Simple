#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    SIM_STDOUT = 0,
    SIM_STDERR = 1,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    SLOW_END_MS = 28000,
    WORDS_END_MS = 6000,
    AGENT_END_MS = 3000,
    LONG_AGENT_MS = 12000,
    HELD_AGENT_MS = 40000,
    RUN_MS = 15000,
    STOP_MS = 6000,
    LATER_MS = 200000,
    TURNS = 100000,
    TOOLS = 16,
    TOOL_HARVEST = 0,
    TOOL_KILL = 2,
    TOOL_AGENT = 3,
    TOOL_PUSH = 11,
    OLD_RUNS = 7,
    FIRST_OLD_ISSUE = 600,
    OLD_PUBLISHED = 2,
    CALL_BYTES = 512,
    WORDS_BYTES = 128,
    SETTINGS_BYTES = 8192,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char SETTING_TWO[] = "FACTORY_RUNS_AT_ONCE=2\n";
static const char ASK_FIRST[] = "\"start\",\"issue\":576";
static const char ASK_SECOND[] = "\"start\",\"issue\":648";
static const char ASK_THIRD[] = "\"start\",\"issue\":577";

static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char NO_PULL[] = "0\n";
static const char PULL[] = "812\n";
static const char CHECKS[] = "OPEN 31 28 3 CONFLICTING\n";
static const char LINES[] = "working\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const char REPORT[] = "{\"checks\":[],\"done_when\":[{\"item\":\"it is said\",\"answer\":\"met\",\"note\":\"\"}]}\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT};
static const simproc_chunk harvest_chunks[] = {
    {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT},
    {.at_ms = TOOL_MS, .bytes = REPORT, .len = sizeof REPORT - 1u, .stream = SIM_STDERR}};
static const simproc_chunk agent_chunk = {.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u, .stream = SIM_STDERR};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk checks_chunk = {.at_ms = TOOL_MS, .bytes = CHECKS, .len = sizeof CHECKS - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = harvest_chunks, .chunk_count = 2, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "kill", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = &agent_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "state,statusCheckRollup", .chunks = &checks_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "GET", .chunks = &find_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "POST", .chunks = &make_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "ls-remote", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &patch_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "push", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};


static const simproc_program words_reader = {.path = "/usr/bin/factory-said", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS};

static const simproc_program endless_look = {.path = "/usr/bin/factory-disk", .end = SIMPROC_HANGS};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];
static char settings_room[SETTINGS_BYTES];
static bool disk_watched;

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool set_two(void) {
    ports_kfs_t files = simfs_port(&sim_host.secret_fs);
    core_buf_t lines;
    (void)core_buf_init(&lines, settings_room, sizeof settings_room);
    core_buf_put_str(&lines, core_str_from_cstr(sim_host.credentials));
    core_buf_put_str(&lines, core_str_from_cstr(SETTING_TWO));
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){settings_room, core_buf_len(&lines)}, 0600) == PORTS_KFS_OK;
}

static bool ran(uint32_t span_ms) {
    return hostsim_run_for(&sim_host, span_ms) == HOSTSIM_RUNNING;
}

static bool waited(void) {
    return ran(RUN_MS);
}

static bool add_tools(void) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    if (disk_watched) procs_world.programs[TOOL_PUSH] = endless_look;
    return true;
}

static bool use_procs(void) {
    return disk_watched ? procs_twin_use_disk(&procs_world, &sim_host.clock) : procs_twin_use(&procs_world, &sim_host.clock);
}

static const hostsim_process_ops parent_died_ops = {.ended = parent_died};

static bool start_factory(void) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &parent_died_ops,
                            .process_context = &procs_world};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given) || !set_two()) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!use_procs() || !add_tools()) return false;
    if (hostsim_serve_keys(&sim_host) != 1 || hostsim_start(&sim_host) != HOSTSIM_RUNNING) return false;
    return waited();
}

static core_str_t call_of(const char *arguments) {
    core_buf_t call;
    (void)core_buf_init(&call, call_room, sizeof call_room);
    core_buf_put_str(&call, core_str_from_cstr(CALL_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(arguments));
    core_buf_put_str(&call, core_str_from_cstr(CALL_END));
    return core_buf_str(&call);
}

static bool answered(const char *arguments, const char *text) {
    hostsim_request request = {.body = call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(text)) != CORE_NPOS;
}

static bool taken(const char *arguments) {
    return answered(arguments, "\"isError\":false");
}

static bool ordered(const char *action, uint64_t run_id) {
    static char words[WORDS_BYTES];
    core_buf_t asked;
    (void)core_buf_init(&asked, words, sizeof words);
    core_buf_put_str(&asked, core_str_from_cstr("\""));
    core_buf_put_str(&asked, core_str_from_cstr(action));
    core_buf_put_str(&asked, core_str_from_cstr("\",\"run\":"));
    core_buf_put_u64(&asked, run_id);
    return taken(core_buf_cstr(&asked));
}

static const run_ledger_book *ledger(void) {
    uint32_t bytes = 0;
    return hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
}

static const run_ledger_row *row_of(uint64_t run_id) {
    static const run_ledger_row none;
    const run_ledger_row *row = run_ledger_find(ledger(), run_id);
    return row == NULL ? &none : row;
}

static uint8_t phase_of(uint64_t run_id) {
    return row_of(run_id)->phase;
}

static uint64_t started(const char *arguments) {
    const run_ledger_row *row;
    if (!taken(arguments)) return 0;
    row = run_ledger_newest(ledger());
    return row == NULL ? 0 : row->run_id;
}

typedef struct two_runs {
    uint64_t first;
    uint64_t second;
} two_runs;

static bool both_are(two_runs runs, uint8_t phase) {
    return phase_of(runs.first) == phase && phase_of(runs.second) == phase;
}

static two_runs started_two(ctest_t *test) {
    two_runs runs = {.first = 0};
    runs.first = started(ASK_FIRST);
    runs.second = started(ASK_SECOND);
    CHECK(test, runs.first != 0u && runs.second != 0u && runs.first != runs.second);
    for (uint32_t turn = 0; turn < TURNS && !both_are(runs, RUN_PHASE_RUNNING); turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) break;
    }
    CHECK(test, both_are(runs, RUN_PHASE_RUNNING));
    return runs;
}

static bool replays(void) {
    static evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static uint32_t harvests(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/docker", "--name=factory-harvest-");
}

static void t_two_runs_work_to_the_end(ctest_t *test) {
    two_runs runs;
    CHECK(test, start_factory());
    runs = started_two(test);
    CHECK(test, answered(ASK_THIRD, "busy") && answered(ASK_FIRST, "busy"));
    CHECK(test, answered("\"stop\"", "name the run"));
    CHECK(test, waited());
    CHECK(test, both_are(runs, RUN_PHASE_READY));
    CHECK_EQ_U64(test, harvests(), 2u);
    CHECK(test, replays());
}

static void t_a_stop_of_the_older_leaves_the_newer(ctest_t *test) {
    two_runs runs;
    CHECK(test, start_factory());
    procs_world.programs[TOOL_AGENT].end_ms = LONG_AGENT_MS;
    runs = started_two(test);
    CHECK(test, ordered("stop", runs.first) && ran(STOP_MS));
    CHECK(test, phase_of(runs.first) != RUN_PHASE_RUNNING);
    CHECK_EQ_U64(test, phase_of(runs.second), RUN_PHASE_RUNNING);
    CHECK(test, waited());
    CHECK_EQ_U64(test, phase_of(runs.second), RUN_PHASE_READY);
    CHECK(test, replays());
}

static bool places_are(two_runs runs) {
    return row_of(runs.first)->place == 0u && row_of(runs.second)->place == RUN_PLACE_SECOND;
}

static void t_the_second_place_is_there_after_a_restart_right_after_the_start(ctest_t *test) {
    two_runs runs;
    CHECK(test, start_factory());
    runs.first = started(ASK_FIRST);
    runs.second = started(ASK_SECOND);
    CHECK(test, places_are(runs));
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    CHECK(test, hostsim_start(&sim_host) == HOSTSIM_RUNNING && waited());
    CHECK(test, places_are(runs));
    CHECK(test, replays());
}

static void t_a_place_stays_taken_while_its_run_collects_across_a_restart(ctest_t *test) {
    two_runs runs;
    uint64_t later;
    CHECK(test, start_factory());
    procs_world.programs[TOOL_AGENT].end_ms = HELD_AGENT_MS;
    runs = started_two(test);
    CHECK(test, ordered("stop", runs.second) && ran(STOP_MS));
    procs_world.programs[TOOL_HARVEST].end_ms = LATER_MS;
    CHECK(test, ordered("stop", runs.first) && ran(STOP_MS));
    CHECK_EQ_U64(test, phase_of(runs.first), RUN_PHASE_HARVESTING);
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    CHECK(test, hostsim_start(&sim_host) == HOSTSIM_RUNNING && ran(STOP_MS));
    later = started(ASK_THIRD);
    CHECK_EQ_U64(test, phase_of(runs.first), RUN_PHASE_HARVESTING);
    CHECK(test, later != 0u);
    CHECK_EQ_U64(test, row_of(later)->place, RUN_PLACE_SECOND);
}

static void make_old_runs(ctest_t *test, uint64_t *old) {
    for (uint32_t index = 0; index < OLD_RUNS; index++) {
        static char words[WORDS_BYTES];
        core_buf_t asked;
        (void)core_buf_init(&asked, words, sizeof words);
        core_buf_put_str(&asked, core_str_from_cstr("\"start\",\"issue\":"));
        core_buf_put_u64(&asked, FIRST_OLD_ISSUE + index);
        old[index] = started(core_buf_cstr(&asked));
        CHECK(test, old[index] != 0u && waited());
    }
    CHECK(test, ordered("publish", old[OLD_RUNS - 1]) && waited());
}

static bool is_slow(const char *path) {
    static const char *const slow[] = {"/usr/bin/git", "/usr/bin/gh", "/usr/bin/rm", "/usr/bin/factory-said"};
    for (size_t index = 0; index < sizeof slow / sizeof slow[0]; index++) {
        if (strcmp(path, slow[index]) == 0) return true;
    }
    return false;
}

static void slow_down_the_rest(void) {
    for (uint32_t index = 0; index < (uint32_t)procs_world.program_count; index++) {
        simproc_program *program = &procs_world.programs[index];
        if (program->word != NULL && strcmp(program->word, "GET") == 0) program->word = "list";
        if (is_slow(program->path)) program->end_ms = SLOW_END_MS;
    }
    procs_world.programs[TOOL_HARVEST].end_ms = WORDS_END_MS;
}

static void take_every_place(ctest_t *test, const uint64_t *old) {
    for (uint32_t index = 0; index < OLD_PUBLISHED; index++) CHECK(test, ordered("publish", old[index]));
    for (uint32_t index = OLD_PUBLISHED; index < OLD_RUNS - 1; index++) CHECK(test, ordered("discard", old[index]));
    (void)answered("\"issues\"", "");
}

static const run_table *kept(void) {
    uint32_t bytes = 0;
    return hostsim_state(&sim_host, FACTORY_TASK, "run.table", &bytes);
}

static void ends_with_every_place_taken(ctest_t *test, uint32_t wait_ms) {
    static uint64_t old[OLD_RUNS];
    two_runs runs;
    CHECK(test, start_factory());
    procs_world.programs[TOOL_KILL] = words_reader;
    make_old_runs(test, old);
    procs_world.programs[TOOL_AGENT].end_ms = HELD_AGENT_MS;
    runs = started_two(test);
    slow_down_the_rest();
    CHECK(test, ran(wait_ms));
    take_every_place(test, old);
    CHECK(test, ran(LATER_MS));
    CHECK_EQ_U64(test, kept()->refused, 0u);
    CHECK(test, both_are(runs, RUN_PHASE_READY));
}

static void t_two_ends_find_a_place_early(ctest_t *test) {
    ends_with_every_place_taken(test, 15000u);
}

static void t_two_ends_find_a_place_late(ctest_t *test) {
    ends_with_every_place_taken(test, 27000u);
}

static void ends_beside_a_look(ctest_t *test, uint32_t wait_ms) {
    const run_disk_state *watch;
    uint32_t bytes = 0;
    disk_watched = true;
    ends_with_every_place_taken(test, wait_ms);
    disk_watched = false;
    watch = hostsim_state(&sim_host, FACTORY_TASK, "run.disk", &bytes);
    CHECK_EQ_U64(test, bytes, sizeof *watch);
    CHECK(test, watch != NULL && watch->look.step_run != 0u);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/factory-disk", NULL), 1u);
}

static void t_a_look_never_blocks_a_harvest_early(ctest_t *test) {
    ends_beside_a_look(test, 15000u);
}

static void t_a_look_never_blocks_a_harvest_late(ctest_t *test) {
    ends_beside_a_look(test, 27000u);
}

CTEST_SUITE("factory_two",
            {"a_place_stays_taken_while_its_run_collects_across_a_restart",
             t_a_place_stays_taken_while_its_run_collects_across_a_restart},
            {"two_runs_work_to_the_end", t_two_runs_work_to_the_end},
            {"the_second_place_is_there_after_a_restart_right_after_the_start",
             t_the_second_place_is_there_after_a_restart_right_after_the_start},
            {"a_stop_of_the_older_leaves_the_newer", t_a_stop_of_the_older_leaves_the_newer},
            {"two_ends_find_a_place_early", t_two_ends_find_a_place_early},
            {"two_ends_find_a_place_late", t_two_ends_find_a_place_late},
            {"a_look_never_blocks_a_harvest_early", t_a_look_never_blocks_a_harvest_early},
            {"a_look_never_blocks_a_harvest_late", t_a_look_never_blocks_a_harvest_late})
