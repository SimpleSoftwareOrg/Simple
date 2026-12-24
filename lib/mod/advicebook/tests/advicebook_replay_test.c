#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { STEPS = 14 };

typedef enum { FINDS, ANSWERS, GOES } what_happens;

typedef struct day_step {
    what_happens what;
    uint32_t index;
    uint8_t word;
    int64_t day;
} day_step;

static const day_step story[STEPS] = {
    {.what = FINDS, .index = 0, .day = 0},
    {.what = FINDS, .index = 1, .day = 0},
    {.what = FINDS, .index = 2, .day = 1},
    {.what = FINDS, .index = 0, .day = 1},
    {.what = ANSWERS, .index = 0, .word = ADVICEBOOK_RARE_BUT_NEEDED, .day = 2},
    {.what = ANSWERS, .index = 1, .word = ADVICEBOOK_NOT_NOW, .day = 2},
    {.what = ANSWERS, .index = 2, .word = ADVICEBOOK_MAKE_A_REQUEST, .day = 3},
    {.what = ANSWERS, .index = 2, .word = ADVICEBOOK_NOT_NOW, .day = 3},
    {.what = FINDS, .index = 3, .day = 4},
    {.what = GOES, .index = 3, .word = ADVICEBOOK_USED_NOW, .day = 5},
    {.what = FINDS, .index = 1, .day = 91},
    {.what = FINDS, .index = 1, .day = 92},
    {.what = GOES, .index = 2, .word = ADVICEBOOK_ELEMENT_GONE, .day = 93},
    {.what = FINDS, .index = 0, .day = 400},
};

static void one_step(const day_step *step, uint64_t *numbers) {
    const int64_t time_us = advicebook_bench_t0 + step->day * advicebook_bench_day_us;
    const advicebook_bench_advice advice = advicebook_bench_numbered(step->index);
    uint64_t number;
    if (step->what == ANSWERS) (void)advicebook_bench_answer(numbers[step->index], step->word, time_us);
    if (step->what == GOES) (void)advicebook_bench_gone(numbers[step->index], step->word);
    if (step->what != FINDS) return;
    number = advicebook_bench_ask(&advice, time_us);
    if (number != 0) numbers[step->index] = number;
}

static void expect_end(ctest_t *test) {
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 1);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_RARE_BUT_NEEDED), 1);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_MAKE_A_REQUEST), 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_NOT_NOW), 0);
    CHECK_EQ_U64(test, advicebook_bench_book()->refused, 1);
}

static void t_a_restart_after_any_event_changes_nothing(ctest_t *test) {
    static advicebook_book before;
    uint64_t numbers[4] = {0};
    CHECK(test, advicebook_bench_open());
    for (uint32_t index = 0; index < STEPS; index++) {
        one_step(&story[index], numbers);
        before = *advicebook_bench_book();
        CHECK(test, advicebook_bench_restart(advicebook_bench_t0));
        CHECK_EQ_I64(test, memcmp(&before, advicebook_bench_book(), sizeof before), 0);
    }
    expect_end(test);
}

static void t_the_same_events_give_the_same_book(ctest_t *test) {
    static advicebook_book first;
    for (uint32_t round = 0; round < 2; round++) {
        uint64_t numbers[4] = {0};
        CHECK(test, advicebook_bench_open());
        for (uint32_t index = 0; index < STEPS; index++) one_step(&story[index], numbers);
        if (round == 0) first = *advicebook_bench_book();
    }
    expect_end(test);
    CHECK_EQ_I64(test, memcmp(&first, advicebook_bench_book(), sizeof first), 0);
}

CTEST_SUITE("advicebook_replay",
            {"a_restart_after_any_event_changes_nothing", t_a_restart_after_any_event_changes_nothing},
            {"the_same_events_give_the_same_book", t_the_same_events_give_the_same_book})
