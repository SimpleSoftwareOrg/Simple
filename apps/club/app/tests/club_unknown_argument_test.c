#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { FIELDS_BYTES = 256, NAMES_BYTES = 8192, SAY_THE_ARGUMENTS = 151 };

static char fields[FIELDS_BYTES];
static char answered[NAMES_BYTES];

static core_str_t answer_to(const declare_action *action) {
    int written = snprintf(fields, sizeof fields, "\"action\":\"%s\",\"no_such_word\":1", action->name);
    if (written <= 0 || (size_t)written >= sizeof fields) return core_str_from_cstr("");
    club_sim_host.client_count = 0;
    uint32_t client = club_sim_tool(action->family, fields);
    if (client == 0 || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return core_str_from_cstr("");
    return hostsim_answer_of(&club_sim_host, client);
}

static bool says_the_arguments(core_str_t answer) {
    static const char *const words[] = {"no_such_word", "unknown argument", "takes no arguments"};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (core_str_find(answer, core_str_from_cstr(words[index])) != CORE_NPOS) return true;
    }
    return false;
}

static void t_an_argument_no_action_has_is_refused_by_the_tools_themselves(ctest_t *test) {
    size_t used = 0;
    uint32_t saying = 0;
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    for (uint16_t index = 0; index < FRONT_ACTIONS && used < sizeof answered; index++) {
        const declare_action *action = &front_table.actions[index];
        core_str_t answer = answer_to(action);
        CHECK(test, answer.len > 0);
        saying += says_the_arguments(answer) ? 1u : 0u;
        if (!club_sim_served(answer)) continue;
        int more = snprintf(answered + used, sizeof answered - used, "%s.%s ", action->family, action->name);
        used += more > 0 ? (size_t)more : 0;
    }
    CHECK_EQ_STR(test, answered, "sales.status knowhow.status ");
    CHECK_EQ_U64(test, saying, SAY_THE_ARGUMENTS);
}

CTEST_SUITE("club_unknown_argument", {"an_argument_no_action_has_is_refused_by_the_tools_themselves",
                                      t_an_argument_no_action_has_is_refused_by_the_tools_themselves})
