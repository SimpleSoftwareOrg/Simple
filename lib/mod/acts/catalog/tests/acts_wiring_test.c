#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_rules.h"

static const ev_entry *borders[2];
static const ev_entry *touched[3];
static const char *listener;
static bool in_shared;

static bool wired(const ev_entry *routed) {
    ev_kind_ref outlet = {.entry = borders[0]};
    ev_kind_ref input = {.entry = borders[1]};
    ev_emit emit = {.entry = touched[1]};
    ev_handler handler = {.entry = touched[0], .emits = &emit, .emit_count = 1};
    ev_fold fold = {.entry = touched[2]};
    ev_selector selector = {.name = "other.list", .folds = &fold, .fold_count = 1};
    ev_module module = {.name = listener, .handlers = &handler, .handler_count = 1, .selectors = &selector, .selector_count = 1};
    ev_instance instance = {.module = &module};
    ev_subsystem subsystem = {.name = "other", .instances = &instance, .instance_count = in_shared ? 0 : 1};
    ev_system system = {.name = "one", .subsystems = &subsystem, .subsystem_count = 1, .outlets = &outlet, .outlet_count = 1,
                        .inputs = &input, .input_count = 1, .shared = &instance, .shared_count = in_shared ? 1 : 0};
    const ev_system *systems[] = {&system};
    ev_route route = {.entry = routed};
    ev_application application = {.name = "all", .systems = systems, .system_count = 1, .routes = &route, .route_count = 1};
    return acts_wiring_good(&application);
}

static void as_it_should_be(void) {
    borders[0] = &acts_accepted_entry;
    borders[1] = &acts_agreed_entry;
    touched[0] = &acts_accepted_entry;
    touched[1] = &acts_ended_entry;
    touched[2] = &acts_accepted_entry;
    listener = "other.book";
    in_shared = false;
}

static void t_the_touch_leaves_its_system_on_no_way(ctest_t *test) {
    as_it_should_be();
    CHECK(test, wired(&acts_accepted_entry));
    CHECK(test, !wired(&acts_agreed_entry));
    borders[0] = &acts_agreed_entry;
    CHECK(test, !wired(&acts_accepted_entry));
}

static void t_only_the_module_hears_the_touch(ctest_t *test) {
    as_it_should_be();
    touched[0] = &acts_agreed_entry;
    CHECK(test, !wired(&acts_accepted_entry));
    listener = "acts.book";
    CHECK(test, wired(&acts_accepted_entry));
    as_it_should_be();
    touched[2] = &acts_agreed_entry;
    CHECK(test, !wired(&acts_accepted_entry));
    in_shared = true;
    CHECK(test, !wired(&acts_accepted_entry));
}

static void t_only_the_module_says_what_counts(ctest_t *test) {
    const ev_entry *const ours[] = {&acts_accepted_entry, &acts_not_counted_entry};
    for (uint32_t index = 0; index < 2u; index++) {
        as_it_should_be();
        borders[1] = ours[index];
        CHECK(test, !wired(&acts_accepted_entry));
        as_it_should_be();
        touched[1] = ours[index];
        CHECK(test, !wired(&acts_accepted_entry));
        listener = "acts.book";
        CHECK(test, wired(&acts_accepted_entry));
    }
    as_it_should_be();
    touched[1] = &acts_agreed_entry;
    CHECK(test, !wired(&acts_accepted_entry));
}

CTEST_SUITE("acts_wiring", {"the_touch_leaves_its_system_on_no_way", t_the_touch_leaves_its_system_on_no_way},
            {"only_the_module_hears_the_touch", t_only_the_module_hears_the_touch},
            {"only_the_module_says_what_counts", t_only_the_module_says_what_counts})
