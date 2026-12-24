#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

enum { CUSTOMERS = 20000, HOME = 826, ABROAD = 250, TENTH = 1000, TENTH_LEAST = 1850, TENTH_MOST = 2150, STAGES = 6 };

static const char tea[] = "cheaper_tea";
static const char sign[] = "door_sign";

static bool on_in(uint64_t customer, uint64_t country) {
    relroute_known known = {.customer = customer};
    known.properties[SWITCHES_SHOP_COUNTRY] = country;
    return switches_on(switches_bench_book(), core_str_from_cstr(tea), &known);
}

static uint32_t served(const char *name) {
    uint32_t count = 0;
    for (uint64_t customer = 1; customer <= CUSTOMERS; customer++) count += switches_bench_on(name, customer) ? 1u : 0u;
    return count;
}

static void t_a_switch_that_was_never_set_has_its_declared_state(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK_EQ_U64(test, served(tea), 0);
    CHECK_EQ_U64(test, served(sign), CUSTOMERS);
    CHECK(test, !switches_bench_on(tea, 0));
    CHECK(test, switches_bench_on(sign, 0));
    CHECK(test, !switches_bench_on("no_such_switch", SWITCHES_BENCH_PERSON));
}

static void t_on_for_one_person_and_nobody_else(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, switches_bench_on(tea, SWITCHES_BENCH_PERSON));
    CHECK_EQ_U64(test, served(tea), 1);
    CHECK(test, !switches_bench_on(tea, 0));
    CHECK_EQ_U64(test, switches_bench_place_order(0) != 0 ? switches_bench_priced() : 0, SWITCHES_SHOP_PRICE);
    CHECK_EQ_U64(test, switches_bench_place_order(SWITCHES_BENCH_PERSON) != 0 ? switches_bench_priced() : 0, SWITCHES_SHOP_LESS);
}

static void t_an_event_without_a_person_gets_the_declared_state(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(sign, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, switches_bench_on(sign, 0));
    CHECK_EQ_U64(test, served(sign), 1);
    CHECK(test, switches_bench_set(sign, SWITCHES_OFF, 0, 0));
    CHECK(test, !switches_bench_on(sign, 0));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, RELROUTE_WHOLE));
    CHECK(test, !switches_bench_on(tea, 0));
    CHECK(test, switches_bench_set(tea, SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_on(tea, 0));
}

static uint64_t customer_outside(void) {
    uint64_t customer = 1;
    while (switches_bench_on(tea, customer)) customer++;
    return customer;
}

static void t_the_person_keeps_it_when_a_share_begins(ctest_t *test) {
    uint64_t person;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    person = customer_outside();
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, person, 0));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    CHECK(test, switches_bench_on(tea, person));
    CHECK(test, switches_bench_set(tea, SWITCHES_OFF, 0, 0));
    CHECK(test, !switches_bench_on(tea, person));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    CHECK(test, !switches_bench_on(tea, person));
}

static void t_a_switch_for_one_country(ctest_t *test) {
    switches_set event = switches_bench_order(SWITCHES_ONE_PROPERTY, 0, HOME);
    event.property = SWITCHES_SHOP_COUNTRY;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_I64(test, switches_bench_set_with(&event, tea, switches_bench_t0), EVTEST_OK);
    CHECK(test, on_in(1, HOME) && on_in(2, HOME));
    CHECK(test, !on_in(1, ABROAD) && !on_in(1, 0));
    CHECK(test, on_in(SWITCHES_BENCH_PERSON, ABROAD));
    CHECK_EQ_U64(test, served(tea), 1);
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, 1));
    CHECK(test, on_in(1, HOME));
}

