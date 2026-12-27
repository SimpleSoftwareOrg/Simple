#ifndef LIB_RT_EVLINK_SRC_EVLINK_INTERNAL_H
#define LIB_RT_EVLINK_SRC_EVLINK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVLINK_BODY_HEAD_BYTES = 16,
    EVLINK_NAME_BYTES = 48,
    EVLINK_SYSTEM_HEAD_BYTES = 64,
    EVLINK_SYSTEM_ZERO_BYTES = 4,
    EVLINK_CATALOG_BYTES = 40,
    EVLINK_CATALOG_HEAD_AT = 8,
    EVLINK_OUTLET_BYTES = 2,
    EVLINK_ROUTE_BYTES = 16,
    EVLINK_HEAD_ZERO_BYTES = 4,
    EVLINK_IMPORT_HEAD_BYTES = 8,
    EVLINK_IMPORT_SEQ_BYTES = 8,
    EVLINK_IMPORT_NONE = 0,
    EVLINK_IMPORT_BEGUN = 1,
    EVLINK_IMPORT_ENDED = 2,
    EVLINK_FIRST_RECORD = RAWFILE_HEADER_BYTES,
    EVLINK_ALIGN = 8,
    EVLINK_REFUSAL_ORIGIN_AT = 24,
    EVLINK_POSITION_AT = 48,
    EVLINK_CATALOGS_AT = 56,
    EVLINK_OUTLETS_AT = 58,
    EVLINK_SAVED_HEAD_BYTES = 64,
    EVLINK_SAVED_ZERO_BYTES = 12,
    EVLINK_SAVED_SYSTEM_BYTES = 56,
    EVLINK_SAVED_SYSTEM_ZERO_BYTES = 6,
    EVLINK_SAVED_TARGET_BYTES = 16,
    EVLINK_SAVED_AHEAD_BYTES = 40,
    EVLINK_SAVED_AHEAD_HEAD_AT = 8
};

typedef struct evlink_saved {
    uint16_t version;
    uint16_t systems;
    uint16_t build_routes;
    uint16_t routes;
    uint16_t ahead;
    uint16_t import_state;
    uint16_t stepped;
} evlink_saved;

typedef struct evlink_reader {
    const unsigned char *bytes;
    uint32_t size;
    uint32_t position;
    bool broken;
} evlink_reader;

typedef struct evlink_writer {
    unsigned char *bytes;
    uint32_t cap;
    uint32_t position;
} evlink_writer;

typedef struct evlink_listed {
    uint16_t index;
    uint16_t catalogs;
    uint16_t outlets;
    uint64_t position;
    uint32_t record_bytes;
    const unsigned char *name;
    const unsigned char *catalog_bytes;
    const unsigned char *outlet_bytes;
} evlink_listed;

typedef struct evlink_open_head {
    uint16_t systems;
    uint16_t routes;
    uint64_t start;
} evlink_open_head;

typedef struct evlink_pass evlink_pass;

typedef evlink_rc (*evlink_head_fn)(evlink_pass *pass);
typedef evlink_rc (*evlink_system_fn)(evlink_pass *pass, const evlink_listed *listed);
typedef evlink_rc (*evlink_route_fn)(evlink_pass *pass, const evlink_route *route);

struct evlink_pass {
    evlink *links;
    const rawfile_record *record;
    evlink_head_fn head_rule;
    evlink_system_fn system_rule;
    evlink_route_fn route_rule;
    evlink_open_head head;
    uint16_t previous;
    uint16_t route_index;
    uint16_t ahead;
    uint32_t low;
    uint32_t low_since;
    uint32_t marked;
    uint32_t open;
};

uint16_t evlink_load16(const unsigned char *bytes);
uint32_t evlink_load32(const unsigned char *bytes);
uint64_t evlink_load64(const unsigned char *bytes);
uint64_t evlink_round8(uint64_t value);
bool evlink_aligned(const void *pointer);

evlink_reader evlink_reader_of(const unsigned char *bytes, uint32_t size);
const unsigned char *evlink_read_bytes(evlink_reader *reader, uint32_t count);
uint16_t evlink_read16(evlink_reader *reader);
uint64_t evlink_read64(evlink_reader *reader);
void evlink_read_zero(evlink_reader *reader, uint32_t count);
bool evlink_read_done(const evlink_reader *reader);

