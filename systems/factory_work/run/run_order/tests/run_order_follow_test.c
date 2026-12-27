#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { PARENT_ID = 100u, OTHER_ID = 200u, THIRD_ID = 300u, ISSUE = 42u, CALL_SEQ = 55u, PATCH_LEN = 9u, WALL_MS = 120000u, STEP_LIM = 77u };

static const char patch_data[PATCH_LEN] = "diff --1\n";
static unsigned char note_long[RUN_NOTE_MAX];
static run_ledger_row work_row;
static run_ledger_row extra_row;

static void fill_ready(run_ledger_row *row, uint64_t run_id, uint8_t tries) {
    memset(row, 0, sizeof *row);
    row->run_id = run_id;
    row->issue = ISSUE;
    row->phase = RUN_PHASE_READY;
    row->verdict = RUN_PATCH_GOOD;
    row->patch_bytes = PATCH_LEN;
    row->wall_limit_ms = WALL_MS;
    row->step_limit = STEP_LIM;
    row->tries = tries;
    memset(row->base, 'b', sizeof row->base);
    memset(row->patch, 'p', sizeof row->patch);
}

static run_again_asked ask_of(uint64_t run_id, uint8_t source, uint8_t fill) {
    run_again_asked asked = {.call_seq = CALL_SEQ, .run_id = run_id, .note_bytes = 1u, .source = source};
    memset(asked.patch, fill, sizeof asked.patch);
    return asked;
}

static bool only_answer(run_answered *out) {
    uint16_t kind = 0;
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent_at(0u, &kind, &len);
    if (order_bench_outputs() != 1u || payload == NULL || kind != RUN_ANSWERED || len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return out->verb == RUN_VERB_RETRY && out->call_seq == CALL_SEQ;
}

static bool setup_one(const run_ledger_row *row, bool store, uint32_t stored_len) {
    if (!order_bench_open() || !order_bench_set_row(0u, row)) return false;
    return !store || order_bench_store(row->patch, patch_data, stored_len);
}

static bool refused_with(const run_again_asked *asked, uint8_t want_answer, uint64_t want_id) {
    run_answered answer;
    memset(&answer, 0, sizeof answer);
    if (order_bench_again(asked, "x", 1u) != EVTEST_OK || !only_answer(&answer)) return false;
    return answer.answer == want_answer && answer.run_id == want_id && answer.source == asked->source;
}

static void t_unknown_run_and_zero_id_refused(ctest_t *test) {
    run_again_asked tool_zero = ask_of(0u, RUN_SOURCE_TOOL, 'p');
    run_again_asked screen_zero = ask_of(0u, RUN_SOURCE_SCREEN, 'p');
    run_again_asked missing = ask_of(PARENT_ID + 5u, RUN_SOURCE_TOOL, 'p');
    fill_ready(&work_row, PARENT_ID, 0u);
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, refused_with(&tool_zero, RUN_ANSWER_UNKNOWN_RUN, 0u));
    CHECK(test, refused_with(&screen_zero, RUN_ANSWER_UNKNOWN_RUN, 0u));
    CHECK(test, refused_with(&missing, RUN_ANSWER_UNKNOWN_RUN, PARENT_ID + 5u));
}

static bool refuses_case(uint8_t answer, uint64_t want_id, uint32_t stored_len, bool store) {
    run_again_asked good = ask_of(PARENT_ID, RUN_SOURCE_SCREEN, 'p');
    return setup_one(&work_row, store, stored_len) && refused_with(&good, answer, want_id);
}

