#ifndef LIB_RT_EVTAKE_TESTS_EVTAKE_KIT_H
#define LIB_RT_EVTAKE_TESTS_EVTAKE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtake/evtake.h"
#include "lib/rt/evtake/tests/evtake_app.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVTAKE_KIT_KINDS = 64,
    EVTAKE_KIT_REFS = 64,
    EVTAKE_KIT_INSTANCES = 8,
    EVTAKE_KIT_AREA_BYTES = 4096,
    EVTAKE_KIT_GUARD_BYTES = 64,
    EVTAKE_KIT_GUARD = 0xA5,
    EVTAKE_KIT_PAYLOAD_BYTES = 128,
    EVTAKE_KIT_SEQ = 41
};

typedef struct evtake_snapshot {
    evtake_desk_book book;
    evtake_count_totals totals;
    uint32_t used;
    _Alignas(8) unsigned char area[EVTAKE_KIT_AREA_BYTES];
} evtake_snapshot;

typedef struct evtake_kit {
    evplan plan;
    evplan_kind kinds[EVTAKE_KIT_KINDS];
    evplan_ref refs[EVTAKE_KIT_REFS];
    evplan_instance instances[EVTAKE_KIT_INSTANCES];
    evwire_report wiring;
    evplan_rc built;
    evstep_engine engine;
    evstep_area area;
    evstep_result step_result;
    evstep_input input;
    rawfile_origin origin;
    evtake_report report;
    _Alignas(8) unsigned char arena[EVTAKE_KIT_GUARD_BYTES + EVTAKE_KIT_AREA_BYTES + EVTAKE_KIT_GUARD_BYTES];
    _Alignas(8) unsigned char incoming[EVTAKE_KIT_AREA_BYTES];
    _Alignas(8) unsigned char payload[EVTAKE_KIT_PAYLOAD_BYTES];
} evtake_kit;

extern const int64_t evtake_kit_time;

typedef struct evtake_kit_buf {
    unsigned char *bytes;
    uint32_t offset;
    uint32_t cap;
} evtake_kit_buf;

__attribute__((warn_unused_result)) bool evtake_kit_open(evtake_kit *kit, const ev_application *application);
void evtake_kit_reset_area(evtake_kit *kit);
void evtake_kit_ask(evtake_kit *kit, const evtake_desk_ask *ask, const unsigned char *tail);
void evtake_kit_mark(evtake_kit *kit, const evtake_mark_note *note, uint64_t origin_seq);
void evtake_kit_add(evtake_kit *kit, const evtake_count_add *add, uint64_t origin_seq);
void evtake_kit_batch(evtake_kit *kit, const evtake_desk_batch *batch);
void evtake_kit_refusal(evtake_kit *kit, uint64_t origin_seq);
void evtake_kit_started(evtake_kit *kit, uint16_t system, uint64_t starts);
__attribute__((warn_unused_result)) evstep_rc evtake_kit_run(evtake_kit *kit);
__attribute__((warn_unused_result)) evtake_rc evtake_kit_take(evtake_kit *kit, const unsigned char *bytes, uint32_t len, evtake_report *report);
void evtake_kit_save(const evtake_kit *kit, evtake_snapshot *snap);
void evtake_kit_restore(evtake_kit *kit, const evtake_snapshot *snap);
__attribute__((warn_unused_result)) bool evtake_kit_same(const evtake_kit *kit, const evtake_snapshot *snap);
__attribute__((warn_unused_result)) bool evtake_kit_guards_hold(const evtake_kit *kit);
__attribute__((warn_unused_result)) uint32_t evtake_kit_append_event(evtake_kit_buf *buffer, uint16_t system, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) uint32_t evtake_kit_run_sample(evtake_kit *kit, unsigned char *bytes, uint32_t cap);
__attribute__((warn_unused_result)) uint32_t evtake_kit_make_sample(evtake_kit *kit, unsigned char *bytes, uint32_t cap);
void evtake_kit_store16(unsigned char *place, uint16_t value);
void evtake_kit_store32(unsigned char *place, uint32_t value);
void evtake_kit_store64(unsigned char *place, uint64_t value);

#endif
