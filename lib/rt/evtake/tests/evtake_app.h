#ifndef LIB_RT_EVTAKE_TESTS_EVTAKE_APP_H
#define LIB_RT_EVTAKE_TESTS_EVTAKE_APP_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    EVTAKE_FRONT = 0,
    EVTAKE_TALLY = 1,
    EVTAKE_DESK_ASK = EV_SCOPE_KINDS + 0,
    EVTAKE_DESK_REPLY = EV_SCOPE_KINDS + 1,
    EVTAKE_DESK_MARK = EV_SCOPE_KINDS + 2,
    EVTAKE_DESK_UNUSED = EV_SCOPE_KINDS + 3,
    EVTAKE_DESK_BATCH = EV_SCOPE_KINDS + 4,
    EVTAKE_DESK_LINE = EV_SCOPE_KINDS + 5,
    EVTAKE_FRONT_ADD = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    EVTAKE_FRONT_ADDED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    EVTAKE_COUNT_ADD = EV_SCOPE_KINDS + 0,
    EVTAKE_COUNT_ADDED = EV_SCOPE_KINDS + 1,
    EVTAKE_TALLY_MARK = EV_SCOPE_KINDS + 2,
    EVTAKE_SLOT_REPLY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0
};

enum {
    EVTAKE_NOTE_MAX = 32,
    EVTAKE_SUM_SLOTS = 8,
    EVTAKE_STEP_BYTES = 2048,
    EVTAKE_ASK_FORWARD = 0,
    EVTAKE_ASK_REPLY = 1,
    EVTAKE_ASK_BOTH = 2,
    EVTAKE_ASK_MODE_MAX = 2,
    EVTAKE_NOTE_KEY = 500,
    EVTAKE_ADD_MAX_MODE = 3,
    EVTAKE_BATCH_LINES = 3,
    EVTAKE_LINE_REPLIES = 2
};

typedef struct evtake_desk_ask {
    uint64_t key;
    int32_t amount;
    uint16_t mode;
    uint16_t note_bytes;
} evtake_desk_ask;

typedef struct evtake_desk_batch {
    uint64_t key;
    uint32_t lines;
    uint32_t replies;
} evtake_desk_batch;

typedef struct evtake_desk_reply {
    uint64_t key;
    int64_t total;
} evtake_desk_reply;

typedef struct evtake_count_add {
    uint64_t key;
    int32_t amount;
    uint16_t mode;
    uint16_t serial;
} evtake_count_add;

typedef struct evtake_count_added {
    uint64_t key;
    int64_t total;
} evtake_count_added;

typedef struct evtake_mark_note {
    uint64_t starts;
    uint16_t system;
    uint16_t reserved;
    uint32_t spare;
} evtake_mark_note;

typedef struct evtake_desk_book {
    uint64_t asks;
    uint64_t replies;
    uint64_t added;
    uint64_t marks;
    uint64_t starts;
    uint64_t batches;
    uint64_t lines;
    uint64_t refusals;
    int64_t amount;
    int64_t totals;
    uint64_t last_cause;
} evtake_desk_book;

typedef struct evtake_count_totals {
    int64_t sums[EVTAKE_SUM_SLOTS];
    uint64_t added;
    uint64_t marks;
    uint64_t starts;
    uint64_t last_cause;
} evtake_count_totals;

extern const ev_entry evtake_desk_ask_entry;
extern const ev_entry evtake_desk_reply_entry;
extern const ev_entry evtake_desk_batch_entry;
extern const ev_entry evtake_desk_line_entry;
extern const ev_entry evtake_count_add_entry;
extern const ev_entry evtake_count_added_entry;
extern const ev_entry evtake_mark_note_entry;

extern const ev_module evtake_desk_clerk_module;
extern const ev_module evtake_desk_binder_module;
extern const ev_module evtake_desk_echo_module;
extern const ev_module evtake_count_counter_module;

extern const ev_application evtake_app;

__attribute__((warn_unused_result)) evtake_desk_book *evtake_book_state(void);
__attribute__((warn_unused_result)) evtake_count_totals *evtake_totals_state(void);

#endif