static void t_wrong_state_and_empty_patch_refused(ctest_t *test) {
    run_again_asked bad_hash = ask_of(PARENT_ID, RUN_SOURCE_TOOL, 'q');
    fill_ready(&work_row, PARENT_ID, 0u);
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, refused_with(&bad_hash, RUN_ANSWER_WRONG_STATE, PARENT_ID));
    work_row.patch_bytes = 0u;
    CHECK(test, refuses_case(RUN_ANSWER_WRONG_STATE, PARENT_ID, 0u, false));
    fill_ready(&work_row, PARENT_ID, 0u);
    work_row.phase = RUN_PHASE_PUBLISHED;
    CHECK(test, refuses_case(RUN_ANSWER_WRONG_STATE, PARENT_ID, PATCH_LEN, true));
    work_row.phase = RUN_PHASE_READY;
    work_row.verdict = RUN_PATCH_EMPTY;
    CHECK(test, refuses_case(RUN_ANSWER_WRONG_STATE, PARENT_ID, PATCH_LEN, true));
    work_row.verdict = RUN_PATCH_GOOD;
    work_row.refused = RUN_WHY_SECRET;
    CHECK(test, refuses_case(RUN_ANSWER_WRONG_STATE, PARENT_ID, PATCH_LEN, true));
}

static bool pull_is(uint8_t state) {
    fill_ready(&work_row, PARENT_ID, 0u);
    work_row.phase = RUN_PHASE_PUBLISHED;
    work_row.pull = 7u;
    work_row.pull_state = state;
    return true;
}

static void t_a_published_run_goes_on_until_its_pull_request_ends(ctest_t *test) {
    CHECK(test, pull_is(RUN_PULL_MERGED) && refuses_case(RUN_ANSWER_WRONG_STATE, PARENT_ID, PATCH_LEN, true));
    CHECK(test, pull_is(RUN_PULL_CLOSED) && refuses_case(RUN_ANSWER_WRONG_STATE, PARENT_ID, PATCH_LEN, true));
    CHECK(test, pull_is(RUN_PULL_OPEN) && setup_one(&work_row, true, PATCH_LEN) && order_bench_opened(0u, 1u, 1u));
}

static void t_tries_and_busy_refused_in_order(ctest_t *test) {
    run_again_asked good = ask_of(PARENT_ID, RUN_SOURCE_TOOL, 'p');
    run_again_asked bad_hash = ask_of(PARENT_ID, RUN_SOURCE_TOOL, 'q');
    fill_ready(&work_row, PARENT_ID, RUN_TRIES_MAX);
    fill_ready(&extra_row, OTHER_ID, 0u);
    extra_row.phase = RUN_PHASE_RUNNING;
    CHECK(test, setup_one(&work_row, false, 0u));
    CHECK(test, refused_with(&bad_hash, RUN_ANSWER_WRONG_STATE, PARENT_ID));
    CHECK(test, refused_with(&good, RUN_ANSWER_TRIES, PARENT_ID));
    CHECK(test, order_bench_set_row(1u, &extra_row));
    CHECK(test, refused_with(&good, RUN_ANSWER_TRIES, PARENT_ID));
    work_row.tries = 0u;
    CHECK(test, order_bench_set_row(0u, &work_row));
    CHECK(test, refused_with(&good, RUN_ANSWER_BUSY, OTHER_ID));
}

static void t_gone_when_patch_missing_or_wrong_size(ctest_t *test) {
    fill_ready(&work_row, PARENT_ID, 0u);
    CHECK(test, refuses_case(RUN_ANSWER_GONE, PARENT_ID, 0u, false));
    CHECK(test, refuses_case(RUN_ANSWER_GONE, PARENT_ID, PATCH_LEN - 1u, true));
    CHECK(test, refuses_case(RUN_ANSWER_GONE, PARENT_ID, PATCH_LEN + 1u, true));
}

static bool sent_struct(uint32_t index, uint16_t want_kind, void *into, uint32_t bytes) {
    uint16_t kind = 0;
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent_at(index, &kind, &len);
    if (payload == NULL || kind != want_kind || len != bytes) return false;
    memcpy(into, payload, bytes);
    return true;
}

static void fill_note(void) {
    for (uint32_t index = 0; index < sizeof note_long; index++) {
        note_long[index] = (unsigned char)(' ' + (index % 95u));
    }
}

