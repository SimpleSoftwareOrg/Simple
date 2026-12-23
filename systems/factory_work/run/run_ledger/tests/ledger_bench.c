#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"

enum { LEDGER_BENCH_AREA = 65536, LEDGER_BENCH_JOURNAL = 1048576, LEDGER_BENCH_STEP = 65536 };

static evtest_kit ledger_kit;
static run_ledger_state ledger_state;
static _Alignas(8) unsigned char ledger_area[LEDGER_BENCH_AREA];
static _Alignas(8) unsigned char ledger_journal[LEDGER_BENCH_JOURNAL];

static const ev_instance ledger_instances[] = {
    {.module = &run_ledger_module, .state = &ledger_state, .state_bytes = sizeof ledger_state},
};

static const ev_subsystem ledger_subsystem = {
    .name = "run",
    .catalog = &factory_run_catalog,
    .instances = ledger_instances,
    .instance_count = sizeof ledger_instances / sizeof ledger_instances[0],
};

bool ledger_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &ledger_subsystem, .module = "run.ledger",
                            .area = ledger_area, .area_bytes = sizeof ledger_area};
    evtest_kit_config extra = {.journal = ledger_journal, .journal_bytes = sizeof ledger_journal,
                               .step_bytes = LEDGER_BENCH_STEP};
    (void)memset(&ledger_state, 0, sizeof ledger_state);
    return evtest_kit_open(&ledger_kit, &config, &extra, NULL) == EVTEST_OK;
}

const run_ledger_book *ledger_bench_book(void) {
    return &ledger_state.book;
}

evtest_rc ledger_bench_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us, .stored = false};
    return evtest_kit_fold(&ledger_kit, &event);
}

evtest_rc ledger_bench_fold_stored(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&ledger_kit, &event);
}

evtest_rc ledger_bench_refold(void) {
    return evtest_kit_refold(&ledger_kit);
}

