#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_SAID_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_SAID_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { RUN_SAID_READY_BYTES = 64, RUN_SAID_HASH_BYTES = 32, RUN_SAID_READY_RESERVED = 6, RUN_SAID_READ_BYTES = 96, RUN_SAID_READ_RESERVED = 5 };

enum { RUN_SAID_READING = 1, RUN_SAID_UNREAD = 2, RUN_SAID_BUSY = 3, RUN_SAID_RESTARTED = 4, RUN_SAID_PART = 5, RUN_SAID_WHOLE = 6 };

enum { RUN_SAID_CLAIMS_ALONE = 0, RUN_SAID_CLAIMS_NEXT = 1, RUN_SAID_CLAIMS_PULL = 2 };

typedef struct run_said_ready {
    uint64_t run_id;
    uint32_t bytes;
    uint32_t message_bytes;
    uint32_t commands;
    uint32_t failed;
    uint8_t status;
    uint8_t message;
    uint8_t reserved[RUN_SAID_READY_RESERVED];
    uint8_t hash[RUN_SAID_HASH_BYTES];
} run_said_ready;

typedef struct run_said_read {
    uint64_t run_id;
    uint64_t conn;
    uint32_t part;
    uint32_t bytes;
    uint8_t hash[RUN_SAID_HASH_BYTES];
    uint8_t report[RUN_SAID_HASH_BYTES];
    uint8_t source;
    uint8_t status;
    uint8_t claims;
    uint8_t reserved[RUN_SAID_READ_RESERVED];
} run_said_read;

_Static_assert(sizeof(run_said_read) == RUN_SAID_READ_BYTES, "run.said.read is 96 bytes");
_Static_assert(offsetof(run_said_read, hash) == 24, "run.said.read.hash at 24");
_Static_assert(offsetof(run_said_read, source) == 88, "run.said.read.source at 88");
_Static_assert(offsetof(run_said_read, status) == 89, "run.said.read.status at 89");
_Static_assert(offsetof(run_said_read, claims) == 90, "run.said.read.claims at 90");
_Static_assert(sizeof(run_said_ready) == RUN_SAID_READY_BYTES, "run.said.ready is 64 bytes");
_Static_assert(offsetof(run_said_ready, status) == 24, "run.said.ready.status at 24");
_Static_assert(offsetof(run_said_ready, hash) == 32, "run.said.ready.hash at 32");

extern const ev_entry run_said_ready_entry;
extern const ev_entry run_said_read_entry;

#endif
