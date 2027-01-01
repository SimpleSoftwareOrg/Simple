#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_house.h"
#include "apps/club/app/club_inbox.h"
#include "apps/club/app/club_posting.h"
#include "apps/club/app/club_screens.h"
#include "apps/club/app/club_trade.h"
#include "apps/club/app/tests/club_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/view/declare/declare.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_tools.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/system/venue_system.h"

enum { LIST_BYTES_OF_ANY_PROGRAM = 131072, LIST_ROOM_LEAST = 2000 };

static void same_table(ctest_t *test, const declare_table *list, const declare_table *initial) {
    CHECK(test, list->tools == initial->tools);
    CHECK(test, list->families == initial->families);
    CHECK(test, list->actions == initial->actions);
    CHECK(test, list->server == initial->server);
    CHECK(test, list->endpoints == initial->endpoints);
    CHECK_EQ_U64(test, list->tool_count, initial->tool_count);
    CHECK_EQ_U64(test, list->family_count, initial->family_count);
    CHECK_EQ_U64(test, list->action_count, initial->action_count);
    CHECK_EQ_U64(test, list->endpoint_count, initial->endpoint_count);
}

static void t_every_tool_is_declared_once_and_run_by_one_action(ctest_t *test) {
    declare_clash clash = {0};
    CHECK_EQ_U64(test, declare_tables_check(club_tables, CLUB_TABLES, &clash), DECLARE_FINE);
    CHECK_EQ_U64(test, calendar_table.tool_count + people_table.tool_count + reservations_tool_table.tool_count +
                           staff_tool_table.tool_count + feedback_table.tool_count, 39);
    CHECK_EQ_U64(test, money_table.tool_count + pos_table.tool_count + bank_table.tool_count + invoices_table.tool_count +
                           books_table.tool_count, 72);
    CHECK_EQ_U64(test, sync_table.tool_count, 2);
    CHECK_EQ_U64(test, mix_table.tool_count, 12);
    CHECK_EQ_U64(test, recipes_table.tool_count, 7);
    CHECK_EQ_U64(test, supply_table.tool_count, 9);
    CHECK_EQ_U64(test, posting_editorial_tools_table.tool_count, 24);
    CHECK_EQ_U64(test, posting_channels_tools_table.tool_count, 5);
    CHECK_EQ_U64(test, posting_assist_tools_table.tool_count, 13);
    CHECK_EQ_U64(test, mail_inbox_table.tool_count, 19);
    CHECK_EQ_U64(test, sources_submit_table.tool_count, 6);
    CHECK_EQ_U64(test, front_table.tool_count, 2);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

static void t_the_table_list_is_every_declare_rows_table(ctest_t *test) {
    club_rows rows[CLUB_TABLES + 2];
    uint16_t count = club_rows_find(rows, CLUB_TABLES + 2);
    CHECK_EQ_U64(test, count, CLUB_TABLES);
    for (uint16_t index = 0; index < count && index < CLUB_TABLES; index++) {
        CHECK(test, rows[index].state != NULL);
        if (rows[index].state != NULL) same_table(test, club_tables[index], &rows[index].state->table);
    }
}

static void t_only_front_declares_families_and_actions(ctest_t *test) {
    club_rows rows[CLUB_TABLES + 2];
    uint16_t count = club_rows_find(rows, CLUB_TABLES + 2);
    CHECK_EQ_U64(test, count, CLUB_TABLES);
    for (uint16_t index = 0; index < count && index < CLUB_TABLES; index++) {
        const declare_table *held = &rows[index].state->table;
        bool front = rows[index].system == CLUB_FRONT;
        CHECK_EQ_U64(test, held->action_count, front ? FRONT_ACTIONS : 0u);
        CHECK_EQ_U64(test, held->family_count, front ? FRONT_FAMILIES : 0u);
        CHECK(test, front || (held->actions == NULL && held->families == NULL));
    }
}

static const declare_table *const listed_tables[CLUB_TABLES] = {
    &calendar_table, &people_table, &reservations_tool_table, &staff_tool_table, &feedback_table, &money_table,
    &pos_table,      &bank_table,   &invoices_table,          &books_table,      &sync_table,     &front_table,
    &mix_table,      &recipes_table, &supply_table, &knowhow_table, &cases_table,
    &posting_editorial_tools_table, &posting_channels_tools_table, &posting_assist_tools_table,
    &mail_inbox_table, &sources_submit_table, &screens_table};

static void t_the_list_names_each_systems_tables_in_system_order(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_TABLES; index++) CHECK(test, club_tables[index] == listed_tables[index]);
}

