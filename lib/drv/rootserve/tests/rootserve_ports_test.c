#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/rootserve/rootserve.h"

enum { MEDIA = 0, HOOKS, KEYS, PAGES, LINE, PORTS, FIRST_HANDLE = 10 };

static root_memory memory;
static root_world world;
static plis_t listeners[PORTS];
static uint32_t closed[PORTS];
static uint32_t said;
static int64_t next_handle;

static int64_t opened(void *context) {
    (void)context;
    return next_handle++;
}

static int64_t is_fine(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t binds(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)address;
    (void)port;
    return 0;
}

static int64_t listens(void *context, int handle, int backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    return 0;
}

static int64_t named(void *context, int handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = 1;
    return 0;
}

static int64_t closes(void *context, int handle) {
    (void)context;
    closed[handle - FIRST_HANDLE]++;
    return 0;
}

static plis_sys_t system_of_test(void) {
    plis_sys_t made = plis_sys_libc;
    made.socket = opened;
    made.reuse_addr = is_fine;
    made.bind = binds;
    made.listen = listens;
    made.getsockname = named;
    made.close = closes;
    return made;
}

static void say(void *context, const root_said *line) {
    (void)context;
    said += line->error ? 1 : 0;
}

static bool all_listen(void) {
    static plis_sys_t made;
    made = system_of_test();
    next_handle = FIRST_HANDLE;
    said = 0;
    for (uint32_t index = 0; index < PORTS; index++) {
        uint16_t port = 0;
        closed[index] = 0;
        if (!plis_init(&listeners[index], &made, NULL) || plis_listen(&listeners[index], &port) != PLIS_OK) return false;
    }
    world = (root_world){.say = say, .media_listener = &listeners[MEDIA], .hooks_listener = &listeners[HOOKS],
                         .keys_listener = &listeners[KEYS], .pages_listener = &listeners[PAGES],
                         .line_listener = &listeners[LINE]};
    memory.media.listening = false;
    memory.hooks.listening = false;
    memory.keys.listening = false;
    memory.pages.listening = false;
    memory.pageline.listening = false;
    return true;
}

static root_crew crew_now(void) {
    return (root_crew){.world = &world, .memory = &memory, .program = "demo"};
}

static bool are_closed(const uint32_t wanted[PORTS]) {
    for (uint32_t index = 0; index < PORTS; index++) {
        if (closed[index] != wanted[index] || plis_is_listening(&listeners[index]) != (wanted[index] == 0)) return false;
    }
    return true;
}

static void t_what_the_next_one_does_not_serve_is_closed(ctest_t *test) {
    static const uint32_t all[PORTS] = {1, 1, 1, 1, 1};
    static root_ports left;
    const root_crew crew = crew_now();
    CHECK(test, all_listen());
    left.held = (root_held){.media = true, .hooks = true, .keys = true, .pages = true, .line = true};
    root_ports_take(&crew, &left);
    CHECK(test, are_closed(all) && said == 0);
}

static void t_what_the_next_one_serves_stays_open(ctest_t *test) {
    static const uint32_t two[PORTS] = {1, 1, 0, 0, 0};
    static root_ports left;
    const root_crew crew = crew_now();
    CHECK(test, all_listen());
    memory.keys.listening = true;
    memory.pages.listening = true;
    memory.pageline.listening = true;
    left.held = (root_held){.media = true, .hooks = true, .keys = true, .pages = true, .line = true};
    root_ports_take(&crew, &left);
    CHECK(test, are_closed(two) && said == 0);
}

static void t_the_way_back_closes_only_what_the_failed_one_opened(ctest_t *test) {
    static const uint32_t pages[PORTS] = {0, 0, 0, 1, 1};
    const root_crew crew = crew_now();
    CHECK(test, all_listen());
    memory.media.listening = true;
    memory.keys.listening = true;
    memory.pages.listening = true;
    memory.pageline.listening = true;
    root_ports_undo(&crew, (root_held){.media = true, .hooks = true, .keys = true});
    CHECK(test, are_closed(pages) && said == 0);
}

static void t_a_listener_that_was_closed_already_is_told(ctest_t *test) {
    const root_crew crew = crew_now();
    CHECK(test, all_listen());
    memory.hooks.listening = true;
    CHECK(test, plis_close(&listeners[HOOKS]) == PLIS_OK);
    root_ports_undo(&crew, (root_held){.media = true});
    CHECK_EQ_U64(test, said, 1);
}

CTEST_SUITE("rootserve_ports", {"what_the_next_one_does_not_serve_is_closed", t_what_the_next_one_does_not_serve_is_closed},
            {"what_the_next_one_serves_stays_open", t_what_the_next_one_serves_stays_open},
            {"the_way_back_closes_only_what_the_failed_one_opened", t_the_way_back_closes_only_what_the_failed_one_opened},
            {"a_listener_that_was_closed_already_is_told", t_a_listener_that_was_closed_already_is_told})
