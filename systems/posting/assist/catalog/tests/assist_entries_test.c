#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/assist/catalog/assist_catalog.h"

static void t_job_opened_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_job_opened), 160);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, job_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, post_id), 32);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, due_utc), 48);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, revision), 56);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, attempt), 60);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, channel), 62);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, playbook_name_bytes), 63);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, approval_hash), 64);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, playbook_hash), 96);
    CHECK_EQ_U64(test, offsetof(assist_job_opened, playbook_name), 128);
    CHECK_EQ_U64(test, assist_job_opened_entry.fixed_bytes, 160);
    CHECK_EQ_I64(test, assist_job_opened_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_job_opened_entry), 192);
}

static void t_job_claimed_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_job_claimed), 40);
    CHECK_EQ_U64(test, offsetof(assist_job_claimed, job_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_job_claimed, lease_seq), 16);
    CHECK_EQ_U64(test, offsetof(assist_job_claimed, lease_end_utc), 24);
    CHECK_EQ_U64(test, offsetof(assist_job_claimed, worker_id), 32);
    CHECK_EQ_U64(test, offsetof(assist_job_claimed, reserved), 36);
    CHECK_EQ_U64(test, assist_job_claimed_entry.fixed_bytes, 40);
    CHECK_EQ_I64(test, assist_job_claimed_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_job_claimed_entry), 72);
}

static void t_lease_expired_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_lease_expired), 56);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, job_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, lease_seq), 32);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, expired_utc), 40);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, worker_id), 48);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, channel), 52);
    CHECK_EQ_U64(test, offsetof(assist_lease_expired, reserved), 53);
    CHECK_EQ_U64(test, assist_lease_expired_entry.fixed_bytes, 56);
    CHECK_EQ_I64(test, assist_lease_expired_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_lease_expired_entry), 88);
}

static void t_job_reported_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_job_reported), 56);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, job_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, lease_seq), 32);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, worker_id), 40);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, evidence_bytes), 44);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, url_bytes), 46);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, channel), 48);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, result), 49);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, stop_reason), 50);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, submitted), 51);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, evidence_count), 52);
    CHECK_EQ_U64(test, offsetof(assist_job_reported, reserved), 53);
    CHECK_EQ_U64(test, assist_job_reported_entry.fixed_bytes, 56);
    CHECK_EQ_I64(test, assist_job_reported_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, assist_job_reported_entry.tail_max_bytes, 768);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_job_reported_entry), 856);
}

static void t_rejected_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_rejected), 24);
    CHECK_EQ_U64(test, offsetof(assist_rejected, subject), 0);
    CHECK_EQ_U64(test, offsetof(assist_rejected, reason), 16);
    CHECK_EQ_U64(test, offsetof(assist_rejected, reserved), 17);
    CHECK_EQ_U64(test, assist_rejected_entry.fixed_bytes, 24);
    CHECK_EQ_I64(test, assist_rejected_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_rejected_entry), 56);
}

static void t_playbook_set_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_playbook_set), 40);
    CHECK_EQ_U64(test, offsetof(assist_playbook_set, playbook_hash), 0);
    CHECK_EQ_U64(test, offsetof(assist_playbook_set, channel), 32);
    CHECK_EQ_U64(test, offsetof(assist_playbook_set, name_bytes), 33);
    CHECK_EQ_U64(test, offsetof(assist_playbook_set, reserved), 34);
    CHECK_EQ_U64(test, assist_playbook_set_entry.fixed_bytes, 40);
    CHECK_EQ_I64(test, assist_playbook_set_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, assist_playbook_set_entry.tail_max_bytes, 32);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_playbook_set_entry), 104);
}

static void t_manual_opened_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_manual_opened), 80);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, post_id), 16);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, due_utc), 32);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, revision), 40);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, attempt), 44);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, channel), 46);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, reserved), 47);
    CHECK_EQ_U64(test, offsetof(assist_manual_opened, approval_hash), 48);
    CHECK_EQ_U64(test, assist_manual_opened_entry.fixed_bytes, 80);
    CHECK_EQ_I64(test, assist_manual_opened_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_manual_opened_entry), 112);
}

