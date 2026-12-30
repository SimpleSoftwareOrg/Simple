#ifndef LIB_SIM_NASTYSERVE_NASTYSERVE_H
#define LIB_SIM_NASTYSERVE_NASTYSERVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"

enum {
    NASTYSERVE_FAKES = 16,
    NASTYSERVE_ORDERS = 1024,
    NASTYSERVE_LOG = 1024,
    NASTYSERVE_WORKS = 1024,
    NASTYSERVE_NAME_BYTES = 192,
    NASTYSERVE_LETTERS = 10000,
    NASTYSERVE_MILLION = 1000000
};

typedef enum nastyserve_kind {
    NASTYSERVE_GOOD = 0,
    NASTYSERVE_LATE,
    NASTYSERVE_LOST,
    NASTYSERVE_NOT_REACHED,
    NASTYSERVE_BUSY,
    NASTYSERVE_BUSY_WAIT,
    NASTYSERVE_SERVER_ERROR,
    NASTYSERVE_TOO_LARGE,
    NASTYSERVE_CUT,
    NASTYSERVE_EMPTY_LIST,
    NASTYSERVE_MISSING_FIELD,
    NASTYSERVE_OTHER_TYPE,
    NASTYSERVE_LONG_TEXT,
    NASTYSERVE_EDGE_NUMBER,
    NASTYSERVE_FOREIGN_LETTERS,
    NASTYSERVE_MESSAGE_LATE,
    NASTYSERVE_MESSAGE_TWICE,
    NASTYSERVE_KINDS
} nastyserve_kind;

typedef bool (*nastyserve_knows_fn)(void *context, const https_wire *wire);

typedef struct nastyserve_fake {
    const char *host;
    hostsim_serve_fn serve;
    nastyserve_knows_fn knows;
    void *context;
    bool once;
    uint8_t reserved[7];
} nastyserve_fake;

typedef struct nastyserve_order {
    const char *host;
    nastyserve_kind kind;
    uint32_t number;
    uint32_t value;
    uint32_t reserved;
} nastyserve_order;

typedef struct nastyserve_config {
    const nastyserve_fake *fakes;
    const nastyserve_order *orders;
    simclock_t *clock;
    uint64_t seed;
    uint32_t fake_count;
    uint32_t order_count;
    uint32_t share_ppm[NASTYSERVE_KINDS];
    uint32_t reserved;
} nastyserve_config;

typedef struct nastyserve_work {
    uint8_t digest[SHA256_BYTES];
    char name[NASTYSERVE_NAME_BYTES];
    uint32_t fake;
    uint32_t times;
    bool reads;
    uint8_t reserved[7];
} nastyserve_work;

typedef struct nastyserve_counts {
    uint64_t exchanges;
    uint64_t messages;
    uint64_t spoiled;
    uint64_t passed_over;
    uint64_t unknown;
    uint64_t not_kept;
} nastyserve_counts;

typedef struct nastyserve_delivery {
    uint64_t at_ms[2];
    uint32_t times;
    uint32_t reserved;
} nastyserve_delivery;

typedef struct nastyserve {
    nastyserve_config config;
    nastyserve_counts counts;
    simrng_t random;
    uint32_t exchanges[NASTYSERVE_FAKES];
    uint32_t messages[NASTYSERVE_FAKES];
    char unknown[NASTYSERVE_NAME_BYTES];
    nastyserve_order log[NASTYSERVE_LOG];
    nastyserve_work works[NASTYSERVE_WORKS];
    uint32_t work_count;
    uint32_t reserved;
} nastyserve;

__attribute__((warn_unused_result)) bool nastyserve_init(nastyserve *serve, const nastyserve_config *config);

__attribute__((warn_unused_result)) https_outcome nastyserve_serve(void *context, const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) bool nastyserve_message(nastyserve *serve, core_str_t host, nastyserve_delivery *delivery);

__attribute__((warn_unused_result)) const char *nastyserve_unknown(const nastyserve *serve);
__attribute__((warn_unused_result)) const nastyserve_work *nastyserve_done_twice(const nastyserve *serve, uint32_t index);
__attribute__((warn_unused_result)) const nastyserve_order *nastyserve_log_at(const nastyserve *serve, uint32_t index);
__attribute__((warn_unused_result)) bool nastyserve_keeps_json(nastyserve_kind kind);

#endif
