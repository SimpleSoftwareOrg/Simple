#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/assist/catalog/assist_catalog.h"

enum { PAYLOAD_CAP = 56 + 768 + 1 };

static unsigned char payload[PAYLOAD_CAP];

static void t_kinds_and_scope_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, ASSIST_SCOPE, 4);
    CHECK_EQ_U64(test, ASSIST_ENTRIES, 26);
    CHECK_EQ_U64(test, ASSIST_LIBRARIES, 4);
    CHECK_EQ_U64(test, ASSIST_JOB_OPENED, 16384);
    CHECK_EQ_U64(test, ASSIST_JOB_CLAIMED, 16385);
    CHECK_EQ_U64(test, ASSIST_LEASE_EXPIRED, 16386);
    CHECK_EQ_U64(test, ASSIST_JOB_REPORTED, 16387);
    CHECK_EQ_U64(test, ASSIST_REJECTED, 16388);
    CHECK_EQ_U64(test, ASSIST_PLAYBOOK_SET, 16389);
    CHECK_EQ_U64(test, ASSIST_MANUAL_OPENED, 16390);
    CHECK_EQ_U64(test, ASSIST_MANUAL_LINK_RECORDED, 16391);
    CHECK_EQ_U64(test, ASSIST_MANUAL_CLOSED, 16392);
    CHECK_EQ_U64(test, ASSIST_MANUAL_ALERTED, 16393);
    CHECK_EQ_U64(test, ASSIST_CLOCK_TICK, 16394);
    CHECK_EQ_U64(test, ASSIST_CLOCK_WAKE, 16395);
    CHECK_EQ_U64(test, ASSIST_IO_BLOB_PART, 16405);
    CHECK_EQ_U64(test, ASSIST_IO_BLOB_CLOSE, 16406);
    CHECK_EQ_U64(test, ASSIST_IO_BLOB_STORED, 16407);
    CHECK_EQ_U64(test, ASSIST_MANUAL_AUDITED, 16408);
    CHECK_EQ_U64(test, ASSIST_DESK_BLOB_AUDITED, 16409);
    CHECK_EQ_U64(test, ASSIST_DESK_TOOL_BLOB, 12);
    CHECK_EQ_U64(test, ASSIST_DESK_BLOB_ACTION, 0);
    CHECK_EQ_U64(test, ASSIST_MANUAL_TOOL_FIRST, 8);
    CHECK_EQ_U64(test, ASSIST_MANUAL_TOOLS, 4);
    CHECK_EQ_U64(test, ASSIST_MANUAL_TOOL_LAST, 11);
}

static void t_results_and_stop_reasons_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, ASSIST_RESULT_LIVE, 1);
    CHECK_EQ_U64(test, ASSIST_RESULT_FAILED, 2);
    CHECK_EQ_U64(test, ASSIST_RESULT_UNKNOWN, 3);
    CHECK_EQ_U64(test, ASSIST_RESULT_STOPPED, 4);
    CHECK_EQ_U64(test, ASSIST_STOP_NONE, 0);
    CHECK_EQ_U64(test, ASSIST_STOP_PLAYBOOK, 1);
    CHECK_EQ_U64(test, ASSIST_STOP_LOCKED, 2);
    CHECK_EQ_U64(test, ASSIST_STOP_PRECOND, 3);
    CHECK_EQ_U64(test, ASSIST_STOP_SIGNIN, 4);
    CHECK_EQ_U64(test, ASSIST_STOP_BLOCKER, 5);
    CHECK_EQ_U64(test, ASSIST_STOP_CONTROL, 6);
    CHECK_EQ_U64(test, ASSIST_STOP_SCREEN, 7);
    CHECK_EQ_U64(test, ASSIST_STOP_PREVIEW, 8);
    CHECK_EQ_U64(test, ASSIST_STOP_GATE, 9);
    CHECK_EQ_U64(test, ASSIST_STOP_MODEL_BAD_REPLY, 10);
    CHECK_EQ_U64(test, ASSIST_STOP_IO, 11);
}

static void t_rejected_reasons_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, ASSIST_REJECTED_FULL, 1);
    CHECK_EQ_U64(test, ASSIST_REJECTED_UNAUTHORIZED, 2);
    CHECK_EQ_U64(test, ASSIST_REJECTED_BAD_MODE, 3);
    CHECK_EQ_U64(test, ASSIST_REJECTED_BAD_CHANNEL, 4);
    CHECK_EQ_U64(test, ASSIST_REJECTED_NO_PLAYBOOK, 5);
    CHECK_EQ_U64(test, ASSIST_REJECTED_NOT_FOUND, 6);
    CHECK_EQ_U64(test, ASSIST_REJECTED_ALREADY_CLAIMED, 7);
    CHECK_EQ_U64(test, ASSIST_REJECTED_WRONG_WORKER, 8);
    CHECK_EQ_U64(test, ASSIST_REJECTED_WRONG_LEASE, 9);
    CHECK_EQ_U64(test, ASSIST_REJECTED_LEASE_EXPIRED, 10);
    CHECK_EQ_U64(test, ASSIST_REJECTED_BAD_FIELD, 11);
    CHECK_EQ_U64(test, ASSIST_REJECTED_BAD_STATE, 12);
}

