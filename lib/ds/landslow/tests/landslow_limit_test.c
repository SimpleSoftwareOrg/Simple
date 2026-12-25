#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landslow/landslow.h"

static void add_same(landslow_times *times, uint32_t many, uint32_t took_s) {
    for (uint32_t index = 0; index < many; index++) landslow_add(times, took_s);
}

static uint32_t limit_of_five(uint32_t took_s) {
    landslow_times times = {0};
    add_same(&times, LANDSLOW_FEWEST_TIMES, took_s);
    return landslow_limit(&times);
}

static landslow_times mixed_times(void) {
    static const uint32_t seconds[] = {900, 300, 500, 1000, 400};
    landslow_times times = {0};
    for (uint32_t index = 0; index < sizeof seconds / sizeof seconds[0]; index++) landslow_add(&times, seconds[index]);
    return times;
}

static void t_four_times_are_not_enough(ctest_t *test) {
    landslow_times times = {0};
    CHECK_EQ_U64(test, landslow_limit(&times), 3600);
    add_same(&times, 4, 100);
    CHECK_EQ_U64(test, landslow_limit(&times), 3600);
    landslow_add(&times, 100);
    CHECK_EQ_U64(test, landslow_limit(&times), 600);
}

static void t_three_times_the_middle_one(ctest_t *test) {
    landslow_times times = mixed_times();
    CHECK_EQ_U64(test, landslow_limit(&times), 1500);
    CHECK_EQ_U64(test, limit_of_five(300), 900);
}

static void t_an_even_number_takes_the_larger_one(ctest_t *test) {
    landslow_times times = {0};
    for (uint32_t took_s = 300; took_s <= 800; took_s += 100) landslow_add(&times, took_s);
    CHECK_EQ_U64(test, landslow_limit(&times), 1800);
}

static void t_at_least_10_minutes(ctest_t *test) {
    CHECK_EQ_U64(test, limit_of_five(0), 600);
    CHECK_EQ_U64(test, limit_of_five(199), 600);
    CHECK_EQ_U64(test, limit_of_five(200), 600);
    CHECK_EQ_U64(test, limit_of_five(201), 603);
}

static void t_at_most_60_minutes(ctest_t *test) {
    CHECK_EQ_U64(test, limit_of_five(1199), 3597);
    CHECK_EQ_U64(test, limit_of_five(1200), 3600);
    CHECK_EQ_U64(test, limit_of_five(1201), 3600);
    CHECK_EQ_U64(test, limit_of_five(1431655766), 3600);
    CHECK_EQ_U64(test, limit_of_five(UINT32_MAX), 3600);
}

static void t_only_the_last_32_count(ctest_t *test) {
    landslow_times times = {0};
    add_same(&times, 17, 300);
    add_same(&times, 15, 900);
    CHECK_EQ_U64(test, landslow_limit(&times), 900);
    landslow_add(&times, 900);
    CHECK_EQ_U64(test, landslow_limit(&times), 2700);
    add_same(&times, 16, 900);
    add_same(&times, 16, 300);
    CHECK_EQ_U64(test, landslow_limit(&times), 2700);
    landslow_add(&times, 300);
    CHECK_EQ_U64(test, landslow_limit(&times), 900);
    CHECK_EQ_U64(test, times.count, LANDSLOW_TIMES);
}

static void t_the_times_are_not_moved(ctest_t *test) {
    landslow_times times = mixed_times();
    landslow_times before = times;
    CHECK_EQ_U64(test, landslow_limit(&times), 1500);
    CHECK(test, memcmp(&times, &before, sizeof times) == 0);
}

CTEST_SUITE("landslow_limit",
            {"four_times_are_not_enough", t_four_times_are_not_enough},
            {"three_times_the_middle_one", t_three_times_the_middle_one},
            {"an_even_number_takes_the_larger_one", t_an_even_number_takes_the_larger_one},
            {"at_least_10_minutes", t_at_least_10_minutes},
            {"at_most_60_minutes", t_at_most_60_minutes},
            {"only_the_last_32_count", t_only_the_last_32_count},
            {"the_times_are_not_moved", t_the_times_are_not_moved})
