#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_said_ready_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_said_ready, run_id), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_said_ready, bytes), .count = 1},
    {.name = "message_bytes", .scalar = EV_U32, .offset = offsetof(run_said_ready, message_bytes), .count = 1},
    {.name = "commands", .scalar = EV_U32, .offset = offsetof(run_said_ready, commands), .count = 1},
    {.name = "failed", .scalar = EV_U32, .offset = offsetof(run_said_ready, failed), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(run_said_ready, status), .count = 1, .bounded = true, .low = RUN_SAID_UNREAD,
     .high = RUN_SAID_WHOLE},
    {.name = "message", .scalar = EV_U8, .offset = offsetof(run_said_ready, message), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .offset = offsetof(run_said_ready, reserved), .role = EV_RESERVED, .count = RUN_SAID_READY_RESERVED},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_said_ready, hash), .count = RUN_SAID_HASH_BYTES},
};

static const ev_field run_said_read_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_said_read, run_id), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(run_said_read, conn), .count = 1},
    {.name = "part", .scalar = EV_U32, .offset = offsetof(run_said_read, part), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_said_read, bytes), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_said_read, hash), .count = RUN_SAID_HASH_BYTES},
    {.name = "report", .scalar = EV_U8, .offset = offsetof(run_said_read, report), .count = RUN_SAID_HASH_BYTES},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_said_read, source), .count = 1, .bounded = true, .low = RUN_SOURCE_SCREEN,
     .high = RUN_SOURCE_TOOL},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(run_said_read, status), .count = 1, .bounded = true, .low = 0,
     .high = RUN_SAID_WHOLE},
    {.name = "claims", .scalar = EV_U8, .offset = offsetof(run_said_read, claims), .count = 1, .bounded = true, .low = RUN_SAID_CLAIMS_ALONE,
     .high = RUN_SAID_CLAIMS_PULL},
    {.name = "reserved", .scalar = EV_U8, .offset = offsetof(run_said_read, reserved), .role = EV_RESERVED, .count = RUN_SAID_READ_RESERVED},
};

const ev_entry run_said_ready_entry = {
    .name = "run.said.ready", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_said_ready), .fields = run_said_ready_fields,
    .field_count = sizeof run_said_ready_fields / sizeof run_said_ready_fields[0]};

const ev_entry run_said_read_entry = {
    .name = "run.said.read", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_said_read), .fields = run_said_read_fields,
    .field_count = sizeof run_said_read_fields / sizeof run_said_read_fields[0]};
