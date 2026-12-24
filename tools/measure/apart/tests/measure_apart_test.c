#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/demo/app/demo_app.h"
#include "apps/desk/app/desk_app.h"
#include "apps/factory/app/factory_app.h"
#include "apps/fleet/app/fleet_app.h"
#include "ctest/ctest.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "tools/measure/apart/measure_apart.h"

static const ev_application *const declared[] = {
    &demo_application, &demo_served_application, &club_application, &desk_application, &factory_application, &fleet_application,
};

static ev_kind_ref input;
static ev_kind_ref outlet;
static ev_route route;
static ev_route retired;
static ev_emit emit;
static ev_handler handler;
static ev_fold fold;
static ev_emit shared_emit;
static ev_handler shared_handler;
static const ev_entry *slot;
static const ev_entry *own;
static const ev_entry *other;

static const ev_entry **const places[] = {
    &input.entry, &emit.entry, &route.entry, &outlet.entry, &retired.entry, &handler.entry,
    &fold.entry,  &slot,       &own,         &other,        &shared_emit.entry,
};

static void clear_places(void) {
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        *places[index] = &roll_present_entry;
    }
    handler.emits = &emit;
    handler.emit_count = 1;
    shared_handler.entry = &roll_present_entry;
    shared_handler.emits = &shared_emit;
    shared_handler.emit_count = 1;
}

static const ev_selector selector = {.name = "books", .folds = &fold, .fold_count = 1};
static const ev_module clerk = {.name = "clerk", .handlers = &handler, .handler_count = 1, .selectors = &selector, .selector_count = 1,
                                .slots = &slot, .slot_count = 1};
static const ev_module porter = {.name = "porter", .handlers = &shared_handler, .handler_count = 1};
static const ev_instance instance = {.module = &clerk};
static const ev_instance shared = {.module = &porter};
static const ev_catalog catalog = {.name = "shop.desk", .scope = 1, .entries = &own, .entry_count = 1};
static const ev_catalog foreign = {.name = "shop.foreign", .scope = EV_SCOPE_FOREIGN, .entries = &other, .entry_count = 1};
static const ev_subsystem subsystem = {.name = "desk", .catalog = &catalog, .instances = &instance, .instance_count = 1};
static const ev_system shop = {.name = "shop", .subsystems = &subsystem, .subsystem_count = 1, .foreign = &foreign,
                               .shared = &shared, .shared_count = 1, .inputs = &input, .input_count = 1,
                               .outlets = &outlet, .outlet_count = 1};
static const ev_system *const systems[] = {&shop};
static const ev_application test_application = {.name = "shop", .systems = systems, .system_count = 1, .routes = &route,
                                                .route_count = 1, .retired = &retired, .retired_count = 1};

static void t_r1_no_application_binds_a_measurement(ctest_t *test) {
    for (size_t index = 0; index < sizeof declared / sizeof declared[0]; index++) {
        CHECK(test, declared[index]->system_count > 0);
        CHECK(test, measure_apart_bound(declared[index]) == NULL);
    }
}

static void t_a_test_application_that_binds_one_is_found_in_every_place(ctest_t *test) {
    clear_places();
    CHECK(test, measure_apart_bound(&test_application) == NULL);
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        clear_places();
        *places[index] = &measure_step_entry;
        CHECK(test, measure_apart_bound(&test_application) == &measure_step_entry);
    }
}

static void t_every_measurement_is_found(ctest_t *test) {
    for (uint16_t index = 0; index < measure_library.entry_count; index++) {
        clear_places();
        input.entry = measure_library.entries[index];
        CHECK(test, measure_apart_bound(&test_application) == measure_library.entries[index]);
    }
}

CTEST_SUITE("measure_apart",
            {"r1_no_application_binds_a_measurement", t_r1_no_application_binds_a_measurement},
            {"a_test_application_that_binds_one_is_found_in_every_place", t_a_test_application_that_binds_one_is_found_in_every_place},
            {"every_measurement_is_found", t_every_measurement_is_found})