static void t_manual_link_recorded_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_manual_link_recorded), 32);
    CHECK_EQ_U64(test, offsetof(assist_manual_link_recorded, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_manual_link_recorded, recorded_utc), 16);
    CHECK_EQ_U64(test, offsetof(assist_manual_link_recorded, person), 24);
    CHECK_EQ_U64(test, offsetof(assist_manual_link_recorded, url_bytes), 28);
    CHECK_EQ_U64(test, offsetof(assist_manual_link_recorded, channel), 30);
    CHECK_EQ_U64(test, offsetof(assist_manual_link_recorded, reserved), 31);
    CHECK_EQ_U64(test, assist_manual_link_recorded_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, assist_manual_link_recorded_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, assist_manual_link_recorded_entry.tail_max_bytes, 512);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_manual_link_recorded_entry), 576);
}

static void t_manual_closed_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_manual_closed), 32);
    CHECK_EQ_U64(test, offsetof(assist_manual_closed, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_manual_closed, closed_utc), 16);
    CHECK_EQ_U64(test, offsetof(assist_manual_closed, person), 24);
    CHECK_EQ_U64(test, offsetof(assist_manual_closed, channel), 28);
    CHECK_EQ_U64(test, offsetof(assist_manual_closed, reason), 29);
    CHECK_EQ_U64(test, offsetof(assist_manual_closed, reserved), 30);
    CHECK_EQ_U64(test, assist_manual_closed_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, assist_manual_closed_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_manual_closed_entry), 64);
}

static void t_manual_alerted_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_manual_alerted), 32);
    CHECK_EQ_U64(test, offsetof(assist_manual_alerted, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_manual_alerted, due_utc), 16);
    CHECK_EQ_U64(test, offsetof(assist_manual_alerted, revision), 24);
    CHECK_EQ_U64(test, offsetof(assist_manual_alerted, channel), 28);
    CHECK_EQ_U64(test, offsetof(assist_manual_alerted, reserved), 29);
    CHECK_EQ_U64(test, assist_manual_alerted_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, assist_manual_alerted_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_manual_alerted_entry), 64);
}

static void t_manual_audited_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_manual_audited), 32);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, call_conn), 16);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, person), 24);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, action), 28);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, caller), 29);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, outcome), 30);
    CHECK_EQ_U64(test, offsetof(assist_manual_audited, reason), 31);
    CHECK_EQ_U64(test, assist_manual_audited_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, assist_manual_audited_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_manual_audited_entry), 64);
}

static void t_desk_blob_audited_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_desk_blob_audited), 32);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, job_id), 0);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, call_conn), 16);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, person), 24);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, action), 28);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, caller), 29);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, outcome), 30);
    CHECK_EQ_U64(test, offsetof(assist_desk_blob_audited, reason), 31);
    CHECK_EQ_U64(test, assist_desk_blob_audited_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, assist_desk_blob_audited_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&assist_desk_blob_audited_entry), 64);
}

CTEST_SUITE("assist_entries",
            {"job_opened_layout", t_job_opened_layout},
            {"job_claimed_layout", t_job_claimed_layout},
            {"lease_expired_layout", t_lease_expired_layout},
            {"job_reported_layout", t_job_reported_layout},
            {"rejected_layout", t_rejected_layout},
            {"playbook_set_layout", t_playbook_set_layout},
            {"manual_opened_layout", t_manual_opened_layout},
            {"manual_link_recorded_layout", t_manual_link_recorded_layout},
            {"manual_closed_layout", t_manual_closed_layout},
            {"manual_alerted_layout", t_manual_alerted_layout},
            {"manual_audited_layout", t_manual_audited_layout},
            {"desk_blob_audited_layout", t_desk_blob_audited_layout})
