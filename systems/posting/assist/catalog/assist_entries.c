#include "systems/posting/assist/catalog/assist_catalog.h"

static const ev_field assist_job_opened_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_job_opened, job_id),
     .count = ASSIST_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_job_opened, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(assist_job_opened, post_id),
     .count = ASSIST_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(assist_job_opened, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(assist_job_opened, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(assist_job_opened, attempt), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_ATTEMPTS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_job_opened, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "playbook_name_bytes", .scalar = EV_U8,
     .offset = offsetof(assist_job_opened, playbook_name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_PLAYBOOK_NAME_MAX},
    {.name = "approval_hash", .scalar = EV_U8, .offset = offsetof(assist_job_opened, approval_hash),
     .count = ASSIST_HASH_BYTES},
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(assist_job_opened, playbook_hash),
     .count = ASSIST_HASH_BYTES},
    {.name = "playbook_name", .scalar = EV_CHAR, .offset = offsetof(assist_job_opened, playbook_name),
     .count = ASSIST_PLAYBOOK_NAME_MAX},
};

static const ev_field assist_job_claimed_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_job_claimed, job_id),
     .count = ASSIST_ID_BYTES},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(assist_job_claimed, lease_seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "lease_end_utc", .scalar = EV_I64, .offset = offsetof(assist_job_claimed, lease_end_utc),
     .count = 1},
    {.name = "worker_id", .scalar = EV_U32, .offset = offsetof(assist_job_claimed, worker_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_job_claimed, reserved), .count = 4},
};

static const ev_field assist_lease_expired_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_lease_expired, job_id),
     .count = ASSIST_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_lease_expired, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(assist_lease_expired, lease_seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "expired_utc", .scalar = EV_I64, .offset = offsetof(assist_lease_expired, expired_utc),
     .count = 1},
    {.name = "worker_id", .scalar = EV_U32, .offset = offsetof(assist_lease_expired, worker_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_lease_expired, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_lease_expired, reserved), .count = 3},
};

static const ev_field assist_job_reported_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_job_reported, job_id),
     .count = ASSIST_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_job_reported, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(assist_job_reported, lease_seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "worker_id", .scalar = EV_U32, .offset = offsetof(assist_job_reported, worker_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "evidence_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(assist_job_reported, evidence_bytes), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_EVIDENCE_BYTES_MAX},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(assist_job_reported, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_URL_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_job_reported, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(assist_job_reported, result), .count = 1,
     .bounded = true, .low = ASSIST_RESULT_LIVE, .high = ASSIST_RESULT_STOPPED},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(assist_job_reported, stop_reason), .count = 1,
     .bounded = true, .low = ASSIST_STOP_NONE, .high = ASSIST_STOP_IO},
    {.name = "submitted", .scalar = EV_U8, .offset = offsetof(assist_job_reported, submitted), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "evidence_count", .scalar = EV_U8, .offset = offsetof(assist_job_reported, evidence_count),
     .count = 1, .bounded = true, .low = 0, .high = ASSIST_EVIDENCE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_job_reported, reserved), .count = 3},
};

static const ev_field assist_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(assist_rejected, subject),
     .count = ASSIST_ID_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(assist_rejected, reason), .count = 1,
     .bounded = true, .low = ASSIST_REJECTED_FULL, .high = ASSIST_REJECTED_BAD_STATE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_rejected, reserved), .count = 7},
};

static const ev_field assist_playbook_set_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(assist_playbook_set, playbook_hash),
     .count = ASSIST_HASH_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_playbook_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(assist_playbook_set, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_PLAYBOOK_NAME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_playbook_set, reserved), .count = 6},
};

const ev_entry assist_job_opened_entry = {
    .name = "assist.job_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_job_opened),
    .fields = assist_job_opened_fields,
    .field_count = sizeof assist_job_opened_fields / sizeof assist_job_opened_fields[0]};

const ev_entry assist_job_claimed_entry = {
    .name = "assist.job_claimed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_job_claimed),
    .fields = assist_job_claimed_fields,
    .field_count = sizeof assist_job_claimed_fields / sizeof assist_job_claimed_fields[0]};

const ev_entry assist_lease_expired_entry = {
    .name = "assist.lease_expired", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_lease_expired),
    .fields = assist_lease_expired_fields,
    .field_count = sizeof assist_lease_expired_fields / sizeof assist_lease_expired_fields[0]};

const ev_entry assist_job_reported_entry = {
    .name = "assist.job_reported", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_job_reported),
    .fields = assist_job_reported_fields,
    .field_count = sizeof assist_job_reported_fields / sizeof assist_job_reported_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ASSIST_REPORT_TAIL_MAX};

