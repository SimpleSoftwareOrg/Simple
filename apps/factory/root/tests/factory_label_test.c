#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum { SIM_STDOUT = 0, TOOL_MS = 10, TOOL_END_MS = 20, WAIT_MS = 5000, SETTINGS_BYTES = 1024 };

static const char LIST[] = "576\tSay it\n";
static const char ASK_ISSUES[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
                                 "\"params\":{\"name\":\"factory\",\"arguments\":{\"action\":\"issues\"}}}";
static const char HUB[] = "/usr/bin/gh";
static const char LONGEST[] = "aaaaaaaabbbbbbbbccccccccddddddddeeeeeeeeffffffff";
static const char TOO_LONG[] = "aaaaaaaabbbbbbbbccccccccddddddddeeeeeeeeffffffffg";
static const char REFUSED[] = "FACTORY_ISSUE_LABEL must be 1 to 48 letters";

static const simproc_chunk list_chunk = {.at_ms = TOOL_MS, .bytes = LIST, .len = sizeof LIST - 1u, .stream = SIM_STDOUT};
static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char settings[SETTINGS_BYTES];

static bool label_given(const char *label) {
    core_buf_t text;
    if (!core_buf_init(&text, settings, sizeof settings)) return false;
    core_buf_put_str(&text, core_str_from_cstr(sim_host.credentials));
    core_buf_put_str(&text, core_str_from_cstr("FACTORY_ISSUE_LABEL="));
    core_buf_put_str(&text, core_str_from_cstr(label));
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    return core_buf_cstr(&text) != NULL && !core_buf_overflow(&text);
}

static bool made_with(const char *label) {
    hostsim_config given = {.root = &factory_root_config};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    if (label == NULL) return true;
    given.credentials = settings;
    return label_given(label) && hostsim_init(&sim_host, &given);
}

static bool starts_with(const char *label, const char *listed) {
    simproc_program list = {.path = HUB, .word = listed, .chunks = &list_chunk, .chunk_count = 1, .end = SIMPROC_EXITS,
                            .end_ms = TOOL_END_MS};
    if (!made_with(label)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || !simproc_program_add(&procs_world, &list)) return false;
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool lists_with(const char *label, const char *listed) {
    hostsim_request request = {.body = core_str_from_cstr(ASK_ISSUES), .token = hostsim_token("caller01")};
    if (!starts_with(label, listed)) return false;
    if (hostsim_post(&sim_host, hostsim_now(&sim_host), &request) == 0) return false;
    return hostsim_run_for(&sim_host, WAIT_MS) == HOSTSIM_RUNNING && simproc_starts_with(&procs_world, HUB, listed) > 0u;
}

static bool refused_with(const char *label) {
    return !starts_with(label, label) && hostsim_said(&sim_host, REFUSED) == 1u;
}

static void t_the_listed_label_is_the_one_of_the_settings(ctest_t *test) {
    CHECK(test, lists_with(NULL, "factory"));
    CHECK(test, lists_with("", "factory"));
    CHECK(test, lists_with("night_shift", "night_shift"));
    CHECK(test, lists_with(LONGEST, LONGEST));
}

static void t_a_bad_label_stops_the_start_by_name(ctest_t *test) {
    CHECK(test, refused_with("-x"));
    CHECK(test, refused_with("two words"));
    CHECK(test, refused_with("a;b"));
    CHECK(test, refused_with(TOO_LONG));
}

CTEST_SUITE("factory_label",
            {"the_listed_label_is_the_one_of_the_settings", t_the_listed_label_is_the_one_of_the_settings},
            {"a_bad_label_stops_the_start_by_name", t_a_bad_label_stops_the_start_by_name})
