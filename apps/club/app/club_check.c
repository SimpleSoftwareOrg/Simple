#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_house.h"
#include "apps/club/app/club_inbox.h"
#include "apps/club/app/club_posting.h"
#include "apps/club/app/club_screens.h"
#include "apps/club/app/club_trade.h"
#include "lib/base/core/buf.h"
#include "systems/front/system/front_table.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_tools.h"
#include "systems/venue/staff/catalog/staff_tools.h"

const declare_table *const club_tables[CLUB_TABLES] = {
    &calendar_table, &people_table, &reservations_tool_table, &staff_tool_table, &feedback_table, &money_table,
    &pos_table,      &bank_table,   &invoices_table,          &books_table,      &sync_table,     &front_table,
#include "apps/club/app/club_trade_tables.h"
#include "apps/club/app/club_house_tables.h"
    &posting_editorial_tools_table,
    &posting_channels_tools_table,
    &posting_assist_tools_table,
    &mail_inbox_table,
    &sources_submit_table,
    &screens_table,
};

static const club_list club_everything = {.tables = club_tables, .count = CLUB_TABLES};

static bool tool_declared(const club_list *list, const char *name) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint16_t table = 0; table < list->count; table++) {
        for (uint16_t row = 0; row < list->tables[table]->tool_count; row++) {
            if (core_str_eq(core_str_from_cstr(list->tables[table]->tools[row].name), wanted)) return true;
        }
    }
    return false;
}

static const char *unrun_name(const club_list *list, const declare_clash *clash) {
    const declare_table *table = list->tables[clash->first_table];
    if (clash->first_row < table->action_count && !tool_declared(list, table->actions[clash->first_row].tool)) {
        return table->actions[clash->first_row].tool;
    }
    return table->tools[clash->first_row].name;
}

static void say_used(core_buf_t *line, const char *name, uint32_t used, uint32_t most) {
    core_buf_put_str(line, core_str_from_cstr(name));
    core_buf_put_u64(line, used);
    core_buf_put_str(line, core_str_from_cstr(" of "));
    core_buf_put_u64(line, most);
}

static void say_rows(core_buf_t *line, const club_list *list) {
    uint32_t tools = 0;
    uint32_t actions = 0;
    uint32_t families = 0;
    for (uint16_t table = 0; list->tables != NULL && table < list->count; table++) {
        if (list->tables[table] == NULL) continue;
        tools += list->tables[table]->tool_count;
        actions += list->tables[table]->action_count;
        families += list->tables[table]->family_count;
    }
    say_used(line, "tools ", tools, ENDPOINTS_TOOLS_MAX);
    say_used(line, ", actions ", actions, ENDPOINTS_ACTIONS_MAX);
    say_used(line, ", families ", families, ENDPOINTS_FAMILIES_MAX);
}

void club_counts(void *context, char *text, uint32_t capacity) {
    const club_list *list = context == NULL ? &club_everything : context;
    core_buf_t line;
    if (!core_buf_init(&line, text, capacity)) return;
    say_rows(&line, list);
    say_used(&line, ", list bytes ", declare_tables_list_bytes(list->tables, list->count), ENDPOINTS_LIST_MAX);
}

static void say_count(core_buf_t *line, const club_list *list) {
    core_buf_put_str(line, core_str_from_cstr("the tool tables do not fit: "));
    say_rows(line, list);
    say_used(line, ", tables ", list->count, DECLARE_TABLES_MAX);
}

static void say_tool(core_buf_t *line, const char *name, const char *rest) {
    core_buf_put_str(line, core_str_from_cstr("tool "));
    core_buf_put_str(line, core_str_from_cstr(name));
    core_buf_put_str(line, core_str_from_cstr(rest));
}

static bool table_too_large(const club_list *list, const declare_clash *clash) {
    if (list->tables == NULL || clash->first_table >= list->count || list->tables[clash->first_table] == NULL) return false;
    return list->tables[clash->first_table]->tool_count > DECLARE_TABLE_TOOLS_MAX;
}

static void say_table(core_buf_t *line, const declare_table *table) {
    core_buf_put_str(line, core_str_from_cstr("one table has "));
    core_buf_put_u64(line, table->tool_count);
    core_buf_put_str(line, core_str_from_cstr(" tools, the most is "));
    core_buf_put_u64(line, DECLARE_TABLE_TOOLS_MAX);
}

static void say_problem(core_buf_t *line, const club_list *list, declare_problem problem, const declare_clash *clash) {
    if (problem == DECLARE_E_SHARED) {
        say_tool(line, list->tables[clash->first_table]->tools[clash->first_row].name, " is declared twice");
    } else if (problem == DECLARE_E_UNRUN) {
        say_tool(line, unrun_name(list, clash), " does not run from exactly one action");
    } else if (problem == DECLARE_E_COUNT && table_too_large(list, clash)) {
        say_table(line, list->tables[clash->first_table]);
    } else if (problem == DECLARE_E_COUNT) {
        say_count(line, list);
    } else if (problem == DECLARE_E_LIST) {
        say_used(line, "the tool list is too large: bytes ", declare_tables_list_bytes(list->tables, list->count), ENDPOINTS_LIST_MAX);
    } else {
        core_buf_put_str(line, core_str_from_cstr("a tool table is not well formed"));
    }
}

bool club_check(void *context, char *problem, uint32_t capacity) {
    const club_list *list = context == NULL ? &club_everything : context;
    declare_clash clash = {0};
    core_buf_t line;
    declare_problem found = declare_tables_check(list->tables, list->count, &clash);
    if (found == DECLARE_FINE) return true;
    if (core_buf_init(&line, problem, capacity)) say_problem(&line, list, found, &clash);
    return false;
}
