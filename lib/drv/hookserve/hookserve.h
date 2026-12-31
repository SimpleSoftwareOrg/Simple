#ifndef LIB_DRV_HOOKSERVE_HOOKSERVE_H
#define LIB_DRV_HOOKSERVE_HOOKSERVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/hooks/hooks.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"

enum {
    HOOKSERVE_CONNECTIONS = 4,
    HOOKSERVE_PRODUCTS = 2,
    HOOKSERVE_LIMIT_BODIES = 60,
    HOOKSERVE_LIMIT_WINDOW_MS = 60000,
    HOOKSERVE_HEAD_MS = 10000,
    HOOKSERVE_BODY_MS = 10000,
    HOOKSERVE_REQUEST_MS = 30000,
    HOOKSERVE_SEND_MS = 10000,
    HOOKSERVE_QUEUE_MS = 30000,
    HOOKSERVE_LISTEN_MS = 50,
    HOOKSERVE_POLL_MS = 10,
    HOOKSERVE_ANSWER_BYTES = 512
};

typedef enum hookserve_phase_t {
    HOOKSERVE_PHASE_FREE = 0,
    HOOKSERVE_PHASE_HEAD = 1,
    HOOKSERVE_PHASE_BODY = 2,
    HOOKSERVE_PHASE_SENDING = 3
} hookserve_phase_t;

typedef struct hookserve_tally_t {
    uint64_t accepted;
    uint64_t handshake;
    uint64_t not_found;
    uint64_t forbidden;
    uint64_t too_large;
    uint64_t limited;
    uint64_t timeout;
} hookserve_tally_t;

typedef struct hookserve_counters_t {
    hooks_counters_t hooks;
    hookserve_tally_t product[HOOKSERVE_PRODUCTS];
    uint64_t timeout_unrouted;
} hookserve_counters_t;

typedef struct hookserve_rate_t {
    uint64_t stamps[HOOKSERVE_LIMIT_BODIES];
    uint32_t first;
    uint32_t count;
} hookserve_rate_t;

typedef struct hookserve_config {
    evhost *host;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    const secrets *secret_store;
    blobs *blob_store;
    hooks_config_t hooks;
    core_str_t page_secret_name;
    core_str_t page_token_name;
    core_str_t instagram_secret_name;
    core_str_t instagram_token_name;
    uint16_t system;
    uint16_t received_kind;
    uint16_t blob_kind;
    uint16_t reserved;
} hookserve_config;

typedef struct hookserve_slot_t {
    uint64_t conn;
    uint64_t deadline_ms;
    uint64_t until_ms;
    hookserve_phase_t phase;
    bool blocked;
    uint8_t product;
    uint8_t reserved[2];
    size_t head_len;
    size_t head_sent;
    size_t received;
    size_t answer_len;
    size_t answer_sent;
    hooks_request_t request;
    unsigned char answer[HOOKSERVE_ANSWER_BYTES];
    unsigned char challenge[HOOKS_CHALLENGE_BYTES_MAX];
    unsigned char hash[IO_HASH_BYTES];
    unsigned char head[HOOKS_HEAD_BYTES_MAX];
    unsigned char body[HOOKS_BODY_BYTES_MAX];
} hookserve_slot_t;

typedef struct hookserve {
    hookserve_config config;
    uint64_t starts;
    uint64_t saturated_ms;
    uint32_t counter;
    bool shut;
    uint8_t reserved[3];
    hookserve_counters_t counters;
    hookserve_rate_t rates[HOOKSERVE_PRODUCTS];
    unsigned char key_bytes[SECRETS_VALUE_MAX];
    hookserve_slot_t slots[HOOKSERVE_CONNECTIONS];
} hookserve;

__attribute__((warn_unused_result)) bool hookserve_init(hookserve *driver, const hookserve_config *config);
__attribute__((warn_unused_result)) bool hookserve_listen(hookserve *driver, uint16_t *port);
__attribute__((warn_unused_result)) drv hookserve_driver(hookserve *driver);
__attribute__((warn_unused_result)) drv_open hookserve_still_open(const hookserve *driver);
void hookserve_take_over(hookserve *driver, drv_open left);

#endif
