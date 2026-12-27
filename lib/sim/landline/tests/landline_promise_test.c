#include "ctest/ctest.h"
#include "lib/sim/landline/landline_sim.h"
#include "lib/sim/simrng/simrng.h"

enum { COURSES = 30, CHANGES = 10, STEPS_MOST = 40, PAUSE_MOST_S = 1200, RUNNING_S = 12000, LOOK_S = 60, KINDS = 10, ROUNDS = 40 };

static const uint32_t own_doors =
    1u << LANDING_REASON_NO_SETTINGS | 1u << LANDING_REASON_LATEST_NOT_HERE | 1u << LANDING_REASON_TRIALS_SILENT;

static simrng_t dice;
static order_sim_faults faults;
static uint32_t offered;

static uint32_t below(uint32_t limit) {
    return simrng_below(&dice, limit) & UINT32_MAX;
}

static uint32_t some_of_all(void) {
    return below(1u << CHANGES) & below(1u << CHANGES);
}

static bool offers(void) {
    if (offered == CHANGES) return true;
    offered++;
    return order_sim_offer();
}

static bool stops_or_opens(void) {
    return below(2) == 0 ? order_world_wish(LANDING_WISH_STOP, 0) : order_world_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED);
}

static bool turns(uint32_t *mask) {
    *mask = below(3) == 0 ? 0 : some_of_all();
    order_sim_change(&faults);
    return true;
}

static bool one_step(void) {
    switch (below(KINDS)) {
        case 0: return order_world_take_out(1 + below(CHANGES));
        case 1: return turns(&faults.silent_changes);
        case 2: return turns(&faults.missing_changes);
        case 3: return turns(&faults.never_made);
        case 4: return order_sim_restart();
        case 5: return stops_or_opens();
        default: return offers();
    }
}

static bool begins(uint32_t seed) {
    landworld_config config = {.seed = seed, .packages = 16, .uses_most = 1, .checks = 60, .check_least_s = 1, .check_most_s = 20,
                               .changes = CHANGES, .changes_an_hour = 1000, .machines = 1, .build_fixed_s = 30,
                               .faults = {.breaks_permille = 100}};
    simrng_seed(&dice, seed);
    offered = 0;
    faults = (order_sim_faults){0};
    return order_sim_open(&config, &faults) && order_world_pass(PAUSE_MOST_S);
}

static bool plays(uint32_t seed) {
    if (!begins(seed)) return false;
    for (uint32_t step = 0; step < 1 + seed % STEPS_MOST; step++) {
        if (!one_step() || !order_world_pass(1 + below(PAUSE_MOST_S))) return false;
    }
    return order_world_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED);
}

static uint32_t doors(void) {
    return order_line_of(order_world_order(), ORDER_SIM_PROJECT)->doors;
}

static uint32_t waiting(void) {
    uint32_t count = 0;
    for (uint32_t change = 1; change <= CHANGES; change++) count += intake_find(order_world_intake(), change) != NULL;
    return count;
}

static uint32_t one_of(uint32_t count) {
    uint32_t place = below(count);
    for (uint32_t change = 1; change <= CHANGES; change++) {
        if (intake_find(order_world_intake(), change) == NULL) continue;
        if (place == 0) return change;
        place--;
    }
    return 0;
}

static void answers_only_for(uint32_t change) {
    uint32_t others = ((1u << CHANGES) - 1) & ~(1u << (change - 1));
    uint32_t missing = below(2) == 0 ? others : 0;
    faults = (order_sim_faults){.silent_changes = others & ~missing, .missing_changes = missing};
    order_sim_change(&faults);
}

static bool goes_on_within(uint32_t count) {
    for (uint32_t passed = 0; passed < count * INTAKE_WAIT_MOST_S + RUNNING_S; passed += LOOK_S) {
        if (!order_world_pass(LOOK_S)) return false;
        if (waiting() < count || (doors() & ~own_doors) != 0) return true;
    }
    return false;
}

static bool comes_to_an_end(void) {
    for (uint32_t round = 0; round < ROUNDS; round++) {
        uint32_t count = waiting();
        if (count == 0) return true;
        answers_only_for(one_of(count));
        if (!goes_on_within(count)) return false;
        if (!order_world_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED)) return false;
    }
    return waiting() == 0;
}

static void one_that_answers_is_enough(ctest_t *test, uint32_t first) {
    for (uint32_t seed = first; seed < first + COURSES; seed++) {
        CHECK_EQ_U64(test, plays(seed) ? seed : 0, seed);
        CHECK_EQ_U64(test, comes_to_an_end() ? seed : 0, seed);
        CHECK_EQ_U64(test, order_world_pass(LOOK_S + 1) && doors() == 0 ? seed : 0, seed);
        CHECK_EQ_U64(test, order_sim_seen()->strange + order_world_refused(), 0);
    }
}

static void t_one_that_answers_is_enough(ctest_t *test) {
    one_that_answers_is_enough(test, 1);
}

static void t_one_that_answers_is_enough_again(ctest_t *test) {
    one_that_answers_is_enough(test, 1 + COURSES);
}

static void t_one_that_answers_is_always_enough(ctest_t *test) {
    one_that_answers_is_enough(test, 1 + 2 * COURSES);
}

static bool each_one_is_held(void) {
    for (uint32_t change = 1; change <= CHANGES; change++) {
        const intake_change *row = intake_find(order_world_intake(), change);
        if (row != NULL && row->held_why == LANDING_HELD_NOT) return false;
    }
    return true;
}

static void t_a_silence_of_all_is_said(ctest_t *test) {
    for (uint32_t seed = 1; seed <= COURSES; seed++) {
        CHECK_EQ_U64(test, plays(seed) ? seed : 0, seed);
        faults = (order_sim_faults){.silent_changes = UINT32_MAX};
        order_sim_change(&faults);
        CHECK_EQ_U64(test, order_world_pass(RUNNING_S), true);
        CHECK_EQ_U64(test, doors() != 0 || each_one_is_held() ? seed : 0, seed);
    }
}

CTEST_SUITE("landline_promise", {"one_that_answers_is_enough", t_one_that_answers_is_enough},
            {"one_that_answers_is_enough_again", t_one_that_answers_is_enough_again},
            {"one_that_answers_is_always_enough", t_one_that_answers_is_always_enough},
            {"a_silence_of_all_is_said", t_a_silence_of_all_is_said})
