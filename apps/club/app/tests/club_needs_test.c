#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/front/system/front_needs.h"
#include "systems/front/system/front_table.h"

enum { NAME_BYTES = 64, KEY_BYTES = 40 };

static const declare_tool *needs_tool_named(const char *name) {
    for (uint16_t table = 0; table < CLUB_TABLES; table++) {
        for (uint16_t row = 0; row < club_tables[table]->tool_count; row++) {
            if (strcmp(club_tables[table]->tools[row].name, name) == 0) return &club_tables[table]->tools[row];
        }
    }
    return NULL;
}

static const char *look_or_change(const char *action, bool changes) {
    static char text[2][NAME_BYTES];
    char *place = text[changes ? 1 : 0];
    (void)snprintf(place, NAME_BYTES, "%s %s", action, changes ? "changes" : "looks");
    return place;
}

static void t_a_need_says_change_exactly_when_the_tool_is_not_read_only(ctest_t *test) {
    uint32_t looks = 0;
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        char name[NAME_BYTES];
        const declare_action *action = &front_table.actions[index];
        const declare_tool *tool = needs_tool_named(action->tool);
        (void)snprintf(name, sizeof name, "%s.%s", action->family, action->name);
        const may_need *need = may_need_of(&front_needs, core_str_from_cstr(name));
        CHECK(test, tool != NULL && need != NULL);
        if (tool == NULL || need == NULL) continue;
        bool read_only = (tool->annotations & DECLARE_READ_ONLY) != 0;
        if (read_only) looks++;
        CHECK_EQ_STR(test, look_or_change(name, need->writes != 0), look_or_change(name, !read_only));
    }
    CHECK_EQ_U64(test, looks, 93);
    CHECK_EQ_U64(test, front_table.action_count - looks, 135);
}

static const declare_tool *tool_of_action(const char *name) {
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        char full[NAME_BYTES];
        (void)snprintf(full, sizeof full, "%s.%s", front_table.actions[index].family, front_table.actions[index].name);
        if (strcmp(full, name) == 0) return needs_tool_named(front_table.actions[index].tool);
    }
    return NULL;
}

static bool argument_of_pages(const may_argument_row *row) {
    for (size_t index = 0; index < FRONT_PAGE_ARGUMENTS; index++) {
        const front_page_argument *own = &front_page_arguments[index];
        if (strcmp(own->read, row->action) == 0 && strcmp(own->argument, row->argument) == 0) return true;
    }
    return false;
}

static void t_an_argument_with_a_need_of_its_own_is_one_the_tool_takes(ctest_t *test) {
    CHECK_EQ_U64(test, front_needs.argument_count, 18);
    for (size_t index = 0; index < front_needs.argument_count; index++) {
        char key[KEY_BYTES];
        const may_argument_row *row = &front_needs.arguments[index];
        const declare_tool *tool = tool_of_action(row->action);
        (void)snprintf(key, sizeof key, "\"%s\":", row->argument);
        CHECK(test, (tool != NULL && strstr(tool->schema, key) != NULL) != argument_of_pages(row));
    }
}

CTEST_SUITE("club_needs", {"a_need_says_change_exactly_when_the_tool_is_not_read_only", t_a_need_says_change_exactly_when_the_tool_is_not_read_only},
            {"an_argument_with_a_need_of_its_own_is_one_the_tool_takes", t_an_argument_with_a_need_of_its_own_is_one_the_tool_takes})
