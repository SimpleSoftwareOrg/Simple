#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum { LIST_ROOM = 262144, MORE = 2, PARTS = 2, TEN_MINUTES_MS = 600000 };

typedef struct version {
    evhost_config host;
    root_config root;
    ev_application application;
    const ev_system *systems[CLUB_SYSTEMS];
    ev_system front;
    ev_subsystem parts[PARTS];
    ev_instance instances[FRONT_INSTANCES];
    declare_state declared;
    declare_action actions[FRONT_ACTIONS + MORE];
    declare_tool tools[FRONT_TOOLS + MORE];
} version;

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";
static const declare_action lamp_action = {.family = "people", .name = "lamp", .summary = "Invented.", .tool = "light_lamp"};
static const declare_action bell_action = {.family = "people", .name = "bell", .summary = "Invented.", .tool = "ring_bell"};
static const declare_tool lamp_tool = {.name = "light_lamp", .title = "Lamp", .description = "Invented.", .schema = "{\"type\":\"object\"}"};
static const declare_tool bell_tool = {.name = "ring_bell", .title = "Bell", .description = "Invented.", .schema = "{\"type\":\"object\"}"};
static version newer;
static version moved;
static char before[LIST_ROOM];
static size_t before_bytes;

static void copy_front(version *made) {
    made->front = front_system;
    memcpy(made->parts, front_system.subsystems, sizeof made->parts);
    memcpy(made->instances, made->parts[0].instances, sizeof made->instances);
    made->parts[0].instances = made->instances;
    made->front.subsystems = made->parts;
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        if (made->instances[index].module != &declare_module) continue;
        memcpy(&made->declared, made->instances[index].initial, sizeof made->declared);
        made->instances[index].initial = &made->declared;
    }
}

static void make(version *made) {
    made->root = *club_sim_root(0);
    made->host = club_host;
    made->application = club_application;
    memcpy(made->systems, club_application.systems, sizeof made->systems);
    copy_front(made);
    made->systems[CLUB_FRONT] = &made->front;
    made->application.systems = made->systems;
    made->host.application = &made->application;
    made->root.host = &made->host;
    memcpy(made->actions, front_actions, FRONT_ACTIONS * sizeof made->actions[0]);
    memcpy(made->tools, front_tools, FRONT_TOOLS * sizeof made->tools[0]);
    made->declared.table.actions = made->actions;
    made->declared.table.tools = made->tools;
}

static void add_row(version *made, const declare_action *action, const declare_tool *tool) {
    made->actions[made->declared.table.action_count++] = *action;
    made->tools[made->declared.table.tool_count++] = *tool;
}

static void make_versions(void) {
    make(&newer);
    add_row(&newer, &bell_action, &bell_tool);
    add_row(&newer, &lamp_action, &lamp_tool);
    make(&moved);
    add_row(&moved, &lamp_action, &lamp_tool);
}

static bool go_to(const root_config *root) {
    if (!club_sim_stopped()) return false;
    club_sim_host.config.root = root;
    club_sim_host.job.config = root;
    return club_sim_again();
}

static core_str_t answer_to(const char *body) {
    hostsim_request request = {.token = hostsim_token("caller01"), .body = core_str_from_cstr(body)};
    uint32_t client = 0;
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle_calm(&club_sim_host) != HOSTSIM_RUNNING) return (core_str_t){NULL, 0};
    return hostsim_answer_of(&club_sim_host, client);
}

static bool listed(const char *word) {
    core_str_t answer = answer_to(TOOLS_LIST);
    return core_str_find(answer, core_str_from_cstr(word)) != CORE_NPOS;
}

static bool keep_list(void) {
    core_str_t answer = answer_to(TOOLS_LIST);
    if (answer.len == 0u || answer.len > sizeof before) return false;
    memcpy(before, answer.ptr, answer.len);
    before_bytes = answer.len;
    return true;
}

static bool same_list(void) {
    core_str_t answer = answer_to(TOOLS_LIST);
    return answer.len == before_bytes && memcmp(answer.ptr, before, before_bytes) == 0;
}

static bool refused_by_name(void) {
    core_str_t answer = answer_to("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"people\","
                                  "\"arguments\":{\"action\":\"lamp\"}}}");
    return core_str_find(answer, core_str_from_cstr("action: give one of list, add")) != CORE_NPOS;
}

static bool unavailable(void) {
    core_str_t answer = answer_to(TOOLS_LIST);
    return core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 503 "));
}

static bool newer_ran(void) {
    make_versions();
    if (!club_sim_fresh(club_sim_root(0)) || !keep_list()) return false;
    return go_to(&newer.root) && listed("lamp") && go_to(club_sim_root(0));
}

static void t_back_hides_the_newer_tools_and_forward_shows_them(ctest_t *test) {
    CHECK(test, newer_ran());
    CHECK(test, same_list());
    CHECK(test, !listed("lamp"));
    CHECK(test, refused_by_name());
    CHECK(test, go_to(&newer.root));
    CHECK(test, listed("lamp"));
    CHECK(test, club_sim_replays_same());
}

static void t_a_name_at_a_lower_index_closes_the_door(ctest_t *test) {
    CHECK(test, newer_ran());
    CHECK(test, !unavailable());
    CHECK(test, go_to(&moved.root));
    CHECK(test, unavailable());
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, TEN_MINUTES_MS), HOSTSIM_RUNNING);
    CHECK(test, unavailable());
    CHECK(test, go_to(club_sim_root(0)));
    CHECK(test, !unavailable());
}

CTEST_SUITE("club_newer",
            {"back_hides_the_newer_tools_and_forward_shows_them", t_back_hides_the_newer_tools_and_forward_shows_them},
            {"a_name_at_a_lower_index_closes_the_door", t_a_name_at_a_lower_index_closes_the_door})
