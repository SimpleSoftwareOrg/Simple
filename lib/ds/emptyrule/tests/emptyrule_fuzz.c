#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/emptyrule/emptyrule.h"
#include "lib/sim/simrng/simrng.h"

enum {
    LOOKS = 4,
    PIECES = 6,
    TIMES = 6,
    KNOWN_SETS = 64,
    EARLY_KNOWN = 64,
    LATE_KNOWN = 128,
    RESET_KNOWN = 256,
    USED_KNOWN = 512,
    STALE = 1024,
    EMPTY = 2048,
    NEAR = 4096,
    ROUND = 8192,
    ROUND_PPM = 100000
};

typedef struct fuzz_look {
    uint64_t shares[PIECES];
    int64_t now_ms;
    int64_t early_ms;
    int64_t late_ms;
    int64_t reset_ms;
    uint32_t used_ppm;
    uint32_t count;
    uint32_t flags;
    uint32_t known;
} fuzz_look;

typedef struct fuzz_kept {
    emptyrule_answer shown;
    emptyrule_verdict last;
    uint32_t in_a_row;
} fuzz_kept;

static fuzz_look g_looks[LOOKS];
static uint8_t g_bytes[sizeof g_looks];
static emptyrule_need g_needs[PIECES];
static emptyrule_state g_state;
static fuzz_kept g_kept;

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
    memcpy(g_looks, g_bytes, sizeof g_looks);
}

static void bring_near(fuzz_look *look) {
    look->now_ms %= ROUND_PPM;
    look->early_ms = look->now_ms + look->early_ms % TIMES;
    look->late_ms = look->now_ms + look->late_ms % TIMES;
    look->reset_ms = look->now_ms + look->reset_ms % TIMES;
    look->used_ppm %= 11 * ROUND_PPM;
    for (uint32_t index = 0; index < PIECES; index++) look->shares[index] %= 5 * ROUND_PPM;
}

static void make_round(fuzz_look *look) {
    look->used_ppm -= look->used_ppm % ROUND_PPM;
    for (uint32_t index = 0; index < PIECES; index++) look->shares[index] -= look->shares[index] % ROUND_PPM;
}

static emptyrule_question question_of(const fuzz_look *look) {
    uint32_t flags = look->flags;
    uint32_t known = look->known % KNOWN_SETS;
    for (uint32_t index = 0; index < PIECES; index++) {
        g_needs[index] = (emptyrule_need){known % 2 == 1, look->shares[index]};
        known /= 2;
    }
    return (emptyrule_question){
        .limit =
            {
                .early_end = {(flags & EARLY_KNOWN) != 0, look->early_ms},
                .late_end = {(flags & LATE_KNOWN) != 0, look->late_ms},
                .reset = {(flags & RESET_KNOWN) != 0, look->reset_ms},
                .used_known = (flags & USED_KNOWN) != 0,
                .used_ppm = look->used_ppm,
                .stale = (flags & STALE) != 0,
                .empty = (flags & EMPTY) != 0,
            },
        .needs = g_needs,
        .count = look->count % (PIECES + 1),
        .now_ms = look->now_ms,
    };
}

static uint32_t sort_known(const emptyrule_question *question, uint64_t *sorted) {
    uint32_t known = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        uint32_t place = known;
        if (!question->needs[index].known) continue;
        while (place > 0 && sorted[place - 1] > question->needs[index].share_ppm) {
            sorted[place] = sorted[place - 1];
            place--;
        }
        sorted[place] = question->needs[index].share_ppm;
        known++;
    }
    return known;
}

static emptyrule_answer plain_work(const emptyrule_question *question) {
    uint64_t sorted[PIECES] = {0};
    uint32_t known = sort_known(question, sorted);
    emptyrule_answer plain = {.guessed = question->count - known};
    unsigned __int128 sum = 0;
    if (known == 0) return plain;
    sum = (unsigned __int128)sorted[(known - 1) / 2] * plain.guessed;
    for (uint32_t index = 0; index < known; index++) sum += sorted[index];
    plain.needed_ppm = sum > UINT64_MAX ? UINT64_MAX : (uint64_t)sum;
    return plain;
}

static bool in_doubt(const emptyrule_question *question) {
    const emptyrule_limit *limit = &question->limit;
    if (limit->stale) return true;
    if (!limit->empty && !limit->used_known) return true;
    return !limit->reset.known || question->now_ms >= limit->reset.at_ms;
}

