#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/factory_front/system/factory_front_table.h"
#include "systems/factory_work/task/task_ask/task_ask.h"

static void t_check_passes_default_tables(ctest_t *test) {
    char problem[64] = "untouched";
    CHECK(test, factory_check(NULL, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "untouched");
}

static void t_check_refuses_duplicate_tool(ctest_t *test) {
    const declare_table *twice[3] = {&task_ask_table, &task_ask_table, &factory_front_table};
    factory_table_list list = {.tables = twice, .count = 3};
    char problem[64] = {0};
    CHECK(test, !factory_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool factory_status is declared twice");
}

static void t_check_refuses_tool_without_action(ctest_t *test) {
    const declare_table *alone[1] = {&task_ask_table};
    factory_table_list list = {.tables = alone, .count = 1};
    char problem[64] = {0};
    CHECK(test, !factory_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool factory_status does not run from exactly one action");
}

static void t_check_refuses_action_without_tool(ctest_t *test) {
    const declare_action orphan_action = {
        .family = "factory",
        .name = "orphan",
        .summary = "Orphan action.",
        .tool = "factory_orphan",
    };
    const declare_table table = {
        .families = factory_front_families,
        .actions = &orphan_action,
        .tools = task_ask_table.tools,
        .family_count = FACTORY_FRONT_FAMILIES,
        .action_count = 1,
        .tool_count = task_ask_table.tool_count,
    };
    const declare_table *tables[1] = {&table};
    factory_table_list list = {.tables = tables, .count = 1};
    char problem[64] = {0};
    CHECK(test, !factory_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool factory_orphan does not run from exactly one action");
}

static void t_check_refuses_empty_table_list(ctest_t *test) {
    factory_table_list list = {.tables = factory_tables.tables, .count = 0};
    char problem[64] = {0};
    CHECK(test, !factory_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the tool tables are too many or too large");
}

static void t_check_refuses_malformed_table(ctest_t *test) {
    const declare_tool bad_tool = {
        .name = "bad",
        .title = "Bad",
        .description = "Bad",
        .schema = "{}",
        .annotations = DECLARE_READ_ONLY,
        .reserved = {1},
    };
    const declare_table bad_table = {.tools = &bad_tool, .tool_count = 1};
    const declare_table *tables[1] = {&bad_table};
    factory_table_list list = {.tables = tables, .count = 1};
    char problem[64] = {0};
    CHECK(test, !factory_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "a tool table is not well formed");
}

static void t_check_truncates_problem_to_capacity(ctest_t *test) {
    const declare_table *twice[3] = {&task_ask_table, &task_ask_table, &factory_front_table};
    factory_table_list list = {.tables = twice, .count = 3};
    char problem[8] = "x";
    CHECK(test, !factory_check(&list, problem, sizeof problem));
    CHECK(test, strlen(problem) < sizeof problem);
    CHECK_EQ_U64(test, strncmp(problem, "tool ", strlen(problem)), 0);
}

CTEST_SUITE("factory_check",
            {"check_passes_default_tables", t_check_passes_default_tables},
            {"check_refuses_duplicate_tool", t_check_refuses_duplicate_tool},
            {"check_refuses_tool_without_action", t_check_refuses_tool_without_action},
            {"check_refuses_action_without_tool", t_check_refuses_action_without_tool},
            {"check_refuses_empty_table_list", t_check_refuses_empty_table_list},
            {"check_refuses_malformed_table", t_check_refuses_malformed_table},
            {"check_truncates_problem_to_capacity", t_check_truncates_problem_to_capacity})
