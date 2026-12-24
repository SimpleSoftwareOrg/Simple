#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

enum { STEPS = 9, ANNA = 21, BEN = 22 };

typedef struct day_step {
    uint8_t set;
    uint64_t customer;
    uint32_t pays;
} day_step;

static const day_step day[STEPS] = {
    {.customer = ANNA},
    {.set = SWITCHES_ONE_PERSON, .customer = ANNA},
    {.customer = ANNA},
    {.customer = BEN},
    {.set = SWITCHES_ALL},
    {.customer = BEN},
    {.set = SWITCHES_OFF},
    {.pays = 2},
    {.pays = 5},
};

static void run_day(uint32_t *cents) {
    uint64_t orders[STEPS] = {0};
    for (uint32_t index = 0; index < STEPS; index++) {
        const day_step *step = &day[index];
        cents[index] = 0;
        if (step->set != 0) {
            cents[index] = switches_bench_set("cheaper_tea", step->set, step->customer, 0) ? 1 : 0;
        } else if (step->pays != 0) {
            cents[index] = switches_bench_pay(orders[step->pays]);
        } else {
            orders[index] = switches_bench_place_order(step->customer);
            cents[index] = switches_bench_priced();
        }
    }
}

static void t_a_request_that_began_keeps_its_answer(ctest_t *test) {
    uint64_t with;
    uint64_t without;
    CHECK(test, switches_bench_open(&switches_bench_table));
    without = switches_bench_place_order(ANNA);
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, ANNA, 0));
    with = switches_bench_place_order(ANNA);
    CHECK_EQ_U64(test, switches_bench_pay(without), SWITCHES_SHOP_PRICE);
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_OFF, 0, 0));
    CHECK_EQ_U64(test, switches_bench_pay(with), SWITCHES_SHOP_LESS);
}

static void t_a_replay_gives_the_same_answers_after_the_switch_changed(ctest_t *test) {
    static const uint32_t expected[STEPS] = {1000, 1, 900, 1000, 1, 900, 1, 900, 900};
    static switches_book live;
    uint32_t first[STEPS];
    uint32_t again[STEPS];
    CHECK(test, switches_bench_open(&switches_bench_table));
    run_day(first);
    live = *switches_bench_book();
    CHECK_EQ_I64(test, memcmp(first, expected, sizeof first), 0);
    CHECK_EQ_I64(test, evtest_kit_refold(switches_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, memcmp(&live, switches_bench_book(), sizeof live), 0);
    CHECK(test, switches_bench_open(&switches_bench_table));
    run_day(again);
    CHECK_EQ_I64(test, memcmp(first, again, sizeof first), 0);
}

CTEST_SUITE("switches_replay",
            {"a_request_that_began_keeps_its_answer", t_a_request_that_began_keeps_its_answer},
            {"a_replay_gives_the_same_answers_after_the_switch_changed",
             t_a_replay_gives_the_same_answers_after_the_switch_changed})