static void t_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, ASSIST_ID_BYTES, 16);
    CHECK_EQ_U64(test, ASSIST_HASH_BYTES, 32);
    CHECK_EQ_U64(test, ASSIST_CHANNELS_MAX, 16);
    CHECK_EQ_U64(test, ASSIST_ATTEMPTS_MAX, 100);
    CHECK_EQ_U64(test, ASSIST_OPEN_JOBS_MAX, 64);
    CHECK_EQ_U64(test, ASSIST_MANUAL_OPEN_MAX, 64);
    CHECK_EQ_U64(test, ASSIST_PLAYBOOK_NAME_MAX, 32);
    CHECK_EQ_U64(test, ASSIST_EVIDENCE_MAX, 8);
    CHECK_EQ_U64(test, ASSIST_EVIDENCE_BYTES_MAX, 256);
    CHECK_EQ_U64(test, ASSIST_URL_MAX, 512);
    CHECK_EQ_U64(test, ASSIST_REPORT_TAIL_MAX, 768);
}

static bool fixed_valid(const ev_entry *entry, const void *value, size_t bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, value, bytes);
    return evcat_values(entry, payload, entry->fixed_bytes) == EVCAT_VALID;
}

static void t_job_opened_and_claimed_bounds(ctest_t *test) {
    assist_job_opened opened = {.revision = 1, .attempt = 100, .channel = 16, .playbook_name_bytes = 32};
    assist_job_claimed claimed = {.lease_seq = 1, .worker_id = 42};
    CHECK(test, fixed_valid(&assist_job_opened_entry, &opened, sizeof opened));
    opened.revision = 0;
    CHECK(test, !fixed_valid(&assist_job_opened_entry, &opened, sizeof opened));
    opened.revision = 1;
    opened.attempt = 101;
    CHECK(test, !fixed_valid(&assist_job_opened_entry, &opened, sizeof opened));
    opened.attempt = 0;
    opened.playbook_name_bytes = 0;
    CHECK(test, !fixed_valid(&assist_job_opened_entry, &opened, sizeof opened));
    CHECK(test, fixed_valid(&assist_job_claimed_entry, &claimed, sizeof claimed));
    claimed.lease_seq = 0;
    CHECK(test, !fixed_valid(&assist_job_claimed_entry, &claimed, sizeof claimed));
    claimed.lease_seq = 1;
    claimed.worker_id = 0;
    CHECK(test, !fixed_valid(&assist_job_claimed_entry, &claimed, sizeof claimed));
}

static void t_job_reported_bounds(ctest_t *test) {
    assist_job_reported report = {
        .lease_seq = 7, .worker_id = 12, .evidence_bytes = 256, .url_bytes = 512,
        .channel = 16, .result = 4, .stop_reason = 11, .submitted = 1, .evidence_count = 8};
    memset(payload, 'x', sizeof payload);
    memcpy(payload, &report, sizeof report);
    CHECK_EQ_I64(test, evcat_values(&assist_job_reported_entry, payload, 56 + 768), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&assist_job_reported_entry, payload, 56 + 769), EVCAT_LONG);
    report.evidence_count = 9;
    memcpy(payload, &report, sizeof report);
    CHECK_EQ_I64(test, evcat_values(&assist_job_reported_entry, payload, 56 + 768), EVCAT_OUT_OF_RANGE);
    report.evidence_count = 8;
    report.stop_reason = 12;
    memcpy(payload, &report, sizeof report);
    CHECK_EQ_I64(test, evcat_values(&assist_job_reported_entry, payload, 56 + 768), EVCAT_OUT_OF_RANGE);
    report.stop_reason = 0;
    report.result = 5;
    memcpy(payload, &report, sizeof report);
    CHECK_EQ_I64(test, evcat_values(&assist_job_reported_entry, payload, 56 + 768), EVCAT_OUT_OF_RANGE);
}

static void t_expired_rejected_and_playbook_bounds(ctest_t *test) {
    assist_lease_expired expired = {.lease_seq = 3, .worker_id = 5, .channel = 16};
    assist_rejected rejected = {.reason = 12};
    assist_playbook_set playbook = {.channel = 16, .name_bytes = 32};
    CHECK(test, fixed_valid(&assist_lease_expired_entry, &expired, sizeof expired));
    expired.channel = 17;
    CHECK(test, !fixed_valid(&assist_lease_expired_entry, &expired, sizeof expired));
    CHECK(test, fixed_valid(&assist_rejected_entry, &rejected, sizeof rejected));
    rejected.reason = 13;
    CHECK(test, !fixed_valid(&assist_rejected_entry, &rejected, sizeof rejected));
    memset(payload, 'p', sizeof payload);
    memcpy(payload, &playbook, sizeof playbook);
    CHECK_EQ_I64(test, evcat_values(&assist_playbook_set_entry, payload, 40 + 32), EVCAT_VALID);
    playbook.name_bytes = 0;
    memcpy(payload, &playbook, sizeof playbook);
    CHECK_EQ_I64(test, evcat_values(&assist_playbook_set_entry, payload, 40 + 32), EVCAT_OUT_OF_RANGE);
}

