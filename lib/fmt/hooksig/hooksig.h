#ifndef LIB_FMT_HOOKSIG_HOOKSIG_H
#define LIB_FMT_HOOKSIG_HOOKSIG_H

#include <stddef.h>
#include <stdint.h>

enum {
    HOOKSIG_QUERY_MAX = 2048,
    HOOKSIG_TOKEN_MAX = 256,
    HOOKSIG_CHALLENGE_MAX = 256
};

typedef struct hooksig_bytes_t {
    const uint8_t *bytes;
    size_t length;
} hooksig_bytes_t;

typedef struct hooksig_out_t {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
} hooksig_out_t;

typedef enum {
    HOOKSIG_OK = 0,
    HOOKSIG_MALFORMED = 1,
    HOOKSIG_MISMATCH = 2,
    HOOKSIG_ANSWER = 3,
    HOOKSIG_NOT_SUBSCRIBE = 4,
    HOOKSIG_TOKEN_MISMATCH = 5,
    HOOKSIG_MISSING = 6,
    HOOKSIG_REPEATED = 7,
    HOOKSIG_TOO_LONG = 8,
    HOOKSIG_BAD_BYTES = 9
} hooksig_rc_t;

__attribute__((warn_unused_result)) hooksig_rc_t hooksig_check(hooksig_bytes_t header_value, hooksig_bytes_t key, hooksig_bytes_t body);

__attribute__((warn_unused_result)) hooksig_rc_t hooksig_challenge(hooksig_bytes_t query, hooksig_bytes_t expected_token, hooksig_out_t *out);

#endif
