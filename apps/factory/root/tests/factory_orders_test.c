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
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    SIM_STDOUT = 0,
    SIM_STDERR = 1,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    AGENT_END_MS = 3000,
    RUN_MS = 15000,
    TOOLS = 14,
    TOOL_AGENT = 1,
    TOOL_CHECKS = 2,
    LONG_MS = 600000,
    PLACES = 4,
    WORD_BYTES = 64,
    TOOL_MAKE = 6,
    TOOL_REMOTE = 7,
    TOOL_DIFF = 8,
    TOOL_PUSH = 9,
    TOOL_SCAN = 13,
    CHECKS_MS = 45000,
    LATER_MS = 90000,
    CHECKS_PASSED = 28,
    PULL_NUMBER = 812,
    CALL_BYTES = 512,
    ORDER_BYTES = 64,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_STATUS[] = "\"status\"";
static const char ASK_RUNS[] = "\"runs\"";
static const char ASK_ISSUES[] = "\"issues\"";
static const char ASK_RUN[] = "\"run\"";
static const char ASK_START[] = "\"start\",\"issue\":576";
static const char ASK_ANOTHER[] = "\"start\",\"issue\":648";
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
static const char CHECKS[] = "OPEN 31 28 3 CONFLICTING\n";
static const char MERGED[] = "MERGED 31 31 0 UNKNOWN\n";
static const char LINES[] = "working\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const char MOVED[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -9 +9,2 @@\n one\n+two\n";

static const char REPORT[] = "{\"checks\":[],\"done_when\":[{\"item\":\"it is said\",\"answer\":\"met\",\"note\":\"\"}]}\n";

static const simproc_chunk moved_chunk = {.at_ms = TOOL_MS, .bytes = MOVED, .len = sizeof MOVED - 1u, .stream = SIM_STDOUT};
static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT};
static const simproc_chunk harvest_chunks[] = {
    {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT},
    {.at_ms = TOOL_MS, .bytes = REPORT, .len = sizeof REPORT - 1u, .stream = SIM_STDERR}};
static const simproc_chunk agent_chunk = {.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u, .stream = SIM_STDERR};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u, .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk checks_chunk = {.at_ms = TOOL_MS, .bytes = CHECKS, .len = sizeof CHECKS - 1u, .stream = SIM_STDOUT};
static const simproc_chunk merged_chunk = {.at_ms = TOOL_MS, .bytes = MERGED, .len = sizeof MERGED - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = harvest_chunks, .chunk_count = 2, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = &agent_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "state,statusCheckRollup", .chunks = &checks_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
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
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &patch_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "push", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};
static const simproc_program remover = {.path = "/usr/bin/rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static char removed_words[PLACES][WORD_BYTES];
static char order_room[ORDER_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(int32_t scan_code, const simproc_chunk *diff) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        simproc_program tool = tools[index];
        if (index == TOOL_SCAN) tool.code = scan_code;
        if (index == TOOL_DIFF) tool.chunks = diff;
        if (!simproc_program_add(&procs_world, &tool)) return false;
    }
    return simproc_program_add(&procs_world, &remover);
}

static const hostsim_process_ops parent_died_ops = {.ended = parent_died};

static bool start_with(int32_t scan_code, const simproc_chunk *diff) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &parent_died_ops,
                            .process_context = &procs_world};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || !add_tools(scan_code, diff)) return false;
    if (hostsim_serve_keys(&sim_host) != 1 || hostsim_start(&sim_host) != HOSTSIM_RUNNING) return false;
    return hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING;
}

static bool start_factory(int32_t scan_code) {
    return start_with(scan_code, &patch_chunk);
}

