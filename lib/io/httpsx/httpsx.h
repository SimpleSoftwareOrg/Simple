#ifndef HTTPSX_H
#define HTTPSX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_net/posix_net.h"

enum {
    HTTPSX_STATE_BYTES = 15360,
    HTTPSX_HEAP_BYTES = 786448,
    HTTPSX_OUT_BYTES = 16384,
    HTTPSX_IN_BYTES = 16384,
    HTTPSX_IN_MIN = 512,
    HTTPSX_HOSTS = 8,
    HTTPSX_HOST_MAX = 253,
    HTTPSX_PRODUCT_MAX = 128,
    HTTPSX_PORT = 443,
    HTTPSX_RETRY_AFTER_MAX_S = 86400,
    HTTPSX_HEADERS = 4,
    HTTPSX_HEADER_NAME_MAX = 40,
    HTTPSX_HEADER_VALUE_MAX = 128
};

typedef enum {
    HTTPSX_OK = 0,
    HTTPSX_E_UNREACHABLE,
    HTTPSX_E_TLS,
    HTTPSX_E_TIMEOUT,
    HTTPSX_E_TOO_LARGE,
    HTTPSX_E_BAD_ANSWER,
    HTTPSX_E_REQUEST
} httpsx_rc_t;

typedef struct httpsx_request_t {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
} httpsx_request_t;

typedef struct httpsx_header_t {
    core_str_t name;
    core_str_t value;
} httpsx_header_t;

typedef struct httpsx_extra_t {
    httpsx_header_t headers[HTTPSX_HEADERS];
    uint8_t count;
    uint8_t reserved[7];
} httpsx_extra_t;

typedef struct httpsx_response_t {
    uint16_t status;
    size_t body_len;
    uint32_t retry_after_s;
} httpsx_response_t;

typedef enum httpsx_phase {
    HTTPSX_PHASE_LOOKUP = 0,
    HTTPSX_PHASE_CONNECT,
    HTTPSX_PHASE_HANDSHAKE,
    HTTPSX_PHASE_ANSWER,
    HTTPSX_PHASES
} httpsx_phase;

typedef struct httpsx_spent_t {
    uint32_t millis[HTTPSX_PHASES];
} httpsx_spent_t;

typedef struct httpsx_call_t {
    const httpsx_request_t *request;
    const httpsx_extra_t *extra;
    uint64_t deadline_ms;
    char *body;
    size_t cap;
    httpsx_response_t *response;
} httpsx_call_t;

typedef struct httpsx_config_t {
    const pnet_sys_t *net;
    void *net_ctx;
    ports_clock_t clock;
    ports_wall_t wall;
    core_str_t ca_pem;
    core_str_t user_agent;
    void *heap;
    size_t heap_size;
    char *out;
    size_t out_cap;
    char *in;
    size_t in_cap;
} httpsx_config_t;

typedef struct httpsx_t {
    union {
        max_align_t align;
        unsigned char bytes[HTTPSX_STATE_BYTES];
    } opaque;
} httpsx_t;

__attribute__((warn_unused_result)) bool httpsx_init(httpsx_t *x, const httpsx_config_t *cfg);

__attribute__((warn_unused_result)) httpsx_rc_t httpsx_exchange(httpsx_t *x, const httpsx_request_t *rq, uint64_t deadline_ms, char *body, size_t cap,
                                                                httpsx_response_t *rs);
__attribute__((warn_unused_result)) httpsx_rc_t httpsx_exchange_headers(httpsx_t *x, const httpsx_call_t *call);
__attribute__((warn_unused_result)) bool httpsx_request_build(core_buf_t *out, const httpsx_request_t *rq, const httpsx_extra_t *extra, core_str_t user_agent);
__attribute__((warn_unused_result)) bool httpsx_connect_began(httpsx_t *client);
__attribute__((warn_unused_result)) httpsx_spent_t httpsx_spent(httpsx_t *client);
#endif
