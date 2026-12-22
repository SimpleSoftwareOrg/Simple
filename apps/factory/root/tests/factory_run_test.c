#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum {
    RUN_MS = 15000,
    LATE_MS = 1000,
    OPEN_AT = 10,
    START_AT = 300,
    STOP_AT = 12000,
    END_AT = 14500,
    SHORT_END = 300,
    FIRST_MS = 100,
    SECOND_MS = 3100,
    THIRD_MS = 6100,
    CHUNKS = 3,
    WANT_BYTES = 16384,
    HALF = 2,
    VARIANTS = 4,
    SIM_STDOUT = 0,
    SIM_STDERR = 1,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    TOOLS = 5,
    BLOB_DATA_BYTES = 33554432,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

typedef struct run_lines {
    const char *const *texts;
    uint32_t count;
} run_lines;

static const char SKELETON[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"skeleton\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"skeleton\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"count_text\",\"add_button\"]},"
    "{\"id\":\"count_text\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"Count: ${/count}\"}}},"
    "{\"id\":\"add_button\",\"component\":\"Button\",\"child\":\"add_label\","
    "\"action\":{\"event\":{\"name\":\"add\"}}},"
    "{\"id\":\"add_label\",\"component\":\"Text\",\"text\":\"Add\"}]}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"value\":{\"count\":0}}}\n";
static const char RUN_HEAD[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"run\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"run\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"run_title\",\"run_status\",\"run_start\",\"run_stop\","
    "\"run_log\"]},"
    "{\"id\":\"run_title\",\"component\":\"Text\",\"text\":\"Run\"},"
    "{\"id\":\"run_status\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"Status: ${/status}\"}}},"
    "{\"id\":\"run_start\",\"component\":\"Button\",\"child\":\"run_start_label\","
    "\"action\":{\"event\":{\"name\":\"start\"}},\"juiBusy\":{\"@path\":\"/starting\"},"
    "\"@checks\":[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},"
    "\"message\":\"Already running\"}]},"
    "{\"id\":\"run_start_label\",\"component\":\"Text\",\"text\":\"Start\"},"
    "{\"id\":\"run_stop\",\"component\":\"Button\",\"child\":\"run_stop_label\","
    "\"action\":{\"event\":{\"name\":\"stop\"}},\"juiBusy\":{\"@path\":\"/stopping\"},"
    "\"@checks\":[{\"condition\":{\"@path\":\"/active\"},\"message\":\"Not running\"}]},"
    "{\"id\":\"run_stop_label\",\"component\":\"Text\",\"text\":\"Stop\"},"
    "{\"id\":\"run_log\",\"component\":\"LogView\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.log.v1\","
    "\"label\":\"Output\",\"maxLines\":40,\"weight\":1}]}}\n";
static const char RUN_IDLE[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":"
    "{\"active\":false,\"starting\":false,\"stopping\":false,\"status\":\"idle\"}}}\n";
static const char RUN_KILLED[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":"
    "{\"active\":false,\"starting\":false,\"stopping\":false,\"status\":\"killed\"}}}\n";
static const char SET_ACTIVE[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/active\",\"value\":true}}\n";
static const char CLEAR_ACTIVE[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/active\",\"value\":false}}\n";
static const char SET_STARTING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/starting\",\"value\":true}}\n";
static const char CLEAR_STARTING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/starting\",\"value\":false}}\n";
static const char SET_STOPPING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/stopping\",\"value\":true}}\n";
static const char CLEAR_STOPPING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/stopping\",\"value\":false}}\n";
static const char SAY_STARTING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/status\",\"value\":\"starting\"}}\n";
static const char SAY_RUNNING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/status\",\"value\":\"running\"}}\n";
static const char SAY_STOPPING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/status\",\"value\":\"stopping\"}}\n";
static const char SAY_KILLED[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/status\",\"value\":\"killed\"}}\n";
static const char APPEND_ONE[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\",\"lines\":[\"one\"]}}\n";
static const char APPEND_TWO[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\",\"lines\":[\"two\"]}}\n";
static const char APPEND_THREE[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\",\"lines\":[\"three\"]}}\n";
static const char APPEND_ALL[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"lines\":[\"one\",\"two\",\"three\"]}}\n";
static const char START[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"start\",\"surfaceId\":\"run\","
                            "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                            "\"context\":{}}}\n";
static const char STOP[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"stop\",\"surfaceId\":\"run\","
                           "\"sourceComponentId\":\"run_stop\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                           "\"context\":{}}}\n";

static const char *const START_SLOW[] = {SET_ACTIVE, SET_STARTING, SAY_STARTING, CLEAR_STARTING, SAY_RUNNING};
static const char *const START_FAST[] = {SET_ACTIVE, SAY_RUNNING};
static const char *const STOP_SLOW[] = {SET_STOPPING, SAY_STOPPING, CLEAR_ACTIVE, CLEAR_STOPPING, SAY_KILLED};
static const char *const STOP_FAST[] = {CLEAR_ACTIVE, SAY_KILLED};

static const run_lines STARTS[HALF] = {{START_SLOW, sizeof START_SLOW / sizeof START_SLOW[0]},
                                       {START_FAST, sizeof START_FAST / sizeof START_FAST[0]}};
static const run_lines STOPS[HALF] = {{STOP_SLOW, sizeof STOP_SLOW / sizeof STOP_SLOW[0]},
                                      {STOP_FAST, sizeof STOP_FAST / sizeof STOP_FAST[0]}};

static const simproc_chunk docker_chunks[CHUNKS] = {
    {.at_ms = FIRST_MS, .bytes = "one\n", .len = 4, .stream = SIM_STDERR},
    {.at_ms = SECOND_MS, .bytes = "two\n", .len = 4, .stream = SIM_STDERR},
    {.at_ms = THIRD_MS, .bytes = "three\n", .len = 6, .stream = SIM_STDERR},
};

static const char ISSUE[] = "{\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";

static const simproc_chunk gh_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk git_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk du_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .chunks = docker_chunks, .chunk_count = CHUNKS, .end = SIMPROC_HANGS},
    {.path = "/usr/bin/gh", .chunks = &gh_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &git_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &du_chunk, .chunk_count = 1, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];
static char want_room[WANT_BYTES];
static core_buf_t want;

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static bool add_tools(void) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return true;
}

static bool start_factory(void) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = parent_died,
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
    (void)hostsim_unix_client_more(&twin, client, begin + STOP_AT, (hostsim_unix_span){STOP, sizeof STOP - 1u});
    (void)hostsim_unix_client_end(&twin, client, begin + END_AT);
    return client;
}

static uint32_t late_client(void) {
    uint64_t now = hostsim_now(&sim_host);
    uint32_t client = hostsim_unix_client_at(&twin, now + OPEN_AT, NULL, 0);
    (void)hostsim_unix_client_end(&twin, client, now + SHORT_END);
    return client;
}

static void put(const char *text) {
    core_buf_put_str(&want, core_str_from_cstr(text));
}

static void put_lines(const run_lines *lines) {
    for (uint32_t index = 0; index < lines->count; index++) put(lines->texts[index]);
}

static void want_variant(uint32_t start, uint32_t stop) {
    (void)core_buf_init(&want, want_room, sizeof want_room);
    put(SKELETON);
    put(RUN_HEAD);
    put(RUN_IDLE);
    put_lines(&STARTS[start]);
    put(APPEND_ONE);
    put(APPEND_TWO);
    put(APPEND_THREE);
    put_lines(&STOPS[stop]);
}

static bool answer_is_a_variant(uint32_t client) {
    const hostsim_unix_client *got = hostsim_unix_client_of(&twin, client);
    core_str_t bytes;
    if (got == NULL) return false;
    for (uint32_t variant = 0; variant < VARIANTS; variant++) {
        want_variant(variant / HALF, variant % HALF);
        bytes = core_buf_str(&want);
        if (!core_buf_overflow(&want) && got->answer_len == bytes.len && memcmp(got->answer, bytes.ptr, bytes.len) == 0) {
            return true;
        }
    }
    return false;
}

static const run_view *the_view(void) {
    uint32_t bytes = 0;
    const run_view *view = hostsim_state(&sim_host, FACTORY_TASK, "run.screen", &bytes);
    return view != NULL && bytes == sizeof *view ? view : NULL;
}

static bool killed_with_three_lines(void) {
    const run_view *view = the_view();
    if (view == NULL || view->phase != RUN_SCREEN_ENDED || view->ending != RUN_SCREEN_END_KILLED) return false;
    return view->log_count == CHUNKS && view->text_bytes == 14u && memcmp(view->text, "one\ntwo\nthree\n", 14u) == 0;
}

static void t_start_three_chunks_stop(ctest_t *test) {
    uint32_t client;
    CHECK(test, start_factory());
    client = client_running(hostsim_now(&sim_host));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, answer_is_a_variant(client));
    CHECK(test, killed_with_three_lines());
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_late_client_gets_the_state_and_the_tail(ctest_t *test) {
    evreplay_report report;
    const hostsim_unix_client *got;
    uint32_t client;
    CHECK(test, start_factory());
    (void)client_running(hostsim_now(&sim_host));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
    hostsim_unix_crash(&twin);
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    client = late_client();
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, LATE_MS), HOSTSIM_RUNNING);
    (void)core_buf_init(&want, want_room, sizeof want_room);
    put(SKELETON);
    put(RUN_HEAD);
    put(RUN_KILLED);
    put(APPEND_ALL);
    got = hostsim_unix_client_of(&twin, client);
    CHECK(test, got != NULL);
    if (got != NULL) CHECK_EQ_MEM(test, got->answer, got->answer_len, core_buf_str(&want).ptr, core_buf_str(&want).len);
    CHECK(test, killed_with_three_lines());
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_run",
            {"start_three_chunks_stop", t_start_three_chunks_stop},
            {"a_late_client_gets_the_state_and_the_tail", t_a_late_client_gets_the_state_and_the_tail})
