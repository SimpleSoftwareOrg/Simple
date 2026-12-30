#ifndef LIB_MOD_BUSLINK_TESTS_BUSLINKBENCH_ITEM_H
#define LIB_MOD_BUSLINK_TESTS_BUSLINKBENCH_ITEM_H

#include <stdint.h>

#include "lib/mod/buslink/buslink.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    BUSLINKBENCH_ARRIVED = EV_SCOPE_KINDS,
    BUSLINKBENCH_HOLE,
    BUSLINKBENCH_REFUSED,
    BUSLINKBENCH_PEER,
    BUSLINKBENCH_NOTE,
    BUSLINKBENCH_COUNT,
    BUSLINKBENCH_LIST,
    BUSLINKBENCH_LOOSE
};

enum { BUSLINKBENCH_THERE_NOTE = 8193, BUSLINKBENCH_THERE_COUNT, BUSLINKBENCH_THERE_LIST, BUSLINKBENCH_THERE_NOTHING };

enum {
    BUSLINKBENCH_NOTE_BYTES = 16,
    BUSLINKBENCH_TEXT_MOST = BUSLINK_EVENT_MOST - BUSLINKBENCH_NOTE_BYTES,
    BUSLINKBENCH_PARTS_MOST = 4,
    BUSLINKBENCH_STEP_BYTES = 262144,
    BUSLINKBENCH_INBOX_BYTES = 131072,
    BUSLINKBENCH_INBOX_INPUTS = 4
};

typedef struct buslinkbench_note {
    uint64_t number;
    uint32_t text_bytes;
    uint32_t reserved;
} buslinkbench_note;

typedef struct buslinkbench_count {
    uint64_t number;
} buslinkbench_count;

typedef struct buslinkbench_list {
    uint64_t number;
    uint32_t parts;
    uint32_t reserved;
} buslinkbench_list;

typedef struct buslinkbench_book {
    uint64_t counted;
    uint32_t notes;
    uint32_t lists;
    uint32_t refused;
    uint32_t peers;
} buslinkbench_book;

extern const buslink_state buslinkbench_table;
extern buslink_state buslinkbench_initial;
extern buslink_state buslinkbench_ways;
extern buslinkbench_book buslinkbench_seen;
extern const ev_subsystem buslinkbench_subsystem;
extern const ev_kind_ref buslinkbench_inputs[2];
extern const ev_application buslinkbench_application;

#endif
