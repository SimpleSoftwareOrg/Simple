#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_fold_shape_state;
static unsigned char manual_refusal_fold_shape_payload[600];

static void manual_refusal_fold_shape_begin(void) {
    manual_fx_state_begin(&manual_refusal_fold_shape_state);
    manual_fx_state_mark(&manual_refusal_fold_shape_state);
    memset(manual_refusal_fold_shape_payload, 0, sizeof manual_refusal_fold_shape_payload);
}

static void t_fold_refuses_null_state(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_OPENED, .len = sizeof(assist_manual_opened)};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(NULL, &head, manual_refusal_fold_shape_payload));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_fold_shape_state));
}

static void t_fold_refuses_null_head(ctest_t *test) {
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, NULL,
                            manual_refusal_fold_shape_payload));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_fold_shape_state));
}

static void t_fold_refuses_null_payload_with_length(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_OPENED, .len = sizeof(assist_manual_opened)};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_fold_shape_state));
}

static void t_fold_refuses_unknown_kind(ctest_t *test) {
    ev_head head = {.kind = 0, .len = 0};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head, NULL));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_shape_state, 1));
}

static void t_fold_refuses_link_length_below_fixed(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_LINK_RECORDED, .len = 31};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head,
                            manual_refusal_fold_shape_payload));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_shape_state, 1));
}

static void t_fold_refuses_link_length_above_tail(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_LINK_RECORDED, .len = 545};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head,
                            manual_refusal_fold_shape_payload));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_shape_state, 1));
}

static void t_fold_refuses_opened_wrong_length(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_OPENED, .len = 0};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head, NULL));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_shape_state, 1));
}

static void t_fold_refuses_closed_wrong_length(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_CLOSED, .len = 0};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head, NULL));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_shape_state, 1));
}

static void t_fold_refuses_alerted_wrong_length(ctest_t *test) {
    ev_head head = {.kind = ASSIST_MANUAL_ALERTED, .len = 0};
    manual_refusal_fold_shape_begin();
    CHECK(test, !manual_fold(&manual_refusal_fold_shape_state.value, &head, NULL));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_shape_state, 1));
}

CTEST_SUITE("manual_refusal_fold_shape",
            {"fold_refuses_null_state", t_fold_refuses_null_state},
            {"fold_refuses_null_head", t_fold_refuses_null_head},
            {"fold_refuses_null_payload_with_length", t_fold_refuses_null_payload_with_length},
            {"fold_refuses_unknown_kind", t_fold_refuses_unknown_kind},
            {"fold_refuses_link_length_below_fixed", t_fold_refuses_link_length_below_fixed},
            {"fold_refuses_link_length_above_tail", t_fold_refuses_link_length_above_tail},
            {"fold_refuses_opened_wrong_length", t_fold_refuses_opened_wrong_length},
            {"fold_refuses_closed_wrong_length", t_fold_refuses_closed_wrong_length},
            {"fold_refuses_alerted_wrong_length", t_fold_refuses_alerted_wrong_length})
