#include "systems/desk/work/catalog/work_catalog.h"

_Static_assert(sizeof(work_readback_wait_set) == WORK_READBACK_WAIT_SET_BYTES, "readback_wait_set is 8 bytes");
_Static_assert(offsetof(work_readback_wait_set, reserved) == 4, "readback_wait_set.reserved at 4");
_Static_assert(sizeof(work_run_stop_wanted) == WORK_RUN_STOP_WANTED_BYTES, "run_stop_wanted is 48 bytes");
_Static_assert(offsetof(work_run_stop_wanted, pub_id) == 16, "run_stop_wanted.pub_id at 16");
_Static_assert(offsetof(work_run_stop_wanted, lease_seq) == 32, "run_stop_wanted.lease_seq at 32");
_Static_assert(offsetof(work_run_stop_wanted, run_id) == 40, "run_stop_wanted.run_id at 40");
_Static_assert(offsetof(work_run_stop_wanted, reason) == 44, "run_stop_wanted.reason at 44");
_Static_assert(offsetof(work_run_stop_wanted, reserved) == 45, "run_stop_wanted.reserved at 45");
_Static_assert(sizeof(work_club_config_set) == WORK_CLUB_CONFIG_SET_BYTES, "club_config_set is 24 bytes");
_Static_assert(offsetof(work_club_config_set, report_backoff_base_s) == 4, "club_config_set.base at 4");
_Static_assert(offsetof(work_club_config_set, report_backoff_max_s) == 8, "club_config_set.max at 8");
_Static_assert(offsetof(work_club_config_set, host_bytes) == 12, "club_config_set.host_bytes at 12");
_Static_assert(offsetof(work_club_config_set, path_bytes) == 14, "club_config_set.path_bytes at 14");
_Static_assert(offsetof(work_club_config_set, secret_name_bytes) == 16, "club_config_set.secret_name_bytes at 16");
_Static_assert(offsetof(work_club_config_set, budget_ms) == 18, "club_config_set.budget_ms at 18");
_Static_assert(offsetof(work_club_config_set, reserved) == 20, "club_config_set.reserved at 20");
_Static_assert(sizeof(work_club_image_ref) == WORK_CLUB_IMAGE_REF_BYTES, "club_image_ref is 40 bytes");
_Static_assert(offsetof(work_club_image_ref, byte_len) == 32, "club_image_ref.byte_len at 32");
_Static_assert(offsetof(work_club_image_ref, reserved) == 36, "club_image_ref.reserved at 36");
_Static_assert(sizeof(work_club_job_claimed) == WORK_CLUB_JOB_CLAIMED_BYTES, "club_job_claimed is 152 bytes");
_Static_assert(offsetof(work_club_job_claimed, pub_id) == 16, "club_job_claimed.pub_id at 16");
_Static_assert(offsetof(work_club_job_claimed, playbook_hash) == 32, "club_job_claimed.playbook_hash at 32");
_Static_assert(offsetof(work_club_job_claimed, content_hash) == 64, "club_job_claimed.content_hash at 64");
_Static_assert(offsetof(work_club_job_claimed, text_hash) == 96, "club_job_claimed.text_hash at 96");
_Static_assert(offsetof(work_club_job_claimed, lease_seq) == 128, "club_job_claimed.lease_seq at 128");
_Static_assert(offsetof(work_club_job_claimed, lease_end_utc) == 136, "club_job_claimed.lease_end_utc at 136");
_Static_assert(offsetof(work_club_job_claimed, text_bytes) == 144, "club_job_claimed.text_bytes at 144");
_Static_assert(offsetof(work_club_job_claimed, site_id) == 148, "club_job_claimed.site_id at 148");
_Static_assert(offsetof(work_club_job_claimed, flags) == 150, "club_job_claimed.flags at 150");
_Static_assert(offsetof(work_club_job_claimed, image_count) == 151, "club_job_claimed.image_count at 151");
_Static_assert(sizeof(work_club_report_queued) == WORK_CLUB_REPORT_QUEUED_BYTES, "club_report_queued is 56 bytes");
_Static_assert(offsetof(work_club_report_queued, pub_id) == 16, "club_report_queued.pub_id at 16");
_Static_assert(offsetof(work_club_report_queued, lease_seq) == 32, "club_report_queued.lease_seq at 32");
_Static_assert(offsetof(work_club_report_queued, run_id) == 40, "club_report_queued.run_id at 40");
_Static_assert(offsetof(work_club_report_queued, evidence_bytes) == 44, "club_report_queued.evidence_bytes at 44");
_Static_assert(offsetof(work_club_report_queued, url_bytes) == 46, "club_report_queued.url_bytes at 46");
_Static_assert(offsetof(work_club_report_queued, result) == 48, "club_report_queued.result at 48");
_Static_assert(offsetof(work_club_report_queued, stop_reason) == 49, "club_report_queued.stop_reason at 49");
_Static_assert(offsetof(work_club_report_queued, submitted) == 50, "club_report_queued.submitted at 50");
_Static_assert(offsetof(work_club_report_queued, evidence_count) == 51, "club_report_queued.evidence_count at 51");
_Static_assert(offsetof(work_club_report_queued, bad_job) == 52, "club_report_queued.bad_job at 52");
_Static_assert(offsetof(work_club_report_queued, reason_detail) == 53, "club_report_queued.reason_detail at 53");
_Static_assert(offsetof(work_club_report_queued, reserved) == 54, "club_report_queued.reserved at 54");
_Static_assert(sizeof(work_club_report_done) == WORK_CLUB_REPORT_DONE_BYTES, "club_report_done is 48 bytes");
_Static_assert(offsetof(work_club_report_done, pub_id) == 16, "club_report_done.pub_id at 16");
_Static_assert(offsetof(work_club_report_done, lease_seq) == 32, "club_report_done.lease_seq at 32");
_Static_assert(offsetof(work_club_report_done, outcome) == 40, "club_report_done.outcome at 40");
_Static_assert(offsetof(work_club_report_done, result) == 41, "club_report_done.result at 41");
_Static_assert(offsetof(work_club_report_done, reserved) == 42, "club_report_done.reserved at 42");
_Static_assert(sizeof(work_club_claim_done) == WORK_CLUB_CLAIM_DONE_BYTES, "club_claim_done is 16 bytes");
_Static_assert(offsetof(work_club_claim_done, http_status) == 8, "club_claim_done.http_status at 8");
_Static_assert(offsetof(work_club_claim_done, outcome) == 12, "club_claim_done.outcome at 12");
_Static_assert(offsetof(work_club_claim_done, detail) == 13, "club_claim_done.detail at 13");
_Static_assert(offsetof(work_club_claim_done, reserved) == 14, "club_claim_done.reserved at 14");

