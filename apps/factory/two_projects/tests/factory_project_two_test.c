#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_procs.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simproc/simproc.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    TWIN_DIR = 3,
    TWIN_SEED = 7,
    SIM_STDOUT = 0,
    SIM_STDERR = 1,
    TOOL_MS = 10,
    TOOL_END_MS = 20,
    AGENT_END_MS = 3000,
    AT_WORK_MS = 1000,
    PUBLISH_MS = 25,
    RUN_MS = 15000,
    PULL_MS = 90000,
    FILE_MODE = 0600,
    CALL_BYTES = 512,
    WORD_BYTES = 256,
    BLOB_DATA_BYTES = 67108864,
    BLOB_ROOM_BYTES = BLOB_DATA_BYTES + HOSTSIM_STORAGE_SLACK
};

static const char CALL_HEAD[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":";
static const char CALL_END[] = "}}}";
static const char ASK_SECOND[] = "\"start\",\"issue\":12,\"project\":2";
static const char ASK_FIRST[] = "\"start\",\"issue\":12";
static const char ASK_ONE[] = "\"start\",\"issue\":12,\"project\":1";
static const char ASK_NAMED[] = "\"start\",\"issue\":12,\"project\":\"Kettle\"";
static const char ASK_NOBODY[] = "\"start\",\"issue\":12,\"project\":\"Spoon\"";
static const char HOLD[] = "\"hold\",\"project\":\"Kettle\",\"reason\":\"descale it first\"";
static const char OPEN[] = "\"open\",\"project\":\"Kettle\"";
static const char RETRY[] = "\"retry\",\"run\":";
static const char PUBLISH[] = "\"publish\",\"run\":";

static const char PROJECTS[] =
    "project=1\nname=Clock\nrepository=someone/clock\nbranch=main\nlabel=factory\nchecks=brief.md\nstarts=nobody\n"
    "release=none\nimage=clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
    "project=2\nname=Kettle\nrepository=someone/kettle\nbranch=main\nlabel=ready\nchecks=brief.md\nstarts=nobody\n"
    "gate_repository=someone/gate\ngate_branch=main\n"
    "release=none\nimage=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";

static const char ISSUE[] = "{\"author_association\":\"MEMBER\",\"pull_request\":false,"
                            "\"body\":\"Say it.\\n\\n## Done when\\n\\n- it is said\\n\",\"labels\":[{\"name\":\"docs\"}],"
                            "\"title\":\"Say it\"}\n";
static const char COMMIT[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char SIZE[] = "4096\t.\n";
static const char NO_PULL[] = "0\n";
static const char PULL[] = "812\n";
static const char CHECKS[] = "OPEN 31 28 3 CONFLICTING\n";
static const char LINES[] = "working\n";
static const char PATCH[] = "diff --git a/README.md b/README.md\n"
                            "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
                            "--- a/README.md\n+++ b/README.md\n@@ -1 +1,2 @@\n one\n+two\n";
static const char REPORT[] = "{\"checks\":[],\"done_when\":[{\"item\":\"it is said\",\"answer\":\"met\",\"note\":\"\"}]}\n";

static const simproc_chunk patch_chunk = {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT};
static const simproc_chunk harvest_chunks[] = {
    {.at_ms = TOOL_MS, .bytes = PATCH, .len = sizeof PATCH - 1u, .stream = SIM_STDOUT},
    {.at_ms = TOOL_MS, .bytes = REPORT, .len = sizeof REPORT - 1u, .stream = SIM_STDERR}};
static const simproc_chunk agent_chunk = {.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u, .stream = SIM_STDERR};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk checks_chunk = {.at_ms = TOOL_MS, .bytes = CHECKS, .len = sizeof CHECKS - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static const simproc_program tools[] = {
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = harvest_chunks, .chunk_count = 2, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = &agent_chunk, .chunk_count = 1, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "state,statusCheckRollup", .chunks = &checks_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "GET", .chunks = &find_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "POST", .chunks = &make_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "ls-remote", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &patch_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "push", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end_ms = TOOL_END_MS}};

typedef struct seen_words {
    uint32_t first;
    uint32_t second;
    char last_of_first[WORD_BYTES];
} seen_words;

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static pproc_sys_t seeing;
static seen_words seen;
static char call_rooms[2][CALL_BYTES];
static _Alignas(16) unsigned char blob_room[BLOB_ROOM_BYTES];

static void parent_died(void *context) {
    simproc_parent_died(context);
}

static void see_second(void) {
    seen.second++;
}

static void see_first(const char *word) {
    size_t length = strlen(word);
    seen.first++;
    if (length >= WORD_BYTES) length = WORD_BYTES - 1u;
    memcpy(seen.last_of_first, word, length);
    seen.last_of_first[length] = 0;
}

static void see_mirror(const char *word, const char *after) {
    if (strncmp(after, "-p2", 3) == 0) see_second();
    else see_first(word);
}

static void see(const char *word) {
    static const char mirror[] = "mirror";
    const char *place = strstr(word, mirror);
    if (place != NULL) see_mirror(word, place + sizeof mirror - 1u);
    if (strstr(word, "clock") != NULL) see_first(word);
    if (strstr(word, "kettle") != NULL) see_second();
}

static bool reads_the_open_issues(char *const argv[]) {
    return argv[1] != NULL && argv[2] != NULL && strcmp(argv[1], "issue") == 0 && strcmp(argv[2], "list") == 0;
}

static int64_t seeing_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    for (uint32_t index = 0; argv[index] != NULL && !reads_the_open_issues(argv); index++) see(argv[index]);
    return simproc_sys_execve(ctx, path, argv, envp);
}

static int64_t seeing_open(void *ctx, const char *handle, size_t len) {
    char folder[WORD_BYTES] = {0};
    (void)ctx;
    if (len >= sizeof folder) return -1;
    memcpy(folder, handle, len);
    see(folder);
    return TWIN_DIR;
}

static void seeing_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    (void)descriptor;
}

