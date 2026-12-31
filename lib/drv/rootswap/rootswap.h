#ifndef LIB_DRV_ROOTSWAP_ROOTSWAP_H
#define LIB_DRV_ROOTSWAP_ROOTSWAP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/drv/root/src/root_internal.h"
#include "lib/drv/socket/socket.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/rt/evhost/evhost.h"

enum {
    ROOTSWAP_FOLD_COST = 20000000,
    ROOTSWAP_READ_BACK_COST = 10000000,
    ROOTSWAP_DRAIN_MS = 1000,
    ROOTSWAP_AGAIN_MS = 5000,
    ROOTSWAP_AGAIN_MOST_MS = 60000,
    ROOTSWAP_RETRY_FIRST_MS = 10000,
    ROOTSWAP_RETRY_SECOND_MS = 60000,
    ROOTSWAP_RETRIES = 3,
    ROOTSWAP_REQUESTS_MS = 10000,
    ROOTSWAP_GIVE_UP_MS = 600000,
    ROOTSWAP_READY_MS = 1000,
    ROOTSWAP_ANSWER_MS = 1000,
    ROOTSWAP_SIGNIN_MS = 1000,
    ROOTSWAP_SIGNIN_FRESH_MS = 60000,
    ROOTSWAP_SIGNIN_KEPT_MS = 75000,
    ROOTSWAP_BACKLOG = 64
};

typedef enum { ROOTSWAP_NOTHING = 0, ROOTSWAP_GOING, ROOTSWAP_FOUND } rootswap_found;

typedef enum { ROOTSWAP_REFUSED = 0, ROOTSWAP_SWITCHED, ROOTSWAP_BACK, ROOTSWAP_AT_START } rootswap_end;

typedef struct rootswap_sight {
    uint64_t now_ms;
    uint64_t skipped;
    const ports_kfs_t *data;
} rootswap_sight;

typedef struct rootswap_ended {
    rootswap_end end;
    bool wanted;
    bool unblamed;
    const char *sentence;
} rootswap_ended;

typedef struct rootswap_retry {
    uint64_t order;
    uint64_t next_ms;
    uint64_t give_up_ms;
    uint8_t failures;
    bool failing;
    bool waiting;
} rootswap_retry;

typedef struct rootswap_port {
    void *context;
    rootswap_retry *retry;
    rootswap_found (*look)(void *context, const rootswap_sight *sight, const root_config **config);
    bool (*instead)(void *context, const root_config **config);
    bool (*starts)(void *context, const rootswap_sight *sight);
    bool (*begins)(void *context, const rootswap_sight *sight, const rawfile_place *place);
    bool (*begun)(void *context, evhost_left *left);
    bool (*settled)(void *context, const rootswap_sight *sight, const rootswap_ended *how);
    bool (*stopped)(void *context, const rootswap_sight *sight);
    bool (*gives_up)(void *context, const rootswap_sight *sight);
    bool (*wants_back)(void *context, const rootswap_sight *sight);
    void (*ended)(void *context, const rootswap_ended *ended);
} rootswap_port;

typedef enum {
    ROOTSWAP_LOOKING = 0,
    ROOTSWAP_SEATING,
    ROOTSWAP_BEGINNING,
    ROOTSWAP_FOLDING,
    ROOTSWAP_DRAINING,
    ROOTSWAP_STARTING,
    ROOTSWAP_OPENING,
    ROOTSWAP_RESTORING,
    ROOTSWAP_RETURNING,
    ROOTSWAP_ANSWERING
} rootswap_step;

enum { ROOTSWAP_PATH_BYTES = 64, ROOTSWAP_PARSE_BYTES = sizeof(keyset_store_t) + KEYSET_SCRATCH_BYTES + 32 };

typedef struct rootswap_signin {
    https_wire wire;
    https_reply reply;
    uint64_t answered_ms;
    bool is_held;
    bool is_unproven;
    bool is_due;
    https_outcome outcome;
    char host[KEYSET_HOST_MAX + 1];
    char path[ROOTSWAP_PATH_BYTES];
    core_str_t path_written;
    _Alignas(16) unsigned char room[ROOTSWAP_PARSE_BYTES];
    keyset_session_t session;
    unsigned char answer[KEYSET_DOC_MAX];
} rootswap_signin;

typedef struct rootswap {
    rootswap_port port;
    root_world world;
    root_heard heard;
    root_job running;
    root_job other;
    root_words words;
    evhost_beside beside;
    sock parked;
    root_line_parked parked_line;
    root_ports ports;
    rootswap_step step;
    uint32_t rows_waited;
    bool is_strange;
    bool is_beside;
    bool owes_wipe;
    bool beside_next;
    size_t stack_used;
    uint64_t read_back_most;
    uint64_t ordered_ms;
    uint64_t again_ms;
    uint64_t again_wait_ms;
    uint64_t until_ms;
    uint64_t shut_ms;
    rootswap_retry retry;
    evhost_config before;
    bool came_back;
    uint32_t turns_open;
    rootswap_ended back_how;
    char back_why[ROOT_HEARD_BYTES];
    rootswap_signin signin;
} rootswap;

__attribute__((warn_unused_result)) bool rootswap_retry_waits(const rootswap_retry *retry, uint64_t order, uint64_t now_ms);
void rootswap_retry_begin(rootswap_retry *retry, uint64_t order, uint64_t now_ms);
__attribute__((warn_unused_result)) bool rootswap_retry_fail(rootswap_retry *retry, uint64_t now_ms, bool *began);
__attribute__((warn_unused_result)) bool rootswap_retry_ok(rootswap_retry *retry);
__attribute__((warn_unused_result)) int32_t rootswap_turn(rootswap *swap);
__attribute__((warn_unused_result)) bool rootswap_clear_begins(const root_world *world, const root_words *words, ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootswap_clear_ends(const root_world *world);
__attribute__((warn_unused_result)) int32_t rootswap_main(const root_config *config, const rootswap_port *port, const root_words *words);
__attribute__((warn_unused_result)) const char *rootswap_part(uintptr_t place);

#endif