static const ev_field work_readback_wait_set_fields[] = {
    {.name = "wait_ticks", .scalar = EV_U32, .offset = offsetof(work_readback_wait_set, wait_ticks), .count = 1, .bounded = true, .low = 1, .high = 86400},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_readback_wait_set, reserved), .count = 4},
};

static const ev_field work_run_stop_wanted_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_run_stop_wanted, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_run_stop_wanted, pub_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_run_stop_wanted, lease_seq), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_run_stop_wanted, run_id), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(work_run_stop_wanted, reason), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_run_stop_wanted, reserved), .count = 3},
};

static const ev_field work_club_config_set_fields[] = {
    {.name = "lease_renew_s", .scalar = EV_U32, .offset = offsetof(work_club_config_set, lease_renew_s), .count = 1, .bounded = true, .low = 0, .high = 7200},
    {.name = "report_backoff_base_s", .scalar = EV_U32, .offset = offsetof(work_club_config_set, report_backoff_base_s), .count = 1,
     .bounded = true, .low = 0, .high = 600},
    {.name = "report_backoff_max_s", .scalar = EV_U32, .offset = offsetof(work_club_config_set, report_backoff_max_s), .count = 1,
     .bounded = true, .low = 0, .high = 3600},
    {.name = "host_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_club_config_set, host_bytes), .count = 1,
     .bounded = true, .low = 1, .high = 253},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_club_config_set, path_bytes), .count = 1,
     .bounded = true, .low = 0, .high = 64},
    {.name = "secret_name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_club_config_set, secret_name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = 64},
    {.name = "budget_ms", .scalar = EV_U16, .offset = offsetof(work_club_config_set, budget_ms), .count = 1, .bounded = true, .low = 0, .high = 15000},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_config_set, reserved), .count = 4},
};

