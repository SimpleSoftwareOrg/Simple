#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_said.h"
#include "apps/factory/leaks/leaks_scan.h"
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
    TOOLS = 13,
    TOOL_AGENT = 2,
    LONG_AGENT_MS = 60000,
    PATH_BYTES = 320,
    BASE_MOST = 72,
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
    const char *base = getenv("TMPDIR");
    if (base == NULL || strlen(base) > BASE_MOST) base = "/tmp";
    (void)snprintf(folder, sizeof folder, "%s/factory-agy-%lld", base, (long long)getpid());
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

static const char *runs_line;

static bool settings_made(const char *engine) {
    core_buf_t text;
    if (!core_buf_init(&text, settings, sizeof settings)) return false;
    core_buf_put_str(&text, core_str_from_cstr(sim_host.credentials));
    setting(&text, "FACTORY_AGENT_IMAGE", "agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    setting(&text, "FACTORY_SCAN_FILE", scan_file);
    setting(&text, "FACTORY_AGY_OUT_DIR", "/srv/factory/out");
    if (runs_line != NULL) setting(&text, "FACTORY_RUNS_AT_ONCE", runs_line);
    setting(&text, "FACTORY_ENGINE", engine);
    setting(&text, "FACTORY_AGY_LOGIN_DIR", folder);
    return core_buf_cstr(&text) != NULL && !core_buf_overflow(&text);
}

static bool starts_with(const char *engine) {
    hostsim_config given = {.root = &factory_root_config,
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

static uint32_t last_client;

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
    last_client = client;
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

static const char way_one[] = "--volume=/srv/factory/out/1/box:/run/factory/out:ro";
static const char way_two[] = "--volume=/srv/factory/out/2/box:/run/factory/out:ro";

static bool watch_each_way(void) {
    simproc_program second = tools[TOOL_AGENT];
    second.word = way_two;
    second.end_ms = LONG_AGENT_MS;
    procs_world.programs[TOOL_AGENT].word = way_one;
    procs_world.programs[TOOL_AGENT].end_ms = LONG_AGENT_MS;
    return simproc_program_add(&procs_world, &second);
}

static void t_two_runs_with_agy_each_see_their_own_way_out(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    CHECK(test, login_made(0600));
    runs_line = "2";
    CHECK(test, starts_with("agy") && hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING);
    CHECK(test, watch_each_way());
    CHECK(test, taken("\"start\",\"issue\":", 576u));
    first = newest_row().run_id;
    CHECK(test, taken("\"start\",\"issue\":", 648u));
    second = newest_row().run_id;
    CHECK(test, second != first);
    CHECK_EQ_U64(test, row_of(first).phase, RUN_PHASE_RUNNING);
    CHECK_EQ_U64(test, row_of(second).phase, RUN_PHASE_RUNNING);
    CHECK_EQ_U64(test, docker_with(way_one), 1u);
    CHECK_EQ_U64(test, docker_with(way_two), 1u);
    CHECK(test, hostsim_run_for(&sim_host, LONG_AGENT_MS) == HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, row_of(second).phase, RUN_PHASE_READY);
    runs_line = NULL;
    login_removed();
}

enum { FOUR = 4, FIRST_OF_FOUR = 700, SHORT_AGENT_MS = 3000, THIRD_AGENT_MS = 40000, KEPT_AGENT_MS = 300000, KILLED = 9 };

static const char *const four_ways[FOUR] = {
    "--volume=/srv/factory/out/1/box:/run/factory/out:ro", "--volume=/srv/factory/out/2/box:/run/factory/out:ro",
    "--volume=/srv/factory/out/3/box:/run/factory/out:ro", "--volume=/srv/factory/out/4/box:/run/factory/out:ro"};

static bool four_watched(void) {
    simproc_program box = tools[TOOL_AGENT];
    box.end_ms = KEPT_AGENT_MS;
    procs_world.programs[TOOL_AGENT].word = four_ways[0];
    procs_world.programs[TOOL_AGENT].end_ms = KEPT_AGENT_MS;
    for (uint32_t index = 1; index < FOUR; index++) {
        box.word = four_ways[index];
        if (!simproc_program_add(&procs_world, &box)) return false;
    }
    return true;
}

static uint64_t four_runs[FOUR];

static uint8_t phase_of(uint64_t run_id) {
    return row_of(run_id).phase;
}

static uint8_t place_of(uint64_t run_id) {
    return row_of(run_id).place;
}

static uint64_t newest(void) {
    return newest_row().run_id;
}

static bool all_run_but(uint32_t but) {
    for (uint32_t index = 0; index < FOUR; index++) {
        if (index != but && phase_of(four_runs[index]) != RUN_PHASE_RUNNING) return false;
    }
    return true;
}

static bool asked_for(uint32_t number) {
    return taken("\"start\",\"issue\":", FIRST_OF_FOUR + number);
}

static void four_started(ctest_t *test) {
    for (uint32_t index = 0; index < FOUR; index++) {
        CHECK(test, asked_for(index));
        four_runs[index] = newest();
        CHECK_EQ_U64(test, place_of(four_runs[index]), index == 0u ? 0u : index + 1u);
        CHECK_EQ_U64(test, docker_with(four_ways[index]), 1u);
    }
    CHECK(test, all_run_but(FOUR));
}

static void third_box(uint32_t end, int32_t code, uint32_t end_ms) {
    simproc_program *box = &procs_world.programs[TOOLS + 1];
    box->end = end;
    box->code = code;
    box->end_ms = end_ms;
}

static void fifth_waits(ctest_t *test) {
    CHECK(test, asked_for(FOUR) && newest() == four_runs[FOUR - 1]);
    CHECK(test, core_str_find(hostsim_body_of(&sim_host, last_client), core_str_from_cstr("and no more runs start at once")) != CORE_NPOS);
    CHECK(test, hostsim_run_for(&sim_host, LONG_AGENT_MS) == HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, row_of(four_runs[2]).outcome, RUN_AGENT_CRASHED);
    CHECK(test, phase_of(four_runs[2]) >= RUN_PHASE_READY && all_run_but(2u));
}

static void fifth_starts(ctest_t *test) {
    CHECK(test, asked_for(FOUR) && newest() != four_runs[FOUR - 1]);
    CHECK_EQ_U64(test, place_of(newest()), 3u);
    CHECK_EQ_U64(test, docker_with(four_ways[2]), 2u);
    CHECK_EQ_U64(test, docker_with(four_ways[0]) + docker_with(four_ways[1]) + docker_with(four_ways[3]), 3u);
    CHECK(test, all_run_but(2u));
}

static bool replays(void) {
    static evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK && hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static void t_four_runs_work_and_a_fifth_waits_for_a_place(ctest_t *test) {
    CHECK(test, login_made(0600));
    runs_line = "4";
    CHECK(test, starts_with("agy") && hostsim_run_for(&sim_host, RUN_MS) == HOSTSIM_RUNNING && four_watched());
    third_box(SIMPROC_DIES, KILLED, THIRD_AGENT_MS);
    four_started(test);
    fifth_waits(test);
    third_box(SIMPROC_EXITS, 0, SHORT_AGENT_MS);
    fifth_starts(test);
    CHECK(test, replays());
    runs_line = NULL;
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
            {"four_runs_work_and_a_fifth_waits_for_a_place", t_four_runs_work_and_a_fifth_waits_for_a_place},
            {"two_runs_with_agy_each_see_their_own_way_out", t_two_runs_with_agy_each_see_their_own_way_out},
            {"a_run_with_agy_reaches_its_pull_request", t_a_run_with_agy_reaches_its_pull_request},
            {"a_login_that_opens_up_ends_the_next_start", t_a_login_that_opens_up_ends_the_next_start},
            {"another_scan_ends_the_start", t_another_scan_ends_the_start},
            {"a_wrong_engine_stops_the_start_by_name", t_a_wrong_engine_stops_the_start_by_name})
