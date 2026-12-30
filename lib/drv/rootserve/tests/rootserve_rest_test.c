#include <stdbool.h>

#include "ctest/ctest.h"
#include "lib/drv/rootserve/rootserve.h"

static root_memory memory;
static bool pressed;

static bool under_way(void *context) {
    return *(const bool *)context;
}

static void t_an_exchange_waits_for_what_a_person_pressed(ctest_t *test) {
    static const root_club_page page = {.under_way = under_way, .presses = {.context = &pressed}};
    memory.pages.page = &page;
    memory.pages.served = true;
    CHECK(test, root_calm(&memory, DRV_WAITS));
    pressed = true;
    CHECK(test, !root_calm(&memory, DRV_WAITS));
    memory.pages.served = false;
    CHECK(test, root_calm(&memory, DRV_WAITS));
    memory.pages.served = true;
    pressed = false;
    CHECK(test, root_calm(&memory, DRV_WAITS));
}

static void t_a_page_that_says_nothing_never_holds_an_exchange(ctest_t *test) {
    static const root_club_page page = {.under_way = NULL};
    memory.pages.page = &page;
    memory.pages.served = true;
    CHECK(test, root_calm(&memory, DRV_WAITS));
}

CTEST_SUITE("rootserve_rest", {"an_exchange_waits_for_what_a_person_pressed", t_an_exchange_waits_for_what_a_person_pressed},
            {"a_page_that_says_nothing_never_holds_an_exchange", t_a_page_that_says_nothing_never_holds_an_exchange})
