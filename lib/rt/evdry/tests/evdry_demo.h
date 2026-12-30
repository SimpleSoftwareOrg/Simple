#ifndef LIB_RT_EVDRY_TESTS_EVDRY_DEMO_H
#define LIB_RT_EVDRY_TESTS_EVDRY_DEMO_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EVDRY_DEMO_DESK_ASK = EV_SCOPE_KINDS + 0,
    EVDRY_DEMO_DESK_WAITING = EV_SCOPE_KINDS + 1,
    EVDRY_DEMO_DESK_ANSWER = EV_SCOPE_KINDS + 2,
    EVDRY_DEMO_DESK_ROLL = EV_SCOPE_KINDS + 3,
    EVDRY_DEMO_FOREIGN_ADD = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    EVDRY_DEMO_FOREIGN_ADDED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    EVDRY_DEMO_FOREIGN_REFUSED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    EVDRY_DEMO_SLOT_0 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    EVDRY_DEMO_SLOT_1 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    EVDRY_DEMO_SLOT_2 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    EVDRY_DEMO_SLOT_3 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    EVDRY_DEMO_SLOT_4 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    EVDRY_DEMO_SLOT_5 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    EVDRY_DEMO_SLOT_6 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    EVDRY_DEMO_STATE_BYTES = 16,
    EVDRY_DEMO_V2_STATE_BYTES = 24,
    EVDRY_DEMO_ROLL_BYTES = 16,
    EVDRY_DEMO_TOTALS_BYTES = 16,
    EVDRY_DEMO_HANDLER_COUNT = 2,
    EVDRY_DEMO_BIG_MOST = 10,
    EVDRY_DEMO_BIG_STEP = 1024
};

typedef struct evdry_demo_ask {
    uint64_t request;
    int64_t amount;
} evdry_demo_ask;

typedef struct evdry_demo_waiting {
    uint64_t request;
} evdry_demo_waiting;

typedef struct evdry_demo_answer {
    uint64_t request;
    int64_t total;
} evdry_demo_answer;

typedef struct evdry_demo_add {
    uint64_t request;
    int64_t amount;
} evdry_demo_add;

typedef struct evdry_demo_added {
    uint64_t request;
    int64_t total;
} evdry_demo_added;

typedef struct evdry_demo_refused {
    uint64_t request;
    uint32_t reason;
    uint32_t reserved;
} evdry_demo_refused;

typedef struct evdry_demo_roll {
    uint64_t starts;
    uint16_t system;
    uint16_t reserved[3];
} evdry_demo_roll;

typedef struct evdry_demo_state {
    uint64_t requests;
    int64_t total;
} evdry_demo_state;

typedef struct evdry_demo_v2_state {
    int64_t total;
    uint64_t requests;
    uint64_t ask_count;
} evdry_demo_v2_state;

extern const ev_entry evdry_demo_ask_entry;
extern const ev_entry evdry_demo_waiting_entry;
extern const ev_entry evdry_demo_answer_entry;
extern const ev_entry evdry_demo_roll_entry;
extern const ev_entry evdry_demo_add_entry;
extern const ev_entry evdry_demo_added_entry;
extern const ev_entry evdry_demo_refused_entry;

extern const ev_system evdry_demo_kiosk;
extern const ev_system evdry_wrong_kiosk;
extern const ev_system evdry_v2_kiosk;
extern const ev_system evdry_refuse_kiosk;
extern const ev_system evdry_cheat_kiosk;
extern const ev_system evdry_solo_kiosk;
extern const ev_system evdry_bidi_kiosk;
extern const ev_system evdry_big_kiosk;
extern const ev_system evdry_demo_tally;

extern const ev_system *const evdry_demo_apps[2];
extern const unsigned char evdry_demo_roll_initial[EVDRY_DEMO_ROLL_BYTES];

void evdry_demo_handle_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void evdry_demo_handle_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void evdry_demo_fold_ask(void *state, const ev_head *head, const unsigned char *payload);
void evdry_demo_fold_waiting(void *state, const ev_head *head, const unsigned char *payload);
void evdry_demo_fold_added(void *state, const ev_head *head, const unsigned char *payload);
void evdry_demo_fold_refused(void *state, const ev_head *head, const unsigned char *payload);
void evdry_demo_fold_roll(void *state, const ev_head *head, const unsigned char *payload);

#endif
