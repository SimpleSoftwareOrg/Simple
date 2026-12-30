#ifndef CLAIMS_H
#define CLAIMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    CLAIMS_TOKEN_MAX = 8192,
    CLAIMS_SEGMENT_MAX = 6144,
    CLAIMS_SCRATCH_BYTES = 2 * CLAIMS_SEGMENT_MAX
};

typedef enum {
    CLAIMS_OK = 0,
    CLAIMS_E_ARG,
    CLAIMS_E_TOO_LONG,
    CLAIMS_E_SHAPE,
    CLAIMS_E_BASE64,
    CLAIMS_E_JSON,
    CLAIMS_E_MISSING,
    CLAIMS_E_NOT_STRING,
    CLAIMS_E_TWICE,
    CLAIMS_E_TOO_SMALL,
    CLAIMS_E_NOT_INTEGER
} claims_rc_t;

typedef enum { CLAIMS_HEADER = 0, CLAIMS_PAYLOAD = 1 } claims_segment_t;

typedef struct claims_parts_t {
    core_str_t header;
    core_str_t payload;
    core_str_t signature;
    core_str_t signed_part;
} claims_parts_t;

typedef struct claims_query_t {
    core_str_t token;
    claims_segment_t segment;
    core_str_t name;
} claims_query_t;

typedef struct claims_scratch_t {
    void *bytes;
    size_t cap;
} claims_scratch_t;

typedef struct claims_buf_t {
    char *out;
    size_t cap;
    size_t *len;
} claims_buf_t;

__attribute__((warn_unused_result)) claims_rc_t claims_split(core_str_t token, claims_parts_t *parts);

__attribute__((warn_unused_result)) claims_rc_t claims_decode(core_str_t text, uint8_t *out, size_t cap, size_t *len);

__attribute__((warn_unused_result)) claims_rc_t claims_string(claims_query_t query, claims_scratch_t scratch, claims_buf_t out);

__attribute__((warn_unused_result)) claims_rc_t claims_i64(claims_query_t query, claims_scratch_t scratch, int64_t *out);

__attribute__((warn_unused_result)) claims_rc_t claims_has_string(claims_query_t query, core_str_t value, claims_scratch_t scratch,
                                                                  bool *found);
#endif
