#ifndef LIB_RT_EVFOLLOW_SRC_EVFOLLOW_INTERNAL_H
#define LIB_RT_EVFOLLOW_SRC_EVFOLLOW_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evfollow/evfollow.h"

enum {
    EVFOLLOW_ALIGN = 8,
    EVFOLLOW_READ_TRIES = 3,
    EVFOLLOW_CHAIN_BYTES = 8,
    EVFOLLOW_MAGIC_BYTES = 8,
    EVFOLLOW_HEADER_VERSION_AT = 8,
    EVFOLLOW_HEADER_SIZE_AT = 12,
    EVFOLLOW_HEADER_GROUP_MAX_AT = 16,
    EVFOLLOW_HEADER_FRAME_AT = 20,
    EVFOLLOW_HEADER_VALUE_AT = 24,
    EVFOLLOW_HEADER_ZERO_AT = 32,
    EVFOLLOW_HEADER_CRC_AT = 60,
    EVFOLLOW_COMMIT_BYTES_AT = 0,
    EVFOLLOW_COMMIT_RECORDS_AT = 4,
    EVFOLLOW_COMMIT_NUMBER_AT = 8,
    EVFOLLOW_COMMIT_VALUE_AT = 16
};

typedef struct evfollow_commit_fields {
    uint32_t group_bytes;
    uint32_t records;
    uint64_t group_number;
    uint64_t file_value;
} evfollow_commit_fields;

typedef struct evfollow_read_ask {
    uint64_t offset;
    unsigned char *into;
    uint32_t want;
    uint32_t *got;
} evfollow_read_ask;

typedef struct evfollow_span {
    const unsigned char *bytes;
    uint32_t available;
    uint64_t offset;
    uint64_t group;
} evfollow_span;

typedef struct evfollow_closed {
    uint32_t bytes;
    uint32_t crc;
} evfollow_closed;

__attribute__((warn_unused_result)) bool evfollow_all_zero(const unsigned char *bytes, uint32_t from, uint32_t until);
__attribute__((warn_unused_result)) bool evfollow_same_place(const evfollow_place *first, const evfollow_place *second);
__attribute__((warn_unused_result)) evfollow_commit_fields evfollow_commit_of(const rawfile_record *record);
__attribute__((warn_unused_result)) evfollow_rc evfollow_probe_size(ports_kfs_t files, core_str_t name, uint64_t *size);
__attribute__((warn_unused_result)) evfollow_rc evfollow_read_some(ports_kfs_t files, core_str_t name, const evfollow_read_ask *ask);
__attribute__((warn_unused_result)) bool evfollow_scan_group(const evfollow *follower, const evfollow_span *span, evfollow_closed *closed);
__attribute__((warn_unused_result)) evfollow_rc evfollow_find_place(evfollow *follower, evfollow_place *place, uint64_t file_size,
                                                                    evfollow_rc mismatch);
__attribute__((warn_unused_result)) evfollow_rc evfollow_check_place(evfollow *follower, const evfollow_place *place, uint64_t file_size,
                                                                     evfollow_rc mismatch);

#endif
