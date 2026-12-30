#ifndef LIB_DRV_NODELINK_TESTS_KIT_H
#define LIB_DRV_NODELINK_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/nodelink/nodelink.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_SYSTEM = 0,
    KIT_REPORT = EV_SCOPE_KINDS + 0,
    KIT_REFUSED = EV_SCOPE_KINDS + 1,
    KIT_NODE_CHANGED = EV_SCOPE_KINDS + 2,
    KIT_WANT = EV_SCOPE_KINDS + 3,
    KIT_ORDER = EV_SCOPE_KINDS + 4
};

enum {
    KIT_INBOX_INPUTS = 2,
    KIT_NODES = 5,
    KIT_LOG = 64,
    KIT_TRIES = 12 * NODEWORK_TRIES_MOST,
    KIT_QUEUE = 256,
    KIT_SENT = 256,
    KIT_NODE_BEAT_MS = 2000,
    KIT_START_MS = 1000,
    KIT_NODE_STARTS = 70,
    KIT_NODE_AHEAD_MS = 1000000,
    KIT_DATA_BYTES = 1024 * 1024
};

typedef struct kit_order {
    uint64_t seq;
    uint16_t node;
    uint8_t verb;
    uint8_t reserved[5];
} kit_order;

typedef struct kit_log {
    uint32_t reports;
    uint32_t refused;
    uint32_t changes;
    uint32_t tries;
    uint64_t numbers[KIT_LOG];
    nodework_node_changed changed[KIT_LOG];
    nodework_refused last_refused;
    nodework_seen seen[KIT_TRIES];
} kit_log;

typedef struct kit_node {
    uint64_t heard_ms;
    uint64_t heard_starts;
    uint32_t beats;
    bool live;
} kit_node;

typedef struct kit_sent {
    nodework_want want;
    uint16_t receiver;
} kit_sent;

typedef struct kit_env {
    nodelink link;
    evhost host;
    drvloop loop;
    simfs_t files;
    simclock_t clock;
    uint32_t watched;
    uint32_t turns;
    kit_node nodes[KIT_NODES];
    uint64_t node_beat_at_ms;
    nodework_beat last_beat;
    kit_sent sent[KIT_SENT];
    uint32_t sent_count;
    nodelink_frame queue[KIT_QUEUE];
    uint32_t queue_first;
    uint32_t queue_count;
    uint64_t reports;
    uint32_t wait_most_ms;
    uint32_t waits;
    bool deaf;
    bool flood;
} kit_env;

extern const ev_application nodelink_kit_app;
extern kit_env kit;

void kit_app_reset(void);
__attribute__((warn_unused_result)) const kit_log *link_seen(void);
__attribute__((warn_unused_result)) uint32_t kit_changes(uint8_t health);

void nodelink_kit_reset(void);
__attribute__((warn_unused_result)) bool nodelink_kit_start(void);
__attribute__((warn_unused_result)) bool nodelink_kit_turn(void);
__attribute__((warn_unused_result)) bool kit_run_until(uint64_t until_ms);
__attribute__((warn_unused_result)) bool kit_order_push(const kit_order *order);

__attribute__((warn_unused_result)) nodelink_wire nodelink_kit_wire(void);
void kit_wire_reset(void);
__attribute__((warn_unused_result)) uint64_t kit_now(void);
void link_pass(uint32_t milliseconds);
void kit_live(uint16_t count);
void kit_queue_body(const nodeframe_body *body);
void kit_queue_report(uint16_t node);

#endif
