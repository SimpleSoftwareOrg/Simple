#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_state desk_ask_audit_shape_state;
static desk_ask_state desk_ask_audit_shape_saved;
static unsigned char desk_ask_audit_shape_payload[1024];

static bool desk_ask_audit_shape_unapplied_bumped(void) {
    uint32_t before = desk_ask_audit_shape_saved.unapplied;
    uint32_t after = desk_ask_audit_shape_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_ask_audit_shape_state.unapplied = before;
    same = memcmp(&desk_ask_audit_shape_saved, &desk_ask_audit_shape_state,
                  sizeof desk_ask_audit_shape_state) == 0;
    desk_ask_audit_shape_state.unapplied = after;
    return same;
}

static void desk_ask_audit_shape_expect(ctest_t *test, uint16_t kind, uint32_t len) {
    ev_head head = {.kind = kind, .len = len, .seq = 1u};
    bool result;
    desk_ask_init(&desk_ask_audit_shape_state);
    memcpy(&desk_ask_audit_shape_saved, &desk_ask_audit_shape_state,
           sizeof desk_ask_audit_shape_state);
    memset(desk_ask_audit_shape_payload, 0, sizeof desk_ask_audit_shape_payload);
    result = desk_ask_fold(&desk_ask_audit_shape_state, &head, desk_ask_audit_shape_payload);
    CHECK(test, !result);
    CHECK(test, desk_ask_audit_shape_unapplied_bumped());
}

static void t_desk_ask_audit_shape_caller_set_7(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_DESK_CALLER_SET, 7u);
}

static void t_desk_ask_audit_shape_site_set_7(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_DESK_SITE_SET, 7u);
}

static void t_desk_ask_audit_shape_lease_minutes_7(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_DESK_LEASE_MINUTES_SET, 7u);
}

static void t_desk_ask_audit_shape_job_claimed_39(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_JOB_CLAIMED, 39u);
}

static void t_desk_ask_audit_shape_lease_renewed_39(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_LEASE_RENEWED, 39u);
}

static void t_desk_ask_audit_shape_lease_expired_55(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_LEASE_EXPIRED, 55u);
}

static void t_desk_ask_audit_shape_desk_audited_31(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_DESK_AUDITED, 31u);
}

static void t_desk_ask_audit_shape_blob_audited_31(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_DESK_BLOB_AUDITED, 31u);
}

static void t_desk_ask_audit_shape_reported_55(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_JOB_REPORTED, 55u);
}

static void t_desk_ask_audit_shape_reported_825(ctest_t *test) {
    desk_ask_audit_shape_expect(test, ASSIST_JOB_REPORTED, 825u);
}

CTEST_SUITE("desk_ask_audit_shape",
            {"shape_caller_set_7", t_desk_ask_audit_shape_caller_set_7},
            {"shape_site_set_7", t_desk_ask_audit_shape_site_set_7},
            {"shape_lease_minutes_7", t_desk_ask_audit_shape_lease_minutes_7},
            {"shape_job_claimed_39", t_desk_ask_audit_shape_job_claimed_39},
            {"shape_lease_renewed_39", t_desk_ask_audit_shape_lease_renewed_39},
            {"shape_lease_expired_55", t_desk_ask_audit_shape_lease_expired_55},
            {"shape_desk_audited_31", t_desk_ask_audit_shape_desk_audited_31},
            {"shape_blob_audited_31", t_desk_ask_audit_shape_blob_audited_31},
            {"shape_reported_55", t_desk_ask_audit_shape_reported_55},
            {"shape_reported_825", t_desk_ask_audit_shape_reported_825})
