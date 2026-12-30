#include <string.h>

#include "systems/trade/recipes/recipes_drained/src/recipes_drained_part.h"

enum { MICROS_PER_SECOND = 1000000 };
static const uint32_t HALF_DIVISOR = 2u;

static uint32_t bounded(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static uint32_t key_place(const recipes_drained_keys *keys, uint32_t product) {
    uint32_t low = 0;
    uint32_t high = keys->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / HALF_DIVISOR;
        if (keys->products[middle] < product) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static void add_key(recipes_drained_keys *keys, uint32_t product, uint32_t gen) {
    uint32_t place = key_place(keys, product);
    if (place < keys->count && keys->products[place] == product) {
        if (gen > keys->gens[place]) keys->gens[place] = gen;
        return;
    }
    if (keys->count >= RECIPES_DRAINED_KEYS) {
        keys->everything = 1;
        return;
    }
    memmove(&keys->products[place + 1u], &keys->products[place], (keys->count - place) * sizeof keys->products[0]);
    memmove(&keys->gens[place + 1u], &keys->gens[place], (keys->count - place) * sizeof keys->gens[0]);
    keys->products[place] = product;
    keys->gens[place] = gen;
    keys->count++;
}

static bool uses_stock(const trade_drain_recipe *recipe, uint32_t stock) {
    for (uint32_t part = 0; part < recipe->count && part < TRADE_DRAIN_PARTS_MAX; part++) {
        if (recipe->parts[part].stock == stock) return true;
    }
    return false;
}

static void add_users(recipes_drained_keys *keys, const recipes_book *recipes, const recipes_drained_change *change) {
    uint32_t count = bounded(recipes->recipe_count, RECIPES_KEEP_RECIPES);
    for (uint32_t index = 0; index < count; index++) {
        if (uses_stock(&recipes->recipes[index], change->key)) add_key(keys, recipes->recipes[index].product, change->gen);
    }
}

void recipes_drained_keys_build(const recipes_drained_book *book, const recipes_book *recipes, recipes_drained_keys *keys) {
    memset(keys, 0, sizeof *keys);
    for (uint32_t index = 0; index < RECIPES_DRAINED_CHANGES; index++) {
        const recipes_drained_change *change = &book->changes[index];
        if (change->gen == 0 || change->gen <= book->settled_gen) continue;
        if (change->what != RECIPES_CHANGED_STOCK) add_key(keys, change->key, change->gen);
        if (change->what != RECIPES_CHANGED_PRODUCT && recipes != NULL) add_users(keys, recipes, change);
    }
}

static bool touched(const recipes_drained_keys *keys, const recipes_sold_night *sold, uint32_t since) {
    if (keys->everything != 0) return true;
    for (uint32_t index = 0; index < sold->count && index < RECIPES_SOLD_PRODUCTS; index++) {
        uint32_t place = key_place(keys, sold->lines[index].product);
        if (place < keys->count && keys->products[place] == sold->lines[index].product && keys->gens[place] > since) return true;
    }
    return false;
}

bool recipes_drained_stale(const recipes_drained_book *book, const recipes_drained_keys *keys, const recipes_sold_night *sold,
                           const recipes_drained_night *slot) {
    uint32_t since = slot->sent_gen > book->settled_gen ? slot->sent_gen : book->settled_gen;
    if (sold == NULL || slot->sent == 0 || since >= book->gen) return false;
    if (book->gen - since > RECIPES_DRAINED_CHANGES) return true;
    return touched(keys, sold, since);
}

int64_t recipes_drained_due_s(const recipes_drained_book *book, const recipes_drained_books *books, const recipes_drained_keys *keys,
                              const recipes_drained_night *slot) {
    const recipes_sold_night *sold;
    if (slot->night == 0) return INT64_MAX;
    sold = recipes_sold_night_of(books->sold, slot->night);
    if (sold == NULL) return INT64_MAX;
    if (slot->pending != 0) return 0;
    if (recipes_drained_stale(book, keys, sold, slot)) return book->changed_s + RECIPES_DRAINED_QUIET_S;
    return INT64_MAX;
}

clockwake_need recipes_drained_need(const recipes_drained_book *book, const recipes_drained_books *books, int64_t time_us,
                                    recipes_drained_keys *keys) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    int64_t least = INT64_MAX;
    if (book == NULL || books->recipes == NULL || books->sold == NULL) return none;
    recipes_drained_keys_build(book, books->recipes, keys);
    for (uint32_t index = 0; index < RECIPES_DRAINED_NIGHTS; index++) {
        int64_t due = recipes_drained_due_s(book, books, keys, &book->nights[index]);
        if (due < least) least = due;
    }
    if (least == INT64_MAX) return none;
    if (time_us == INT64_MIN) return clockwake_data(0, false);
    return clockwake_data(least - time_us / MICROS_PER_SECOND, true);
}

static bool take(recipes_drained_round *round, int32_t night) {
    if (round->count >= RECIPES_DRAINED_PER_WAKE) return false;
    round->nights[round->count] = night;
    round->count++;
    return true;
}

static void take_pending(const recipes_drained_book *book, const recipes_drained_books *books, const recipes_drained_keys *keys,
                         recipes_drained_round *round) {
    for (uint32_t index = 0; index < RECIPES_DRAINED_NIGHTS; index++) {
        const recipes_drained_night *slot = &book->nights[index];
        if (recipes_drained_due_s(book, books, keys, slot) != 0 || take(round, slot->night)) continue;
        if (recipes_drained_stale(book, keys, recipes_sold_night_of(books->sold, slot->night), slot)) round->stale_left++;
    }
}

void recipes_drained_pick(const recipes_drained_books *books, int64_t now_s, recipes_drained_scratch *scratch,
                          recipes_drained_round *round) {
    const recipes_drained_book *book = &scratch->after;
    memset(round, 0, sizeof *round);
    recipes_drained_keys_build(book, books->recipes, &scratch->keys);
    take_pending(book, books, &scratch->keys, round);
    for (uint32_t index = 0; index < RECIPES_DRAINED_NIGHTS; index++) {
        const recipes_drained_night *slot = &book->nights[index];
        int64_t due = recipes_drained_due_s(book, books, &scratch->keys, slot);
        if (slot->pending != 0 || due == INT64_MAX) continue;
        if (due > now_s || !take(round, slot->night)) round->stale_left++;
    }
}