static const ev_field work_club_image_ref_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(work_club_image_ref, blob_hash), .count = 32},
    {.name = "byte_len", .scalar = EV_U32, .offset = offsetof(work_club_image_ref, byte_len), .count = 1, .bounded = true, .low = 1, .high = 16777216},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_image_ref, reserved), .count = 4},
};

static const ev_field work_club_job_claimed_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_club_job_claimed, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_club_job_claimed, pub_id), .count = 16},
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_club_job_claimed, playbook_hash), .count = 32},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_club_job_claimed, content_hash), .count = 32},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(work_club_job_claimed, text_hash), .count = 32},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_job_claimed, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "lease_end_utc", .scalar = EV_I64, .offset = offsetof(work_club_job_claimed, lease_end_utc), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(work_club_job_claimed, text_bytes), .count = 1, .bounded = true, .low = 0, .high = 8192},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_club_job_claimed, site_id), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_club_job_claimed, flags), .count = 1, .bounded = true, .low = 0, .high = 3},
    {.name = "image_count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(work_club_job_claimed, image_count), .count = 1,
     .bounded = true, .low = 0, .high = 4},
};

static const ev_field work_club_report_queued_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, pub_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_report_queued, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_club_report_queued, run_id), .count = 1},
    {.name = "evidence_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_club_report_queued, evidence_bytes), .count = 1,
     .bounded = true, .low = 0, .high = 256},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_club_report_queued, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = 512},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, result), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, stop_reason), .count = 1, .bounded = true, .low = 0, .high = 11},
    {.name = "submitted", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, submitted), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "evidence_count", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, evidence_count), .count = 1, .bounded = true, .low = 0, .high = 8},
    {.name = "bad_job", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, bad_job), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reason_detail", .scalar = EV_U8, .offset = offsetof(work_club_report_queued, reason_detail), .count = 1, .bounded = true, .low = 0, .high = 6},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_report_queued, reserved), .count = 2},
};

static const ev_field work_club_report_done_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_club_report_done, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_club_report_done, pub_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_report_done, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(work_club_report_done, outcome), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_club_report_done, result), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_report_done, reserved), .count = 6},
};

static const ev_field work_club_claim_done_fields[] = {
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_claim_done, lease_seq), .count = 1},
    {.name = "http_status", .scalar = EV_U32, .offset = offsetof(work_club_claim_done, http_status), .count = 1, .bounded = true, .low = 0, .high = 599},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(work_club_claim_done, outcome), .count = 1, .bounded = true, .low = 1, .high = 7},
    {.name = "detail", .scalar = EV_U8, .offset = offsetof(work_club_claim_done, detail), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_claim_done, reserved), .count = 2},
};

const ev_entry work_readback_wait_set_entry = {
    .name = "work.readback_wait_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8,
    .fields = work_readback_wait_set_fields, .field_count = 2};
const ev_entry work_run_stop_wanted_entry = {
    .name = "work.run_stop_wanted", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = 48,
    .fields = work_run_stop_wanted_fields, .field_count = 6};
const ev_entry work_club_config_set_entry = {
    .name = "work.club_config_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 24,
    .fields = work_club_config_set_fields, .field_count = 8, .tail = EV_TAIL_TEXT, .tail_max_bytes = 384};
const ev_entry work_club_job_claimed_entry = {
    .name = "work.club_job_claimed", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 152,
    .fields = work_club_job_claimed_fields, .field_count = 11, .tail = EV_TAIL_RECORDS, .tail_max_bytes = 160,
    .tail_record_bytes = 40, .tail_fields = work_club_image_ref_fields, .tail_field_count = 3};
const ev_entry work_club_report_queued_entry = {
    .name = "work.club_report_queued", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 56,
    .fields = work_club_report_queued_fields, .field_count = 13, .tail = EV_TAIL_TEXT, .tail_max_bytes = 768};
const ev_entry work_club_report_done_entry = {
    .name = "work.club_report_done", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 48,
    .fields = work_club_report_done_fields, .field_count = 6};
const ev_entry work_club_claim_done_entry = {
    .name = "work.club_claim_done", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 16,
    .fields = work_club_claim_done_fields, .field_count = 5};