static void t_manual_close_reasons_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, ASSIST_MANUAL_CLOSE_CANCELLED, 1);
    CHECK_EQ_U64(test, ASSIST_MANUAL_CLOSE_SKIPPED, 2);
    CHECK_EQ_U64(test, ASSIST_MANUAL_CLOSE_WRONG_CHANNEL, 3);
    CHECK_EQ_U64(test, ASSIST_MANUAL_CLOSE_DUPLICATE, 4);
    CHECK_EQ_U64(test, ASSIST_MANUAL_CLOSE_OTHER, 5);
}

static void t_manual_entries_bounds(ctest_t *test) {
    assist_manual_opened opened = {.revision = 1, .attempt = 100, .channel = 16};
    assist_manual_link_recorded link = {.person = 4, .url_bytes = 512, .channel = 16};
    assist_manual_closed closed = {.person = 4, .channel = 16, .reason = 5};
    assist_manual_alerted alerted = {.revision = 1, .channel = 16};
    CHECK(test, fixed_valid(&assist_manual_opened_entry, &opened, sizeof opened));
    opened.revision = 0;
    CHECK(test, !fixed_valid(&assist_manual_opened_entry, &opened, sizeof opened));
    memset(payload, 'u', sizeof payload);
    memcpy(payload, &link, sizeof link);
    CHECK_EQ_I64(test, evcat_values(&assist_manual_link_recorded_entry, payload, 32 + 512), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&assist_manual_link_recorded_entry, payload, 32 + 513), EVCAT_LONG);
    link.url_bytes = 0;
    memcpy(payload, &link, sizeof link);
    CHECK_EQ_I64(test, evcat_values(&assist_manual_link_recorded_entry, payload, 32), EVCAT_OUT_OF_RANGE);
    CHECK(test, fixed_valid(&assist_manual_closed_entry, &closed, sizeof closed));
    closed.reason = 6;
    CHECK(test, !fixed_valid(&assist_manual_closed_entry, &closed, sizeof closed));
    CHECK(test, fixed_valid(&assist_manual_alerted_entry, &alerted, sizeof alerted));
    alerted.channel = 17;
    CHECK(test, !fixed_valid(&assist_manual_alerted_entry, &alerted, sizeof alerted));
}

static void t_manual_audited_bounds(ctest_t *test) {
    assist_manual_audited audit = {.call_conn = 5, .person = 2, .action = 4, .caller = 3, .outcome = 4, .reason = 15};
    CHECK(test, fixed_valid(&assist_manual_audited_entry, &audit, sizeof audit));
    audit.action = 5;
    CHECK(test, !fixed_valid(&assist_manual_audited_entry, &audit, sizeof audit));
    audit.action = 0;
    audit.outcome = 0;
    CHECK(test, !fixed_valid(&assist_manual_audited_entry, &audit, sizeof audit));
    audit.outcome = 1;
    audit.reason = 16;
    CHECK(test, !fixed_valid(&assist_manual_audited_entry, &audit, sizeof audit));
}

static void t_desk_blob_audited_bounds(ctest_t *test) {
    assist_desk_blob_audited audit = {.call_conn = 7, .person = 3, .action = 0, .caller = 2, .outcome = 1, .reason = 0};
    CHECK(test, fixed_valid(&assist_desk_blob_audited_entry, &audit, sizeof audit));
    audit.action = 1;
    CHECK(test, !fixed_valid(&assist_desk_blob_audited_entry, &audit, sizeof audit));
    audit.action = 0;
    audit.outcome = 5;
    CHECK(test, !fixed_valid(&assist_desk_blob_audited_entry, &audit, sizeof audit));
    audit.outcome = 3;
    audit.reason = 16;
    CHECK(test, !fixed_valid(&assist_desk_blob_audited_entry, &audit, sizeof audit));
}

CTEST_SUITE("assist_values",
            {"kinds_and_scope_pinned", t_kinds_and_scope_pinned},
            {"results_and_stop_reasons_pinned", t_results_and_stop_reasons_pinned},
            {"rejected_reasons_pinned", t_rejected_reasons_pinned},
            {"limits_pinned", t_limits_pinned},
            {"job_opened_and_claimed_bounds", t_job_opened_and_claimed_bounds},
            {"job_reported_bounds", t_job_reported_bounds},
            {"expired_rejected_and_playbook_bounds", t_expired_rejected_and_playbook_bounds},
            {"manual_close_reasons_pinned", t_manual_close_reasons_pinned},
            {"manual_entries_bounds", t_manual_entries_bounds},
            {"manual_audited_bounds", t_manual_audited_bounds},
            {"desk_blob_audited_bounds", t_desk_blob_audited_bounds})
