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
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    SIM_STDOUT = 0,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    AGENT_END_MS = 8000,
    LATE_MS = 60300,
    LONG_MS = 120000,
    RUN_MS = 15000,
    MINUTE_AND_MORE_MS = 90000,
    LIMIT_TURNS = 400,
    TOOLS = 10,
    TOOL_AGENT = 3,
    CALL_BYTES = 512,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_THREE[] = "\"start\",\"issue\":576,\"steps\":3";
static const char ASK_MINUTE[] = "\"start\",\"issue\":576,\"steps\":3,\"minutes\":1";
static const char ASK_STOP[] = "\"stop\"";
static const char ASK_RETRY[] = "\"retry\"";
static const char ASK_RUN[] = "\"run\"";
static const char REACHED[] = "cause: the limit of 3 steps was reached";

static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char LIST[] = "576\tSay it\n648\tDraw it\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char ONE[] = "{\"type\":\"step_start\",\"part\":{\"type\":\"step-start\"}}\n";
static const char FIVE[] = "{\"type\":\"step_start\"}\n{\"type\":\"step_start\"}\n{\"type\":\"step_start\"}\n"
                           "{\"type\":\"step_start\"}\n{\"type\":\"step_start\"}\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u,
                                          .stream = SIM_STDOUT};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u,
                                           .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u,
                                         .stream = SIM_STDOUT};

static const simproc_chunk three_steps[] = {
    {.at_ms = 1000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT},
    {.at_ms = 2000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT},
    {.at_ms = 3000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT}};
static const simproc_chunk five_steps[] = {
    {.at_ms = 1000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT},
    {.at_ms = 2000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT},
    {.at_ms = 3000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT},
    {.at_ms = 4000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT},
    {.at_ms = 5000, .bytes = ONE, .len = sizeof ONE - 1u, .stream = SIM_STDOUT}};
static const simproc_chunk five_at_once = {.at_ms = 1000, .bytes = FIVE, .len = sizeof FIVE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk five_late = {.at_ms = LATE_MS, .bytes = FIVE, .len = sizeof FIVE - 1u, .stream = SIM_STDOUT};

static const simproc_program at_the_limit = {.chunks = three_steps, .chunk_count = 3, .end_ms = AGENT_END_MS};
static const simproc_program over_the_limit = {.chunks = five_steps, .chunk_count = 5, .end_ms = AGENT_END_MS};
static const simproc_program over_at_once = {.chunks = &five_at_once, .chunk_count = 1, .end_ms = AGENT_END_MS};
static const simproc_program deaf_and_over = {.chunks = five_steps, .chunk_count = 5, .end_ms = LONG_MS, .ignores_term = true};
static const simproc_program late_and_over = {.chunks = &five_late, .chunk_count = 1, .end_ms = LONG_MS, .ignores_term = true};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = &patch_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "kill", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .end = SIMPROC_EXITS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .chunks = &list_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(const simproc_program *agent) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        simproc_program tool = index == TOOL_AGENT ? *agent : tools[index];
        tool.path = tools[index].path;
        if (!simproc_program_add(&procs_world, &tool)) return false;
    }
    return true;
}

static bool waited(uint64_t wait_ms) {
    return hostsim_run_for(&sim_host, wait_ms) == HOSTSIM_RUNNING;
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
    if (hostsim_serve_keys(&sim_host) != 1 || hostsim_start(&sim_host) != HOSTSIM_RUNNING) return false;
    return waited(RUN_MS);
}

