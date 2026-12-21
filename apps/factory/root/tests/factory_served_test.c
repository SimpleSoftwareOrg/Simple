#include <stddef.h>
#include <stdint.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"

static hostsim sim_host;

static bool start_serving(void) {
    hostsim_config given = {.root = &factory_root_config};
    return hostsim_init(&sim_host, &given) && hostsim_serve_keys(&sim_host) == 1 &&
           hostsim_start(&sim_host) == HOSTSIM_RUNNING && hostsim_settle(&sim_host) == HOSTSIM_RUNNING;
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

static void t_factory_status_answers_no_tasks(ctest_t *test) {
    static const char body[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
        "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":\"status\"}}}";
    static const char want[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{"
        "\"content\":[{\"type\":\"text\",\"text\":\"no tasks\"}],\"isError\":false}}";
    uint32_t client;
    core_str_t got_body;
    core_str_t got_answer;
    CHECK(test, start_serving());
    hostsim_request request = {
        .body = core_str_from_cstr(body),
        .token = hostsim_token("caller01"),
    };
    client = hostsim_post(&sim_host, 1000, &request);
    CHECK(test, client != 0);
    CHECK_EQ_I64(test, hostsim_settle(&sim_host), HOSTSIM_RUNNING);
    got_answer = hostsim_answer_of(&sim_host, client);
    got_body = hostsim_body_of(&sim_host, client);
    CHECK_EQ_U64(test, status_of(got_answer), 200);
    CHECK(test, core_str_eq(got_body, core_str_from_cstr(want)));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_served", {"factory_status_answers_no_tasks", t_factory_status_answers_no_tasks})
