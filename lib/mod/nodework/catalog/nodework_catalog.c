#include "lib/mod/nodework/catalog/nodework_catalog.h"

static const ev_field nodework_seen_fields[] = {
    {.name = "key.seq", .scalar = EV_U64, .offset = offsetof(nodework_seen, key.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key.cluster", .scalar = EV_U32, .offset = offsetof(nodework_seen, key.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key.epoch", .scalar = EV_U32, .offset = offsetof(nodework_seen, key.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "code", .scalar = EV_I32, .offset = offsetof(nodework_seen, code), .count = 1},
    {.name = "cpu_ms", .scalar = EV_U32, .offset = offsetof(nodework_seen, cpu_ms), .count = 1},
    {.name = "peak_kib", .scalar = EV_U32, .offset = offsetof(nodework_seen, peak_kib), .count = 1},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(nodework_seen, phase), .count = 1,
     .bounded = true, .low = NODEWORK_ACCEPTED, .high = NODEWORK_ENDED},
    {.name = "cause", .scalar = EV_U8, .offset = offsetof(nodework_seen, cause), .count = 1,
     .bounded = true, .low = NODEWORK_CAUSE_NONE, .high = NODEWORK_CAUSE_LOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_seen, reserved), .count = 2},
    {.name = "spec_digest", .scalar = EV_U8, .offset = offsetof(nodework_seen, spec_digest), .count = NODEWORK_DIGEST_BYTES},
    {.name = "result_digest", .scalar = EV_U8, .offset = offsetof(nodework_seen, result_digest), .count = NODEWORK_DIGEST_BYTES},
};

static const ev_field nodework_report_fields[] = {
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(nodework_report, boot), .count = 1},
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(nodework_report, starts), .count = 1},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(nodework_report, number), .count = 1},
    {.name = "size.memory_bytes", .scalar = EV_U64, .offset = offsetof(nodework_report, size.memory_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "size.disk_bytes", .scalar = EV_U64, .offset = offsetof(nodework_report, size.disk_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "size.network_bytes", .scalar = EV_U64, .offset = offsetof(nodework_report, size.network_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "size.cpu_milli", .scalar = EV_U32, .offset = offsetof(nodework_report, size.cpu_milli), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX / NODEWORK_SUM_MOST},
    {.name = "size.disk_operations", .scalar = EV_U32, .offset = offsetof(nodework_report, size.disk_operations), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX / NODEWORK_SUM_MOST},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(nodework_report, node), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_NODE_LAST},
    {.name = "no_new_work", .scalar = EV_U8, .offset = offsetof(nodework_report, no_new_work), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(nodework_report, count), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_TRIES_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_report, reserved), .count = 4},
};

static const ev_field nodework_want_fields[] = {
    {.name = "key.seq", .scalar = EV_U64, .offset = offsetof(nodework_want, key.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key.cluster", .scalar = EV_U32, .offset = offsetof(nodework_want, key.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key.epoch", .scalar = EV_U32, .offset = offsetof(nodework_want, key.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "job", .scalar = EV_U64, .offset = offsetof(nodework_want, job), .count = 1},
    {.name = "demand.memory_bytes", .scalar = EV_U64, .offset = offsetof(nodework_want, demand.memory_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.disk_bytes", .scalar = EV_U64, .offset = offsetof(nodework_want, demand.disk_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.network_bytes", .scalar = EV_U64, .offset = offsetof(nodework_want, demand.network_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.cpu_milli", .scalar = EV_U32, .offset = offsetof(nodework_want, demand.cpu_milli), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.disk_operations", .scalar = EV_U32, .offset = offsetof(nodework_want, demand.disk_operations), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX / NODEWORK_SUM_MOST},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(nodework_want, wall_limit_ms), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_WALL_MOST_MS},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(nodework_want, node), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_NODE_LAST},
    {.name = "verb", .scalar = EV_U8, .offset = offsetof(nodework_want, verb), .count = 1,
     .bounded = true, .low = NODEWORK_RUN, .high = NODEWORK_FORGET},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_want, reserved), .count = 1},
    {.name = "spec_digest", .scalar = EV_U8, .offset = offsetof(nodework_want, spec_digest), .count = NODEWORK_DIGEST_BYTES},
};

static const ev_field nodework_refused_fields[] = {
    {.name = "key.seq", .scalar = EV_U64, .offset = offsetof(nodework_refused, key.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key.cluster", .scalar = EV_U32, .offset = offsetof(nodework_refused, key.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key.epoch", .scalar = EV_U32, .offset = offsetof(nodework_refused, key.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(nodework_refused, node), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_NODE_LAST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(nodework_refused, reason), .count = 1,
     .bounded = true, .low = NODEWORK_NO_ROOM, .high = NODEWORK_OTHER_WORK},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_refused, reserved), .count = 5},
};

