#include "lib/mod/buslink/catalog/buslink_catalog.h"

static const ev_field buslink_arrived_fields[] = {
    {.name = "list", .scalar = EV_U32, .offset = offsetof(buslink_arrived, list), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(buslink_arrived, system), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(buslink_arrived, kind), .count = 1},
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(buslink_arrived, seq), .count = 1},
    {.name = "before", .scalar = EV_U64, .offset = offsetof(buslink_arrived, before), .count = 1},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(buslink_arrived, writer), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(buslink_arrived, bytes), .count = 1,
     .bounded = true, .low = 0, .high = BUSLINK_EVENT_MOST},
    {.name = "time_us", .scalar = EV_I64, .offset = offsetof(buslink_arrived, time_us), .count = 1},
    {.name = "cluster", .scalar = EV_U32, .offset = offsetof(buslink_arrived, cluster), .count = 1},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(buslink_arrived, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buslink_hole_fields[] = {
    {.name = "list", .scalar = EV_U32, .offset = offsetof(buslink_hole, list), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(buslink_hole, system), .count = 1},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(buslink_hole, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "last", .scalar = EV_U64, .offset = offsetof(buslink_hole, last), .count = 1},
    {.name = "before", .scalar = EV_U64, .offset = offsetof(buslink_hole, before), .count = 1},
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(buslink_hole, seq), .count = 1},
};

static const ev_field buslink_refused_fields[] = {
    {.name = "list", .scalar = EV_U32, .offset = offsetof(buslink_refused, list), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(buslink_refused, system), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(buslink_refused, kind), .count = 1},
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(buslink_refused, seq), .count = 1},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(buslink_refused, writer), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(buslink_refused, bytes), .count = 1,
     .bounded = true, .low = 0, .high = BUSLINK_EVENT_MOST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(buslink_refused, reason), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(buslink_refused, spare_bytes), .count = 3,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(buslink_refused, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buslink_peer_fields[] = {
    {.name = "list", .scalar = EV_U32, .offset = offsetof(buslink_peer, list), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(buslink_peer, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(buslink_peer, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(buslink_peer, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(buslink_peer, since_us), .count = 1},
};

const ev_entry buslink_arrived_entry = {
    .name = "buslink.arrived", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buslink_arrived),
    .fields = buslink_arrived_fields, .field_count = sizeof buslink_arrived_fields / sizeof buslink_arrived_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BUSLINK_EVENT_MOST};

const ev_entry buslink_hole_entry = {
    .name = "buslink.hole", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(buslink_hole),
    .fields = buslink_hole_fields, .field_count = sizeof buslink_hole_fields / sizeof buslink_hole_fields[0]};

const ev_entry buslink_refused_entry = {
    .name = "buslink.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buslink_refused),
    .fields = buslink_refused_fields, .field_count = sizeof buslink_refused_fields / sizeof buslink_refused_fields[0]};

const ev_entry buslink_peer_entry = {
    .name = "buslink.peer", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buslink_peer),
    .fields = buslink_peer_fields, .field_count = sizeof buslink_peer_fields / sizeof buslink_peer_fields[0]};

static const ev_entry *const buslink_entries[] = {&buslink_arrived_entry, &buslink_hole_entry, &buslink_refused_entry,
                                                  &buslink_peer_entry};

const ev_catalog buslink_library = {
    .name = "buslink",
    .scope = EV_SCOPE_LIBRARY,
    .entries = buslink_entries,
    .entry_count = sizeof buslink_entries / sizeof buslink_entries[0],
};
