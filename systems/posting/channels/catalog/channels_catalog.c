#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_field channels_switch_set_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(channels_switch_set, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_switch_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(channels_switch_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_switch_set, reserved), .count = 2},
};

static const ev_field channels_started_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_started, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(channels_started, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(channels_started, operation), .count = 1,
     .bounded = true, .low = CHANNELS_OP_SEND, .high = CHANNELS_OP_MAX},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(channels_started, attempt), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_ATTEMPTS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_started, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "service", .scalar = EV_U8, .offset = offsetof(channels_started, service), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_SERVICES_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_started, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_started, reserved), .count = 5},
};

static const ev_field channels_ended_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_ended, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(channels_ended, call), .count = 1},
    {.name = "wait_s", .scalar = EV_U32, .offset = offsetof(channels_ended, wait_s), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_WAIT_MAX_S},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(channels_ended, operation), .count = 1,
     .bounded = true, .low = CHANNELS_OP_SEND, .high = CHANNELS_OP_MAX},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(channels_ended, attempt), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_ATTEMPTS_MAX},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(channels_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_HTTP_STATUS_MAX},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_ended, remote_id_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_REMOTE_ID_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_ended, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(channels_ended, result), .count = 1,
     .bounded = true, .low = CHANNELS_RESULT_LIVE, .high = CHANNELS_RESULT_MAX},
    {.name = "outcall_outcome", .scalar = EV_U8, .offset = offsetof(channels_ended, outcall_outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(channels_ended, reason), .count = 1,
     .bounded = true, .low = CHANNELS_UNKNOWN_NONE, .high = CHANNELS_UNKNOWN_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_ended, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "retryable", .scalar = EV_U8, .offset = offsetof(channels_ended, retryable), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_ended, reserved), .count = 2},
};

static const ev_field channels_check_wanted_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_check_wanted, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "wait_s", .scalar = EV_U32, .offset = offsetof(channels_check_wanted, wait_s), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_WAIT_MAX_S},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_check_wanted, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_check_wanted, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "check_number", .scalar = EV_U8, .offset = offsetof(channels_check_wanted, check_number), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHECKS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(channels_check_wanted, reason), .count = 1,
     .bounded = true, .low = CHANNELS_UNKNOWN_RESTART, .high = CHANNELS_UNKNOWN_MAX},
};

static const ev_field channels_check_result_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_check_result, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_check_result, remote_id_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_REMOTE_ID_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_check_result, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_check_result, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "check_number", .scalar = EV_U8, .offset = offsetof(channels_check_result, check_number), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHECKS_MAX},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(channels_check_result, verdict), .count = 1,
     .bounded = true, .low = CHANNELS_CHECK_PRESENT, .high = CHANNELS_CHECK_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_check_result, reserved), .count = 2},
};

static const ev_field channels_alert_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_alert, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "failure_count", .scalar = EV_U32, .offset = offsetof(channels_alert, failure_count), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(channels_alert, http_status), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_HTTP_STATUS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_alert, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(channels_alert, reason), .count = 1,
     .bounded = true, .low = CHANNELS_ALERT_AUTH_EXPIRED, .high = CHANNELS_ALERT_MAX},
    {.name = "stopped", .scalar = EV_U8, .offset = offsetof(channels_alert, stopped), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_alert, reserved), .count = 7},
};

static const ev_field channels_watch_config_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(channels_watch_config, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "first_delay_s", .scalar = EV_U32, .offset = offsetof(channels_watch_config, first_delay_s), .count = 1,
     .bounded = true, .low = CHANNELS_WATCH_FIRST_MIN_S, .high = CHANNELS_WATCH_FIRST_MAX_S},
    {.name = "repeat_s", .scalar = EV_U32, .offset = offsetof(channels_watch_config, repeat_s), .count = 1,
     .bounded = true, .low = CHANNELS_WATCH_REPEAT_MIN_S, .high = CHANNELS_WATCH_REPEAT_MAX_S},
    {.name = "watch_days", .scalar = EV_U16, .offset = offsetof(channels_watch_config, watch_days), .count = 1,
     .bounded = true, .low = CHANNELS_WATCH_DAYS_MIN, .high = CHANNELS_WATCH_DAYS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_watch_config, reserved), .count = 2},
};

