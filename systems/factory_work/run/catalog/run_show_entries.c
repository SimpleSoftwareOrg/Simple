#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_show_asked_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_show_asked, run_id), .count = 1},
    {.name = "part", .scalar = EV_U32, .offset = offsetof(run_show_asked, part), .count = 1},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(run_show_asked, what), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .offset = offsetof(run_show_asked, reserved), .role = EV_RESERVED, .count = RUN_SHOW_ASKED_RESERVED},
};

static const ev_field run_show_read_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_show_read, run_id), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(run_show_read, conn), .count = 1},
    {.name = "part", .scalar = EV_U32, .offset = offsetof(run_show_read, part), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_show_read, bytes), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_show_read, hash), .count = RUN_SHOW_HASH_BYTES},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_show_read, source), .count = 1, .bounded = true, .low = RUN_SOURCE_SCREEN,
     .high = RUN_SOURCE_TOOL},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(run_show_read, what), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .offset = offsetof(run_show_read, reserved), .role = EV_RESERVED, .count = RUN_SHOW_READ_RESERVED},
};

static const ev_field run_show_part_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_show_part, run_id), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_show_part, hash), .count = RUN_SHOW_HASH_BYTES},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_show_part, bytes), .count = 1},
    {.name = "part", .scalar = EV_U32, .offset = offsetof(run_show_part, part), .count = 1},
    {.name = "parts", .scalar = EV_U32, .offset = offsetof(run_show_part, parts), .count = 1},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(run_show_part, rows), .count = 1},
    {.name = "marked", .scalar = EV_U32, .offset = offsetof(run_show_part, marked), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(run_show_part, text_bytes), .count = 1, .role = EV_TAIL_PART, .bounded = true, .low = 0,
     .high = RUN_SHOW_TEXT_MAX},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(run_show_part, lines), .count = RUN_SHOW_LINES_MAX},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(run_show_part, status), .count = 1, .bounded = true, .low = RUN_SHOW_WHOLE, .high = RUN_SHOW_LOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(run_show_part, what), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .offset = offsetof(run_show_part, reserved), .role = EV_RESERVED, .count = RUN_SHOW_PART_RESERVED},
};

const ev_entry run_show_asked_entry = {
    .name = "run.show.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_show_asked), .fields = run_show_asked_fields,
    .field_count = sizeof run_show_asked_fields / sizeof run_show_asked_fields[0]};

const ev_entry run_show_read_entry = {
    .name = "run.show.read", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_show_read), .fields = run_show_read_fields,
    .field_count = sizeof run_show_read_fields / sizeof run_show_read_fields[0]};

const ev_entry run_show_part_entry = {
    .name = "run.show.part", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_show_part), .fields = run_show_part_fields,
    .field_count = sizeof run_show_part_fields / sizeof run_show_part_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_SHOW_TEXT_MAX};