static const ev_field nodework_beat_fields[] = {
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(nodework_beat, boot), .count = 1},
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(nodework_beat, starts), .count = 1},
    {.name = "own_ms", .scalar = EV_U64, .offset = offsetof(nodework_beat, own_ms), .count = 1},
    {.name = "heard_ms", .scalar = EV_U64, .offset = offsetof(nodework_beat, heard_ms), .count = 1},
    {.name = "heard_starts", .scalar = EV_U64, .offset = offsetof(nodework_beat, heard_starts), .count = 1},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(nodework_beat, node), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_NODE_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_beat, reserved), .count = 6},
};

static const ev_field nodework_job_wanted_fields[] = {
    {.name = "kind", .scalar = EV_U64, .offset = offsetof(nodework_job_wanted, kind), .count = 1},
    {.name = "forecast", .scalar = EV_U64, .offset = offsetof(nodework_job_wanted, forecast), .count = 1},
    {.name = "demand.memory_bytes", .scalar = EV_U64, .offset = offsetof(nodework_job_wanted, demand.memory_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.disk_bytes", .scalar = EV_U64, .offset = offsetof(nodework_job_wanted, demand.disk_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.network_bytes", .scalar = EV_U64, .offset = offsetof(nodework_job_wanted, demand.network_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.cpu_milli", .scalar = EV_U32, .offset = offsetof(nodework_job_wanted, demand.cpu_milli), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX / NODEWORK_SUM_MOST},
    {.name = "demand.disk_operations", .scalar = EV_U32, .offset = offsetof(nodework_job_wanted, demand.disk_operations), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX / NODEWORK_SUM_MOST},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(nodework_job_wanted, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = NODEWORK_WALL_MOST_MS},
    {.name = "run_ms", .scalar = EV_U32, .offset = offsetof(nodework_job_wanted, run_ms), .count = 1},
    {.name = "processor_ms", .scalar = EV_U32, .offset = offsetof(nodework_job_wanted, processor_ms), .count = 1},
    {.name = "work_class", .scalar = EV_U8, .offset = offsetof(nodework_job_wanted, work_class), .count = 1,
     .bounded = true, .low = NODEWORK_PURE, .high = NODEWORK_EXCLUSIVE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_job_wanted, reserved), .count = 3},
    {.name = "spec_digest", .scalar = EV_U8, .offset = offsetof(nodework_job_wanted, spec_digest), .count = NODEWORK_DIGEST_BYTES},
};

static const ev_field nodework_node_changed_fields[] = {
    {.name = "node", .scalar = EV_U16, .offset = offsetof(nodework_node_changed, node), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_NODE_LAST},
    {.name = "health", .scalar = EV_U8, .offset = offsetof(nodework_node_changed, health), .count = 1,
     .bounded = true, .low = NODEWORK_HEALTHY, .high = NODEWORK_AWAY},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_node_changed, reserved), .count = 5},
};

static const ev_field nodework_look_fields[] = {
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_look, reserved), .count = 8},
};

static const ev_field nodework_placed_fields[] = {
    {.name = "job", .scalar = EV_U64, .offset = offsetof(nodework_placed, job), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cluster", .scalar = EV_U32, .offset = offsetof(nodework_placed, cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "epoch", .scalar = EV_U32, .offset = offsetof(nodework_placed, epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(nodework_placed, node), .count = 1,
     .bounded = true, .low = 0, .high = NODEWORK_NODE_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_placed, reserved), .count = 6},
};

