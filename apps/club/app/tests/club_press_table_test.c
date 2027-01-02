#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/press/press.h"
#include "systems/front/system/front_press.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

typedef struct press_pinned {
    const char *deed;
    const char *tool;
    uint16_t family;
    uint16_t action;
    uint16_t system;
    uint8_t at_once;
    uint8_t opened;
} press_pinned;

static const press_pinned press_pins[FRONT_PRESS_RULES] = {
    {"knowhow.read", "mark_knowhow_read", 1, 1, 6, 1, FRONT_PRESS_AT_ONCE},
    {"posting.approve", "posting_approve", 2, 1, 7, 0, FRONT_PRESS_OWN_QUESTION},
    {"posting.schedule", "posting_schedule", 2, 2, 7, 0, FRONT_PRESS_CLOSED},
    {"notifications.mark_done", "mark_notification_done", 3, 1, 4, 0, FRONT_PRESS_CLOSED},
    {"money.set_income", "set_night_income", 4, 1, 2, 0, FRONT_PRESS_ASKED},
    {"money.set_cost", "set_cost", 4, 2, 2, 0, FRONT_PRESS_ASKED},
    {"screens.keep", "keep_screen", 5, 1, 9, 0, FRONT_PRESS_ASKED},
    {"screens.drop", "drop_screen_try", 5, 2, 9, 0, FRONT_PRESS_ASKED},
    {"sales.set_free", "set_free_entrances", 6, 1, 5, 0, FRONT_PRESS_ASKED},
    {"money.answer_cost_gap", "answer_cost_gap", 4, 3, 2, 0, FRONT_PRESS_ASKED},
    {"money.fill_costs", "fill_costs", 4, 4, 2, 0, FRONT_PRESS_ASKED},
    {"money.set_till_day", "set_till_day", 4, 5, 2, 0, FRONT_PRESS_ASKED}};

static const char *press_tool_in(const ev_subsystem *subsystem, const press_rule *rule) {
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        const ev_instance *instance = &subsystem->instances[index];
        const declare_state *declared = instance->initial;
        if (instance->module != &declare_module || declared == NULL) continue;
        if (declared->progress.own.system != rule->address.system || declared->progress.own.slot != rule->address.slot) continue;
        return rule->tool < declared->table.tool_count ? declared->table.tools[rule->tool].name : "no such row";
    }
    return NULL;
}

static const char *press_tool_of(const press_rule *rule) {
    const ev_system *system = club_application.systems[rule->address.system - 1u];
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const char *name = press_tool_in(&system->subsystems[index], rule);
        if (name != NULL) return name;
    }
    return "nobody has this address";
}

static bool press_deed_has_tool(const char *deed, const char *tool) {
    const size_t family = strcspn(deed, ".");
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        const declare_action *action = &front_table.actions[index];
        if (strlen(action->family) != family || strncmp(action->family, deed, family) != 0) continue;
        if (strcmp(action->name, deed + family + 1u) == 0) return strcmp(action->tool, tool) == 0;
    }
    return false;
}

static void t_the_list_of_presses_is_closed(ctest_t *test) {
    const press_settings *settings = &front_press_initial.settings;
    CHECK_EQ_U64(test, settings->row_count, FRONT_PRESS_RULES);
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        const press_rule *rule = &settings->rows[index];
        CHECK_EQ_STR(test, front_press_names[index].deed, press_pins[index].deed);
        CHECK_EQ_STR(test, front_press_names[index].tool, press_pins[index].tool);
        CHECK_EQ_U64(test, front_press_names[index].family, press_pins[index].family);
        CHECK_EQ_U64(test, front_press_names[index].action, press_pins[index].action);
        CHECK_EQ_U64(test, rule->family, press_pins[index].family);
        CHECK_EQ_U64(test, rule->action, press_pins[index].action);
        CHECK_EQ_U64(test, rule->address.system, press_pins[index].system);
        CHECK_EQ_U64(test, rule->at_once, press_pins[index].at_once);
        CHECK_EQ_U64(test, front_press_names[index].opened, press_pins[index].opened);
        CHECK_EQ_U64(test, rule->at_once, front_press_names[index].opened == FRONT_PRESS_AT_ONCE);
        CHECK(test, front_press_names[index].why != NULL && strlen(front_press_names[index].why) > 0);
    }
}

static void t_every_row_calls_the_tool_it_names(ctest_t *test) {
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        CHECK_EQ_STR(test, press_tool_of(&front_press_initial.settings.rows[index]), press_pins[index].tool);
        CHECK(test, press_deed_has_tool(press_pins[index].deed, press_pins[index].tool));
    }
}

static void t_the_first_state_is_the_one_the_module_makes(ctest_t *test) {
    static press_settings settings;
    static press_state made;
    CHECK(test, press_settings_init(&settings, FRONT_PRESS_BOOK, FRONT_PRESS_OPEN, PRESS_DEFAULT_TIMEOUT_S));
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        CHECK(test, press_settings_add(&settings, &front_press_initial.settings.rows[index]));
    }
    CHECK(test, press_state_init(&made, &settings));
    CHECK(test, memcmp(&made, &front_press_initial, sizeof made) == 0);
}

static bool press_is_entry(const ev_entry *entry) {
    return entry == &press_asked_entry || entry == &press_answered_entry;
}

static void t_a_press_never_leaves_front(ctest_t *test) {
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        CHECK(test, !press_is_entry(club_application.routes[index].entry));
    }
    for (uint16_t index = 0; index < club_application.retired_count; index++) {
        CHECK(test, !press_is_entry(club_application.retired[index].entry));
    }
    for (uint16_t index = 0; index < front_system.outlet_count; index++) {
        CHECK(test, !press_is_entry(front_system.outlets[index].entry));
    }
}

CTEST_SUITE("club_press_table",
            {"the_list_of_presses_is_closed", t_the_list_of_presses_is_closed},
            {"every_row_calls_the_tool_it_names", t_every_row_calls_the_tool_it_names},
            {"the_first_state_is_the_one_the_module_makes", t_the_first_state_is_the_one_the_module_makes},
            {"a_press_never_leaves_front", t_a_press_never_leaves_front})
