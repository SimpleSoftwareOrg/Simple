#include <stdbool.h>

#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/billsum/billsum.h"

enum { ROUNDS = 1000, SEED = 1857, ANY_PRICE = 100200, ANY_PIECES = 102, ANY_PERCENT = 102, ANY_REASON = 7, MOST_TURNOVER = 1000000 };

typedef struct plain_sum {
    int64_t cents;
    uint32_t sold;
    uint32_t free;
    uint32_t lines;
} plain_sum;

static billsum_line any_line(simrng_t *random) {
    billsum_line line = {.pieces = (uint16_t)simrng_below(random, ANY_PIECES), .reason = (uint8_t)simrng_below(random, ANY_REASON)};
    if (line.reason != 0 && simrng_below(random, ANY_REASON) != 0) return line;
    if (simrng_below(random, 2) == 0) line.reason = 0;
    line.price_cents = (int32_t)simrng_below(random, simrng_below(random, 2) == 0 ? ANY_PRICE : ANY_PIECES);
    line.percent_off = (uint8_t)simrng_below(random, ANY_PERCENT);
    return line;
}

static void count_plain(plain_sum *plain, const billsum_line *line) {
    int64_t hundredths = (int64_t)line->price_cents * line->pieces * (100 - line->percent_off);
    plain->lines++;
    if (line->reason != 0) {
        plain->free += line->pieces;
        return;
    }
    plain->sold += line->pieces;
    plain->cents += hundredths / 100 + (hundredths % 100 >= 50 ? 1 : 0);
}

static bool adds_up(const billsum_total *total, const plain_sum *plain) {
    uint32_t free = 0;
    for (uint32_t reason = 1; reason < BILLSUM_REASONS; reason++) free += total->pieces[reason];
    return total->turnover_cents == plain->cents && total->listed_cents - total->discount_cents == total->turnover_cents &&
           total->due_cents == total->turnover_cents + total->tip_cents && total->pieces[0] == plain->sold && free == plain->free &&
           total->lines == plain->lines && total->discount_cents >= 0 && total->turnover_cents <= MOST_TURNOVER;
}

static void t_any_1000_lines_and_tips_add_up_to_the_cent(ctest_t *test) {
    simrng_t random;
    uint32_t wrong = 0;
    simrng_seed(&random, SEED);
    for (uint32_t bill = 0; bill < ROUNDS; bill++) {
        billsum_total total = {0};
        plain_sum plain = {0};
        for (uint32_t step = 0; step < ROUNDS; step++) {
            billsum_line line = any_line(&random);
            if (simrng_below(&random, ANY_REASON) == 0) (void)billsum_set_tip(&total, (int64_t)simrng_below(&random, ANY_PRICE));
            if (billsum_add_line(&total, &line) == BILLSUM_FINE) count_plain(&plain, &line);
            if (!adds_up(&total, &plain)) wrong++;
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static bool tips_are_good(int64_t turnover, const uint8_t rates[3]) {
    billsum_tips tips = {0};
    int64_t before = 0;
    if (billsum_suggest_tips(turnover, rates, &tips) != BILLSUM_FINE || tips.count == 0) return false;
    for (uint32_t index = 0; index < tips.count; index++) {
        if (tips.cents[index] % 50 != 0 || tips.cents[index] < before + 50 || tips.cents[index] > 50000) return false;
        before = tips.cents[index];
    }
    return tips.count == 3 || turnover * rates[tips.count] >= 5002500;
}

static void t_the_tips_differ_and_end_in_half_euros_for_every_bill(ctest_t *test) {
    static const uint8_t usual[3] = {5, 10, 20};
    static const uint8_t close[3] = {1, 2, 3};
    uint32_t wrong = 0;
    for (int64_t turnover = 1; turnover <= MOST_TURNOVER; turnover++) {
        wrong += !tips_are_good(turnover, usual);
        wrong += !tips_are_good(turnover, close);
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static bool parts_are_good(int64_t total, uint32_t parts) {
    int64_t sum = 0;
    for (uint32_t part = 0; part < parts; part++) {
        int64_t cents = 0;
        if (billsum_share(total, parts, part, &cents) != BILLSUM_FINE) return false;
        if (cents != total / parts && cents != total / parts + 1) return false;
        sum += cents;
    }
    return sum == total;
}

static void t_the_parts_of_a_bill_lose_no_cent(ctest_t *test) {
    simrng_t random;
    uint32_t wrong = 0;
    simrng_seed(&random, SEED);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        uint32_t parts = 1 + (uint32_t)simrng_below(&random, 64);
        wrong += !parts_are_good((int64_t)parts + (int64_t)simrng_below(&random, ANY_PRICE), parts);
    }
    CHECK_EQ_U64(test, wrong, 0);
}

CTEST_SUITE("billsum_random", {"any_1000_lines_and_tips_add_up_to_the_cent", t_any_1000_lines_and_tips_add_up_to_the_cent},
            {"the_tips_differ_and_end_in_half_euros_for_every_bill", t_the_tips_differ_and_end_in_half_euros_for_every_bill},
            {"the_parts_of_a_bill_lose_no_cent", t_the_parts_of_a_bill_lose_no_cent})
