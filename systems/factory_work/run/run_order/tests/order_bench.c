#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 1048576, BENCH_SECOND = 1000000, BENCH_HUNDRED = 100 };

typedef struct bench_blob {
    unsigned char hash[RUN_OUTPUT_HASH_BYTES];
    const void *bytes;
    uint32_t len;
    uint32_t reserved;
} bench_blob;

_Static_assert(sizeof(bench_blob) == 48, "bench_blob is 48 bytes");

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_ledger_state bench_ledger;
static run_issues_state bench_issues;
static run_output_state bench_outputs;
static run_screen_state bench_screen;
static project_book bench_book_of_projects;
static project_book bench_projects_now;
static run_ledger_book bench_book;
static run_issues_book bench_list;
static run_view bench_view;
static bench_blob bench_blobs[ORDER_BENCH_BLOBS];
static uint32_t bench_blob_count;
static int64_t bench_now;
static int64_t bench_step_us;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[sizeof(run_issues_room) + RUN_OUTPUT_SCRATCH_BYTES + sizeof(run_screen_scratch)];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_issues_module, .state = &bench_issues, .state_bytes = sizeof bench_issues},
    {.module = &run_output_module, .state = &bench_outputs, .state_bytes = sizeof bench_outputs},
    {.module = &run_screen_module, .state = &bench_screen, .state_bytes = sizeof bench_screen},
    {.module = &run_order_module},
};

static void bench_keeps_the_book(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_fold bench_projects_folds[] = {
    {.kind = RUN_LIMIT, .least = sizeof(run_limit), .entry = &run_limit_entry, .fold = bench_keeps_the_book}};

static const ev_selector bench_projects[] = {
    {.name = "factory.projects", .bytes = sizeof(project_book), .folds = bench_projects_folds, .fold_count = 1}};

static const ev_module bench_projects_module = {
    .name = "factory.projects", .selectors = bench_projects, .selector_count = 1, .state_bytes = sizeof(project_book)};

static const ev_instance bench_shared[] = {
    {.module = &bench_projects_module, .state = &bench_book_of_projects, .state_bytes = sizeof bench_book_of_projects}};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 6};

static const ev_kind_ref bench_inputs[] = {
    {RUN_ASKED, &run_asked_entry}, {RUN_START_ASKED, &run_start_asked_entry}, {RUN_AGAIN_ASKED, &run_again_asked_entry},
    {RUN_PROJECT_ASKED, &run_project_asked_entry},
    {RUN_PULL_SEEN, &run_pull_seen_entry}, {RUN_DISCARDED, &run_discarded_entry}, {RUN_AGENT_READ, &run_agent_read_entry},
    {RUN_LIMIT, &run_limit_entry}, {RUN_SHOW_ASKED, &run_show_asked_entry},
    {RUN_SHOW_PART, &run_show_part_entry}, {RUN_ISSUES_LISTED, &run_issues_listed_entry}, {RUN_AGENT_USAGE, &run_agent_usage_entry},
    {RUN_BRIEF_FAILED, &run_brief_failed_entry}, {RUN_PATCH_FAILED, &run_patch_failed_entry}};

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    for (uint32_t index = 0; index < bench_blob_count; index++) {
        if (memcmp(bench_blobs[index].hash, hash, RUN_OUTPUT_HASH_BYTES) != 0) continue;
        *bytes = bench_blobs[index].len;
        return bench_blobs[index].bytes;
    }
    return NULL;
}

bool order_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.order", .shared = bench_shared, .shared_count = 1,
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_book_of_projects, 0, sizeof bench_book_of_projects);
    memset(&bench_projects_now, 0, sizeof bench_projects_now);
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_ledger, 0, sizeof bench_ledger);
    memset(&bench_issues, 0, sizeof bench_issues);
    memset(&bench_outputs, 0, sizeof bench_outputs);
    memset(&bench_screen, 0, sizeof bench_screen);
    bench_blob_count = 0;
    bench_now = bench_t0;
    bench_step_us = BENCH_SECOND;
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

void order_bench_every(int64_t step_us) {
    bench_step_us = step_us;
}