static bool nobody_knows(const emptyrule_question *question, uint32_t guessed) {
    return question->count > 0 && guessed == question->count;
}

static bool misses(emptyrule_time end, emptyrule_time reset) {
    return end.known && reset.at_ms > end.at_ms;
}

static void plain_verdict(const emptyrule_question *question, uint64_t rest, emptyrule_answer *plain) {
    emptyrule_time reset = question->limit.reset;
    bool may = misses(plain->early_end, reset);
    bool half_known = (uint64_t)plain->guessed * 2 <= question->count;
    plain->verdict = EMPTYRULE_CANNOT_TELL;
    if (may) plain->verdict = EMPTYRULE_MAY_BE_EMPTY;
    if (may && misses(plain->late_end, reset) && half_known) plain->verdict = EMPTYRULE_WILL_BE_EMPTY;
    if (plain->needed_ppm <= rest || (plain->early_end.known && !may)) plain->verdict = EMPTYRULE_ENOUGH;
    if (in_doubt(question) || nobody_knows(question, plain->guessed)) plain->verdict = EMPTYRULE_CANNOT_TELL;
}

static emptyrule_answer plain_answer(const emptyrule_question *question) {
    const emptyrule_limit *limit = &question->limit;
    emptyrule_answer plain = plain_work(question);
    int64_t left = limit->empty ? 0 : (int64_t)EMPTYRULE_WHOLE_PPM - limit->used_ppm;
    uint64_t rest = left > 0 ? (uint64_t)left : 0;
    emptyrule_time now = {true, question->now_ms};
    plain.early_end = rest == 0 ? now : limit->early_end;
    plain.late_end = rest == 0 ? now : limit->late_end;
    plain.reset = limit->reset;
    plain.reset.known = limit->reset.known && limit->reset.at_ms > question->now_ms;
    plain_verdict(question, rest, &plain);
    if (plain.verdict == EMPTYRULE_ENOUGH) plain.fits_ppm = plain.needed_ppm;
    if (plain.verdict >= EMPTYRULE_MAY_BE_EMPTY) {
        plain.fits_ppm = rest;
        return plain;
    }
    plain.early_end.known = false;
    plain.late_end.known = false;
    return plain;
}

static void require_time(emptyrule_time time, emptyrule_time plain) {
    require(time.known == plain.known);
    require(!time.known || time.at_ms == plain.at_ms);
}

static void require_same(const emptyrule_answer *answer, const emptyrule_answer *plain) {
    require(answer->verdict == plain->verdict);
    require(answer->guessed == plain->guessed);
    require(answer->needed_ppm == plain->needed_ppm);
    require(answer->fits_ppm == plain->fits_ppm);
    require_time(answer->early_end, plain->early_end);
    require_time(answer->late_end, plain->late_end);
    require_time(answer->reset, plain->reset);
}

static void keep(const emptyrule_answer *answer) {
    bool taken_back = g_kept.shown.verdict == EMPTYRULE_ENOUGH && answer->verdict == EMPTYRULE_CANNOT_TELL;
    g_kept.in_a_row = answer->verdict == g_kept.last ? g_kept.in_a_row + 1 : 1;
    g_kept.last = answer->verdict;
    if (g_kept.in_a_row >= 2 || taken_back || answer->verdict == g_kept.shown.verdict) g_kept.shown = *answer;
}

static void check_look(fuzz_look *look) {
    emptyrule_question question;
    emptyrule_answer plain;
    emptyrule_answer answer;
    if ((look->flags & NEAR) != 0) bring_near(look);
    if ((look->flags & ROUND) != 0) make_round(look);
    question = question_of(look);
    plain = plain_answer(&question);
    answer = emptyrule_judge(&question);
    require_same(&answer, &plain);
    keep(&plain);
    answer = emptyrule_look(&g_state, &question);
    require_same(&answer, &g_kept.shown);
    require(answer.verdict != EMPTYRULE_ENOUGH || !in_doubt(&question));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_state, 0, sizeof g_state);
    memset(&g_kept, 0, sizeof g_kept);
    fill(data, size);
    for (uint32_t index = 0; index < LOOKS; index++) check_look(&g_looks[index]);
    return 0;
}
