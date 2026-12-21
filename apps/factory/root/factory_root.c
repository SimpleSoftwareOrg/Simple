#include "apps/factory/root/factory_root.h"

#include <stddef.h>

#include "apps/factory/app/factory_app.h"
#include "systems/factory_front/mcp/catalog/mcp_catalog.h"

const root_config factory_root_config = {
    .host = &factory_host,
    .program = "factory",
    .bindings = factory_bindings,
    .check = factory_check,
    .check_context = NULL,
    .binding_count = FACTORY_BINDINGS,
    .front = FACTORY_FRONT,
    .issuer_kind = FACTORY_MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
};
