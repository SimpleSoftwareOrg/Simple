#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_file.h"
#include "ctest/ctest.h"

static void t_both_forms_have_the_same_systems_in_the_same_order(ctest_t *test) {
    const ev_application *file = club_file_host.application;
    CHECK_EQ_STR(test, file->name, club_application.name);
    CHECK_EQ_U64(test, file->system_count, club_application.system_count);
    for (uint16_t place = 0; place < CLUB_SYSTEMS; place++) {
        CHECK_EQ_STR(test, file->systems[place]->name, club_application.systems[place]->name);
        CHECK(test, file->systems[place] != club_application.systems[place]);
    }
    CHECK(test, file->routes == club_application.routes);
    CHECK_EQ_U64(test, file->route_count, club_application.route_count);
}

static void t_the_file_asks_for_the_room_that_the_program_has(ctest_t *test) {
    CHECK_EQ_U64(test, club_file_host.scratch_bytes, club_host.scratch_bytes);
    CHECK_EQ_U64(test, club_file_host.group_bytes, club_host.group_bytes);
    CHECK_EQ_U64(test, club_file_host.window_bytes, club_host.window_bytes);
    CHECK_EQ_U64(test, club_file_host.block_bytes, club_host.block_bytes);
    CHECK_EQ_U64(test, club_file_host.group_steps, club_host.group_steps);
    CHECK(test, club_file_host.wait_kinds == club_host.wait_kinds);
    CHECK_EQ_U64(test, club_file_host.wait_kind_count, club_host.wait_kind_count);
}

static void t_the_file_brings_no_memory(ctest_t *test) {
    CHECK(test, club_file_host.memory.bytes == NULL && club_file_host.memory.size == 0);
    CHECK(test, club_file_host.scratch == NULL && club_file_host.head_rows == NULL);
    CHECK_EQ_U64(test, club_file_host.head_cap, club_host.head_cap);
    CHECK(test, club_file_host.tables.kinds == NULL && club_file_host.tables.refs == NULL && club_file_host.tables.instances == NULL);
}

static void t_every_other_field_is_the_same(ctest_t *test) {
    static evhost_config expected;
    const unsigned char *left = (const unsigned char *)&expected;
    const unsigned char *right = (const unsigned char *)&club_file_host;
    size_t place = 0;
    memcpy(&expected, &club_host, sizeof expected);
    expected.application = club_file_host.application;
    expected.tables = (evplan_tables){0};
    expected.memory = (evhost_memory){0};
    expected.scratch = NULL;
    expected.head_rows = NULL;
    while (place < sizeof expected && left[place] == right[place]) place++;
    CHECK_EQ_U64(test, place, sizeof expected);
}

CTEST_SUITE("club_file", {"both_forms_have_the_same_systems_in_the_same_order", t_both_forms_have_the_same_systems_in_the_same_order},
            {"the_file_asks_for_the_room_that_the_program_has", t_the_file_asks_for_the_room_that_the_program_has},
            {"the_file_brings_no_memory", t_the_file_brings_no_memory},
            {"every_other_field_is_the_same", t_every_other_field_is_the_same}, )
