#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jsonrpc/jsonrpc.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

static const char greeting[] = "initialize";

static bool greets(mcpserve_work *work, core_str_t body) {
    jsonrpc_req_t request;
    if (jsonrpc_parse(&work->arena, body, &request) != JSONRPC_OK) return false;
    return request.id.kind == JSONRPC_ID_NONE || core_str_eq(request.method, core_str_from_cstr(greeting));
}

bool mcpserve_may_hear(mcpserve_work *work, const http_received *event, const mcpserve_parts *parts) {
    if (!caller_is_service(&event->check)) return true;
    return mcpserve_admit(work, event, parts).kind == CALLER_ADMIT_SERVICE && greets(work, parts->body);
}