evtest_rc ledger_bench_answered(uint64_t run_id, uint32_t issue, uint8_t verb, int64_t time_us) {
    run_answered event = {.run_id = run_id, .issue = issue, .verb = verb, .source = RUN_SOURCE_TOOL,
                          .answer = RUN_ANSWER_TAKEN};
    return ledger_bench_fold(RUN_ANSWERED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_follows(uint64_t run_id, uint64_t parent, uint8_t tries, int64_t time_us) {
    unsigned char payload[RUN_FOLLOWS_BYTES + 1u];
    run_follows event = {.run_id = run_id, .parent = parent, .patch_bytes = LEDGER_BENCH_PATCH_BYTES,
                         .note_bytes = 1u, .tries = tries};
    (void)memset(event.base, 'b', sizeof event.base);
    (void)memset(event.patch, LEDGER_BENCH_PATCH_FILL, sizeof event.patch);
    (void)memcpy(payload, &event, sizeof event);
    payload[sizeof event] = 'x';
    return ledger_bench_fold(RUN_FOLLOWS, payload, sizeof payload, time_us);
}

evtest_rc ledger_bench_reply(uint64_t run_id, uint8_t verb, uint8_t answer, int64_t time_us) {
    run_answered event = {.run_id = run_id, .issue = LEDGER_BENCH_ISSUE, .verb = verb, .source = RUN_SOURCE_TOOL,
                          .answer = answer};
    return ledger_bench_fold(RUN_ANSWERED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_brief_wanted(uint64_t run_id, uint32_t wall_limit_ms, int64_t time_us) {
    run_brief_wanted event = {.run_id = run_id, .task_id = LEDGER_BENCH_TASK, .wall_limit_ms = wall_limit_ms,
                              .issue = LEDGER_BENCH_ISSUE};
    return ledger_bench_fold(RUN_BRIEF_WANTED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_titled(uint64_t run_id, const char *title, int64_t time_us) {
    static unsigned char room[RUN_BRIEF_TITLED_BYTES + RUN_BRIEF_TITLE_KEPT];
    run_brief_titled event = {.run_id = run_id};
    size_t len = strlen(title);
    if (len > RUN_BRIEF_TITLE_KEPT) return EVTEST_ARG;
    event.title_bytes = len & UINT16_MAX;
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, title, len);
    return ledger_bench_fold(RUN_BRIEF_TITLED, room, (sizeof event + len) & UINT32_MAX, time_us);
}

evtest_rc ledger_bench_clone_based(uint64_t run_id, const char *base, int64_t time_us) {
    run_clone_based event = {.run_id = run_id};
    (void)memcpy(event.base, base, RUN_CLONE_HEX);
    return ledger_bench_fold(RUN_CLONE_BASED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_proc_started(uint64_t run_id, int64_t time_us) {
    proc_started event = {.starts = 1u, .run_id = run_id, .request_seq = 1u};
    return ledger_bench_fold(RUN_PROC_STARTED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_brief_failed(uint64_t run_id, uint8_t reason, int64_t time_us) {
    run_brief_failed event = {.run_id = run_id, .task_id = LEDGER_BENCH_TASK, .step = 0u, .reason = reason};
    return ledger_bench_fold(RUN_BRIEF_FAILED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_clone_failed(uint64_t run_id, uint8_t reason, int64_t time_us) {
    run_clone_failed event = {.run_id = run_id, .task_id = LEDGER_BENCH_TASK, .step = 0u, .reason = reason};
    return ledger_bench_fold(RUN_CLONE_FAILED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_usage(uint64_t run_id, const uint64_t *tokens, uint64_t cost, int64_t time_us) {
    run_agent_usage event = {.run_id = run_id, .step = 1u, .has_cost = 1u, .cost_micro = cost};
    (void)memcpy(event.tokens, tokens, sizeof event.tokens);
    return ledger_bench_fold(RUN_AGENT_USAGE, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_ended(uint64_t run_id, int32_t exit_code, uint8_t outcome, int64_t time_us) {
    run_agent_ended event = {.run_id = run_id, .task_id = LEDGER_BENCH_TASK, .exit_code = exit_code,
                             .outcome = outcome, .cause = RUN_AGENT_CAUSE_EXIT};
    return ledger_bench_fold(RUN_AGENT_ENDED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_patch_ready(uint64_t run_id, int64_t time_us) {
    run_patch_ready event = {.run_id = run_id, .bytes = LEDGER_BENCH_PATCH_BYTES, .added = LEDGER_BENCH_ADDED,
                             .removed = LEDGER_BENCH_REMOVED, .files = LEDGER_BENCH_FILES, .verdict = RUN_PATCH_GOOD,
                             .has_report = 1u};
    (void)memset(event.patch, LEDGER_BENCH_PATCH_FILL, sizeof event.patch);
    (void)memset(event.report, LEDGER_BENCH_REPORT_FILL, sizeof event.report);
    return ledger_bench_fold(RUN_PATCH_READY, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_patch_failed(uint64_t run_id, uint8_t reason, int64_t time_us) {
    run_patch_failed event = {.run_id = run_id, .step = 0u, .reason = reason};
    return ledger_bench_fold(RUN_PATCH_FAILED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_publish_wanted(uint64_t run_id, int64_t time_us) {
    run_publish_wanted event = {.run_id = run_id, .issue = LEDGER_BENCH_ISSUE, .patch_bytes = LEDGER_BENCH_PATCH_BYTES,
                                .title_bytes = 0u, .has_report = 1u};
    return ledger_bench_fold(RUN_PUBLISH_WANTED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_published(uint64_t run_id, uint32_t pull, int64_t time_us) {
    run_published event = {.run_id = run_id, .issue = LEDGER_BENCH_ISSUE, .pull = pull};
    return ledger_bench_fold(RUN_PUBLISHED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_publish_failed(uint64_t run_id, uint8_t reason, int64_t time_us) {
    run_publish_failed event = {.run_id = run_id, .step = 0u, .reason = reason};
    return ledger_bench_fold(RUN_PUBLISH_FAILED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_pull_seen(uint64_t run_id, uint8_t state, int64_t time_us) {
    run_pull_seen event = {.run_id = run_id, .pull = LEDGER_BENCH_PULL, .total = LEDGER_BENCH_TOTAL,
                           .passed = LEDGER_BENCH_PASSED, .failed = LEDGER_BENCH_FAILED, .pending = 1u,
                           .state = state};
    return ledger_bench_fold(RUN_PULL_SEEN, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_report_read(uint64_t run_id, int64_t time_us) {
    run_report_read event = {.run_id = run_id, .met = 5u, .not_met = 1u, .not_checked = 2u};
    return ledger_bench_fold(RUN_REPORT_READ, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_pull_merge(uint64_t run_id, uint8_t merge, int64_t time_us) {
    run_pull_merge event = {.run_id = run_id, .pull = LEDGER_BENCH_PULL, .merge = merge};
    return ledger_bench_fold(RUN_PULL_MERGE, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_discard_wanted(uint64_t run_id, int64_t time_us) {
    run_discard_wanted event = {.run_id = run_id};
    return ledger_bench_fold(RUN_DISCARD_WANTED, &event, sizeof event, time_us);
}

evtest_rc ledger_bench_discarded(uint64_t run_id, uint8_t reason, int64_t time_us) {
    run_discarded event = {.run_id = run_id, .reason = reason};
    return ledger_bench_fold(RUN_DISCARDED, &event, sizeof event, time_us);
}
