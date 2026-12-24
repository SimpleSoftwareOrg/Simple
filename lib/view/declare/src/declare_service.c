#include "lib/view/declare/declare.h"

bool declare_service_may(const declare_table *table, core_str_t tool) {
    const declare_server *server = table == NULL ? NULL : table->server;
    if (server == NULL || server->service_tools == NULL || tool.ptr == NULL || tool.len == 0) return false;
    for (uint8_t index = 0; index < server->service_tool_count; index++) {
        const char *listed = server->service_tools[index];
        if (listed != NULL && core_str_eq(tool, core_str_from_cstr(listed))) return true;
    }
    return false;
}
