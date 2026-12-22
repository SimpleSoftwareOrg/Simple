#include <string.h>

#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static drafting_state drafting_audit_saved_state;
static drafting_state drafting_audit_compare_state;

void drafting_audit_snapshot(const drafting_state *state) {
    memcpy(&drafting_audit_saved_state, state, sizeof drafting_audit_saved_state);
}

bool drafting_audit_state_equal(const drafting_state *state) {
    return memcmp(state, &drafting_audit_saved_state, sizeof drafting_audit_saved_state) == 0;
}

bool drafting_audit_state_only_unapplied(const drafting_state *state) {
    if (state->unapplied != drafting_audit_saved_state.unapplied + 1u) return false;
    memcpy(&drafting_audit_compare_state, state, sizeof drafting_audit_compare_state);
    drafting_audit_compare_state.unapplied = drafting_audit_saved_state.unapplied;
    return memcmp(&drafting_audit_compare_state, &drafting_audit_saved_state,
                  sizeof drafting_audit_saved_state) == 0;
}

bool drafting_audit_fold_raw(drafting_state *state, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    return drafting_fold(state, &head, payload);
}

void drafting_audit_drop(ctest_t *test, drafting_state *state, const drafting_audit_case *event) {
    drafting_audit_snapshot(state);
    CHECK(test, drafting_audit_fold_raw(state, event->kind, event->len, event->payload));
    CHECK(test, drafting_audit_state_only_unapplied(state));
}

void drafting_audit_unhandled(ctest_t *test, drafting_state *state, const drafting_audit_case *event) {
    drafting_audit_snapshot(state);
    CHECK(test, !drafting_audit_fold_raw(state, event->kind, event->len, event->payload));
    CHECK(test, drafting_audit_state_equal(state));
}

void drafting_audit_accept(ctest_t *test, drafting_state *state, const drafting_audit_case *event) {
    uint32_t before;
    drafting_audit_snapshot(state);
    before = drafting_audit_saved_state.unapplied;
    CHECK(test, drafting_audit_fold_raw(state, event->kind, event->len, event->payload));
    CHECK_EQ_U64(test, state->unapplied, before);
}

void drafting_audit_bench_open(ctest_t *test) {
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_tick(0), EVTEST_OK);
    drafting_bench_forget();
}

void drafting_audit_expect_bench_dropped(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    const drafting_state *state = drafting_bench_state();
    drafting_audit_snapshot(state);
    CHECK_EQ_I64(test, drafting_bench_deliver(kind, payload, len), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
    CHECK(test, drafting_audit_state_only_unapplied(state));
}

void drafting_audit_expect_bench_layout_refused(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    const drafting_state *state = drafting_bench_state();
    drafting_audit_snapshot(state);
    CHECK_EQ_I64(test, drafting_bench_deliver(kind, payload, len), EVTEST_INVALID);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
    CHECK(test, drafting_audit_state_equal(state));
}

void drafting_audit_fill_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[12] = (uint8_t)(number >> 24);
    out[13] = (uint8_t)(number >> 16);
    out[14] = (uint8_t)(number >> 8);
    out[15] = (uint8_t)number;
}

void drafting_audit_fill_bytes(char *out, size_t len, char value) {
    memset(out, (int)(unsigned char)value, len);
}