static bool use_procs(void) {
    factory_procs_ports ports = {.sys = &seeing, .sys_ctx = &procs_world, .scan = simproc_scan,
                                 .dirs = {.open_dir = seeing_open, .close_dir = seeing_close, .ctx = NULL}};
    seeing = *simproc_table();
    seeing.execve = seeing_execve;
    if (!simproc_init(&procs_world, simclock_port(&sim_host.clock), TWIN_SEED)) return false;
    factory_procs_use(&ports);
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        if (!simproc_program_add(&procs_world, &tools[index])) return false;
    }
    return true;
}

static bool ran(uint32_t span_ms) {
    return hostsim_run_for(&sim_host, span_ms) == HOSTSIM_RUNNING;
}

static bool start_factory(void) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = parent_died,
                            .process_context = &procs_world};
    ports_kfs_t files;
    memset(&seen, 0, sizeof seen);
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    files = hostsim_files(&sim_host, ROOT_PLACE_DATA);
    if (files.ops->replace(files.ctx, core_str_from_cstr(projects_file), PROJECTS, sizeof PROJECTS - 1u, FILE_MODE) != PORTS_KFS_OK) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    return use_procs() && hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING && ran(RUN_MS);
}

static bool restarted(void) {
    hostsim_crash(&sim_host);
    hostsim_unix_crash(&twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING && ran(RUN_MS);
}

static uint32_t posted(const char *arguments, uint32_t place) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    core_buf_t call;
    (void)core_buf_init(&call, call_rooms[place], sizeof call_rooms[0]);
    core_buf_put_str(&call, core_str_from_cstr(CALL_HEAD));
    core_buf_put_str(&call, core_str_from_cstr(arguments));
    core_buf_put_str(&call, core_str_from_cstr(CALL_END));
    request.body = core_buf_str(&call);
    return hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
}

