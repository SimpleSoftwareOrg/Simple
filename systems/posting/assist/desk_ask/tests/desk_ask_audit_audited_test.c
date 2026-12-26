#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_state desk_ask_audit_audited_state;
static desk_ask_state desk_ask_audit_audited_saved;

static void desk_ask_audit_audited_reset(void) {
    desk_ask_init(&desk_ask_audit_audited_state);
    memcpy(&desk_ask_audit_audited_saved, &desk_ask_audit_audited_state,
           sizeof desk_ask_audit_audited_state);
}

static bool desk_ask_audit_audited_unapplied_bumped(void) {
    uint32_t before = desk_ask_audit_audited_saved.unapplied;
    uint32_t after = desk_ask_audit_audited_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_ask_audit_audited_state.unapplied = before;
    same = memcmp(&desk_ask_audit_audited_saved, &desk_ask_audit_audited_state,
                  sizeof desk_ask_audit_audited_state) == 0;
    desk_ask_audit_audited_state.unapplied = after;
    return same;
}

static bool desk_ask_audit_audited_state_same(void) {
    return memcmp(&desk_ask_audit_audited_saved, &desk_ask_audit_audited_state,
                  sizeof desk_ask_audit_audited_state) == 0;
}

static void desk_ask_audit_audited_expect(ctest_t *test, uint16_t kind,
                                          const void *payload, uint32_t len) {
    ev_head head = {.kind = kind, .len = len, .seq = 1u};
    bool result;
    desk_ask_audit_audited_reset();
    result = desk_ask_fold(&desk_ask_audit_audited_state, &head, payload);
    CHECK(test, result);
    CHECK(test, desk_ask_audit_audited_unapplied_bumped());
}

static assist_desk_audited desk_ask_audit_audited_base(void) {
    assist_desk_audited item = {.call_conn = 1u, .person = 77u, .action = 0u,
                                .caller = 2u, .outcome = 1u, .reason = 0u};
    return item;
}

static assist_desk_blob_audited desk_ask_audit_audited_blob_base(void) {
    assist_desk_blob_audited item = {.call_conn = 1u, .person = 77u, .action = 0u,
                                     .caller = 2u, .outcome = 1u, .reason = 0u};
    return item;
}

static void t_desk_ask_audit_audited_action_four(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    item.action = 4u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_caller_six(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    item.caller = 6u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_workers_kept(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    assist_desk_blob_audited blob = desk_ask_audit_audited_blob_base();
    ev_head head = {.kind = ASSIST_DESK_AUDITED, .len = sizeof item, .seq = 1u};
    ev_head blob_head = {.kind = ASSIST_DESK_BLOB_AUDITED, .len = sizeof blob, .seq = 1u};
    desk_ask_audit_audited_reset();
    for (uint8_t caller = 4u; caller <= 5u; caller++) {
        item.caller = caller;
        blob.caller = caller;
        CHECK(test, desk_ask_fold(&desk_ask_audit_audited_state, &head, &item));
        CHECK(test, desk_ask_fold(&desk_ask_audit_audited_state, &blob_head, &blob));
    }
    CHECK_EQ_U64(test, desk_ask_audit_audited_state.unapplied, 0u);
}

static void t_desk_ask_audit_audited_outcome_zero(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    item.outcome = 0u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_outcome_five(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    item.outcome = 5u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_reason_sixteen(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    item.reason = 16u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_blob_action_one(ctest_t *test) {
    assist_desk_blob_audited item = desk_ask_audit_audited_blob_base();
    item.action = 1u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_BLOB_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_blob_caller_six(ctest_t *test) {
    assist_desk_blob_audited item = desk_ask_audit_audited_blob_base();
    item.caller = 6u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_BLOB_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_blob_outcome_zero(ctest_t *test) {
    assist_desk_blob_audited item = desk_ask_audit_audited_blob_base();
    item.outcome = 0u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_BLOB_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_blob_outcome_five(ctest_t *test) {
    assist_desk_blob_audited item = desk_ask_audit_audited_blob_base();
    item.outcome = 5u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_BLOB_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_audited_blob_reason_sixteen(ctest_t *test) {
    assist_desk_blob_audited item = desk_ask_audit_audited_blob_base();
    item.reason = 16u;
    desk_ask_audit_audited_expect(test, ASSIST_DESK_BLOB_AUDITED, &item, sizeof item);
}

static void t_desk_ask_audit_fold_null_state(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    ev_head head = {.kind = ASSIST_DESK_AUDITED, .len = sizeof item, .seq = 1u};
    CHECK(test, !desk_ask_fold(NULL, &head, &item));
}

static void t_desk_ask_audit_fold_null_head(ctest_t *test) {
    assist_desk_audited item = desk_ask_audit_audited_base();
    desk_ask_audit_audited_reset();
    CHECK(test, !desk_ask_fold(&desk_ask_audit_audited_state, NULL, &item));
    CHECK(test, desk_ask_audit_audited_state_same());
}

static void t_desk_ask_audit_fold_null_payload(ctest_t *test) {
    ev_head head = {.kind = ASSIST_DESK_AUDITED, .len = ASSIST_DESK_AUDITED_BYTES, .seq = 1u};
    desk_ask_audit_audited_reset();
    CHECK(test, !desk_ask_fold(&desk_ask_audit_audited_state, &head, NULL));
    CHECK(test, desk_ask_audit_audited_state_same());
}

static void t_desk_ask_audit_fold_unknown_kind(ctest_t *test) {
    unsigned char payload[8] = {0};
    ev_head head = {.kind = 65535u, .len = sizeof payload, .seq = 1u};
    desk_ask_audit_audited_reset();
    CHECK(test, !desk_ask_fold(&desk_ask_audit_audited_state, &head, payload));
    CHECK(test, desk_ask_audit_audited_unapplied_bumped());
}

CTEST_SUITE("desk_ask_audit_audited",
            {"audited_action_four", t_desk_ask_audit_audited_action_four},
            {"audited_caller_six", t_desk_ask_audit_audited_caller_six},
            {"audited_workers_kept", t_desk_ask_audit_audited_workers_kept},
            {"audited_outcome_zero", t_desk_ask_audit_audited_outcome_zero},
            {"audited_outcome_five", t_desk_ask_audit_audited_outcome_five},
            {"audited_reason_sixteen", t_desk_ask_audit_audited_reason_sixteen},
            {"audited_blob_action_one", t_desk_ask_audit_audited_blob_action_one},
            {"audited_blob_caller_six", t_desk_ask_audit_audited_blob_caller_six},
            {"audited_blob_outcome_zero", t_desk_ask_audit_audited_blob_outcome_zero},
            {"audited_blob_outcome_five", t_desk_ask_audit_audited_blob_outcome_five},
            {"audited_blob_reason_sixteen", t_desk_ask_audit_audited_blob_reason_sixteen},
            {"fold_null_state", t_desk_ask_audit_fold_null_state},
            {"fold_null_head", t_desk_ask_audit_fold_null_head},
            {"fold_null_payload", t_desk_ask_audit_fold_null_payload},
            {"fold_unknown_kind", t_desk_ask_audit_fold_unknown_kind})