static const ev_field channels_watch_started_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_watch_started, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(channels_watch_started, call), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(channels_watch_started, operation), .count = 1,
     .bounded = true, .low = CHANNELS_OP_CHECK, .high = CHANNELS_OP_CHECK},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_watch_started, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "service", .scalar = EV_U8, .offset = offsetof(channels_watch_started, service), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_SERVICES_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_watch_started, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_watch_started, reserved), .count = 7},
};

static const ev_field channels_confirmed_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_confirmed, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "confirmed_utc", .scalar = EV_I64, .offset = offsetof(channels_confirmed, confirmed_utc), .count = 1},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_confirmed, remote_id_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_REMOTE_ID_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_confirmed, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_confirmed, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_confirmed, reserved), .count = 4},
};

static const ev_field channels_gone_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_gone, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "gone_utc", .scalar = EV_I64, .offset = offsetof(channels_gone, gone_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_gone, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_gone, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
    {.name = "absent_count", .scalar = EV_U8, .offset = offsetof(channels_gone, absent_count), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHECKS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_gone, reserved), .count = 5},
};

static const ev_field channels_rejected_after_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_rejected_after, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "rejected_utc", .scalar = EV_I64, .offset = offsetof(channels_rejected_after, rejected_utc),
     .count = 1},
    {.name = "error_code", .scalar = EV_U32, .offset = offsetof(channels_rejected_after, error_code), .count = 1},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_rejected_after, remote_id_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_REMOTE_ID_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_rejected_after, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(channels_rejected_after, step), .count = 1,
     .bounded = true, .low = CHANNELS_STEP_SINGLE, .high = CHANNELS_STEP_MAX},
};

static const ev_field channels_watch_until_set_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_watch_until_set, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "until_utc", .scalar = EV_I64, .offset = offsetof(channels_watch_until_set, until_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_watch_until_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_watch_until_set, reserved), .count = 7},
};

const ev_entry channels_switch_set_entry = {
    .name = "channels.switch_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_switch_set),
    .fields = channels_switch_set_fields,
    .field_count = sizeof channels_switch_set_fields / sizeof channels_switch_set_fields[0]};

const ev_entry channels_started_entry = {
    .name = "channels.started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_started),
    .fields = channels_started_fields,
    .field_count = sizeof channels_started_fields / sizeof channels_started_fields[0]};

const ev_entry channels_ended_entry = {
    .name = "channels.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_ended),
    .fields = channels_ended_fields,
    .field_count = sizeof channels_ended_fields / sizeof channels_ended_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_REMOTE_ID_MAX};

const ev_entry channels_check_wanted_entry = {
    .name = "channels.check_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_check_wanted),
    .fields = channels_check_wanted_fields,
    .field_count = sizeof channels_check_wanted_fields / sizeof channels_check_wanted_fields[0]};

const ev_entry channels_check_result_entry = {
    .name = "channels.check_result", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_check_result),
    .fields = channels_check_result_fields,
    .field_count = sizeof channels_check_result_fields / sizeof channels_check_result_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_REMOTE_ID_MAX};

const ev_entry channels_alert_entry = {
    .name = "channels.alert", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_alert),
    .fields = channels_alert_fields,
    .field_count = sizeof channels_alert_fields / sizeof channels_alert_fields[0]};

const ev_entry channels_watch_config_entry = {
    .name = "channels.watch_config", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_watch_config),
    .fields = channels_watch_config_fields,
    .field_count = sizeof channels_watch_config_fields / sizeof channels_watch_config_fields[0]};

const ev_entry channels_watch_started_entry = {
    .name = "channels.watch_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_watch_started),
    .fields = channels_watch_started_fields,
    .field_count = sizeof channels_watch_started_fields / sizeof channels_watch_started_fields[0]};

const ev_entry channels_confirmed_entry = {
    .name = "channels.confirmed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_confirmed),
    .fields = channels_confirmed_fields,
    .field_count = sizeof channels_confirmed_fields / sizeof channels_confirmed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_REMOTE_ID_MAX};

const ev_entry channels_gone_entry = {
    .name = "channels.gone", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_gone),
    .fields = channels_gone_fields,
    .field_count = sizeof channels_gone_fields / sizeof channels_gone_fields[0]};

