#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_fold_alerted_state;
static assist_manual_alerted manual_refusal_fold_alerted_event;
static ev_head manual_refusal_fold_alerted_head;
static uint8_t manual_refusal_fold_alerted_pub[ASSIST_ID_BYTES];

static void manual_refusal_fold_alerted_fill_event(void) {
    memset(&manual_refusal_fold_alerted_event, 0, sizeof manual_refusal_fold_alerted_event);
    manual_fx_fill_id(manual_refusal_fold_alerted_event.pub_id, 31);
    manual_refusal_fold_alerted_event.due_utc = 1700000000;
    manual_refusal_fold_alerted_event.revision = 1;
    manual_refusal_fold_alerted_event.channel = 6;
}

static void manual_refusal_fold_alerted_prepare(void) {
    manual_fx_state_begin(&manual_refusal_fold_alerted_state);
    manual_fx_state_mark(&manual_refusal_fold_alerted_state);
    manual_refusal_fold_alerted_fill_event();
    manual_refusal_fold_alerted_head = (ev_head){.kind = ASSIST_MANUAL_ALERTED,
                                                 .len = sizeof manual_refusal_fold_alerted_event};
}

static void manual_refusal_fold_alerted_check(ctest_t *test) {
    CHECK(test, manual_fold(&manual_refusal_fold_alerted_state.value, &manual_refusal_fold_alerted_head,
                            &manual_refusal_fold_alerted_event));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_alerted_state, 1));
}

static void manual_refusal_fold_alerted_open_one(void) {
    manual_fx_spec spec = {.seed = 32, .channel = 6, .due_utc = 1700000000};
    manual_fx_state_begin(&manual_refusal_fold_alerted_state);
    (void)manual_fx_open_and_fold(&manual_refusal_fold_alerted_state.value, &spec,
                                 manual_refusal_fold_alerted_pub);
    manual_fx_state_mark(&manual_refusal_fold_alerted_state);
    manual_refusal_fold_alerted_fill_event();
    memcpy(manual_refusal_fold_alerted_event.pub_id, manual_refusal_fold_alerted_pub, ASSIST_ID_BYTES);
    manual_refusal_fold_alerted_head = (ev_head){.kind = ASSIST_MANUAL_ALERTED,
                                                 .len = sizeof manual_refusal_fold_alerted_event};
}

static void t_alerted_fold_refuses_channel_out_of_range(ctest_t *test) {
    manual_refusal_fold_alerted_prepare();
    manual_refusal_fold_alerted_event.channel = 0;
    manual_refusal_fold_alerted_check(test);
    manual_refusal_fold_alerted_prepare();
    manual_refusal_fold_alerted_event.channel = 17;
    manual_refusal_fold_alerted_check(test);
}

static void t_alerted_fold_refuses_revision_zero(ctest_t *test) {
    manual_refusal_fold_alerted_prepare();
    manual_refusal_fold_alerted_event.revision = 0;
    manual_refusal_fold_alerted_check(test);
}

static void t_alerted_fold_refuses_zero_pub_id(ctest_t *test) {
    manual_refusal_fold_alerted_prepare();
    memset(manual_refusal_fold_alerted_event.pub_id, 0, ASSIST_ID_BYTES);
    manual_refusal_fold_alerted_check(test);
}

static void t_alerted_fold_refuses_reserved_nonzero(ctest_t *test) {
    manual_refusal_fold_alerted_prepare();
    manual_refusal_fold_alerted_event.reserved[0] = 1;
    manual_refusal_fold_alerted_check(test);
}

static void t_alerted_fold_refuses_unknown_pub_id(ctest_t *test) {
    manual_refusal_fold_alerted_prepare();
    manual_refusal_fold_alerted_check(test);
}

static void t_alerted_fold_refuses_channel_mismatch(ctest_t *test) {
    manual_refusal_fold_alerted_open_one();
    manual_refusal_fold_alerted_event.channel = 7;
    manual_refusal_fold_alerted_check(test);
}

static void t_alerted_fold_refuses_revision_mismatch(ctest_t *test) {
    manual_refusal_fold_alerted_open_one();
    manual_refusal_fold_alerted_event.revision = 2;
    manual_refusal_fold_alerted_check(test);
}

CTEST_SUITE("manual_refusal_fold_alerted",
            {"alerted_fold_refuses_channel_out_of_range", t_alerted_fold_refuses_channel_out_of_range},
            {"alerted_fold_refuses_revision_zero", t_alerted_fold_refuses_revision_zero},
            {"alerted_fold_refuses_zero_pub_id", t_alerted_fold_refuses_zero_pub_id},
            {"alerted_fold_refuses_reserved_nonzero", t_alerted_fold_refuses_reserved_nonzero},
            {"alerted_fold_refuses_unknown_pub_id", t_alerted_fold_refuses_unknown_pub_id},
            {"alerted_fold_refuses_channel_mismatch", t_alerted_fold_refuses_channel_mismatch},
            {"alerted_fold_refuses_revision_mismatch", t_alerted_fold_refuses_revision_mismatch})
