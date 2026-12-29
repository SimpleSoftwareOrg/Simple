#ifndef LIB_VIEW_SERVED_SERVED_H
#define LIB_VIEW_SERVED_SERVED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

enum { SERVED_NO_SLOT = UINT16_MAX, SERVED_EVERY_SYSTEM = 0x1fffe, SERVED_EVERY_ACTION = ENDPOINTS_ACTIONS_MAX };

typedef struct served_list {
    const endpoints_state *table;
    const mcp_server_t *server;
} served_list;

typedef struct served_pair {
    uint16_t family;
    uint16_t action;
} served_pair;

_Static_assert(CALL_SYSTEM_MAX < 32, "a system is a bit of a 32-bit mask");
_Static_assert(SERVED_EVERY_SYSTEM == (1u << (CALL_SYSTEM_MAX + 1u)) - 2u, "every system is one bit");
_Static_assert(MCPWRAP_TOOLS == ENDPOINTS_TOOLS_MAX && MCPWRAP_FAMILIES == ENDPOINTS_FAMILIES_MAX && MCPWRAP_ACTIONS == ENDPOINTS_ACTIONS_MAX,
               "the served list holds every row of the endpoint table");

__attribute__((warn_unused_result)) bool served_text(const endpoints_state *table, endpoints_text span, core_str_t *text);
__attribute__((warn_unused_result)) bool served_build(mcpwrap_server *server, const endpoints_state *table, uint32_t systems, uint16_t actions);

__attribute__((warn_unused_result)) uint16_t served_tool_slot(const served_list *list, uint16_t toolset, uint16_t tool);
__attribute__((warn_unused_result)) served_pair served_slots_of(const served_list *list, served_pair places);
__attribute__((warn_unused_result)) bool served_places_of(const served_list *list, served_pair slots, served_pair *places);

#endif
