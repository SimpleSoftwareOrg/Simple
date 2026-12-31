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
    SIM_STDERR = 1,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    AGENT_END_MS = 3000,
    RUN_MS = 15000,
    TOOLS = 16,
    CALL_BYTES = 512,
    ORDER_BYTES = 64,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_START[] = "\"start\",\"issue\":576";
static const char ASK_PUBLISH[] = "\"publish\",\"run\":";
static const char ASK_DISCARD[] = "\"discard\"";

static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char LIST[] = "576\tSay it\n648\tDraw it\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char NO_PULL[] = "0\n";
static const char PULL[] = "812\n";
static const char CHECKS[] = "OPEN 31 28 3\n";
static const char LINES[] = "working\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u,
                                          .stream = SIM_STDOUT};
static const simproc_chunk agent_chunk = {.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u,
                                          .stream = SIM_STDERR};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk checks_chunk = {.at_ms = TOOL_MS, .bytes = CHECKS, .len = sizeof CHECKS - 1u,
                                           .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u,
                                           .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u,
                                         .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = &patch_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "kill", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = &agent_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "state,statusCheckRollup", .chunks = &checks_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "list", .chunks = &list_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "GET", .chunks = &find_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "POST", .chunks = &make_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "ls-remote", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "push", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &patch_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static char order_room[ORDER_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

typedef struct restart_seen {
    uint32_t restarts;
    uint32_t hung;
    uint32_t started;
    uint32_t orphans;
    uint32_t stuck;
    uint32_t changed;
    uint32_t refused;
} restart_seen;

static restart_seen seen;

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(void) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return true;
}

static bool waited(void) {
    return hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING;
}

static const hostsim_process_ops parent_died_ops = {.ended = parent_died};

static bool start_factory(void) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &parent_died_ops,
                            .process_context = &procs_world};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || !add_tools()) return false;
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

static bool taken(const char *arguments) {
    hostsim_request request = {.body = call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr("\"isError\":false")) != CORE_NPOS;
}

static const run_ledger_row *newest_place(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    return book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
}

static run_ledger_row newest_row(void) {
    const run_ledger_row *row = newest_place();
    return row == NULL ? (run_ledger_row){.phase = RUN_PHASE_FREE} : *row;
}

static uint8_t phase_now(void) {
    return newest_row().phase;
}

static const char *publish_newest(void) {
    core_buf_t order;
    memset(order_room, 0, sizeof order_room);
    (void)core_buf_init(&order, order_room, sizeof order_room - 1u);
    core_buf_put_str(&order, core_str_from_cstr(ASK_PUBLISH));
    core_buf_put_u64(&order, newest_row().run_id);
    return order_room;
}

static bool resting(void) {
    uint8_t phase = phase_now();
    return phase == RUN_PHASE_READY || phase == RUN_PHASE_PUBLISHED || phase == RUN_PHASE_FAILED || phase == RUN_PHASE_DISCARDED;
}

static uint32_t outside(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/git", "push") + simproc_starts_with(&procs_world, "/usr/bin/gh", "POST");
}

static bool begin(const char *order) {
    if (!start_factory() || !taken(ASK_START)) return false;
    if (strcmp(order, ASK_START) == 0) return true;
    if (!waited() || !taken(publish_newest())) return false;
    if (strcmp(order, ASK_PUBLISH) == 0) return true;
    return waited() && taken(ASK_DISCARD);
}