static const uint16_t rows_system[CLUB_TABLES] = {CLUB_VENUE, CLUB_VENUE, CLUB_VENUE, CLUB_VENUE, CLUB_VENUE, CLUB_MONEY,
                                                  CLUB_MONEY, CLUB_MONEY, CLUB_MONEY, CLUB_MONEY, CLUB_OUTSIDE, CLUB_FRONT,
                                                  CLUB_TRADE, CLUB_TRADE, CLUB_TRADE, CLUB_HOUSE, CLUB_HOUSE,
                                                  CLUB_POSTING, CLUB_POSTING, CLUB_POSTING,
                                                  CLUB_INBOX, CLUB_INBOX, CLUB_SCREENS};
static const uint16_t rows_slot[CLUB_TABLES] = {1, 2, 3, 4, 5, 1, 2, 3, 4, 5, OUTSIDE_SYNC_SLOT, 1, TRADE_MIX_SLOT,
                                                TRADE_RECIPES_SLOT, TRADE_SUPPLY_SLOT, HOUSE_KNOWHOW_SLOT, HOUSE_CASES_SLOT,
                                                POSTING_EDITORIAL_SLOT, POSTING_CHANNELS_SLOT, POSTING_ASSIST_SLOT,
                                                INBOX_MAIL_SLOT, INBOX_SOURCES_SLOT, SCREENS_BOOK_SLOT};

enum { FRONT_ROWS_INDEX = 11 };

static void t_the_declare_rows_name_their_systems_by_number(ctest_t *test) {
    club_rows rows[CLUB_TABLES + 2];
    uint16_t count = club_rows_find(rows, CLUB_TABLES + 2);
    CHECK_EQ_U64(test, count, CLUB_TABLES);
    for (uint16_t index = 0; index < count && index < CLUB_TABLES; index++) {
        CHECK_EQ_U64(test, rows[index].system, rows_system[index]);
        CHECK_EQ_U64(test, rows[index].state->progress.own.system, rows_system[index] + 1u);
        CHECK_EQ_U64(test, rows[index].state->progress.own.slot, rows_slot[index]);
    }
    CHECK_EQ_U64(test, MONEY_SYSTEM_NUMBER, CLUB_MONEY + 1u);
    CHECK_EQ_U64(test, OUTSIDE_SYSTEM_NUMBER, CLUB_OUTSIDE + 1u);
    CHECK_EQ_U64(test, VENUE_SYSTEM_NUMBER, CLUB_VENUE + 1u);
    CHECK_EQ_U64(test, TRADE_SYSTEM_NUMBER, CLUB_TRADE + 1u);
    CHECK_EQ_U64(test, HOUSE_SYSTEM_NUMBER, CLUB_HOUSE + 1u);
    CHECK_EQ_U64(test, POSTING_SYSTEM_NUMBER, CLUB_POSTING + 1u);
    CHECK_EQ_U64(test, INBOX_SYSTEM_NUMBER, CLUB_INBOX + 1u);
}

static const ev_instance *instance_of(const ev_system *system, const ev_module *module) {
    for (uint16_t part = 0; part < system->subsystem_count; part++) {
        for (uint16_t slot = 0; slot < system->subsystems[part].instance_count; slot++) {
            if (system->subsystems[part].instances[slot].module == module) return &system->subsystems[part].instances[slot];
        }
    }
    return NULL;
}

static void t_fronts_three_addresses_name_system_4(ctest_t *test) {
    const ev_system *front = club_application.systems[CLUB_FRONT];
    const ev_instance *endpoints = instance_of(front, &endpoints_module);
    const ev_instance *outcall = instance_of(front, &outcall_module);
    club_rows rows[CLUB_TABLES + 2];
    CHECK_EQ_U64(test, club_rows_find(rows, CLUB_TABLES + 2), CLUB_TABLES);
    CHECK_EQ_U64(test, CLUB_FRONT + 1u, 4);
    CHECK(test, endpoints != NULL && outcall != NULL);
    if (endpoints == NULL || outcall == NULL) return;
    CHECK_EQ_U64(test, ((const endpoints_state *)endpoints->initial)->own.system, 4);
    CHECK_EQ_U64(test, rows[FRONT_ROWS_INDEX].state->progress.own.system, 4);
    CHECK_EQ_U64(test, ((const outcall_state *)outcall->initial)->blobs.system, 4);
}

