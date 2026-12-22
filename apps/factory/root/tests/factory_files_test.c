#include <stdbool.h>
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

static const char ADD_279[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"factory\","
                              "\"arguments\":{\"action\":\"add\",\"issue\":279,\"title\":\"One\"}}}";
static const char ADD_280[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"factory\","
                              "\"arguments\":{\"action\":\"add\",\"issue\":280,\"title\":\"Two\"}}}";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static evhost_config first_host;
static root_config first_root;

static void first_build(void) {
    first_host = factory_host;
    first_host.group_bytes = FACTORY_FIRST_FILE_GROUP_BYTES;
    first_root = factory_root_config;
    first_root.host = &first_host;
}

static bool start_with(const root_config *root) {
    hostsim_config given = {.root = root};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || hostsim_serve_keys(&sim_host) != 1) return false;
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING && hostsim_settle(&sim_host) == HOSTSIM_RUNNING;
}

static bool add_task(const char *body) {
    hostsim_request request = {.body = core_str_from_cstr(body), .token = hostsim_token("caller01")};
    return hostsim_post(&sim_host, hostsim_now(&sim_host), &request) != 0 && hostsim_settle(&sim_host) == HOSTSIM_RUNNING;
}

static uint32_t tasks_held(void) {
    uint32_t bytes = 0;
    const task_book *book = hostsim_state(&sim_host, FACTORY_TASK, "task.book", &bytes);
    return book != NULL && bytes == sizeof *book ? book->count : UINT32_MAX;
}

static void change_to(const root_config *root) {
    hostsim_unix_crash(&twin);
    sim_host.config.root = root;
    sim_host.job.config = root;
}

static bool stop_and_change_to(const root_config *root) {
    if (hostsim_stop(&sim_host) != ROOT_EXIT_OK) return false;
    change_to(root);
    return true;
}

static void t_a_file_of_the_first_build_still_opens(ctest_t *test) {
    evreplay_report report;
    first_build();
    CHECK(test, start_with(&first_root) && add_task(ADD_279));
    CHECK(test, stop_and_change_to(&factory_root_config));
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, tasks_held(), 1u);
    CHECK(test, add_task(ADD_280));
    CHECK_EQ_U64(test, tasks_held(), 2u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&sim_host, &report), EVREPLAY_SAME);
}

static void t_a_file_that_does_not_fit_is_refused_in_words(ctest_t *test) {
    first_build();
    CHECK(test, start_with(&factory_root_config) && add_task(ADD_279));
    CHECK(test, stop_and_change_to(&first_root));
    CHECK(test, hostsim_start(&sim_host) != HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "it was made for another group size than this build can use"), 1u);
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "use an empty --dir"), 1u);
    change_to(&factory_root_config);
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, tasks_held(), 1u);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_files",
            {"a_file_of_the_first_build_still_opens", t_a_file_of_the_first_build_still_opens},
            {"a_file_that_does_not_fit_is_refused_in_words", t_a_file_that_does_not_fit_is_refused_in_words})
