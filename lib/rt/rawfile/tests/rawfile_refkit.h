#ifndef LIB_RT_RAWFILE_TESTS_RAWFILE_REFKIT_H
#define LIB_RT_RAWFILE_TESTS_RAWFILE_REFKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    REFKIT_FIRST_AT = 64,
    REFKIT_SECOND_AT = 136,
    REFKIT_OPEN_AT = 208,
    REFKIT_OPEN_BODY_BYTES = 32,
    REFKIT_COMMIT_ONE_AT = 256,
    REFKIT_GROUP_TWO = 296,
    REFKIT_COPY_BYTES = 88,
    REFKIT_GROUP_THREE = 424,
    REFKIT_END = 536,
    REFKIT_ORIGIN_BYTES = 72,
    REFKIT_SENDER = 1,
    REFKIT_RECEIVER = 2,
    REFKIT_LEN = 20,
    REFKIT_WINDOW_BYTES = RAWFILE_ORIGIN_WINDOW_BYTES + 16
};

__attribute__((warn_unused_result)) bool refkit_build(rawfile *file, uint32_t groups);
__attribute__((warn_unused_result)) rawfile_rc refkit_commit_group(rawfile *file, uint32_t group);
__attribute__((warn_unused_result)) bool refkit_build_with(rawfile *file, uint32_t groups, ports_kfs_t files);
__attribute__((warn_unused_result)) uint32_t refkit_put_copy(unsigned char *where, uint32_t cap, uint64_t origin_at, uint64_t seq);
__attribute__((warn_unused_result)) bool refkit_received(const rawfile *file, rawfile_record *record);
__attribute__((warn_unused_result)) rawfile_record refkit_reference(const rawfile_record *copy);
__attribute__((warn_unused_result)) uint32_t refkit_crc_at(uint64_t offset);
__attribute__((warn_unused_result)) unsigned char *refkit_window(void);
__attribute__((warn_unused_result)) bool refkit_truncate(uint64_t size);

#endif
