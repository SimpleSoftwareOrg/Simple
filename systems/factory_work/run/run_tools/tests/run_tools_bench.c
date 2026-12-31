#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/view/rows/rows.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

enum { BENCH_AREA = 524288, BENCH_JOURNAL = 4194304, BENCH_SCRATCH = 1048576, BENCH_MODULES = 8, BENCH_SAID = 32768 };

static const int64_t bench_t0 = 1700000000000000;
static const uint64_t bench_conn_base = 0x1122334455667700;
static evtest_kit bench_kit;
static run_ledger_state bench_ledger;
static run_issues_state bench_list;
static run_keep_state bench_table;
static run_output_state bench_index;
static run_screen_state bench_view;
static run_tools_state bench_tools;
static run_disk_state bench_disk;
static int64_t bench_now;
static uint64_t bench_starts;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];
static _Alignas(8) unsigned char bench_sent[CALL_REQUEST_BYTES + RUN_TOOLS_BENCH_ARGS_MAX];
static _Alignas(8) unsigned char bench_ready[RUN_PATCH_READY_BYTES + RUN_PATCH_ROWS_MAX];
static char bench_text[BENCH_SAID];

static project_book bench_known;
static project_book bench_projects_now;

static void bench_keeps_the_book(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_fold bench_projects_folds[] = {
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry, .fold = bench_keeps_the_book}};

static const ev_selector bench_projects[] = {
    {.name = "factory.projects", .bytes = sizeof(project_book), .folds = bench_projects_folds, .fold_count = 1}};

static const ev_module bench_projects_module = {
    .name = "factory.projects", .selectors = bench_projects, .selector_count = 1, .state_bytes = sizeof(project_book)};

static const ev_instance bench_shared[] = {
    {.module = &bench_projects_module, .state = &bench_known, .state_bytes = sizeof bench_known}};

static const ev_instance bench_instances[BENCH_MODULES] = {
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_issues_module, .state = &bench_list, .state_bytes = sizeof bench_list},
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_output_module, .state = &bench_index, .state_bytes = sizeof bench_index},
    {.module = &run_screen_module, .state = &bench_view, .state_bytes = sizeof bench_view},
    {.module = &run_tools_module, .state = &bench_tools, .state_bytes = sizeof bench_tools},
    {.module = &run_disk_module, .state = &bench_disk, .state_bytes = sizeof bench_disk},
    {.module = &run_order_module},
};

static const ev_subsystem bench_alone = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = BENCH_MODULES - 1};

static const ev_subsystem bench_whole = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = BENCH_MODULES};

static const ev_subsystem bench_with_disk = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = BENCH_MODULES};

static const ev_kind_ref bench_inputs[] = {
    {RUN_CALL_ASKED, &call_asked_entry},
    {RUN_ANSWERED, &run_answered_entry},
    {RUN_BRIEF_FAILED, &run_brief_failed_entry},
    {RUN_PATCH_READY, &run_patch_ready_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_OUTPUT_WINDOW, &run_output_window_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_LOST, &run_lost_entry},
};

static const char *bench_blob;

static core_str_t bench_words;
static const char *bench_report;

static bool is_filled(const unsigned char *hash, uint8_t fill) {
    unsigned char want[PROC_HASH_BYTES];
    memset(want, fill, sizeof want);
    return memcmp(want, hash, sizeof want) == 0;
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    core_str_t found = {NULL, 0};
    (void)context;
    if (is_filled(hash, RUN_TOOLS_BENCH_FILL) && bench_blob != NULL) found = core_str_from_cstr(bench_blob);
    if (is_filled(hash, RUN_TOOLS_BENCH_WORDS)) found = bench_words;
    if (is_filled(hash, RUN_TOOLS_BENCH_REPORT) && bench_report != NULL) found = core_str_from_cstr(bench_report);
    *bytes = testfit_u32(found.len);
    return (const unsigned char *)found.ptr;
}

void run_tools_bench_said_blobs(core_str_t words, const char *report) {
    bench_words = words;
    bench_report = report;
}

void run_tools_bench_blob(const char *text) {
    bench_blob = text;
}

static void clear_states(void) {
    memset(&bench_ledger, 0, sizeof bench_ledger);
    memset(&bench_list, 0, sizeof bench_list);
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_index, 0, sizeof bench_index);
    memset(&bench_view, 0, sizeof bench_view);
    memset(&bench_tools, 0, sizeof bench_tools);
    memset(&bench_disk, 0, sizeof bench_disk);
    memset(&bench_known, 0, sizeof bench_known);
    bench_now = bench_t0;
    bench_starts = 1;
}

