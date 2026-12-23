#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_OP_COUNT = 21, FUZZ_OPS_MAX = 96, FUZZ_CHUNK = 8, FUZZ_RUNS = 6 };

typedef evtest_rc (*fuzz_op)(const uint8_t *code);

static uint64_t run_of(const uint8_t *code) {
    return code[1] % FUZZ_RUNS + 1u;
}

static int64_t time_of(const uint8_t *code) {
    return code[5] * 1000000 + code[6];
}

static evtest_rc op_answered(const uint8_t *code) {
    run_answered event = {.run_id = run_of(code), .issue = code[2] + 1u, .verb = code[3] % 7u, .source = code[4] % 3u,
                          .answer = code[7] % 7u};
    return ledger_bench_fold_stored(RUN_ANSWERED, &event, sizeof event, time_of(code));
}

static evtest_rc op_brief_wanted(const uint8_t *code) {
    run_brief_wanted event = {.run_id = run_of(code), .task_id = code[2], .wall_limit_ms = code[3] + 1u,
                              .issue = code[4] + 1u};
    return ledger_bench_fold_stored(RUN_BRIEF_WANTED, &event, sizeof event, time_of(code));
}

static evtest_rc op_clone_based(const uint8_t *code) {
    run_clone_based event = {.run_id = run_of(code)};
    (void)memcpy(event.base, code, 8u);
    return ledger_bench_fold_stored(RUN_CLONE_BASED, &event, sizeof event, time_of(code));
}

static evtest_rc op_proc_started(const uint8_t *code) {
    proc_started event = {.starts = code[2], .run_id = run_of(code), .request_seq = code[3]};
    return ledger_bench_fold_stored(RUN_PROC_STARTED, &event, sizeof event, time_of(code));
}

static evtest_rc op_brief_failed(const uint8_t *code) {
    run_brief_failed event = {.run_id = run_of(code), .task_id = code[2], .step = code[3], .reason = code[4]};
    return ledger_bench_fold_stored(RUN_BRIEF_FAILED, &event, sizeof event, time_of(code));
}

static evtest_rc op_clone_failed(const uint8_t *code) {
    run_clone_failed event = {.run_id = run_of(code), .task_id = code[2], .step = code[3], .reason = code[4]};
    return ledger_bench_fold_stored(RUN_CLONE_FAILED, &event, sizeof event, time_of(code));
}

static evtest_rc op_usage(const uint8_t *code) {
    run_agent_usage event = {.run_id = run_of(code), .step = code[2], .has_cost = code[3] % 2u,
                             .cost_micro = (uint64_t)code[4] * UINT64_MAX / 255u};
    for (uint32_t index = 0; index < RUN_AGENT_TOKEN_KINDS; index++) {
        event.tokens[index] = (uint64_t)code[2 + index] * UINT64_MAX / 255u;
    }
    return ledger_bench_fold_stored(RUN_AGENT_USAGE, &event, sizeof event, time_of(code));
}

static evtest_rc op_ended(const uint8_t *code) {
    run_agent_ended event = {.run_id = run_of(code), .task_id = code[2], .exit_code = (int32_t)code[3] - 128,
                             .outcome = code[4], .cause = code[7]};
    return ledger_bench_fold_stored(RUN_AGENT_ENDED, &event, sizeof event, time_of(code));
}

static evtest_rc op_patch_ready(const uint8_t *code) {
    run_patch_ready event = {.run_id = run_of(code), .bytes = code[2], .added = code[3], .removed = code[4],
                             .files = code[7], .verdict = code[5], .has_report = code[6] % 2u};
    return ledger_bench_fold_stored(RUN_PATCH_READY, &event, sizeof event, time_of(code));
}

static evtest_rc op_patch_failed(const uint8_t *code) {
    run_patch_failed event = {.run_id = run_of(code), .step = 0u, .reason = code[4]};
    return ledger_bench_fold_stored(RUN_PATCH_FAILED, &event, sizeof event, time_of(code));
}

static evtest_rc op_publish_wanted(const uint8_t *code) {
    run_publish_wanted event = {.run_id = run_of(code), .issue = code[2] + 1u, .patch_bytes = code[3],
                                .title_bytes = 0u, .has_report = code[4] % 2u};
    return ledger_bench_fold_stored(RUN_PUBLISH_WANTED, &event, sizeof event, time_of(code));
}

static evtest_rc op_published(const uint8_t *code) {
    run_published event = {.run_id = run_of(code), .issue = code[2] + 1u, .pull = code[3] + 1u};
    return ledger_bench_fold_stored(RUN_PUBLISHED, &event, sizeof event, time_of(code));
}

static evtest_rc op_publish_failed(const uint8_t *code) {
    run_publish_failed event = {.run_id = run_of(code), .step = code[2], .reason = code[4]};
    return ledger_bench_fold_stored(RUN_PUBLISH_FAILED, &event, sizeof event, time_of(code));
}