static bool follows_with_note(const void *note, uint32_t note_bytes, run_answered *answer, run_follows *follows) {
    uint16_t kind = 0;
    uint32_t len = 0;
    const unsigned char *payload;
    run_again_asked asked = ask_of(PARENT_ID, RUN_SOURCE_SCREEN, 'p');
    asked.note_bytes = note_bytes & UINT16_MAX;
    if (order_bench_again(&asked, note, note_bytes) != EVTEST_OK || order_bench_outputs() != 4u) return false;
    if (!sent_struct(0u, RUN_ANSWERED, answer, sizeof *answer)) return false;
    payload = order_bench_sent_at(1u, &kind, &len);
    if (payload == NULL || kind != RUN_FOLLOWS || len != RUN_FOLLOWS_BYTES + note_bytes) return false;
    memcpy(follows, payload, sizeof *follows);
    return memcmp(payload + RUN_FOLLOWS_BYTES, note, note_bytes) == 0;
}

static void t_taken_emits_in_order_with_limits_and_timeout_row(ctest_t *test) {
    run_answered answer;
    run_follows follows;
    run_limits_set limits;
    run_brief_wanted brief;
    fill_ready(&work_row, PARENT_ID, 0u);
    work_row.outcome = RUN_AGENT_TIMEOUT;
    work_row.cause = RUN_AGENT_CAUSE_WALL;
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, follows_with_note("n", 1u, &answer, &follows));
    CHECK(test, sent_struct(2u, RUN_LIMITS_SET, &limits, sizeof limits));
    CHECK(test, sent_struct(3u, RUN_BRIEF_WANTED, &brief, sizeof brief));
    CHECK_EQ_U64(test, answer.answer, RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, answer.verb, RUN_VERB_RETRY);
    CHECK_EQ_U64(test, follows.run_id, answer.run_id);
    CHECK_EQ_U64(test, follows.parent, PARENT_ID);
    CHECK_EQ_U64(test, follows.patch_bytes, PATCH_LEN);
    CHECK_EQ_U64(test, follows.tries, 1u);
    CHECK_EQ_MEM(test, follows.base, sizeof follows.base, work_row.base, sizeof work_row.base);
    CHECK_EQ_MEM(test, follows.patch, sizeof follows.patch, work_row.patch, sizeof work_row.patch);
    CHECK_EQ_U64(test, limits.run_id, answer.run_id);
    CHECK_EQ_U64(test, limits.wall_limit_ms, WALL_MS);
    CHECK_EQ_U64(test, limits.steps, STEP_LIM);
    CHECK_EQ_U64(test, brief.run_id, answer.run_id);
    CHECK_EQ_U64(test, brief.issue, ISSUE);
    CHECK_EQ_U64(test, brief.wall_limit_ms, WALL_MS);
}

static void t_note_of_one_and_max_bytes_kept_unchanged(ctest_t *test) {
    run_answered answer;
    run_follows follows;
    fill_note();
    fill_ready(&work_row, PARENT_ID, 0u);
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, follows_with_note("!", 1u, &answer, &follows) && follows.note_bytes == 1u);
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, follows_with_note(note_long, RUN_NOTE_MAX, &answer, &follows) && follows.note_bytes == RUN_NOTE_MAX);
}

static bool note_is_refused(const char *note, uint32_t note_bytes) {
    run_answered answer;
    run_again_asked asked = ask_of(PARENT_ID, RUN_SOURCE_SCREEN, 'p');
    asked.note_bytes = note_bytes & UINT16_MAX;
    if (!setup_one(&work_row, true, PATCH_LEN)) return false;
    if (order_bench_again(&asked, note, note_bytes) != EVTEST_OK || order_bench_outputs() != 1u) return false;
    if (!sent_struct(0u, RUN_ANSWERED, &answer, sizeof answer)) return false;
    return answer.answer == RUN_ANSWER_REFUSED && answer.run_id == PARENT_ID && answer.verb == RUN_VERB_RETRY;
}

