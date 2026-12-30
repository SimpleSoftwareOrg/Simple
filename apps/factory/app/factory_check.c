#include <stddef.h>

#include "apps/factory/app/factory_app.h"
#include "lib/base/core/buf.h"
#include "systems/factory_front/system/factory_front_table.h"
#include "systems/factory_work/run/run_tools/run_tools.h"
#include "systems/factory_work/task/task_ask/task_ask.h"

static const declare_table *const table_rows[] = {
#include "apps/factory/app/factory_work_tables.h"
#include "apps/factory/app/factory_front_tables.h"
};

const factory_table_list factory_tables = {.tables = table_rows, .count = sizeof table_rows / sizeof table_rows[0]};

static bool tool_declared(const factory_table_list *list, const char *name) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint16_t table_index = 0; table_index < list->count; table_index++) {
        for (uint16_t row = 0; row < list->tables[table_index]->tool_count; row++) {
            if (core_str_eq(core_str_from_cstr(list->tables[table_index]->tools[row].name), wanted)) return true;
        }
    }
    return false;
}

static const char *unrun_name(const factory_table_list *list, const declare_clash *clash) {
    const declare_table *table = list->tables[clash->first_table];
    if (clash->first_row < table->action_count && !tool_declared(list, table->actions[clash->first_row].tool)) {
        return table->actions[clash->first_row].tool;
    }
    return table->tools[clash->first_row].name;
}

static void say_tool(core_buf_t *line, const char *name, const char *rest) {
    core_buf_put_str(line, core_str_from_cstr("tool "));
    core_buf_put_str(line, core_str_from_cstr(name));
    core_buf_put_str(line, core_str_from_cstr(rest));
}

static void say_problem(core_buf_t *line, const factory_table_list *list, declare_problem problem,
                        const declare_clash *clash) {
    if (problem == DECLARE_E_SHARED) {
        say_tool(line, list->tables[clash->first_table]->tools[clash->first_row].name, " is declared twice");
    } else if (problem == DECLARE_E_UNRUN) {
        say_tool(line, unrun_name(list, clash), " does not run from exactly one action");
    } else if (problem == DECLARE_E_COUNT) {
        core_buf_put_str(line, core_str_from_cstr("the tool tables are too many or too large"));
    } else {
        core_buf_put_str(line, core_str_from_cstr("a tool table is not well formed"));
    }
}

bool factory_check(void *context, char *problem, uint32_t capacity) {
    const factory_table_list *list = context == NULL ? &factory_tables : context;
    declare_clash clash = {0};
    core_buf_t line;
    declare_problem found = declare_tables_check(list->tables, list->count, &clash);
    if (found == DECLARE_FINE) return true;
    if (core_buf_init(&line, problem, capacity)) say_problem(&line, list, found, &clash);
    return false;
}
