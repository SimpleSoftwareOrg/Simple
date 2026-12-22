#include <string.h>

#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_rows_kit.h"

enum { ROWS_KIT_TABLES = 4, ROWS_KIT_ACTIONS = POSTING_EDITORIAL_TOOLS + POSTING_CHANNELS_TOOLS + POSTING_ASSIST_TOOLS };

static const char ROWS_KIT_PREFIX[] = "posting_";
static declare_action rows_kit_actions[ROWS_KIT_ACTIONS];

static uint16_t rows_kit_name_actions(const declare_table *table, uint16_t used) {
    size_t prefix = sizeof ROWS_KIT_PREFIX - 1u;
    for (uint16_t row = 0; row < table->tool_count && used < ROWS_KIT_ACTIONS; row++) {
        const char *tool = table->tools[row].name;
        if (strncmp(tool, ROWS_KIT_PREFIX, prefix) != 0) continue;
        rows_kit_actions[used] = (declare_action){.family = "posting", .name = tool + prefix, .summary = "Any.", .tool = tool};
        used++;
    }
    return used;
}

declare_problem posting_rows_kit_check(void) {
    declare_table actions = {.actions = rows_kit_actions};
    const declare_table *tables[ROWS_KIT_TABLES] = {&posting_editorial_tools_table, &posting_channels_tools_table,
                                                    &posting_assist_tools_table, &actions};
    declare_clash clash;
    for (uint16_t index = 0; index + 1u < ROWS_KIT_TABLES; index++) {
        actions.action_count = rows_kit_name_actions(tables[index], actions.action_count);
    }
    return declare_tables_check(tables, ROWS_KIT_TABLES, &clash);
}
