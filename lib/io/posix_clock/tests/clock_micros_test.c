#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_clock/posix_clock.h"

typedef struct micros_reading {
    int64_t sec;
    int64_t nsec;
    int64_t result;
} micros_reading;

static int64_t read_script(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    const micros_reading **next = context;
    const micros_reading *reading = *next;
    (void)clock_id;
    *sec = reading->sec;
    *nsec = reading->nsec;
    (*next)++;
    return reading->result;
}

static const posix_clock_sys_t SCRIPTED = {.gettime = read_script};

static void t_micros_are_read_and_never_go_back(ctest_t *test) {
    static const micros_reading script[] = {{5, 1999, 0}, {5, 999, 0}, {0, 0, -EINVAL}, {5, 1000000000, 0}, {6, 0, 0}, {INT64_MAX, 0, 0}};
    static const uint64_t wanted[] = {5000001, 5000001, 5000001, 5000001, 6000000, 6000000};
    const micros_reading *next = script;
    posix_clock_t clock;
    CHECK(test, posix_clock_init(&clock, &SCRIPTED, (void *)&next));
    for (size_t index = 0; index < sizeof wanted / sizeof wanted[0]; index++) CHECK_EQ_U64(test, posix_clock_now_us(&clock), wanted[index]);
    CHECK_EQ_U64(test, posix_clock_faults(&clock), 2);
    CHECK_EQ_U64(test, posix_clock_now_us(NULL), 1);
}

static void t_a_clock_that_is_begun_again_forgets_the_old_time(ctest_t *test) {
    static const micros_reading script[] = {{200, 0, 0}, {3, 0, 0}};
    const micros_reading *next = script;
    posix_clock_t clock;
    CHECK(test, posix_clock_init(&clock, &SCRIPTED, (void *)&next));
    CHECK_EQ_U64(test, posix_clock_now_us(&clock), 200000000);
    CHECK(test, posix_clock_init(&clock, &SCRIPTED, (void *)&next));
    CHECK_EQ_U64(test, posix_clock_now_us(&clock), 3000000);
}

static void t_the_wall_time_in_micros_is_zero_when_not_known(ctest_t *test) {
    static const micros_reading script[] = {{1800000000, 123999999, 0}, {0, 0, 0}, {5, 0, -EINVAL}, {INT64_MAX, 0, 0}};
    static const int64_t wanted[] = {INT64_C(1800000000123000), 0, 0, 0};
    const micros_reading *next = script;
    posix_clock_t clock;
    CHECK(test, posix_clock_init(&clock, &SCRIPTED, (void *)&next));
    for (size_t index = 0; index < sizeof wanted / sizeof wanted[0]; index++) CHECK_EQ_I64(test, posix_clock_utc_us(&clock), wanted[index]);
    CHECK_EQ_I64(test, posix_clock_utc_us(NULL), 0);
}

static void t_first_fault_after_init_returns_one_micro(ctest_t *test) {
    static const micros_reading script[] = {{0, 0, -EINVAL}};
    const micros_reading *next = script;
    posix_clock_t clock;
    memset(&clock, 0xA5, sizeof clock);
    CHECK(test, posix_clock_init(&clock, &SCRIPTED, (void *)&next));
    CHECK_EQ_U64(test, posix_clock_now_us(&clock), 1);
    CHECK_EQ_U64(test, posix_clock_faults(&clock), 1);
}

CTEST_SUITE("clock_micros",
            {"micros_are_read_and_never_go_back", t_micros_are_read_and_never_go_back},
            {"first_fault_after_init_returns_one_micro", t_first_fault_after_init_returns_one_micro},
            {"a_clock_that_is_begun_again_forgets_the_old_time", t_a_clock_that_is_begun_again_forgets_the_old_time},
            {"the_wall_time_in_micros_is_zero_when_not_known", t_the_wall_time_in_micros_is_zero_when_not_known})