static core_str_t call_of(const char *arguments) {
    core_buf_t call;
    (void)core_buf_init(&call, call_room, sizeof call_room);
    core_buf_put_str(&call, core_str_from_cstr(CALL_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(arguments));
    core_buf_put_str(&call, core_str_from_cstr(CALL_END));
    return core_buf_str(&call);
}

static bool holds(core_str_t text, const char *want) {
    return core_str_find(text, core_str_from_cstr(want)) != CORE_NPOS;
}

static bool says(const char *arguments, const char *want, bool error) {
    hostsim_request request = {.body = call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    core_str_t got;
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    got = hostsim_body_of(&sim_host, client);
    if (!holds(got, want)) return false;
    return holds(got, error ? "\"isError\":true" : "\"isError\":false");
}

static bool waited(void) {
    return hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING;
}

static run_ledger_row newest_row(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    return row == NULL ? (run_ledger_row){.phase = RUN_PHASE_FREE} : *row;
}

static const run_ledger_row *row_at(uint32_t index) {
    static const run_ledger_row none = {.phase = RUN_PHASE_FREE};
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    return book == NULL || bytes != sizeof *book || index >= book->used ? &none : &book->rows[index];
}

static void only_removes(uint64_t run_id) {
    static const char *const places[PLACES] = {"runs/", "cache/", "briefs/", "publish/"};
    static const uint32_t done_tools[PLACES] = {TOOLS, TOOL_MAKE, TOOL_REMOTE, TOOL_PUSH};
    for (uint32_t index = 0; index < PLACES; index++) {
        core_buf_t text;
        (void)core_buf_init(&text, removed_words[index], sizeof removed_words[index]);
        core_buf_put_str(&text, core_str_from_cstr("/srv/hostsim/work/"));
        core_buf_put_str(&text, core_str_from_cstr(places[index]));
        core_buf_put_u64(&text, run_id);
        procs_world.programs[done_tools[index]] = remover;
        procs_world.programs[done_tools[index]].word = core_buf_cstr(&text);
        procs_world.starts[done_tools[index]] = 0;
    }
}

static uint32_t removed_places(void) {
    uint32_t removed = 0;
    for (uint32_t index = 0; index < PLACES; index++) {
        if (simproc_starts_with(&procs_world, "/usr/bin/rm", removed_words[index]) == 1u) removed++;
    }
    return removed;
}

static const char *publish_newest(void) {
    core_buf_t order;
    memset(order_room, 0, sizeof order_room);
    (void)core_buf_init(&order, order_room, sizeof order_room - 1u);
    core_buf_put_str(&order, core_str_from_cstr(ASK_PUBLISH));
    core_buf_put_u64(&order, newest_row().run_id);
    return order_room;
}

static uint32_t starts_of(const char *path) {
    return simproc_starts(&procs_world, path);
}

static void t_each_subsystem_answers_only_its_own_tools(ctest_t *test) {
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_STATUS, "no tasks", false));
    CHECK(test, says(ASK_RUNS, "no runs", false));
    CHECK(test, says(ASK_ISSUES, "648", false));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_found_key_makes_publishing_impossible(ctest_t *test) {
    uint32_t git;
    uint32_t hub;
    CHECK(test, start_factory(1));
    CHECK(test, says(ASK_START, "started for issue 576", false));
    CHECK(test, waited());
    CHECK_EQ_U64(test, starts_of("/usr/bin/factory-scan"), 1u);
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, newest_row().stage, RUN_STAGE_HARVEST);
    CHECK_EQ_U64(test, newest_row().reason, RUN_PATCH_WHY_SECRET);
    git = starts_of("/usr/bin/git");
    hub = starts_of("/usr/bin/gh");
    CHECK(test, says(publish_newest(), "this is not possible now", true));
    CHECK(test, waited());
    CHECK_EQ_U64(test, starts_of("/usr/bin/git"), git);
    CHECK_EQ_U64(test, starts_of("/usr/bin/gh"), hub);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_scan_that_cannot_check_fails_the_run(ctest_t *test) {
    CHECK(test, start_factory(2));
    CHECK(test, says(ASK_START, "started for issue 576", false));
    CHECK(test, waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, newest_row().reason, RUN_PATCH_WHY_UNCHECKED);
    CHECK(test, says(publish_newest(), "this is not possible now", true));
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/git", "ls-remote"), 0u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_clean_patch_becomes_a_pull_request(ctest_t *test) {
    evreplay_report report;
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_START, "started for issue 576", false));
    CHECK(test, says(ASK_START, "busy: run", true));
    CHECK(test, waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, newest_row().verdict, RUN_PATCH_GOOD);
    CHECK(test, says(ASK_RUN, "The agent says: 1 met, 0 not met, 0 not checked", false));
    CHECK(test, says(publish_newest(), "publishing", false));
    CHECK(test, waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_PUBLISHED);
    CHECK_EQ_U64(test, newest_row().pull, PULL_NUMBER);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/git", "diff-tree"), 1u);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/git", "push"), 1u);
    CHECK(test, says(ASK_DISCARD, "discarding", false));
    CHECK(test, waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_DISCARDED);
    CHECK_EQ_U64(test, starts_of("/usr/bin/rm"), 4u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
}