static evtest_rc op_pull_seen(const uint8_t *code) {
    run_pull_seen event = {.run_id = run_of(code), .pull = code[2] + 1u, .total = code[3], .passed = code[4],
                           .failed = code[7], .state = code[5]};
    return ledger_bench_fold_stored(RUN_PULL_SEEN, &event, sizeof event, time_of(code));
}

static evtest_rc op_report_read(const uint8_t *code) {
    run_report_read event = {.run_id = run_of(code), .met = code[2], .not_met = code[3], .not_checked = code[4]};
    return ledger_bench_fold_stored(RUN_REPORT_READ, &event, sizeof event, time_of(code));
}

static evtest_rc op_pull_merge(const uint8_t *code) {
    run_pull_merge event = {.run_id = run_of(code), .pull = code[2] + 1u, .merge = code[5] % 4u};
    return ledger_bench_fold_stored(RUN_PULL_MERGE, &event, sizeof event, time_of(code));
}

static evtest_rc op_said(const uint8_t *code) {
    run_said_ready event = {.run_id = run_of(code), .bytes = code[2], .commands = code[3], .failed = code[4], .status = code[5] % 7u,
                            .message = code[7] % 4u};
    return ledger_bench_fold_stored(RUN_SAID_READY, &event, sizeof event, time_of(code));
}

static evtest_rc op_discard_wanted(const uint8_t *code) {
    run_discard_wanted event = {.run_id = run_of(code)};
    return ledger_bench_fold_stored(RUN_DISCARD_WANTED, &event, sizeof event, time_of(code));
}

static evtest_rc op_discarded(const uint8_t *code) {
    run_discarded event = {.run_id = run_of(code), .reason = code[4]};
    return ledger_bench_fold_stored(RUN_DISCARDED, &event, sizeof event, time_of(code));
}

static evtest_rc op_asked(const uint8_t *code) {
    run_asked event = {.call_seq = code[2], .run_id = run_of(code), .issue = code[3] + 1u,
                       .wall_limit_ms = code[4] + 1u, .verb = code[5] % 7u, .source = code[7] % 3u};
    return ledger_bench_fold_stored(RUN_ASKED, &event, sizeof event, time_of(code));
}

static evtest_rc op_follows(const uint8_t *code) {
    unsigned char payload[RUN_FOLLOWS_BYTES + 1u];
    run_follows event = {.run_id = run_of(code), .parent = code[2] % (FUZZ_RUNS + 1u),
                         .patch_bytes = code[3], .note_bytes = 1u, .tries = (code[4] % RUN_TRIES_MAX + 1u) & UINT8_MAX};
    (void)memcpy(payload, &event, sizeof event);
    payload[sizeof event] = 'n';
    return ledger_bench_fold_stored(RUN_FOLLOWS, payload, sizeof payload, time_of(code));
}

static const fuzz_op fuzz_ops[FUZZ_OP_COUNT] = {
    op_answered, op_brief_wanted, op_clone_based, op_proc_started, op_brief_failed, op_clone_failed,
    op_usage, op_ended, op_patch_ready, op_patch_failed, op_publish_wanted, op_published,
    op_publish_failed, op_pull_seen, op_discard_wanted, op_discarded, op_asked,
    op_pull_merge, op_report_read, op_said, op_follows,
};

static bool book_holds(const run_ledger_book *book) {
    if (book == NULL || book->used > RUN_LEDGER_ROWS) return false;
    for (uint32_t index = 0; index < book->used; index++) {
        const run_ledger_row *row = &book->rows[index];
        if (row->phase > RUN_PHASE_DISCARDED || row->stage > RUN_STAGE_DISCARD) return false;
        if (run_ledger_find(book, row->run_id) != row) return false;
        (void)run_ledger_can(row, index & UINT8_MAX);
        (void)run_ledger_may_follow(row);
        (void)run_ledger_follower(book, row->run_id);
        (void)run_ledger_continued_by(book, row->run_id);
        (void)run_ledger_seconds(row, (int64_t)index);
    }
    if (run_ledger_newest(book) != (book->used == 0u ? NULL : &book->rows[book->used - 1u])) return false;
    (void)run_ledger_live(book);
    return true;
}

static bool refold_holds(void) {
    static run_ledger_book saved;
    (void)memcpy(&saved, ledger_bench_book(), sizeof saved);
    if (ledger_bench_refold() != EVTEST_OK) return false;
    return memcmp(&saved, ledger_bench_book(), sizeof saved) == 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 0;
    uint32_t operations = 0;
    if (!ledger_bench_open()) abort();
    while (offset + FUZZ_CHUNK <= size && operations < FUZZ_OPS_MAX) {
        const uint8_t *code = data + offset;
        uint8_t pick = code[0] % FUZZ_OP_COUNT;
        if (fuzz_ops[pick](code) != EVTEST_OK) abort();
        if (!book_holds(ledger_bench_book())) abort();
        offset += FUZZ_CHUNK;
        operations++;
    }
    if (!refold_holds()) abort();
    return 0;
}
