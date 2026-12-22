#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_fold_opened_state;
static assist_manual_opened manual_refusal_fold_opened_event;
static ev_head manual_refusal_fold_opened_head;
static uint8_t manual_refusal_fold_opened_pub[ASSIST_ID_BYTES];

static void manual_refusal_fold_opened_fill_event(void) {
    memset(&manual_refusal_fold_opened_event, 0, sizeof manual_refusal_fold_opened_event);
    manual_fx_fill_id(manual_refusal_fold_opened_event.pub_id, 1);
    manual_fx_fill_id(manual_refusal_fold_opened_event.post_id, 2);
    manual_refusal_fold_opened_event.due_utc = 1700000000;
    manual_refusal_fold_opened_event.revision = 1;
    manual_refusal_fold_opened_event.attempt = 0;
    manual_refusal_fold_opened_event.channel = 6;
    manual_fx_fill_hash(manual_refusal_fold_opened_event.approval_hash, 3);
}

static void manual_refusal_fold_opened_prepare(void) {
    manual_fx_state_begin(&manual_refusal_fold_opened_state);
    manual_fx_state_mark(&manual_refusal_fold_opened_state);
    manual_refusal_fold_opened_fill_event();
    manual_refusal_fold_opened_head = (ev_head){.kind = ASSIST_MANUAL_OPENED,
                                                .len = sizeof manual_refusal_fold_opened_event};
}

static void manual_refusal_fold_opened_check(ctest_t *test) {
    CHECK(test, manual_fold(&manual_refusal_fold_opened_state.value, &manual_refusal_fold_opened_head,
                            &manual_refusal_fold_opened_event));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_opened_state, 1));
}

static void t_opened_fold_refuses_channel_out_of_range(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    manual_refusal_fold_opened_event.channel = 0;
    manual_refusal_fold_opened_check(test);
    manual_refusal_fold_opened_prepare();
    manual_refusal_fold_opened_event.channel = 17;
    manual_refusal_fold_opened_check(test);
}

static void t_opened_fold_refuses_revision_zero(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    manual_refusal_fold_opened_event.revision = 0;
    manual_refusal_fold_opened_check(test);
}

static void t_opened_fold_refuses_attempt_above_max(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    manual_refusal_fold_opened_event.attempt = 101;
    manual_refusal_fold_opened_check(test);
}

static void t_opened_fold_refuses_reserved_nonzero(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    manual_refusal_fold_opened_event.reserved = 1;
    manual_refusal_fold_opened_check(test);
}

static void t_opened_fold_refuses_zero_pub_id(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    memset(manual_refusal_fold_opened_event.pub_id, 0, ASSIST_ID_BYTES);
    manual_refusal_fold_opened_check(test);
}

static void t_opened_fold_refuses_zero_post_id(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    memset(manual_refusal_fold_opened_event.post_id, 0, ASSIST_ID_BYTES);
    manual_refusal_fold_opened_check(test);
}

static void t_opened_fold_refuses_zero_approval_hash(ctest_t *test) {
    manual_refusal_fold_opened_prepare();
    memset(manual_refusal_fold_opened_event.approval_hash, 0, ASSIST_HASH_BYTES);
    manual_refusal_fold_opened_check(test);
}

static void manual_refusal_fold_opened_fill_cap(void) {
    int64_t due_utc = 1000;
    manual_fx_state_begin(&manual_refusal_fold_opened_state);
    for (uint8_t seed = 1; seed <= 64; seed++) {
        manual_fx_spec spec = {.seed = seed, .channel = 6, .due_utc = due_utc};
        (void)manual_fx_open_and_fold(&manual_refusal_fold_opened_state.value, &spec,
                                     manual_refusal_fold_opened_pub);
        due_utc += 100;
    }
    manual_fx_state_mark(&manual_refusal_fold_opened_state);
}

static void t_opened_fold_refuses_when_open_cap_full(ctest_t *test) {
    manual_refusal_fold_opened_fill_cap();
    manual_refusal_fold_opened_fill_event();
    manual_fx_fill_id(manual_refusal_fold_opened_event.pub_id, 99);
    manual_refusal_fold_opened_head = (ev_head){.kind = ASSIST_MANUAL_OPENED,
                                                .len = sizeof manual_refusal_fold_opened_event};
    CHECK(test, manual_fold(&manual_refusal_fold_opened_state.value, &manual_refusal_fold_opened_head,
                            &manual_refusal_fold_opened_event));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_opened_state, 1));
    CHECK_EQ_U64(test, manual_open_count(&manual_refusal_fold_opened_state.value), 64);
}

CTEST_SUITE("manual_refusal_fold_opened",
            {"opened_fold_refuses_channel_out_of_range", t_opened_fold_refuses_channel_out_of_range},
            {"opened_fold_refuses_revision_zero", t_opened_fold_refuses_revision_zero},
            {"opened_fold_refuses_attempt_above_max", t_opened_fold_refuses_attempt_above_max},
            {"opened_fold_refuses_reserved_nonzero", t_opened_fold_refuses_reserved_nonzero},
            {"opened_fold_refuses_zero_pub_id", t_opened_fold_refuses_zero_pub_id},
            {"opened_fold_refuses_zero_post_id", t_opened_fold_refuses_zero_post_id},
            {"opened_fold_refuses_zero_approval_hash", t_opened_fold_refuses_zero_approval_hash},
            {"opened_fold_refuses_when_open_cap_full", t_opened_fold_refuses_when_open_cap_full})
