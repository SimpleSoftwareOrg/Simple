#ifndef LIB_RT_EVTAKE_EVTAKE_H
#define LIB_RT_EVTAKE_EVTAKE_H

#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"

enum { EVTAKE_NO_RECORD = 0x7FFFFFFF };

typedef enum {
    EVTAKE_OK = 0,
    EVTAKE_ARG,
    EVTAKE_NOT_INPUT,
    EVTAKE_INPUT_INVALID,
    EVTAKE_BOUND,
    EVTAKE_FRAMING,
    EVTAKE_INPUT_MISMATCH,
    EVTAKE_SYSTEM,
    EVTAKE_TYPE,
    EVTAKE_SEQUENCE,
    EVTAKE_CAUSE,
    EVTAKE_TIME,
    EVTAKE_VERSION,
    EVTAKE_KIND,
    EVTAKE_NOT_EMITTED,
    EVTAKE_TOO_MANY,
    EVTAKE_LAYOUT,
    EVTAKE_VALUES,
    EVTAKE_NO_ROOM
} evtake_rc;

typedef struct evtake_args {
    const evplan *plan;
    const evstep_input *input;
    const unsigned char *bytes;
    uint32_t bytes_len;
    evstep_area *area;
} evtake_args;

typedef struct evtake_report {
    evtake_rc result;
    uint32_t record;
    uint32_t start;
    uint32_t bytes;
    uint32_t records;
    uint64_t next_seq;
    uint16_t kind;
    uint16_t reserved;
} evtake_report;

__attribute__((warn_unused_result)) evtake_rc evtake_take(const evtake_args *args, evtake_report *report);
__attribute__((warn_unused_result)) const char *evtake_result_name(evtake_rc result);

#endif
