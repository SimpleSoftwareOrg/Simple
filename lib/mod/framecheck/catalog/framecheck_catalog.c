#include "lib/mod/framecheck/catalog/framecheck_catalog.h"

static const ev_field framecheck_wanted_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(framecheck_wanted, request_num), .count = 1},
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, frame_hash),
     .count = FRAMECHECK_HASH_BYTES},
    {.name = "ref_hash", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, ref_hash),
     .count = FRAMECHECK_HASH_BYTES},
    {.name = "left", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, left), .count = 1},
    {.name = "top", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, top), .count = 1},
    {.name = "width", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, width), .count = 1},
    {.name = "height", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, height), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, kind), .count = 1,
     .bounded = true, .low = FRAMECHECK_KIND_HASH, .high = FRAMECHECK_KIND_CROP},
    {.name = "tol_pct", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, tol_pct), .count = 1,
     .bounded = true, .low = 0, .high = FRAMECHECK_TOL_MAX},
    {.name = "delta", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, delta), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(framecheck_wanted, reserved), .count = 5},
};

static const ev_field framecheck_done_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(framecheck_done, request_num), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(framecheck_done, outcome), .count = 1,
     .bounded = true, .low = FRAMECHECK_MATCH, .high = FRAMECHECK_REQUEST_BAD},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(framecheck_done, reserved), .count = 3},
    {.name = "differing", .scalar = EV_U32, .offset = offsetof(framecheck_done, differing), .count = 1},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(framecheck_done, digest),
     .count = FRAMECHECK_HASH_BYTES},
};

const ev_entry framecheck_wanted_entry = {
    .name = "framecheck.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(framecheck_wanted), .fields = framecheck_wanted_fields,
    .field_count = sizeof framecheck_wanted_fields / sizeof framecheck_wanted_fields[0]};

const ev_entry framecheck_done_entry = {
    .name = "framecheck.done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(framecheck_done), .fields = framecheck_done_fields,
    .field_count = sizeof framecheck_done_fields / sizeof framecheck_done_fields[0]};

static const ev_entry *const framecheck_entries[] = {
    &framecheck_wanted_entry,
    &framecheck_done_entry,
};

const ev_catalog framecheck_library = {
    .name = "framecheck",
    .scope = EV_SCOPE_LIBRARY,
    .entries = framecheck_entries,
    .entry_count = sizeof framecheck_entries / sizeof framecheck_entries[0],
};
