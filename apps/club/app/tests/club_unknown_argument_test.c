#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { FIELDS_BYTES = 256, NAMES_BYTES = 8192 };

static char fields[FIELDS_BYTES];
static char silent[NAMES_BYTES];

static bool says_it(const declare_action *action) {
    int written = snprintf(fields, sizeof fields, "\"action\":\"%s\",\"no_such_word\":1", action->name);
    if (written <= 0 || (size_t)written >= sizeof fields) return false;
    club_sim_host.client_count = 0;
    uint32_t client = club_sim_tool(action->family, fields);
    if (client == 0 || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    return !club_sim_served(answer) && core_str_find(answer, core_str_from_cstr("no_such_word")) != CORE_NPOS;
}

static void t_every_action_refuses_an_argument_it_does_not_have(ctest_t *test) {
    size_t used = 0;
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    for (uint16_t index = 0; index < FRONT_ACTIONS && used < sizeof silent; index++) {
        const declare_action *action = &front_table.actions[index];
        if (says_it(action)) continue;
        int more = snprintf(silent + used, sizeof silent - used, "%s.%s ", action->family, action->name);
        used += more > 0 ? (size_t)more : 0;
        (void)fprintf(stderr, "club_unknown_argument: %s %s: %.300s\n", action->family, action->name,
                      hostsim_answer_of(&club_sim_host, 1).ptr);
    }
    CHECK_EQ_STR(test, silent, "");
}

CTEST_SUITE("club_unknown_argument",
            {"every_action_refuses_an_argument_it_does_not_have", t_every_action_refuses_an_argument_it_does_not_have})
