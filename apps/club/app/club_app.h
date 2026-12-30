#ifndef APPS_CLUB_APP_CLUB_APP_H
#define APPS_CLUB_APP_CLUB_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"

enum { CLUB_VENUE = 0, CLUB_MONEY = 1, CLUB_OUTSIDE = 2, CLUB_FRONT = 3, CLUB_TRADE = 4, CLUB_HOUSE = 5, CLUB_POSTING = 6, CLUB_SYSTEMS = 9 };

enum { CLUB_PLAN_REFS = 2304, CLUB_PLAN_REFS_LEAST_LEFT = 64 };

enum { CLUB_PLAN_KINDS = 969, CLUB_PLAN_INSTANCES = 243, CLUB_ROUTES = 226, CLUB_TABLES = 23, CLUB_BINDINGS = 113, CLUB_HOST_WAITS = 1 };

typedef struct club_list {
    const declare_table *const *tables;
    uint16_t count;
    uint16_t reserved[3];
} club_list;

extern const ev_application club_application;
extern const ev_route club_routes[CLUB_ROUTES];
extern const declare_table *const club_tables[CLUB_TABLES];
extern const root_binding club_bindings[CLUB_BINDINGS];
extern const evhost_config club_host;
extern const evhost_wait_kind club_waits[CLUB_HOST_WAITS];

__attribute__((warn_unused_result)) bool club_check(void *context, char *problem, uint32_t capacity);
void club_counts(void *context, char *text, uint32_t capacity);

#endif
