#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_again_asked_fields[] = {
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(run_again_asked, call_seq), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_again_asked, run_id), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(run_again_asked, note_bytes), .count = 1, .bounded = true, .low = 1, .high = RUN_NOTE_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_again_asked, source), .count = 1, .bounded = true,
     .low = RUN_SOURCE_SCREEN, .high = RUN_SOURCE_TOOL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_again_asked, reserved),
     .count = RUN_AGAIN_ASKED_RESERVED},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_again_asked, patch), .count = RUN_FOLLOW_HASH_BYTES},
};

static const ev_field run_follows_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_follows, run_id), .count = 1},
    {.name = "parent", .scalar = EV_U64, .offset = offsetof(run_follows, parent), .count = 1},
    {.name = "patch_bytes", .scalar = EV_U32, .offset = offsetof(run_follows, patch_bytes), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_follows, note_bytes),
     .count = 1, .bounded = true, .low = 1, .high = RUN_NOTE_MAX},
    {.name = "tries", .scalar = EV_U8, .offset = offsetof(run_follows, tries), .count = 1, .bounded = true, .low = 1,
     .high = RUN_TRIES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_follows, reserved), .count = 1},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_follows, base), .count = RUN_FOLLOW_HEX},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_follows, patch), .count = RUN_FOLLOW_HASH_BYTES},
};

static const ev_field run_clone_check_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_clone_check, run_id), .count = 1},
    {.name = "patch_bytes", .scalar = EV_U32, .offset = offsetof(run_clone_check, patch_bytes), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_clone_check, reserved),
     .count = RUN_CLONE_CHECK_RESERVED},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_clone_check, patch), .count = RUN_FOLLOW_HASH_BYTES},
};

const ev_entry run_again_asked_entry = {
    .name = "run.again.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_again_asked),
    .fields = run_again_asked_fields, .field_count = sizeof run_again_asked_fields / sizeof run_again_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_NOTE_MAX};

const ev_entry run_follows_entry = {
    .name = "run.follows", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_follows),
    .fields = run_follows_fields, .field_count = sizeof run_follows_fields / sizeof run_follows_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_NOTE_MAX};

const ev_entry run_clone_check_entry = {
    .name = "run.clone.check", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_clone_check),
    .fields = run_clone_check_fields, .field_count = sizeof run_clone_check_fields / sizeof run_clone_check_fields[0]};
