#include <stdbool.h>
#include <stdint.h>

#include "tools/landwatch/src/landwatch_internal.h"

static bool is_answer(landwatch_said said) {
    return said == LANDWATCH_GREEN || said == LANDWATCH_RED;
}

static bool is_compared(const landwatch_row *row) {
    return is_answer(row->answers[LANDWATCH_HERE].said) && is_answer(row->answers[LANDWATCH_THERE].said);
}

bool landwatch_differs(const landwatch_row *row) {
    return is_compared(row) && row->answers[LANDWATCH_HERE].said != row->answers[LANDWATCH_THERE].said;
}

bool landwatch_is_wrong_green(const landwatch_row *row) {
    bool green_here = landwatch_differs(row) && row->answers[LANDWATCH_HERE].said == LANDWATCH_GREEN;
    return green_here && row->reason == LANDWATCH_OUR_FAULT;
}

static void count_answers(const landwatch_row *row, landwatch_sum *sum) {
    landwatch_said here = row->answers[LANDWATCH_HERE].said;
    landwatch_said there = row->answers[LANDWATCH_THERE].said;
    if (is_compared(row)) {
        sum->compared++;
        sum->pairs[here - LANDWATCH_GREEN][there - LANDWATCH_GREEN]++;
    } else if (is_answer(here)) {
        sum->only[LANDWATCH_HERE]++;
    } else if (is_answer(there)) {
        sum->only[LANDWATCH_THERE]++;
    } else {
        sum->neither++;
    }
}

static void count_reasons(const landwatch_row *row, landwatch_sum *sum) {
    bool explained = row->reason != LANDWATCH_NO_REASON;
    bool differs = landwatch_differs(row);
    sum->unexplained += differs && !explained ? 1u : 0u;
    sum->idle += explained && !differs ? 1u : 0u;
    sum->wrong_greens += landwatch_is_wrong_green(row) ? 1u : 0u;
}

static void put_in_order(uint32_t *times, uint32_t count, uint32_t time_s) {
    uint32_t place = count;
    for (; place > 0 && times[place - 1u] > time_s; place--) times[place] = times[place - 1u];
    times[place] = time_s;
}

static void add_times(landwatch *watch, landwatch_side side, landwatch_sum *sum) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < watch->count; index++) {
        const landwatch_row *row = &watch->rows[index];
        if (is_compared(row)) put_in_order(watch->times, count++, row->answers[side].seconds);
    }
    if (count == 0) return;
    sum->middle_s[side] = watch->times[(count - 1u) / 2u];
    sum->longest_s[side] = watch->times[count - 1u];
}

landwatch_sum landwatch_add_up(landwatch *watch) {
    landwatch_sum sum = {.idle = watch->idle};
    for (uint32_t index = 0; index < watch->count; index++) {
        count_answers(&watch->rows[index], &sum);
        count_reasons(&watch->rows[index], &sum);
    }
    add_times(watch, LANDWATCH_HERE, &sum);
    add_times(watch, LANDWATCH_THERE, &sum);
    sum.reached = sum.compared >= LANDWATCH_WANTED && sum.unexplained == 0 && sum.wrong_greens == 0;
    return sum;
}
