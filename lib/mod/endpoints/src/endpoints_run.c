#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/endpoints/src/endpoints_internal.h"

uint8_t endpoints_span_count(uint8_t row_kind) {
    switch (row_kind) {
    case DECLARE_TOOL: return ENDPOINTS_TOOL_SPANS;
    case DECLARE_FAMILY: return ENDPOINTS_FAMILY_SPANS;
    case DECLARE_ACTION: return ENDPOINTS_ACTION_SPANS;
    case DECLARE_SERVER: return ENDPOINTS_SERVER_SPANS;
    default: return 0;
    }
}

uint8_t endpoints_key_index(uint8_t row_kind) {
    return row_kind == DECLARE_ACTION ? ENDPOINTS_ACTION_NAME : 0;
}

uint16_t endpoints_slot_cap(uint8_t row_kind) {
    switch (row_kind) {
    case DECLARE_TOOL: return ENDPOINTS_TOOLS_MAX;
    case DECLARE_FAMILY: return ENDPOINTS_FAMILIES_MAX;
    case DECLARE_ACTION: return ENDPOINTS_ACTIONS_MAX;
    case DECLARE_SERVER: return 1;
    case DECLARE_ENDPOINT: return ENDPOINTS_ROWS_MAX;
    default: return 0;
    }
}

static void run_get_tool(const endpoints_tool *tool, endpoints_run *run) {
    run->spans[ENDPOINTS_TOOL_NAME] = tool->name;
    run->spans[ENDPOINTS_TOOL_TITLE] = tool->title;
    run->spans[ENDPOINTS_TOOL_DESCRIPTION] = tool->description;
    run->spans[ENDPOINTS_TOOL_SCHEMA] = tool->schema;
}

static void run_get_family(const endpoints_family *family, endpoints_run *run) {
    run->spans[ENDPOINTS_FAMILY_NAME] = family->name;
    run->spans[ENDPOINTS_FAMILY_TITLE] = family->title;
    run->spans[ENDPOINTS_FAMILY_SUMMARY] = family->summary;
}

static void run_get_action(const endpoints_action *action, endpoints_run *run) {
    run->spans[ENDPOINTS_ACTION_FAMILY] = action->family;
    run->spans[ENDPOINTS_ACTION_NAME] = action->name;
    run->spans[ENDPOINTS_ACTION_SUMMARY] = action->summary;
    run->spans[ENDPOINTS_ACTION_TOOL] = action->tool;
}

static void run_get_server(const endpoints_server *server, endpoints_run *run) {
    run->spans[ENDPOINTS_SERVER_NAME] = server->name;
    run->spans[ENDPOINTS_SERVER_VERSION] = server->version;
    run->spans[ENDPOINTS_SERVER_INSTRUCTIONS] = server->instructions;
    run->spans[ENDPOINTS_SERVER_EMAIL] = server->service_email;
    run->spans[ENDPOINTS_SERVER_SERVICE] = server->service_name;
}

void endpoints_run_get(const endpoints_menu *menu, uint8_t row_kind, uint16_t slot, endpoints_run *run) {
    memset(run, 0, sizeof *run);
    if (slot >= endpoints_slot_cap(row_kind)) return;
    run->count = endpoints_span_count(row_kind);
    switch (row_kind) {
    case DECLARE_TOOL: run_get_tool(&menu->tools[slot], run); break;
    case DECLARE_FAMILY: run_get_family(&menu->families[slot], run); break;
    case DECLARE_ACTION: run_get_action(&menu->actions[slot], run); break;
    case DECLARE_SERVER: run_get_server(&menu->server, run); break;
    default: run->count = 0; break;
    }
}

static void run_put_tool(endpoints_tool *tool, const endpoints_run *run) {
    tool->name = run->spans[ENDPOINTS_TOOL_NAME];
    tool->title = run->spans[ENDPOINTS_TOOL_TITLE];
    tool->description = run->spans[ENDPOINTS_TOOL_DESCRIPTION];
    tool->schema = run->spans[ENDPOINTS_TOOL_SCHEMA];
}

static void run_put_family(endpoints_family *family, const endpoints_run *run) {
    family->name = run->spans[ENDPOINTS_FAMILY_NAME];
    family->title = run->spans[ENDPOINTS_FAMILY_TITLE];
    family->summary = run->spans[ENDPOINTS_FAMILY_SUMMARY];
}

static void run_put_action(endpoints_action *action, const endpoints_run *run) {
    action->family = run->spans[ENDPOINTS_ACTION_FAMILY];
    action->name = run->spans[ENDPOINTS_ACTION_NAME];
    action->summary = run->spans[ENDPOINTS_ACTION_SUMMARY];
    action->tool = run->spans[ENDPOINTS_ACTION_TOOL];
}

static void run_put_server(endpoints_server *server, const endpoints_run *run) {
    server->name = run->spans[ENDPOINTS_SERVER_NAME];
    server->version = run->spans[ENDPOINTS_SERVER_VERSION];
    server->instructions = run->spans[ENDPOINTS_SERVER_INSTRUCTIONS];
    server->service_email = run->spans[ENDPOINTS_SERVER_EMAIL];
    server->service_name = run->spans[ENDPOINTS_SERVER_SERVICE];
}

void endpoints_run_put(endpoints_menu *menu, uint8_t row_kind, uint16_t slot, const endpoints_run *run) {
    if (slot >= endpoints_slot_cap(row_kind)) return;
    switch (row_kind) {
    case DECLARE_TOOL: run_put_tool(&menu->tools[slot], run); break;
    case DECLARE_FAMILY: run_put_family(&menu->families[slot], run); break;
    case DECLARE_ACTION: run_put_action(&menu->actions[slot], run); break;
    case DECLARE_SERVER: run_put_server(&menu->server, run); break;
    default: break;
    }
}

uint32_t endpoints_run_bytes(const endpoints_run *run) {
    uint64_t total = 0;
    for (uint8_t index = 0; index < run->count && index < ENDPOINTS_SPANS; index++) total += run->spans[index].bytes;
    return core_at_most_u32(total, UINT32_MAX);
}

uint32_t endpoints_run_start(const endpoints_run *run) {
    for (uint8_t index = 0; index < run->count && index < ENDPOINTS_SPANS; index++) {
        if (run->spans[index].bytes > 0) return run->spans[index].start;
    }
    return 0;
}

bool endpoints_run_inside(const endpoints_run *run, uint32_t used) {
    uint64_t end = (uint64_t)endpoints_run_start(run) + endpoints_run_bytes(run);
    return used <= ENDPOINTS_TEXT_MAX && end <= used;
}

core_str_t endpoints_text_of(const endpoints_texts *texts, endpoints_text span) {
    core_str_t none = {NULL, 0};
    if (span.bytes == 0 || texts->used > ENDPOINTS_TEXT_MAX || span.start > texts->used) return none;
    if (span.bytes > texts->used - span.start) return none;
    return (core_str_t){texts->bytes + span.start, span.bytes};
}
