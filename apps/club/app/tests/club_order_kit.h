#ifndef APPS_CLUB_APP_TESTS_CLUB_ORDER_KIT_H
#define APPS_CLUB_APP_TESTS_CLUB_ORDER_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"

enum {
    CLUB_ORDER_CREATED = 1, CLUB_ORDER_MOVED = 2, CLUB_ORDER_CANCELLED = 3, CLUB_ORDER_HIDDEN = 4,
    CLUB_ORDER_REMOVED = 5, CLUB_ORDER_UNTOUCHED = 6, CLUB_ORDER_EVENTS = 6
};

enum { CLUB_ORDER_DAY_S = 86400, CLUB_ORDER_HOUR_S = 3600, CLUB_ORDER_YEAR_S = 31536000 };

typedef struct club_order_version {
    evhost_config host;
    root_config root;
    ev_application application;
    ev_route routes[CLUB_ROUTES];
} club_order_version;

void club_order_make_unflagged(club_order_version *made);
bool club_order_start(const root_config *first);
bool club_order_go_to(const root_config *root);
bool club_order_die_opening(const root_config *root, uint64_t point);
int64_t club_order_wall(void);
bool club_order_wait(uint64_t seconds);

int64_t club_order_start_of(uint32_t number, uint32_t move);
void club_order_id(uint8_t out[16], uint32_t number);
bool club_order_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len);
bool club_order_tool(const char *tool, const char *arguments);
bool club_order_answer_hex(const char *label, char *out, size_t digits);
void club_order_world_clear(void);
void club_order_world_set(uint32_t number, uint32_t move, const char *status);
void club_order_world_drop(uint32_t number);
https_outcome club_order_world_answer(const https_exchange *call, https_reply *reply);
bool club_order_publish(void);
bool club_order_publish_at(int64_t wrong_wall);

bool club_order_setup(bool switch_on);
bool club_order_switch(bool switch_on);
uint32_t club_order_approve_all(void);
uint32_t club_order_sends(void);
bool club_order_sent_names(uint32_t number);

uint32_t club_order_posting_facts(void);
bool club_order_fact_timed(uint16_t kind, uint32_t number, int64_t wall);
bool club_order_late_arrival(uint32_t number);

bool club_order_agrees(uint32_t number);
bool club_order_approvable(uint32_t number);
bool club_order_same_after_restart(void);

#endif