static void t_the_check_passes_the_club_tables(ctest_t *test) {
    char problem[64] = "untouched";
    CHECK(test, club_check(NULL, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "untouched");
}

static void t_a_tool_in_two_tables_stops_the_check(ctest_t *test) {
    const declare_table *twice[4] = {&people_table, &people_table, &reservations_tool_table, &front_table};
    club_list list = {.tables = twice, .count = 4};
    char problem[64];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool list_people is declared twice");
}

static void t_a_tool_no_action_runs_stops_the_check(ctest_t *test) {
    const declare_table *without_front[2] = {&people_table, &reservations_tool_table};
    club_list list = {.tables = without_front, .count = 2};
    char problem[96];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_an_action_naming_no_tool_stops_the_check(ctest_t *test) {
    const declare_table *without_people[2] = {&reservations_tool_table, &front_table};
    club_list list = {.tables = without_people, .count = 2};
    char problem[96];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_a_problem_longer_than_its_room_stays_inside_it(ctest_t *test) {
    const declare_table *twice[4] = {&people_table, &people_table, &reservations_tool_table, &front_table};
    club_list list = {.tables = twice, .count = 4};
    char problem[8] = "x";
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strlen(problem) < sizeof problem);
    CHECK_EQ_U64(test, strncmp(problem, "tool ", strlen(problem)), 0);
}

static void t_a_list_without_a_money_table_stops_the_check(ctest_t *test) {
    const declare_table *without_money[CLUB_TABLES - 1];
    club_list list = {.tables = without_money, .count = CLUB_TABLES - 1};
    char problem[96];
    for (uint16_t index = 0; index < CLUB_TABLES - 1; index++) without_money[index] = club_tables[index < 5 ? index : index + 1];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_a_list_without_the_sync_table_stops_the_check(ctest_t *test) {
    const declare_table *without_sync[CLUB_TABLES - 1];
    club_list list = {.tables = without_sync, .count = CLUB_TABLES - 1};
    char problem[96];
    for (uint16_t index = 0; index < CLUB_TABLES - 1; index++) without_sync[index] = club_tables[index < 10 ? index : index + 1];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static uint16_t club_tools(void) {
    uint32_t tools = 0;
    for (uint16_t index = 0; index < CLUB_TABLES; index++) tools += club_tables[index]->tool_count;
    return tools & UINT16_MAX;
}

static const club_list *padded(uint16_t tools) {
    static declare_tool more_tools[ENDPOINTS_TOOLS_MAX];
    static declare_action more_actions[ENDPOINTS_TOOLS_MAX];
    static char names[ENDPOINTS_TOOLS_MAX][16];
    static declare_table more;
    static const declare_table *tables[CLUB_TABLES + 1];
    static const club_list list = {.tables = tables, .count = CLUB_TABLES + 1};
    uint16_t added = (tools - club_tools()) & UINT16_MAX;
    for (uint16_t index = 0; index < added; index++) {
        (void)snprintf(names[index], sizeof names[index], "more_%03u", (unsigned)index);
        more_tools[index] = (declare_tool){.name = names[index], .title = "More", .description = "More.", .schema = "{\"type\":\"object\"}"};
        more_actions[index] = (declare_action){.family = "more", .name = names[index], .summary = "More.", .tool = names[index]};
    }
    more = (declare_table){.tools = more_tools, .tool_count = added, .actions = more_actions, .action_count = added};
    for (uint16_t index = 0; index < CLUB_TABLES; index++) tables[index] = club_tables[index];
    tables[CLUB_TABLES] = &more;
    return &list;
}

static void t_the_club_takes_320_tools_and_names_the_limit_at_321(ctest_t *test) {
    static club_list list;
    char problem[128] = "untouched";
    list = *padded(320);
    CHECK(test, club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "untouched");
    list = *padded(321);
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the tool tables do not fit: tools 321 of 320, actions 321 of 320, families 23 of 32, tables 24 of 80");
}

static void t_the_start_line_counts_the_declared_rows(ctest_t *test) {
    static const char start[] = "tools 250 of 320, actions 250 of 320, families 23 of 32, list bytes ";
    char text[128] = "";
    club_counts(NULL, text, sizeof text);
    CHECK_EQ_MEM(test, text, sizeof start - 1u, start, sizeof start - 1u);
    CHECK(test, strstr(text, " of 196608") != NULL);
    CHECK_EQ_U64(test, club_tools(), 250);
}

enum { EXTRA_FAMILIES = 10 };

static void t_the_33rd_family_stops_the_check(ctest_t *test) {
    static declare_family extra[EXTRA_FAMILIES];
    static char names[EXTRA_FAMILIES][8];
    static declare_table more = {.families = extra, .family_count = EXTRA_FAMILIES - 1};
    static const declare_table *tables[CLUB_TABLES + 1];
    club_list list = {.tables = tables, .count = CLUB_TABLES + 1};
    char problem[128] = "untouched";
    for (uint16_t index = 0; index < EXTRA_FAMILIES; index++) {
        (void)snprintf(names[index], sizeof names[index], "more_%u", (unsigned)index);
        extra[index] = (declare_family){.name = names[index], .title = "More", .summary = "More."};
    }
    for (uint16_t index = 0; index < CLUB_TABLES; index++) tables[index] = club_tables[index];
    tables[CLUB_TABLES] = &more;
    CHECK(test, club_check(&list, problem, sizeof problem));
    more.family_count = EXTRA_FAMILIES;
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the tool tables do not fit: tools 250 of 320, actions 250 of 320, families 33 of 32, tables 24 of 80");
}

static void t_a_table_of_161_tools_stops_the_check(ctest_t *test) {
    static declare_tool many[DECLARE_TABLE_TOOLS_MAX + 1];
    static const declare_table big = {.tools = many, .tool_count = DECLARE_TABLE_TOOLS_MAX + 1};
    static const declare_table *const tables[1] = {&big};
    club_list list = {.tables = tables, .count = 1};
    char problem[64] = "untouched";
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "one table has 161 tools, the most is 160");
}

static void t_no_tables_stop_the_check_as_a_count(ctest_t *test) {
    club_list list = {.tables = club_tables, .count = 0};
    char problem[128];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the tool tables do not fit: tools 0 of 320, actions 0 of 320, families 0 of 32, tables 0 of 80");
}

static bool takes_away(const char *action) {
    static const char *const verbs[] = {"erase", "delete", "remove"};
    for (size_t verb = 0; verb < sizeof verbs / sizeof verbs[0]; verb++) {
        size_t length = strlen(verbs[verb]);
        if (strncmp(action, verbs[verb], length) == 0 && (action[length] == 0 || action[length] == '_')) return true;
    }
    return false;
}

static const declare_tool *declared_tool(const char *name) {
    for (uint16_t table = 0; table < CLUB_TABLES; table++) {
        for (uint16_t row = 0; row < club_tables[table]->tool_count; row++) {
            if (strcmp(club_tables[table]->tools[row].name, name) == 0) return &club_tables[table]->tools[row];
        }
    }
    return NULL;
}

static void t_an_action_that_takes_away_is_marked_destructive(ctest_t *test) {
    uint32_t asked = 0;
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        if (!takes_away(front_table.actions[row].name)) continue;
        const declare_tool *tool = declared_tool(front_table.actions[row].tool);
        bool marked = tool != NULL && (tool->annotations & DECLARE_DESTRUCTIVE) != 0;
        if (!marked) printf("not marked destructive: %s\n", front_table.actions[row].tool);
        CHECK(test, marked);
        asked++;
    }
    CHECK(test, asked > 0);
}

static void t_the_tool_list_keeps_room_for_the_next_tools(ctest_t *test) {
    char problem[192] = "";
    uint32_t used = declare_tables_list_bytes(club_tables, CLUB_TABLES);
    uint32_t left = used < LIST_BYTES_OF_ANY_PROGRAM ? LIST_BYTES_OF_ANY_PROGRAM - used : 0;
    if (left < LIST_ROOM_LEAST) {
        (void)snprintf(problem, sizeof problem, "tool list nearly full: %u bytes left, keep %u; shorten schemas and summaries, "
                       "an older program takes no more than %u in all", (unsigned)left, (unsigned)LIST_ROOM_LEAST,
                       (unsigned)LIST_BYTES_OF_ANY_PROGRAM);
        (void)fprintf(stderr, "club_tables: %s\n", problem);
    }
    CHECK_EQ_STR(test, problem, "");
}

static void t_no_schema_repeats_the_end_that_front_writes_for_the_family(ctest_t *test) {
    static const char end[] = "\"additionalProperties\":false}";
    for (uint16_t table = 0; table < CLUB_TABLES; table++) {
        for (uint16_t row = 0; row < club_tables[table]->tool_count; row++) {
            const declare_tool *tool = &club_tables[table]->tools[row];
            size_t length = strlen(tool->schema);
            bool repeats = length >= sizeof end - 1 && strcmp(tool->schema + length - (sizeof end - 1), end) == 0;
            CHECK_EQ_STR(test, repeats ? tool->name : "", "");
        }
    }
}

static bool service_table_ok(const char *const *list, uint8_t count) {
    if (count > 0u && list == NULL) return false;
    for (uint8_t index = 0; index < count; index++) {
        const char *tool = list[index];
        if (tool == NULL || tool[0] == '\0' || declared_tool(tool) == NULL) return false;
        for (uint8_t prev = 0; prev < index; prev++) {
            if (strcmp(list[prev], tool) == 0) return false;
        }
    }
    return true;
}

static void t_the_service_tables_name_existing_unique_tools(ctest_t *test) {
    static const char *const missing[] = {"no_such_tool"};
    static const char *const twice[] = {"list_people", "list_people"};
    CHECK(test, service_table_ok(front_server.service_tools, front_server.service_tool_count));
    CHECK(test, service_table_ok(front_server.desk_tools, front_server.desk_tool_count));
    CHECK(test, service_table_ok(front_server.inbox_tools, front_server.inbox_tool_count));
    CHECK(test, service_table_ok(front_server.audited_refusal_tools, front_server.audited_refusal_tool_count));
    CHECK(test, !service_table_ok(NULL, 1));
    CHECK(test, !service_table_ok(missing, 1));
    CHECK(test, !service_table_ok(twice, 2));
}

CTEST_SUITE("club_tables",
            {"every_tool_is_declared_once_and_run_by_one_action", t_every_tool_is_declared_once_and_run_by_one_action},
            {"the_service_tables_name_existing_unique_tools", t_the_service_tables_name_existing_unique_tools},
            {"the_table_list_is_every_declare_rows_table", t_the_table_list_is_every_declare_rows_table},
            {"only_front_declares_families_and_actions", t_only_front_declares_families_and_actions},
            {"the_list_names_each_systems_tables_in_system_order", t_the_list_names_each_systems_tables_in_system_order},
            {"the_declare_rows_name_their_systems_by_number", t_the_declare_rows_name_their_systems_by_number},
            {"fronts_three_addresses_name_system_4", t_fronts_three_addresses_name_system_4},
            {"the_check_passes_the_club_tables", t_the_check_passes_the_club_tables},
            {"a_tool_in_two_tables_stops_the_check", t_a_tool_in_two_tables_stops_the_check},
            {"a_tool_no_action_runs_stops_the_check", t_a_tool_no_action_runs_stops_the_check},
            {"an_action_naming_no_tool_stops_the_check", t_an_action_naming_no_tool_stops_the_check},
            {"a_problem_longer_than_its_room_stays_inside_it", t_a_problem_longer_than_its_room_stays_inside_it},
            {"a_list_without_a_money_table_stops_the_check", t_a_list_without_a_money_table_stops_the_check},
            {"a_list_without_the_sync_table_stops_the_check", t_a_list_without_the_sync_table_stops_the_check},
            {"the_start_line_counts_the_declared_rows", t_the_start_line_counts_the_declared_rows},
            {"the_33rd_family_stops_the_check", t_the_33rd_family_stops_the_check},
            {"a_table_of_161_tools_stops_the_check", t_a_table_of_161_tools_stops_the_check},
            {"the_club_takes_320_tools_and_names_the_limit_at_321", t_the_club_takes_320_tools_and_names_the_limit_at_321},
            {"an_action_that_takes_away_is_marked_destructive", t_an_action_that_takes_away_is_marked_destructive},
            {"the_tool_list_keeps_room_for_the_next_tools", t_the_tool_list_keeps_room_for_the_next_tools},
            {"no_schema_repeats_the_end_that_front_writes_for_the_family", t_no_schema_repeats_the_end_that_front_writes_for_the_family},
            {"no_tables_stop_the_check_as_a_count", t_no_tables_stop_the_check_as_a_count})
