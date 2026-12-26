#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"

enum { LONG_PAGE_BYTES = 4096, LONG_STATE_BYTES = 2 * LONG_PAGE_BYTES + 104, LONG_GUARD = 0xEE };

static _Alignas(8) unsigned char long_with_start[LONG_STATE_BYTES + 8];
static _Alignas(8) unsigned char long_without[LONG_STATE_BYTES + 8];
static unsigned char long_initial[LONG_STATE_BYTES];

static unsigned char *state_at(const ev_application *application, uint16_t system, uint16_t subsystem,
                               uint16_t index) {
    evwire_place place = {system, subsystem, index};
    return evwire_instance(application, &place)->state;
}

static bool filled_with(const unsigned char *bytes, uint32_t size, unsigned char value) {
    for (uint32_t index = 0; index < size; index++) {
        if (bytes[index] != value) return false;
    }
    return true;
}

static void t_initial_content_is_copied_and_zero_without(ctest_t *test) {
    unsigned char *sales = state_at(&evplan_wide_application, 0, 0, 0);
    unsigned char *memo = state_at(&evplan_wide_application, 0, 0, 1);
    memset(sales, 0xEE, SMALL_STATE_BYTES);
    memset(memo, 0xEE, MEMO_STATE_BYTES);
    CHECK_EQ_I64(test, box_build(&evplan_wide_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_MEM(test, sales, SMALL_STATE_BYTES, wide_sales_initial, SMALL_STATE_BYTES);
    CHECK(test, filled_with(memo, MEMO_STATE_BYTES, 0));
}

static void t_failed_build_leaves_states_alone(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    unsigned char *desk = state_at(&kit->application, DEMO_KIOSK, 0, 0);
    memset(desk, 0xEE, DESK_STATE_BYTES);
    kit->application.route_count = 3;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_WIRING);
    CHECK(test, filled_with(desk, DESK_STATE_BYTES, 0xEE));
}

static void t_clear_states_touches_one_system(ctest_t *test) {
    unsigned char *desk = state_at(&evplan_demo_application, DEMO_KIOSK, 0, 0);
    unsigned char *counter = state_at(&evplan_demo_application, DEMO_TALLY, 0, 0);
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    memset(desk, 0xEE, DESK_STATE_BYTES);
    memset(counter, 0xEE, COUNTER_STATE_BYTES);
    evplan_clear_states(box_plan(), DEMO_KIOSK);
    CHECK(test, filled_with(desk, DESK_STATE_BYTES, 0));
    CHECK(test, filled_with(counter, COUNTER_STATE_BYTES, 0xEE));
    evplan_clear_states(box_plan(), DEMO_TALLY);
    CHECK(test, filled_with(counter, COUNTER_STATE_BYTES, 0));
    evplan_clear_states(NULL, DEMO_TALLY);
    evplan_clear_states(box_plan(), 2);
}

static void t_clear_states_copies_initial_content_again(ctest_t *test) {
    unsigned char *sales = state_at(&evplan_wide_application, 0, 0, 0);
    CHECK_EQ_I64(test, box_build(&evplan_wide_application, EVWIRE_STRICT), EVPLAN_OK);
    memset(sales, 0xEE, SMALL_STATE_BYTES);
    evplan_clear_states(box_plan(), 0);
    CHECK_EQ_MEM(test, sales, SMALL_STATE_BYTES, wide_sales_initial, SMALL_STATE_BYTES);
}

static void long_give(ev_instance *instance, unsigned char state[LONG_STATE_BYTES + 8], const unsigned char *initial) {
    memset(state, LONG_GUARD, LONG_STATE_BYTES + 8);
    instance->state = state;
    instance->initial = initial;
    instance->state_bytes = LONG_STATE_BYTES;
}

static bool long_build(void) {
    const evwire_place with_start = {DEMO_KIOSK, 0, 1};
    const evwire_place without = {DEMO_TALLY, 0, 1};
    kit_app *kit = evplan_kit_demo();
    for (uint32_t index = 0; index < LONG_STATE_BYTES; index++) long_initial[index] = (unsigned char)(index % 251u);
    evplan_kit_module_named(kit, "roll.call")->module.state_bytes = LONG_STATE_BYTES;
    long_give(evplan_kit_instance(kit, &with_start), long_with_start, long_initial);
    long_give(evplan_kit_instance(kit, &without), long_without, NULL);
    return box_build(&kit->application, EVWIRE_STRICT) == EVPLAN_OK;
}

static void long_check(ctest_t *test) {
    CHECK_EQ_I64(test, memcmp(long_with_start, long_initial, LONG_STATE_BYTES), 0);
    CHECK(test, filled_with(long_without, LONG_STATE_BYTES, 0));
    CHECK(test, filled_with(long_with_start + LONG_STATE_BYTES, 8, LONG_GUARD));
    CHECK(test, filled_with(long_without + LONG_STATE_BYTES, 8, LONG_GUARD));
}

static void t_one_changed_byte_of_a_long_state_is_reset(ctest_t *test) {
    static const uint32_t places[] = {0, LONG_PAGE_BYTES - 1, LONG_PAGE_BYTES, 2 * LONG_PAGE_BYTES - 1, 2 * LONG_PAGE_BYTES, LONG_STATE_BYTES - 1};
    CHECK(test, long_build());
    long_check(test);
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        long_with_start[places[index]] ^= 0xFFu;
        long_without[places[index]] ^= 0xFFu;
        evplan_clear_states(box_plan(), DEMO_KIOSK);
        evplan_clear_states(box_plan(), DEMO_TALLY);
        long_check(test);
    }
}

