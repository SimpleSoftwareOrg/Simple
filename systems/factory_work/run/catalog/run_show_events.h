#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_SHOW_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_SHOW_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_SHOW_ASKED_BYTES = 16,
    RUN_SHOW_READ_BYTES = 64,
    RUN_SHOW_PART_BYTES = 96,
    RUN_SHOW_HASH_BYTES = 32,
    RUN_SHOW_LINES_MAX = 6,
    RUN_SHOW_ASKED_RESERVED = 3,
    RUN_SHOW_READ_RESERVED = 6,
    RUN_SHOW_PART_RESERVED = 6
};

enum { RUN_SHOW_TEXT_MAX = 8000, RUN_SHOW_ROWS_MAX = 240, RUN_SHOW_WIDTH = 66 };

enum { RUN_SHOW_LOG = 1, RUN_SHOW_PATCH = 2, RUN_SHOW_SAID = 3 };

enum { RUN_SHOW_WHOLE = 0, RUN_SHOW_LOST = 1 };

typedef struct run_show_asked {
    uint64_t run_id;
    uint32_t part;
    uint8_t what;
    uint8_t reserved[RUN_SHOW_ASKED_RESERVED];
} run_show_asked;

typedef struct run_show_read {
    uint64_t run_id;
    uint64_t conn;
    uint32_t part;
    uint32_t bytes;
    uint8_t hash[RUN_SHOW_HASH_BYTES];
    uint8_t source;
    uint8_t what;
    uint8_t reserved[RUN_SHOW_READ_RESERVED];
} run_show_read;

typedef struct run_show_part {
    uint64_t run_id;
    uint8_t hash[RUN_SHOW_HASH_BYTES];
    uint32_t bytes;
    uint32_t part;
    uint32_t parts;
    uint32_t rows;
    uint32_t marked;
    uint32_t text_bytes;
    uint32_t lines[RUN_SHOW_LINES_MAX];
    uint8_t status;
    uint8_t what;
    uint8_t reserved[RUN_SHOW_PART_RESERVED];
} run_show_part;

_Static_assert(sizeof(run_show_asked) == RUN_SHOW_ASKED_BYTES, "run.show.asked is 16 bytes");
_Static_assert(offsetof(run_show_asked, what) == 12, "run.show.asked.what at 12");
_Static_assert(sizeof(run_show_read) == RUN_SHOW_READ_BYTES, "run.show.read is 64 bytes");
_Static_assert(offsetof(run_show_read, source) == 56, "run.show.read.source at 56");
_Static_assert(offsetof(run_show_read, what) == 57, "run.show.read.what at 57");
_Static_assert(sizeof(run_show_part) == RUN_SHOW_PART_BYTES, "run.show.part is 96 bytes");
_Static_assert(offsetof(run_show_part, text_bytes) == 60, "run.show.part.text_bytes at 60");
_Static_assert(offsetof(run_show_part, what) == 89, "run.show.part.what at 89");

extern const ev_entry run_show_asked_entry;
extern const ev_entry run_show_read_entry;
extern const ev_entry run_show_part_entry;

#endif
