#ifndef LIB_RT_EVDRY_TESTS_EVDRY_KIT_H
#define LIB_RT_EVDRY_TESTS_EVDRY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdry/evdry.h"

enum {
    EVDRY_KIT_TABLE_CAP = 32768,
    EVDRY_KIT_SCRATCH_CAP = 256,
    EVDRY_KIT_KINDS_CAP = 128,
    EVDRY_KIT_REFS_CAP = 128,
    EVDRY_KIT_INST_CAP = 16,
    EVDRY_KIT_AREA_CAP = 4096,
    EVDRY_KIT_VIEW_BYTES = 4096
};

typedef enum { EVDRY_KIT_CLOSED = 0, EVDRY_KIT_RESTS, EVDRY_KIT_TRIES } evdry_kit_twin_state;

typedef struct evdry_kit_twin {
    _Alignas(8) unsigned char true_bytes[EVDRY_KIT_VIEW_BYTES];
    _Alignas(8) unsigned char trial_bytes[EVDRY_KIT_VIEW_BYTES];
    evdry_kit_twin_state state;
} evdry_kit_twin;

typedef struct evdry_kit_room {
    evdry dry;
    evdry_kit_twin twin;
    _Alignas(8) unsigned char table[EVDRY_KIT_TABLE_CAP];
    _Alignas(8) unsigned char scratch[EVDRY_KIT_SCRATCH_CAP];
    evplan_kind true_kinds[EVDRY_KIT_KINDS_CAP];
    evplan_ref true_refs[EVDRY_KIT_REFS_CAP];
    evplan_instance true_instances[EVDRY_KIT_INST_CAP];
    evplan_kind trial_kinds[EVDRY_KIT_KINDS_CAP];
    evplan_ref trial_refs[EVDRY_KIT_REFS_CAP];
    evplan_instance trial_instances[EVDRY_KIT_INST_CAP];
    _Alignas(8) unsigned char area[EVDRY_KIT_AREA_CAP];
} evdry_kit_room;

typedef struct evdry_kit_opts {
    const ev_system *system;
    uint16_t system_index;
    bool check_states;
} evdry_kit_opts;

typedef struct evdry_kit_event {
    uint16_t system;
    const rawfile_origin *origin;
    ev_head head;
    const void *payload;
} evdry_kit_event;

__attribute__((warn_unused_result)) void *evdry_kit_begin(void *context);
__attribute__((warn_unused_result)) bool evdry_kit_forget(void *context);
__attribute__((warn_unused_result)) unsigned char *evdry_kit_true(evdry_kit_room *room);
__attribute__((warn_unused_result)) evdry_rc evdry_kit_open_copy(evdry_kit_room *room, const evdry_kit_opts *opts, evdry_report *report);
__attribute__((warn_unused_result)) uint32_t evdry_kit_seal_event(unsigned char *out, uint32_t cap, const evdry_kit_event *spec);
__attribute__((warn_unused_result)) bool evdry_kit_parse(const unsigned char *bytes, uint32_t len, rawfile_record *record);
void evdry_kit_close(evdry_kit_room *room);

#endif
