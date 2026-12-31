#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/served/tests/kit.h"

enum { NAMES = 8, ROWS = 24, SYSTEMS = 18, TOOL_SLOTS = 3, DAMAGE = 7, FAMILY_ROWS = 6 };

typedef struct model_input {
    const uint8_t *data;
    size_t size;
    size_t place;
} model_input;

static const char *const names[NAMES] = {"", "ash", "birch", "cedar", "elder", "fir", "hazel", "larch"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(model_input *input, uint8_t below) {
    uint8_t byte = input->place < input->size ? input->data[input->place] : 0;
    input->place++;
    return byte % below;
}

static void fill(model_input *input) {
    served_kit_reset();
    for (uint32_t row = 0; row < ROWS; row++) {
        kit_tool tool = {names[take(input, NAMES)], take(input, SYSTEMS), take(input, TOOL_SLOTS), take(input, ROWS)};
        kit_action action = {names[take(input, NAMES)], names[take(input, NAMES)], names[take(input, NAMES)]};
        kit_add_tool(tool);
        kit_add_action(action);
        kit_table()->menu.tools[row].accepted = take(input, 4) != 0u;
        kit_table()->menu.actions[row].accepted = take(input, 4) != 0u;
    }
    for (uint32_t row = 0; row < FAMILY_ROWS; row++) kit_add_family(names[take(input, NAMES)], take(input, 4));
}

static bool same_name(endpoints_text left, endpoints_text right) {
    const char *bytes = kit_table()->texts.bytes;
    return left.bytes > 0u && left.bytes == right.bytes && memcmp(bytes + left.start, bytes + right.start, left.bytes) == 0;
}

static bool tool_counts(const endpoints_tool *tool, uint32_t systems) {
    if (tool->accepted != 1u || tool->address.slot == 0u) return false;
    return tool->address.system >= 1u && tool->address.system <= CALL_SYSTEM_MAX && (systems >> tool->address.system) % 2u == 1u;
}

static uint32_t tool_row(endpoints_text name, uint32_t systems) {
    const endpoints_tool *tools = kit_table()->menu.tools;
    uint32_t row = 0;
    while (row < ROWS && !(tool_counts(&tools[row], systems) && same_name(tools[row].name, name))) row++;
    return row;
}

static bool family_there(endpoints_text name) {
    for (uint32_t row = 0; row < FAMILY_ROWS; row++) {
        if (same_name(kit_table()->menu.families[row].name, name)) return true;
    }
    return false;
}

static uint32_t tool_meant(uint32_t row, uint32_t systems) {
    const endpoints_action *action = &kit_table()->menu.actions[row];
    if (action->accepted != 1u || action->name.bytes == 0u || !family_there(action->family)) return ROWS;
    return tool_row(action->tool, systems);
}

static uint32_t listed(uint32_t systems, uint16_t known) {
    uint32_t total = 0;
    for (uint32_t row = 0; row < known && row < ROWS; row++) {
        uint32_t tool = tool_meant(row, systems);
        uint32_t users = 0;
        for (uint32_t other = 0; other < known && other < ROWS; other++) users += tool_meant(other, systems) == tool ? 1u : 0u;
        if (tool < ROWS && users == 1u) total++;
    }
    return total;
}

static void check_round_trip(uint16_t family, uint16_t known) {
    served_list list = kit_list();
    for (uint16_t action = 0; action < kit_server()->families[family].n_actions; action++) {
        served_pair back = {0, 0};
        served_pair slots = served_slots_of(&list, (served_pair){family, action});
        require(slots.action < known && slots.family < FAMILY_ROWS);
        require(served_places_of(&list, slots, &back) && back.family == family && back.action == action);
    }
}

static void check_list(uint32_t systems, uint16_t known) {
    const mcp_server_t *server = kit_server();
    size_t tools = 0;
    size_t actions = 0;
    for (size_t index = 0; index < server->n_toolsets; index++) tools += server->toolsets[index].n_tools;
    for (uint16_t family = 0; family < server->n_families; family++) {
        actions += server->families[family].n_actions;
        check_round_trip(family, known);
    }
    require(actions == listed(systems, known));
    require(tools <= actions);
}

static void damage(model_input *input) {
    unsigned char *bytes = (unsigned char *)&kit_table()->menu;
    for (uint32_t count = 0; count < DAMAGE; count++) {
        size_t high = take(input, UINT8_MAX);
        size_t place = (high * UINT8_MAX + take(input, UINT8_MAX)) % sizeof kit_table()->menu;
        bytes[place] = take(input, UINT8_MAX);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    model_input input = {data, size, 0};
    uint16_t known = take(&input, ROWS + 2);
    uint32_t systems = take(&input, 2) == 0u ? SERVED_EVERY_SYSTEM : (uint32_t)take(&input, UINT8_MAX) << 1u;
    fill(&input);
    require(served_kit_build(systems, known));
    check_list(systems, known);
    damage(&input);
    if (!served_kit_build(systems, known)) require(kit_server()->n_toolsets == 0u && kit_server()->n_families == 0u);
    return 0;
}
