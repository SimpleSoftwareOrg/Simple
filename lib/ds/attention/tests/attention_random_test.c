#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/attention/tests/attention_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1563, SEQUENCES = 1500, SIGNS = 60, LOCAL_DAYS = 40, GAPS = 10 };

typedef struct trial {
    simrng_t random;
    attention person;
    attention_sign signs[SIGNS];
    uint64_t begins_s[LOCAL_DAYS + 1];
    uint32_t count;
    uint32_t days_with_seconds;
    uint32_t loads[ATTENTION_ABOVE_LIMIT + 1];
    uint32_t queues;
} trial;

static trial g_trial;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_trial.random, most) & UINT32_MAX;
}

static void draw_days(void) {
    for (uint32_t day = 0; day < LOCAL_DAYS; day++) {
        uint32_t length_s = 1000 + 100 * below(3);
        g_trial.begins_s[day + 1] = g_trial.begins_s[day] + length_s;
    }
}

static uint32_t draw_gap(void) {
    static const uint32_t gaps[GAPS] = {0, 1, 7, 50, 120, 299, 300, 301, 500, 3};
    uint32_t gap = gaps[below(GAPS)];
    bool long_pause = below(50) == 0;
    return long_pause ? 2500 : gap;
}

static void draw_signs(void) {
    static const attention_kind kinds[] = {ATTENTION_BEGIN, ATTENTION_BEGIN, ATTENTION_END, ATTENTION_ANSWER, ATTENTION_TIME};
    uint64_t at_s = 0;
    uint32_t day = 0;
    for (g_trial.count = 0; g_trial.count < SIGNS; g_trial.count++) {
        at_s += draw_gap();
        while (day < LOCAL_DAYS && at_s >= g_trial.begins_s[day + 1]) day++;
        if (day == LOCAL_DAYS) return;
        attention_kind kind = kinds[below(5)];
        uint64_t entry = below(3);
        g_trial.signs[g_trial.count] = (attention_sign){at_s, g_trial.begins_s[day + 1], entry, day, kind};
    }
}

static bool add_all(void) {
    bool taken = true;
    memset(&g_trial.person, 0, sizeof g_trial.person);
    for (uint32_t index = 0; index < g_trial.count; index++) {
        bool now = attention_add(&g_trial.person, &g_trial.signs[index]);
        taken = taken && now;
    }
    return taken;
}

static void count_findings(const attention_rule *rule) {
    attention_report week = attention_week(rule, &g_trial.person);
    g_trial.loads[week.load]++;
    if (week.is_queue) g_trial.queues++;
    for (uint32_t back = 0; back < ATTENTION_ROWS && back <= g_trial.person.day; back++) {
        if (attention_on(&g_trial.person, g_trial.person.day - back).seconds > 0) g_trial.days_with_seconds++;
    }
}

static void t_random_signs_agree_with_painted_seconds(ctest_t *test) {
    const attention_rule rule = {.target_s = 450, .limit_s = 550, .decisions_most = 1, .busy_days = 3, .days_least = 3};
    simrng_seed(&g_trial.random, SEED);
    for (uint32_t index = 0; index < SEQUENCES; index++) {
        draw_days();
        draw_signs();
        CHECK(test, add_all());
        attention_kit_paint(g_trial.signs, g_trial.count);
        CHECK(test, attention_kit_agrees(&g_trial.person, &rule, g_trial.begins_s));
        count_findings(&rule);
    }
    CHECK(test, g_trial.days_with_seconds > 5000);
    CHECK(test, g_trial.loads[ATTENTION_FITS] > 100);
    CHECK(test, g_trial.loads[ATTENTION_ABOVE_TARGET] > 100);
    CHECK(test, g_trial.loads[ATTENTION_ABOVE_LIMIT] > 100);
    CHECK(test, g_trial.queues > 100);
}

CTEST_SUITE("attention_random", {"random_signs_agree_with_painted_seconds", t_random_signs_agree_with_painted_seconds})
