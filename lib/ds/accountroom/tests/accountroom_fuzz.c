#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/accountroom/accountroom.h"
#include "lib/sim/simrng/simrng.h"

enum { FUZZ_HOUR_MS = 3600000, FUZZ_MS_US = 1000, FUZZ_USUAL_HOUR_PPM = 50000 };

static const uint64_t FUZZ_NEAR_BIT = UINT64_C(1) << 63;
static const uint64_t FUZZ_AGENT_BIT = UINT64_C(1) << 62;
static const uint64_t FUZZ_USUAL_BIT = UINT64_C(1) << 61;
static const uint64_t FUZZ_KNOWN_BITS = (UINT64_C(1) << 60) - 1;
static const uint64_t FUZZ_DAY_US = 86400000000;
static const uint64_t FUZZ_LEFT_BASE = UINT64_C(1) << 56;
static const uint64_t FUZZ_HOUR_BASE = UINT64_C(1);

typedef struct fuzz_input {
    uint64_t flags;
    uint32_t window_count;
    int64_t now_us;
    uint64_t fresh_us;
    uint64_t run_us;
    uint32_t kind;
    int64_t sampled_us[ACCOUNTROOM_WINDOWS];
    int64_t reset_us[ACCOUNTROOM_WINDOWS];
    uint64_t length_us[ACCOUNTROOM_WINDOWS];
    uint32_t left_ppm[ACCOUNTROOM_WINDOWS];
    uint32_t fresh_ppm[ACCOUNTROOM_WINDOWS];
    uint64_t hour_ppm[ACCOUNTROOM_WINDOWS][ACCOUNTROOM_KINDS];
} fuzz_input;

static fuzz_input g_input;
static uint8_t g_bytes[sizeof(fuzz_input)];
static accountroom_account g_account;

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

static bool has_bit(uint64_t bit) {
    return (g_input.flags & bit) != 0;
}

static int64_t remainder_of(int64_t value, uint64_t most) {
    return (int64_t)((uint64_t)value % (most + 1));
}

static void bring_window_near(uint32_t place) {
    uint64_t length = g_input.length_us[place] % ACCOUNTROOM_LENGTH_MOST_US + 1;
    uint64_t age = (uint64_t)g_input.sampled_us[place] % (g_input.fresh_us + 1);
    uint64_t wait = (uint64_t)g_input.reset_us[place] % length + 1;
    g_input.length_us[place] = length;
    g_input.sampled_us[place] = g_input.now_us - (int64_t)age;
    g_input.reset_us[place] = g_input.now_us + (int64_t)wait;
    g_input.left_ppm[place] %= ACCOUNTROOM_WHOLE_PPM + 1;
    g_input.fresh_ppm[place] %= ACCOUNTROOM_WHOLE_PPM + 1;
    for (uint32_t kind = 0; kind < ACCOUNTROOM_KINDS; kind++) {
        g_input.hour_ppm[place][kind] %= ACCOUNTROOM_HOUR_MOST_PPM + 1;
    }
}

static void bring_usual(void) {
    g_input.flags |= FUZZ_AGENT_BIT | FUZZ_KNOWN_BITS;
    g_input.run_us = g_input.run_us % FUZZ_DAY_US + 1;
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        uint64_t wait = (uint64_t)(g_input.reset_us[place] - g_input.now_us) % FUZZ_DAY_US + 1;
        g_input.reset_us[place] = g_input.now_us + (int64_t)wait;
        g_input.hour_ppm[place][g_input.kind] %= FUZZ_USUAL_HOUR_PPM;
    }
}

static void bring_near(void) {
    g_input.window_count = g_input.window_count % ACCOUNTROOM_WINDOWS + 1;
    g_input.now_us = remainder_of(g_input.now_us, ACCOUNTROOM_LENGTH_MOST_US);
    g_input.fresh_us = g_input.fresh_us % ACCOUNTROOM_LENGTH_MOST_US + 1;
    g_input.run_us = g_input.run_us % ACCOUNTROOM_LENGTH_MOST_US + 1;
    g_input.kind %= ACCOUNTROOM_KINDS;
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) bring_window_near(place);
    if (has_bit(FUZZ_USUAL_BIT)) bring_usual();
}

static accountroom_question build_inputs(void) {
    g_account.window_count = g_input.window_count;
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        accountroom_window *window = &g_account.window[place];
        window->sampled_us = g_input.sampled_us[place];
        window->reset_us = g_input.reset_us[place];
        window->length_us = g_input.length_us[place];
        window->left_ppm = g_input.left_ppm[place];
        window->fresh_ppm = g_input.fresh_ppm[place];
        window->left_known = has_bit(FUZZ_LEFT_BASE << place);
        for (uint32_t kind = 0; kind < ACCOUNTROOM_KINDS; kind++) {
            window->hour_ppm[kind] = g_input.hour_ppm[place][kind];
            window->hour_known[kind] = has_bit(FUZZ_HOUR_BASE << (place * ACCOUNTROOM_KINDS + kind));
        }
    }
    return (accountroom_question){
        .now_us = g_input.now_us,
        .fresh_us = g_input.fresh_us,
        .run_us = g_input.run_us,
        .kind = g_input.kind,
        .needs_agent = has_bit(FUZZ_AGENT_BIT),
    };
}