static void t_a_note_that_shows_nothing_starts_nothing(ctest_t *test) {
    run_answered answer;
    run_follows follows;
    fill_ready(&work_row, PARENT_ID, 0u);
    CHECK(test, note_is_refused(" \n\t", 3u));
    CHECK(test, note_is_refused("\xE2\x80\x8B", 3u));
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, follows_with_note("\xE2\x80\x8B!", 4u, &answer, &follows));
}

static bool step_follow_ready(uint64_t parent_id, uint8_t want_tries, uint64_t *new_id) {
    run_again_asked asked = ask_of(parent_id, RUN_SOURCE_TOOL, 'p');
    run_answered answer;
    run_follows follows;
    uint16_t kind = 0;
    uint32_t len = 0;
    const unsigned char *payload;
    if (order_bench_again(&asked, "n", 1u) != EVTEST_OK || order_bench_outputs() != 4u) return false;
    if (!sent_struct(0u, RUN_ANSWERED, &answer, sizeof answer)) return false;
    payload = order_bench_sent_at(1u, &kind, &len);
    if (payload == NULL || kind != RUN_FOLLOWS || len != RUN_FOLLOWS_BYTES + 1u) return false;
    memcpy(&follows, payload, sizeof follows);
    if (answer.answer != RUN_ANSWER_TAKEN || follows.parent != parent_id || follows.tries != want_tries) return false;
    fill_ready(&extra_row, answer.run_id, follows.tries);
    extra_row.parent = follows.parent;
    *new_id = answer.run_id;
    return order_bench_set_row(order_bench_ledger()->used - 1u, &extra_row);
}

static void t_three_follow_ups_then_refused_and_retry_resets(ctest_t *test) {
    uint64_t ids[3] = {0};
    run_again_asked fourth;
    run_answered answer;
    const run_ledger_row *retried;
    fill_ready(&work_row, PARENT_ID, 0u);
    CHECK(test, setup_one(&work_row, true, PATCH_LEN));
    CHECK(test, step_follow_ready(PARENT_ID, 1u, &ids[0]));
    CHECK(test, step_follow_ready(ids[0], 2u, &ids[1]));
    CHECK(test, step_follow_ready(ids[1], 3u, &ids[2]));
    fourth = ask_of(ids[2], RUN_SOURCE_TOOL, 'p');
    CHECK(test, refused_with(&fourth, RUN_ANSWER_TRIES, ids[2]));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_RETRY, ids[2], 0u), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer));
    CHECK_EQ_U64(test, answer.answer, RUN_ANSWER_TAKEN);
    retried = run_ledger_find(order_bench_ledger(), answer.run_id);
    CHECK(test, retried != NULL);
    if (retried == NULL) return;
    CHECK_EQ_U64(test, retried->parent, 0u);
    CHECK_EQ_U64(test, retried->tries, 0u);
}

static bool publish_is(uint8_t source, uint8_t want_answer, uint64_t want_id) {
    run_asked asked = {.call_seq = CALL_SEQ, .run_id = PARENT_ID, .verb = RUN_VERB_PUBLISH, .source = source};
    run_answered answer;
    uint16_t kind = 0;
    uint32_t len = 0;
    const unsigned char *payload;
    if (order_bench_ask(&asked) != EVTEST_OK) return false;
    payload = order_bench_sent_at(0u, &kind, &len);
    if (payload == NULL || kind != RUN_ANSWERED || len != sizeof answer) return false;
    memcpy(&answer, payload, sizeof answer);
    return answer.answer == want_answer && answer.run_id == want_id && answer.source == source;
}