static void t_selector_named_by_name_or_by_subsystem(ctest_t *test) {
    const evplan *plan;
    CHECK_EQ_I64(test, box_build(&evplan_ledger_application, EVWIRE_STRICT), EVPLAN_OK);
    plan = box_plan();
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "money.book"), 0);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "money/roll.memo"), 1);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "bank.ledger"), 2);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "bank/roll.memo"), 3);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "money.totals"), 4);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "bank/bank.ledger"), 2);
}

static void t_selector_named_refuses_ambiguous_and_absent_names(ctest_t *test) {
    const evplan *plan;
    CHECK_EQ_I64(test, box_build(&evplan_ledger_application, EVWIRE_STRICT), EVPLAN_OK);
    plan = box_plan();
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "roll.memo"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "money/money.totals"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "store/roll.memo"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "mon/roll.memo"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "bank/money.book"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "money.nothing"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, ""), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, NULL), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 1, "money.book"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "a_name_that_runs_well_past_the_forty_seven_byte_cap/x"),
                 EVPLAN_NONE);
}

static void t_state_gives_the_selector_part(ctest_t *test) {
    const unsigned char *desk = state_at(&evplan_demo_application, DEMO_KIOSK, 0, 0);
    uint32_t bytes = 0;
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK(test, evplan_state(box_plan(), DEMO_KIOSK, 1, &bytes) == desk + DESK_BOOK_BYTES);
    CHECK_EQ_U64(test, bytes, DESK_ROSTER_BYTES);
    CHECK(test, evplan_state(box_plan(), DEMO_KIOSK, 2, &bytes) == state_at(&evplan_demo_application, DEMO_KIOSK, 0, 1));
    CHECK_EQ_U64(test, bytes, ROLL_LABEL_BYTES);
    CHECK(test, evplan_state(box_plan(), DEMO_KIOSK, 3, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, evplan_state(box_plan(), DEMO_KIOSK, 0, NULL) == desk);
}

CTEST_SUITE("evplan_states",
            {"initial_content_is_copied_and_zero_without", t_initial_content_is_copied_and_zero_without},
            {"failed_build_leaves_states_alone", t_failed_build_leaves_states_alone},
            {"clear_states_touches_one_system", t_clear_states_touches_one_system},
            {"clear_states_copies_initial_content_again", t_clear_states_copies_initial_content_again},
            {"one_changed_byte_of_a_long_state_is_reset", t_one_changed_byte_of_a_long_state_is_reset},
            {"selector_named_by_name_or_by_subsystem", t_selector_named_by_name_or_by_subsystem},
            {"selector_named_refuses_ambiguous_and_absent_names", t_selector_named_refuses_ambiguous_and_absent_names},
            {"state_gives_the_selector_part", t_state_gives_the_selector_part})
