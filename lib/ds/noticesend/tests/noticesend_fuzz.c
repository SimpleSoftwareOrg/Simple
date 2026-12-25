#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/noticesend/noticesend.h"

enum { NEAR_S = 50000, NEAR_MIN = 1500, NEAR_DAYS_MIN = 3000, FEW = 3, NIGHT = 1440, AGAIN = 900, JOINED = 120 };

typedef struct fuzz_input {
    uint64_t now_s;
    uint64_t again_s;
    uint64_t message_s;
    uint64_t sound_s;
    uint64_t sound_before_s;
    uint32_t local_min;
    uint32_t calm_local_min;
    uint32_t night_from;
    uint32_t night_to;
    uint32_t send_at[NOTICESEND_TIMES];
    uint32_t told;
    uint32_t loud;
    uint32_t again;
    uint32_t quick;
    uint32_t calm;
    uint32_t bits;
} fuzz_input;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t near_now(uint64_t second) {
    return g_input.now_s + second % (2 * NEAR_S + 1) - NEAR_S;
}

static void bring_times_near(void) {
    if (g_input.bits % 2 == 0) return;
    g_input.now_s = NEAR_S + g_input.now_s % UINT32_MAX;
    g_input.again_s = near_now(g_input.again_s);
    g_input.message_s = near_now(g_input.message_s);
    g_input.sound_s = near_now(g_input.sound_s);
    g_input.sound_before_s = near_now(g_input.sound_before_s);
    g_input.calm_local_min = g_input.local_min - g_input.calm_local_min % NEAR_DAYS_MIN;
}

static void bring_minutes_near(void) {
    if (g_input.bits / 2 % 2 == 0) return;
    g_input.night_from %= NEAR_MIN;
    g_input.night_to %= NEAR_MIN;
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) g_input.send_at[index] %= NEAR_MIN;
}

static void bring_counts_near(void) {
    if (g_input.bits / 4 % 2 == 0) return;
    g_input.told %= FEW;
    g_input.loud %= FEW;
    g_input.again %= FEW;
    g_input.quick %= FEW;
    g_input.calm %= FEW;
}

static bool minute_too_large(void) {
    bool large = g_input.night_from >= NIGHT || g_input.night_to >= NIGHT;
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) large = large || g_input.send_at[index] >= NIGHT;
    return large;
}

static bool night_now(void) {
    bool found = false;
    for (uint32_t minute = g_input.night_from; minute != g_input.night_to; minute = (minute + 1) % NIGHT) {
        found = found || minute == g_input.local_min % NIGHT;
    }
    return found;
}

static void check_send(const noticesend_answer *answer, bool sounds) {
    uint64_t sum = 0;
    const uint32_t groups[] = {g_input.told, g_input.loud, g_input.again, g_input.quick, g_input.calm};
    for (uint32_t index = 0; index < sizeof groups / sizeof groups[0]; index++) sum += groups[index];
    require(answer->count == sum && sum > g_input.told);
    require(answer->until_s == 0 && answer->until_local_min == 0);
    require(sounds || !answer->sound);
    require(answer->sound || !answer->too_many);
}

static bool anything_waits(bool sounds) {
    return g_input.loud != 0 || g_input.quick != 0 || g_input.calm != 0 || (sounds && g_input.again != 0);
}

static void check_wait(const noticesend_answer *answer, bool sounds) {
    uint64_t second = answer->until_s;
    uint64_t minute = answer->until_local_min;
    require(answer->count == 0 && !answer->sound && !answer->too_many);
    require(anything_waits(sounds) == (second != 0 || minute != 0));
    require(second == 0 || second == UINT64_MAX || second > g_input.now_s);
    if (minute != 0) require(minute > g_input.local_min && minute - g_input.local_min <= NIGHT);
}

static void check_night(const noticesend_answer *answer) {
    uint64_t minute = answer->until_local_min;
    require(answer->move == NOTICESEND_WAIT && answer->until_s == 0);
    require(minute == 0 || minute % NIGHT == g_input.night_to);
}

static void check_day_wait(const noticesend_answer *answer) {
    require(g_input.loud == 0);
    require((answer->until_local_min != 0) == (g_input.calm != 0));
}

static void check_seconds(const noticesend_answer *answer, bool sounds) {
    bool again = sounds && g_input.again != 0;
    uint64_t second = answer->until_s;
    if (second == 0 || second == UINT64_MAX) return;
    bool from_quick = g_input.quick != 0 && second == g_input.message_s + JOINED;
    bool from_again = again && (second == g_input.again_s + AGAIN || second == g_input.sound_s + AGAIN);
    require(from_quick || from_again);
    require(g_input.quick == 0 || second <= g_input.message_s + JOINED || g_input.message_s > UINT64_MAX - JOINED);
}

static void check_answer(const noticesend_answer *answer, bool sounds) {
    bool large = minute_too_large();
    require((answer->move == NOTICESEND_REFUSED) == large);
    if (large) return;
    if (answer->move == NOTICESEND_SEND) check_send(answer, sounds);
    if (answer->move == NOTICESEND_WAIT) check_wait(answer, sounds);
    if (night_now()) {
        check_night(answer);
        return;
    }
    if (answer->move == NOTICESEND_WAIT) {
        check_day_wait(answer);
        check_seconds(answer, sounds);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    bring_times_near();
    bring_minutes_near();
    bring_counts_near();
    noticesend_habits habits = {.night_from = g_input.night_from, .night_to = g_input.night_to, .sounds = g_input.bits / 8 % 2 == 1};
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) habits.send_at[index] = g_input.send_at[index];
    noticesend_open open = {g_input.again_s, g_input.told, g_input.loud, g_input.again, g_input.quick, g_input.calm, g_input.calm_local_min};
    noticesend_before before = {g_input.message_s, g_input.sound_s, g_input.sound_before_s};
    noticesend_clock clock = {g_input.now_s, g_input.local_min};
    noticesend_answer answer = noticesend_next(&habits, &open, &before, &clock);
    check_answer(&answer, habits.sounds);
    return 0;
}
