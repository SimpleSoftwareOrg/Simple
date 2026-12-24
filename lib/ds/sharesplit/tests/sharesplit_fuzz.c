#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/sim/simrng/simrng.h"

enum {
    RUNS = 6,
    STEPS = 48,
    WILD_ONE_IN = 16,
    ANY_ORDER_ONE_IN = 5,
    UNPRICED_ONE_IN = 24,
    NEAR_PRICE = 100000,
    NEAR_USED = 200000,
    LEAST_SHIFT = 24,
    SHIFTS = 40
};

typedef struct fuzz_step {
    uint8_t kind;
    uint8_t count;
    uint32_t before_ppm;
    uint32_t after_ppm;
    uint64_t prices[RUNS];
    uint8_t shifts[RUNS];
} fuzz_step;

static fuzz_step g_step;
static uint8_t g_bytes[STEPS * sizeof(fuzz_step)];
static sharesplit_run g_runs[RUNS];
static sharesplit_part g_parts[RUNS];
static sharesplit_book g_book;
static uint64_t g_past_prices[SHARESPLIT_RISES];
static uint64_t g_past_rises[SHARESPLIT_RISES];
static uint32_t g_past;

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
}

static void bring_near(bool wild) {
    uint32_t most = wild ? 2 * SHARESPLIT_USED_MOST_PPM : NEAR_USED;
    g_step.before_ppm %= most;
    g_step.after_ppm %= most;
    if (!wild && g_step.kind % ANY_ORDER_ONE_IN != 0) g_step.after_ppm += g_step.before_ppm;
}

static sharesplit_question question_of(void) {
    bool wild = g_step.kind % WILD_ONE_IN == 0;
    bring_near(wild);
    for (uint32_t index = 0; index < RUNS; index++) {
        uint32_t shift = LEAST_SHIFT + g_step.shifts[index] % SHIFTS;
        uint64_t price = wild ? g_step.prices[index] >> shift : g_step.prices[index] % NEAR_PRICE;
        g_runs[index] = (sharesplit_run){index + 1u, price, g_step.shifts[index] % UNPRICED_ONE_IN != 0};
        g_parts[index] = (sharesplit_part){0};
    }
    return (sharesplit_question){
        .runs = g_runs,
        .count = g_step.count % (RUNS + 1u),
        .before_ppm = g_step.before_ppm,
        .after_ppm = g_step.after_ppm,
    };
}

static unsigned __int128 plain_sum(uint32_t count) {
    unsigned __int128 sum = 0;
    for (uint32_t index = 0; index < count; index++) sum += g_runs[index].price_known ? g_runs[index].list_price : 0;
    return sum;
}

static uint64_t plain_rise(const sharesplit_question *question) {
    int64_t rise = (int64_t)question->after_ppm - question->before_ppm;
    if (rise <= -SHARESPLIT_POINT_PPM) return question->after_ppm;
    return rise < 0 ? 0 : (uint64_t)rise;
}

static uint32_t lower_than(uint32_t place) {
    uint32_t lower = 0;
    for (uint32_t index = 0; index < g_past; index++) {
        unsigned __int128 other = (unsigned __int128)g_past_rises[index] * g_past_prices[place];
        lower += other < (unsigned __int128)g_past_rises[place] * g_past_prices[index];
    }
    return lower;
}

static uint32_t not_above(uint32_t place) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_past; index++) {
        unsigned __int128 other = (unsigned __int128)g_past_rises[index] * g_past_prices[place];
        count += other <= (unsigned __int128)g_past_rises[place] * g_past_prices[index];
    }
    return count;
}

static uint64_t plain_usual(uint64_t price) {
    uint32_t wanted = (g_past - 1) / 2;
    uint32_t place = 0;
    while (lower_than(place) > wanted || not_above(place) <= wanted) place++;
    return (uint64_t)((unsigned __int128)price * g_past_rises[place] / g_past_prices[place]);
}

static void remember(uint64_t price, uint64_t explained_ppm) {
    if (g_past == SHARESPLIT_RISES) {
        memmove(g_past_prices, g_past_prices + 1, sizeof g_past_prices - sizeof g_past_prices[0]);
        memmove(g_past_rises, g_past_rises + 1, sizeof g_past_rises - sizeof g_past_rises[0]);
        g_past--;
    }
    g_past_prices[g_past] = price;
    g_past_rises[g_past] = explained_ppm;
    g_past++;
}

static void check_parts(const sharesplit_question *question, const sharesplit_answer *answer, uint64_t price) {
    uint64_t parts_ppm = 0;
    uint32_t without_price = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        uint64_t exact = price == 0 ? 0 : (uint64_t)((unsigned __int128)answer->explained_ppm * g_runs[index].list_price / price);
        require(g_parts[index].run == g_runs[index].run && g_parts[index].known == g_runs[index].price_known);
        if (g_parts[index].known) require(g_parts[index].share_ppm >= exact && g_parts[index].share_ppm < exact + RUNS);
        if (!g_parts[index].known) require(g_parts[index].share_ppm == 0);
        without_price += !g_parts[index].known;
        parts_ppm += g_parts[index].share_ppm;
    }
    require(without_price == answer->runs_without_price);
    require(parts_ppm == answer->explained_ppm && parts_ppm + answer->not_explained_ppm == answer->rise_ppm);
}

static uint64_t plain_explained(uint64_t rise_ppm, uint64_t price) {
    uint64_t twice = g_past < SHARESPLIT_ENOUGH ? UINT64_MAX : plain_usual(2 * price);
    if (price == 0) return 0;
    return twice < rise_ppm ? twice : rise_ppm;
}

static void check_taken(const sharesplit_question *question, const sharesplit_answer *answer, uint64_t price) {
    bool fell = (int64_t)question->after_ppm - question->before_ppm <= -SHARESPLIT_POINT_PPM;
    require(answer->rise_ppm == plain_rise(question));
    require(answer->moved == (fell || answer->rise_ppm != 0));
    require(answer->explained_ppm == plain_explained(answer->rise_ppm, price));
    check_parts(question, answer, price);
    if (answer->explained_ppm != 0 && answer->runs_without_price == 0 && !fell) remember(price, answer->explained_ppm);
}

static void check_expected(uint64_t price) {
    sharesplit_expected expected = sharesplit_expect(&g_book, price);
    require(expected.known == (g_past >= SHARESPLIT_ENOUGH && price <= SHARESPLIT_PRICE_MOST));
    require(expected.share_ppm == (expected.known ? plain_usual(price) : 0));
}

static void step(void) {
    sharesplit_question question = question_of();
    sharesplit_answer answer = {0};
    unsigned __int128 price = plain_sum(question.count);
    bool small = question.before_ppm <= SHARESPLIT_USED_MOST_PPM && question.after_ppm <= SHARESPLIT_USED_MOST_PPM;
    bool taken = sharesplit_add(&g_book, &question, g_parts, &answer);
    require(taken == (small && price <= SHARESPLIT_PRICE_MOST));
    if (taken) check_taken(&question, &answer, (uint64_t)price);
    check_expected(g_step.prices[0]);
    check_expected(g_step.prices[0] % NEAR_PRICE);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_book, 0, sizeof g_book);
    g_past = 0;
    fill(data, size);
    for (size_t place = 0; place < sizeof g_bytes; place += sizeof g_step) {
        memcpy(&g_step, g_bytes + place, sizeof g_step);
        step();
    }
    return 0;
}
