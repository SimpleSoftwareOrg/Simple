#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/sim/queuesim/queuesim.h"

enum { SCOPE = 3, OTHER_SCOPE = 4 };

static outcall_state state;
static const ev_catalog catalog = {.scope = SCOPE};
static const ev_instance queue_instance = {.module = &outcall_module, .state = &state, .state_bytes = sizeof state};
static const ev_subsystem subsystem = {.name = "calls", .catalog = &catalog, .instances = &queue_instance,
                                       .instance_count = 1};
static const ev_system with_queue = {.name = "with_queue", .subsystems = &subsystem, .subsystem_count = 1};
static const ev_system without_queue = {.name = "without_queue"};

static bool runs(const ev_system *system, uint16_t scope, uint16_t services) {
    static queuesim_place place;
    static queuesim_result result;
    place = (queuesim_place){.system = system, .services = services};
    place.want = scope * EV_SCOPE_KINDS;
    result = (queuesim_result){0};
    return queuesim_run(&place, &result);
}

static void t_a_place_without_its_queue_is_refused(ctest_t *test) {
    CHECK(test, !runs(&without_queue, SCOPE, 1));
    CHECK(test, !runs(&with_queue, OTHER_SCOPE, 1));
}

static void t_no_service_and_more_than_the_queue_has_are_refused(ctest_t *test) {
    CHECK(test, !runs(&with_queue, SCOPE, 0));
    CHECK(test, !runs(&with_queue, SCOPE, OUTCALL_QUEUE_SERVICES + 1));
}

CTEST_SUITE("queuesim",
            {"a_place_without_its_queue_is_refused", t_a_place_without_its_queue_is_refused},
            {"no_service_and_more_than_the_queue_has_are_refused",
             t_no_service_and_more_than_the_queue_has_are_refused})
