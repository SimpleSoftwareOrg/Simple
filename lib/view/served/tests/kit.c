#include "lib/sim/testfit/testfit.h"
#include "lib/view/served/tests/kit.h"

#include <string.h>

static endpoints_state table;
static mcpwrap_server built;

static endpoints_text put(const char *text) {
    endpoints_text span = {table.texts.used, testfit_u32(strlen(text))};
    if (table.texts.used + span.bytes > ENDPOINTS_TEXT_MAX) return (endpoints_text){0, 0};
    memcpy(table.texts.bytes + span.start, text, span.bytes);
    table.texts.used += span.bytes;
    return span;
}

endpoints_state *kit_table(void) {
    return &table;
}

void served_kit_reset(void) {
    memset(&table, 0, sizeof table);
    table.menu.server.name = put("invented");
    table.menu.server.version = put("1");
    table.menu.server.instructions = put("Invented.");
}

void kit_add_tool(kit_tool row) {
    endpoints_tool *tool = &table.menu.tools[table.menu.tool_count];
    tool->name = put(row.name);
    tool->title = put("Title");
    tool->description = put("Invented tool.");
    tool->schema = put("{}");
    tool->address = (call_address){row.system, row.slot};
    tool->row = row.row;
    tool->accepted = 1;
    table.menu.tool_count++;
}

void kit_add_family(const char *name, uint16_t order) {
    endpoints_family *family = &table.menu.families[table.menu.family_count];
    family->name = put(name);
    family->title = put("Title");
    family->summary = put("Invented family.");
    family->order = order;
    family->accepted = 1;
    table.menu.family_count++;
}

void kit_add_action(kit_action row) {
    endpoints_action *action = &table.menu.actions[table.menu.action_count];
    action->family = put(row.family);
    action->name = put(row.name);
    action->summary = put("Invented action.");
    action->tool = put(row.tool);
    action->accepted = 1;
    table.menu.action_count++;
}

void kit_shop(void) {
    served_kit_reset();
    kit_add_tool((kit_tool){"lamp_light", 3, 1, 0});
    kit_add_tool((kit_tool){"bell_ring", 2, 1, 1});
    kit_add_tool((kit_tool){"bell_hang", 2, 1, 0});
    kit_add_tool((kit_tool){"door_open", 2, 2, 0});
    kit_add_family("lamps", 2);
    kit_add_family("bells", 1);
    kit_add_family("doors", 1);
    kit_add_action((kit_action){"bells", "ring", "bell_ring"});
    kit_add_action((kit_action){"lamps", "light", "lamp_light"});
    kit_add_action((kit_action){"bells", "hang", "bell_hang"});
    kit_add_action((kit_action){"doors", "open", "door_open"});
}

bool served_kit_build(uint32_t systems, uint16_t actions) {
    return served_build(&built, &table, systems, actions);
}

const mcp_server_t *kit_server(void) {
    return &built.server;
}

served_list kit_list(void) {
    return (served_list){&table, &built.server};
}
