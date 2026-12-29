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

enum { CLUB_ORDER_WORLD = 32 };

enum { CLUB_ORDER_DAY_S = 86400, CLUB_ORDER_HOUR_S = 3600, CLUB_ORDER_YEAR_S = 31536000 };

typedef struct club_order_version {
    evhost_config host;
    root_config root;
    ev_application application;
    ev_route routes[CLUB_ROUTES];
} club_order_version;

typedef struct club_order_words {
    const char *name;
    const char *short_en;
    const char *short_bg;
    const char *dress_en;
    const char *dress_bg;
    const char *variant;
    const char *picture;
    const char *second_variant;
    const char *second_picture;
    int64_t start_utc;
    int64_t end_utc;
} club_order_words;

void club_order_make_unflagged(club_order_version *made);
__attribute__((warn_unused_result)) bool club_order_start(const root_config *first);
__attribute__((warn_unused_result)) bool club_order_go_to(const root_config *root);
__attribute__((warn_unused_result)) bool club_order_die_opening(const root_config *root, uint64_t point);
__attribute__((warn_unused_result)) int64_t club_order_wall(void);
__attribute__((warn_unused_result)) bool club_order_wait(uint64_t seconds);

__attribute__((warn_unused_result)) int64_t club_order_start_of(uint32_t number, uint32_t move);
void club_order_id(uint8_t out[16], uint32_t number);
__attribute__((warn_unused_result)) bool club_order_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool club_order_tool(const char *tool, const char *arguments);
__attribute__((warn_unused_result)) bool club_order_answer_hex(const char *label, char *out, size_t digits);
void club_order_world_clear(void);
void club_order_world_set(uint32_t number, uint32_t move, const char *status);
void club_order_world_drop(uint32_t number);
void club_order_world_picture(uint32_t number, const char *path);
void club_order_world_name(uint32_t number, const char *name);
void club_order_world_words(uint32_t number, const club_order_words *words);
__attribute__((warn_unused_result)) https_outcome club_order_world_answer(const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) bool club_order_publish(void);
__attribute__((warn_unused_result)) bool club_order_publish_at(int64_t wrong_wall);

__attribute__((warn_unused_result)) bool club_order_setup(bool switch_on);
__attribute__((warn_unused_result)) bool club_order_switch(bool switch_on);
__attribute__((warn_unused_result)) uint32_t club_order_approve_all(void);
__attribute__((warn_unused_result)) uint32_t club_order_sends(void);
__attribute__((warn_unused_result)) bool club_order_sent_names(uint32_t number);

__attribute__((warn_unused_result)) uint32_t club_order_posting_facts(void);
__attribute__((warn_unused_result)) bool club_order_fact_timed(uint16_t kind, uint32_t number, int64_t wall);
__attribute__((warn_unused_result)) bool club_order_late_arrival(uint32_t number);

__attribute__((warn_unused_result)) bool club_order_agrees(uint32_t number);
__attribute__((warn_unused_result)) bool club_order_approvable(uint32_t number);
__attribute__((warn_unused_result)) const char *club_order_differs(void);

#endif
