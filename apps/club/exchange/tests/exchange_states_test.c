#include "apps/club/exchange/exchange_press.h"
#include "apps/club/exchange/tests/states_kit.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_press.h"

enum { INSTANCES_LEAST = 100 };

static const char PRESS[] = "press.book";

static bool same(const states_seen *seen) {
    return seen->differs == NULL && seen->same_file;
}

static void t_an_exchange_leaves_every_state_as_a_start_does(ctest_t *test) {
    states_seen seen;
    const press_state *press;
    CHECK_EQ_STR(test, states_both_ways(STATES_BEFORE, STATES_CLUB), "");
    seen = states_compare(STATES_CLUB);
    CHECK_EQ_STR(test, seen.differs == NULL ? "" : seen.differs, "");
    CHECK(test, same(&seen) && seen.instances > INSTANCES_LEAST);
    press = states_kept_of_front(STATES_CLUB, PRESS);
    CHECK(test, press != NULL && press->settings.row_count == FRONT_PRESS_RULES);
}

static void t_the_way_back_leaves_every_state_as_a_start_does(ctest_t *test) {
    states_seen seen;
    const press_state *press;
    CHECK_EQ_STR(test, states_both_ways(STATES_CLUB, STATES_BEFORE), "");
    seen = states_compare(STATES_BEFORE);
    CHECK_EQ_STR(test, seen.differs == NULL ? "" : seen.differs, "");
    CHECK(test, same(&seen) && seen.instances > INSTANCES_LEAST);
    press = states_kept_of_front(STATES_BEFORE, PRESS);
    CHECK(test, press != NULL && press->settings.row_count == EXCHANGE_PRESS_RULES);
}

static void t_a_byte_that_differs_is_seen_by_its_module(ctest_t *test) {
    states_seen seen;
    CHECK_EQ_STR(test, states_both_ways(STATES_BEFORE, STATES_CLUB), "");
    states_flip(STATES_CLUB, PRESS);
    seen = states_compare(STATES_CLUB);
    CHECK_EQ_STR(test, seen.differs == NULL ? "" : seen.differs, PRESS);
}

CTEST_SUITE("exchange_states", {"an_exchange_leaves_every_state_as_a_start_does", t_an_exchange_leaves_every_state_as_a_start_does},
            {"the_way_back_leaves_every_state_as_a_start_does", t_the_way_back_leaves_every_state_as_a_start_does},
            {"a_byte_that_differs_is_seen_by_its_module", t_a_byte_that_differs_is_seen_by_its_module}, )
