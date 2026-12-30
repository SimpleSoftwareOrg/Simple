#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/trade/supply/supply_keep/tests/supply_keep_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 6, DAY = 20000 };

static const char *const eiks[3] = {"175000001", "175000002", "175000003"};
static const char *const codes[4] = {"A", "B", "C", ""};

static void put_many(const char *eik, const kit_row *row, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) kit_prices(eik, DAY + (int32_t)index, row, 1);
}

static void step(const uint8_t *bytes) {
    const char *eik = eiks[bytes[1] % 3u];
    const char *code = codes[bytes[2] % 4u];
    kit_row row = {.code = code, .cents = bytes[3] * 10, .vat_permille = (uint16_t)(bytes[4] * 5u)};
    kit_line line = {.code = code, .quantity_milli = (int64_t)bytes[3] - 20, .cents = bytes[4] * 7, .unit = (uint8_t)(bytes[5] % 5u)};
    kit_article article = {.eik = eik, .code = code, .unit = (uint8_t)(bytes[5] % 3u), .pack_milli = bytes[3] * 1000};
    switch (bytes[0] % 5u) {
    case 0: kit_supplier(eik, "S"); break;
    case 1: kit_article_set(&article); break;
    case 2: kit_prices(eik, DAY + bytes[5], &row, 1); break;
    case 3: put_many(eik, &row, bytes[5]); break;
    default: supply_keep_kit_lines(eik, DAY + bytes[5], &line, 1); break;
    }
}

static bool left_holds(const supply_article *article) {
    if (article->prices_left == 0u) return article->left_from == 0;
    return article->price_count == SUPPLY_KEEP_PRICES && article->left_from <= article->prices[SUPPLY_KEEP_PRICES - 1u].effective;
}

static bool article_holds(const supply_article *article) {
    if (article->price_count > SUPPLY_KEEP_PRICES || !left_holds(article)) return false;
    for (uint32_t index = 1; index < article->price_count; index++) {
        if (article->prices[index - 1u].effective < article->prices[index].effective) return false;
    }
    for (int32_t day = DAY; day < DAY + 256; day += 37) {
        const supply_price *price = supply_book_price_on(article, day);
        if (price != NULL && (price->effective > day || price->net_pack_cents < 0)) return false;
    }
    return true;
}

static bool book_holds(const supply_book *book) {
    if (book->supplier_count > SUPPLY_KEEP_SUPPLIERS) return false;
    for (uint32_t index = 0; index < book->supplier_count; index++) {
        const supply_supplier *supplier = &book->suppliers[index];
        if (supplier->article_count > SUPPLY_KEEP_ARTICLES) return false;
        for (uint32_t article = 0; article < supplier->article_count; article++) {
            if (!article_holds(&supplier->articles[article])) return false;
        }
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    supply_keep_kit_reset();
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) step(data + place);
    if (!book_holds(kit_book())) abort();
    return 0;
}
