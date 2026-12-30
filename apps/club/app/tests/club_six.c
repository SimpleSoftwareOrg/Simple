#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "apps/club/app/tests/club_six.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum {
    CLUB_SIX_SYSTEMS = 6, CLUB_SIX_ROUTES = CLUB_ROUTES - 40, CLUB_SIX_BINDINGS = CLUB_BINDINGS - 45
};

typedef struct club_six {
    evhost_config host;
    root_config root;
    ev_application application;
    const ev_system *systems[CLUB_SIX_SYSTEMS];
    ev_system front;
    ev_subsystem parts[2];
    ev_instance instances[FRONT_INSTANCES];
    ev_bind binds[10];
    declare_state declared;
    declare_action actions[FRONT_ACTIONS];
} club_six;

static club_six club_six_env;

static uint16_t club_six_take_actions(declare_action *actions) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < FRONT_ACTIONS; index++) {
        const char *family = front_actions[index].family;
        if (strcmp(family, "posting") == 0 || strcmp(family, "inbox") == 0 || strcmp(family, "screens") == 0) continue;
        actions[count] = front_actions[index];
        count++;
    }
    return count;
}

static void club_six_make_front(club_six *six) {
    six->front = front_system;
    memcpy(six->parts, front_system.subsystems, sizeof six->parts);
    memcpy(six->instances, six->parts[0].instances, sizeof six->instances);
    memcpy(six->binds, six->instances[1].binds, sizeof six->binds);
    six->binds[6] = six->instances[1].binds[9];
    six->binds[7] = six->instances[1].binds[10];
    six->binds[8] = six->instances[1].binds[11];
    six->instances[1].binds = six->binds;
    six->instances[1].bind_count = 9u;
    memcpy(&six->declared, six->instances[5].initial, sizeof six->declared);
    six->declared.table.family_count = FRONT_FAMILIES - 3u;
    six->declared.table.actions = six->actions;
    six->declared.table.action_count = club_six_take_actions(six->actions);
    six->instances[5].initial = &six->declared;
    six->parts[0].instances = six->instances;
    six->front.subsystems = six->parts;
}

const root_config *club_six_root(void) {
    club_six *six = &club_six_env;
    six->host = club_host;
    six->application = club_application;
    six->application.system_count = CLUB_SIX_SYSTEMS;
    six->application.route_count = CLUB_SIX_ROUTES;
    for (uint16_t idx = 0; idx < CLUB_SIX_SYSTEMS; idx++) {
        six->systems[idx] = club_application.systems[idx];
    }
    club_six_make_front(six);
    six->systems[CLUB_FRONT] = &six->front;
    six->application.systems = six->systems;
    six->host.application = &six->application;
    six->root = *club_sim_root(0);
    six->root.host = &six->host;
    six->root.binding_count = CLUB_SIX_BINDINGS;
    six->root.check = NULL;
    return &six->root;
}
