#ifndef LIB_RT_EVLINK_EVLINK_H
#define LIB_RT_EVLINK_EVLINK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVLINK_FUTURE_BYTES = 19456,
    EVLINK_AHEAD_MAX = 64,
    EVLINK_HEAD_BYTES = 32,
    EVLINK_SAVED_VERSION = 2,
    EVLINK_SAVED_MOST = 33352,
    EVLINK_TAKER_ROWS = 256
};

typedef enum {
    EVLINK_OK = 0,
    EVLINK_END,
    EVLINK_ARG,
    EVLINK_IO,
    EVLINK_CORRUPT,
    EVLINK_CATALOG,
    EVLINK_SYSTEMS,
    EVLINK_ORDER,
    EVLINK_BACKFILL,
    EVLINK_SKIPPED,
    EVLINK_MISMATCH,
    EVLINK_IMPORT,
    EVLINK_DROPPED,
    EVLINK_UNSAFE,
    EVLINK_ROUTES_FULL,
    EVLINK_LATER
} evlink_rc;

typedef struct evlink_route {
    uint16_t from;
    uint16_t from_kind;
    uint16_t into;
    uint16_t into_kind;
    uint64_t since;
    bool known;
    bool carried;
} evlink_route;

typedef struct evlink_outlets {
    uint16_t count;
    uint16_t kinds[EV_MAX_OUTLETS];
} evlink_outlets;

typedef struct evlink_target {
    uint64_t next;
    uint64_t listed_at;
    uint64_t first;
    uint64_t last;
    uint64_t seek;
    rawfile_cursor cursor;
    rawfile_record record;
    uint16_t kind;
    bool ready;
    bool known;
} evlink_target;

typedef struct evlink_future {
    uint16_t count;
    uint32_t bytes;
    unsigned char records[EVLINK_FUTURE_BYTES];
} evlink_future;

typedef struct evlink_ahead {
    uint16_t system;
    uint16_t scope;
    uint32_t count;
    uint8_t head[EVLINK_HEAD_BYTES];
} evlink_ahead;

typedef struct evlink_head {
    const ev_catalog *catalog;
    const ev_entry *const *entries;
    uint32_t length;
    uint8_t head[EVLINK_HEAD_BYTES];
    uint8_t reserved[4];
} evlink_head;

typedef struct evlink_args {
    const evplan *plan;
    const rawfile *file;
    unsigned char *windows;
    uint32_t window_bytes;
    bool replay;
    evlink_head *head_rows;
    uint32_t head_cap;
} evlink_args;

typedef struct evlink {
    evlink_args args;
    uint64_t starts;
    uint64_t import_end;
    uint64_t opened_at;
    uint64_t last_step_group;
    uint16_t route_count;
    uint8_t import_state;
    bool opened;
    bool stepped_since_open;
    evlink_route routes[EV_MAX_ROUTES];
    evlink_target targets[EV_MAX_SYSTEMS];
    evlink_outlets latest[EV_MAX_SYSTEMS];
    evlink_outlets prior[EV_MAX_SYSTEMS];
    uint64_t dropped_offset;
    uint16_t dropped_route;
    bool dropped;
    bool begun;
    uint8_t dropped_reserved[4];
    evlink_future future;
    evlink_ahead ahead[EVLINK_AHEAD_MAX];
    uint16_t ahead_count;
    uint16_t listed;
    uint16_t build_routes;
    uint16_t unsafe;
    uint64_t noted_end;
    uint16_t takers[EVLINK_TAKER_ROWS];
    uint16_t takers_after[EV_MAX_ROUTES];
} evlink;

typedef struct evlink_delivery {
    uint16_t target;
    uint16_t kind;
    rawfile_record record;
} evlink_delivery;

typedef struct evlink_allowance {
    uint64_t left;
    uint32_t record_cost;
    uint32_t byte_cost;
} evlink_allowance;

__attribute__((warn_unused_result)) bool evlink_init(evlink *links, const evlink_args *args);
__attribute__((warn_unused_result)) evlink_rc evlink_apply(evlink *links, const rawfile_record *record);
__attribute__((warn_unused_result)) evlink_rc evlink_begin(evlink *links);
__attribute__((warn_unused_result)) uint32_t evlink_body(const evlink *links, unsigned char *body, uint32_t cap);
__attribute__((warn_unused_result)) uint32_t evlink_save(const evlink *links, unsigned char *bytes, uint32_t cap);
__attribute__((warn_unused_result)) evlink_rc evlink_load(evlink *links, const unsigned char *bytes, uint32_t count);
__attribute__((warn_unused_result)) evlink_rc evlink_peek(evlink *links, uint16_t target, evlink_delivery *delivery);
__attribute__((warn_unused_result)) evlink_rc evlink_peek_within(evlink *links, uint16_t target, evlink_allowance *allowance, evlink_delivery *delivery);
void evlink_take(evlink *links, uint16_t target);
__attribute__((warn_unused_result)) bool evlink_routed(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind);
__attribute__((warn_unused_result)) uint64_t evlink_pending(evlink *links, uint16_t target);
__attribute__((warn_unused_result)) uint64_t evlink_starts(const evlink *links);
__attribute__((warn_unused_result)) uint64_t evlink_import_end(const evlink *links);
__attribute__((warn_unused_result)) uint64_t evlink_last_step_group(const evlink *links);
__attribute__((warn_unused_result)) bool evlink_prior_outlet(const evlink *links, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool evlink_reads_back(const evlink *links);
__attribute__((warn_unused_result)) bool evlink_dropped_at(const evlink *links, uint16_t *route, uint64_t *offset);
__attribute__((warn_unused_result)) bool evlink_is_future(const evlink *links, uint16_t system);
__attribute__((warn_unused_result)) bool evlink_ahead_covers(const evlink *links, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) uint16_t evlink_future_systems(const evlink *links);
__attribute__((warn_unused_result)) uint16_t evlink_ahead_catalogs(const evlink *links);

#endif
