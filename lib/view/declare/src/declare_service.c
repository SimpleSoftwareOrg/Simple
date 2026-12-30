#include "lib/view/declare/declare.h"

static bool tool_listed(const char *const *tools, uint8_t count, core_str_t tool) {
    if (tools == NULL || tool.ptr == NULL || tool.len == 0) return false;
    for (uint8_t index = 0; index < count; index++) {
        const char *listed = tools[index];
        if (listed != NULL && core_str_eq(tool, core_str_from_cstr(listed))) return true;
    }
    return false;
}

bool declare_service_may_as(const declare_table *table, uint8_t caller, core_str_t tool) {
    const declare_server *server = table == NULL ? NULL : table->server;
    if (server == NULL) return false;
    if (caller == CALL_CALLER_READER) return tool_listed(server->service_tools, server->service_tool_count, tool);
    if (caller == CALL_CALLER_DESK) return tool_listed(server->desk_tools, server->desk_tool_count, tool);
    if (caller == CALL_CALLER_INBOX) return tool_listed(server->inbox_tools, server->inbox_tool_count, tool);
    return false;
}

bool declare_service_may(const declare_table *table, core_str_t tool) {
    return declare_service_may_as(table, CALL_CALLER_READER, tool);
}

bool declare_service_system_refuses(const declare_table *table, core_str_t tool) {
    const declare_server *server = table == NULL ? NULL : table->server;
    if (server == NULL) return false;
    return tool_listed(server->audited_refusal_tools, server->audited_refusal_tool_count, tool);
}
