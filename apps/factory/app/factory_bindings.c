#include "apps/factory/app/factory_places.h"
#include "systems/factory_front/mcp/catalog/mcp_catalog.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/task/catalog/task_catalog.h"

const root_binding factory_bindings[] = {
#include "apps/factory/app/factory_binding_rows.h"
};
