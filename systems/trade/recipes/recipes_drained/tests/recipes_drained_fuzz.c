#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/trade/recipes/recipes_drained/tests/recipes_drained_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 4, LINES_MAX = 16, SETTLE_TICKS = 128, SETTLE_GAP_S = 61, START_S = 1800000000 };

static const uint16_t change_kinds[3] = {RECIPES_RECIPE_SET, RECIPES_RECIPE_DROPPED, RECIPES_SIZE_SET};
static const uint32_t products[4] = {DRAINED_BENCH_GIN_TONIC, DRAINED_BENCH_TICKET, DRAINED_BENCH_GIN, DRAINED_BENCH_BEER};
static int64_t now_s;

static bool night_is_sound(const recipes_drained_book *book, uint32_t place) {
    const recipes_drained_night *night = &book->nights[place];
    if (night->night == 0) return night->pending == 0u && night->sent == 0u;
    if (recipes_drained_slot(night->night) != place) return false;
    return night->pending <= 1u && night->sent <= 1u && night->sent_gen <= book->gen;
}

static bool book_is_sound(void) {
    const recipes_drained_book *book = drained_bench_book();
    if (book->settled_gen > book->gen) return false;
    for (uint32_t place = 0; place < RECIPES_DRAINED_NIGHTS; place++) {
        if (!night_is_sound(book, place)) return false;
    }
    return true;
}

static bool run_is_sound(const drained_bench_run *run) {
    recipes_night_drained head;
    recipes_drained_stock first;
    clock_wake wake;
    if (drained_bench_sent(run) > RECIPES_DRAINED_PER_WAKE) return false;
    for (uint32_t index = 0; index < run->count; index++) {
        if (run->emits[index].kind != RECIPES_NIGHT_DRAINED) continue;
        if (!drained_bench_night(run, index, &head, &first) || head.count > RECIPES_DRAINED_MAX) return false;
        if (head.night < RECIPES_NIGHT_MIN || head.night > RECIPES_NIGHT_MAX) return false;
    }
    if (!drained_bench_wake(run, &wake)) return true;
    return wake.after_s >= 1u && wake.after_s <= 3600u;
}

static void sell(const uint8_t *step) {
    int32_t night = DRAINED_BENCH_NIGHT + step[1] * 3;
    const recipes_sold_night *slot = &drained_bench_sold()->nights[recipes_sold_slot(night)];
    if (slot->night != night || slot->count < LINES_MAX) {
        drained_bench_sold_line(night, products[step[2] % 4u], 1 + step[3] * 1000, step[3]);
    }
    drained_bench_night_sold(night, now_s);
}

static void change(const uint8_t *step) {
    recipes_book *recipes = drained_bench_recipes();
    if (step[1] % 4u == 3u && recipes->link_count < LINES_MAX) drained_bench_article(DRAINED_BENCH_BEER, 1 + step[2] * 1000, now_s);
    recipes->recipes[0].parts[0].amount_milli = 1 + step[2] * 1000;
    drained_bench_change(change_kinds[step[1] % 3u], products[step[3] % 3u], now_s);
}

static bool take_step(const uint8_t *step) {
    now_s += 1;
    if (step[0] % 4u == 0u) sell(step);
    if (step[0] % 4u == 1u) change(step);
    if (step[0] % 4u == 3u) now_s += step[1] * step[2];
    if (step[0] % 4u == 2u) return run_is_sound(drained_bench_tick(now_s));
    return true;
}

static bool settles(void) {
    for (uint32_t tick = 0; tick < SETTLE_TICKS; tick++) {
        const drained_bench_run *run;
        now_s += SETTLE_GAP_S;
        run = drained_bench_tick(now_s);
        if (!run_is_sound(run) || !book_is_sound()) return false;
        if (drained_bench_sent(run) == 0u) return true;
    }
    return false;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    drained_bench_reset();
    drained_bench_menu();
    now_s = START_S;
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        if (!take_step(data + place) || !book_is_sound()) abort();
    }
    if (!settles()) abort();
    return 0;
}
