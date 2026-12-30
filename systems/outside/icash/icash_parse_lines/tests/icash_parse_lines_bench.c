#include <stddef.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/icash_lines/tests/icash_lines_doc.h"
#include "systems/outside/icash/icash_parse_lines/tests/icash_parse_lines_bench.h"

enum {
    BENCH_AREA_BYTES = 131072,
    BENCH_JOURNAL_BYTES = 1048576,
    BENCH_STEP_BYTES = 131072,
    BENCH_ANSWER_BYTES = OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX,
    BENCH_SYSTEM = 3,
    MICROS = 1000000
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_answer[BENCH_ANSWER_BYTES];
static icash_parse_lines_scratch bench_scratch;
static icash_parse_lines_state lines_state;
static icash_parse_receipts_tills tills_state;
static icash_parse_receipts_tills tills_initial;
static evtest_kit kit;
static bool opened;
static unsigned char blob_hash[OUTCALL_HASH_BYTES];

static const ev_selector tills_selectors[] = {
    {.name = "icash.tills", .offset = 0, .bytes = sizeof(icash_parse_receipts_tills)},
};

static const ev_module tills_module = {.name = "icash.tills_standin", .selectors = tills_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(icash_parse_receipts_tills)};

static const ev_instance bench_instances[] = {
    {.module = &icash_parse_lines_module, .state = &lines_state, .state_bytes = sizeof lines_state},
    {.module = &tills_module, .state = &tills_state, .initial = &tills_initial, .state_bytes = sizeof tills_state},
};

static const ev_subsystem bench_subsystem = {.name = "icash", .catalog = &icash_catalog, .instances = bench_instances,
                                             .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {
    {ICASH_OUTCALL_ANSWERED, &outcall_answered_entry},
};

static const unsigned char *bench_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    if (memcmp(hash, blob_hash, sizeof blob_hash) != 0) return NULL;
    *bytes = doc_bytes();
    return doc_body();
}

static bool open_kit(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .module = "icash.parse_lines", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = BENCH_STEP_BYTES,
                               .inputs = bench_inputs, .input_count = 1, .blobs = bench_blob};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static icash_parse_receipts_tills default_tills(void) {
    icash_parse_receipts_tills tills;
    memset(&tills, 0, sizeof tills);
    tills.door[0] = 1;
    tills.door_count = 1;
    tills.bar[0] = 4;
    tills.bar[1] = 6;
    tills.bar_count = 2;
    memcpy(tills.tip[0], "9001", 4);
    tills.tip_bytes[0] = 4;
    tills.tip_count = 1;
    return tills;
}

bool lines_bench_reset(void) {
    tills_initial = default_tills();
    memset(blob_hash, 0x5A, sizeof blob_hash);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

void lines_bench_tills(const icash_parse_receipts_tills *tills) {
    tills_initial = *tills;
    testfit_sure(evtest_kit_refold(&kit) == EVTEST_OK);
}

const icash_parse_lines_gos *lines_bench_gos(void) {
    return evtest_state(&kit.bench, "icash.lines", NULL);
}

uint64_t lines_bench_go(uint16_t service, uint16_t operation, uint32_t receipt) {
    outcall_go sent;
    icash_arg arg;
    uint64_t seq = evtest_next_seq(&kit.bench);
    evtest_event event = {.kind = ICASH_OUTCALL_GO, .len = sizeof sent, .payload = &sent,
                          .time_us = (int64_t)LINES_BENCH_NOW * MICROS};
    memset(&sent, 0, sizeof sent);
    memset(&arg, 0, sizeof arg);
    arg.now_utc = LINES_BENCH_NOW;
    arg.item_id = receipt;
    sent.starts = 1;
    sent.call = 9;
    sent.service = service;
    sent.operation = operation;
    sent.budget_ms = 1000;
    sent.attempt = 1;
    memcpy(sent.arg, &arg, sizeof sent.arg);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK ? seq : 0;
}

outcall_answered lines_bench_answered(uint64_t go_seq) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = ICASH_PARSE_LINES_HTTP_OK;
    answered.outcome = ICASH_PARSE_LINES_DRIVER_ANSWERED;
    answered.exchanged = 1;
    return answered;
}

evtest_rc lines_bench_answer(const outcall_answered *answered, bool in_blob) {
    outcall_answered fixed = *answered;
    uint32_t length = in_blob || doc_bytes() > OUTCALL_ANSWERED_TAIL_MAX ? 0u : doc_bytes();
    evtest_event event = {.kind = ICASH_OUTCALL_ANSWERED, .payload = bench_answer, .time_us = (int64_t)LINES_BENCH_NOW * MICROS};
    fixed.in_blob = in_blob ? 1u : 0u;
    fixed.body_bytes = length;
    if (in_blob) memcpy(fixed.blob_hash, blob_hash, sizeof fixed.blob_hash);
    memcpy(bench_answer, &fixed, sizeof fixed);
    memcpy(bench_answer + sizeof fixed, doc_body(), length);
    event.len = OUTCALL_ANSWERED_BYTES + length;
    return evtest_kit_step(&kit, &event);
}

uint32_t lines_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool lines_bench_output(uint32_t index, lines_bench_out *into) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    memset(into, 0, sizeof *into);
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != OUTSIDE_FOREIGN_MIX_PUT_RECEIPT_LINES) return false;
    if (head.len < sizeof into->head || head.len > sizeof into->head + sizeof into->lines) return false;
    memcpy(&into->head, payload, sizeof into->head);
    memcpy(into->lines, payload + sizeof into->head, head.len - sizeof into->head);
    into->length = head.len;
    return true;
}