const ev_entry assist_rejected_entry = {
    .name = "assist.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_rejected),
    .fields = assist_rejected_fields,
    .field_count = sizeof assist_rejected_fields / sizeof assist_rejected_fields[0]};

const ev_entry assist_playbook_set_entry = {
    .name = "assist.playbook_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_playbook_set),
    .fields = assist_playbook_set_fields,
    .field_count = sizeof assist_playbook_set_fields / sizeof assist_playbook_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ASSIST_PLAYBOOK_NAME_MAX};

static const ev_field assist_manual_opened_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_manual_opened, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(assist_manual_opened, post_id),
     .count = ASSIST_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(assist_manual_opened, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(assist_manual_opened, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(assist_manual_opened, attempt), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_ATTEMPTS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_manual_opened, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_manual_opened, reserved), .count = 1},
    {.name = "approval_hash", .scalar = EV_U8, .offset = offsetof(assist_manual_opened, approval_hash),
     .count = ASSIST_HASH_BYTES},
};

static const ev_field assist_manual_link_recorded_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_manual_link_recorded, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "recorded_utc", .scalar = EV_I64,
     .offset = offsetof(assist_manual_link_recorded, recorded_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_manual_link_recorded, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(assist_manual_link_recorded, url_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_URL_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_manual_link_recorded, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_manual_link_recorded, reserved), .count = 1},
};

static const ev_field assist_manual_closed_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_manual_closed, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "closed_utc", .scalar = EV_I64, .offset = offsetof(assist_manual_closed, closed_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_manual_closed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_manual_closed, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(assist_manual_closed, reason), .count = 1,
     .bounded = true, .low = ASSIST_MANUAL_CLOSE_CANCELLED, .high = ASSIST_MANUAL_CLOSE_OTHER},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_manual_closed, reserved), .count = 2},
};

static const ev_field assist_manual_alerted_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_manual_alerted, pub_id),
     .count = ASSIST_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(assist_manual_alerted, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(assist_manual_alerted, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_manual_alerted, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_manual_alerted, reserved), .count = 3},
};

const ev_entry assist_manual_opened_entry = {
    .name = "assist.manual_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_manual_opened),
    .fields = assist_manual_opened_fields,
    .field_count = sizeof assist_manual_opened_fields / sizeof assist_manual_opened_fields[0]};

const ev_entry assist_manual_link_recorded_entry = {
    .name = "assist.manual_link_recorded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_manual_link_recorded),
    .fields = assist_manual_link_recorded_fields,
    .field_count = sizeof assist_manual_link_recorded_fields / sizeof assist_manual_link_recorded_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ASSIST_URL_MAX};

const ev_entry assist_manual_closed_entry = {
    .name = "assist.manual_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_manual_closed),
    .fields = assist_manual_closed_fields,
    .field_count = sizeof assist_manual_closed_fields / sizeof assist_manual_closed_fields[0]};

const ev_entry assist_manual_alerted_entry = {
    .name = "assist.manual_alerted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_manual_alerted),
    .fields = assist_manual_alerted_fields,
    .field_count = sizeof assist_manual_alerted_fields / sizeof assist_manual_alerted_fields[0]};

static const ev_field assist_desk_caller_set_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_desk_caller_set, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(assist_desk_caller_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_desk_caller_set, reserved), .count = 3},
};

static const ev_field assist_desk_site_set_fields[] = {
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(assist_desk_site_set, site_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(assist_desk_site_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = ASSIST_CHANNELS_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(assist_desk_site_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_DESK_FLAGS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_desk_site_set, reserved), .count = 4},
};

static const ev_field assist_desk_lease_minutes_set_fields[] = {
    {.name = "lease_minutes", .scalar = EV_U32, .offset = offsetof(assist_desk_lease_minutes_set, lease_minutes),
     .count = 1, .bounded = true, .low = ASSIST_DESK_LEASE_MIN, .high = ASSIST_DESK_LEASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_desk_lease_minutes_set, reserved), .count = 4},
};

static const ev_field assist_lease_renewed_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_lease_renewed, job_id), .count = ASSIST_ID_BYTES},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(assist_lease_renewed, lease_seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "lease_end_utc", .scalar = EV_I64, .offset = offsetof(assist_lease_renewed, lease_end_utc), .count = 1},
    {.name = "worker_id", .scalar = EV_U32, .offset = offsetof(assist_lease_renewed, worker_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_lease_renewed, reserved), .count = 4},
};

static const ev_field assist_desk_audited_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_desk_audited, job_id), .count = ASSIST_ID_BYTES},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(assist_desk_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_desk_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(assist_desk_audited, action), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_DESK_TOOL_UNKNOWN},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(assist_desk_audited, caller), .count = 1,
     .bounded = true, .low = 0, .high = CALL_CALLER_LOGGED},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(assist_desk_audited, outcome), .count = 1,
     .bounded = true, .low = ASSIST_AUDIT_ALLOWED, .high = ASSIST_AUDIT_INVALID},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(assist_desk_audited, reason), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_AUDIT_REASON_MAX},
};

