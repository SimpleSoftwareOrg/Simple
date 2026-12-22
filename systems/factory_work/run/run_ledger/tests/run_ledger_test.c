#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    LEDGER_RUN = 7,
    LEDGER_OTHER = 8,
    LEDGER_WALL = 120000,
    LEDGER_ASKED_US = 1000000,
    LEDGER_BRIEF_US = 1100000,
    LEDGER_BASED_US = 1150000,
    LEDGER_START_US = 1200000,
    LEDGER_USAGE1_US = 1500000,
    LEDGER_USAGE2_US = 1600000,
    LEDGER_END_US = 5000000,
    LEDGER_PATCH_US = 6000000,
    LEDGER_PUBLISH_US = 6500000,
    LEDGER_PUBLISHED_US = 7000000,
    LEDGER_PULL_US = 8000000,
    LEDGER_EXIT = 3
};

static const char ledger_base[RUN_CLONE_HEX] = "abcdefghijklmnopqrstuvwxyz0123456789ABCD";
static run_ledger_book ledger_saved_book;
static const uint64_t ledger_first_tokens[RUN_AGENT_TOKEN_KINDS] = {10u, 20u, 30u, 40u, 50u};
static const uint64_t ledger_second_tokens[RUN_AGENT_TOKEN_KINDS] = {1u, 2u, 3u, 4u, 5u};
static const uint64_t ledger_mixed_tokens[RUN_AGENT_TOKEN_KINDS] = {11u, 22u, 33u, 44u, 55u};

static bool bytes_are(const unsigned char *bytes, uint32_t len, unsigned char value) {
    for (uint32_t index = 0; index < len; index++) {
        if (bytes[index] != value) return false;
    }
    return true;
}

static void open_and_answer(ctest_t *test, uint64_t run_id) {
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
}

