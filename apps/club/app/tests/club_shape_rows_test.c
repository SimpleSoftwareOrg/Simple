#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_shape.h"
#include "apps/club/app/tests/club_shape_lock.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"

enum { ROWS_TOOLS = 3, ROWS_ACTIONS = 2, ROWS_SAY_BYTES = 512, ROWS_OWN_SYSTEM = 1, ROWS_OWN_SLOT = 2 };

static const char ROW_RULE[] = "declare rows are append-only";
static const char USED_RULE[] = "keep the row with an empty name";

static declare_tool g_tools[ROWS_TOOLS] = {{.name = "first"}, {.name = "second"}, {.name = "third"}};
static declare_action g_actions[ROWS_ACTIONS] = {{.family = "home", .name = "look", .tool = "first"},
                                                 {.family = "home", .name = "keep", .tool = "second"}};
static declare_state g_declared;
static ev_instance g_instance;
static ev_system g_system;
static const ev_system *g_systems[1];
static ev_application g_application;
static char g_lock[CLUB_SHAPE_BYTES];
static size_t g_lock_bytes;
static club_shape_report g_report;
static char g_said[ROWS_SAY_BYTES];

static const ev_application *rows(uint16_t tools, uint16_t actions) {
    g_declared.table = (declare_table){.tools = g_tools, .actions = g_actions, .tool_count = tools, .action_count = actions};
    g_declared.progress.own = (call_address){.system = ROWS_OWN_SYSTEM, .slot = ROWS_OWN_SLOT};
    g_instance = (ev_instance){.module = &declare_module, .state = &g_declared, .initial = &g_declared};
    g_system = (ev_system){.name = "home", .shared = &g_instance, .shared_count = 1};
    g_systems[0] = &g_system;
    g_application = (ev_application){.name = "rows", .systems = g_systems, .system_count = 1};
    return &g_application;
}

static void lock_now(void) {
    g_lock_bytes = club_shape_write(&g_application, g_lock, sizeof g_lock);
}

static club_shape_finding judged(void) {
    return club_shape_judge(&g_application, g_lock, g_lock_bytes, &g_report);
}

static bool said(const char *rule) {
    size_t bytes = club_shape_say(&g_report, g_said, sizeof g_said);
    bool fine = bytes > 0 && memcmp(g_said, "line ", sizeof "line " - 1u) == 0 && strstr(g_said, rule) != NULL;
    if (!fine) fprintf(stderr, "said: %.*s\n", (int)bytes, g_said);
    return fine;
}

static uint32_t declared_lines(const char *text, size_t bytes) {
    uint32_t count = 0;
    for (size_t index = 0; index + sizeof "declare " - 1u <= bytes; index++) {
        bool starts = index == 0 || text[index - 1u] == '\n';
        if (starts && memcmp(text + index, "declare ", sizeof "declare " - 1u) == 0) count++;
    }
    return count;
}

static uint32_t table_rows(const declare_table *table) {
    uint32_t server = table->server == NULL ? 0 : 1;
    return (uint32_t)table->tool_count + table->family_count + table->action_count + table->endpoint_count + server;
}

static void t_the_lock_holds_every_row_of_every_club_table(ctest_t *test) {
    core_str_t lock = club_shape_lock();
    uint32_t total = 0;
    for (uint16_t index = 0; index < CLUB_TABLES; index++) total += table_rows(club_tables[index]);
    CHECK(test, total > 0);
    CHECK_EQ_U64(test, declared_lines(lock.ptr, lock.len), total);
}

static void t_an_appended_row_is_only_stale(ctest_t *test) {
    rows(ROWS_TOOLS - 1u, ROWS_ACTIONS);
    lock_now();
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_SAME);
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_STALE);
}

static void t_a_row_inserted_before_others_is_unsafe(ctest_t *test) {
    rows(ROWS_TOOLS - 1u, ROWS_ACTIONS);
    g_declared.table.tools = &g_tools[1];
    lock_now();
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_UNSAFE);
    CHECK(test, said(ROW_RULE));
}

static void t_a_renamed_row_is_unsafe(ctest_t *test) {
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    lock_now();
    g_tools[1].name = "other";
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_UNSAFE);
    g_tools[1].name = "second";
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_SAME);
}

static void t_a_removed_row_is_used_up(ctest_t *test) {
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    lock_now();
    rows(ROWS_TOOLS, ROWS_ACTIONS - 1u);
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_USED_UP);
    CHECK(test, said(USED_RULE));
    rows(ROWS_TOOLS - 1u, ROWS_ACTIONS);
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_USED_UP);
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_SAME);
}

static void t_an_emptied_row_stays_empty(ctest_t *test) {
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    g_actions[1].name = "";
    lock_now();
    g_actions[1].name = "other";
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_USED_UP);
    CHECK(test, said(USED_RULE));
    g_actions[1].name = "";
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_SAME);
    rows(ROWS_TOOLS, ROWS_ACTIONS - 1u);
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_USED_UP);
    g_actions[1].name = "keep";
}

static void t_an_action_retired_in_place_is_only_stale(ctest_t *test) {
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    lock_now();
    g_actions[0].name = "";
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_STALE);
    lock_now();
    g_actions[0].name = "look";
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_USED_UP);
}

static void t_a_row_keeps_its_owner_address(ctest_t *test) {
    rows(ROWS_TOOLS, ROWS_ACTIONS);
    lock_now();
    g_declared.progress.own.slot = ROWS_OWN_SLOT + 1u;
    CHECK_EQ_U64(test, judged(), CLUB_SHAPE_USED_UP);
}

CTEST_SUITE("club_shape_rows", {"the_lock_holds_every_row_of_every_club_table", t_the_lock_holds_every_row_of_every_club_table},
            {"an_appended_row_is_only_stale", t_an_appended_row_is_only_stale},
            {"a_row_inserted_before_others_is_unsafe", t_a_row_inserted_before_others_is_unsafe},
            {"a_renamed_row_is_unsafe", t_a_renamed_row_is_unsafe},
            {"a_removed_row_is_used_up", t_a_removed_row_is_used_up},
            {"an_emptied_row_stays_empty", t_an_emptied_row_stays_empty},
            {"an_action_retired_in_place_is_only_stale", t_an_action_retired_in_place_is_only_stale},
            {"a_row_keeps_its_owner_address", t_a_row_keeps_its_owner_address})
