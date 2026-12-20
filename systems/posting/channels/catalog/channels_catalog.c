#include "systems/posting/channels/catalog/channels_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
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
};

static const ev_catalog *const channels_libraries[] = {&clock_library, &outcall_library};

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
