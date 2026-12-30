#ifndef LIB_DRV_OUTINDEX_OUTINDEX_H
#define LIB_DRV_OUTINDEX_OUTINDEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

enum { OUTINDEX_KEYS = 262144, OUTINDEX_SLOTS = 16, OUTINDEX_PLACES = 64, OUTINDEX_PINS = 16384, OUTINDEX_WAIT_MS = 1000 };

enum { OUTINDEX_DIGEST_BYTES = 32, OUTINDEX_FOLDER_BYTES = 1000, OUTINDEX_PATH_BYTES = 1024, OUTINDEX_WINDOW = 630 };

enum { OUTINDEX_FIXED_ROWS = 1 + OUTINDEX_SLOTS, OUTINDEX_ROWS = OUTINDEX_FIXED_ROWS + OUTINDEX_KEYS, OUTINDEX_BUCKETS = 2 * OUTINDEX_KEYS };

typedef enum outindex_rc {
    OUTINDEX_OK = 0,
    OUTINDEX_BUSY,
    OUTINDEX_TAKEN,
    OUTINDEX_FULL,
    OUTINDEX_NO_ROOM,
    OUTINDEX_DAMAGED,
    OUTINDEX_FAILED,
    OUTINDEX_ARGUMENT
} outindex_rc;

typedef struct outindex_digest {
    uint8_t bytes[OUTINDEX_DIGEST_BYTES];
} outindex_digest;

typedef struct outindex_ports {
    ports_kfs_t files;
    ports_clock_t clock;
    core_str_t folder;
    ports_lock_t file_lock;
    ports_lock_t slot_lock;
    ports_lock_t pins_lock;
    ports_lock_t probe_lock;
} outindex_ports;

typedef struct outindex_result {
    outindex_digest key;
    outindex_digest digest;
    uint64_t workspace;
    uint64_t edit;
    uint32_t hour;
} outindex_result;

typedef struct outindex_slot {
    uint64_t project;
    outindex_digest engine;
    outindex_digest tree;
    uint32_t modes;
    uint32_t trust_group;
    uint64_t used_s;
    bool busy;
} outindex_slot;

typedef struct outindex_row {
    uint64_t sum;
    uint32_t kind;
    uint32_t number;
    uint64_t first;
    uint64_t second;
    uint64_t third;
    outindex_digest name;
    outindex_digest digest;
} outindex_row;

typedef struct outindex_pinfile {
    uint64_t sum;
    uint64_t count;
    outindex_digest digests[OUTINDEX_PINS];
} outindex_pinfile;

typedef struct outindex_pinned {
    const outindex_digest *digests;
    size_t count;
} outindex_pinned;

typedef struct outindex {
    outindex_ports ports;
    bool ready;
    bool held;
    bool doubtful;
    uint32_t slot;
    uint32_t place;
    uint32_t count;
    uint32_t waiting;
    uint64_t generation;
    uint64_t file_rows;
    size_t folder_bytes;
    char path[OUTINDEX_PATH_BYTES];
    uint32_t buckets[OUTINDEX_BUCKETS];
    outindex_row rows[OUTINDEX_ROWS];
    outindex_row window[OUTINDEX_WINDOW];
    outindex_pinfile own;
    outindex_pinfile other;
} outindex;

__attribute__((warn_unused_result)) outindex_rc outindex_open(outindex *index, const outindex_ports *ports);
void outindex_close(outindex *index);

__attribute__((warn_unused_result)) outindex_rc outindex_hold(outindex *index);
void outindex_release(outindex *index);

__attribute__((warn_unused_result)) bool outindex_find(const outindex *index, const outindex_digest *key, outindex_result *result);
__attribute__((warn_unused_result)) uint32_t outindex_count(const outindex *index);
__attribute__((warn_unused_result)) bool outindex_at(const outindex *index, uint32_t number, outindex_result *result);

__attribute__((warn_unused_result)) outindex_rc outindex_add(outindex *index, const outindex_result *results, size_t count);
__attribute__((warn_unused_result)) outindex_rc outindex_use(outindex *index, const outindex_digest *keys, size_t count, uint32_t hour);
__attribute__((warn_unused_result)) outindex_rc outindex_drop(outindex *index, const outindex_digest *keys, size_t count);

__attribute__((warn_unused_result)) outindex_rc outindex_slots(outindex *index, outindex_slot slots[OUTINDEX_SLOTS]);
__attribute__((warn_unused_result)) outindex_rc outindex_slot_take(outindex *index, uint32_t number, outindex_slot *slot);
__attribute__((warn_unused_result)) outindex_rc outindex_slot_write(outindex *index, const outindex_slot *slot);
__attribute__((warn_unused_result)) outindex_rc outindex_slot_leave(outindex *index);

__attribute__((warn_unused_result)) outindex_rc outindex_pin(outindex *index, const outindex_digest *digests, size_t count);
__attribute__((warn_unused_result)) outindex_rc outindex_unpin(outindex *index, const outindex_digest *digests, size_t count);
__attribute__((warn_unused_result)) outindex_rc outindex_pins(outindex *index, uint32_t place, outindex_pinned *pinned);

#endif
