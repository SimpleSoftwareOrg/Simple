#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/paceline/paceline.h"
#include "lib/sim/simrng/simrng.h"

enum {
    STEPS = 4,
    USED_KNOWN = 1,
    RESET_KNOWN = 2,
    PACE_KNOWN = 4,
    ANSWERED = 8,
    LIMIT_RESET = 16,
    BEGUN = 32,
    NEAR = 64,
    USUAL = 128,
    WILD_PACE = 256,
    WORDS = 6,
    HOURS = 200
};

typedef struct fuzz_input {
    uint32_t flags;
    uint32_t word;
    paceline_rule rule;
    int64_t now_us;
    int64_t times[STEPS];
    uint64_t length_us;
    uint64_t pace;
    uint32_t used[STEPS];
    uint32_t reserved_ppm;
    uint32_t expected_ppm;
} fuzz_input;

static fuzz_input g_input;
static uint8_t g_bytes[sizeof(fuzz_input)];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void fill(const uint8_t *data, size_t size) {
    simrng_t random;
    uint64_t seed = size;
    for (size_t index = 0; index < size; index++) seed = seed * 31 + data[index];
    simrng_seed(&random, seed);
    for (size_t index = 0; index < sizeof g_bytes; index++) g_bytes[index] = (uint8_t)simrng_below(&random, UINT8_MAX + 1u);
    if (size != 0) memcpy(g_bytes, data, size < sizeof g_bytes ? size : sizeof g_bytes);
    memcpy(&g_input, g_bytes, sizeof g_input);
}

static int64_t remainder_of(int64_t value, uint64_t most) {
    return (int64_t)((uint64_t)value % (most + 1));
}

static bool flag(uint32_t which) {
    return (g_input.flags & which) != 0;
}

static void bring_near(void) {
    uint64_t length = g_input.length_us % (HOURS * PACELINE_HOUR_US) + 1;
    g_input.length_us = length;
    g_input.now_us = remainder_of(g_input.now_us, PACELINE_LENGTH_MOST_US);
    g_input.times[0] = g_input.now_us - remainder_of(g_input.times[0], PACELINE_HOUR_US);
    g_input.times[1] = g_input.now_us + 1 + remainder_of(g_input.times[1], length);
    g_input.times[2] = g_input.now_us - remainder_of(g_input.times[2], length);
    g_input.times[3] = g_input.now_us + remainder_of(g_input.times[3], length);
    g_input.rule.goal_ppm %= 2 * PACELINE_WHOLE_PPM;
    g_input.rule.reserve_ppm %= 2 * PACELINE_WHOLE_PPM;
    g_input.rule.ahead_ppm %= PACELINE_WHOLE_PPM;
    g_input.rule.open_us %= length;
    if (!flag(WILD_PACE)) g_input.pace %= PACELINE_WHOLE_PPM;
    g_input.used[0] %= 2 * PACELINE_WHOLE_PPM;
    g_input.reserved_ppm %= PACELINE_WHOLE_PPM;
    g_input.expected_ppm %= PACELINE_WHOLE_PPM;
}

static paceline_reading reading_of(uint32_t used_ppm) {
    return (paceline_reading){
        .sampled_us = g_input.times[0],
        .reset_us = g_input.times[1],
        .length_us = g_input.length_us,
        .pace_ppm_per_hour = g_input.pace,
        .used_ppm = used_ppm,
        .used_known = flag(USED_KNOWN),
        .reset_known = flag(RESET_KNOWN),
        .pace_known = flag(PACE_KNOWN),
    };
}

static paceline_question question_of(void) {
    return (paceline_question){
        .limit = {g_input.times[2], g_input.times[3], flag(ANSWERED), flag(LIMIT_RESET)},
        .word = (paceline_word)(g_input.word % WORDS),
        .reserved_ppm = g_input.reserved_ppm,
        .expected_ppm = g_input.expected_ppm,
        .begun = flag(BEGUN),
    };
}

static bool plain_period(const paceline_reading *reading) {
    return reading->reset_known && reading->reset_us > g_input.now_us && reading->length_us <= PACELINE_LENGTH_MOST_US;
}

static bool plain_fresh(const paceline_reading *reading) {
    __int128 age = (__int128)g_input.now_us - reading->sampled_us;
    __int128 whole = (__int128)reading->reset_us - reading->sampled_us;
    bool period = plain_period(reading) && whole <= reading->length_us;
    return period && reading->used_known && age >= 0 && age <= g_input.rule.fresh_us;
}

