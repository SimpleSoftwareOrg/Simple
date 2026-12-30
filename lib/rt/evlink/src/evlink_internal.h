#ifndef LIB_RT_EVLINK_SRC_EVLINK_INTERNAL_H
#define LIB_RT_EVLINK_SRC_EVLINK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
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
    EVLINK_CATALOG_ZERO_AT = 2,
    EVLINK_CATALOG_ZERO_BYTES = 2,
    EVLINK_CATALOG_ENTRIES_AT = 4,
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
    EVLINK_SAVED_VERSION_ZERO_BYTES = 2,
    EVLINK_SAVED_ZERO_BYTES = 12,
    EVLINK_SAVED_SYSTEM_BYTES = 56,
    EVLINK_SAVED_SYSTEM_ZERO_BYTES = 6,
    EVLINK_SAVED_TARGET_BYTES = 16,
    EVLINK_SAVED_END_BYTES = 8,
    EVLINK_SAVED_NOTE_BYTES = 16,
    EVLINK_SAVED_AHEAD_BYTES = 40,
    EVLINK_SAVED_AHEAD_SCOPE_AT = 2,
    EVLINK_SAVED_AHEAD_COUNT_AT = 4,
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

typedef enum { EVLINK_PASS_CHECK, EVLINK_PASS_SKIPS, EVLINK_PASS_APPLY, EVLINK_PASS_DROPPED, EVLINK_PASS_NOTE } evlink_pass_kind;

typedef struct evlink_pass {
    evlink *links;
    const rawfile_record *record;
    evlink_pass_kind kind;
    evlink_open_head head;
    uint16_t previous, route_index, ahead;
    uint32_t low, low_since, marked, open;
} evlink_pass;

__attribute__((warn_unused_result)) uint64_t evlink_round8(uint64_t value);
__attribute__((warn_unused_result)) bool evlink_aligned(const void *pointer);

__attribute__((warn_unused_result)) evlink_reader evlink_reader_of(const unsigned char *bytes, uint32_t size);
__attribute__((warn_unused_result)) const unsigned char *evlink_read_bytes(evlink_reader *reader, uint32_t count);
__attribute__((warn_unused_result)) uint16_t evlink_read16(evlink_reader *reader);
__attribute__((warn_unused_result)) uint64_t evlink_read64(evlink_reader *reader);
void evlink_read_zero(evlink_reader *reader, uint32_t count);
__attribute__((warn_unused_result)) bool evlink_read_done(const evlink_reader *reader);

void evlink_put16(evlink_writer *writer, uint16_t value);
void evlink_put32(evlink_writer *writer, uint32_t value);
void evlink_put64(evlink_writer *writer, uint64_t value);
void evlink_put_bytes(evlink_writer *writer, const unsigned char *bytes, uint32_t count);
void evlink_put_zero(evlink_writer *writer, uint32_t count);
void evlink_put_catalog(evlink_writer *writer, const evlink *links, const ev_catalog *catalog, uint16_t scope);
void evlink_put_route(evlink_writer *writer, const evlink_route *route);

__attribute__((warn_unused_result)) uint16_t evlink_system_total(const evlink *links);
__attribute__((warn_unused_result)) const ev_system *evlink_system_decl(const evlink *links, uint16_t system);
__attribute__((warn_unused_result)) const ev_route *evlink_route_decl(const evlink *links, uint16_t route);
__attribute__((warn_unused_result)) const ev_catalog *evlink_catalog_of(const ev_system *system, uint16_t scope);
__attribute__((warn_unused_result)) bool evlink_catalog_head(const evlink *links, const ev_catalog *catalog, uint16_t length, uint8_t *head);
__attribute__((warn_unused_result)) uint16_t evlink_catalog_count(const ev_system *system);
__attribute__((warn_unused_result)) uint16_t evlink_outlet_count(const ev_system *system);
void evlink_name_field(const char *name, unsigned char *field);
__attribute__((warn_unused_result)) uint64_t evlink_floor(const evlink *links);

