#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static const endpoints_tool *tool_of(const mcpserve_work *work, uint16_t slot) {
    const endpoints_tool *tool = NULL;
    if (slot >= ENDPOINTS_TOOLS_MAX) return NULL;
    tool = &work->table->menu.tools[slot];
    if (tool->accepted != 1u || tool->name.bytes == 0u || tool->row > CALL_TOOL_MAX) return NULL;
    if (tool->address.system < 1u || tool->address.system > MCPSERVE_SYSTEMS_SERVED) return NULL;
    return tool->address.slot >= 1u && tool->address.slot <= CALL_SLOT_MAX ? tool : NULL;
}

static uint16_t envelope_slot(const endpoints_tool *tool) {
    return core_at_most_u16(MCPSERVE_ENVELOPE_SLOT_FIRST + tool->address.system - 1u, UINT16_MAX);
}

uint32_t mcpserve_served_systems(const ev_view *view) {
    uint32_t served = 0;
    for (uint16_t slot = MCPSERVE_ENVELOPE_SLOT_FIRST; slot < MCPSERVE_ENVELOPE_SLOT_FIRST + MCPSERVE_SYSTEMS_SERVED; slot++) {
        if (ev_view_kind(view, slot) != EV_NO_KIND) served |= 1u << (slot - MCPSERVE_ENVELOPE_SLOT_FIRST + 1u);
    }
    return served;
}

bool mcpserve_dispatch_possible(const mcpserve_work *work, const mcpserve_dispatch *dispatch) {
    const endpoints_tool *tool = tool_of(work, dispatch->tool);
    if (tool == NULL || dispatch->args.len > CALL_ARGS_MAX) return false;
    if (dispatch->caller < CALL_CALLER_PERSON || dispatch->caller > CALL_CALLER_LOGGED) return false;
    return ev_view_kind(work->view, envelope_slot(tool)) != EV_NO_KIND;
}

bool mcpserve_emit_envelope(mcpserve_work *work, const mcpserve_dispatch *dispatch) {
    const endpoints_tool *tool = tool_of(work, dispatch->tool);
    call_request request;
    unsigned char *bytes = NULL;
    if (tool == NULL) return false;
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){dispatch->conn, dispatch->person, tool->row, dispatch->caller, 0};
    request.starts = work->calls->starts;
    request.address = tool->address;
    if (!core_narrow_u32(dispatch->args.len, &request.args_bytes)) return false;
    bytes = mcpserve_emit_slot(work->out, work->view, envelope_slot(tool), CALL_REQUEST_BYTES + request.args_bytes);
    if (bytes == NULL) return false;
    memcpy(bytes, &request, sizeof request);
    if (request.args_bytes > 0u) memcpy(bytes + sizeof request, dispatch->args.ptr, request.args_bytes);
    ev_commit(work->out);
    return true;
}

bool mcpserve_emit_call(mcpserve_work *work, const mcpserve_pending *pending, const core_str_t *parts) {
    size_t bytes = 0;
    uint32_t tail_bytes = 0;
    unsigned char *tail = NULL;
    for (uint32_t part = 0; part < MCPSERVE_STORED_PARTS; part++) bytes += parts[part].len;
    if (!core_narrow_u32(bytes, &tail_bytes)) return false;
    tail = mcpserve_emit_pending(work->out, pending, tail_bytes);
    if (tail == NULL) return false;
    for (uint32_t part = 0; part < MCPSERVE_STORED_PARTS; part++) {
        if (parts[part].len > 0u) memcpy(tail, parts[part].ptr, parts[part].len);
        tail += parts[part].len;
    }
    ev_commit(work->out);
    work->opened = 1;
    return true;
}