static bool set_stage(uint32_t stage) {
    static const uint32_t parts[STAGES] = {0, 0, 100, 1000, 5000, 0};
    switches_set event = switches_bench_order(SWITCHES_ONE_PROPERTY, 0, HOME);
    event.property = SWITCHES_SHOP_COUNTRY;
    if (stage == 0) return switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0);
    if (stage == 1) return switches_bench_set_with(&event, tea, switches_bench_t0) == EVTEST_OK;
    if (stage + 1 == STAGES) return switches_bench_set(tea, SWITCHES_ALL, 0, 0);
    return switches_bench_set(tea, SWITCHES_SHARE, 0, parts[stage]);
}

static bool had_it[CUSTOMERS + 1];

static void look_again(uint32_t *came, uint32_t *went) {
    *came = 0;
    for (uint32_t customer = 0; customer <= CUSTOMERS; customer++) {
        bool now = on_in(customer, customer % 50 == 0 ? HOME : ABROAD);
        if (now && !had_it[customer]) (*came)++;
        if (!now && had_it[customer]) (*went)++;
        had_it[customer] = now;
    }
}

static void t_a_share_that_grows_takes_nobody_out(ctest_t *test) {
    uint32_t went = 0;
    CHECK(test, switches_bench_open(&switches_bench_table));
    memset(had_it, 0, sizeof had_it);
    for (uint32_t stage = 0; stage < STAGES; stage++) {
        uint32_t came = 0;
        CHECK(test, set_stage(stage));
        look_again(&came, &went);
        CHECK(test, came > 0);
    }
    CHECK_EQ_U64(test, went, 0);
}

static void t_a_share_has_its_size(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    CHECK(test, served(tea) >= TENTH_LEAST);
    CHECK(test, served(tea) <= TENTH_MOST);
}

static void t_another_switch_begins_with_other_people(ctest_t *test) {
    uint32_t both = 0;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    CHECK(test, switches_bench_set("new_till", SWITCHES_SHARE, 0, TENTH));
    for (uint64_t customer = 1; customer <= CUSTOMERS; customer++) {
        if (switches_bench_on(tea, customer) && switches_bench_on("new_till", customer)) both++;
    }
    CHECK(test, both > 0);
    CHECK(test, both < TENTH_LEAST / 2);
}

static void t_the_choice_of_customers_never_changes(ctest_t *test) {
    static const uint64_t first[] = {3, 6, 10, 11, 12, 15};
    uint64_t customer = 0;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    for (uint32_t index = 0; index < sizeof first / sizeof first[0]; index++) {
        for (customer++; !switches_bench_on(tea, customer); customer++) CHECK(test, customer < first[index]);
        CHECK_EQ_U64(test, customer, first[index]);
    }
}

static void t_a_smaller_reach_takes_back_what_was_larger(ctest_t *test) {
    switches_set event = switches_bench_order(SWITCHES_ONE_PROPERTY, 0, HOME);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    CHECK(test, served(tea) <= TENTH_MOST);
    CHECK_EQ_I64(test, switches_bench_set_with(&event, tea, switches_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, served(tea), 0);
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_U64(test, served(tea), 1);
}

CTEST_SUITE("switches_reach",
            {"a_switch_that_was_never_set_has_its_declared_state", t_a_switch_that_was_never_set_has_its_declared_state},
            {"on_for_one_person_and_nobody_else", t_on_for_one_person_and_nobody_else},
            {"an_event_without_a_person_gets_the_declared_state", t_an_event_without_a_person_gets_the_declared_state},
            {"the_person_keeps_it_when_a_share_begins", t_the_person_keeps_it_when_a_share_begins},
            {"a_switch_for_one_country", t_a_switch_for_one_country},
            {"a_share_that_grows_takes_nobody_out", t_a_share_that_grows_takes_nobody_out},
            {"a_share_has_its_size", t_a_share_has_its_size},
            {"another_switch_begins_with_other_people", t_another_switch_begins_with_other_people},
            {"the_choice_of_customers_never_changes", t_the_choice_of_customers_never_changes},
            {"a_smaller_reach_takes_back_what_was_larger", t_a_smaller_reach_takes_back_what_was_larger})
