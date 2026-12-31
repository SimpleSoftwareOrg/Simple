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
    AGENT_END_MS = 3000,
    RUN_MS = 15000,
    PAST_HARVEST_MS = 200000,
    BUSY_MS = 5000,
    RETRY_MS = 40000,
    AWAY_MS = 300000,
    AWAY_TRIES = 9,
    WORDS_END_MS = 40000,
    SHORTLY_MS = 1000,
    FIRST_TRIES = 2,
    TURNS = 100000,
    TOOLS = 9,
    TOOL_HARVEST = 0,
    TOOL_REMOVAL = 1,
    TOOL_AGENT = 2,
    TOOL_WORDS = TOOLS,
    AGENT_OWN_EXIT = 7,
    CALL_BYTES = 512,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_START[] = "\"start\",\"issue\":576";
static const char ASK_RUN[] = "\"run\"";
static const char ASK_DISCARD[] = "\"discard\"";
static const char ASK_RETRY[] = "\"retry\"";
static const char ASK_STOP[] = "\"stop\"";
static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = &patch_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .end = SIMPROC_EXITS, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .chunks = &view_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};

static const char WORDS_READER[] = "/usr/bin/factory-said";
static const simproc_program slow_words = {.path = WORDS_READER, .end = SIMPROC_EXITS, .end_ms = WORDS_END_MS};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char call_room[CALL_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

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

static bool answered(const char *arguments, const char *text) {
    hostsim_request request = {.body = call_of(arguments), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(text)) != CORE_NPOS;
}

static bool taken(const char *arguments) {
    return answered(arguments, "\"isError\":false");
}

static const run_ledger_row *newest_row(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    return book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
}

static uint8_t phase_now(void) {
    const run_ledger_row *row = newest_row();
    return row == NULL ? RUN_PHASE_FREE : row->phase;
}

static uint32_t harvests(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/docker", "--name=factory-harvest-");
}

static uint32_t removals(void) {
    return simproc_starts_with(&procs_world, "/usr/bin/docker", "rm");
}

static bool crash(void) {
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool turned_until_removing(void) {
    for (uint32_t turn = 0; turn < TURNS && removals() == 0u; turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return removals() == 1u;
}

static bool turned_until_running(void) {
    for (uint32_t turn = 0; turn < TURNS && phase_now() != RUN_PHASE_RUNNING; turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return phase_now() == RUN_PHASE_RUNNING;
}

static bool replays(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static void own_exit_and_files_are_kept(ctest_t *test) {
    const run_ledger_row *row = newest_row();
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_I64(test, row->exit_code, AGENT_OWN_EXIT);
    CHECK_EQ_U64(test, row->patch_bytes, sizeof PATCH - 1u);
}

static void t_a_kill_before_the_removal_is_made_good_at_the_next_start(ctest_t *test) {
    CHECK(test, start_factory() && taken(ASK_START));
    procs_world.programs[TOOL_AGENT].code = AGENT_OWN_EXIT;
    CHECK(test, turned_until_removing());
    CHECK_EQ_U64(test, harvests(), 0u);
    CHECK(test, crash() && waited());
    CHECK_EQ_U64(test, removals(), 2u);
    CHECK_EQ_U64(test, harvests(), 1u);
    own_exit_and_files_are_kept(test);
    CHECK(test, replays());
}

static bool held_for_the_container(void) {
    const run_ledger_row *row = newest_row();
    return row != NULL && row->phase == RUN_PHASE_HARVESTING && row->reason == RUN_PATCH_WHY_CONTAINER;
}

static void killed_while_the_container_cannot_go(ctest_t *test) {
    CHECK(test, start_factory() && taken(ASK_START));
    CHECK(test, turned_until_running());
    procs_world.programs[TOOL_REMOVAL].code = 1;
    CHECK(test, crash() && waited());
    CHECK(test, held_for_the_container());
    CHECK_EQ_U64(test, harvests(), 0u);
    CHECK(test, !taken(ASK_START));
    CHECK(test, answered(ASK_RUN, "container could not be removed"));
}

static void t_a_kept_container_holds_the_factory(ctest_t *test) {
    killed_while_the_container_cannot_go(test);
    procs_world.programs[TOOL_REMOVAL].code = 0;
    CHECK(test, crash() && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
    CHECK_EQ_U64(test, harvests(), 1u);
    CHECK(test, taken(ASK_START) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
    CHECK(test, replays());
}

static bool ran(uint32_t for_ms) {
    return hostsim_run_for(&sim_host, for_ms) == HOSTSIM_RUNNING;
}

static void ends_by_itself(ctest_t *test) {
    procs_world.programs[TOOL_REMOVAL].code = 0;
    CHECK(test, ran(RETRY_MS));
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
    CHECK_EQ_U64(test, harvests(), 1u);
    CHECK(test, taken(ASK_START) && waited());
    CHECK(test, replays());
}

static void t_a_busy_daemon_is_outwaited(ctest_t *test) {
    killed_while_the_container_cannot_go(test);
    CHECK(test, ran(BUSY_MS));
    CHECK(test, held_for_the_container());
    ends_by_itself(test);
}

static void t_a_daemon_that_is_away_is_asked_until_it_is_back(ctest_t *test) {
    uint32_t before;
    killed_while_the_container_cannot_go(test);
    before = removals();
    CHECK(test, ran(AWAY_MS));
    CHECK(test, held_for_the_container());
    CHECK(test, removals() >= before + AWAY_TRIES && removals() <= before + AWAY_TRIES + 2u);
    CHECK_EQ_U64(test, harvests(), 0u);
    ends_by_itself(test);
}

static void t_a_held_run_answers_stop_and_discard_as_before(ctest_t *test) {
    killed_while_the_container_cannot_go(test);
    for (uint32_t round = 0; round < 2u; round++) {
        CHECK(test, answered(ASK_STOP, "is harvesting: this is not possible now"));
        CHECK(test, answered(ASK_DISCARD, "is harvesting: this is not possible now"));
        CHECK(test, ran(RETRY_MS));
    }
    CHECK(test, held_for_the_container());
    ends_by_itself(test);
}

static uint8_t words_now(void) {
    const run_ledger_row *row = newest_row();
    return row == NULL ? 0u : row->said.status;
}

static bool held_while_the_words_are_read(void) {
    return held_for_the_container() && words_now() == RUN_SAID_READING &&
           simproc_starts_with(&procs_world, WORDS_READER, NULL) == 1u;
}

static bool turned_until_held_and_read(void) {
    for (uint32_t turn = 0; turn < TURNS && !held_while_the_words_are_read(); turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return held_while_the_words_are_read();
}

static bool turned_until_tried_again(void) {
    for (uint32_t turn = 0; turn < TURNS && removals() == FIRST_TRIES; turn++) {
        if (hostsim_turn(&sim_host) != HOSTSIM_RUNNING) return false;
    }
    return removals() == FIRST_TRIES + 1u;
}

static void held_and_read(ctest_t *test) {
    CHECK(test, start_factory() && simproc_program_add(&procs_world, &slow_words));
    procs_world.programs[TOOL_REMOVAL].code = 1;
    CHECK(test, taken(ASK_START) && turned_until_held_and_read());
    CHECK_EQ_U64(test, removals(), FIRST_TRIES);
}

static void killed_now_loses_the_words_only(ctest_t *test) {
    CHECK(test, held_while_the_words_are_read());
    CHECK(test, crash() && ran(BUSY_MS));
    CHECK_EQ_U64(test, words_now(), RUN_SAID_RESTARTED);
    CHECK(test, held_for_the_container());
    CHECK_EQ_U64(test, harvests(), 0u);
    procs_world.programs[TOOL_WORDS].end_ms = TOOL_END_MS;
    ends_by_itself(test);
}

static void t_a_kill_as_the_hold_begins_loses_the_words_only(ctest_t *test) {
    held_and_read(test);
    killed_now_loses_the_words_only(test);
}

static void t_a_kill_between_two_tries_loses_the_words_only(ctest_t *test) {
    held_and_read(test);
    CHECK(test, ran(BUSY_MS));
    killed_now_loses_the_words_only(test);
}

static void t_a_kill_during_the_next_try_loses_the_words_only(ctest_t *test) {
    held_and_read(test);
    CHECK(test, turned_until_tried_again());
    killed_now_loses_the_words_only(test);
}

static void t_a_kill_after_the_next_try_loses_the_words_only(ctest_t *test) {
    held_and_read(test);
    CHECK(test, turned_until_tried_again() && ran(SHORTLY_MS));
    killed_now_loses_the_words_only(test);
}

static bool harvest_ends_at_its_limit_and_stays(void) {
    if (!start_factory()) return false;
    procs_world.programs[TOOL_HARVEST].end = SIMPROC_HANGS;
    if (!taken(ASK_START) || !waited()) return false;
    procs_world.programs[TOOL_REMOVAL].code = 1;
    return hostsim_run_for(&sim_host, PAST_HARVEST_MS) == HOSTSIM_RUNNING;
}

static void discard_and_retry_work(ctest_t *test) {
    procs_world.programs[TOOL_HARVEST].end = SIMPROC_EXITS;
    CHECK(test, taken(ASK_DISCARD) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_DISCARDED);
    procs_world.programs[TOOL_REMOVAL].code = 0;
    CHECK(test, taken(ASK_RETRY) && waited());
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_READY);
}

static void t_a_kept_harvest_container_holds_nothing(ctest_t *test) {
    CHECK(test, harvest_ends_at_its_limit_and_stays());
    CHECK_EQ_U64(test, removals(), 3u);
    CHECK_EQ_U64(test, phase_now(), RUN_PHASE_FAILED);
    discard_and_retry_work(test);
    CHECK(test, replays());
}

CTEST_SUITE("factory_removal",
            {"a_kill_before_the_removal_is_made_good", t_a_kill_before_the_removal_is_made_good_at_the_next_start},
            {"a_kept_container_holds_the_factory", t_a_kept_container_holds_the_factory},
            {"a_busy_daemon_is_outwaited", t_a_busy_daemon_is_outwaited},
            {"a_daemon_that_is_away_is_asked_until_it_is_back", t_a_daemon_that_is_away_is_asked_until_it_is_back},
            {"a_held_run_answers_stop_and_discard_as_before", t_a_held_run_answers_stop_and_discard_as_before},
            {"a_kill_as_the_hold_begins_loses_the_words_only", t_a_kill_as_the_hold_begins_loses_the_words_only},
            {"a_kill_between_two_tries_loses_the_words_only", t_a_kill_between_two_tries_loses_the_words_only},
            {"a_kill_during_the_next_try_loses_the_words_only", t_a_kill_during_the_next_try_loses_the_words_only},
            {"a_kill_after_the_next_try_loses_the_words_only", t_a_kill_after_the_next_try_loses_the_words_only},
            {"a_kept_harvest_container_holds_nothing", t_a_kept_harvest_container_holds_nothing})
