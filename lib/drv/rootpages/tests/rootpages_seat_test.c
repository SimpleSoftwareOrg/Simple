#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootserve/rootserve.h"

enum { ROWS = 16, WITH_KEYS = 1, WITH_PAGES = 2, WITH_HOOKS = 4 };

static root_memory seat_memory;
static root_world seat_world;
static uint32_t seat_said;
static root_driver_spec seat_rows[ROWS];

static void seat_say(void *context, const root_said *line) {
    (void)context;
    (void)line;
    seat_said++;
}

static root_crew seat_crew(uint32_t choice) {
    memset(&seat_memory, 0, sizeof seat_memory);
    seat_said = 0;
    seat_world.say = seat_say;
    seat_memory.keys.planned = (choice & WITH_KEYS) != 0;
    seat_memory.pages.planned = (choice & WITH_PAGES) != 0;
    seat_memory.hooks.planned = (choice & WITH_HOOKS) != 0;
    return (root_crew){.world = &seat_world, .memory = &seat_memory, .program = "demo"};
}

static const root_driver_spec *seat_table(uint32_t choice, uint8_t *count) {
    root_crew crew = seat_crew(choice);
    const root_driver_spec *drivers = root_active_drivers(&seat_memory, count);
    root_keys_seat(&crew, drivers, *count);
    drivers = root_active_drivers(&seat_memory, count);
    root_pages_seat(&crew, drivers, *count);
    return root_active_drivers(&seat_memory, count);
}

static uint8_t seat_of(const root_driver_spec *drivers, uint8_t count, uint8_t driver_id) {
    uint8_t slot = UINT8_MAX;
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id != driver_id) continue;
        if (slot != UINT8_MAX) return UINT8_MAX;
        slot = drivers[index].slot;
    }
    return slot;
}

static void check_table(ctest_t *test, uint32_t choice) {
    uint8_t count = 0;
    const root_driver_spec *drivers = seat_table(choice, &count);
    uint32_t more = ((choice & WITH_KEYS) != 0) + ((choice & WITH_PAGES) != 0) + ((choice & WITH_HOOKS) != 0);
    CHECK_EQ_U64(test, count, 8 + more);
    CHECK(test, root_drivers_sound(drivers, count));
    CHECK_EQ_U64(test, seat_of(drivers, count, ROOT_DRIVER_CLOCK), 0);
    CHECK_EQ_U64(test, seat_of(drivers, count, ROOT_DRIVER_SOCKET), count - 1u);
    CHECK_EQ_U64(test, seat_of(drivers, count, 11), (choice & WITH_PAGES) != 0 ? count - 2u : UINT8_MAX);
    CHECK_EQ_U64(test, seat_of(drivers, count, 10) != UINT8_MAX, (choice & WITH_KEYS) != 0);
    CHECK_EQ_U64(test, seat_of(drivers, count, 9) != UINT8_MAX, (choice & WITH_HOOKS) != 0);
    CHECK_EQ_U64(test, seat_said, 0);
}

static void t_all_eight_driver_tables_are_right(ctest_t *test) {
    for (uint32_t choice = 0; choice < 8; choice++) check_table(test, choice);
}

static void t_without_a_plan_the_table_is_the_old_one(ctest_t *test) {
    uint8_t count = 0;
    uint8_t old_count = 0;
    const root_driver_spec *old = root_default_drivers(&old_count);
    CHECK(test, seat_table(0, &count) == old && count == old_count);
    CHECK(test, seat_table(WITH_KEYS, &count) == seat_memory.keys.table);
    CHECK_EQ_U64(test, seat_memory.pages.table_count, 0);
}

static void seat_fill(uint8_t count) {
    memset(seat_rows, 0, sizeof seat_rows);
    for (uint32_t index = 0; index < count; index++) {
        seat_rows[index].driver_id = (100u + index) & UINT8_MAX;
        seat_rows[index].slot = index & UINT8_MAX;
    }
}

static void t_a_full_table_has_no_page_server_and_one_line(ctest_t *test) {
    root_crew crew = seat_crew(WITH_PAGES);
    seat_fill(16);
    root_pages_seat(&crew, seat_rows, 16);
    CHECK_EQ_U64(test, seat_memory.pages.table_count, 0);
    CHECK(test, !seat_memory.pages.planned);
    CHECK_EQ_U64(test, seat_said, 1);
    crew = seat_crew(WITH_PAGES);
    root_pages_seat(&crew, seat_rows, 15);
    CHECK_EQ_U64(test, seat_memory.pages.table_count, 16);
    CHECK_EQ_U64(test, seat_said, 0);
}

static void t_a_table_with_driver_11_has_no_page_server(ctest_t *test) {
    root_crew crew = seat_crew(WITH_PAGES);
    seat_fill(8);
    seat_rows[3].driver_id = 11;
    root_pages_seat(&crew, seat_rows, 8);
    CHECK(test, !seat_memory.pages.planned);
    CHECK_EQ_U64(test, seat_said, 1);
}

static void t_no_kind_can_be_bound_to_the_pages(ctest_t *test) {
    uint8_t count = 0;
    static const ev_system system = {.name = "front"};
    root_wish wish = {.system = 0, .kind = 32, .slot = 7};
    CHECK(test, seat_table(WITH_PAGES, &count) != NULL);
    CHECK(test, !seat_memory.pages.table[8].wire(&seat_memory.wiring, &system, &wish));
    CHECK_EQ_U64(test, seat_memory.wiring.binding_count, 0);
}

static void t_a_page_server_that_did_not_start_has_an_idle_driver(ctest_t *test) {
    root_crew crew = seat_crew(WITH_PAGES);
    drv idle;
    seat_fill(8);
    root_pages_seat(&crew, seat_rows, 8);
    idle = seat_memory.pages.table[8].port(&crew);
    CHECK_EQ_U64(test, idle.ops->idle_ms(idle.self), UINT32_MAX);
    seat_memory.pages.served = true;
    CHECK(test, seat_memory.pages.table[8].port(&crew).self == &seat_memory.pages.server);
}

CTEST_SUITE("rootpages_seat",
            {"all_eight_driver_tables_are_right", t_all_eight_driver_tables_are_right},
            {"without_a_plan_the_table_is_the_old_one", t_without_a_plan_the_table_is_the_old_one},
            {"a_full_table_has_no_page_server_and_one_line", t_a_full_table_has_no_page_server_and_one_line},
            {"a_table_with_driver_11_has_no_page_server", t_a_table_with_driver_11_has_no_page_server},
            {"no_kind_can_be_bound_to_the_pages", t_no_kind_can_be_bound_to_the_pages},
            {"a_page_server_that_did_not_start_has_an_idle_driver", t_a_page_server_that_did_not_start_has_an_idle_driver})
