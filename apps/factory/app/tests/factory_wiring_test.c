#include "apps/factory/app/factory_app.h"
#include "ctest/ctest.h"
#include "lib/drv/root/tests/clockbind.h"

static void t_factory_bindings_cover_front_clock(ctest_t *test) {
    clockbind_table table = {
        .application = &factory_application,
        .bindings = factory_bindings,
        .count = FACTORY_BINDINGS,
    };
    clockbind_gap gap = {0};
    CHECK_EQ_U64(test, factory_bindings[0].driver, ROOT_DRIVER_SOCKET);
    CHECK_EQ_U64(test, factory_application.system_count, 2);
    CHECK_EQ_U64(test, factory_application.route_count, FACTORY_ROUTES);
    CHECK(test, !clockbind_wake_gap(&table, &gap));
    CHECK(test, !clockbind_refusal_gap(&table, &gap));
}

CTEST_SUITE("factory_wiring", {"factory_bindings_cover_front_clock", t_factory_bindings_cover_front_clock})
