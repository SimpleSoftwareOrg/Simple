#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_start_asked_fields[] = {
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(run_start_asked, call_seq), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_start_asked, issue), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_start_asked, wall_limit_ms), .count = 1},
    {.name = "steps", .scalar = EV_U16, .offset = offsetof(run_start_asked, steps), .count = 1},
    {.name = "given", .scalar = EV_U8, .offset = offsetof(run_start_asked, given), .count = 1, .bounded = true,
     .low = 0, .high = RUN_GIVEN_MOST},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_start_asked, source), .count = 1, .bounded = true,
     .low = RUN_SOURCE_SCREEN, .high = RUN_SOURCE_TOOL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_start_asked, reserved),
     .count = RUN_START_ASKED_RESERVED},
};

static const ev_field run_limits_set_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_limits_set, run_id), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_limits_set, wall_limit_ms), .count = 1, .bounded = true,
     .low = 1, .high = RUN_ASKED_WALL_MAX_MS},
    {.name = "steps", .scalar = EV_U16, .offset = offsetof(run_limits_set, steps), .count = 1, .bounded = true,
     .low = 1, .high = RUN_STEPS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_limits_set, reserved),
     .count = RUN_LIMITS_SET_RESERVED},
};

static const ev_field run_limits_reached_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_limits_reached, run_id), .count = 1},
    {.name = "most", .scalar = EV_U32, .offset = offsetof(run_limits_reached, most), .count = 1},
    {.name = "limit", .scalar = EV_U8, .offset = offsetof(run_limits_reached, limit), .count = 1, .bounded = true,
     .low = RUN_LIMIT_STEPS, .high = RUN_LIMIT_STEPS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_limits_reached, reserved),
     .count = RUN_LIMITS_REACHED_RESERVED},
};

static const ev_field run_place_set_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_place_set, run_id), .count = 1},
    {.name = "place", .scalar = EV_U8, .offset = offsetof(run_place_set, place), .count = 1, .bounded = true,
     .low = RUN_PLACE_FIRST, .high = RUN_PLACE_SECOND},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_place_set, reserved),
     .count = RUN_PLACE_SET_RESERVED},
};

const ev_entry run_start_asked_entry = {
    .name = "run.start.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_start_asked), .fields = run_start_asked_fields,
    .field_count = sizeof run_start_asked_fields / sizeof run_start_asked_fields[0]};

const ev_entry run_limits_set_entry = {
    .name = "run.limits.set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_limits_set), .fields = run_limits_set_fields,
    .field_count = sizeof run_limits_set_fields / sizeof run_limits_set_fields[0]};

const ev_entry run_limits_reached_entry = {
    .name = "run.limits.reached", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_limits_reached), .fields = run_limits_reached_fields,
    .field_count = sizeof run_limits_reached_fields / sizeof run_limits_reached_fields[0]};

const ev_entry run_place_set_entry = {
    .name = "run.place.set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_place_set), .fields = run_place_set_fields,
    .field_count = sizeof run_place_set_fields / sizeof run_place_set_fields[0]};
