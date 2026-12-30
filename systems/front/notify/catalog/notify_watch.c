#include "systems/front/notify/catalog/notify_watch.h"

#include <string.h>

static const ev_field notify_watch_fields[] = {
    {.name = "value", .scalar = EV_I64, .offset = offsetof(notify_watch, value), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "limit", .scalar = EV_I64, .offset = offsetof(notify_watch, limit), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(notify_watch, program), .count = NOTIFY_WATCH_PROGRAM_BYTES},
    {.name = "subject_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notify_watch, subject_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_WATCH_SUBJECT_MAX},
    {.name = "rule", .scalar = EV_U8, .offset = offsetof(notify_watch, rule), .count = 1,
     .bounded = true, .low = NOTIFY_WATCH_SLOW, .high = NOTIFY_WATCH_RULE_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(notify_watch, reserved), .count = NOTIFY_WATCH_RESERVED_BYTES},
};

const ev_entry notify_watch_began_entry = {
    .name = "notify.watch_began", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_watch),
    .fields = notify_watch_fields, .field_count = sizeof notify_watch_fields / sizeof notify_watch_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_WATCH_SUBJECT_MAX};

const ev_entry notify_watch_over_entry = {
    .name = "notify.watch_over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_watch),
    .fields = notify_watch_fields, .field_count = sizeof notify_watch_fields / sizeof notify_watch_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_WATCH_SUBJECT_MAX};

static bool notify_watch_figure(int64_t figure) {
    return figure >= 0 && figure <= UINT32_MAX;
}

bool notify_watch_valid(const notify_watch *event, uint32_t tail_bytes) {
    static const uint8_t none[NOTIFY_WATCH_RESERVED_BYTES] = {0};
    if (event == NULL || event->subject_bytes != tail_bytes || event->subject_bytes > NOTIFY_WATCH_SUBJECT_MAX) return false;
    if (event->rule < NOTIFY_WATCH_SLOW || event->rule > NOTIFY_WATCH_RULE_LAST) return false;
    if (!notify_watch_figure(event->value) || !notify_watch_figure(event->limit)) return false;
    if ((event->rule == NOTIFY_WATCH_ROOM) != (event->subject_bytes > 0u)) return false;
    return memcmp(event->reserved, none, sizeof none) == 0;
}
