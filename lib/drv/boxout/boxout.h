#ifndef LIB_DRV_BOXOUT_BOXOUT_H
#define LIB_DRV_BOXOUT_BOXOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/sha256/sha256.h"

enum { BOXOUT_BUFFER_BYTES = 262144, BOXOUT_BLOCK_BYTES = 65536 };

typedef enum boxout_stream { BOXOUT_OUTPUT = 0, BOXOUT_ERRORS, BOXOUT_STREAMS } boxout_stream;

typedef enum boxout_rc { BOXOUT_OK = 0, BOXOUT_LIMIT, BOXOUT_FAILED, BOXOUT_REFUSED } boxout_rc;

typedef struct boxout_config {
    ports_kfs_t files;
    core_str_t names[BOXOUT_STREAMS];
    uint64_t limits[BOXOUT_STREAMS];
    uint64_t longest_wait_ms;
} boxout_config;

typedef struct boxout_lane {
    uint64_t written;
    uint64_t dropped;
    uint64_t oldest_ms;
    size_t used;
    bool torn;
    unsigned char buffer[BOXOUT_BUFFER_BYTES];
} boxout_lane;

typedef struct boxout {
    boxout_config config;
    boxout_lane lanes[BOXOUT_STREAMS];
    bool ready;
    unsigned char block[SHA256_BYTES + BOXOUT_BLOCK_BYTES];
} boxout;

typedef struct boxout_took {
    boxout_rc code;
    size_t taken;
} boxout_took;

__attribute__((warn_unused_result)) bool boxout_init(boxout *out, const boxout_config *config);
__attribute__((warn_unused_result)) boxout_took boxout_add(boxout *out, boxout_stream stream, core_str_t bytes, uint64_t now_ms);
__attribute__((warn_unused_result)) boxout_rc boxout_flush(boxout *out, uint64_t now_ms, bool force);
__attribute__((warn_unused_result)) bool boxout_waits(const boxout *out);
__attribute__((warn_unused_result)) size_t boxout_room(const boxout *out, boxout_stream stream);
__attribute__((warn_unused_result)) uint64_t boxout_dropped(const boxout *out, boxout_stream stream);
__attribute__((warn_unused_result)) bool boxout_digest(boxout *out, uint8_t digest[SHA256_BYTES]);

#endif
