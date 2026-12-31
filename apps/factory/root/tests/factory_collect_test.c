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
    LIMIT_MS = 90000,
    PREPARING_TURNS = 400,
    STOP_STRIDE = 16,
    TOOLS = 16,
    COLLECT_TURNS = 100000,
    CALL_BYTES = 512,
    ORDER_BYTES = 64,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_START[] = "\"start\",\"issue\":576";
static const char ASK_UNLISTED[] = "\"start\",\"issue\":700";
static const char TITLED[] = "\"title\":\"Say it\",\"head\":\"agent/";
static const char ASK_PUBLISH[] = "\"publish\",\"run\":";
static const char ASK_DISCARD[] = "\"discard\"";
static const char ASK_STOP[] = "\"stop\"";
static const char ASK_SHORT[] = "\"start\",\"issue\":576,\"minutes\":1";
static const char ASK_RUN[] = "\"run\"";
static const char REPORT[] = "{\"files_changed\":[\"README.md\"],"
                             "\"checks\":[{\"command\":\"make test\",\"result\":\"passed\"}],\"open_questions\":[]}\n";
static const char CLAIMS[] = "Reported by the agent, not verified:";
static const char REPORTED[] = "agent reports 1 check";
static const char UNFINISHED[] = "The run was stopped at its time limit; the agent did not finish.";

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

static const simproc_chunk report_chunks[] = {
    {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT},
    {.at_ms = TOOL_MS, .bytes = REPORT, .len = sizeof REPORT - 1u, .stream = SIM_STDERR}};
