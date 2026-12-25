#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/measurering/measurering.h"

enum { BLOCK = 1008, HUNDRED = 100, FIRST_TIME = 1000, NEXT = 101, OLDEST = 37 };

typedef struct since_case {
    int64_t time_ms;
    uint64_t number;
    measurering_answer answer;
} since_case;

static uint8_t g_storage[MEASURERING_STORAGE_LEAST];
static uint8_t g_body[MEASURERING_RECORD_MOST];
static uint8_t g_copy[MEASURERING_RECORD_MOST];
static measurering g_ring;

static void put(int64_t time_ms, uint16_t count) {
    measurering_record record = {.time_ms = time_ms, .bytes = g_body, .count = count};
    (void)measurering_add(&g_ring, &record);
}

static void begin(ctest_t *test) {
    CHECK(test, measurering_init(&g_ring, g_storage, sizeof g_storage));
}

static void begin_hundred(ctest_t *test) {
    begin(test);
    for (int64_t index = 0; index < HUNDRED; index++) put(FIRST_TIME + index, BLOCK);
    CHECK_EQ_U64(test, g_ring.oldest, OLDEST);
    CHECK_EQ_U64(test, g_ring.next, NEXT);
}

static void after(ctest_t *test, uint64_t number, measurering_answer answer, measurering_walk wanted) {
    measurering_walk walk;
    CHECK_EQ_U64(test, measurering_after(&g_ring, number, &walk), answer);
    CHECK_EQ_U64(test, walk.number, wanted.number);
    CHECK_EQ_U64(test, walk.missed, wanted.missed);
    CHECK_EQ_U64(test, walk.place, wanted.place);
}

static void since(ctest_t *test, const since_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        measurering_walk walk;
        CHECK_EQ_U64(test, measurering_since(&g_ring, cases[index].time_ms, &walk), cases[index].answer);
        CHECK_EQ_U64(test, walk.number, cases[index].number);
        CHECK_EQ_U64(test, walk.missed, 0);
    }
}

static void gives(ctest_t *test, measurering_walk *walk, uint64_t number, int64_t time_ms) {
    measurering_record record = {0};
    CHECK_EQ_U64(test, measurering_next(&g_ring, walk, g_copy, &record), MEASURERING_FOUND);
    CHECK_EQ_U64(test, record.number, number);
    CHECK_EQ_I64(test, record.time_ms, time_ms);
    CHECK_EQ_U64(test, walk->number, number + 1);
    CHECK_EQ_U64(test, walk->missed, 0);
}

static void ends(ctest_t *test, measurering_walk *walk) {
    measurering_record record;
    uint64_t number = walk->number;
    CHECK_EQ_U64(test, measurering_next(&g_ring, walk, g_copy, &record), MEASURERING_END);
    CHECK_EQ_U64(test, walk->number, number);
}

static void t_a_reader_that_was_too_slow_is_told(ctest_t *test) {
    begin_hundred(test);
    after(test, 0, MEASURERING_GONE, (measurering_walk){.number = OLDEST, .place = 36864, .missed = 36});
    after(test, 35, MEASURERING_GONE, (measurering_walk){.number = OLDEST, .place = 36864, .missed = 1});
    after(test, 36, MEASURERING_FOUND, (measurering_walk){.number = OLDEST, .place = 36864});
}

static void t_a_walk_that_waited_too_long_is_told(ctest_t *test) {
    measurering_walk walk;
    measurering_record record = {.number = 5};
    begin_hundred(test);
    (void)measurering_after(&g_ring, 36, &walk);
    gives(test, &walk, OLDEST, 1036);
    for (int64_t index = 0; index < 10; index++) put(1100 + index, BLOCK);
    CHECK_EQ_U64(test, measurering_next(&g_ring, &walk, g_copy, &record), MEASURERING_GONE);
    CHECK_EQ_U64(test, walk.missed, 9);
    CHECK_EQ_U64(test, walk.number, 47);
    CHECK_EQ_U64(test, record.number, 5);
    gives(test, &walk, 47, 1046);
}