const ev_entry channels_rejected_after_entry = {
    .name = "channels.rejected_after", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_rejected_after),
    .fields = channels_rejected_after_fields,
    .field_count = sizeof channels_rejected_after_fields / sizeof channels_rejected_after_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_REMOTE_ID_MAX};

static const ev_field channels_refusal_text_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_refusal_text, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(channels_refusal_text, go_seq), .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(channels_refusal_text, call), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(channels_refusal_text, http_status), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_HTTP_STATUS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_refusal_text, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "text_bytes", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(channels_refusal_text, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_REFUSAL_TEXT_MAX},
};

const ev_entry channels_watch_until_set_entry = {
    .name = "channels.watch_until_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_watch_until_set),
    .fields = channels_watch_until_set_fields,
    .field_count = sizeof channels_watch_until_set_fields / sizeof channels_watch_until_set_fields[0]};

const ev_entry channels_refusal_text_entry = {
    .name = "channels.refusal_text", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_refusal_text),
    .fields = channels_refusal_text_fields,
    .field_count = sizeof channels_refusal_text_fields / sizeof channels_refusal_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_REFUSAL_TEXT_MAX};

static const ev_field channels_setup_audited_fields[] = {
    {.name = "value_hash", .scalar = EV_U8, .offset = offsetof(channels_setup_audited, value_hash), .count = 32},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(channels_setup_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(channels_setup_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U16, .offset = offsetof(channels_setup_audited, action), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(channels_setup_audited, caller), .count = 1,
     .bounded = true, .low = 0, .high = CALL_CALLER_LOGGED},
    {.name = "setting_kind", .scalar = EV_U8, .offset = offsetof(channels_setup_audited, setting_kind), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_SETUP_SETTING_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(channels_setup_audited, outcome), .count = 1,
     .bounded = true, .low = CHANNELS_SETUP_OUTCOME_ALLOWED, .high = CHANNELS_SETUP_OUTCOME_INVALID},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(channels_setup_audited, reason), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_SETUP_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_setup_audited, reserved), .count = 6},
};

const ev_entry channels_setup_audited_entry = {
    .name = "channels.setup_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_setup_audited),
    .fields = channels_setup_audited_fields,
    .field_count = sizeof channels_setup_audited_fields / sizeof channels_setup_audited_fields[0]};

static const ev_field channels_address_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_address, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_address, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_ADDRESS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_address, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_address, reserved), .count = 5},
};

const ev_entry channels_address_entry = {
    .name = "channels.address", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_address),
    .fields = channels_address_fields,
    .field_count = sizeof channels_address_fields / sizeof channels_address_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_ADDRESS_MAX};

static const ev_field channels_carousel_item_ready_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_carousel_item_ready, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_carousel_item_ready, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(channels_carousel_item_ready, slot), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CAROUSEL_MAX},
    {.name = "container_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_carousel_item_ready, container_id_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CAROUSEL_ID_MAX},
    {.name = "total", .scalar = EV_U8, .offset = offsetof(channels_carousel_item_ready, total), .count = 1,
     .bounded = true, .low = CHANNELS_CAROUSEL_MIN, .high = CHANNELS_CAROUSEL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_carousel_item_ready, reserved), .count = 3},
};

const ev_entry channels_carousel_item_ready_entry = {
    .name = "channels.carousel_item_ready", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_carousel_item_ready),
    .fields = channels_carousel_item_ready_fields,
    .field_count = sizeof channels_carousel_item_ready_fields / sizeof channels_carousel_item_ready_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_CAROUSEL_ID_MAX};

static const ev_field channels_quota_read_fields[] = {
    {.name = "used", .scalar = EV_U32, .offset = offsetof(channels_quota_read, used), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "total", .scalar = EV_U32, .offset = offsetof(channels_quota_read, total), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "read_utc", .scalar = EV_I64, .offset = offsetof(channels_quota_read, read_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_quota_read, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_quota_read, reserved), .count = 7},
};

const ev_entry channels_quota_read_entry = {
    .name = "channels.quota_read", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_quota_read),
    .fields = channels_quota_read_fields,
    .field_count = sizeof channels_quota_read_fields / sizeof channels_quota_read_fields[0]};