static bool plain_good(const accountroom_window *window, const accountroom_question *question) {
    __int128 age = (__int128)question->now_us - window->sampled_us;
    __int128 span = (__int128)window->reset_us - window->sampled_us;
    if (!window->left_known || window->reset_us <= question->now_us) return false;
    if (window->sampled_us > question->now_us || age > question->fresh_us) return false;
    if (window->length_us > ACCOUNTROOM_LENGTH_MOST_US || span > window->length_us) return false;
    return window->left_ppm <= ACCOUNTROOM_WHOLE_PPM && window->fresh_ppm <= ACCOUNTROOM_WHOLE_PPM &&
           window->hour_known[question->kind] && window->hour_ppm[question->kind] <= ACCOUNTROOM_HOUR_MOST_PPM;
}

static void check_empty(accountroom_answer answer, accountroom_verdict verdict) {
    require(answer.verdict == verdict);
    require(answer.narrowest == ACCOUNTROOM_NO_WINDOW && answer.side_by_side == 0);
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        require(!answer.known[place] && answer.agent_ms[place] == 0);
    }
}

static void check_same(accountroom_answer first, accountroom_answer second) {
    require(first.verdict == second.verdict);
    require(first.narrowest == second.narrowest);
    require(first.side_by_side == second.side_by_side);
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        require(first.known[place] == second.known[place]);
        require(first.agent_ms[place] == second.agent_ms[place]);
    }
}

static bool fits_both(const accountroom_window *window, const accountroom_question *question, unsigned __int128 side) {
    unsigned __int128 left_time = (unsigned __int128)((__int128)window->reset_us - question->now_us);
    unsigned __int128 first_us = question->run_us < left_time ? question->run_us : left_time;
    unsigned __int128 rest_us = question->run_us - first_us;
    unsigned __int128 first_ms;
    unsigned __int128 rest_ms;
    unsigned __int128 hour = window->hour_ppm[question->kind] != 0 ? window->hour_ppm[question->kind] : 1;
    if (rest_us > window->length_us) rest_us = window->length_us;
    first_ms = (first_us + (FUZZ_MS_US - 1)) / FUZZ_MS_US;
    rest_ms = (rest_us + (FUZZ_MS_US - 1)) / FUZZ_MS_US;
    return side * hour * first_ms <= (unsigned __int128)window->left_ppm * FUZZ_HOUR_MS &&
           side * hour * rest_ms <= (unsigned __int128)window->fresh_ppm * FUZZ_HOUR_MS;
}

static void check_known_answer(const accountroom_question *question, accountroom_answer answer) {
    require(answer.verdict == (answer.side_by_side != 0 ? ACCOUNTROOM_ROOM : ACCOUNTROOM_FULL));
    require(answer.narrowest < g_account.window_count);
    for (uint32_t place = 0; place < g_account.window_count; place++) {
        const accountroom_window *window = &g_account.window[place];
        require(fits_both(window, question, answer.side_by_side));
    }
    require(!fits_both(&g_account.window[answer.narrowest], question, (unsigned __int128)answer.side_by_side + 1));
}

static bool check_windows(const accountroom_question *question, accountroom_answer answer) {
    bool all_good = true;
    for (uint32_t place = 0; place < g_account.window_count; place++) {
        const accountroom_window *window = &g_account.window[place];
        bool good = plain_good(window, question);
        unsigned __int128 hour = window->hour_ppm[question->kind] != 0 ? window->hour_ppm[question->kind] : 1;
        require(answer.known[place] == good);
        if (!good) {
            all_good = false;
            require(answer.agent_ms[place] == 0);
        } else {
            require(answer.agent_ms[place] == (uint64_t)((unsigned __int128)window->left_ppm * FUZZ_HOUR_MS / hour));
        }
    }
    return all_good;
}

static void check_answer(const accountroom_question *question, accountroom_answer answer) {
    if (!question->needs_agent) {
        check_empty(answer, ACCOUNTROOM_NOT_NEEDED);
        return;
    }
    if (question->kind >= ACCOUNTROOM_KINDS || g_account.window_count == 0 || g_account.window_count > ACCOUNTROOM_WINDOWS) {
        check_empty(answer, ACCOUNTROOM_UNKNOWN);
        return;
    }
    if (!check_windows(question, answer) || question->run_us == 0 || question->run_us > ACCOUNTROOM_LENGTH_MOST_US) {
        require(answer.verdict == ACCOUNTROOM_UNKNOWN && answer.narrowest == ACCOUNTROOM_NO_WINDOW && answer.side_by_side == 0);
        return;
    }
    check_known_answer(question, answer);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    accountroom_question question;
    accountroom_answer first;
    accountroom_answer second;
    fill(data, size);
    if (has_bit(FUZZ_NEAR_BIT)) bring_near();
    question = build_inputs();
    first = accountroom_of(&g_account, &question);
    second = accountroom_of(&g_account, &question);
    check_same(first, second);
    check_answer(&question, first);
    return 0;
}