static bool heard(uint32_t client, const char *text) {
    return client != 0 && core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(text)) != CORE_NPOS;
}

static bool answered(const char *arguments, const char *text) {
    uint32_t client = posted(arguments, 0);
    return hostsim_settle(&sim_host) == HOSTSIM_RUNNING && heard(client, text);
}

static bool begun(const char *arguments, const char *text, uint32_t span_ms) {
    return answered(arguments, text) && ran(span_ms);
}

static const run_ledger_row *newest(void) {
    static const run_ledger_row none;
    uint32_t bytes = 0;
    const run_ledger_row *row = run_ledger_newest(hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes));
    return row == NULL ? &none : row;
}

static bool ordered(const char *verb, uint32_t span_ms) {
    char words[WORD_BYTES];
    core_buf_t asked;
    (void)core_buf_init(&asked, words, sizeof words);
    core_buf_put_str(&asked, core_str_from_cstr(verb));
    core_buf_put_u64(&asked, newest()->run_id);
    return answered(core_buf_cstr(&asked), "\"isError\":false") && ran(span_ms);
}

static void t_a_run_of_project_two_touches_only_project_two(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, begun(ASK_SECOND, "started for issue 12 of project 2 (someone/kettle)", RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, answered("\"runs\"", "issue 12 of project 2 (someone/kettle), ready"));
    CHECK(test, restarted());
    CHECK(test, ordered(PUBLISH, RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_PUBLISHED);
    CHECK(test, restarted() && ran(PULL_MS));
    CHECK_EQ_U64(test, newest()->total, 31);
    CHECK_EQ_STR(test, seen.last_of_first, "");
    CHECK_EQ_U64(test, seen.first, 0);
    CHECK(test, seen.second >= 12u);
}

static void t_a_run_without_a_project_touches_only_project_one(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, begun(ASK_FIRST, "started for issue 12", RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, ordered(PUBLISH, RUN_MS + PULL_MS));
    CHECK_EQ_U64(test, newest()->total, 31);
    CHECK_EQ_U64(test, seen.second, 0);
    CHECK(test, seen.first >= 12u);
}

static void t_a_restart_in_the_middle_of_a_step_stays_with_project_two(ctest_t *test) {
    uint64_t first;
    CHECK(test, start_factory());
    CHECK(test, begun(ASK_SECOND, "started for issue 12 of project 2 (someone/kettle)", AT_WORK_MS));
    first = newest()->run_id;
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_RUNNING);
    CHECK(test, restarted());
    CHECK(test, ordered(RETRY, RUN_MS));
    CHECK(test, newest()->run_id > first);
    CHECK_EQ_U64(test, newest()->project, 2);
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, ordered(PUBLISH, PUBLISH_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_PUBLISHING);
    CHECK(test, restarted());
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, ordered(PUBLISH, RUN_MS + PULL_MS));
    CHECK_EQ_U64(test, newest()->total, 31);
    CHECK_EQ_STR(test, seen.last_of_first, "");
    CHECK_EQ_U64(test, seen.first, 0);
}

static void t_a_run_that_names_project_one_touches_only_project_one(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, begun(ASK_ONE, "started for issue 12", RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, seen.second, 0);
    CHECK(test, seen.first > 0u);
}

static void t_a_held_project_starts_nothing_until_it_is_opened(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, answered(HOLD, "project Kettle (2) is held"));
    CHECK(test, begun(ASK_NAMED, "held or closed", AT_WORK_MS));
    CHECK(test, restarted());
    CHECK(test, begun(ASK_SECOND, "held or closed", AT_WORK_MS));
    CHECK_EQ_U64(test, newest()->run_id, 0);
    CHECK_EQ_U64(test, seen.second, 0);
    CHECK(test, answered(OPEN, "project Kettle (2) is no longer held"));
    CHECK(test, begun(ASK_NAMED, "started for issue 12 of project 2 (someone/kettle)", RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, seen.first, 0);
}