static const ev_field channels_quota_failed_fields[] = {
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_quota_failed, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(channels_quota_failed, result), .count = 1,
     .bounded = true, .low = CHANNELS_RESULT_RETRY, .high = CHANNELS_RESULT_UNKNOWN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_quota_failed, reserved), .count = 2},
    {.name = "wait_s", .scalar = EV_U32, .offset = offsetof(channels_quota_failed, wait_s), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_WAIT_MAX_S},
    {.name = "outcall_outcome", .scalar = EV_U8,
     .offset = offsetof(channels_quota_failed, outcall_outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "reserved_tail", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_quota_failed, reserved_tail), .count = 7},
};

const ev_entry channels_quota_failed_entry = {
    .name = "channels.quota_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_quota_failed),
    .fields = channels_quota_failed_fields,
    .field_count = sizeof channels_quota_failed_fields / sizeof channels_quota_failed_fields[0]};

static const ev_entry *const channels_entries[] = {
    &channels_switch_set_entry,
    &channels_started_entry,
    &channels_ended_entry,
    &channels_check_wanted_entry,
    &channels_check_result_entry,
    &channels_alert_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &outcall_want_entry,
    &outcall_go_entry,
    &outcall_result_entry,
    &outcall_done_entry,
    &outcall_request_entry,
    &outcall_answered_entry,
    &channels_watch_config_entry,
    &channels_watch_started_entry,
    &channels_confirmed_entry,
    &channels_gone_entry,
    &channels_rejected_after_entry,
    &channels_watch_until_set_entry,
    &channels_refusal_text_entry,
    &io_blob_stored_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &channels_setup_audited_entry,
    &channels_address_entry,
    &channels_carousel_item_ready_entry,
    &channels_quota_read_entry,
    &channels_quota_failed_entry,
    &outcall_request_headers_entry,
    &outcall_answered_headers_entry,
    &channels_story_refused_entry,
};

static const ev_catalog *const channels_libraries[] = {
    &clock_library, &outcall_library, &io_library, &call_library, &declare_library};

const ev_catalog channels_catalog = {
    .name = "posting.channels",
    .scope = CHANNELS_SCOPE,
    .entries = channels_entries,
    .entry_count = sizeof channels_entries / sizeof channels_entries[0],
    .libraries = channels_libraries,
    .library_count = sizeof channels_libraries / sizeof channels_libraries[0],
};

uint8_t channels_service_of_slot(uint8_t channel_slot) {
    switch (channel_slot) {
        case CHANNELS_SLOT_BOT:
            return CHANNELS_SERVICE_BOT;
        case CHANNELS_SLOT_BROADCAST:
            return CHANNELS_SERVICE_BROADCAST;
        case CHANNELS_SLOT_BUSINESS:
            return CHANNELS_SERVICE_BUSINESS;
        case CHANNELS_SLOT_SOCIAL_FEED:
            return CHANNELS_SERVICE_SOCIAL_FEED;
        case CHANNELS_SLOT_PHOTO_NET:
            return CHANNELS_SERVICE_PHOTO_NET;
        default:
            return CHANNELS_SERVICE_NONE;
    }
}

static size_t utf8_safe_len(const char *src, size_t limit) {
    size_t pos = 0;
    while (pos < limit) {
        unsigned char lead = 0;
        size_t need = 1;
        memcpy(&lead, src + pos, 1);
        if (lead >= 0xF0u) need = 4;
        else if (lead >= 0xE0u) need = 3;
        else if (lead >= 0xC2u) need = 2;
        else if (lead >= 0x80u) break;
        if (need > limit - pos) break;
        pos += need;
    }
    return pos;
}

uint8_t channels_sanitize_refusal(const char *src, size_t len, char out[CHANNELS_REFUSAL_TEXT_MAX]) {
    size_t limit = len > CHANNELS_REFUSAL_TEXT_MAX ? CHANNELS_REFUSAL_TEXT_MAX : len;
    size_t count;
    uint8_t result = 0;
    if (src == NULL || out == NULL || limit == 0) return 0;
    count = utf8_safe_len(src, limit);
    for (size_t idx = 0; idx < count; idx++) {
        unsigned char byte = 0;
        char chosen;
        memcpy(&byte, src + idx, 1);
        if (byte < 0x20u || byte == 0x7Fu) {
            chosen = ' ';
        } else {
            memcpy(&chosen, &byte, 1);
        }
        out[idx] = chosen;
    }
    if (count <= UINT8_MAX) memcpy(&result, &count, 1);
    return result;
}
