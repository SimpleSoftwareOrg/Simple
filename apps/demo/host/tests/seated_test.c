#include <string.h>

#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/served_run.h"
#include "apps/demo/root/demo_root.h"
#include "ctest/ctest.h"

static served_run linked;
static served_run seated;
static rootapp application;

static void t_a_seated_application_does_what_the_linked_one_does(ctest_t *test) {
    CHECK_EQ_STR(test, served_run_take(&linked, &demo_root_config), "served");
    CHECK_EQ_STR(test, served_run_seat(&application, &simple_application, &demo_rooms[0]), "ready");
    CHECK_EQ_STR(test, served_run_take(&seated, &application.config), "served");
    CHECK(test, linked.counted && seated.counted);
    CHECK_EQ_STR(test, seated.hello, linked.hello);
    CHECK_EQ_MEM(test, seated.wires, seated.wire_bytes, linked.wires, linked.wire_bytes);
    CHECK_EQ_U64(test, seated.event_bytes, linked.event_bytes);
    CHECK(test, memcmp(seated.events, linked.events, linked.event_bytes) == 0);
}

CTEST_SUITE("seated", {"a_seated_application_does_what_the_linked_one_does", t_a_seated_application_does_what_the_linked_one_does})
