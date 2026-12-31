#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootkeys/rootkeys.h"

enum { SEATS = 16 };

static root_memory memory;
static root_world world;
static uint32_t said;
static root_driver_spec rows[SEATS];

static void count_line(void *context, const root_said *line) {
    (void)context;
    (void)line;
    said++;
}

static root_crew prepared(uint8_t count) {
    memset(&memory, 0, sizeof memory);
    memset(rows, 0, sizeof rows);
    for (uint8_t index = 0; index < count; index++) {
        rows[index] = (root_driver_spec){.driver_id = (uint8_t)(100u + index), .slot = (uint8_t)(count - 1u - index)};
    }
    said = 0;
    world.say = count_line;
    memory.keys.planned = true;
    return (root_crew){.world = &world, .memory = &memory, .program = "demo"};
}

static void t_the_socket_stays_last_and_the_page_sits_before_it(ctest_t *test) {
    root_crew crew = prepared(8);
    root_keys_seat(&crew, rows, 8);
    CHECK_EQ_U64(test, memory.keys.table_count, 9);
    CHECK_EQ_U64(test, memory.keys.table[0].slot, 8);
    CHECK_EQ_U64(test, memory.keys.table[0].driver_id, 100);
    CHECK_EQ_U64(test, memory.keys.table[1].slot, 6);
    CHECK_EQ_U64(test, memory.keys.table[7].slot, 0);
    CHECK_EQ_U64(test, memory.keys.table[8].slot, 7);
    CHECK_EQ_U64(test, memory.keys.table[8].driver_id, 10);
    CHECK_EQ_U64(test, said, 0);
}

static void t_without_a_plan_the_table_is_untouched(ctest_t *test) {
    root_crew crew = prepared(8);
    memory.keys.planned = false;
    root_keys_seat(&crew, rows, 8);
    CHECK_EQ_U64(test, memory.keys.table_count, 0);
    CHECK_EQ_U64(test, said, 0);
}

static void t_a_full_table_has_no_page_and_one_line(ctest_t *test) {
    root_crew crew = prepared(16);
    root_keys_seat(&crew, rows, 16);
    CHECK_EQ_U64(test, memory.keys.table_count, 0);
    CHECK(test, !memory.keys.planned);
    CHECK_EQ_U64(test, said, 1);
    crew = prepared(15);
    root_keys_seat(&crew, rows, 15);
    CHECK_EQ_U64(test, memory.keys.table_count, 16);
}

static void t_a_table_with_the_same_driver_number_has_no_page(ctest_t *test) {
    root_crew crew = prepared(8);
    rows[3].driver_id = 10;
    root_keys_seat(&crew, rows, 8);
    CHECK(test, !memory.keys.planned);
    CHECK_EQ_U64(test, said, 1);
}

static void t_nothing_can_be_bound_to_the_page(ctest_t *test) {
    root_crew crew = prepared(8);
    root_wish wish = {.system = 0, .kind = 32, .slot = 7};
    static const ev_system system = {.name = "front"};
    root_keys_seat(&crew, rows, 8);
    CHECK(test, !memory.keys.table[8].wire(&memory.wiring, &system, &wish));
    CHECK_EQ_U64(test, memory.wiring.binding_count, 0);
}

static void t_a_page_that_does_not_listen_has_an_idle_driver(ctest_t *test) {
    root_crew crew = prepared(8);
    drv idle;
    root_keys_seat(&crew, rows, 8);
    idle = memory.keys.table[8].port(&crew);
    CHECK_EQ_U64(test, idle.ops->idle_ms(idle.self), UINT32_MAX);
    CHECK(test, idle.inlet == NULL);
    memory.keys.listening = true;
    CHECK(test, memory.keys.table[8].port(&crew).self == &memory.keys.server);
}

CTEST_SUITE("rootkeys_seat",
            {"the_socket_stays_last_and_the_page_sits_before_it", t_the_socket_stays_last_and_the_page_sits_before_it},
            {"without_a_plan_the_table_is_untouched", t_without_a_plan_the_table_is_untouched},
            {"a_full_table_has_no_page_and_one_line", t_a_full_table_has_no_page_and_one_line},
            {"a_table_with_the_same_driver_number_has_no_page", t_a_table_with_the_same_driver_number_has_no_page},
            {"nothing_can_be_bound_to_the_page", t_nothing_can_be_bound_to_the_page},
            {"a_page_that_does_not_listen_has_an_idle_driver", t_a_page_that_does_not_listen_has_an_idle_driver})