static bool crash_after(uint32_t turns) {
    for (uint32_t index = 0; index < turns; index++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool publish_ends_right(void) {
    if (phase_now() != RUN_PHASE_READY) return true;
    if (!run_ledger_half_done(newest_place())) return taken(publish_newest()) && waited() && phase_now() == RUN_PHASE_PUBLISHED;
    seen.refused++;
    return !taken(publish_newest()) && waited() && phase_now() == RUN_PHASE_READY;
}

static bool next_order_works(void) {
    if (!publish_ends_right()) return false;
    return taken(ASK_START) && waited() && phase_now() == RUN_PHASE_READY;
}

static bool replays(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static bool restart_at(const char *order, uint32_t turns) {
    uint32_t before;
    if (!begin(order) || !crash_after(turns)) return false;
    before = outside();
    if (!waited()) return false;
    seen.restarts++;
    seen.hung += resting() ? 0u : 1u;
    seen.started += outside() - before;
    seen.orphans += simproc_orphans_alive(&procs_world);
    seen.stuck += next_order_works() ? 0u : 1u;
    seen.changed += replays() ? 0u : 1u;
    return true;
}

static void check_seen(ctest_t *test, uint32_t restarts) {
    CHECK_EQ_U64(test, seen.restarts, restarts);
    CHECK_EQ_U64(test, seen.hung, 0u);
    CHECK_EQ_U64(test, seen.started, 0u);
    CHECK_EQ_U64(test, seen.orphans, 0u);
    CHECK_EQ_U64(test, seen.stuck, 0u);
    CHECK_EQ_U64(test, seen.changed, 0u);
}

static void check_restart(ctest_t *test, const char *order, uint32_t turns) {
    memset(&seen, 0, sizeof seen);
    CHECK(test, restart_at(order, turns));
    check_seen(test, 1);
}

static void t_a_restart_before_the_agent_leaves_nothing_behind_early(ctest_t *test) {
    check_restart(test, ASK_START, 4);
}

static void t_a_restart_before_the_agent_leaves_nothing_behind_late(ctest_t *test) {
    check_restart(test, ASK_START, 24);
}

static void t_a_restart_during_the_agent_leaves_nothing_behind_early(ctest_t *test) {
    check_restart(test, ASK_START, 60);
    CHECK_EQ_U64(test, seen.refused, 1u);
}

static void t_a_restart_during_the_agent_leaves_nothing_behind_late(ctest_t *test) {
    check_restart(test, ASK_START, 108);
}

static void t_a_restart_before_the_push_sends_nothing_again_early(ctest_t *test) {
    check_restart(test, ASK_PUBLISH, 2);
}

static void t_a_restart_before_the_push_sends_nothing_again_late(ctest_t *test) {
    check_restart(test, ASK_PUBLISH, 14);
}

static void t_a_restart_during_the_push_sends_nothing_again_early(ctest_t *test) {
    check_restart(test, ASK_PUBLISH, 21);
}

static void t_a_restart_during_the_push_sends_nothing_again_late(ctest_t *test) {
    check_restart(test, ASK_PUBLISH, 24);
}

static void t_a_restart_after_the_push_sends_nothing_again_early(ctest_t *test) {
    check_restart(test, ASK_PUBLISH, 28);
}

static void t_a_restart_after_the_push_sends_nothing_again_late(ctest_t *test) {
    check_restart(test, ASK_PUBLISH, 31);
}

static void t_a_restart_during_a_discard_leaves_nothing_behind_early(ctest_t *test) {
    check_restart(test, ASK_DISCARD, 1);
}

static void t_a_restart_during_a_discard_leaves_nothing_behind_late(ctest_t *test) {
    check_restart(test, ASK_DISCARD, 5);
}

CTEST_SUITE("factory_restart",
            {"a_restart_before_the_agent_leaves_nothing_behind_early",
             t_a_restart_before_the_agent_leaves_nothing_behind_early},
            {"a_restart_before_the_agent_leaves_nothing_behind_late",
             t_a_restart_before_the_agent_leaves_nothing_behind_late},
            {"a_restart_during_the_agent_leaves_nothing_behind_early",
             t_a_restart_during_the_agent_leaves_nothing_behind_early},
            {"a_restart_during_the_agent_leaves_nothing_behind_late",
             t_a_restart_during_the_agent_leaves_nothing_behind_late},
            {"a_restart_before_the_push_sends_nothing_again_early",
             t_a_restart_before_the_push_sends_nothing_again_early},
            {"a_restart_before_the_push_sends_nothing_again_late",
             t_a_restart_before_the_push_sends_nothing_again_late},
            {"a_restart_during_the_push_sends_nothing_again_early",
             t_a_restart_during_the_push_sends_nothing_again_early},
            {"a_restart_during_the_push_sends_nothing_again_late",
             t_a_restart_during_the_push_sends_nothing_again_late},
            {"a_restart_after_the_push_sends_nothing_again_early",
             t_a_restart_after_the_push_sends_nothing_again_early},
            {"a_restart_after_the_push_sends_nothing_again_late", t_a_restart_after_the_push_sends_nothing_again_late},
            {"a_restart_during_a_discard_leaves_nothing_behind_early",
             t_a_restart_during_a_discard_leaves_nothing_behind_early},
            {"a_restart_during_a_discard_leaves_nothing_behind_late",
             t_a_restart_during_a_discard_leaves_nothing_behind_late})