__attribute__((warn_unused_result)) evlink_rc evlink_check_name(const ev_system *system, const unsigned char *stored);
__attribute__((warn_unused_result)) evlink_rc evlink_check_catalogs(evlink_pass *pass, const ev_system *system, const evlink_listed *listed);
__attribute__((warn_unused_result)) uint32_t evlink_system_record_bytes(uint16_t catalogs, uint16_t outlets);
__attribute__((warn_unused_result)) bool evlink_kind_known(const evlink *links, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool evlink_retired(const evlink *links, const evlink_route *stored);
__attribute__((warn_unused_result)) const evlink_ahead *evlink_ahead_find(const evlink *links, uint16_t system, uint16_t scope);
void evlink_ahead_forget(evlink *links);
__attribute__((warn_unused_result)) evlink_rc evlink_ahead_adopt(evlink *links, const evlink_listed *listed);
__attribute__((warn_unused_result)) evlink_rc evlink_future_adopt(evlink *links, const evlink_listed *listed);
void evlink_put_future(evlink_writer *writer, const evlink *links);

__attribute__((warn_unused_result)) evlink_rc evlink_read_system(evlink_reader *reader, evlink_listed *listed);
__attribute__((warn_unused_result)) evlink_rc evlink_read_route(evlink_reader *reader, uint16_t systems, evlink_route *route);
__attribute__((warn_unused_result)) evlink_rc evlink_open_walk(evlink_pass *pass);
__attribute__((warn_unused_result)) evlink_rc evlink_adopt_head(evlink_pass *pass);
__attribute__((warn_unused_result)) evlink_rc evlink_adopt_system(evlink_pass *pass, const evlink_listed *listed);
__attribute__((warn_unused_result)) evlink_rc evlink_adopt_route(evlink_pass *pass, const evlink_route *route);
__attribute__((warn_unused_result)) evlink_rc evlink_check_removed(evlink_pass *pass, const evlink_route *route);
__attribute__((warn_unused_result)) evlink_rc evlink_note_system(evlink_pass *pass, const evlink_listed *listed);
__attribute__((warn_unused_result)) evlink_rc evlink_note_route(evlink_pass *pass, const evlink_route *route);
__attribute__((warn_unused_result)) evlink_rc evlink_open_apply(evlink *links, const rawfile_record *record);
__attribute__((warn_unused_result)) evlink_rc evlink_open_check(evlink *links, const rawfile_record *record);
__attribute__((warn_unused_result)) evlink_rc evlink_open_skips(evlink *links, const rawfile_record *record);
__attribute__((warn_unused_result)) evlink_rc evlink_import_apply(evlink *links, const rawfile_record *record);
__attribute__((warn_unused_result)) bool evlink_inside_ended_group(const evlink *links, const rawfile_record *record);

void evlink_note_takers(evlink *links);
void evlink_note_unread(evlink_target *slot, uint64_t end);
void evlink_note_event(evlink *links, const rawfile_record *record);
__attribute__((warn_unused_result)) evlink_rc evlink_note_open(evlink *links, const rawfile_record *record);
void evlink_note_seek(evlink *links);
__attribute__((warn_unused_result)) bool evlink_refusal_for(const rawfile_record *record, uint16_t target);

void evlink_routes_from_build(evlink *links);
void evlink_routes_forget(evlink *links);
__attribute__((warn_unused_result)) bool evlink_same_route(const evlink_route *left, const evlink_route *right);
__attribute__((warn_unused_result)) bool evlink_build_has(const evlink *links, const evlink_route *stored);
__attribute__((warn_unused_result)) bool evlink_route_match(evlink *links, const evlink_route *stored);
__attribute__((warn_unused_result)) evlink_rc evlink_route_keep(evlink *links, const evlink_route *stored);
__attribute__((warn_unused_result)) evlink_rc evlink_routes_dropped(evlink *links);
void evlink_dropped_reset(evlink *links);
void evlink_routes_place(evlink *links, uint64_t end);
__attribute__((warn_unused_result)) bool evlink_is_marker(const evlink_route *route);
__attribute__((warn_unused_result)) bool evlink_in_history(const evlink *links, const evlink_route *route, uint64_t offset);
__attribute__((warn_unused_result)) bool evlink_history_target(const evlink *links, uint16_t target);
__attribute__((warn_unused_result)) bool evlink_history_open(const evlink *links, const evlink_route *route);
__attribute__((warn_unused_result)) uint64_t evlink_history_gate(const evlink *links, uint16_t target);
void evlink_history_done(evlink *links);
__attribute__((warn_unused_result)) evlink_rc evlink_history_start(evlink *links);
void evlink_history_rewind(evlink *links);
void evlink_targets_place(evlink *links, uint64_t end);

__attribute__((warn_unused_result)) evlink_rc evlink_file_rc(rawfile_rc result);
__attribute__((warn_unused_result)) evlink_rc evlink_find(evlink *links, uint16_t target, evlink_allowance *allowance);
__attribute__((warn_unused_result)) evlink_rc evlink_recover_received(evlink *links, const rawfile_record *record, uint16_t target);
__attribute__((warn_unused_result)) evlink_rc evlink_model_received(evlink *links, const rawfile_record *record, uint16_t target);
__attribute__((warn_unused_result)) evlink_rc evlink_model_skips(evlink *links, uint16_t target, uint64_t position);

__attribute__((warn_unused_result)) uint32_t evlink_outlets_bytes(uint16_t count);
__attribute__((warn_unused_result)) bool evlink_place_fits(uint64_t place);
__attribute__((warn_unused_result)) evlink_rc evlink_load_systems(evlink *links, evlink_reader *reader);
__attribute__((warn_unused_result)) evlink_rc evlink_load_future(evlink *links, evlink_reader *reader);
__attribute__((warn_unused_result)) evlink_rc evlink_load_places(evlink *links, evlink_reader *reader);
__attribute__((warn_unused_result)) evlink_rc evlink_load_notes(evlink *links, evlink_reader *reader);
__attribute__((warn_unused_result)) evlink_rc evlink_load_outlets(evlink *links, evlink_reader *reader);
__attribute__((warn_unused_result)) evlink_rc evlink_load_ahead(evlink *links, evlink_reader *reader, const evlink_saved *saved);
__attribute__((warn_unused_result)) evlink_rc evlink_load_routes(evlink *links, evlink_reader *reader, const evlink_saved *saved);

#endif