static bool open_with_system(const ev_subsystem *subsystem) {
    evtest_config config = {.system_name = "factory", .subsystem = subsystem,
                            .module = "run.tools", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch, .system_number = 1,
                            .shared = bench_shared, .shared_count = 1};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_AREA, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    clear_states();
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

bool run_tools_bench_open(bool with_order) {
    return open_with_system(with_order ? &bench_whole : &bench_alone);
}

bool run_tools_bench_open_disk(void) {
    return open_with_system(&bench_with_disk);
}

int64_t run_tools_bench_now(void) {
    return bench_now;
}

uint64_t run_tools_bench_seq(void) {
    return evtest_next_seq(&bench_kit.bench);
}

uint64_t run_tools_bench_conn(uint32_t which) {
    return bench_conn_base + which;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc run_tools_bench_end(uint16_t kind, uint64_t run_id) {
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_AGAIN};
    run_lost lost = {.task_id = 1u, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = RUN_LOST_RESTARTED};
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    return kind == RUN_LOST ? bench_step(kind, &lost, sizeof lost) : EVTEST_ARG;
}

evtest_rc run_tools_bench_call_as(uint8_t caller, uint16_t tool, uint32_t which, core_str_t args) {
    call_request call = {.ticket = {.conn = run_tools_bench_conn(which), .person = 1, .tool = tool, .caller = caller},
                         .starts = 1, .address = {.system = 1, .slot = RUN_SCOPE}, .args_bytes = testfit_u32(args.len)};
    if (args.len > RUN_TOOLS_BENCH_ARGS_MAX) return EVTEST_ARG;
    memcpy(bench_sent, &call, sizeof call);
    if (args.len > 0u) memcpy(bench_sent + sizeof call, args.ptr, args.len);
    return bench_step(RUN_CALL_ASKED, bench_sent, CALL_REQUEST_BYTES + call.args_bytes);
}

evtest_rc run_tools_bench_call_bytes(uint16_t tool, uint32_t which, core_str_t args) {
    return run_tools_bench_call_as(CALL_CALLER_PERSON, tool, which, args);
}

evtest_rc run_tools_bench_call(uint16_t tool, uint32_t which, const char *args) {
    return run_tools_bench_call_bytes(tool, which, core_str_from_cstr(args));
}

evtest_rc run_tools_bench_answer(const run_answered *answer) {
    return bench_step(RUN_ANSWERED, answer, sizeof *answer);
}

evtest_rc run_tools_bench_brief_failed(uint64_t run_id, uint8_t reason) {
    run_brief_failed failed = {.run_id = run_id, .step = 1u, .reason = reason};
    return bench_step(RUN_BRIEF_FAILED, &failed, sizeof failed);
}

evtest_rc run_tools_bench_patch(uint64_t run_id, const char *rows) {
    run_patch_ready ready = {.run_id = run_id, .bytes = 1u, .files = 1u, .rows_bytes = testfit_u32(strlen(rows))};
    if (ready.rows_bytes > RUN_PATCH_ROWS_MAX) return EVTEST_ARG;
    memcpy(bench_ready, &ready, sizeof ready);
    memcpy(bench_ready + sizeof ready, rows, ready.rows_bytes);
    return bench_step(RUN_PATCH_READY, bench_ready, RUN_PATCH_READY_BYTES + ready.rows_bytes);
}

evtest_rc run_tools_bench_stored(uint64_t run_id, uint8_t stream, uint8_t fill) {
    proc_output_stored stored = {.run_id = run_id, .length = 1u, .stream = stream};
    memset(stored.hash, fill, sizeof stored.hash);
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc run_tools_bench_window(uint64_t run_id, uint8_t stream, const char *lines) {
    run_output_window window = {.run_id = run_id, .total = 1u, .count = 1u, .text_bytes = testfit_u32(strlen(lines)),
                                .stream = stream};
    if (window.text_bytes > RUN_PATCH_ROWS_MAX) return EVTEST_ARG;
    memcpy(bench_ready, &window, sizeof window);
    memcpy(bench_ready + sizeof window, lines, window.text_bytes);
    return bench_step(RUN_OUTPUT_WINDOW, bench_ready, RUN_OUTPUT_WINDOW_BYTES + window.text_bytes);
}

evtest_rc run_tools_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

evtest_rc run_tools_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

bool run_tools_bench_rows(const run_ledger_book *book) {
    return evtest_kit_preset(&bench_kit, "run.ledger", book, sizeof *book) == EVTEST_OK;
}

bool run_tools_bench_project(uint32_t project, const char *name, const char *repository) {
    project_row *row = &bench_projects_now.rows[0];
    memset(&bench_projects_now, 0, sizeof bench_projects_now);
    bench_projects_now.count = 1;
    row->facts = (project_set){.project = project, .state = PROJECT_OPEN, .name_bytes = testfit_u16(strlen(name)),
                               .repository_bytes = testfit_u16(strlen(repository))};
    memcpy(row->name, name, row->facts.name_bytes);
    memcpy(row->repository, repository, row->facts.repository_bytes);
    return evtest_kit_preset(&bench_kit, "factory.projects", &bench_projects_now, sizeof bench_projects_now) == EVTEST_OK;
}

bool run_tools_bench_issues(const run_issues_book *book) {
    return evtest_kit_preset(&bench_kit, "run.issues", book, sizeof *book) == EVTEST_OK;
}

bool run_tools_bench_lists(const run_lists_table *table) {
    return evtest_kit_preset(&bench_kit, "run.lists", table, sizeof *table) == EVTEST_OK;
}

bool run_tools_bench_screen(const run_view *screen) {
    return evtest_kit_preset(&bench_kit, "run.screen", screen, sizeof *screen) == EVTEST_OK;
}

bool run_tools_bench_disk(const run_disk_state *disk) {
    return evtest_kit_preset(&bench_kit, "run.disk", disk, sizeof *disk) == EVTEST_OK;
}

uint32_t run_tools_bench_outputs(void) {
    return evtest_output_count(&bench_kit.bench);
}

static bool find_output(uint16_t kind, ev_head *head, const unsigned char **payload) {
    for (uint32_t index = 0; index < run_tools_bench_outputs(); index++) {
        if (evtest_output(&bench_kit.bench, index, head, payload) && head->kind == kind) return true;
    }
    return false;
}

uint32_t run_tools_bench_count(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < run_tools_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) count++;
    }
    return count;
}

