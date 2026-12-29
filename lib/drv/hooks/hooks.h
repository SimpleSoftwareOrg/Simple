#ifndef LIB_DRV_HOOKS_HOOKS_H
#define LIB_DRV_HOOKS_HOOKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    HOOKS_HEAD_BYTES_MAX = 8192,
    HOOKS_BODY_BYTES_MAX = 1048576,
    HOOKS_PATH_BYTES_MAX = 64,
    HOOKS_CHALLENGE_BYTES_MAX = 256
};

enum {
    HOOKS_STATUS_OK = 200,
    HOOKS_STATUS_BAD_REQUEST = 400,
    HOOKS_STATUS_FORBIDDEN = 403,
    HOOKS_STATUS_NOT_FOUND = 404,
    HOOKS_STATUS_TOO_LARGE = 413,
    HOOKS_STATUS_INTERNAL = 500,
    HOOKS_STATUS_UNAVAILABLE = 503
};

typedef struct hooks_bytes_t {
    const uint8_t *bytes;
    size_t length;
} hooks_bytes_t;

typedef struct hooks_config_t {
    hooks_bytes_t page_path;
    hooks_bytes_t instagram_path;
} hooks_config_t;

typedef enum hooks_product_t {
    HOOKS_PRODUCT_NONE = 0,
    HOOKS_PRODUCT_PAGE = 1,
    HOOKS_PRODUCT_INSTAGRAM = 2
} hooks_product_t;

typedef enum hooks_route_t {
    HOOKS_ROUTE_NONE = 0,
    HOOKS_ROUTE_DELIVERY_PAGE = 1,
    HOOKS_ROUTE_DELIVERY_INSTAGRAM = 2,
    HOOKS_ROUTE_HANDSHAKE_PAGE = 3,
    HOOKS_ROUTE_HANDSHAKE_INSTAGRAM = 4
} hooks_route_t;

typedef enum hooks_head_rc_t {
    HOOKS_HEAD_NEED_MORE = 0,
    HOOKS_HEAD_ADMITTED = 1,
    HOOKS_HEAD_REFUSED = 2
} hooks_head_rc_t;

typedef struct hooks_request_t {
    uint16_t status;
    hooks_route_t route;
    hooks_product_t product;
    size_t head_bytes;
    size_t body_bytes;
    hooks_bytes_t query;
    hooks_bytes_t signature;
} hooks_request_t;

typedef enum hooks_body_rc_t {
    HOOKS_BODY_STORE = 0,
    HOOKS_BODY_REFUSED_SIGNATURE = 1
} hooks_body_rc_t;

typedef struct hooks_body_decision_t {
    hooks_body_rc_t result;
    hooks_product_t product;
} hooks_body_decision_t;

typedef struct hooks_challenge_t {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
} hooks_challenge_t;

typedef enum hooks_handshake_rc_t {
    HOOKS_HANDSHAKE_CHALLENGE = 0,
    HOOKS_HANDSHAKE_REFUSED = 1
} hooks_handshake_rc_t;

typedef enum hooks_answer_kind_t {
    HOOKS_ANSWER_STORED = 0,
    HOOKS_ANSWER_CHALLENGE = 1,
    HOOKS_ANSWER_REFUSAL = 2
} hooks_answer_kind_t;

typedef struct hooks_answer_t {
    hooks_answer_kind_t kind;
    uint16_t status;
    hooks_bytes_t body;
} hooks_answer_t;

typedef enum hooks_result_t {
    HOOKS_RESULT_BAD_REQUEST = 0,
    HOOKS_RESULT_NOT_FOUND = 1,
    HOOKS_RESULT_TOO_LARGE = 2,
    HOOKS_RESULT_FORBIDDEN = 3,
    HOOKS_RESULT_INTERNAL = 4,
    HOOKS_RESULT_ACCEPTED = 5,
    HOOKS_RESULT_HANDSHAKE = 6
} hooks_result_t;

typedef struct hooks_counters_t {
    uint64_t bad_request;
    uint64_t not_found;
    uint64_t too_large;
    uint64_t forbidden;
    uint64_t internal;
    uint64_t accepted;
    uint64_t handshake;
} hooks_counters_t;

__attribute__((warn_unused_result)) bool hooks_config_ok(const hooks_config_t *config);

__attribute__((warn_unused_result)) hooks_head_rc_t hooks_head_check(const hooks_config_t *config, const uint8_t *bytes, size_t length,
                                                                     hooks_request_t *request);

__attribute__((warn_unused_result)) hooks_body_decision_t hooks_body_decide(const hooks_request_t *request, hooks_bytes_t body, hooks_bytes_t secret);

__attribute__((warn_unused_result)) hooks_handshake_rc_t hooks_handshake_decide(hooks_bytes_t query, hooks_bytes_t verify_token,
                                                                                hooks_challenge_t *out);

__attribute__((warn_unused_result)) size_t hooks_answer_write(const hooks_answer_t *answer, uint8_t *out, size_t capacity);

void hooks_counters_note(hooks_counters_t *counters, hooks_result_t result);

#endif
