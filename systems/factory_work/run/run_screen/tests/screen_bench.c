#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x44 };

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_ledger_state bench_ledger;
static run_output_state bench_outputs;
static run_issues_state bench_issues;
static run_screen_state bench_screen;
static core_str_t bench_blobs[SCREEN_BENCH_BLOBS];
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[RUN_OUTPUT_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_output_module, .state = &bench_outputs, .state_bytes = sizeof bench_outputs},
    {.module = &run_issues_module, .state = &bench_issues, .state_bytes = sizeof bench_issues},
    {.module = &run_screen_module, .state = &bench_screen, .state_bytes = sizeof bench_screen},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 5};

static const ev_kind_ref bench_inputs[] = {
    {RUN_ANSWERED, &run_answered_entry},
    {RUN_ISSUES_LISTED, &run_issues_listed_entry},
    {RUN_BRIEF_WANTED, &run_brief_wanted_entry},
    {RUN_BRIEF_FAILED, &run_brief_failed_entry},
    {RUN_FOLLOWS, &run_follows_entry},
    {RUN_CLONE_BASED, &run_clone_based_entry},
    {RUN_CLONE_FAILED, &run_clone_failed_entry},
    {RUN_WANTED, &run_wanted_entry},
    {RUN_AGENT_USAGE, &run_agent_usage_entry},
    {RUN_AGENT_ENDED, &run_agent_ended_entry},
    {RUN_PATCH_READY, &run_patch_ready_entry},
    {RUN_PATCH_GUARDED, &run_patch_guarded_entry},
    {RUN_PATCH_FAILED, &run_patch_failed_entry},
    {RUN_PUBLISH_WANTED, &run_publish_wanted_entry},
    {RUN_PUBLISHED, &run_published_entry},
    {RUN_PUBLISH_FAILED, &run_publish_failed_entry},
    {RUN_PULL_SEEN, &run_pull_seen_entry},
    {RUN_DISCARD_WANTED, &run_discard_wanted_entry},
    {RUN_DISCARDED, &run_discarded_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
    {RUN_SHOW_ASKED, &run_show_asked_entry},
    {RUN_ASKED, &run_asked_entry},
    {RUN_AGAIN_ASKED, &run_again_asked_entry},
    {RUN_SHOW_READ, &run_show_read_entry},
    {RUN_SHOW_PART, &run_show_part_entry},
    {RUN_SAID_READY, &run_said_ready_entry},
    {RUN_SAID_READ, &run_said_read_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = run_screen_need(&bench_screen.view, &bench_outputs.index, &bench_ledger.book);
    need = clockwake_least(need, run_screen_age_need(bench_screen.view.now_us, &bench_issues.book));
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .wake_selector = "run.screen", .wake_offset = offsetof(run_view, wake_s),
    .tick_kind = RUN_CLOCK_TICK, .wake_kind = RUN_CLOCK_WAKE, .posters = 2};

static void bench_hash(uint32_t blob, uint8_t *hash) {
    memset(hash, BENCH_FILL, PROC_HASH_BYTES);
    memcpy(hash, &blob, sizeof blob);
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    uint8_t want[PROC_HASH_BYTES];
    (void)context;
    *bytes = 0;
    for (uint32_t blob = 0; blob < bench_blob_count; blob++) {
        bench_hash(blob, want);
        if (memcmp(want, hash, sizeof want) != 0) continue;
        *bytes = testfit_u32(bench_blobs[blob].len);
        return (const unsigned char *)bench_blobs[blob].ptr;
    }
    return NULL;
}

static bool bench_ready(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.screen",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of,
                               .need = &bench_need_config};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_ledger, 0, sizeof bench_ledger);
    memset(&bench_outputs, 0, sizeof bench_outputs);
    memset(&bench_issues, 0, sizeof bench_issues);
    memset(&bench_screen, 0, sizeof bench_screen);
    bench_blob_count = 0;
    bench_starts = 1;
    bench_now = bench_t0;
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_now += BENCH_SECOND;
    return evtest_kit_step(&bench_kit, &event);
}

bool screen_bench_open(void) {
    proc_start_refused refused = {.reason = PROC_REFUSED_BAD_CWD};
    if (!bench_ready() || evtest_kit_start(&bench_kit, bench_starts, bench_now) != EVTEST_OK) return false;
    refused.run_id = bench_issues.book.step_id;
    if (bench_step(RUN_PROC_START_REFUSED, &refused, sizeof refused) != EVTEST_OK) return false;
    return screen_bench_tick() == EVTEST_OK && screen_bench_wakes() == 0u;
}

int64_t screen_bench_time(void) {
    return bench_now - BENCH_SECOND;
}

evtest_rc screen_bench_step(uint16_t kind, const void *payload, uint32_t len) {
    return bench_step(kind, payload, len);
}

evtest_rc screen_bench_reply(const run_answered *event) {
    return bench_step(RUN_ANSWERED, event, sizeof *event);
}

evtest_rc screen_bench_listed(void) {
    static const char row[] = "576\tREADME\n";
    run_issues_listed listed = {.count = 1u, .text_bytes = sizeof row - 1u};
    unsigned char payload[sizeof listed + sizeof row - 1u];
    memcpy(payload, &listed, sizeof listed);
    memcpy(payload + sizeof listed, row, sizeof row - 1u);
    return bench_step(RUN_ISSUES_LISTED, payload, sizeof payload);
}

