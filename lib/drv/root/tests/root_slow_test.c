#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static root_driver_spec odd_table[ROOT_SLOTS + 1];

static const char *const SLOT_NAMES[ROOT_SLOTS] = {
    "clock", "console", "blobs", "https", "drop", "media", "exports", "socket",
};

static bool loop_started(const root_driver_spec *drivers, uint8_t count) {
    root_crew crew = {.world = &fx_world, .memory = &fx_memory, .program = "demo"};
    root_fx_reset();
    fx_memory.drivers = drivers;
    fx_memory.driver_count = count;
    return root_loop_init(&crew);
}

static const fx_line *slow_line_of(uint8_t slot, uint32_t millis) {
    const drvloop_slow_port *slow = &fx_memory.loop.slow;
    fx_lines_reset();
    if (slow->say != NULL) slow->say(slow->context, slot, millis);
    return fx_line_count() == 1 ? fx_line_at(0) : NULL;
}

static bool line_names(uint8_t slot, const char *name) {
    static const char START[] = "demo: slow turn: ";
    const fx_line *line = slow_line_of(slot, 51);
    size_t named = strlen(name);
    if (line == NULL || line->error || strncmp(line->text, START, sizeof START - 1u) != 0) return false;
    if (strncmp(line->text + sizeof START - 1u, name, named) != 0) return false;
    return strcmp(line->text + sizeof START - 1u + named, " 51 ms") == 0;
}

static void t_a_slow_turn_is_one_line_with_the_driver_and_the_time(ctest_t *test) {
    const fx_line *line;
    CHECK(test, loop_started(NULL, 0));
    line = slow_line_of(ROOT_SLOT_HTTPS, 1234);
    CHECK(test, line != NULL);
    if (line != NULL) CHECK_EQ_STR(test, line->text, "demo: slow turn: https 1234 ms");
}

static void t_the_split_of_an_exchange_stands_behind_https_alone(ctest_t *test) {
    const fx_line *line;
    CHECK(test, loop_started(NULL, 0));
    fx_memory.counter.spent = (root_spent){{1, 20, 300, 4000000000}};
    line = slow_line_of(ROOT_SLOT_HTTPS, 1234);
    CHECK(test, line != NULL);
    if (line != NULL) {
        CHECK_EQ_STR(test, line->text, "demo: slow turn: https 1234 ms (look-up 1, connect 20, handshake 300, answer 4000000000)");
    }
    for (uint8_t slot = 0; slot < ROOT_SLOTS; slot++) {
        CHECK(test, line_names(slot, SLOT_NAMES[slot]) == (slot != ROOT_SLOT_HTTPS));
    }
    for (uint8_t part = 0; part < ROOT_SPENT_PARTS; part++) {
        fx_memory.counter.spent = (root_spent){{0}};
        CHECK(test, line_names(ROOT_SLOT_HTTPS, "https"));
        fx_memory.counter.spent.millis[part] = 1;
        CHECK(test, !line_names(ROOT_SLOT_HTTPS, "https"));
    }
}

static void t_every_built_in_driver_is_named(ctest_t *test) {
    CHECK(test, loop_started(NULL, 0));
    for (uint8_t slot = 0; slot < ROOT_SLOTS; slot++) CHECK(test, line_names(slot, SLOT_NAMES[slot]));
}

static void t_with_hooks_the_hooks_driver_and_the_socket_are_named(ctest_t *test) {
    root_crew crew = {.world = &fx_world, .memory = &fx_memory, .program = "demo"};
    root_fx_reset();
    fx_memory.hooks.planned = true;
    CHECK(test, root_loop_init(&crew));
    CHECK(test, line_names(7, "hooks"));
    CHECK(test, line_names(8, "socket"));
}

static void t_a_driver_of_the_application_is_named_by_its_number(ctest_t *test) {
    uint8_t count = 0;
    const root_driver_spec *built_in = root_default_drivers(&count);
    CHECK_EQ_U64(test, count, 8);
    memcpy(odd_table, built_in, sizeof(root_driver_spec) * ROOT_SLOTS);
    odd_table[8] = odd_table[7];
    odd_table[8].driver_id = 14;
    odd_table[8].slot = 8;
    CHECK(test, loop_started(odd_table, 9));
    CHECK(test, line_names(8, "driver-14"));
    odd_table[8].driver_id = ROOT_DRIVER_KEYS;
    CHECK(test, loop_started(odd_table, 9));
    CHECK(test, line_names(8, "keys"));
    odd_table[8].driver_id = ROOT_DRIVER_PAGES;
    CHECK(test, loop_started(odd_table, 9));
    CHECK(test, line_names(8, "pages"));
    odd_table[8].driver_id = ROOT_DRIVER_LINE;
    CHECK(test, loop_started(odd_table, 9));
    CHECK(test, line_names(8, "line"));
}

CTEST_SUITE("root_slow",
            {"a_slow_turn_is_one_line_with_the_driver_and_the_time", t_a_slow_turn_is_one_line_with_the_driver_and_the_time},
            {"the_split_of_an_exchange_stands_behind_https_alone", t_the_split_of_an_exchange_stands_behind_https_alone},
            {"every_built_in_driver_is_named", t_every_built_in_driver_is_named},
            {"with_hooks_the_hooks_driver_and_the_socket_are_named", t_with_hooks_the_hooks_driver_and_the_socket_are_named},
            {"a_driver_of_the_application_is_named_by_its_number", t_a_driver_of_the_application_is_named_by_its_number})
