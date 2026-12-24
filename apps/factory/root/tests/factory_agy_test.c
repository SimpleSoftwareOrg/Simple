#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_said.h"
#include "apps/factory/leaks/leaks_scan.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_settings.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    SIM_STDOUT = 0,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    AGENT_END_MS = 3000,
    RUN_MS = 15000,
    TOOLS = 13,
    TOOL_HARVEST = 0,
    TOOL_AGENT = 2,
    LONG_AGENT_MS = 60000,
    PATH_BYTES = 128,
    SETTINGS_BYTES = 2048,
    CALL_BYTES = 256,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char ASK_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                               "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char MADE_UP[] = "{\"refresh_token\":\"1//0made-up-for-this-test\"}\n";
static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char LIST[] = "576\tSay it\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char NO_PULL[] = "0\n";
static const char PULL[] = "812\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u, .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u,
                                         .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u,
                                           .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static char folder[PATH_BYTES];
static char inner[PATH_BYTES];
static char file[PATH_BYTES];
static char scan_file[PATH_BYTES];
static char said_file[PATH_BYTES];
static char rules_file[PATH_BYTES];
static char login_word[PATH_BYTES];

static const simproc_program tools[TOOLS] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = &patch_chunk, .chunk_count = 1,
     .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = login_word, .end = SIMPROC_EXITS, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "repos/SimpleSoftwareOrg/jui/issues/", .chunks = &view_chunk, .chunk_count = 1,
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
    {.path = scan_file, .word = file, .end = SIMPROC_EXITS, .end_ms = TOOL_END_MS}};

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char settings[SETTINGS_BYTES];
static char call_room[CALL_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static bool file_made(const char *path, const void *bytes, size_t len) {
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    bool written;
    if (descriptor < 0) return false;
    written = write(descriptor, bytes, len) == (ssize_t)len;
    (void)close(descriptor);
    return written;
}

static bool scan_made(void) {
    (void)snprintf(scan_file, sizeof scan_file, "%s/factory-scan", folder);
    (void)snprintf(said_file, sizeof said_file, "%s/factory-said", folder);
    (void)snprintf(rules_file, sizeof rules_file, "%s/leaks.toml", folder);
    return file_made(scan_file, factory_leaks_scan, factory_leaks_scan_len) &&
           file_made(said_file, factory_leaks_said, factory_leaks_said_len) &&
           file_made(rules_file, factory_leaks_rules, factory_leaks_rules_len);
}

static bool login_made(mode_t mode) {
    (void)snprintf(folder, sizeof folder, "/tmp/factory-agy-%lld", (long long)getpid());
    (void)snprintf(inner, sizeof inner, "%s/antigravity-cli", folder);
    (void)snprintf(file, sizeof file, "%s/antigravity-oauth-token-unified", inner);
    (void)snprintf(login_word, sizeof login_word, "--volume=%s:/run/factory/agy-login:ro", folder);
    if (mkdir(folder, 0700) != 0 || mkdir(inner, 0700) != 0) return false;
    return file_made(file, MADE_UP, sizeof MADE_UP - 1u) && scan_made() && chmod(file, mode) == 0;
}

static void login_removed(void) {
    (void)unlink(file);
    (void)unlink(scan_file);
    (void)unlink(said_file);
    (void)unlink(rules_file);
    (void)rmdir(inner);
    (void)rmdir(folder);
}

static void setting(core_buf_t *text, const char *name, const char *value) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr("="));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\n"));
}

static bool settings_made(const char *engine) {
    core_buf_t text;
    if (!core_buf_init(&text, settings, sizeof settings)) return false;
    core_buf_put_str(&text, core_str_from_cstr(sim_host.credentials));
    setting(&text, "FACTORY_AGENT_IMAGE", "agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    setting(&text, "FACTORY_SCAN_FILE", scan_file);
    setting(&text, "FACTORY_AGY_OUT_DIR", "/srv/factory/out/box");
    setting(&text, "FACTORY_ENGINE", engine);
    setting(&text, "FACTORY_AGY_LOGIN_DIR", folder);
    return core_buf_cstr(&text) != NULL && !core_buf_overflow(&text);
}

static const root_config *started_root = &factory_root_config;

static bool starts_with(const char *engine) {
    hostsim_config given = {.root = started_root,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES}};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given) || !settings_made(engine)) return false;
    given.credentials = settings;
    if (!hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock)) return false;
    for (uint32_t index = 0; index < TOOLS; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool taken(const char *action, uint64_t run) {
    core_buf_t call;
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client;
    (void)core_buf_init(&call, call_room, sizeof call_room);
    core_buf_put_str(&call, core_str_from_cstr(ASK_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(action));
    core_buf_put_u64(&call, run);
    core_buf_put_str(&call, core_str_from_cstr("}}}"));
    request.body = core_buf_str(&call);
    client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    return client != 0 && hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING;
}

static run_ledger_row newest_row(void) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    return row == NULL ? (run_ledger_row){.phase = RUN_PHASE_FREE} : *row;
}

static run_ledger_row row_of(uint64_t run_id) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_find(book, run_id) : NULL;
    return row == NULL ? (run_ledger_row){.phase = RUN_PHASE_FREE} : *row;
}