void screen_bench_wait(uint32_t seconds) {
    bench_now += (int64_t)seconds * BENCH_SECOND;
}

const run_issues_book *screen_bench_issues(void) {
    return &bench_issues.book;
}

evtest_rc screen_bench_run(uint64_t run_id) {
    run_answered taken = {.run_id = run_id, .issue = SCREEN_BENCH_ISSUE, .verb = RUN_VERB_START,
                          .source = RUN_SOURCE_SCREEN, .answer = RUN_ANSWER_TAKEN};
    return screen_bench_reply(&taken);
}

evtest_rc screen_bench_begin(uint64_t run_id) {
    run_wanted want = {.run_id = run_id, .task_id = run_id, .wall_limit_ms = SCREEN_BENCH_WALL_MS,
                       .program_bytes = 2, .cwd_bytes = 2};
    unsigned char payload[sizeof want + 4] = {0};
    memcpy(payload, &want, sizeof want);
    memcpy(payload + sizeof want, "a\0b", 4);
    return bench_step(RUN_WANTED, payload, sizeof payload);
}

evtest_rc screen_bench_started(uint64_t run_id) {
    proc_started started = {.starts = bench_table.starts, .run_id = run_id, .request_seq = 1u};
    return bench_step(RUN_PROC_STARTED, &started, sizeof started);
}

evtest_rc screen_bench_ended(uint64_t run_id) {
    run_agent_ended ended = {.run_id = run_id, .task_id = run_id, .outcome = RUN_AGENT_SUCCESS};
    return bench_step(RUN_AGENT_ENDED, &ended, sizeof ended);
}

evtest_rc screen_bench_ready(uint64_t run_id, const char *rows) {
    static unsigned char payload[sizeof(run_patch_ready) + RUN_PATCH_ROWS_MAX];
    run_patch_ready ready = {.run_id = run_id, .bytes = 1u, .files = 1u, .rows_bytes = testfit_u32(strlen(rows))};
    memcpy(payload, &ready, sizeof ready);
    memcpy(payload + sizeof ready, rows, ready.rows_bytes);
    return bench_step(RUN_PATCH_READY, payload, testfit_u32(sizeof ready + ready.rows_bytes));
}

evtest_rc screen_bench_guarded(uint64_t run_id, uint32_t files, const char *rows) {
    static unsigned char payload[sizeof(run_patch_guarded) + RUN_PATCH_GUARDED_ROWS_MAX];
    run_patch_guarded guarded = {.run_id = run_id, .files = files, .owner_files = files, .unread_files = 1,
                                 .rows_bytes = testfit_u32(strlen(rows))};
    memcpy(payload, &guarded, sizeof guarded);
    memcpy(payload + sizeof guarded, rows, guarded.rows_bytes);
    return bench_step(RUN_PATCH_GUARDED, payload, testfit_u32(sizeof guarded + guarded.rows_bytes));
}

evtest_rc screen_bench_patch(uint64_t run_id, const char *text) {
    run_patch_ready ready = {.run_id = run_id, .bytes = testfit_u32(strlen(text)), .files = 1u};
    if (bench_blob_count >= SCREEN_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = core_str_from_cstr(text);
    bench_hash(bench_blob_count, ready.patch);
    bench_blob_count++;
    return bench_step(RUN_PATCH_READY, &ready, sizeof ready);
}

evtest_rc screen_bench_said(uint64_t run_id, core_str_t text) {
    run_said_ready ready = {.run_id = run_id, .bytes = testfit_u32(text.len), .status = RUN_SAID_WHOLE};
    if (bench_blob_count >= SCREEN_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = text;
    bench_hash(bench_blob_count, ready.hash);
    bench_blob_count++;
    return bench_step(RUN_SAID_READY, &ready, sizeof ready);
}

void screen_bench_tamper(const char *text) {
    if (text == NULL) bench_blob_count--;
    else bench_blobs[bench_blob_count - 1u] = core_str_from_cstr(text);
}

evtest_rc screen_bench_show(uint64_t run_id, uint32_t part, uint8_t what) {
    run_show_asked asked = {.run_id = run_id, .part = part, .what = what};
    return bench_step(RUN_SHOW_ASKED, &asked, sizeof asked);
}

evtest_rc screen_bench_output(uint64_t run_id, uint8_t stream, uint32_t index, const char *text) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .length = testfit_u32(strlen(text)), .stream = stream};
    if (bench_blob_count >= SCREEN_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = core_str_from_cstr(text);
    bench_hash(bench_blob_count, stored.hash);
    bench_blob_count++;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc screen_bench_tick(void) {
    uint64_t seconds = (uint64_t)(bench_now - bench_t0) / BENCH_SECOND;
    clock_tick tick = {.at_s = testfit_u32(seconds)};
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc screen_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

uint32_t screen_bench_wakes(void) {
    return evtest_wake_count(&bench_kit.bench);
}

bool screen_bench_wakes_after(uint32_t seconds) {
    evtest_wake_record wake = {0};
    return screen_bench_wakes() == 1u && evtest_wake(&bench_kit.bench, 0u, &wake) && wake.after_s == seconds;
}

evtest_rc screen_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

const run_ledger_book *screen_bench_ledger(void) {
    return &bench_ledger.book;
}

const run_view *screen_bench_view(void) {
    return &bench_screen.view;
}

uint32_t screen_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool screen_bench_has(uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}
