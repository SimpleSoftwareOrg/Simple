#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_keep/tests/supply_keep_kit.h"

enum { BEFORE_PRICES = 8, RUNS = 400, ARTICLES = 2, DAYS = 6, DAY = 20820, SEED = 7 };

typedef struct before_article {
    uint32_t price_count;
    bool dropped;
    supply_price prices[BEFORE_PRICES];
} before_article;

static const char eik[] = "175000001";
static const char *const codes[ARTICLES] = {"B-07", "C-24"};
static before_article before[ARTICLES];
static uint32_t dice;

static uint32_t roll(uint32_t sides) {
    dice ^= dice << 13;
    dice ^= dice >> 17;
    dice ^= dice << 5;
    return dice % sides;
}

static bool before_same(const before_article *article, uint32_t place, const supply_price *price) {
    return place < article->price_count && article->prices[place].effective == price->effective && article->prices[place].source == price->source;
}

static void before_add(before_article *article, const supply_price *price) {
    uint32_t place = 0;
    while (place < article->price_count && article->prices[place].effective > price->effective) place++;
    const bool same = before_same(article, place, price);
    if (!same && article->price_count == BEFORE_PRICES) article->dropped = true;
    if (place >= BEFORE_PRICES) return;
    if (!same) {
        uint32_t moved = (article->price_count < BEFORE_PRICES ? article->price_count : BEFORE_PRICES - 1) - place;
        memmove(&article->prices[place + 1], &article->prices[place], moved * sizeof article->prices[0]);
        if (article->price_count < BEFORE_PRICES) article->price_count++;
    }
    article->prices[place] = *price;
}

static void start(void) {
    supply_keep_kit_reset();
    memset(before, 0, sizeof before);
    kit_supplier(eik, "First");
    for (uint32_t index = 0; index < ARTICLES; index++) {
        kit_article_set(&(kit_article){.eik = eik, .code = codes[index], .unit = SUPPLY_UNIT_ML, .pack_milli = 700000});
    }
}

static void put(void) {
    const uint32_t article = roll(ARTICLES);
    const int32_t day = DAY + (int32_t)roll(DAYS);
    const int32_t cents = 1 + (int32_t)roll(500);
    supply_price price = {.effective = day, .net_pack_cents = cents, .vat_permille = 200, .source = SUPPLY_SOURCE_LIST};
    if (roll(2) == 0) {
        kit_prices(eik, day, &(kit_row){.code = codes[article], .cents = cents, .vat_permille = 200}, 1);
    } else {
        price.source = SUPPLY_SOURCE_INVOICE;
        supply_keep_kit_lines(eik, day, &(kit_line){.code = codes[article], .quantity_milli = 1000, .cents = cents, .unit = INVOICES_UNIT_PACK}, 1);
    }
    before_add(&before[article], &price);
}

static bool same_as_before(uint32_t index) {
    static const supply_price nothing[SUPPLY_KEEP_PRICES];
    const supply_article *now = kit_find(eik, codes[index]);
    const uint32_t rest = SUPPLY_KEEP_PRICES - BEFORE_PRICES;
    return now->price_count == before[index].price_count && now->prices_left == 0 &&
           memcmp(now->prices, before[index].prices, sizeof before[index].prices) == 0 &&
           memcmp(&now->prices[BEFORE_PRICES], nothing, rest * sizeof nothing[0]) == 0;
}

static void t_up_to_eight_prices_fold_as_they_did_with_eight_places(ctest_t *test) {
    uint32_t compared = 0;
    uint32_t full = 0;
    dice = SEED;
    for (uint32_t run = 0; run < RUNS; run++) {
        start();
        for (uint32_t left = 1 + roll(20); left > 0; left--) put();
        for (uint32_t index = 0; index < ARTICLES; index++) {
            if (before[index].dropped) continue;
            compared++;
            full += before[index].price_count == BEFORE_PRICES ? 1 : 0;
            CHECK(test, same_as_before(index));
        }
    }
    CHECK(test, compared > RUNS && full > 20);
}

CTEST_SUITE("supply_keep_same", {"up_to_eight_prices_fold_as_they_did_with_eight_places", t_up_to_eight_prices_fold_as_they_did_with_eight_places})
