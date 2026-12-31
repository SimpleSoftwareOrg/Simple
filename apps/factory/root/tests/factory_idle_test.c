#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "apps/factory/root/tests/ui_tap.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    IDLE_MS = 2700000,
    RUN_MS = 15000,
    OPEN_AT = 10,
    START_AT = 300,
    NAMED_MS = 1000,
    LINE_BYTES = 256,
    STOP_AT = 12000,
    END_AT = 14500,
    STOPPED_MS = 25000,
    AGENT_MS = 3000,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    TOOLS = 4,
    SIM_STDOUT = 0,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char START[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"start\",\"surfaceId\":\"run\","
                            "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                            "\"context\":{\"issue\":\"576\"}}}\n";
static const char STOP_HEAD[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"stop\",\"surfaceId\":\"run\","
                           "\"sourceComponentId\":\"run_stop\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                           "\"context\":{\"run\":\"";
static char stop_line[LINE_BYTES];
static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";

static const simproc_chunk gh_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk git_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk du_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/gh", .chunks = &gh_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = AGENT_MS},
    {.path = "/usr/bin/git", .chunks = &git_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &du_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
};

static const simproc_program short_agent = {.path = "/usr/bin/docker", .end = SIMPROC_EXITS, .end_ms = AGENT_MS};
static const simproc_program stubborn_agent = {.path = "/usr/bin/docker", .end = SIMPROC_HANGS, .ignores_term = true};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static ui_tap tap;
static const ui_tap_world world = {.host = &sim_host, .twin = &twin};
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(const simproc_program *agent) {
    if (!simproc_program_add(&procs_world, agent)) return false;
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return true;
}

static const hostsim_process_ops parent_died_ops = {.ended = parent_died};

static bool start_factory(const simproc_program *agent) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &parent_died_ops,
                            .process_context = &procs_world};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || !add_tools(agent)) return false;
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static uint32_t press_start(void) {
    uint64_t now = hostsim_now(&sim_host);
    uint32_t client = hostsim_unix_client_at(&twin, now + OPEN_AT, NULL, 0);
    (void)hostsim_unix_client_more(&twin, client, now + START_AT, (hostsim_unix_span){START, sizeof START - 1u});
    (void)hostsim_unix_client_end(&twin, client, now + END_AT);
    return client;
}

static const run_table *the_table(void) {
    static const run_table none;
    uint32_t bytes = 0;
    const run_table *table = hostsim_state(&sim_host, FACTORY_TASK, "run.table", &bytes);
    return table != NULL && bytes == sizeof *table ? table : &none;
}

static uint32_t kills_in(const run_table *table) {
    uint32_t kills = 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) kills += table->slots[index].killing;
    return kills;
}

static bool press_stop(uint32_t client, uint64_t at_ms) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    core_buf_t text;
    if (row == NULL) return false;
    memset(stop_line, 0, sizeof stop_line);
    (void)core_buf_init(&text, stop_line, sizeof stop_line - 1u);
    core_buf_put_str(&text, core_str_from_cstr(STOP_HEAD));
    core_buf_put_u64(&text, row->run_id);
    core_buf_put_str(&text, core_str_from_cstr("\"}}}\n"));
    return hostsim_unix_client_more(&twin, client, at_ms, (hostsim_unix_span){stop_line, strlen(stop_line) & UINT32_MAX});
}

static uint32_t ended_by_kill(void) {
    return run_keep_count(the_table(), RUN_STATE_KILLED);
}

static void t_a_run_after_an_idle_period_ends_by_itself(ctest_t *test) {
    evreplay_report report;
    uint32_t before;
    CHECK(test, start_factory(&short_agent));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, IDLE_MS), HOSTSIM_RUNNING);
    before = run_keep_count(the_table(), RUN_STATE_EXITED);
    ui_tap_open(&tap, press_start());
    CHECK(test, ui_tap_run(&world, &tap, 1, RUN_MS));
    CHECK_EQ_U64(test, kills_in(the_table()), 0u);
    CHECK_EQ_U64(test, ended_by_kill(), 0u);
    CHECK_EQ_U64(test, run_keep_active(the_table()), 0u);
    CHECK(test, run_keep_count(the_table(), RUN_STATE_EXITED) > before + TOOLS);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
}

static void t_a_stop_long_after_the_last_tick_ends_as_killed(ctest_t *test) {
    uint64_t now;
    uint32_t client;
    CHECK(test, start_factory(&stubborn_agent));
    now = hostsim_now(&sim_host);
    client = press_start();
    ui_tap_open(&tap, client);
    CHECK(test, ui_tap_run(&world, &tap, 1, NAMED_MS));
    CHECK(test, press_stop(client, now + STOP_AT));
    CHECK(test, ui_tap_run(&world, &tap, 1, STOPPED_MS - NAMED_MS));
    CHECK_EQ_U64(test, ended_by_kill(), 1u);
    CHECK_EQ_U64(test, run_keep_count(the_table(), RUN_STATE_UNKNOWN), 0u);
    CHECK_EQ_U64(test, the_table()->strays, 0u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_idle",
            {"a_run_after_an_idle_period_ends_by_itself", t_a_run_after_an_idle_period_ends_by_itself},
            {"a_stop_long_after_the_last_tick_ends_as_killed", t_a_stop_long_after_the_last_tick_ends_as_killed})
