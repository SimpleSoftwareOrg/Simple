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
    RUN_MS = 15000,
    TOOLS = 11,
    TOOL_ISSUE = 4,
    CALL_BYTES = 512,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_START[] = "\"start\",\"issue\":576";
static const char ASK_RUN[] = "\"run\"";
static const char OUTSIDER_WORDS[] = "the issue was written by someone outside the repository, or written or changed by someone not among its people";
static const char PULL_WORDS[] = "the number belongs to a pull request, not to an issue";

static const char MEMBER_ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                                   "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\","
                                   "\"labels\":[{\"name\":\"docs\"}],\"title\":\"Say it\"}\n";
static const char NONE_ISSUE[] = "{\"author_association\":\"NONE\",\"pull_request\":false,"
                                 "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\","
                                 "\"labels\":[{\"name\":\"docs\"}],\"title\":\"Say it\"}\n";
static const char MISSING_ISSUE[] = "{\"pull_request\":false,"
                                    "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\","
                                    "\"labels\":[{\"name\":\"docs\"}],\"title\":\"Say it\"}\n";
static const char PULL_ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":true,"
                                 "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\","
                                 "\"labels\":[{\"name\":\"docs\"}],\"title\":\"Say it\"}\n";

static const char LIST[] = "576\tSay it\n648\tDraw it\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u,
                                          .stream = SIM_STDOUT};
static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u,
                                           .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u,
                                         .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = &patch_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "kill", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "run", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .chunks = &list_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "clone", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static simproc_chunk issue_chunk;
static char call_room[CALL_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static void author_parent_died(void *context) {
    simproc_parent_died(context);
}

static bool author_tools_add(const char *issue_json, uint32_t len) {
    issue_chunk = (simproc_chunk){.at_ms = TOOL_MS, .bytes = issue_json, .len = len, .stream = SIM_STDOUT};
    for (uint32_t index = 0; index < TOOLS; index++) {
        simproc_program tool = tools[index];
        if (index == TOOL_ISSUE) {
            tool.chunks = &issue_chunk;
            tool.chunk_count = 1;
        }
        if (!simproc_program_add(&procs_world, &tool)) return false;
    }
    return true;
}

static bool author_waited(uint64_t wait_ms) {
    return hostsim_run_for(&sim_host, wait_ms) == HOSTSIM_RUNNING;
}

static const hostsim_process_ops author_parent_died_ops = {.ended = author_parent_died};

static bool author_start_factory(const char *issue_json, uint32_t len) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &author_parent_died_ops,
                            .process_context = &procs_world};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || !author_tools_add(issue_json, len)) return false;
    if (hostsim_serve_keys(&sim_host) != 1 || hostsim_start(&sim_host) != HOSTSIM_RUNNING) return false;
    return author_waited(RUN_MS);
}

static core_str_t author_call_of(const char *arguments) {
    core_buf_t call;
    (void)core_buf_init(&call, call_room, sizeof call_room);
    core_buf_put_str(&call, core_str_from_cstr(CALL_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(arguments));
    core_buf_put_str(&call, core_str_from_cstr(CALL_END));
    return core_buf_str(&call);
}

static bool author_says(const char *arguments, const char *want) {
    hostsim_request request = {.body = author_call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(want)) != CORE_NPOS;
}

static bool author_taken(const char *arguments) {
    return author_says(arguments, "\"isError\":false");
}

static run_ledger_row author_newest_row(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    return row == NULL ? (run_ledger_row){.phase = RUN_PHASE_FREE} : *row;
}

static bool author_failed_at_brief(uint8_t reason, const char *words) {
    run_ledger_row row = author_newest_row();
    if (row.phase != RUN_PHASE_FAILED || row.stage != RUN_STAGE_BRIEF || row.reason != reason) return false;
    if (!author_says(ASK_RUN, words)) return false;
    if (simproc_starts_with(&procs_world, "/usr/bin/docker", "run") != 0u) return false;
    return simproc_starts_with(&procs_world, "/usr/bin/git", "clone") == 0u;
}

static bool author_replays(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static void t_an_outsider_fails_at_the_brief(ctest_t *test) {
    CHECK(test, author_start_factory(NONE_ISSUE, sizeof NONE_ISSUE - 1u));
    CHECK(test, author_taken(ASK_START) && author_waited(RUN_MS));
    CHECK(test, author_failed_at_brief(RUN_BRIEF_WHY_OUTSIDER, OUTSIDER_WORDS));
    CHECK(test, author_replays());
}

static void t_a_missing_author_fails_at_the_brief(ctest_t *test) {
    CHECK(test, author_start_factory(MISSING_ISSUE, sizeof MISSING_ISSUE - 1u));
    CHECK(test, author_taken(ASK_START) && author_waited(RUN_MS));
    CHECK(test, author_failed_at_brief(RUN_BRIEF_WHY_OUTSIDER, OUTSIDER_WORDS));
    CHECK(test, author_replays());
}

static void t_a_pull_request_fails_at_the_brief(ctest_t *test) {
    CHECK(test, author_start_factory(PULL_ISSUE, sizeof PULL_ISSUE - 1u));
    CHECK(test, author_taken(ASK_START) && author_waited(RUN_MS));
    CHECK(test, author_failed_at_brief(RUN_BRIEF_WHY_PULL, PULL_WORDS));
    CHECK(test, author_replays());
}

static void t_a_member_starts_the_container(ctest_t *test) {
    CHECK(test, author_start_factory(MEMBER_ISSUE, sizeof MEMBER_ISSUE - 1u));
    CHECK(test, author_taken(ASK_START) && author_waited(RUN_MS));
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/git", "clone"), 1u);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/docker", "run"), 1u);
    CHECK(test, author_replays());
}

CTEST_SUITE("factory_author",
            {"an_outsider_fails_at_the_brief", t_an_outsider_fails_at_the_brief},
            {"a_missing_author_fails_at_the_brief", t_a_missing_author_fails_at_the_brief},
            {"a_pull_request_fails_at_the_brief", t_a_pull_request_fails_at_the_brief},
            {"a_member_starts_the_container", t_a_member_starts_the_container})
