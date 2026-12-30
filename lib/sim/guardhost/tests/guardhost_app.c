#include "lib/sim/guardhost/tests/guardhost_app.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/testfit/testfit.h"

stepguard_state guardhost_guard;

static bool ticks_are_refused;
static const stepguard_state initial = {.rule = {.limit = STEPGUARD_LIMIT}};

void guardhost_refuse_ticks(bool refuse) {
    ticks_are_refused = refuse;
}

static const ev_field ask_fields[] = {{.name = "number", .scalar = EV_U64, .count = 1}};
static const ev_entry ask_entry = {.name = "till.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(guardhost_ask), .fields = ask_fields, .field_count = 1};

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    testfit_sure(ev_reserve(out, GUARDHOST_WAKE, CLOCK_WAKE_BYTES) == NULL);
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    if (ticks_are_refused) on_ask(view, head, payload, out);
}

static const ev_handler refuser_handlers[] = {
    {.kind = GUARDHOST_ASK, .least = sizeof(guardhost_ask), .entry = &ask_entry, .handle = on_ask},
    {.kind = GUARDHOST_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .handle = on_tick},
};
static const ev_module refuser_module = {.name = "till.refuser", .handlers = refuser_handlers, .handler_count = 2};

static const ev_entry *const entries[] = {&stepguard_many_entry, &stepguard_quiet_entry, &clock_tick_entry,
                                          &clock_wake_entry, &ask_entry};
static const ev_catalog *const libraries[] = {&stepguard_library, &clock_library};
static const ev_catalog catalog = {.name = "shop.till", .scope = 1, .entries = entries,
                                   .entry_count = sizeof entries / sizeof entries[0], .libraries = libraries, .library_count = 2};
static const ev_instance instances[] = {
    {.module = &stepguard_module, .state = &guardhost_guard, .initial = &initial, .state_bytes = sizeof guardhost_guard},
    {.module = &refuser_module},
};
static const ev_subsystem subsystem = {.name = "till", .catalog = &catalog, .instances = instances, .instance_count = 2};
static const ev_kind_ref inputs[] = {{GUARDHOST_TICK, &clock_tick_entry}, {GUARDHOST_ASK, &ask_entry}};
static const ev_kind_ref outlets[] = {{GUARDHOST_WAKE, &clock_wake_entry}};
static const ev_system shop = {.name = "shop", .subsystems = &subsystem, .subsystem_count = 1, .inputs = inputs,
                               .input_count = 2, .outlets = outlets, .outlet_count = 1, .step_bytes = GUARDHOST_STEP_BYTES,
                               .inbox_bytes = GUARDHOST_STEP_BYTES, .inbox_inputs = GUARDHOST_INBOX_INPUTS};
static const ev_system *const systems[] = {&shop};

const ev_application guardhost_application = {.name = "guardhost", .systems = systems, .system_count = 1};