static void t_the_other_project_goes_on_while_one_is_held(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, answered(HOLD, "project Kettle (2) is held"));
    CHECK(test, begun(ASK_FIRST, "started for issue 12", RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, answered(ASK_NOBODY, "there is no such project; the projects are: Clock (1), Kettle (2)"));
}

static void t_a_hold_lets_the_run_at_work_end_and_be_published(ctest_t *test) {
    CHECK(test, start_factory());
    CHECK(test, begun(ASK_SECOND, "started for issue 12 of project 2 (someone/kettle)", AT_WORK_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_RUNNING);
    CHECK(test, answered(HOLD, "project Kettle (2) is held") && ran(RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, ordered(PUBLISH, RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_PUBLISHED);
}

static void t_a_start_right_behind_a_hold_is_refused(ctest_t *test) {
    uint32_t clients[2];
    CHECK(test, start_factory());
    clients[0] = posted(HOLD, 0);
    clients[1] = posted(ASK_SECOND, 1);
    CHECK(test, hostsim_settle(&sim_host) == HOSTSIM_RUNNING && ran(RUN_MS));
    CHECK(test, heard(clients[0], "project Kettle (2) is held") && heard(clients[1], "held or closed"));
    CHECK_EQ_U64(test, newest()->run_id, 0);
}

static void t_a_start_right_before_a_hold_works_to_its_end(ctest_t *test) {
    uint32_t clients[2];
    CHECK(test, start_factory());
    clients[0] = posted(ASK_SECOND, 0);
    clients[1] = posted(HOLD, 1);
    CHECK(test, hostsim_settle(&sim_host) == HOSTSIM_RUNNING && ran(RUN_MS));
    CHECK(test, heard(clients[0], "started for issue 12") && heard(clients[1], "project Kettle (2) is held"));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
}

static void t_a_retry_in_a_held_project_is_refused_after_a_restart(ctest_t *test) {
    uint64_t first;
    CHECK(test, start_factory());
    CHECK(test, begun(ASK_SECOND, "started for issue 12 of project 2 (someone/kettle)", AT_WORK_MS));
    CHECK(test, answered(HOLD, "project Kettle (2) is held") && restarted());
    first = newest()->run_id;
    CHECK(test, first != 0u && begun("\"retry\"", "held or closed", RUN_MS));
    CHECK_EQ_U64(test, newest()->run_id, first);
    CHECK(test, answered(OPEN, "no longer held by a person") && begun("\"retry\"", "started for issue 12", RUN_MS));
    CHECK(test, newest()->run_id > first);
    CHECK_EQ_U64(test, newest()->project, 2);
}

CTEST_SUITE("factory_project_two",
            {"a_hold_lets_the_run_at_work_end_and_be_published", t_a_hold_lets_the_run_at_work_end_and_be_published},
            {"a_start_right_behind_a_hold_is_refused", t_a_start_right_behind_a_hold_is_refused},
            {"a_start_right_before_a_hold_works_to_its_end", t_a_start_right_before_a_hold_works_to_its_end},
            {"a_retry_in_a_held_project_is_refused_after_a_restart", t_a_retry_in_a_held_project_is_refused_after_a_restart},
            {"a_held_project_starts_nothing_until_it_is_opened", t_a_held_project_starts_nothing_until_it_is_opened},
            {"the_other_project_goes_on_while_one_is_held", t_the_other_project_goes_on_while_one_is_held},
            {"a_run_of_project_two_touches_only_project_two", t_a_run_of_project_two_touches_only_project_two},
            {"a_run_without_a_project_touches_only_project_one", t_a_run_without_a_project_touches_only_project_one},
            {"a_run_that_names_project_one_touches_only_project_one", t_a_run_that_names_project_one_touches_only_project_one},
            {"a_restart_in_the_middle_of_a_step_stays_with_project_two",
             t_a_restart_in_the_middle_of_a_step_stays_with_project_two})
