#include "systems/demo_shop/system/shop_system.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"
#include "systems/demo_shop/till/orders/orders.h"
#include "systems/demo_shop/till/payments/payments.h"

static orders_state shop_orders_state;
static payments_state shop_payments_state;
static outcall_state shop_outcall_state;
static const outcall_state shop_outcall_initial = {.blobs = {.system = SHOP_SYSTEM_NUMBER}};

static const ev_instance shop_till_instances[] = {
    {.module = &orders_module, .state = &shop_orders_state, .state_bytes = sizeof shop_orders_state},
    {.module = &payments_module, .state = &shop_payments_state, .state_bytes = sizeof shop_payments_state},
    {.module = &outcall_module, .state = &shop_outcall_state, .initial = &shop_outcall_initial,
     .state_bytes = sizeof shop_outcall_state},
};

static const ev_subsystem shop_subsystems[] = {
    {.name = "till", .catalog = &till_catalog, .instances = shop_till_instances,
     .instance_count = sizeof shop_till_instances / sizeof shop_till_instances[0]},
};

static const ev_kind_ref shop_inputs[] = {
    {TILL_ASK, &till_ask_entry},
    {TILL_CLOCK_TICK, &clock_tick_entry},
    {TILL_OUTCALL_ANSWERED, &outcall_answered_entry},
    {TILL_IO_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref shop_outlets[] = {
    {TILL_ANSWER, &till_answer_entry},
    {TILL_OUTCALL_REQUEST, &outcall_request_entry},
    {TILL_CLOCK_WAKE, &clock_wake_entry},
};

const ev_system shop_system = {
    .name = "shop",
    .subsystems = shop_subsystems,
    .subsystem_count = sizeof shop_subsystems / sizeof shop_subsystems[0],
    .inputs = shop_inputs,
    .input_count = sizeof shop_inputs / sizeof shop_inputs[0],
    .outlets = shop_outlets,
    .outlet_count = sizeof shop_outlets / sizeof shop_outlets[0],
    .step_bytes = SHOP_SYSTEM_STEP_BYTES,
    .inbox_bytes = SHOP_SYSTEM_INBOX_BYTES,
    .inbox_inputs = 16,
};
