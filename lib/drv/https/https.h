#ifndef LIB_DRV_HTTPS_HTTPS_H
#define LIB_DRV_HTTPS_HTTPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/keystore/keystore.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/fmt/cred/cred.h"

enum {
    HTTPS_QUEUE = 8,
    HTTPS_BUDGET_DEFAULT_MS = 10000,
    HTTPS_BUDGET_MAX_MS = 15000,
    HTTPS_BODY_MAX = 1048576,
    HTTPS_BLOB_BODY_MAX = 1048576,
    HTTPS_INLINE_MAX = 65400,
    HTTPS_REQUEST_MAX = 65504,
    HTTPS_WORK_BYTES = 54272,
    HTTPS_SYSTEMS = 6,
    HTTPS_IDENTITIES = 4,
    HTTPS_HEADERS = 4,
    HTTPS_STORE_KEYS = 4,
    HTTPS_USED_KEYS = 12,
    HTTPS_DIGEST_BYTES = 32
};

typedef enum {
    HTTPS_ANSWERED = 0,
    HTTPS_UNREACHABLE,
    HTTPS_TLS,
    HTTPS_TIMEOUT,
    HTTPS_TOO_LARGE,
    HTTPS_BAD_ANSWER,
    HTTPS_NO_SECRET,
    HTTPS_BUSY,
    HTTPS_NO_ROOM,
    HTTPS_AGAIN,
    HTTPS_BAD_BLOB,
    HTTPS_BAD_HEADER,
    HTTPS_KEY_LOCKED,
    HTTPS_KEY_AWAY
} https_outcome;

typedef struct https_wire {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
    core_str_t header_names[HTTPS_HEADERS];
    core_str_t header_values[HTTPS_HEADERS];
    uint8_t header_count;
    uint8_t reserved[7];
} https_wire;

typedef struct https_exchange {
    const https_wire *wire;
    uint64_t deadline_ms;
    unsigned char *answer;
    size_t capacity;
} https_exchange;

typedef struct https_reply {
    uint16_t status;
    uint8_t exchanged;
    uint8_t reserved;
    uint32_t retry_after_s;
    size_t body_len;
} https_reply;

typedef struct https_transport_ops {
    https_outcome (*exchange)(void *context, const https_exchange *exchange, https_reply *reply);
    bool (*at_hand)(const void *context, const https_wire *wire);
} https_transport_ops;

typedef struct https_transport {
    void *context;
    const https_transport_ops *ops;
} https_transport;

typedef size_t (*https_settle_fn)(unsigned char *bytes, size_t len);

typedef struct https_kinds {
    uint16_t system;
    uint16_t answered_kind;
    uint16_t stored_kind;
    uint16_t reserved;
    https_settle_fn settle;
    uint16_t blob_request_kind;
    uint16_t blob_answered_kind;
    uint32_t blob_reserved;
    uint16_t header_request_kind;
    uint16_t header_answered_kind;
    uint32_t header_reserved;
} https_kinds;

typedef struct https_sink {
    void *context;
    void (*say)(void *context, bool error, core_str_t line);
} https_sink;

typedef struct https_config {
    evhost *host;
    https_transport transport;
    https_sink sink;
    secrets *secrets;
    keystore *keystore;
    blobs *blobs;
    ports_clock_t mono;
    ports_wall_t wall;
    const https_kinds *kinds;
    uint16_t kind_count;
    uint16_t identifier_count;
    uint16_t reserved[2];
    const char *const *identifiers;
} https_config;

typedef struct https_slot {
    uint16_t system;
    uint16_t reserved[3];
    uint32_t len;
    uint32_t used;
    unsigned char bytes[HTTPS_REQUEST_MAX];
} https_slot;

typedef struct https_fetched {
    size_t name_len;
    size_t value_len;
    char name[SECRETS_NAME_MAX];
    char value[KEYSTORE_VALUE_MAX + 1];
    bool apart;
    uint8_t reserved[6];
} https_fetched;

typedef struct https_digest {
    uint8_t bytes[HTTPS_DIGEST_BYTES];
} https_digest;

typedef struct https {
    https_config config;
    drv_inlet inlet;
    unsigned char held[HTTPS_REQUEST_MAX];
    https_slot queue[HTTPS_QUEUE];
    unsigned char work[HTTPS_WORK_BYTES];
    unsigned char answer[HTTPS_BODY_MAX];
    cred_index index;
    core_str_t identities[HTTPS_IDENTITIES];
    https_fetched fetched[HTTPS_STORE_KEYS];
    https_digest used[HTTPS_USED_KEYS];
    uint64_t starts;
    bool indoors;
    uint16_t first;
    uint16_t count;
    uint8_t identity_count;
    uint8_t fetched_count;
    uint8_t used_count;
    uint8_t gap_turns;
} https;

__attribute__((warn_unused_result)) bool https_init(https *https_driver, const https_config *config);
__attribute__((warn_unused_result)) drv https_driver(https *https_driver);

#endif
