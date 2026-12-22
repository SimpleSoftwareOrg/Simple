#ifndef APPS_FACTORY_APP_FACTORY_APP_H
#define APPS_FACTORY_APP_FACTORY_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"

enum { FACTORY_TASK = 0, FACTORY_FRONT = 1 };

enum { FACTORY_PROCS_DRIVER = 10 };

enum {
    FACTORY_PLAN_KINDS = 192,
    FACTORY_PLAN_REFS = 480,
    FACTORY_PLAN_INSTANCES = 32,
    FACTORY_FIRST_FILE_GROUP_BYTES = 3145728,
    FACTORY_ROUTES = 9,
    FACTORY_TABLES = 3,
    FACTORY_BINDINGS = 18
};

typedef struct factory_table_list {
    const declare_table *const *tables;
    uint16_t count;
    uint16_t reserved[3];
} factory_table_list;

extern const ev_application factory_application;
extern const declare_table *const factory_tables[FACTORY_TABLES];
extern const root_binding factory_bindings[FACTORY_BINDINGS];
extern const evhost_config factory_host;

bool factory_check(void *context, char *problem, uint32_t capacity);

#endif
