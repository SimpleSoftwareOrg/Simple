#ifndef LIB_SIM_LANDLINE_LANDLINE_APP_H
#define LIB_SIM_LANDLINE_LANDLINE_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/landing/hands/hands.h"
#include "lib/mod/landing/intake/intake.h"
#include "lib/mod/landing/order/order.h"

enum {
    ORDER_WORLD_BROUGHT = EV_SCOPE_KINDS,
    ORDER_WORLD_OFFERED,
    ORDER_WORLD_AGREED,
    ORDER_WORLD_NOT_AGREED,
    ORDER_WORLD_WISHED,
    ORDER_WORLD_ANSWERED,
    ORDER_WORLD_JOINED,
    ORDER_WORLD_HELD,
    ORDER_WORLD_LEFT,
    ORDER_WORLD_FIT_WANTED,
    ORDER_WORLD_RUN_OVER,
    ORDER_WORLD_FITTED,
    ORDER_WORLD_CHECK_NAMED,
    ORDER_WORLD_ASKED,
    ORDER_WORLD_ANSWER_CAME,
    ORDER_WORLD_LISTED,
    ORDER_WORLD_TOLD,
    ORDER_WORLD_DROPPED,
    ORDER_WORLD_OPENED,
    ORDER_WORLD_SAID,
    ORDER_WORLD_LANDED,
    ORDER_WORLD_MOVED_OUTSIDE,
    ORDER_WORLD_DOOR,
    ORDER_WORLD_BLOB_PART,
    ORDER_WORLD_BLOB_CLOSE,
    ORDER_WORLD_BLOB_STORED,
    ORDER_WORLD_START_WANTED,
    ORDER_WORLD_OUTPUT_STORED,
    ORDER_WORLD_EXITED,
    ORDER_WORLD_KILL_WANTED,
    ORDER_WORLD_KILLED,
    ORDER_WORLD_TIMED_OUT,
    ORDER_WORLD_UNKNOWN,
    ORDER_WORLD_START_REFUSED,
    ORDER_WORLD_CLOCK_TICK,
    ORDER_WORLD_CLOCK_WAKE,
    ORDER_WORLD_KINDS
};

enum { ORDER_APP_KINDS = ORDER_WORLD_KINDS - ORDER_WORLD_BROUGHT, ORDER_APP_LANDING_KINDS = ORDER_WORLD_BLOB_PART - ORDER_WORLD_BROUGHT };

typedef struct order_app_states {
    intake_state intake;
    hands_state hands;
    order_state order;
} order_app_states;

typedef struct order_app_guest {
    const ev_module *module;
    void *state;
    const void *initial;
    const uint16_t *kinds;
    uint16_t count;
} order_app_guest;

void order_app_invite(const order_app_guest *guest);
__attribute__((warn_unused_result)) const ev_application *order_app(const hands_projects *homes, const order_projects *projects);
__attribute__((warn_unused_result)) const order_app_states *order_app_now(void);
__attribute__((warn_unused_result)) const ev_entry *order_app_entry(uint16_t kind);

#endif