void order_bench_at(int64_t now_us) {
    bench_now = now_us;
    bench_step_us = 0;
}

bool order_bench_rows(const uint8_t *phases, uint32_t count) {
    memset(&bench_book, 0, sizeof bench_book);
    bench_book.used = count;
    for (uint32_t index = 0; index < count; index++) {
        run_ledger_row *row = &bench_book.rows[index];
        row->run_id = BENCH_HUNDRED * (index + 1ull);
        row->issue = index + 1u;
        row->phase = phases[index];
        row->patch_bytes = 9u;
        row->has_report = 1;
        memset(row->base, 'b', sizeof row->base);
        memset(row->patch, 'p', sizeof row->patch);
        memset(row->report, 'r', sizeof row->report);
    }
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

bool order_bench_knows(uint32_t project, uint8_t state, uint8_t held) {
    project_row *row = &bench_projects_now.rows[0];
    bench_projects_now.count = 1;
    row->facts.project = project;
    row->facts.state = state;
    row->holds[0].held = held;
    return evtest_kit_preset(&bench_kit, "factory.projects", &bench_projects_now, sizeof bench_projects_now) == EVTEST_OK;
}

bool order_bench_cut_off(uint32_t row) {
    bench_book.rows[row].cause = RUN_AGENT_CAUSE_LOST;
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

bool order_bench_titled(const char *title) {
    run_ledger_row *row = &bench_book.rows[0];
    row->title_bytes = testfit_u16(strlen(title));
    memcpy(row->title, title, row->title_bytes);
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

bool order_bench_pulls(const uint32_t *pulls, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        bench_book.rows[index].pull = pulls[index];
        bench_book.rows[index].pull_state = pulls[index] == 0u ? 0u : RUN_PULL_OPEN;
    }
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

bool order_bench_opened(uint32_t row, uint32_t parts, uint32_t read) {
    const run_ledger_row *shown = &bench_book.rows[row];
    memset(&bench_view, 0, sizeof bench_view);
    bench_view.patch = (run_screen_patch){.run_id = shown->run_id, .bytes = shown->patch_bytes, .parts = parts,
                                          .shown_us = bench_now, .status = RUN_SHOW_WHOLE, .open = 1, .what = RUN_SHOW_PATCH};
    memcpy(bench_view.patch.hash, shown->patch, sizeof bench_view.patch.hash);
    bench_view.patch.read = (run_screen_read){.run_id = shown->run_id, .parts = read};
    return evtest_kit_preset(&bench_kit, "run.screen", &bench_view, sizeof bench_view) == EVTEST_OK;
}

bool order_bench_turned(uint8_t what) {
    bench_view.patch.what = what;
    return evtest_kit_preset(&bench_kit, "run.screen", &bench_view, sizeof bench_view) == EVTEST_OK;
}

bool order_bench_listed(const char *text) {
    memset(&bench_list, 0, sizeof bench_list);
    bench_list.count = 1;
    bench_list.text_bytes = testfit_u32(strlen(text));
    memcpy(bench_list.text, text, bench_list.text_bytes);
    return evtest_kit_preset(&bench_kit, "run.issues", &bench_list, sizeof bench_list) == EVTEST_OK;
}

static evtest_rc step_with(evtest_event event) {
    bench_now += bench_step_us;
    event.time_us = bench_now;
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc order_bench_step(uint16_t kind, const void *payload, uint32_t len) {
    return step_with((evtest_event){.kind = kind, .len = len, .payload = payload, .stored = false});
}

evtest_rc order_bench_ask(const run_asked *asked) {
    return step_with((evtest_event){.kind = RUN_ASKED, .len = sizeof *asked, .payload = asked, .stored = false});
}

evtest_rc order_bench_start(const run_start_asked *asked) {
    return step_with((evtest_event){.kind = RUN_START_ASKED, .len = sizeof *asked, .payload = asked, .stored = false});
}

evtest_rc order_bench_project(const run_project_asked *asked) {
    return step_with((evtest_event){.kind = RUN_PROJECT_ASKED, .len = sizeof *asked, .payload = asked, .stored = false});
}

evtest_rc order_bench_seen(uint64_t run_id, uint32_t pull, uint8_t state) {
    run_pull_seen seen = {.run_id = run_id, .pull = pull, .total = 1, .passed = 1, .state = state};
    return step_with((evtest_event){.kind = RUN_PULL_SEEN, .len = sizeof seen, .payload = &seen, .stored = false});
}

bool order_bench_limited(uint32_t row, uint16_t steps) {
    bench_book.rows[row].step_limit = steps;
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

evtest_rc order_bench_read(uint64_t run_id, uint32_t steps) {
    static unsigned char payload[sizeof(run_agent_read) + RUN_AGENT_SCAN_WORDS * sizeof(uint64_t)];
    run_agent_read event = {.run_id = run_id, .records = RUN_AGENT_SCAN_WORDS, .layout = RUN_AGENT_SCAN_LAYOUT,
                            .tally = {.steps = steps}};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &event, sizeof event);
    return step_with((evtest_event){.kind = RUN_AGENT_READ, .len = sizeof payload, .payload = payload, .stored = false});
}

evtest_rc order_bench_discarded(uint64_t run_id, uint8_t reason) {
    run_discarded done = {.run_id = run_id, .reason = reason};
    return step_with((evtest_event){.kind = RUN_DISCARDED, .len = sizeof done, .payload = &done, .stored = false});
}

evtest_rc order_bench_verb(uint8_t verb, uint64_t run_id, uint32_t issue) {
    run_asked asked = {.call_seq = ORDER_BENCH_CALL, .run_id = run_id, .issue = issue, .verb = verb, .source = RUN_SOURCE_TOOL};
    return order_bench_ask(&asked);
}

bool order_bench_store(const unsigned char *hash, const void *bytes, uint32_t len) {
    if (bench_blob_count >= ORDER_BENCH_BLOBS) return false;
    memcpy(bench_blobs[bench_blob_count].hash, hash, RUN_OUTPUT_HASH_BYTES);
    bench_blobs[bench_blob_count].bytes = bytes;
    bench_blobs[bench_blob_count].len = len;
    bench_blob_count++;
    return true;
}

bool order_bench_set_row(uint32_t row, const run_ledger_row *value) {
    if (row >= RUN_LEDGER_ROWS) return false;
    if (row >= bench_book.used) bench_book.used = row + 1u;
    bench_book.rows[row] = *value;
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

evtest_rc order_bench_again(const run_again_asked *asked, const void *note, uint32_t note_bytes) {
    static unsigned char payload[RUN_AGAIN_ASKED_BYTES + RUN_NOTE_MAX];
    if (note_bytes > RUN_NOTE_MAX) return EVTEST_ARG;
    memcpy(payload, asked, sizeof *asked);
    if (note != NULL && note_bytes > 0u) memcpy(payload + sizeof *asked, note, note_bytes);
    return step_with((evtest_event){.kind = RUN_AGAIN_ASKED, .len = testfit_u32(sizeof *asked + note_bytes),
                                    .payload = payload, .stored = false});
}

uint16_t order_bench_kind_at(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&bench_kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

const unsigned char *order_bench_sent_at(uint32_t index, uint16_t *kind, uint32_t *len) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&bench_kit.bench, index, &head, &payload)) return NULL;
    *kind = head.kind;
    *len = head.len;
    return payload;
}

const unsigned char *order_bench_sent(uint16_t kind, uint32_t *len) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != kind) continue;
        *len = head.len;
        return payload;
    }
    return NULL;
}

bool order_bench_answer(run_answered *answer) {
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent(RUN_ANSWERED, &len);
    if (payload == NULL || len != sizeof *answer) return false;
    memcpy(answer, payload, sizeof *answer);
    return answer->call_seq == ORDER_BENCH_CALL && answer->source == RUN_SOURCE_TOOL;
}

const run_ledger_book *order_bench_ledger(void) {
    return &bench_ledger.book;
}

uint32_t order_bench_outputs(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind != RUN_CLOCK_WAKE) count++;
    }
    return count;
}
