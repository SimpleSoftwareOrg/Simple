#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_procs.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/ui_tap.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/said/said.h"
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
    LINE_BYTES = 512,
    PRESSES = 2,
    DRAWN_MS = 500,
    QUIET_MS = 600000,
    OPEN_MS = 1200000,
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
static const simproc_chunk agent_chunks[] = {{.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u, .stream = SIM_STDERR},
                                             {.at_ms = TOOL_MS, .bytes = LINES, .len = sizeof LINES - 1u, .stream = SIM_STDOUT}};
static const simproc_chunk view_chunk = {.at_ms = TOOL_MS, .bytes = ISSUE, .len = sizeof ISSUE - 1u, .stream = SIM_STDOUT};
static const simproc_chunk find_chunk = {.at_ms = TOOL_MS, .bytes = NO_PULL, .len = sizeof NO_PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk make_chunk = {.at_ms = TOOL_MS, .bytes = PULL, .len = sizeof PULL - 1u, .stream = SIM_STDOUT};
static const simproc_chunk checks_chunk = {.at_ms = TOOL_MS, .bytes = CHECKS, .len = sizeof CHECKS - 1u, .stream = SIM_STDOUT};
static const simproc_chunk commit_chunk = {.at_ms = TOOL_MS, .bytes = COMMIT, .len = sizeof COMMIT - 1u, .stream = SIM_STDOUT};
static const simproc_chunk size_chunk = {.at_ms = TOOL_MS, .bytes = SIZE, .len = sizeof SIZE - 1u, .stream = SIM_STDOUT};

static char words_room[WORD_BYTES];
static simproc_chunk words_chunk = {.at_ms = TOOL_MS, .bytes = words_room, .stream = SIM_STDOUT};

static const simproc_program tools[] = {
    {.path = "/usr/bin/factory-said", .chunks = &words_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "--name=factory-harvest-", .chunks = harvest_chunks, .chunk_count = 2, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .word = "rm", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/docker", .chunks = agent_chunks, .chunk_count = 2, .end_ms = AGENT_END_MS},
    {.path = "/usr/bin/gh", .word = "state,statusCheckRollup", .chunks = &checks_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "number=", .chunks = &view_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "GET", .chunks = &find_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/gh", .word = "POST", .chunks = &make_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "ls-remote", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "diff-tree", .chunks = &patch_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "push", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .word = "--cached", .chunks = &patch_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/git", .chunks = &commit_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/du", .chunks = &size_chunk, .chunk_count = 1, .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/install", .end_ms = TOOL_END_MS},
    {.path = "/usr/bin/factory-scan", .end_ms = TOOL_END_MS}};

typedef struct seen_words {
    uint32_t first;
    uint32_t second;
    char last_of_first[WORD_BYTES];
} seen_words;

static const char ACTION[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"";
static const char ACTION_FROM[] = "\",\"surfaceId\":\"run\",\"sourceComponentId\":\"root\",\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static pproc_sys_t seeing;
static seen_words seen;
static char call_rooms[2][CALL_BYTES];
static ui_tap tap;
static run_ledger_row sent_first;
static char press_rooms[PRESSES][LINE_BYTES];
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

static void seeing_close(void *ctx, int64_t descriptor) { (void)ctx; (void)descriptor; }
static const procd_dirs_ops seeing_dirs = {.open_dir = seeing_open, .close_dir = seeing_close};
static const procd_scan_ops seeing_scan = {simproc_scan};

static void put_words(void) {
    static const char message[] = "Done. It is said now, twice. Nothing else changed.";
    const said_facts facts = {.mark = said_facts_mark, .message_bytes = sizeof message - 1u, .message_shown = sizeof message - 1u,
                              .message = SAID_MESSAGE, .whole = 1};
    core_buf_t words;
    (void)core_buf_init(&words, words_room, sizeof words_room);
    said_put_facts(&words, &facts, message);
    words_chunk.len = core_buf_len(&words) & UINT32_MAX;
}

static bool use_procs(void) {
    factory_procs_ports ports = {.sys = &seeing, .sys_ctx = &procs_world, .scan = &seeing_scan,
                                 .dirs_ops = &seeing_dirs, .dirs_ctx = NULL};
    seeing = *simproc_table();
    seeing.execve = seeing_execve;
    put_words();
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

static const hostsim_process_ops parent_died_ops = {.ended = parent_died};

static bool start_factory(void) {
    hostsim_config given = {.root = &factory_root_config,
                            .blobs = {.storage = blob_room, .storage_bytes = sizeof blob_room, .data_bytes = BLOB_DATA_BYTES},
                            .process_ended = &parent_died_ops,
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

static bool shown_for(uint64_t millis) {
    const ui_tap_world world = {.host = &sim_host, .twin = &twin};
    return ui_tap_run(&world, &tap, 1, millis);
}

static bool window_opened(void) {
    uint64_t now = hostsim_now(&sim_host);
    ui_tap_open(&tap, hostsim_unix_client_at(&twin, now + TOOL_MS, NULL, 0));
    return hostsim_unix_client_end(&twin, tap.client, now + OPEN_MS) && shown_for(DRAWN_MS);
}

static bool pressed(uint32_t place, const char *name, const char *context) {
    const char *const parts[] = {ACTION, name, ACTION_FROM, context, "}}}\n"};
    core_buf_t line;
    (void)core_buf_init(&line, press_rooms[place], sizeof press_rooms[0]);
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(&line, core_str_from_cstr(parts[index]));
    tap.len = 0;
    return !core_buf_overflow(&line) &&
           hostsim_unix_client_more(&twin, tap.client, hostsim_now(&sim_host) + TOOL_MS,
                                    (hostsim_unix_span){press_rooms[place], core_buf_len(&line) & UINT32_MAX});
}

static void put_run(core_buf_t *context, const char *name, uint64_t run_id) {
    static char words[WORD_BYTES];
    (void)core_buf_init(context, words, sizeof words);
    core_buf_put_str(context, core_str_from_cstr(name));
    core_buf_put_u64(context, run_id);
}

static bool entry_pressed(uint64_t run_id) {
    core_buf_t context;
    put_run(&context, "\"row\":", run_id);
    return pressed(0, "foryou.open", core_buf_cstr(&context)) && shown_for(DRAWN_MS);
}

static bool sent_back(const run_ledger_row *row) {
    static const char digits[] = "0123456789abcdef";
    core_buf_t context;
    put_run(&context, "\"run\":", row->run_id);
    core_buf_put_str(&context, core_str_from_cstr(",\"patch\":\""));
    for (size_t index = 0; index < sizeof row->patch; index++) {
        core_buf_put_char(&context, digits[row->patch[index] >> 4u]);
        core_buf_put_char(&context, digits[row->patch[index] & 15u]);
    }
    core_buf_put_str(&context, core_str_from_cstr("\",\"note\":\"say it twice\""));
    return pressed(1, "again", core_buf_cstr(&context));
}

static const char *const both[] = {"\"says\":\"Done. It is said now, twice.\"", "\"note\":\"Clock, ", "\"note\":\"Kettle, ", "Waiting for your answer (2)"};

static bool two_wait(void) {
    if (!start_factory() || !begun(ASK_FIRST, "started for issue 12", RUN_MS)) return false;
    if (!begun(ASK_SECOND, "started for issue 12 of project 2 (someone/kettle)", RUN_MS)) return false;
    sent_first = *newest();
    return window_opened() && ui_tap_follows(&tap, both, sizeof both / sizeof both[0]);
}

static void t_both_projects_wait_on_the_first_page_and_one_goes_back(ctest_t *test) {
    static const char *const opened[] = {"\"path\":\"/patch\"", "\"component\":\"Card\",\"child\":\"run_page\""};
    static const char *const working[] = {"/agentsC/rows", "Waiting for your answer (1)", "At work now (1)"};
    CHECK(test, two_wait());
    CHECK(test, entry_pressed(sent_first.run_id));
    CHECK(test, ui_tap_follows(&tap, opened, sizeof opened / sizeof opened[0]));
    CHECK(test, sent_back(&sent_first));
    CHECK(test, shown_for(AT_WORK_MS));
    CHECK_EQ_U64(test, newest()->parent, sent_first.run_id);
    CHECK_EQ_U64(test, newest()->project, 2);
    CHECK(test, ui_tap_follows(&tap, working, sizeof working / sizeof working[0]));
    CHECK(test, shown_for(RUN_MS));
    CHECK_EQ_U64(test, newest()->phase, RUN_PHASE_READY);
    CHECK(test, ui_tap_follows(&tap, &both[3], 1));
}

static bool count_one(void *context, const rawfile_record *record) {
    if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) (*(uint64_t *)context)++;
    return true;
}

static uint64_t stored_after_quiet(bool with_window) {
    uint64_t count = 0;
    if (!two_wait()) return 0;
    if (!with_window && !hostsim_unix_client_end(&twin, tap.client, hostsim_now(&sim_host) + TOOL_MS)) return 0;
    if (with_window ? !shown_for(QUIET_MS) : !ran(QUIET_MS)) return 0;
    if (hostsim_stop(&sim_host) != ROOT_EXIT_OK || hostsim_records(&sim_host, count_one, &count) != RAWFILE_OK) return 0;
    return count;
}

static void t_an_open_window_stores_nothing_in_quiet_minutes(ctest_t *test) {
    uint64_t without = stored_after_quiet(false);
    CHECK(test, without > 0);
    CHECK(test, stored_after_quiet(true) <= without);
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
            {"an_open_window_stores_nothing_in_quiet_minutes", t_an_open_window_stores_nothing_in_quiet_minutes},
            {"both_projects_wait_on_the_first_page_and_one_goes_back", t_both_projects_wait_on_the_first_page_and_one_goes_back},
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
