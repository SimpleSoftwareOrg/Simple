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
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_screen/run_screen.h"
#include "systems/factory_work/run/run_screen/tests/look_golden.h"

enum {
    RUN_MS = 15000,
    LATE_MS = 1000,
    OPEN_AT = 10,
    START_AT = 500,
    NAMED_MS = 1000,
    LINE_BYTES = 256,
    STOP_AT = 12000,
    PUBLISH_AT = 14000,
    END_AT = 14500,
    SHORT_END = 600,
    FIRST_MS = 100,
    SECOND_MS = 3100,
    THIRD_MS = 6100,
    CHUNKS = 4,
    LINES = 3,
    SIM_STDOUT = 0,
    SIM_STDERR = 1,
    TOOL_MS = 10,
    ISSUE_NUMBER = 576,
    TOOL_END_MS = 20,
    TOOLS = 8,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char START[] =
    "{\"version\":\"1.0\",\"action\":{\"name\":\"start\",\"surfaceId\":\"run\","
    "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
    "\"context\":{\"issue\":\"576\"}}}\n";
static const char ACTION_NAME[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"";
static const char ACTION_FROM[] = "\",\"surfaceId\":\"run\",\"sourceComponentId\":\"run_";
static const char ACTION_RUN[] = "\",\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{\"run\":\"";
static const char HIDDEN[] = "only for the harvest";
static char stop_line[LINE_BYTES];
static char publish_line[LINE_BYTES];
static char run_part[LINE_BYTES];

static const char *const live_parts[] = {
    look_golden_open, "\"phase\":\"\"", "\"child\":\"first_tabs\"", look_golden_second, look_golden_third, look_golden_fourth,
    "\"id\":\"first_tabs\"", "\"path\":\"/active\",\"value\":true",
    "\"path\":\"/can/stop\",\"value\":true", run_part, "\"value\":\"Issue #576", "\"path\":\"/phase\",\"value\":\"Running\"",
    "\"lines\":[\"one\"]}}\n", "\"lines\":[\"two\"]}}\n", "\"lines\":[\"three\"]}}\n",
    "\"path\":\"/stopping\",\"value\":true", "\"path\":\"/phase\",\"value\":\"Stopping\"", "stopped on request",
    "\"path\":\"/active\",\"value\":false", "\"path\":\"/can/retry\",\"value\":true",
    "\"path\":\"/phase\",\"value\":\"Stopped\"", "Publish is off: the patch is empty.",
    "Publish was refused: that run is not in a state for it any more."};
static const char *const late_parts[] = {
    "\"active\":false", "\"phase\":\"Stopped\"", "Publish was refused: that run is not in a state for it any more.",
    "[\"run_card\",\"run_head\",\"run_form\",\"run_listing\",\"run_lists\"]",
    "\"componentId\":\"run_log\",\"lines\":[\"one\",\"two\",\"three\"]}}\n"};

static const simproc_chunk docker_chunks[CHUNKS] = {
    {.at_ms = TOOL_MS, .bytes = HIDDEN, .len = sizeof HIDDEN - 1u, .stream = SIM_STDOUT},
    {.at_ms = FIRST_MS, .bytes = "one\n", .len = 4, .stream = SIM_STDERR},
    {.at_ms = SECOND_MS, .bytes = "two\n", .len = 4, .stream = SIM_STDERR},
    {.at_ms = THIRD_MS, .bytes = "three\n", .len = 6, .stream = SIM_STDERR},
};

static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";

static const simproc_chunk gh_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk git_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk du_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = docker_chunks, .chunk_count = CHUNKS, .end = SIMPROC_HANGS},
    {.path = "/usr/bin/gh", .chunks = &gh_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &git_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &du_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];
static ui_tap tap;
static const ui_tap_world world = {.host = &sim_host, .twin = &twin};

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(void) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return true;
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
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static uint32_t client_running(uint64_t begin) {
    uint32_t client = hostsim_unix_client_at(&twin, begin + OPEN_AT, NULL, 0);
    (void)hostsim_unix_client_more(&twin, client, begin + START_AT, (hostsim_unix_span){START, sizeof START - 1u});
    (void)hostsim_unix_client_end(&twin, client, begin + END_AT);
    return client;
}

static uint32_t late_client(void) {
    uint64_t now = hostsim_now(&sim_host);
    uint32_t client = hostsim_unix_client_at(&twin, now + OPEN_AT, NULL, 0);
    (void)hostsim_unix_client_end(&twin, client, now + SHORT_END);
    return client;
}

static const run_view *the_view(void) {
    uint32_t bytes = 0;
    const run_view *view = hostsim_state(&sim_host, FACTORY_TASK, "run.screen", &bytes);
    return view != NULL && bytes == sizeof *view ? view : NULL;
}

static void put_words(char *line, const char *const *words, uint32_t count, uint64_t run_id) {
    core_buf_t text;
    memset(line, 0, LINE_BYTES);
    (void)core_buf_init(&text, line, LINE_BYTES - 1u);
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(&text, core_str_from_cstr(words[index]));
    core_buf_put_u64(&text, run_id);
}

static bool press(uint32_t client, uint64_t at_ms, char *line, const char *name) {
    const char *const words[] = {ACTION_NAME, name, ACTION_FROM, name, ACTION_RUN};
    size_t used;
    put_words(line, words, sizeof words / sizeof words[0], the_view()->run_id);
    used = strlen(line);
    if (used + sizeof "\"}}}\n" > LINE_BYTES) return false;
    memcpy(line + used, "\"}}}\n", sizeof "\"}}}\n");
    return hostsim_unix_client_more(&twin, client, at_ms, (hostsim_unix_span){line, strlen(line) & UINT32_MAX});
}

static bool followed(void) {
    static const char *const path[] = {"\"path\":\"/run\",\"value\":\""};
    uint64_t begin = hostsim_now(&sim_host);
    uint32_t client = client_running(begin);
    ui_tap_open(&tap, client);
    if (!ui_tap_run(&world, &tap, 1, NAMED_MS) || the_view() == NULL || the_view()->run_id == 0u) return false;
    put_words(run_part, path, 1, the_view()->run_id);
    if (!press(client, begin + STOP_AT, stop_line, "stop") || !press(client, begin + PUBLISH_AT, publish_line, "publish")) return false;
    return ui_tap_run(&world, &tap, 1, RUN_MS - NAMED_MS);
}

static bool stopped_with_three_lines(void) {
    uint32_t bytes = 0;
    const run_view *view = the_view();
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    if (view == NULL || row == NULL || row->cause != RUN_AGENT_CAUSE_STOPPED || row->issue != ISSUE_NUMBER) return false;
    return view->log_count == LINES && view->text_bytes == 14u && memcmp(view->text, "one\ntwo\nthree\n", 14u) == 0;
}

static bool shows_hidden(void) {
    return core_str_find(ui_tap_text(&tap), core_str_from_cstr(HIDDEN)) != CORE_NPOS;
}

static void t_start_three_chunks_stop(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, followed());
    CHECK(test, ui_tap_follows(&tap, live_parts, sizeof live_parts / sizeof live_parts[0]));
    CHECK(test, !shows_hidden());
    CHECK(test, stopped_with_three_lines());
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_late_client_gets_the_state_and_the_tail(ctest_t *test) {
    evreplay_report report;
    CHECK(test, start_factory());
    CHECK(test, followed());
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
    hostsim_unix_crash(&twin);
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    ui_tap_open(&tap, late_client());
    CHECK(test, ui_tap_run(&world, &tap, 1, LATE_MS));
    CHECK(test, ui_tap_follows(&tap, late_parts, sizeof late_parts / sizeof late_parts[0]));
    CHECK(test, !shows_hidden());
    CHECK(test, stopped_with_three_lines());
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_run",
            {"start_three_chunks_stop", t_start_three_chunks_stop},
            {"a_late_client_gets_the_state_and_the_tail", t_a_late_client_gets_the_state_and_the_tail})
