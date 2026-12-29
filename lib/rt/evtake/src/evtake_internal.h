#ifndef LIB_RT_EVTAKE_SRC_EVTAKE_INTERNAL_H
#define LIB_RT_EVTAKE_SRC_EVTAKE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtake/evtake.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVTAKE_CACHE_KINDS = 16,
    EVTAKE_CRC_BYTES = 4,
    EVTAKE_EVENT_PAYLOAD_AT = RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES,
    EVTAKE_RECEIVED_PAYLOAD_AT = RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES
};

typedef struct evtake_cause_state {
    uint64_t current_cause;
    uint32_t parent_offset;
    uint32_t run_start;
    uint16_t parent_kind;
    uint16_t used;
    uint16_t kinds[EVTAKE_CACHE_KINDS];
    uint16_t counts[EVTAKE_CACHE_KINDS];
    bool has_parent;
} evtake_cause_state;

typedef struct evtake_work {
    const evplan *plan;
    const evstep_input *input;
    const unsigned char *bytes;
    uint32_t bytes_len;
    evstep_area *area;
    evtake_report report;
    evtake_cause_state cause;
    uint64_t bound;
} evtake_work;

void evtake_fail(evtake_work *work, evtake_rc result, uint32_t record, uint16_t kind);
__attribute__((warn_unused_result)) evtake_rc evtake_check_entry(evtake_work *work);
__attribute__((warn_unused_result)) bool evtake_input_matches(const evstep_input *input, const unsigned char *bytes, const rawfile_record *record);
__attribute__((warn_unused_result)) evtake_rc evtake_check_emit(evtake_work *work, uint32_t offset, const rawfile_record *record);

#endif
