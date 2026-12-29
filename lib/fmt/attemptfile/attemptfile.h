#ifndef LIB_FMT_ATTEMPTFILE_ATTEMPTFILE_H
#define LIB_FMT_ATTEMPTFILE_ATTEMPTFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { ATTEMPTFILE_NAME_BYTES = 54, ATTEMPTFILE_DIGEST_BYTES = 32, ATTEMPTFILE_CLOSED_KEYS = 256 };

enum {
    ATTEMPTFILE_SPEC_BYTES = 136,
    ATTEMPTFILE_STARTED_BYTES = 64,
    ATTEMPTFILE_END_BYTES = 104,
    ATTEMPTFILE_CLOSED_BYTES = 2112
};

typedef enum attemptfile_kind {
    ATTEMPTFILE_NONE = 0,
    ATTEMPTFILE_SPEC = 1,
    ATTEMPTFILE_STARTED = 2,
    ATTEMPTFILE_END = 3
} attemptfile_kind;

typedef enum attemptfile_cause {
    ATTEMPTFILE_CAUSE_NONE = 0,
    ATTEMPTFILE_CAUSE_EXIT = 1,
    ATTEMPTFILE_CAUSE_WALL = 2,
    ATTEMPTFILE_CAUSE_STOPPED = 3,
    ATTEMPTFILE_CAUSE_MEMORY = 4,
    ATTEMPTFILE_CAUSE_DISK = 5,
    ATTEMPTFILE_CAUSE_REBOOT = 6,
    ATTEMPTFILE_CAUSE_LOST = 7
} attemptfile_cause;

typedef struct attemptfile_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} attemptfile_key;

typedef struct attemptfile_demand {
    uint64_t memory_bytes;
    uint64_t disk_bytes;
    uint64_t network_bytes;
    uint32_t cpu_milli;
    uint32_t disk_operations;
} attemptfile_demand;

typedef struct attemptfile_spec {
    attemptfile_key key;
    uint64_t job;
    uint64_t wall_limit_ms;
    attemptfile_demand demand;
    uint8_t spec_digest[ATTEMPTFILE_DIGEST_BYTES];
} attemptfile_spec;

typedef struct attemptfile_started {
    attemptfile_key key;
    uint64_t boot;
} attemptfile_started;

typedef struct attemptfile_end {
    attemptfile_key key;
    uint32_t cause;
    int32_t code;
    uint32_t cpu_ms;
    uint32_t peak_kib;
    uint8_t result_digest[ATTEMPTFILE_DIGEST_BYTES];
} attemptfile_end;

typedef struct attemptfile_closed {
    attemptfile_key floor;
    uint64_t count;
    uint64_t seqs[ATTEMPTFILE_CLOSED_KEYS];
} attemptfile_closed;

__attribute__((warn_unused_result)) bool attemptfile_name_write(char name[ATTEMPTFILE_NAME_BYTES], const attemptfile_key *key, attemptfile_kind kind);
__attribute__((warn_unused_result)) bool attemptfile_name_read(core_str_t name, attemptfile_key *key, attemptfile_kind *kind);

__attribute__((warn_unused_result)) bool attemptfile_spec_write(uint8_t bytes[ATTEMPTFILE_SPEC_BYTES], const attemptfile_spec *spec);
__attribute__((warn_unused_result)) bool attemptfile_spec_read(core_str_t text, attemptfile_spec *spec);
__attribute__((warn_unused_result)) bool attemptfile_started_write(uint8_t bytes[ATTEMPTFILE_STARTED_BYTES], const attemptfile_started *started);
__attribute__((warn_unused_result)) bool attemptfile_started_read(core_str_t text, attemptfile_started *started);
__attribute__((warn_unused_result)) bool attemptfile_end_write(uint8_t bytes[ATTEMPTFILE_END_BYTES], const attemptfile_end *end);
__attribute__((warn_unused_result)) bool attemptfile_end_read(core_str_t text, attemptfile_end *end);

__attribute__((warn_unused_result)) bool attemptfile_close(attemptfile_closed *closed, const attemptfile_key *key);
__attribute__((warn_unused_result)) bool attemptfile_is_closed(const attemptfile_closed *closed, const attemptfile_key *key);
__attribute__((warn_unused_result)) bool attemptfile_closed_write(uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES], const attemptfile_closed *closed);
__attribute__((warn_unused_result)) bool attemptfile_closed_read(core_str_t text, attemptfile_closed *closed);

#endif