static const ev_field nodework_ended_fields[] = {
    {.name = "key.seq", .scalar = EV_U64, .offset = offsetof(nodework_ended, key.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key.cluster", .scalar = EV_U32, .offset = offsetof(nodework_ended, key.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key.epoch", .scalar = EV_U32, .offset = offsetof(nodework_ended, key.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "job", .scalar = EV_U64, .offset = offsetof(nodework_ended, job), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "code", .scalar = EV_I32, .offset = offsetof(nodework_ended, code), .count = 1},
    {.name = "cpu_ms", .scalar = EV_U32, .offset = offsetof(nodework_ended, cpu_ms), .count = 1},
    {.name = "peak_kib", .scalar = EV_U32, .offset = offsetof(nodework_ended, peak_kib), .count = 1},
    {.name = "cause", .scalar = EV_U8, .offset = offsetof(nodework_ended, cause), .count = 1,
     .bounded = true, .low = NODEWORK_CAUSE_EXIT, .high = NODEWORK_CAUSE_LOST},
    {.name = "is_result", .scalar = EV_U8, .offset = offsetof(nodework_ended, is_result), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_ended, reserved), .count = 2},
    {.name = "result_digest", .scalar = EV_U8, .offset = offsetof(nodework_ended, result_digest), .count = NODEWORK_DIGEST_BYTES},
};

static const ev_field nodework_not_started_fields[] = {
    {.name = "key.seq", .scalar = EV_U64, .offset = offsetof(nodework_not_started, key.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key.cluster", .scalar = EV_U32, .offset = offsetof(nodework_not_started, key.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key.epoch", .scalar = EV_U32, .offset = offsetof(nodework_not_started, key.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "job", .scalar = EV_U64, .offset = offsetof(nodework_not_started, job), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(nodework_not_started, reason), .count = 1,
     .bounded = true, .low = NODEWORK_NO_ROOM, .high = NODEWORK_OTHER_WORK},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_not_started, reserved), .count = 7},
};

static const ev_field nodework_job_dropped_fields[] = {
    {.name = "job", .scalar = EV_U64, .offset = offsetof(nodework_job_dropped, job), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(nodework_job_dropped, reason), .count = 1,
     .bounded = true, .low = NODEWORK_BOOK_FULL, .high = NODEWORK_TOO_MANY_TRIES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(nodework_job_dropped, reserved), .count = 7},
};

const ev_entry nodework_report_entry = {
    .name = "nodework.report", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_report),
    .fields = nodework_report_fields, .field_count = sizeof nodework_report_fields / sizeof nodework_report_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = NODEWORK_TRIES_MOST * sizeof(nodework_seen), .tail_record_bytes = sizeof(nodework_seen),
    .tail_fields = nodework_seen_fields, .tail_field_count = sizeof nodework_seen_fields / sizeof nodework_seen_fields[0]};

const ev_entry nodework_want_entry = {
    .name = "nodework.want", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_want),
    .fields = nodework_want_fields, .field_count = sizeof nodework_want_fields / sizeof nodework_want_fields[0]};

const ev_entry nodework_refused_entry = {
    .name = "nodework.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_refused),
    .fields = nodework_refused_fields, .field_count = sizeof nodework_refused_fields / sizeof nodework_refused_fields[0]};

const ev_entry nodework_beat_entry = {
    .name = "nodework.beat", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_beat),
    .fields = nodework_beat_fields, .field_count = sizeof nodework_beat_fields / sizeof nodework_beat_fields[0]};

const ev_entry nodework_job_wanted_entry = {
    .name = "nodework.job_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_job_wanted),
    .fields = nodework_job_wanted_fields, .field_count = sizeof nodework_job_wanted_fields / sizeof nodework_job_wanted_fields[0]};

const ev_entry nodework_node_changed_entry = {
    .name = "nodework.node_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_node_changed),
    .fields = nodework_node_changed_fields, .field_count = sizeof nodework_node_changed_fields / sizeof nodework_node_changed_fields[0]};

const ev_entry nodework_look_entry = {
    .name = "nodework.look", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_look),
    .fields = nodework_look_fields, .field_count = sizeof nodework_look_fields / sizeof nodework_look_fields[0]};

const ev_entry nodework_placed_entry = {
    .name = "nodework.placed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_placed),
    .fields = nodework_placed_fields, .field_count = sizeof nodework_placed_fields / sizeof nodework_placed_fields[0]};

const ev_entry nodework_ended_entry = {
    .name = "nodework.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_ended),
    .fields = nodework_ended_fields, .field_count = sizeof nodework_ended_fields / sizeof nodework_ended_fields[0]};

const ev_entry nodework_not_started_entry = {
    .name = "nodework.not_started", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_not_started),
    .fields = nodework_not_started_fields, .field_count = sizeof nodework_not_started_fields / sizeof nodework_not_started_fields[0]};

const ev_entry nodework_job_dropped_entry = {
    .name = "nodework.job_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(nodework_job_dropped),
    .fields = nodework_job_dropped_fields, .field_count = sizeof nodework_job_dropped_fields / sizeof nodework_job_dropped_fields[0]};

static const ev_entry *const nodework_entries[] = {
    &nodework_report_entry,
    &nodework_want_entry,
    &nodework_refused_entry,
    &nodework_beat_entry,
    &nodework_job_wanted_entry,
    &nodework_node_changed_entry,
    &nodework_look_entry,
    &nodework_placed_entry,
    &nodework_ended_entry,
    &nodework_not_started_entry,
    &nodework_job_dropped_entry,
};

const ev_catalog nodework_library = {
    .name = "nodework",
    .scope = EV_SCOPE_LIBRARY,
    .entries = nodework_entries,
    .entry_count = sizeof nodework_entries / sizeof nodework_entries[0],
};
