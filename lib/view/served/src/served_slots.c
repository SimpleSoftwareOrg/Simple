#include <stdbool.h>
#include <stdint.h>

#include "lib/view/served/served.h"

static bool same_text(const endpoints_state *table, endpoints_text span, core_str_t text) {
    core_str_t stored = {NULL, 0};
    if (text.len == 0u || !served_text(table, span, &stored)) return false;
    return stored.ptr == text.ptr && stored.len == text.len;
}

uint16_t served_tool_slot(const served_list *list, uint16_t toolset, uint16_t tool) {
    const mcp_server_t *server = list->server;
    core_str_t name = {NULL, 0};
    if (toolset >= server->n_toolsets || tool >= server->toolsets[toolset].n_tools) return SERVED_NO_SLOT;
    name = server->toolsets[toolset].tools[tool].name;
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        const endpoints_tool *row = &list->table->menu.tools[slot];
        if (row->accepted == 1u && same_text(list->table, row->name, name)) return slot;
    }
    return SERVED_NO_SLOT;
}

static uint16_t family_slot(const served_list *list, uint16_t place) {
    if (place >= list->server->n_families) return SERVED_NO_SLOT;
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) {
        const endpoints_family *family = &list->table->menu.families[slot];
        if (family->accepted == 1u && same_text(list->table, family->name, list->server->families[place].name)) return slot;
    }
    return SERVED_NO_SLOT;
}

static uint16_t action_slot(const served_list *list, served_pair places) {
    const mcp_family_t *family = &list->server->families[places.family];
    core_str_t name = {NULL, 0};
    if (places.action >= family->n_actions) return SERVED_NO_SLOT;
    name = family->actions[places.action].name;
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) {
        const endpoints_action *action = &list->table->menu.actions[slot];
        if (action->accepted == 1u && same_text(list->table, action->name, name)) return slot;
    }
    return SERVED_NO_SLOT;
}

served_pair served_slots_of(const served_list *list, served_pair places) {
    served_pair slots = {family_slot(list, places.family), SERVED_NO_SLOT};
    if (slots.family != SERVED_NO_SLOT) slots.action = action_slot(list, places);
    return slots;
}

static bool action_place(const served_list *list, const mcp_family_t *family, endpoints_text name, uint16_t *action) {
    for (uint16_t place = 0; place < family->n_actions && place < MCPWRAP_ACTIONS; place++) {
        if (same_text(list->table, name, family->actions[place].name)) {
            *action = place;
            return true;
        }
    }
    return false;
}

bool served_places_of(const served_list *list, served_pair slots, served_pair *places) {
    const mcp_server_t *server = list->server;
    const endpoints_menu *menu = &list->table->menu;
    if (slots.family >= ENDPOINTS_FAMILIES_MAX || slots.action >= ENDPOINTS_ACTIONS_MAX) return false;
    if (menu->families[slots.family].accepted != 1u || menu->actions[slots.action].accepted != 1u) return false;
    for (uint16_t place = 0; place < server->n_families && place < MCPWRAP_FAMILIES; place++) {
        if (same_text(list->table, menu->families[slots.family].name, server->families[place].name)) {
            places->family = place;
            return action_place(list, &server->families[place], menu->actions[slots.action].name, &places->action);
        }
    }
    return false;
}
