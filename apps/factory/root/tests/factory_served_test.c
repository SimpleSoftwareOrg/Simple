#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

static const char STATUS_1[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                               "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":\"status\"}}}";
static const char NO_TASKS_1[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{"
                                 "\"content\":[{\"type\":\"text\",\"text\":\"no tasks\"}],\"isError\":false}}";
static const char ADD_2[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"factory\","
                            "\"arguments\":{\"action\":\"add\",\"issue\":279,\"title\":\"Add the tasks module\"}}}";
static const char CREATED_2[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":{\"content\":[{\"type\":\"text\","
                                "\"text\":\"created task 1 for issue 279\"}],\"isError\":false}}";
static const char ADD_3[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"factory\","
                            "\"arguments\":{\"action\":\"add\",\"issue\":280,\"title\":\"Serve the skeleton screen\"}}}";
static const char CREATED_3[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"content\":[{\"type\":\"text\","
                                "\"text\":\"created task 2 for issue 280\"}],\"isError\":false}}";
static const char ADD_4[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"factory\","
                            "\"arguments\":{\"action\":\"add\",\"issue\":281,\"title\":\"Third task\"}}}";
static const char CREATED_4[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"result\":{\"content\":[{\"type\":\"text\","
                                "\"text\":\"created task 3 for issue 281\"}],\"isError\":false}}";
static const char ADD_5[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"factory\","
                            "\"arguments\":{\"action\":\"add\",\"issue\":279,\"title\":\"Again\"}}}";
static const char REFUSED_5[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"result\":{\"content\":[{\"type\":\"text\","
                                "\"text\":\"refused: issue 279 already has task 1\"}],\"isError\":true}}";
static const char STATUS_6[] = "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\","
                               "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":\"status\"}}}";
static const char LIST_6[] = "{\"jsonrpc\":\"2.0\",\"id\":6,\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
                             "\"task 1: issue 279: Add the tasks module\\u000atask 2: issue 280: Serve the skeleton screen"
                             "\\u000atask 3: issue 281: Third task\"}],\"isError\":false}}";

static const char TOOLS_7[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\",\"params\":{}}";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;

static bool start_serving(void) {
    hostsim_config given = {.root = &factory_root_config};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock)) return false;
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING &&
           hostsim_settle(&sim_host) == HOSTSIM_RUNNING;
}

static bool restart_serving(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    if (hostsim_stop(&sim_host) != ROOT_EXIT_OK || hostsim_replay(&sim_host, &report) != EVREPLAY_SAME) return false;
    hostsim_unix_crash(&twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING && hostsim_settle(&sim_host) == HOSTSIM_RUNNING;
}

static uint16_t status_of(core_str_t answer) {
    uint16_t status = 0;
    if (answer.len < 12 || !core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 "))) return 0;
    for (size_t index = 9; index < 12; index++) {
        if (answer.ptr[index] < '0' || answer.ptr[index] > '9') return 0;
        status = (uint16_t)(status * 10u + (uint16_t)(answer.ptr[index] - '0'));
    }
    return status;
}

static bool lists_the_tools(void) {
    static const char *const parts[] = {"\"tools\"", "hold", "open", "\"reason\"", "\"note\"", "\"project\""};
    hostsim_request request = {.body = core_str_from_cstr(TOOLS_7), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    if (status_of(hostsim_answer_of(&sim_host, client)) != 200) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (core_str_find(hostsim_body_of(&sim_host, client), core_str_from_cstr(parts[index])) == CORE_NPOS) return false;
    }
    return true;
}

static bool answers(const char *body, const char *want) {
    hostsim_request request = {.body = core_str_from_cstr(body), .token = hostsim_token("caller01")};
    uint32_t client = hostsim_post(&sim_host, hostsim_now(&sim_host), &request);
    if (client == 0 || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    if (status_of(hostsim_answer_of(&sim_host, client)) != 200) return false;
    return core_str_eq(hostsim_body_of(&sim_host, client), core_str_from_cstr(want));
}

static uint32_t tasks_held(void) {
    uint32_t bytes = 0;
    const task_book *book = hostsim_state(&sim_host, FACTORY_TASK, "task.book", &bytes);
    return book != NULL && bytes == sizeof *book ? book->count : UINT32_MAX;
}

static void t_factory_status_answers_no_tasks(ctest_t *test) {
    CHECK(test, start_serving());
    CHECK(test, answers(STATUS_1, NO_TASKS_1));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_the_list_of_tools_is_whole(ctest_t *test) {
    CHECK(test, start_serving());
    CHECK(test, lists_the_tools());
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_three_tasks_are_listed_and_replayed(ctest_t *test) {
    CHECK(test, start_serving());
    CHECK(test, answers(ADD_2, CREATED_2));
    CHECK(test, answers(ADD_3, CREATED_3));
    CHECK(test, answers(ADD_4, CREATED_4));
    CHECK(test, answers(ADD_5, REFUSED_5));
    CHECK(test, answers(STATUS_6, LIST_6));
    CHECK_EQ_U64(test, tasks_held(), 3);
    CHECK(test, restart_serving());
    CHECK_EQ_U64(test, tasks_held(), 3);
    CHECK(test, answers(STATUS_6, LIST_6));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_served",
            {"the_list_of_tools_is_whole", t_the_list_of_tools_is_whole},
            {"factory_status_answers_no_tasks", t_factory_status_answers_no_tasks},
            {"three_tasks_are_listed_and_replayed", t_three_tasks_are_listed_and_replayed})