static void t_a_commit_that_is_not_the_shown_patch_stays_here(ctest_t *test) {
    CHECK(test, start_with(0, &moved_chunk));
    CHECK(test, says(ASK_START, "started for issue 576", false) && waited());
    CHECK(test, says(publish_newest(), "publishing", false) && waited());
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/git", "diff-tree"), 1u);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/git", "push"), 0u);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/gh", "POST"), 0u);
    CHECK_EQ_U64(test, newest_row().stage, RUN_STAGE_PUBLISH);
    CHECK_EQ_U64(test, newest_row().reason, RUN_WHY_DIFFERENT);
    CHECK_EQ_U64(test, newest_row().pull, 0u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_the_checks_of_the_pull_request_are_followed(ctest_t *test) {
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_START, "started for issue 576", false) && waited());
    CHECK(test, says(publish_newest(), "publishing", false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, CHECKS_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, newest_row().pull_state, RUN_PULL_OPEN);
    CHECK_EQ_U64(test, newest_row().passed, CHECKS_PASSED);
    CHECK_EQ_U64(test, newest_row().merge, RUN_MERGE_CONFLICT);
    CHECK(test, says(ASK_RUNS, "#812 open, conflicts with main, 28/31", false));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_merge_after_the_discard_is_still_told(ctest_t *test) {
    evreplay_report report;
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_START, "started for issue 576", false) && waited());
    CHECK(test, says(publish_newest(), "publishing", false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, CHECKS_MS), HOSTSIM_RUNNING);
    CHECK(test, says(ASK_DISCARD, "discarding", false) && waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_DISCARDED);
    CHECK_EQ_U64(test, newest_row().pull_state, RUN_PULL_OPEN);
    procs_world.programs[TOOL_CHECKS].chunks = &merged_chunk;
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, LATER_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_DISCARDED);
    CHECK_EQ_U64(test, newest_row().pull_state, RUN_PULL_MERGED);
    CHECK(test, says(ASK_RUNS, "#812 merged 31/31", false));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
}

static void t_a_merge_frees_its_own_run_while_another_works(ctest_t *test) {
    static evreplay_report report;
    static run_ledger_row before;
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_START, "started for issue 576", false) && waited());
    CHECK(test, says(publish_newest(), "publishing", false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, CHECKS_MS), HOSTSIM_RUNNING);
    before = *row_at(0);
    procs_world.programs[TOOL_AGENT].end_ms = LONG_MS;
    only_removes(before.run_id);
    CHECK(test, says(ASK_ANOTHER, "started for issue 648", false) && waited());
    procs_world.programs[TOOL_CHECKS].chunks = &merged_chunk;
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, LATER_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, row_at(0)->phase, RUN_PHASE_DISCARDED);
    CHECK_EQ_MEM(test, row_at(0)->patch, sizeof before.patch, before.patch, sizeof before.patch);
    CHECK_EQ_U64(test, row_at(0)->pull, PULL_NUMBER);
    CHECK_EQ_U64(test, row_at(1)->phase, RUN_PHASE_RUNNING);
    CHECK_EQ_U64(test, removed_places(), PLACES);
    CHECK(test, says(ASK_RUNS, "issue 576, discarded after the merge", false));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
}

