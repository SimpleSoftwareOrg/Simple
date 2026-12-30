#ifndef LIB_RT_EVGRAFT_TESTS_EVGRAFT_DEMO_APP_H
#define LIB_RT_EVGRAFT_TESTS_EVGRAFT_DEMO_APP_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    GRAFT_SCOPE_BASE = EV_SCOPE_KINDS,
    GRAFT_DESK_ASK = GRAFT_SCOPE_BASE + 0,
    GRAFT_DESK_WAITING = GRAFT_SCOPE_BASE + 1,
    GRAFT_DESK_ANSWER = GRAFT_SCOPE_BASE + 2,
    GRAFT_DESK_ROLL = GRAFT_SCOPE_BASE + 3,
    GRAFT_COUNTS_ADD = GRAFT_SCOPE_BASE + 0,
    GRAFT_COUNTS_ADDED = GRAFT_SCOPE_BASE + 1,
    GRAFT_COUNTS_REFUSED = GRAFT_SCOPE_BASE + 2,
    GRAFT_COUNTS_ROLL = GRAFT_SCOPE_BASE + 3,
    GRAFT_FOREIGN_ADD = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    GRAFT_FOREIGN_ADDED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    GRAFT_FOREIGN_REFUSED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    GRAFT_SLOT_0 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    GRAFT_SLOT_1 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    GRAFT_SLOT_2 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    GRAFT_SLOT_3 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    GRAFT_SLOT_4 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    GRAFT_SLOT_5 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    GRAFT_SLOT_6 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    GRAFT_KIOSK_INDEX = 0,
    GRAFT_TALLY_INDEX = 1,
    GRAFT_DESK_STATE_BYTES = 16,
    GRAFT_ROLL_STATE_BYTES = 16,
    GRAFT_COUNTER_STATE_BYTES = 16,
    GRAFT_BOOK_STATE_BYTES = 16
};

typedef struct graft_ask_ev {
    uint64_t request;
    int64_t amount;
} graft_ask_ev;

typedef struct graft_waiting_ev {
    uint64_t request;
} graft_waiting_ev;

typedef struct graft_answer_ev {
    uint64_t request;
    int64_t total;
} graft_answer_ev;

typedef struct graft_add_ev {
    uint64_t request;
    int64_t amount;
} graft_add_ev;

typedef struct graft_added_ev {
    uint64_t request;
    int64_t total;
} graft_added_ev;

typedef struct graft_refused_ev {
    uint64_t request;
    uint32_t reason;
    uint32_t reserved;
} graft_refused_ev;

typedef struct graft_roll_ev {
    uint64_t starts;
    uint16_t system;
    uint16_t reserved[3];
} graft_roll_ev;

typedef struct graft_extra_ev {
    uint64_t mark;
} graft_extra_ev;

extern const ev_entry evgraft_app_ask_entry;
extern const ev_entry evgraft_app_waiting_entry;
extern const ev_entry evgraft_app_answer_entry;
extern const ev_entry evgraft_app_roll_entry;
extern const ev_entry evgraft_app_add_entry;
extern const ev_entry evgraft_app_added_entry;
extern const ev_entry evgraft_app_refused_entry;
extern const ev_entry evgraft_app_extra_entry;

extern const ev_catalog evgraft_app_roll_lib;
extern const ev_catalog evgraft_app_desk_catalog;
extern const ev_catalog evgraft_app_foreign_catalog;
extern const ev_catalog evgraft_app_counts_catalog;

extern const ev_system evgraft_app_kiosk;
extern const ev_system evgraft_app_tally;
extern const ev_system *const evgraft_app_systems[2];
extern const ev_route evgraft_app_routes[3];
extern const ev_application evgraft_app_demo;

extern const unsigned char evgraft_app_roll_initial[GRAFT_ROLL_STATE_BYTES];

void evgraft_demo_handle_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void evgraft_demo_handle_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void evgraft_demo_handle_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void evgraft_demo_fold_ask(void *state, const ev_head *head, const unsigned char *payload);
void evgraft_demo_fold_added(void *state, const ev_head *head, const unsigned char *payload);
void evgraft_demo_fold_roll(void *state, const ev_head *head, const unsigned char *payload);
void evgraft_demo_fold_noop(void *state, const ev_head *head, const unsigned char *payload);

#endif