const ev_entry assist_desk_caller_set_entry = {
    .name = "assist.desk_caller_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_desk_caller_set),
    .fields = assist_desk_caller_set_fields,
    .field_count = sizeof assist_desk_caller_set_fields / sizeof assist_desk_caller_set_fields[0]};

const ev_entry assist_desk_site_set_entry = {
    .name = "assist.desk_site_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_desk_site_set),
    .fields = assist_desk_site_set_fields,
    .field_count = sizeof assist_desk_site_set_fields / sizeof assist_desk_site_set_fields[0]};

const ev_entry assist_desk_lease_minutes_set_entry = {
    .name = "assist.desk_lease_minutes_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_desk_lease_minutes_set),
    .fields = assist_desk_lease_minutes_set_fields,
    .field_count = sizeof assist_desk_lease_minutes_set_fields / sizeof assist_desk_lease_minutes_set_fields[0]};

const ev_entry assist_lease_renewed_entry = {
    .name = "assist.lease_renewed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_lease_renewed),
    .fields = assist_lease_renewed_fields,
    .field_count = sizeof assist_lease_renewed_fields / sizeof assist_lease_renewed_fields[0]};

const ev_entry assist_desk_audited_entry = {
    .name = "assist.desk_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_desk_audited),
    .fields = assist_desk_audited_fields,
    .field_count = sizeof assist_desk_audited_fields / sizeof assist_desk_audited_fields[0]};

static const ev_field assist_setup_audited_fields[] = {
    {.name = "value_hash", .scalar = EV_U8, .offset = offsetof(assist_setup_audited, value_hash),
     .count = ASSIST_HASH_BYTES},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(assist_setup_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_setup_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U16, .offset = offsetof(assist_setup_audited, action), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(assist_setup_audited, caller), .count = 1,
     .bounded = true, .low = 0, .high = CALL_CALLER_LOGGED},
    {.name = "setting_kind", .scalar = EV_U8, .offset = offsetof(assist_setup_audited, setting_kind), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_SETUP_SETTING_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(assist_setup_audited, outcome), .count = 1,
     .bounded = true, .low = ASSIST_SETUP_OUTCOME_ALLOWED, .high = ASSIST_SETUP_OUTCOME_INVALID},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(assist_setup_audited, reason), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_SETUP_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(assist_setup_audited, reserved), .count = 6},
};

const ev_entry assist_setup_audited_entry = {
    .name = "assist.setup_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_setup_audited),
    .fields = assist_setup_audited_fields,
    .field_count = sizeof assist_setup_audited_fields / sizeof assist_setup_audited_fields[0]};

static const ev_field assist_manual_audited_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(assist_manual_audited, pub_id), .count = ASSIST_ID_BYTES},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(assist_manual_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_manual_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(assist_manual_audited, action), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_MANUAL_ACTION_UNKNOWN},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(assist_manual_audited, caller), .count = 1,
     .bounded = true, .low = 0, .high = CALL_CALLER_LOGGED},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(assist_manual_audited, outcome), .count = 1,
     .bounded = true, .low = ASSIST_AUDIT_ALLOWED, .high = ASSIST_AUDIT_INVALID},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(assist_manual_audited, reason), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_AUDIT_REASON_MAX},
};

const ev_entry assist_manual_audited_entry = {
    .name = "assist.manual_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_manual_audited),
    .fields = assist_manual_audited_fields,
    .field_count = sizeof assist_manual_audited_fields / sizeof assist_manual_audited_fields[0]};

static const ev_field assist_desk_blob_audited_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(assist_desk_blob_audited, job_id),
     .count = ASSIST_ID_BYTES},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(assist_desk_blob_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(assist_desk_blob_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(assist_desk_blob_audited, action), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_DESK_BLOB_ACTION},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(assist_desk_blob_audited, caller), .count = 1,
     .bounded = true, .low = 0, .high = CALL_CALLER_LOGGED},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(assist_desk_blob_audited, outcome), .count = 1,
     .bounded = true, .low = ASSIST_AUDIT_ALLOWED, .high = ASSIST_AUDIT_INVALID},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(assist_desk_blob_audited, reason), .count = 1,
     .bounded = true, .low = 0, .high = ASSIST_AUDIT_REASON_MAX},
};

const ev_entry assist_desk_blob_audited_entry = {
    .name = "assist.desk_blob_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(assist_desk_blob_audited),
    .fields = assist_desk_blob_audited_fields,
    .field_count = sizeof assist_desk_blob_audited_fields / sizeof assist_desk_blob_audited_fields[0]};