static void check_publish_blocked(ctest_t *test, uint8_t source) {
    static const uint8_t working[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING};
    static const uint8_t ended[] = {RUN_PHASE_READY, RUN_PHASE_FAILED, RUN_PHASE_DISCARDED};
    fill_ready(&work_row, PARENT_ID, 0u);
    fill_ready(&extra_row, OTHER_ID, 1u);
    extra_row.parent = PARENT_ID;
    CHECK(test, setup_one(&work_row, true, PATCH_LEN) && order_bench_opened(0u, 1u, 1u));
    for (uint32_t index = 0; index < sizeof working; index++) {
        extra_row.phase = working[index];
        CHECK(test, order_bench_set_row(1u, &extra_row) && publish_is(source, RUN_ANSWER_BUSY, OTHER_ID));
        CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    }
    for (uint32_t index = 0; index < sizeof ended; index++) {
        extra_row.phase = ended[index];
        CHECK(test, order_bench_set_row(0u, &work_row) && order_bench_set_row(1u, &extra_row));
        CHECK(test, publish_is(source, RUN_ANSWER_TAKEN, PARENT_ID));
    }
}

static void t_publish_on_parent_blocked_until_follow_up_ends(ctest_t *test) {
    check_publish_blocked(test, RUN_SOURCE_SCREEN);
    check_publish_blocked(test, RUN_SOURCE_TOOL);
}

static bool setup_three(void) {
    fill_ready(&work_row, PARENT_ID, 0u);
    if (!setup_one(&work_row, true, PATCH_LEN) || !order_bench_opened(0u, 1u, 1u)) return false;
    fill_ready(&extra_row, OTHER_ID, 1u);
    extra_row.parent = PARENT_ID;
    if (!order_bench_set_row(1u, &extra_row)) return false;
    fill_ready(&extra_row, THIRD_ID, 2u);
    extra_row.parent = OTHER_ID;
    return true;
}

static bool third_in(uint8_t phase) {
    extra_row.phase = phase;
    return order_bench_set_row(2u, &extra_row);
}

static void check_first_of_three(ctest_t *test, uint8_t source) {
    static const uint8_t busy[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING, RUN_PHASE_PUBLISHING};
    CHECK(test, setup_three());
    for (uint32_t index = 0; index < sizeof busy; index++) {
        CHECK(test, third_in(busy[index]) && publish_is(source, RUN_ANSWER_BUSY, THIRD_ID));
        CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    }
    CHECK(test, third_in(RUN_PHASE_PUBLISHED) && publish_is(source, RUN_ANSWER_WRONG_STATE, PARENT_ID));
    CHECK(test, third_in(RUN_PHASE_FAILED) && publish_is(source, RUN_ANSWER_TAKEN, PARENT_ID));
}

static void t_the_first_of_three_waits_for_the_last(ctest_t *test) {
    check_first_of_three(test, RUN_SOURCE_SCREEN);
    check_first_of_three(test, RUN_SOURCE_TOOL);
}

CTEST_SUITE("run_order_follow",
            {"the_first_of_three_waits_for_the_last", t_the_first_of_three_waits_for_the_last},
            {"unknown_run_and_zero_id_refused", t_unknown_run_and_zero_id_refused},
            {"wrong_state_and_empty_patch_refused", t_wrong_state_and_empty_patch_refused},
            {"a_published_run_goes_on_until_its_pull_request_ends", t_a_published_run_goes_on_until_its_pull_request_ends},
            {"tries_and_busy_refused_in_order", t_tries_and_busy_refused_in_order},
            {"gone_when_patch_missing_or_wrong_size", t_gone_when_patch_missing_or_wrong_size},
            {"taken_emits_in_order_with_limits_and_timeout_row", t_taken_emits_in_order_with_limits_and_timeout_row},
            {"note_of_one_and_max_bytes_kept_unchanged", t_note_of_one_and_max_bytes_kept_unchanged},
            {"a_note_that_shows_nothing_starts_nothing", t_a_note_that_shows_nothing_starts_nothing},
            {"three_follow_ups_then_refused_and_retry_resets", t_three_follow_ups_then_refused_and_retry_resets},
            {"publish_on_parent_blocked_until_follow_up_ends", t_publish_on_parent_blocked_until_follow_up_ends})
