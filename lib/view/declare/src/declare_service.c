#include "lib/view/declare/declare.h"

const declare_service *declare_service_of(const declare_table *table, uint8_t identity) {
    const declare_server *server = table == NULL ? NULL : table->server;
    if (server == NULL || server->services == NULL) return NULL;
    for (uint64_t index = 0; index < server->service_count; index++) {
        if (server->services[index].identity == identity) return &server->services[index];
    }
    return NULL;
}

bool declare_service_calls(const declare_service *service, core_str_t tool) {
    if (service == NULL || service->tools == NULL || tool.ptr == NULL || tool.len == 0) return false;
    for (uint8_t index = 0; index < service->tool_count; index++) {
        const char *listed = service->tools[index];
        if (listed != NULL && core_str_eq(tool, core_str_from_cstr(listed))) return true;
    }
    return false;
}