static void t_a_key_in_the_composed_texts_stops_the_publish(ctest_t *test) {
    uint32_t git = 0;
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_START, "started for issue 576", false));
    CHECK(test, waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    procs_world.programs[TOOL_SCAN].code = 1;
    git = starts_of("/usr/bin/git");
    CHECK(test, says(publish_newest(), "publishing", false));
    CHECK(test, waited());
    CHECK_EQ_U64(test, starts_of("/usr/bin/factory-scan"), 2u);
    CHECK_EQ_U64(test, newest_row().stage, RUN_STAGE_PUBLISH);
    CHECK_EQ_U64(test, newest_row().reason, RUN_WHY_SECRET);
    CHECK_EQ_U64(test, starts_of("/usr/bin/git"), git);
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK(test, says(publish_newest(), "this is not possible now", true));
    CHECK_EQ_U64(test, starts_of("/usr/bin/factory-scan"), 2u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static const char *patch_place(void) {
    static char place[WORD_BYTES * 2];
    static const char digits[] = "0123456789abcdef";
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = run_ledger_newest(book);
    core_buf_t text;
    (void)core_buf_init(&text, place, sizeof place);
    core_buf_put_str(&text, core_str_from_cstr("/srv/hostsim/blobs/"));
    for (uint32_t index = 0; index < sizeof row->patch; index++) {
        char pair[] = {digits[row->patch[index] >> 4u], digits[row->patch[index] & 15u], '\0'};
        core_buf_put_str(&text, core_str_from_cstr(pair));
    }
    return core_buf_cstr(&text);
}

static bool refuses_only_the_patch(void) {
    procs_world.programs[TOOL_SCAN].word = patch_place();
    procs_world.programs[TOOL_SCAN].code = 1;
    procs_world.starts[TOOL_SCAN] = 0;
    return simproc_program_add(&procs_world, &tools[TOOL_SCAN]);
}

static void t_a_patch_that_the_harvest_let_through_is_scanned_again(ctest_t *test) {
    uint32_t git;
    CHECK(test, start_factory(0));
    CHECK(test, says(ASK_START, "started for issue 576", false) && waited());
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK(test, refuses_only_the_patch());
    git = starts_of("/usr/bin/git");
    CHECK(test, says(publish_newest(), "publishing", false) && waited());
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, "/usr/bin/factory-scan", patch_place()), 1u);
    CHECK_EQ_U64(test, newest_row().reason, RUN_WHY_SECRET);
    CHECK_EQ_U64(test, starts_of("/usr/bin/git"), git);
    CHECK(test, says(publish_newest(), "this is not possible now", true));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_orders",
            {"each_subsystem_answers_only_its_own_tools", t_each_subsystem_answers_only_its_own_tools},
            {"a_found_key_makes_publishing_impossible", t_a_found_key_makes_publishing_impossible},
            {"a_key_in_the_composed_texts_stops_the_publish", t_a_key_in_the_composed_texts_stops_the_publish},
            {"a_patch_that_the_harvest_let_through_is_scanned_again", t_a_patch_that_the_harvest_let_through_is_scanned_again},
            {"a_scan_that_cannot_check_fails_the_run", t_a_scan_that_cannot_check_fails_the_run},
            {"a_clean_patch_becomes_a_pull_request", t_a_clean_patch_becomes_a_pull_request},
            {"a_commit_that_is_not_the_shown_patch_stays_here", t_a_commit_that_is_not_the_shown_patch_stays_here},
            {"the_checks_of_the_pull_request_are_followed", t_the_checks_of_the_pull_request_are_followed},
            {"a_merge_after_the_discard_is_still_told", t_a_merge_after_the_discard_is_still_told},
            {"a_merge_frees_its_own_run_while_another_works", t_a_merge_frees_its_own_run_while_another_works})