static void check_forecast(const paceline_reading *reading) {
    paceline_forecast forecast = paceline_forecast_of(&g_input.rule, reading, g_input.now_us);
    unsigned __int128 rise = 0;
    require(forecast.known == (plain_fresh(reading) && reading->pace_known));
    if (!forecast.known) return;
    rise = (unsigned __int128)reading->pace_ppm_per_hour * (uint64_t)(reading->reset_us - reading->sampled_us);
    require(forecast.at_reset_ppm == (rise > UINT64_MAX ? UINT64_MAX : (uint64_t)(rise / PACELINE_HOUR_US) + reading->used_ppm));
}

static __int128 plain_goal(void) {
    return g_input.rule.goal_ppm > PACELINE_WHOLE_PPM ? PACELINE_WHOLE_PPM : g_input.rule.goal_ppm;
}

static __int128 plain_allowed(const paceline_reading *reading, const paceline_question *question) {
    __int128 left = (__int128)reading->reset_us - g_input.now_us;
    __int128 line = plain_goal() * (reading->length_us - left) / reading->length_us + g_input.rule.ahead_ppm;
    __int128 most = question->begun ? plain_goal() : plain_goal() - g_input.rule.reserve_ppm;
    if (question->word == PACELINE_WORD_RUN || left <= g_input.rule.open_us) return plain_goal();
    if (most < 0) most = 0;
    return line < most ? line : most;
}

static bool plain_limited(const paceline_limit *limit, const paceline_reading *reading) {
    __int128 now = g_input.now_us;
    __int128 end = (__int128)limit->answered_us + reading->length_us;
    bool period = plain_period(reading);
    if (!limit->answered) return false;
    if (limit->reset_known) return now < limit->reset_us;
    if (reading->reset_known && now >= reading->reset_us && reading->reset_us > limit->answered_us) return false;
    if (reading->length_us == 0) return period && limit->answered_us >= reading->reset_us;
    return period ? end >= reading->reset_us : now < end;
}

static paceline_start plain_start(const paceline_reading *reading, const paceline_question *question) {
    paceline_forecast forecast = paceline_forecast_of(&g_input.rule, reading, g_input.now_us);
    __int128 wanted = (__int128)reading->used_ppm + question->reserved_ppm + question->expected_ppm;
    bool slow = question->word == PACELINE_WORD_SLOW;
    if (question->word == PACELINE_WORD_STOP) return PACELINE_START_STOPPED;
    if (plain_limited(&question->limit, reading)) return PACELINE_START_LIMITED;
    if (!plain_fresh(reading) || (slow && !forecast.known)) return PACELINE_START_UNKNOWN;
    if (slow && forecast.at_reset_ppm > plain_goal()) return PACELINE_START_TOO_FAST;
    return wanted <= plain_allowed(reading, question) ? PACELINE_START_NOW : PACELINE_START_NO_ROOM;
}

static bool starts(const paceline_reading *reading, const paceline_question *question) {
    paceline_start start = paceline_may_start(&g_input.rule, reading, question, g_input.now_us).start;
    require(start == plain_start(reading, question));
    return start == PACELINE_START_NOW;
}

static void check_start(const paceline_reading *reading, const paceline_reading *lower) {
    paceline_question question = question_of();
    if (starts(reading, &question)) require(starts(lower, &question));
}

static void check_edge(const paceline_reading *reading) {
    paceline_question question = question_of();
    paceline_reading edge = *reading;
    __int128 used = 0;
    if (!plain_fresh(reading)) return;
    used = plain_allowed(reading, &question) - question.reserved_ppm - question.expected_ppm;
    if (used < 0) return;
    edge.used_ppm = (uint32_t)used;
    (void)starts(&edge, &question);
    edge.used_ppm++;
    (void)starts(&edge, &question);
}

static void check_follow(void) {
    paceline_state state = {0};
    for (uint32_t step = 0; step < STEPS; step++) {
        paceline_reading reading = reading_of(g_input.used[step]);
        paceline_forecast forecast;
        paceline_pace pace;
        reading.sampled_us = g_input.times[step];
        forecast = paceline_forecast_of(&g_input.rule, &reading, g_input.times[step]);
        pace = paceline_follow(&g_input.rule, &state, &reading, g_input.times[step]);
        require((pace == PACELINE_UNKNOWN) == !forecast.known);
        require(pace == state.pace);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    paceline_reading reading;
    paceline_reading lower;
    fill(data, size);
    if (flag(NEAR)) bring_near();
    if (flag(USUAL)) g_input.rule = paceline_usual();
    reading = reading_of(g_input.used[0]);
    lower = reading;
    lower.used_ppm = reading.used_ppm == 0 ? 0 : g_input.used[1] % reading.used_ppm;
    check_forecast(&reading);
    check_start(&reading, &lower);
    check_edge(&reading);
    check_follow();
    return 0;
}
