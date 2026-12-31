#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static drv many_drivers[DRVLOOP_DRIVERS + 1];
static drv_binding many_bindings[193];

static drvloop_config with_drivers(uint8_t count) {
    drvloop_config config = fx_loop_config();
    for (uint8_t index = 0; index < count; index++) many_drivers[index] = fake_port(&fake_drivers[0]);
    config.drivers = many_drivers;
    config.driver_count = count;
    config.binding_count = 0;
    return config;
}

static void t_sixteen_drivers_fit_and_seventeen_are_refused(ctest_t *test) {
    drvloop_config config;
    loop_fx_reset();
    config = with_drivers(DRVLOOP_DRIVERS);
    CHECK(test, drvloop_init(&fx_loop, &config));
    config = with_drivers(DRVLOOP_DRIVERS + 1);
    CHECK(test, !drvloop_init(&fx_loop, &config));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_ARG);
}

static drvloop_config with_bindings(uint16_t count) {
    drvloop_config config = fx_loop_config();
    for (uint16_t index = 0; index < count; index++) {
        many_bindings[index] = (drv_binding){.system = (uint16_t)(index % EV_MAX_SYSTEMS),
                                             .kind = (uint16_t)(index / EV_MAX_SYSTEMS), .driver = 1};
    }
    config.bindings = many_bindings;
    config.binding_count = count;
    return config;
}

static void t_one_hundred_ninety_two_bindings_fit_and_one_more_is_refused(ctest_t *test) {
    drvloop_config config;
    loop_fx_reset();
    config = with_bindings(192);
    CHECK(test, drvloop_init(&fx_loop, &config));
    config = with_bindings(193);
    CHECK(test, !drvloop_init(&fx_loop, &config));
}

static bool init_with(drvloop_config config) {
    return drvloop_init(&fx_loop, &config);
}

static void t_a_bad_port_or_table_is_refused(ctest_t *test) {
    drvloop_config config;
    loop_fx_reset();
    CHECK(test, !drvloop_init(NULL, NULL));
    CHECK(test, !drvloop_init(&fx_loop, NULL));
    config = fx_loop_config();
    config.host = NULL;
    CHECK(test, !init_with(config));
    config = fx_loop_config();
    config.mono.ops = NULL;
    CHECK(test, !init_with(config));
    config = fx_loop_config();
    config.drivers = NULL;
    CHECK(test, !init_with(config));
    config = fx_loop_config();
    config.bindings = NULL;
    CHECK(test, !init_with(config));
}

static bool stub_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t stub_idle(const void *self) {
    (void)self;
    return DRVLOOP_WAIT_MAX_MS;
}

static void stub_turn(void *self, const drv_turn *turn) {
    (void)self;
    (void)turn;
}

static bool stub_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops missing_ops[4] = {
    {.idle_ms = stub_idle, .turn = stub_turn, .busy = stub_busy},
    {.take = stub_take, .turn = stub_turn, .busy = stub_busy},
    {.take = stub_take, .idle_ms = stub_idle, .busy = stub_busy},
    {.take = stub_take, .idle_ms = stub_idle, .turn = stub_turn},
};

static void t_a_driver_without_every_function_is_refused(ctest_t *test) {
    drvloop_config config;
    drv broken[1];
    loop_fx_reset();
    config = fx_loop_config();
    config.drivers = broken;
    config.driver_count = 1;
    config.binding_count = 0;
    broken[0] = (drv){.self = &fake_drivers[0], .ops = NULL};
    CHECK(test, !init_with(config));
    for (size_t index = 0; index < sizeof missing_ops / sizeof missing_ops[0]; index++) {
        broken[0].ops = &missing_ops[index];
        CHECK(test, !init_with(config));
    }
    broken[0] = fake_port(&fake_drivers[0]);
    CHECK(test, init_with(config));
}

static void t_a_binding_to_a_missing_driver_or_system_is_refused(ctest_t *test) {
    drvloop_config config;
    loop_fx_reset();
    fx_settings.bindings[0].driver = FIXTURE_DRIVERS;
    config = fx_loop_config();
    CHECK(test, !init_with(config));
    loop_fx_reset();
    fx_settings.bindings[0].system = EV_MAX_SYSTEMS;
    config = fx_loop_config();
    CHECK(test, !init_with(config));
    loop_fx_reset();
    fx_settings.bindings[0].system = EV_MAX_SYSTEMS - 1;
    config = fx_loop_config();
    CHECK(test, init_with(config));
}

static void t_a_binding_given_twice_is_refused(ctest_t *test) {
    drvloop_config config;
    loop_fx_reset();
    fx_settings.bindings[fx_settings.binding_count++] = fx_settings.bindings[0];
    config = fx_loop_config();
    CHECK(test, !init_with(config));
    loop_fx_reset();
    fx_settings.bindings[fx_settings.binding_count] = fx_settings.bindings[0];
    fx_settings.bindings[fx_settings.binding_count++].driver = 1;
    config = fx_loop_config();
    CHECK(test, init_with(config));
}

static void t_an_empty_loop_is_valid(ctest_t *test) {
    drvloop_config config;
    loop_fx_reset();
    config = fx_loop_config();
    config.driver_count = 0;
    config.binding_count = 0;
    config.drivers = NULL;
    config.bindings = NULL;
    CHECK(test, init_with(config));
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), DRVLOOP_WAIT_MAX_MS);
}

static void t_a_loop_never_initialised_answers_arg(ctest_t *test) {
    evhost_delivery delivery;
    memset(&fx_loop, 0, sizeof fx_loop);
    memset(&delivery, 0, sizeof delivery);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_ARG);
    CHECK_EQ_I64(test, drvloop_turn(NULL), DRVLOOP_ARG);
    CHECK_EQ_U64(test, drvloop_wait_ms(NULL), 0);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 0);
    CHECK(test, !drvloop_deliver(NULL, &delivery));
    CHECK(test, !drvloop_deliver(&(evhost_outlet){.context = NULL}, &delivery));
    CHECK(test, !drvloop_deliver(&(evhost_outlet){.context = &fx_loop}, &delivery));
    CHECK(test, !drvloop_take(NULL, &delivery));
}

CTEST_SUITE("drvloop_init", {"sixteen_drivers_fit_and_seventeen_are_refused", t_sixteen_drivers_fit_and_seventeen_are_refused},
            {"one_hundred_ninety_two_bindings_fit_and_one_more_is_refused",
             t_one_hundred_ninety_two_bindings_fit_and_one_more_is_refused},
            {"a_bad_port_or_table_is_refused", t_a_bad_port_or_table_is_refused},
            {"a_driver_without_every_function_is_refused", t_a_driver_without_every_function_is_refused},
            {"a_binding_to_a_missing_driver_or_system_is_refused", t_a_binding_to_a_missing_driver_or_system_is_refused},
            {"a_binding_given_twice_is_refused", t_a_binding_given_twice_is_refused},
            {"an_empty_loop_is_valid", t_an_empty_loop_is_valid},
            {"a_loop_never_initialised_answers_arg", t_a_loop_never_initialised_answers_arg})
