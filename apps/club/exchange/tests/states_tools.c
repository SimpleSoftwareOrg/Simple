#include "apps/club/exchange/tests/states_tools.h"

#include <string.h>

#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_table.h"

enum { INSTANCES_MOST = 32, SUBSYSTEMS_MOST = 4, RETIRED_ACTION = 5 };

typedef struct variant {
    declare_action actions[FRONT_ACTIONS];
    declare_state declared;
    ev_instance instances[INSTANCES_MOST];
    ev_subsystem subsystems[SUBSYSTEMS_MOST];
    ev_system front;
    const ev_system *systems[EV_MAX_SYSTEMS];
    ev_application application;
    evhost_config host;
    root_config config;
} variant;

static variant made;

static uint32_t rows_place(const ev_subsystem *subsystem) {
    for (uint32_t index = 0; index < subsystem->instance_count; index++) {
        if (subsystem->instances[index].module == &declare_module) return index;
    }
    return INSTANCES_MOST;
}

static bool fits(const ev_system *front) {
    const ev_subsystem *first = &front->subsystems[0];
    return front->subsystem_count <= SUBSYSTEMS_MOST && first->instance_count <= INSTANCES_MOST && rows_place(first) < INSTANCES_MOST;
}

static void change_rows(const ev_subsystem *first, states_change change) {
    uint32_t place = rows_place(first);
    declare_table *table = &made.declared.table;
    memcpy(&made.declared, first->instances[place].initial, sizeof made.declared);
    memcpy(made.actions, table->actions, table->action_count * sizeof(declare_action));
    change(made.actions, table->action_count);
    table->actions = made.actions;
    memcpy(made.instances, first->instances, first->instance_count * sizeof(ev_instance));
    made.instances[place].initial = &made.declared;
}

static void change_front(const ev_system *front, states_change change) {
    change_rows(&front->subsystems[0], change);
    memcpy(made.subsystems, front->subsystems, front->subsystem_count * sizeof(ev_subsystem));
    made.subsystems[0].instances = made.instances;
    made.front = *front;
    made.front.subsystems = made.subsystems;
}

const root_config *states_tools_changed(const root_config *config, states_change change) {
    const ev_application *application = config->host->application;
    const ev_system *front = application->systems[config->front];
    if (!fits(front)) return NULL;
    change_front(front, change);
    memcpy(made.systems, application->systems, application->system_count * sizeof(const ev_system *));
    made.systems[config->front] = &made.front;
    made.application = *application;
    made.application.systems = made.systems;
    made.host = *config->host;
    made.host.application = &made.application;
    made.config = *config;
    made.config.host = &made.host;
    return &made.config;
}

void states_other_texts(declare_action *actions, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) actions[index].summary = "Another version words this differently.";
}

void states_one_retired(declare_action *actions, uint16_t count) {
    if (count > RETIRED_ACTION) actions[RETIRED_ACTION] = (declare_action){.name = ""};
}