static const simproc_program overrun[] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = report_chunks, .chunk_count = 2,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "kill", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = &agent_chunk, .chunk_count = 1, .end = SIMPROC_HANGS}};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = &patch_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "kill", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = &agent_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "state,statusCheckRollup", .chunks = &checks_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "list", .chunks = &list_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "GET", .chunks = &find_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "POST", .chunks = &make_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "ls-remote", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &patch_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
     .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static char order_room[ORDER_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool agent_overruns;

static bool add_from(const simproc_program *list, uint32_t first, uint32_t count) {
    for (uint32_t index = first; index < count; index++) {
        if (!simproc_program_add(&procs_world, &list[index])) return false;
    }
    return true;
}

static bool removals_fail;

static const simproc_program failing_removal = {.path = "/usr/bin/rm", .end = SIMPROC_EXITS, .code = 1, .end_ms = TOOL_END_MS};

static bool cache_stays;

static const simproc_program failing_cache = {.path = "/usr/bin/rm", .word = "/srv/hostsim/work/cache/",
                                              .end = SIMPROC_EXITS, .code = 1, .end_ms = TOOL_END_MS};

static bool add_tools(void) {
    uint32_t overruns = sizeof overrun / sizeof overrun[0];
    if (cache_stays) return add_from(&failing_cache, 0, 1u) && add_from(tools, 0, 1u) && add_from(tools, 2, TOOLS);
    if (removals_fail) return add_from(tools, 0, TOOLS - 1) && add_from(&failing_removal, 0, 1u);
    if (!agent_overruns) return add_from(tools, 0, TOOLS);
    return add_from(overrun, 0, overruns) && add_from(tools, overruns, TOOLS);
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

static run_ledger_row newest_row(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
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

static bool crash_after(uint32_t turns) {
    for (uint32_t index = 0; index < turns; index++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool next_order_works(void) {
    if (phase_now() == RUN_PHASE_READY && (!taken(publish_newest()) || !waited() || phase_now() != RUN_PHASE_PUBLISHED)) return false;
    return taken(ASK_START) && waited() && phase_now() == RUN_PHASE_READY;
}

static bool replays(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static bool preparing_after(uint32_t turns) {
    if (!start_factory() || !taken(ASK_START)) return false;
    for (uint32_t index = 0; index < turns; index++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return phase_now() == RUN_PHASE_PREPARING;
}

static bool ended_by_the_stop(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    if (row == NULL) return false;
    if (row->phase == RUN_PHASE_FAILED) return true;
    return row->phase == RUN_PHASE_READY && row->cause == RUN_AGENT_CAUSE_STOPPED;
}

static bool stops_and_starts_again(void) {
    if (!taken(ASK_STOP) || !waited() || !ended_by_the_stop()) return false;
    return taken(ASK_START) && waited() && phase_now() == RUN_PHASE_READY;
}

static void stop_at_every_stride(ctest_t *test, uint32_t first) {
    uint32_t turns = first;
    uint32_t stuck = 0;
    while (turns < PREPARING_TURNS && preparing_after(turns)) {
        stuck += stops_and_starts_again() ? 0u : 1u;
        CHECK(test, replays());
        turns += STOP_STRIDE;
    }
    CHECK(test, turns > first && turns < PREPARING_TURNS);
    CHECK_EQ_U64(test, stuck, 0u);
}

static void t_a_stop_works_all_through_the_preparing_a(ctest_t *test) { stop_at_every_stride(test, 0u); }
static void t_a_stop_works_all_through_the_preparing_b(ctest_t *test) { stop_at_every_stride(test, 1u); }
static void t_a_stop_works_all_through_the_preparing_c(ctest_t *test) { stop_at_every_stride(test, 2u); }
static void t_a_stop_works_all_through_the_preparing_d(ctest_t *test) { stop_at_every_stride(test, 3u); }
static void t_a_stop_works_all_through_the_preparing_e(ctest_t *test) { stop_at_every_stride(test, 4u); }
static void t_a_stop_works_all_through_the_preparing_f(ctest_t *test) { stop_at_every_stride(test, 5u); }
static void t_a_stop_works_all_through_the_preparing_g(ctest_t *test) { stop_at_every_stride(test, 6u); }
static void t_a_stop_works_all_through_the_preparing_h(ctest_t *test) { stop_at_every_stride(test, 7u); }
static void t_a_stop_works_all_through_the_preparing_i(ctest_t *test) { stop_at_every_stride(test, 8u); }
static void t_a_stop_works_all_through_the_preparing_j(ctest_t *test) { stop_at_every_stride(test, 9u); }
static void t_a_stop_works_all_through_the_preparing_k(ctest_t *test) { stop_at_every_stride(test, 10u); }
static void t_a_stop_works_all_through_the_preparing_l(ctest_t *test) { stop_at_every_stride(test, 11u); }
static void t_a_stop_works_all_through_the_preparing_m(ctest_t *test) { stop_at_every_stride(test, 12u); }
static void t_a_stop_works_all_through_the_preparing_n(ctest_t *test) { stop_at_every_stride(test, 13u); }
static void t_a_stop_works_all_through_the_preparing_o(ctest_t *test) { stop_at_every_stride(test, 14u); }
static void t_a_stop_works_all_through_the_preparing_p(ctest_t *test) { stop_at_every_stride(test, 15u); }

static uint32_t harvests(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/docker", "--name=factory-harvest-");
}

static uint32_t scans(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/factory-scan", NULL);
}

static bool crash_at(uint32_t (*starts)(void), uint32_t wanted) {
    for (uint32_t turn = 0; turn < COLLECT_TURNS && starts() < wanted; turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return starts() == wanted && crash_after(0);
}

static void collect_survives(ctest_t *test, uint32_t (*starts)(void)) {
    CHECK(test, start_factory() && taken(ASK_START));
    CHECK(test, crash_at(starts, 1u));
    CHECK(test, waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
    CHECK_EQ_U64(test, starts(), 2u);
    CHECK(test, next_order_works() && replays());
}

static void collect_gives_up(ctest_t *test, uint32_t (*starts)(void)) {
    CHECK(test, start_factory() && taken(ASK_START));
    CHECK(test, crash_at(starts, 1u));
    CHECK(test, crash_at(starts, 2u));
    CHECK(test, waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, starts(), 2u);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procs_world), 0u);
    CHECK(test, replays());
}

static void t_a_restart_during_the_harvest_tries_once_more(ctest_t *test) {
    collect_survives(test, harvests);
}

static void t_a_restart_during_the_scan_tries_once_more(ctest_t *test) {
    collect_survives(test, scans);
}

static void t_two_restarts_during_the_harvest_end_the_run(ctest_t *test) {
    collect_gives_up(test, harvests);
}

static void t_two_restarts_during_the_scan_end_the_run(ctest_t *test) {
    collect_gives_up(test, scans);
}

static bool stored(const char *text) {
    size_t len = strlen(text);
    for (size_t start = 0; start + len <= sizeof blob_room; start++) {
        if (blob_room[start] == (unsigned char)text[0] && memcmp(blob_room + start, text, len) == 0) return true;
    }
    return false;
}

static bool ran_and_restarted(const char *order) {
    if (!start_factory() || !taken(order) || !waited()) return false;
    return crash_after(0) && waited();
}

static void t_an_unlisted_issue_keeps_its_title_over_a_restart(ctest_t *test) {
    memset(blob_room, 0, sizeof blob_room);
    CHECK(test, ran_and_restarted(ASK_UNLISTED));
    CHECK(test, !stored(TITLED));
    CHECK(test, taken(publish_newest()) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_PUBLISHED);
    CHECK(test, stored(TITLED));
    CHECK(test, replays());
}

static bool said(const char *arguments, const char *text) {
    hostsim_request request = {.body = call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(text)) != CORE_NPOS;
}

static const run_ledger_row *newest_place(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    return book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
}

static bool ran_out(void) {
    const run_ledger_row *row = newest_place();
    return row != NULL && row->outcome == RUN_AGENT_TIMEOUT && row->has_report == 1u;
}

static void shown_as_timed_out(ctest_t *test) {
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
    CHECK(test, ran_out());
    CHECK(test, said(ASK_RUN, "timed out"));
    CHECK(test, said(ASK_RUN, "report: yes"));
    CHECK(test, !said(ASK_RUN, "success"));
}

static void published_with_the_claim(ctest_t *test) {
    CHECK(test, taken(publish_newest()) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_PUBLISHED);
    CHECK(test, stored(UNFINISHED));
    CHECK(test, stored(REPORTED) && stored(CLAIMS));
    CHECK(test, stored("passed make test"));
    CHECK(test, ran_out());
}

static void t_a_run_stopped_at_its_limit_keeps_its_early_report_as_a_claim(ctest_t *test) {
    memset(blob_room, 0, sizeof blob_room);
    agent_overruns = true;
    CHECK(test, start_factory() && taken(ASK_SHORT));
    agent_overruns = false;
    CHECK(test, hostsim_run_for(&sim_host, LIMIT_MS) == HOSTSIM_RUNNING);
    shown_as_timed_out(test);
    published_with_the_claim(test);
    CHECK(test, replays());
}

static void fails_to_discard(ctest_t *test, bool *broken) {
    *broken = true;
    CHECK(test, start_factory() && taken(ASK_START));
    *broken = false;
    CHECK(test, waited() && taken(ASK_DISCARD) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
}

static uint32_t removals(void) {
    return simproc_starts(&procs_world, "/usr/bin/rm");
}

static void discards_once_mended(ctest_t *test, uint32_t program) {
    procs_world.programs[program].code = 0;
    CHECK(test, taken(ASK_DISCARD) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_DISCARDED);
    CHECK_EQ_U64(test, removals(), 8u);
    CHECK(test, replays());
}

static void publishes(ctest_t *test) {
    CHECK(test, taken(publish_newest()) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_PUBLISHED);
}

static void t_a_failed_discard_still_publishes_from_the_stored_patch(ctest_t *test) {
    fails_to_discard(test, &removals_fail);
    publishes(test);
    CHECK(test, replays());
}

static void t_a_discard_that_failed_halfway_can_be_published_and_discarded(ctest_t *test) {
    fails_to_discard(test, &cache_stays);
    CHECK_EQ_U64(test, removals(), 4u);
    publishes(test);
    discards_once_mended(test, 0u);
}

static void t_a_failed_discard_can_be_asked_again(ctest_t *test) {
    fails_to_discard(test, &removals_fail);
    discards_once_mended(test, TOOLS - 1);
}

CTEST_SUITE("factory_collect",
            {"a_stop_works_all_through_the_preparing_a", t_a_stop_works_all_through_the_preparing_a},
            {"a_stop_works_all_through_the_preparing_b", t_a_stop_works_all_through_the_preparing_b},
            {"a_stop_works_all_through_the_preparing_c", t_a_stop_works_all_through_the_preparing_c},
            {"a_stop_works_all_through_the_preparing_d", t_a_stop_works_all_through_the_preparing_d},
            {"a_stop_works_all_through_the_preparing_e", t_a_stop_works_all_through_the_preparing_e},
            {"a_stop_works_all_through_the_preparing_f", t_a_stop_works_all_through_the_preparing_f},
            {"a_stop_works_all_through_the_preparing_g", t_a_stop_works_all_through_the_preparing_g},
            {"a_stop_works_all_through_the_preparing_h", t_a_stop_works_all_through_the_preparing_h},
            {"a_stop_works_all_through_the_preparing_i", t_a_stop_works_all_through_the_preparing_i},
            {"a_stop_works_all_through_the_preparing_j", t_a_stop_works_all_through_the_preparing_j},
            {"a_stop_works_all_through_the_preparing_k", t_a_stop_works_all_through_the_preparing_k},
            {"a_stop_works_all_through_the_preparing_l", t_a_stop_works_all_through_the_preparing_l},
            {"a_stop_works_all_through_the_preparing_m", t_a_stop_works_all_through_the_preparing_m},
            {"a_stop_works_all_through_the_preparing_n", t_a_stop_works_all_through_the_preparing_n},
            {"a_stop_works_all_through_the_preparing_o", t_a_stop_works_all_through_the_preparing_o},
            {"a_stop_works_all_through_the_preparing_p", t_a_stop_works_all_through_the_preparing_p},
            {"an_unlisted_issue_keeps_its_title_over_a_restart", t_an_unlisted_issue_keeps_its_title_over_a_restart},
            {"a_restart_during_the_harvest_tries_once_more", t_a_restart_during_the_harvest_tries_once_more},
            {"a_restart_during_the_scan_tries_once_more", t_a_restart_during_the_scan_tries_once_more},
            {"a_run_stopped_at_its_limit_keeps_its_early_report_as_a_claim",
             t_a_run_stopped_at_its_limit_keeps_its_early_report_as_a_claim},
            {"a_failed_discard_still_publishes_from_the_stored_patch",
             t_a_failed_discard_still_publishes_from_the_stored_patch},
            {"a_discard_that_failed_halfway_can_be_published_and_discarded",
             t_a_discard_that_failed_halfway_can_be_published_and_discarded},
            {"a_failed_discard_can_be_asked_again", t_a_failed_discard_can_be_asked_again},
            {"two_restarts_during_the_harvest_end_the_run", t_two_restarts_during_the_harvest_end_the_run},
            {"two_restarts_during_the_scan_end_the_run", t_two_restarts_during_the_scan_end_the_run})