static void t_after_goes_on_behind_the_number(ctest_t *test) {
    begin_hundred(test);
    after(test, 37, MEASURERING_FOUND, (measurering_walk){.number = 38, .place = 37888});
    after(test, 99, MEASURERING_FOUND, (measurering_walk){.number = 100, .place = 101376});
    after(test, 100, MEASURERING_END, (measurering_walk){.number = NEXT, .place = 102400});
}

static void t_a_number_never_given_is_not_the_end(ctest_t *test) {
    begin_hundred(test);
    after(test, NEXT, MEASURERING_NOT_GIVEN, (measurering_walk){.number = NEXT, .place = 102400});
    after(test, UINT64_MAX, MEASURERING_NOT_GIVEN, (measurering_walk){.number = NEXT, .place = 102400});
    begin(test);
    after(test, 0, MEASURERING_END, (measurering_walk){.number = 1});
    after(test, 1, MEASURERING_NOT_GIVEN, (measurering_walk){.number = 1});
}

static void t_a_walk_at_the_end_goes_on(ctest_t *test) {
    measurering_walk walk;
    begin(test);
    CHECK_EQ_U64(test, measurering_after(&g_ring, 0, &walk), MEASURERING_END);
    ends(test, &walk);
    ends(test, &walk);
    put(FIRST_TIME, 3);
    gives(test, &walk, 1, FIRST_TIME);
    ends(test, &walk);
}

static void t_since_finds_the_first_not_older(ctest_t *test) {
    static const since_case cases[] = {{INT64_MIN, 37, MEASURERING_FOUND}, {1036, 37, MEASURERING_FOUND}, {1037, 38, MEASURERING_FOUND},
                                       {1099, 100, MEASURERING_FOUND},     {1100, 101, MEASURERING_END},  {INT64_MAX, 101, MEASURERING_END}};
    begin_hundred(test);
    since(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_clock_that_jumps_back_loses_nothing(ctest_t *test) {
    static const int64_t times[] = {3600000, 3600100, 0, 100, 3600200};
    static const since_case cases[] = {{0, 1, MEASURERING_FOUND},       {100, 1, MEASURERING_FOUND},     {3600001, 2, MEASURERING_FOUND},
                                       {3600100, 2, MEASURERING_FOUND}, {3600101, 5, MEASURERING_FOUND}, {3600200, 5, MEASURERING_FOUND},
                                       {3600201, 6, MEASURERING_END}};
    measurering_walk walk;
    begin(test);
    for (size_t index = 0; index < sizeof times / sizeof times[0]; index++) put(times[index], 1);
    CHECK_EQ_U64(test, measurering_after(&g_ring, 0, &walk), MEASURERING_FOUND);
    for (size_t index = 0; index < sizeof times / sizeof times[0]; index++) gives(test, &walk, index + 1, times[index]);
    ends(test, &walk);
    since(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_two_walks_do_not_disturb_each_other(ctest_t *test) {
    measurering_walk one;
    measurering_walk two;
    begin_hundred(test);
    (void)measurering_after(&g_ring, 36, &one);
    (void)measurering_after(&g_ring, 98, &two);
    gives(test, &one, 37, 1036);
    gives(test, &two, 99, 1098);
    gives(test, &one, 38, 1037);
    gives(test, &two, 100, 1099);
}

CTEST_SUITE("measurering_walk",
            {"a_reader_that_was_too_slow_is_told", t_a_reader_that_was_too_slow_is_told},
            {"a_walk_that_waited_too_long_is_told", t_a_walk_that_waited_too_long_is_told},
            {"after_goes_on_behind_the_number", t_after_goes_on_behind_the_number},
            {"a_number_never_given_is_not_the_end", t_a_number_never_given_is_not_the_end},
            {"a_walk_at_the_end_goes_on", t_a_walk_at_the_end_goes_on},
            {"since_finds_the_first_not_older", t_since_finds_the_first_not_older},
            {"a_clock_that_jumps_back_loses_nothing", t_a_clock_that_jumps_back_loses_nothing},
            {"two_walks_do_not_disturb_each_other", t_two_walks_do_not_disturb_each_other})