bool run_tools_bench_asked(run_asked *asked) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!find_output(RUN_ASKED, &head, &payload) || head.len != sizeof *asked) return false;
    memcpy(asked, payload, sizeof *asked);
    return true;
}

bool run_tools_bench_started(run_start_asked *start) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!find_output(RUN_START_ASKED, &head, &payload) || head.len != sizeof *start) return false;
    memcpy(start, payload, sizeof *start);
    return true;
}

bool run_tools_bench_named(run_project_asked *asked) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!find_output(RUN_PROJECT_ASKED, &head, &payload) || head.len != sizeof *asked) return false;
    memcpy(asked, payload, sizeof *asked);
    return true;
}

bool run_tools_bench_again(run_again_asked *asked, core_str_t *note) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!find_output(RUN_AGAIN_ASKED, &head, &payload) || head.len < sizeof *asked) return false;
    memcpy(asked, payload, sizeof *asked);
    *note = (core_str_t){.ptr = (const char *)payload + sizeof *asked, .len = head.len - sizeof *asked};
    return true;
}

bool run_tools_bench_shown(run_show_read *event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!find_output(RUN_SHOW_READ, &head, &payload) || head.len != sizeof *event) return false;
    memcpy(event, payload, sizeof *event);
    return true;
}

bool run_tools_bench_words(run_said_read *event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!find_output(RUN_SAID_READ, &head, &payload) || head.len != sizeof *event) return false;
    memcpy(event, payload, sizeof *event);
    return true;
}

bool run_tools_bench_said(uint32_t which, uint8_t is_error, core_str_t *said) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    core_buf_t text;
    if (!find_output(RUN_CALL_REPLY, &head, &payload) || head.len < sizeof fixed) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != run_tools_bench_conn(which) || fixed.is_error != is_error || fixed.overflow != 0u) return false;
    if (!core_buf_init(&text, bench_text, sizeof bench_text)) return false;
    if (rows_render(payload + sizeof fixed, head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return false;
    *said = core_buf_str(&text);
    return true;
}

bool run_tools_bench_says(uint32_t which, uint8_t is_error, const char *text) {
    core_str_t said = {.ptr = NULL, .len = 0};
    return run_tools_bench_said(which, is_error, &said) && core_str_eq(said, core_str_from_cstr(text));
}

const run_tools_waits *run_tools_bench_waits(void) {
    return &bench_tools.waits;
}