static bool stored(const char *text) {
    size_t len = strlen(text);
    for (size_t start = 0; start + len <= sizeof blob_room; start++) {
        if (blob_room[start] == (unsigned char)text[0] && memcmp(blob_room + start, text, len) == 0) return true;
    }
    return false;
}

static uint32_t docker_with(const char *word) {
    return simproc_starts_with(&procs_world, "/usr/bin/docker", word);
}

static void t_a_run_with_agy_reaches_its_pull_request(ctest_t *test) {
    CHECK(test, login_made(0600));
    CHECK(test, starts_with("agy") && hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING);
    CHECK(test, taken("\"start\",\"issue\":", 576u));
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, docker_with(login_word), 1u);
    CHECK_EQ_U64(test, docker_with("--name=factory-harvest-"), 1u);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, scan_file, file), 1u);
    CHECK(test, taken("\"publish\",\"run\":", newest_row().run_id));
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_PUBLISHED);
    CHECK_EQ_U64(test, simproc_starts_with(&procs_world, scan_file, file), 2u);
    CHECK(test, !stored("made-up-for-this-test"));
    login_removed();
}

static root_setting two_settings[FACTORY_SETTINGS];
static root_config two_root;

static uint8_t two_at_once(root_setting_job *job) {
    run_limit limit = {.runs = 2};
    if (job->capacity < sizeof limit) return ROOT_SETTING_REFUSED;
    memcpy(job->payload, &limit, sizeof limit);
    job->length = sizeof limit;
    return job->state != NULL && run_ledger_limit(job->state) == 2u ? ROOT_SETTING_SAME : ROOT_SETTING_POST;
}

static const root_config *without_the_one_run_rule(void) {
    memcpy(two_settings, factory_settings, sizeof two_settings);
    two_settings[0].make = two_at_once;
    two_root = factory_root_config;
    two_root.settings = two_settings;
    return &two_root;
}

static void second_run_is_refused(ctest_t *test, uint64_t first) {
    uint32_t harvests = docker_with("--name=factory-harvest-");
    CHECK(test, taken("\"start\",\"issue\":", 648u));
    CHECK(test, newest_row().run_id != first);
    CHECK_EQ_U64(test, newest_row().place, RUN_PLACE_SECOND);
    CHECK_EQ_U64(test, newest_row().phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, newest_row().outcome, RUN_AGENT_CRASHED);
    CHECK_EQ_U64(test, newest_row().cause, RUN_AGENT_CAUSE_REFUSED);
    CHECK_EQ_U64(test, newest_row().verdict, RUN_PATCH_EMPTY);
    CHECK_EQ_U64(test, docker_with(login_word), 1u);
    CHECK_EQ_U64(test, docker_with("--name=factory-harvest-"), harvests + 1u);
}

static void t_a_second_place_with_agy_starts_no_container(ctest_t *test) {
    uint64_t first;
    CHECK(test, login_made(0600));
    started_root = without_the_one_run_rule();
    CHECK(test, starts_with("agy") && hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING);
    procs_world.programs[TOOL_AGENT].end_ms = LONG_AGENT_MS;
    CHECK(test, taken("\"start\",\"issue\":", 576u));
    first = newest_row().run_id;
    procs_world.programs[TOOL_HARVEST].chunk_count = 0;
    second_run_is_refused(test, first);
    second_run_is_refused(test, first);
    CHECK_EQ_U64(test, row_of(first).phase, RUN_PHASE_RUNNING);
    procs_world.programs[TOOL_HARVEST].chunk_count = 1;
    CHECK(test, hostsim_run_for(&sim_host, LONG_AGENT_MS) == HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, row_of(first).phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, docker_with(login_word), 1u);
    started_root = &factory_root_config;
    login_removed();
}

static void t_a_login_that_opens_up_ends_the_next_start(ctest_t *test) {
    CHECK(test, login_made(0600));
    CHECK(test, starts_with("agy"));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, chmod(file, 0640), 0);
    CHECK(test, !starts_with("agy"));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "agy's login file must have mode 0600"), 1u);
    login_removed();
    CHECK(test, !starts_with("agy"));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "agy's login file cannot be read"), 1u);
}

static void t_another_scan_ends_the_start(ctest_t *test) {
    CHECK(test, login_made(0600));
    CHECK(test, file_made(rules_file, "other rules", sizeof "other rules"));
    CHECK(test, !starts_with("agy"));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "FACTORY_SCAN_FILE must be the factory-scan of apps/factory/leaks"), 1u);
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "as factory-scan-key (apps/factory/leaks/README.md)"), 1u);
    login_removed();
}

static void t_a_wrong_engine_stops_the_start_by_name(ctest_t *test) {
    CHECK(test, login_made(0600));
    CHECK(test, !starts_with("codex"));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "FACTORY_ENGINE must be opencode or agy"), 1u);
    login_removed();
}

CTEST_SUITE("factory_agy",
            {"a_second_place_with_agy_starts_no_container", t_a_second_place_with_agy_starts_no_container},
            {"a_run_with_agy_reaches_its_pull_request", t_a_run_with_agy_reaches_its_pull_request},
            {"a_login_that_opens_up_ends_the_next_start", t_a_login_that_opens_up_ends_the_next_start},
            {"another_scan_ends_the_start", t_another_scan_ends_the_start},
            {"a_wrong_engine_stops_the_start_by_name", t_a_wrong_engine_stops_the_start_by_name})