static void open_and_ready(ctest_t *test, uint64_t run_id) {
    open_and_answer(test, run_id);
    CHECK_EQ_I64(test, ledger_bench_proc_started(run_id, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(run_id, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(run_id, LEDGER_PATCH_US), EVTEST_OK);
}

static const run_ledger_row *whole_life_row(ctest_t *test) {
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(LEDGER_RUN, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_brief_wanted(LEDGER_RUN, LEDGER_WALL, LEDGER_BRIEF_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_clone_based(LEDGER_RUN, ledger_base, LEDGER_BASED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_usage(LEDGER_RUN, ledger_first_tokens, 100u, LEDGER_USAGE1_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_usage(LEDGER_RUN, ledger_second_tokens, 25u, LEDGER_USAGE2_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(LEDGER_RUN, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(LEDGER_RUN, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_published(LEDGER_RUN, LEDGER_BENCH_PULL, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_pull_seen(LEDGER_RUN, RUN_PULL_MERGED, LEDGER_PULL_US), EVTEST_OK);
    return run_ledger_find(ledger_bench_book(), LEDGER_RUN);
}

static void t_sizes_and_no_handler(ctest_t *test) {
    const ev_selector *selector;
    CHECK_EQ_U64(test, sizeof(run_ledger_row), RUN_LEDGER_ROW_BYTES);
    CHECK_EQ_U64(test, sizeof(run_ledger_book), RUN_LEDGER_BOOK_BYTES);
    CHECK_EQ_U64(test, sizeof(run_ledger_state), RUN_LEDGER_BOOK_BYTES);
    CHECK_EQ_U64(test, run_ledger_module.handler_count, 0u);
    CHECK(test, run_ledger_module.handlers == NULL);
    CHECK_EQ_U64(test, run_ledger_module.read_count, 0u);
    CHECK_EQ_U64(test, run_ledger_module.scratch_bytes, 0u);
    CHECK_EQ_U64(test, run_ledger_module.selector_count, 1u);
    CHECK_EQ_STR(test, run_ledger_module.name, "run.ledger");
    selector = &run_ledger_module.selectors[0];
    CHECK_EQ_STR(test, selector->name, "run.ledger");
    CHECK_EQ_U64(test, selector->offset, offsetof(run_ledger_state, book));
    CHECK_EQ_U64(test, selector->bytes, RUN_LEDGER_BOOK_BYTES);
    CHECK_EQ_U64(test, run_ledger_module.state_bytes, sizeof(run_ledger_state));
}

static void t_whole_life_identity(ctest_t *test) {
    const run_ledger_row *row = whole_life_row(test);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->run_id, LEDGER_RUN);
    CHECK_EQ_U64(test, row->issue, LEDGER_BENCH_ISSUE);
    CHECK_EQ_U64(test, row->wall_limit_ms, LEDGER_WALL);
    CHECK_EQ_I64(test, row->asked_us, LEDGER_ASKED_US);
    CHECK_EQ_I64(test, row->started_us, LEDGER_START_US);
    CHECK_EQ_I64(test, row->ended_us, LEDGER_END_US);
    CHECK_EQ_MEM(test, row->tokens, sizeof row->tokens, ledger_mixed_tokens, sizeof ledger_mixed_tokens);
    CHECK_EQ_U64(test, row->cost_micro, 125u);
}

static void t_whole_life_patch(ctest_t *test) {
    const run_ledger_row *row = whole_life_row(test);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->added, LEDGER_BENCH_ADDED);
    CHECK_EQ_U64(test, row->removed, LEDGER_BENCH_REMOVED);
    CHECK_EQ_U64(test, row->patch_bytes, LEDGER_BENCH_PATCH_BYTES);
    CHECK_EQ_U64(test, row->pull, LEDGER_BENCH_PULL);
    CHECK_EQ_U64(test, row->files, LEDGER_BENCH_FILES);
    CHECK_EQ_U64(test, row->total, LEDGER_BENCH_TOTAL);
    CHECK_EQ_U64(test, row->passed, LEDGER_BENCH_PASSED);
    CHECK_EQ_U64(test, row->failed, LEDGER_BENCH_FAILED);
    CHECK_EQ_I64(test, row->exit_code, LEDGER_EXIT);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_PUBLISHED);
    CHECK_EQ_U64(test, row->outcome, RUN_AGENT_FAILED);
    CHECK_EQ_U64(test, row->cause, RUN_AGENT_CAUSE_EXIT);
    CHECK_EQ_U64(test, row->pull_state, RUN_PULL_MERGED);
}

static void t_whole_life_hashes(ctest_t *test) {
    const run_ledger_row *row = whole_life_row(test);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_NONE);
    CHECK_EQ_U64(test, row->reason, 0u);
    CHECK_EQ_U64(test, row->verdict, RUN_PATCH_GOOD);
    CHECK_EQ_U64(test, row->has_report, 1u);
    CHECK_EQ_MEM(test, row->base, RUN_CLONE_HEX, ledger_base, RUN_CLONE_HEX);
    CHECK(test, bytes_are(row->patch, RUN_OUTPUT_HASH_BYTES, LEDGER_BENCH_PATCH_FILL));
    CHECK(test, bytes_are(row->report, RUN_OUTPUT_HASH_BYTES, LEDGER_BENCH_REPORT_FILL));
}

static void t_brief_failure_ends_preparing(ctest_t *test) {
    const run_ledger_row *row;
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_brief_failed(LEDGER_RUN, RUN_WHY_REFUSED, LEDGER_BRIEF_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_BRIEF);
    CHECK_EQ_U64(test, row->reason, RUN_WHY_REFUSED);
    CHECK_EQ_I64(test, row->ended_us, LEDGER_BRIEF_US);
}

static void t_clone_failure_ends_preparing(ctest_t *test) {
    const run_ledger_row *row;
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_clone_failed(LEDGER_RUN, RUN_WHY_BAD, LEDGER_BASED_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_CLONE);
    CHECK_EQ_U64(test, row->reason, RUN_WHY_BAD);
    CHECK_EQ_I64(test, row->ended_us, LEDGER_BASED_US);
}

static void t_a_refused_container_ends_the_run(ctest_t *test) {
    run_refused refused = {.run_id = LEDGER_RUN, .task_id = LEDGER_BENCH_TASK, .reason = RUN_REFUSED_AT_CAPACITY};
    const run_ledger_row *row;
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_REFUSED, &refused, sizeof refused, LEDGER_BASED_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL && run_ledger_live(ledger_bench_book()) == NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_RUN);
    CHECK_EQ_U64(test, row->reason, RUN_WHY_REFUSED);
}

static void t_patch_failure_ends_harvesting(ctest_t *test) {
    const run_ledger_row *row;
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(LEDGER_RUN, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_failed(LEDGER_RUN, RUN_WHY_CONTENT, LEDGER_PATCH_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_HARVEST);
    CHECK_EQ_U64(test, row->reason, RUN_WHY_CONTENT);
    CHECK_EQ_I64(test, row->ended_us, LEDGER_END_US);
}

static void t_publish_failure_allows_second_publish(ctest_t *test) {
    const run_ledger_row *row;
    open_and_ready(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_publish_failed(LEDGER_RUN, RUN_WHY_REFUSED, LEDGER_PUBLISH_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_PUBLISH);
    CHECK_EQ_U64(test, row->reason, RUN_WHY_REFUSED);
    CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_published(LEDGER_RUN, LEDGER_BENCH_PULL, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_PUBLISHED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_NONE);
    CHECK_EQ_U64(test, row->reason, 0u);
    CHECK_EQ_U64(test, row->pull, LEDGER_BENCH_PULL);
}

static void t_discard_failure_allows_second_discard(ctest_t *test) {
    const run_ledger_row *row;
    open_and_ready(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_discard_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_discarded(LEDGER_RUN, RUN_WHY_STORE, LEDGER_PUBLISH_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_DISCARD);
    CHECK_EQ_U64(test, row->reason, RUN_WHY_STORE);
    CHECK_EQ_I64(test, ledger_bench_discard_wanted(LEDGER_RUN, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_discarded(LEDGER_RUN, RUN_DISCARDED_DONE, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDED);
}

static void t_answer_needs_taken_start_or_retry_once(ctest_t *test) {
    const run_ledger_row *first;
    run_asked asked = {.call_seq = 1u, .issue = LEDGER_BENCH_ISSUE, .wall_limit_ms = LEDGER_WALL, .verb = RUN_VERB_START,
                       .source = RUN_SOURCE_TOOL};
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_ASKED, &asked, sizeof asked, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_RUN, RUN_VERB_STOP, RUN_ANSWER_TAKEN, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_RUN, RUN_VERB_START, RUN_ANSWER_BUSY, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_RUN, RUN_VERB_ISSUES, RUN_ANSWER_TAKEN, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->used, 0u);
    CHECK_EQ_I64(test, ledger_bench_answered(LEDGER_RUN, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    first = run_ledger_newest(ledger_bench_book());
    CHECK(test, first != NULL);
    if (first == NULL) return;
    CHECK_EQ_I64(test, ledger_bench_answered(LEDGER_RUN, LEDGER_OTHER, RUN_VERB_START, LEDGER_BRIEF_US), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->used, 1u);
    CHECK_EQ_U64(test, first->issue, LEDGER_BENCH_ISSUE);
    CHECK_EQ_I64(test, first->asked_us, LEDGER_ASKED_US);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_OTHER, RUN_VERB_RETRY, RUN_ANSWER_TAKEN, LEDGER_BRIEF_US), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->used, 2u);
}

static void t_step_id_start_changes_nothing(ctest_t *test) {
    uint64_t step = steps_id(LEDGER_RUN, STEPS_BRIEF_FIRST);
    open_and_answer(test, LEDGER_RUN);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_proc_started(step, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->phase, RUN_PHASE_PREPARING);
}

static void check_unknown_keeps_book(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(LEDGER_RUN, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_fold(kind, payload, len, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
}

static const run_brief_wanted unknown_brief = {.run_id = LEDGER_OTHER, .task_id = LEDGER_BENCH_TASK,
                                               .wall_limit_ms = LEDGER_WALL, .issue = LEDGER_BENCH_ISSUE};
static const run_clone_based unknown_based = {.run_id = LEDGER_OTHER};
static const proc_started unknown_started = {.starts = 1u, .run_id = LEDGER_OTHER, .request_seq = 1u};
static const run_brief_failed unknown_brief_failed = {.run_id = LEDGER_OTHER, .task_id = LEDGER_BENCH_TASK, .step = 0u,
                                                      .reason = RUN_WHY_BAD};
static const run_clone_failed unknown_clone_failed = {.run_id = LEDGER_OTHER, .task_id = LEDGER_BENCH_TASK, .step = 0u,
                                                      .reason = RUN_WHY_BAD};
static const run_agent_usage unknown_usage = {.run_id = LEDGER_OTHER, .step = 1u, .has_cost = 1u, .cost_micro = 5u};
static const run_agent_ended unknown_ended = {.run_id = LEDGER_OTHER, .task_id = LEDGER_BENCH_TASK,
                                              .outcome = RUN_AGENT_SUCCESS, .cause = RUN_AGENT_CAUSE_NONE};
static const run_patch_ready unknown_patch = {.run_id = LEDGER_OTHER, .bytes = 1u, .files = 1u,
                                              .verdict = RUN_PATCH_GOOD};
static const run_report_read unknown_report = {.run_id = LEDGER_OTHER, .met = 1u};
static const run_patch_failed unknown_patch_failed = {.run_id = LEDGER_OTHER, .step = 0u, .reason = RUN_WHY_BAD};
static const run_publish_wanted unknown_publish = {.run_id = LEDGER_OTHER, .issue = 1u, .patch_bytes = 1u,
                                                   .title_bytes = 0u};
static const run_published unknown_published = {.run_id = LEDGER_OTHER, .issue = 1u, .pull = 1u};
static const run_publish_failed unknown_publish_failed = {.run_id = LEDGER_OTHER, .step = 0u, .reason = RUN_WHY_BAD};
static const run_pull_seen unknown_pull = {.run_id = LEDGER_OTHER, .pull = 1u, .total = 1u, .passed = 1u,
                                           .failed = 0u, .state = RUN_PULL_OPEN};
static const run_pull_merge unknown_merge = {.run_id = LEDGER_OTHER, .pull = 1u, .merge = RUN_MERGE_CONFLICT};
static const run_discard_wanted unknown_discard = {.run_id = LEDGER_OTHER};
static const run_discarded unknown_discarded = {.run_id = LEDGER_OTHER, .reason = RUN_WHY_BAD};

static void t_unknown_ids_keep_the_book_first(ctest_t *test) {
    check_unknown_keeps_book(test, RUN_BRIEF_WANTED, &unknown_brief, sizeof unknown_brief);
    check_unknown_keeps_book(test, RUN_CLONE_BASED, &unknown_based, sizeof unknown_based);
    check_unknown_keeps_book(test, RUN_PROC_STARTED, &unknown_started, sizeof unknown_started);
    check_unknown_keeps_book(test, RUN_BRIEF_FAILED, &unknown_brief_failed, sizeof unknown_brief_failed);
    check_unknown_keeps_book(test, RUN_CLONE_FAILED, &unknown_clone_failed, sizeof unknown_clone_failed);
    check_unknown_keeps_book(test, RUN_AGENT_USAGE, &unknown_usage, sizeof unknown_usage);
    check_unknown_keeps_book(test, RUN_AGENT_ENDED, &unknown_ended, sizeof unknown_ended);
    check_unknown_keeps_book(test, RUN_PATCH_READY, &unknown_patch, sizeof unknown_patch);
}

static void t_unknown_ids_keep_the_book_second(ctest_t *test) {
    check_unknown_keeps_book(test, RUN_REPORT_READ, &unknown_report, sizeof unknown_report);
    check_unknown_keeps_book(test, RUN_PATCH_FAILED, &unknown_patch_failed, sizeof unknown_patch_failed);
    check_unknown_keeps_book(test, RUN_PUBLISH_WANTED, &unknown_publish, sizeof unknown_publish);
    check_unknown_keeps_book(test, RUN_PUBLISHED, &unknown_published, sizeof unknown_published);
    check_unknown_keeps_book(test, RUN_PUBLISH_FAILED, &unknown_publish_failed, sizeof unknown_publish_failed);
    check_unknown_keeps_book(test, RUN_PULL_SEEN, &unknown_pull, sizeof unknown_pull);
    check_unknown_keeps_book(test, RUN_PULL_MERGE, &unknown_merge, sizeof unknown_merge);
    check_unknown_keeps_book(test, RUN_DISCARD_WANTED, &unknown_discard, sizeof unknown_discard);
    check_unknown_keeps_book(test, RUN_DISCARDED, &unknown_discarded, sizeof unknown_discarded);
}

static void t_an_unknown_merge_keeps_what_was_known(ctest_t *test) {
    const run_ledger_row *row = whole_life_row(test);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->merge, 0u);
    CHECK_EQ_I64(test, ledger_bench_pull_merge(LEDGER_RUN, RUN_MERGE_UNKNOWN, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->merge, 0u);
    CHECK_EQ_I64(test, ledger_bench_pull_merge(LEDGER_RUN, RUN_MERGE_CONFLICT, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_pull_merge(LEDGER_RUN, RUN_MERGE_UNKNOWN, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->merge, RUN_MERGE_CONFLICT);
    CHECK_EQ_I64(test, ledger_bench_pull_merge(LEDGER_RUN, RUN_MERGE_CLEAR, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->merge, RUN_MERGE_CLEAR);
}

static const run_ledger_row *published_then_discarded(ctest_t *test, uint8_t reason) {
    open_and_ready(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_published(LEDGER_RUN, LEDGER_BENCH_PULL, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_pull_seen(LEDGER_RUN, RUN_PULL_OPEN, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_discard_wanted(LEDGER_RUN, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_pull_merge(LEDGER_RUN, RUN_MERGE_CONFLICT, LEDGER_PUBLISHED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_discarded(LEDGER_RUN, reason, LEDGER_PULL_US), EVTEST_OK);
    return run_ledger_find(ledger_bench_book(), LEDGER_RUN);
}

static void t_a_discarded_run_learns_that_its_pull_was_merged(ctest_t *test) {
    const run_ledger_row *row = published_then_discarded(test, RUN_DISCARDED_DONE);
    CHECK(test, row != NULL && row->pull_state == RUN_PULL_OPEN && row->merge == RUN_MERGE_CONFLICT);
    CHECK_EQ_I64(test, ledger_bench_pull_seen(LEDGER_RUN, RUN_PULL_MERGED, LEDGER_PULL_US), EVTEST_OK);
    CHECK(test, row != NULL && row->pull_state == RUN_PULL_MERGED && row->phase == RUN_PHASE_DISCARDED);
    row = published_then_discarded(test, RUN_WHY_STORE);
    CHECK_EQ_I64(test, ledger_bench_pull_seen(LEDGER_RUN, RUN_PULL_CLOSED, LEDGER_PULL_US), EVTEST_OK);
    CHECK(test, row != NULL && row->pull_state == RUN_PULL_CLOSED && row->phase == RUN_PHASE_FAILED);
}

static void t_another_pull_changes_nothing(ctest_t *test) {
    open_and_ready(test, LEDGER_RUN);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_pull_seen(LEDGER_RUN, RUN_PULL_MERGED, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_published(LEDGER_RUN, LEDGER_BENCH_PULL + 1u, LEDGER_PUBLISHED_US), EVTEST_OK);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_pull_seen(LEDGER_RUN, RUN_PULL_MERGED, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_pull_merge(LEDGER_RUN, RUN_MERGE_CONFLICT, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
}

static void t_the_answers_are_kept_on_a_ready_run_only(ctest_t *test) {
    const run_ledger_row *row;
    open_and_ready(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_report_read(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL && row->met == 5u && row->not_met == 1u && row->not_checked == 2u);
    row = whole_life_row(test);
    CHECK_EQ_I64(test, ledger_bench_report_read(LEDGER_RUN, LEDGER_PULL_US), EVTEST_OK);
    CHECK(test, row != NULL && row->met == 0u && row->not_met == 0u && row->not_checked == 0u);
}

static void t_wrong_phase_changes_nothing(ctest_t *test) {
    open_and_ready(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_discard_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_discarded(LEDGER_RUN, RUN_DISCARDED_DONE, LEDGER_PUBLISHED_US), EVTEST_OK);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_ended(LEDGER_RUN, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_PULL_US), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(LEDGER_RUN, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
}

static void t_eviction_skips_live_and_keeps_order(ctest_t *test) {
    const run_ledger_book *book;
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(1u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_answered(2u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(2u, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(2u, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(2u, LEDGER_PATCH_US), EVTEST_OK);
    for (uint64_t run_id = 3u; run_id <= 64u; run_id++) {
        CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    }
    book = ledger_bench_book();
    CHECK_EQ_U64(test, book->used, 64u);
    CHECK_EQ_I64(test, ledger_bench_answered(65u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_U64(test, book->used, 64u);
    CHECK_EQ_U64(test, book->evicted, 1u);
    CHECK_EQ_U64(test, book->rows[0].run_id, 1u);
    CHECK_EQ_U64(test, book->rows[1].run_id, 3u);
    CHECK_EQ_U64(test, book->rows[62].run_id, 64u);
    CHECK_EQ_U64(test, book->rows[63].run_id, 65u);
    CHECK(test, run_ledger_find(book, 2u) == NULL);
    CHECK(test, run_ledger_find(book, 65u) == &book->rows[63]);
    CHECK(test, run_ledger_live(book) == &book->rows[0]);
    CHECK(test, run_ledger_newest(book) == &book->rows[63]);
}

static void t_eviction_falls_back_to_oldest(ctest_t *test) {
    const run_ledger_book *book;
    CHECK(test, ledger_bench_open());
    for (uint64_t run_id = 1u; run_id <= 64u; run_id++) {
        CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    }
    CHECK_EQ_I64(test, ledger_bench_answered(65u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    book = ledger_bench_book();
    CHECK_EQ_U64(test, book->used, 64u);
    CHECK_EQ_U64(test, book->evicted, 1u);
    CHECK_EQ_U64(test, book->rows[0].run_id, 2u);
    CHECK_EQ_U64(test, book->rows[63].run_id, 65u);
    CHECK(test, run_ledger_find(book, 1u) == NULL);
}

static void t_usage_saturates_tokens_and_cost(ctest_t *test) {
    static const uint64_t high[RUN_AGENT_TOKEN_KINDS] = {UINT64_MAX, UINT64_MAX - 10u, 0u, 1u, 5u};
    static const uint64_t more[RUN_AGENT_TOKEN_KINDS] = {1u, 20u, UINT64_MAX, UINT64_MAX, UINT64_MAX};
    static const uint64_t maxed[RUN_AGENT_TOKEN_KINDS] = {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX};
    const run_ledger_row *row;
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_usage(LEDGER_RUN, high, UINT64_MAX - 5u, LEDGER_USAGE1_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_usage(LEDGER_RUN, more, 10u, LEDGER_USAGE2_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_MEM(test, row->tokens, sizeof row->tokens, maxed, sizeof maxed);
    CHECK_EQ_U64(test, row->cost_micro, UINT64_MAX);
}

static void t_usage_cost_only_with_has_cost(ctest_t *test) {
    static const uint64_t tokens[RUN_AGENT_TOKEN_KINDS] = {1u, 2u, 3u, 4u, 5u};
    const run_ledger_row *row;
    run_agent_usage usage = {.run_id = LEDGER_RUN, .step = 1u, .has_cost = 0u, .cost_micro = 999u};
    open_and_answer(test, LEDGER_RUN);
    (void)memcpy(usage.tokens, tokens, sizeof usage.tokens);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_AGENT_USAGE, &usage, sizeof usage, LEDGER_USAGE1_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->cost_micro, 0u);
    CHECK_EQ_MEM(test, row->tokens, sizeof row->tokens, tokens, sizeof tokens);
}

static void t_refold_rebuilds_the_same_state(ctest_t *test) {
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_brief_wanted(LEDGER_RUN, LEDGER_WALL, LEDGER_BRIEF_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_clone_based(LEDGER_RUN, ledger_base, LEDGER_BASED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(LEDGER_RUN, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(LEDGER_RUN, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_published(LEDGER_RUN, LEDGER_BENCH_PULL, LEDGER_PUBLISHED_US), EVTEST_OK);
    (void)memcpy(&ledger_saved_book, ledger_bench_book(), sizeof ledger_saved_book);
    CHECK_EQ_I64(test, ledger_bench_refold(), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_book(), sizeof ledger_saved_book, &ledger_saved_book, sizeof ledger_saved_book);
}

static const run_ledger_row *said_row(ctest_t *test, run_said_ready event) {
    memset(event.hash, LEDGER_BENCH_REPORT_FILL, sizeof event.hash);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_SAID_READY, &event, sizeof event, LEDGER_PATCH_US), EVTEST_OK);
    return run_ledger_find(ledger_bench_book(), LEDGER_RUN);
}

static void check_kept(ctest_t *test, const run_ledger_said *said) {
    CHECK(test, said->message == 1u && said->bytes == 900u);
    CHECK(test, said->commands == UINT16_MAX && said->failed == 9u);
    CHECK(test, bytes_are(said->hash, sizeof said->hash, LEDGER_BENCH_REPORT_FILL));
}

static void t_what_the_agent_said_is_kept_beside_the_phase(ctest_t *test) {
    const run_ledger_row *row;
    open_and_ready(test, LEDGER_RUN);
    CHECK(test, !run_ledger_has_said(run_ledger_find(ledger_bench_book(), LEDGER_RUN)));
    row = said_row(test, (run_said_ready){.run_id = LEDGER_RUN, .bytes = 900, .commands = UINT32_MAX, .failed = 9, .status = RUN_SAID_WHOLE,
                                          .message = 1});
    CHECK(test, row != NULL && run_ledger_has_said(row) && row->phase == RUN_PHASE_READY);
    if (row != NULL) check_kept(test, &row->said);
}

static void t_words_that_were_not_read_are_known_too(ctest_t *test) {
    const run_ledger_row *row;
    open_and_ready(test, LEDGER_RUN);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row->has_report == 1u && !run_ledger_has_words(row));
    row = said_row(test, (run_said_ready){.run_id = LEDGER_RUN, .status = RUN_SAID_UNREAD});
    CHECK(test, !run_ledger_has_said(row) && run_ledger_has_words(row));
    (void)said_row(test, (run_said_ready){.run_id = LEDGER_OTHER, .bytes = 1, .status = RUN_SAID_WHOLE});
    CHECK_EQ_U64(test, ledger_bench_book()->used, 1u);
    CHECK(test, !run_ledger_has_said(NULL) && !run_ledger_has_words(NULL));
}

static void t_output_on_its_way_is_not_called_unread(ctest_t *test) {
    io_blob_close other = {.stream = steps_id(LEDGER_RUN, STEPS_BRIEF_FIRST), .parts = 1, .bytes = 8};
    io_blob_close list = {.stream = steps_id(LEDGER_RUN, STEPS_SAID), .parts = 1, .bytes = 8};
    open_and_ready(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_IO_BLOB_CLOSE, &other, sizeof other, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->said.status, 0u);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_IO_BLOB_CLOSE, &list, sizeof list, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->said.status, RUN_SAID_READING);
    CHECK_EQ_U64(test, said_row(test, (run_said_ready){.run_id = LEDGER_RUN, .status = RUN_SAID_BUSY})->said.status, RUN_SAID_BUSY);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_IO_BLOB_CLOSE, &list, sizeof list, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->said.status, RUN_SAID_BUSY);
}

CTEST_SUITE("run_ledger",
            {"sizes_and_no_handler", t_sizes_and_no_handler},
            {"output_on_its_way_is_not_called_unread", t_output_on_its_way_is_not_called_unread},
            {"whole_life_identity", t_whole_life_identity},
            {"whole_life_patch", t_whole_life_patch},
            {"whole_life_hashes", t_whole_life_hashes},
            {"brief_failure_ends_preparing", t_brief_failure_ends_preparing},
            {"clone_failure_ends_preparing", t_clone_failure_ends_preparing},
            {"a_refused_container_ends_the_run", t_a_refused_container_ends_the_run},
            {"patch_failure_ends_harvesting", t_patch_failure_ends_harvesting},
            {"publish_failure_allows_second_publish", t_publish_failure_allows_second_publish},
            {"discard_failure_allows_second_discard", t_discard_failure_allows_second_discard},
            {"answer_needs_taken_start_or_retry_once", t_answer_needs_taken_start_or_retry_once},
            {"step_id_start_changes_nothing", t_step_id_start_changes_nothing},
            {"unknown_ids_keep_the_book_first", t_unknown_ids_keep_the_book_first},
            {"unknown_ids_keep_the_book_second", t_unknown_ids_keep_the_book_second},
            {"an_unknown_merge_keeps_what_was_known", t_an_unknown_merge_keeps_what_was_known},
            {"a_discarded_run_learns_that_its_pull_was_merged", t_a_discarded_run_learns_that_its_pull_was_merged},
            {"another_pull_changes_nothing", t_another_pull_changes_nothing},
            {"the_answers_are_kept_on_a_ready_run_only", t_the_answers_are_kept_on_a_ready_run_only},
            {"what_the_agent_said_is_kept_beside_the_phase", t_what_the_agent_said_is_kept_beside_the_phase},
            {"words_that_were_not_read_are_known_too", t_words_that_were_not_read_are_known_too},
            {"wrong_phase_changes_nothing", t_wrong_phase_changes_nothing},
            {"eviction_skips_live_and_keeps_order", t_eviction_skips_live_and_keeps_order},
            {"eviction_falls_back_to_oldest", t_eviction_falls_back_to_oldest},
            {"usage_saturates_tokens_and_cost", t_usage_saturates_tokens_and_cost},
            {"usage_cost_only_with_has_cost", t_usage_cost_only_with_has_cost},
            {"refold_rebuilds_the_same_state", t_refold_rebuilds_the_same_state})
