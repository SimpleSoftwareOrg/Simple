#include "lib/sim/apprules/tests/apprules_shop.h"

#include <string.h>

static bool fact_of(const rawfile_record *record, apprules_shop_fact *fact) {
    if (record->head.len != sizeof *fact) return false;
    memcpy(fact, record->payload, sizeof *fact);
    return true;
}

static uint32_t place_of(const apprules_shop_open *open, uint32_t order) {
    uint32_t place = 0;
    while (place < open->count && open->orders[place] != order) place++;
    return place;
}

static apprules_answer every_order_ends(void *memory, const rawfile_record *record) {
    apprules_shop_open *open = memory;
    apprules_shop_fact fact;
    uint32_t place;
    if (!fact_of(record, &fact)) return APPRULES_SAYS_NOT_MINE;
    place = place_of(open, fact.order);
    if (record->head.kind == APPRULES_SHOP_OPENED && place == open->count && place < APPRULES_SHOP_ORDERS) {
        open->orders[place] = fact.order;
        open->count++;
        open->seen = 1;
    }
    if (record->head.kind == APPRULES_SHOP_CLOSED && place < open->count) {
        open->count--;
        open->orders[place] = open->orders[open->count];
    }
    return APPRULES_SAYS_NOT_MINE;
}

static apprules_answer every_order_ended(const void *memory) {
    const apprules_shop_open *open = memory;
    if (open->seen == 0) return APPRULES_SAYS_NOT_MINE;
    return open->count == 0 ? APPRULES_SAYS_HOLDS : APPRULES_SAYS_BROKEN;
}

static apprules_answer payments_never_exceed(void *memory, const rawfile_record *record) {
    apprules_shop_prices *prices = memory;
    apprules_shop_fact fact;
    uint32_t place = 0;
    if (!fact_of(record, &fact)) return APPRULES_SAYS_NOT_MINE;
    while (place < prices->count && prices->orders[place].order != fact.order) place++;
    if (record->head.kind == APPRULES_SHOP_OPENED && place == prices->count && place < APPRULES_SHOP_ORDERS) {
        prices->orders[place] = (apprules_shop_price){.order = fact.order, .cents = fact.cents};
        prices->count++;
    }
    if (record->head.kind != APPRULES_SHOP_PAID || place == prices->count) return APPRULES_SAYS_NOT_MINE;
    prices->orders[place].paid += fact.cents;
    return prices->orders[place].paid <= prices->orders[place].cents ? APPRULES_SAYS_HOLDS : APPRULES_SAYS_BROKEN;
}

const apprules_rule apprules_shop_table[APPRULES_SHOP_RULES] = {
    [APPRULES_SHOP_END] = {.part = "shop.orders", .number = 1, .sentence = "Every order ends.",
                           .check = every_order_ends, .check_end = every_order_ended,
                           .memory_bytes = sizeof(apprules_shop_open)},
    [APPRULES_SHOP_PAYMENTS] = {.part = "shop.payments", .number = 1,
                                .sentence = "The payments of an order never exceed its price.",
                                .check = payments_never_exceed, .memory_bytes = sizeof(apprules_shop_prices)},
    [APPRULES_SHOP_ONCE] = {.part = "shop.payments", .number = 2, .sentence = "A payment is asked for once."},
};

rawfile_record apprules_shop_record(uint64_t seq, apprules_shop_kind kind, const apprules_shop_fact *fact) {
    rawfile_record record = {.type = RAWFILE_EVENT, .system = 1};
    record.head.seq = seq;
    record.head.len = sizeof *fact;
    record.head.kind += kind;
    record.payload = (const unsigned char *)fact;
    return record;
}