static core_str_t call_of(const char *arguments) {
    core_buf_t call;
    (void)core_buf_init(&call, call_room, sizeof call_room);
    core_buf_put_str(&call, core_str_from_cstr(CALL_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(arguments));
    core_buf_put_str(&call, core_str_from_cstr(CALL_END));
    return core_buf_str(&call);
}

static bool says(const char *arguments, const char *want) {
    hostsim_request request = {.body = call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(want)) != CORE_NPOS;
}

static bool taken(const char *arguments) {
    return says(arguments, "\"isError\":false");
}

static run_ledger_row newest_row(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    return row == NULL ? (run_ledger_row){.phase = RUN_PHASE_FREE} : *row;
}

static uint32_t container_stops(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/docker", "kill");
}

static bool ended_as(uint8_t cause, uint8_t halt) {
    run_ledger_row row = newest_row();
    return row.phase == RUN_PHASE_READY && row.files == 1u && row.cause == cause && row.halt == halt;
}

static bool until_halted(void) {
    for (uint32_t turn = 0; turn < LIMIT_TURNS && newest_row().halt == RUN_HALT_NONE; turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return newest_row().halt != RUN_HALT_NONE;
}

static bool replays(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static void t_the_last_step_allowed_ends_as_usual(ctest_t *test) {
    CHECK(test, start_factory(&at_the_limit) && taken(ASK_THREE) && waited(RUN_MS));
    CHECK(test, ended_as(RUN_AGENT_CAUSE_SILENT, RUN_HALT_NONE));
    CHECK_EQ_U64(test, container_stops(), 0u);
    CHECK(test, says(ASK_RUN, "step limit: 3") && !says(ASK_RUN, REACHED));
    CHECK(test, replays());
}

static void t_one_step_more_stops_the_run_and_collects_it(ctest_t *test) {
    CHECK(test, start_factory(&over_the_limit) && taken(ASK_THREE) && waited(RUN_MS));
    CHECK(test, ended_as(RUN_AGENT_CAUSE_STOPPED, RUN_HALT_STEPS));
    CHECK_EQ_U64(test, container_stops(), 1u);
    CHECK(test, says(ASK_RUN, REACHED));
    CHECK(test, taken(ASK_RETRY) && waited(RUN_MS));
    CHECK_EQ_U64(test, newest_row().step_limit, 3u);
    CHECK(test, ended_as(RUN_AGENT_CAUSE_STOPPED, RUN_HALT_STEPS));
    CHECK_EQ_U64(test, container_stops(), 2u);
    CHECK(test, replays());
}

static void t_many_steps_at_once_make_one_stop(ctest_t *test) {
    CHECK(test, start_factory(&over_at_once) && taken(ASK_THREE) && waited(RUN_MS));
    CHECK(test, ended_as(RUN_AGENT_CAUSE_STOPPED, RUN_HALT_STEPS));
    CHECK_EQ_U64(test, container_stops(), 1u);
    CHECK(test, replays());
}

static void t_a_stop_by_the_person_first_keeps_its_name(ctest_t *test) {
    CHECK(test, start_factory(&deaf_and_over) && taken(ASK_THREE) && waited(3500));
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_RUNNING);
    CHECK(test, taken(ASK_STOP) && waited(RUN_MS));
    CHECK(test, ended_as(RUN_AGENT_CAUSE_STOPPED, RUN_HALT_PERSON));
    CHECK_EQ_U64(test, container_stops(), 1u);
    CHECK(test, !says(ASK_RUN, REACHED));
    CHECK(test, replays());
}

static void t_a_stop_by_the_limit_first_keeps_its_name(ctest_t *test) {
    CHECK(test, start_factory(&deaf_and_over) && taken(ASK_THREE) && until_halted());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_RUNNING);
    CHECK(test, taken(ASK_STOP) && waited(RUN_MS));
    CHECK(test, ended_as(RUN_AGENT_CAUSE_STOPPED, RUN_HALT_STEPS));
    CHECK_EQ_U64(test, container_stops(), 1u);
    CHECK(test, says(ASK_RUN, REACHED));
    CHECK(test, replays());
}

static void t_a_step_after_the_wall_limit_leaves_the_time_as_reason(ctest_t *test) {
    CHECK(test, start_factory(&late_and_over) && taken(ASK_MINUTE) && waited(MINUTE_AND_MORE_MS));
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, newest_row().cause, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, newest_row().outcome, RUN_AGENT_TIMEOUT);
    CHECK(test, !says(ASK_RUN, REACHED));
    CHECK(test, replays());
}

static void t_a_restart_after_the_limit_ends_the_run(ctest_t *test) {
    CHECK(test, start_factory(&deaf_and_over) && taken(ASK_THREE) && until_halted());
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    CHECK(test, waited(RUN_MS));
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procs_world), 0u);
    CHECK(test, taken(ASK_RETRY));
    CHECK_EQ_U64(test, newest_row().step_limit, 3u);
    CHECK(test, waited(RUN_MS) && ended_as(RUN_AGENT_CAUSE_STOPPED, RUN_HALT_STEPS));
    CHECK(test, replays());
}

CTEST_SUITE("factory_steps",
            {"the_last_step_allowed_ends_as_usual", t_the_last_step_allowed_ends_as_usual},
            {"one_step_more_stops_the_run_and_collects_it", t_one_step_more_stops_the_run_and_collects_it},
            {"many_steps_at_once_make_one_stop", t_many_steps_at_once_make_one_stop},
            {"a_stop_by_the_person_first_keeps_its_name", t_a_stop_by_the_person_first_keeps_its_name},
            {"a_stop_by_the_limit_first_keeps_its_name", t_a_stop_by_the_limit_first_keeps_its_name},
            {"a_step_after_the_wall_limit_leaves_the_time_as_reason", t_a_step_after_the_wall_limit_leaves_the_time_as_reason},
            {"a_restart_after_the_limit_ends_the_run", t_a_restart_after_the_limit_ends_the_run})