void evlink_put16(evlink_writer *writer, uint16_t value);
void evlink_put32(evlink_writer *writer, uint32_t value);
void evlink_put64(evlink_writer *writer, uint64_t value);
void evlink_put_bytes(evlink_writer *writer, const unsigned char *bytes, uint32_t count);
void evlink_put_zero(evlink_writer *writer, uint32_t count);
void evlink_put_catalog(evlink_writer *writer, const evlink *links, const ev_catalog *catalog, uint16_t scope);
void evlink_put_route(evlink_writer *writer, const evlink_route *route);

uint16_t evlink_system_total(const evlink *links);
const ev_system *evlink_system_decl(const evlink *links, uint16_t system);
const ev_route *evlink_route_decl(const evlink *links, uint16_t route);
const ev_catalog *evlink_catalog_of(const ev_system *system, uint16_t scope);
bool evlink_catalog_head(const evlink *links, const ev_catalog *catalog, uint16_t length, uint8_t *head);
uint16_t evlink_catalog_count(const ev_system *system);
uint16_t evlink_outlet_count(const ev_system *system);
void evlink_name_field(const char *name, unsigned char *field);
uint64_t evlink_floor(const evlink *links);

evlink_rc evlink_check_name(const ev_system *system, const unsigned char *stored);
evlink_rc evlink_check_catalogs(evlink_pass *pass, const ev_system *system, const evlink_listed *listed);
uint32_t evlink_system_record_bytes(uint16_t catalogs, uint16_t outlets);
bool evlink_kind_known(const evlink *links, uint16_t system, uint16_t kind);
bool evlink_retired(const evlink *links, const evlink_route *stored);
const evlink_ahead *evlink_ahead_find(const evlink *links, uint16_t system, uint16_t scope);
void evlink_ahead_forget(evlink *links);
evlink_rc evlink_ahead_adopt(evlink *links, const evlink_listed *listed);
evlink_rc evlink_future_adopt(evlink *links, const evlink_listed *listed);
void evlink_put_future(evlink_writer *writer, const evlink *links);

evlink_rc evlink_read_system(evlink_reader *reader, evlink_listed *listed);
evlink_rc evlink_read_route(evlink_reader *reader, uint16_t systems, evlink_route *route);
evlink_rc evlink_open_walk(evlink_pass *pass);
evlink_rc evlink_open_apply(evlink *links, const rawfile_record *record);
evlink_rc evlink_open_check(evlink *links, const rawfile_record *record);
evlink_rc evlink_open_skips(evlink *links, const rawfile_record *record);
evlink_rc evlink_import_apply(evlink *links, const rawfile_record *record);
bool evlink_inside_ended_group(const evlink *links, const rawfile_record *record);

void evlink_routes_from_build(evlink *links);
void evlink_routes_forget(evlink *links);
bool evlink_same_route(const evlink_route *left, const evlink_route *right);
bool evlink_build_has(const evlink *links, const evlink_route *stored);
bool evlink_route_match(evlink *links, const evlink_route *stored);
evlink_rc evlink_route_keep(evlink *links, const evlink_route *stored);
evlink_rc evlink_routes_dropped(evlink *links);
void evlink_dropped_reset(evlink *links);
void evlink_routes_place(evlink *links, uint64_t end);
bool evlink_is_marker(const evlink_route *route);
bool evlink_in_history(const evlink *links, const evlink_route *route, uint64_t offset);
bool evlink_history_target(const evlink *links, uint16_t target);
bool evlink_history_open(const evlink *links, const evlink_route *route);
uint64_t evlink_history_gate(const evlink *links, uint16_t target);
void evlink_history_done(evlink *links);
evlink_rc evlink_history_start(evlink *links);
void evlink_history_rewind(evlink *links);
void evlink_targets_place(evlink *links, uint64_t end);

evlink_rc evlink_file_rc(rawfile_rc result);
evlink_rc evlink_find(evlink *links, uint16_t target);
evlink_rc evlink_recover_received(evlink *links, const rawfile_record *record, uint16_t target);
evlink_rc evlink_model_received(evlink *links, const rawfile_record *record, uint16_t target);
evlink_rc evlink_model_skips(evlink *links, uint16_t target, uint64_t position);

uint32_t evlink_outlets_bytes(uint16_t count);
bool evlink_place_fits(uint64_t place);
evlink_rc evlink_load_systems(evlink *links, evlink_reader *reader);
evlink_rc evlink_load_future(evlink *links, evlink_reader *reader);
evlink_rc evlink_load_places(evlink *links, evlink_reader *reader);
evlink_rc evlink_load_outlets(evlink *links, evlink_reader *reader);
evlink_rc evlink_load_ahead(evlink *links, evlink_reader *reader, const evlink_saved *saved);
evlink_rc evlink_load_routes(evlink *links, evlink_reader *reader, const evlink_saved *saved);

#endif
