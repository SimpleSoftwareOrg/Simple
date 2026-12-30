#include "lib/mod/resilience/catalog/resilience_catalog.h"

static const ev_field resilience_machine_seen_fields[] = {
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(resilience_machine_seen, boot), .count = 1},
    {.name = "heard_us", .scalar = EV_I64, .offset = offsetof(resilience_machine_seen, heard_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "disk", .scalar = EV_U32, .offset = offsetof(resilience_machine_seen, disk), .count = 1},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_machine_seen, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_machine_seen, state), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_TAKEN_OUT},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_machine_seen, spare_bytes), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_list_seen_fields[] = {
    {.name = "place", .scalar = EV_U64, .offset = offsetof(resilience_list_seen, place), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "whole", .scalar = EV_U64, .offset = offsetof(resilience_list_seen, whole), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX - 1},
    {.name = "voters", .scalar = EV_U64, .offset = offsetof(resilience_list_seen, voters), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX - 1},
    {.name = "votes", .scalar = EV_U64, .offset = offsetof(resilience_list_seen, votes), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX - 1},
    {.name = "forgot", .scalar = EV_U64, .offset = offsetof(resilience_list_seen, forgot), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX - 1},
    {.name = "gap_from_us", .scalar = EV_I64, .offset = offsetof(resilience_list_seen, gap_from_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_list_seen, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(resilience_list_seen, number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "asides", .scalar = EV_U32, .offset = offsetof(resilience_list_seen, asides), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "writer", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, writer), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_MACHINE_MOST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, reason), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "by_itself", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, by_itself), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "known", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, known), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "gap_because", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, gap_because), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_list_seen, spare_bytes), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_copy_seen_fields[] = {
    {.name = "place", .scalar = EV_U64, .offset = offsetof(resilience_copy_seen, place), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "differs_at", .scalar = EV_U64, .offset = offsetof(resilience_copy_seen, differs_at), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_copy_seen, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "disk", .scalar = EV_U32, .offset = offsetof(resilience_copy_seen, disk), .count = 1},
    {.name = "behind_ms", .scalar = EV_U32, .offset = offsetof(resilience_copy_seen, behind_ms), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "differs_system", .scalar = EV_U16, .offset = offsetof(resilience_copy_seen, differs_system), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_SYSTEMS_MOST},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_copy_seen, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_copy_seen, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(resilience_copy_seen, reason), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "known", .scalar = EV_U8, .offset = offsetof(resilience_copy_seen, known), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_copy_seen, spare_bytes), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_tail_aside_fields[] = {
    {.name = "place", .scalar = EV_U64, .offset = offsetof(resilience_tail_aside, place), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(resilience_tail_aside, bytes), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_tail_aside, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(resilience_tail_aside, writer), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "records", .scalar = EV_U32, .offset = offsetof(resilience_tail_aside, records), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "disk", .scalar = EV_U32, .offset = offsetof(resilience_tail_aside, disk), .count = 1},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_tail_aside, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_tail_aside, spare_bytes), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_act_unknown_fields[] = {
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(resilience_act_unknown, seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(resilience_act_unknown, asked), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "sent_us", .scalar = EV_I64, .offset = offsetof(resilience_act_unknown, sent_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "cluster", .scalar = EV_U32, .offset = offsetof(resilience_act_unknown, cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_act_unknown, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(resilience_act_unknown, writer), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "service", .scalar = EV_U32, .offset = offsetof(resilience_act_unknown, service), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(resilience_act_unknown, system), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_SYSTEMS_MOST},
    {.name = "tries", .scalar = EV_U16, .offset = offsetof(resilience_act_unknown, tries), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(resilience_act_unknown, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(resilience_act_unknown, why), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_act_unknown, machine), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_MACHINE_MOST},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(resilience_act_unknown, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(resilience_act_unknown, project), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(resilience_act_unknown, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_event_aside_fields[] = {
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(resilience_event_aside, seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "machines", .scalar = EV_U64, .offset = offsetof(resilience_event_aside, machines), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX - 1},
    {.name = "cluster", .scalar = EV_U32, .offset = offsetof(resilience_event_aside, cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_event_aside, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(resilience_event_aside, writer), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "deaths", .scalar = EV_U16, .offset = offsetof(resilience_event_aside, deaths), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(resilience_event_aside, system), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_SYSTEMS_MOST},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(resilience_event_aside, kind), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_event_aside, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(resilience_event_aside, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(resilience_event_aside, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_file_missing_fields[] = {
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(resilience_file_missing, digest), .count = RESILIENCE_DIGEST_BYTES},
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(resilience_file_missing, seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cluster", .scalar = EV_U32, .offset = offsetof(resilience_file_missing, cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_file_missing, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(resilience_file_missing, writer), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(resilience_file_missing, system), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_SYSTEMS_MOST},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(resilience_file_missing, kind), .count = 1},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_file_missing, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_file_missing, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_file_missing, spare_bytes), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_files_seen_fields[] = {
    {.name = "set", .scalar = EV_CHAR, .offset = offsetof(resilience_files_seen, set), .count = RESILIENCE_SET_BYTES},
    {.name = "behind_bytes", .scalar = EV_U64, .offset = offsetof(resilience_files_seen, behind_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "left_out", .scalar = EV_U32, .offset = offsetof(resilience_files_seen, left_out), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "drops", .scalar = EV_U32, .offset = offsetof(resilience_files_seen, drops), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "from", .scalar = EV_U8, .offset = offsetof(resilience_files_seen, from), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "into", .scalar = EV_U8, .offset = offsetof(resilience_files_seen, into), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_MACHINE_MOST},
    {.name = "place", .scalar = EV_U8, .offset = offsetof(resilience_files_seen, place), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_files_seen, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(resilience_files_seen, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_way_seen_fields[] = {
    {.name = "heard_us", .scalar = EV_I64, .offset = offsetof(resilience_way_seen, heard_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "from_list", .scalar = EV_U32, .offset = offsetof(resilience_way_seen, from_list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "into_list", .scalar = EV_U32, .offset = offsetof(resilience_way_seen, into_list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(resilience_way_seen, state), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_way_seen, spare_bytes), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry resilience_machine_seen_entry = {
    .name = "resilience.machine_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_machine_seen),
    .fields = resilience_machine_seen_fields,
    .field_count = sizeof resilience_machine_seen_fields / sizeof resilience_machine_seen_fields[0]};

const ev_entry resilience_list_seen_entry = {
    .name = "resilience.list_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_list_seen),
    .fields = resilience_list_seen_fields,
    .field_count = sizeof resilience_list_seen_fields / sizeof resilience_list_seen_fields[0]};

const ev_entry resilience_copy_seen_entry = {
    .name = "resilience.copy_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_copy_seen),
    .fields = resilience_copy_seen_fields,
    .field_count = sizeof resilience_copy_seen_fields / sizeof resilience_copy_seen_fields[0]};

const ev_entry resilience_tail_aside_entry = {
    .name = "resilience.tail_aside", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_tail_aside),
    .fields = resilience_tail_aside_fields,
    .field_count = sizeof resilience_tail_aside_fields / sizeof resilience_tail_aside_fields[0]};

const ev_entry resilience_act_unknown_entry = {
    .name = "resilience.act_unknown", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_act_unknown),
    .fields = resilience_act_unknown_fields,
    .field_count = sizeof resilience_act_unknown_fields / sizeof resilience_act_unknown_fields[0]};

const ev_entry resilience_event_aside_entry = {
    .name = "resilience.event_aside", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_event_aside),
    .fields = resilience_event_aside_fields,
    .field_count = sizeof resilience_event_aside_fields / sizeof resilience_event_aside_fields[0]};

const ev_entry resilience_file_missing_entry = {
    .name = "resilience.file_missing", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_file_missing),
    .fields = resilience_file_missing_fields,
    .field_count = sizeof resilience_file_missing_fields / sizeof resilience_file_missing_fields[0]};

const ev_entry resilience_files_seen_entry = {
    .name = "resilience.files_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_files_seen),
    .fields = resilience_files_seen_fields,
    .field_count = sizeof resilience_files_seen_fields / sizeof resilience_files_seen_fields[0]};

const ev_entry resilience_way_seen_entry = {
    .name = "resilience.way_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_way_seen),
    .fields = resilience_way_seen_fields,
    .field_count = sizeof resilience_way_seen_fields / sizeof resilience_way_seen_fields[0]};
