#ifndef APPS_FACTORY_APP_FACTORY_APP_H
#define APPS_FACTORY_APP_FACTORY_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/app/factory_places.h"
#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"
#include "systems/factory_front/mcp/catalog/mcp_catalog.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/task/catalog/task_catalog.h"

enum {
    FACTORY_PLAN_KINDS = 192,
    FACTORY_PLAN_REFS = 480,
    FACTORY_PLAN_INSTANCES = 40,
    FACTORY_FIRST_FILE_GROUP_BYTES = 3145728
};

enum {
    FACTORY_BINDINGS = sizeof((const root_binding[]){
#include "apps/factory/app/factory_binding_rows.h"
                       }) / sizeof(root_binding)
};

typedef struct factory_table_list {
    const declare_table *const *tables;
    uint16_t count;
    uint16_t reserved[3];
} factory_table_list;

extern const ev_application factory_application;
extern const factory_table_list factory_tables;
extern const evhost_config factory_host;

__attribute__((warn_unused_result)) bool factory_check(void *context, char *problem, uint32_t capacity);

#endif
