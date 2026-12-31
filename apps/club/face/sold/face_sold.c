#include "apps/club/face/sold/face_sold.h"

#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { SOLD_BEST_SELLERS = 5 };

typedef struct sold_night {
    const mix_sales_book *book;
    const money_sales_shared_night *record;
    bool open;
} sold_night;

static bool sold_known(const face_sold_ask *ask, sold_night *sold) {
    const money_sales_shared_sales *sales = ask->state(ask->context, "money.sales_shared", sizeof(money_sales_shared_sales));
    if (sales == NULL) return false;
    sold->book = ask->state(ask->context, "mix.book", sizeof(mix_sales_book));
    sold->record = money_sales_shared_night_of(sales, ask->night);
    if (sold->record != NULL && sold->record->source == MONEY_SOURCE_NONE) sold->record = NULL;
    sold->open = !money_sales_shared_night_final(sales, ask->night);
    return sold->book != NULL;
}

bool face_sold_known(const face_sold_ask *ask) {
    const mix_sales_book *book = ask->state(ask->context, "mix.book", sizeof(mix_sales_book));
    const mix_sales_night *night = mix_sales_night_of(book, ask->night);
    return night != NULL && night->receipts > 0u;
}

bool face_sold_bar(const face_sold_ask *ask, mix_views_bar_scratch *scratch) {
    sold_night sold = {0};
    if (!sold_known(ask, &sold)) return false;
    mix_views_bar_read read = {.book = sold.book, .scratch = scratch, .night = ask->night,
                               .bar_cents = sold.record == NULL ? 0 : sold.record->bar_cents,
                               .groups_most = MIX_VIEWS_SHEET_MOST, .products_most = SOLD_BEST_SELLERS,
                               .open = sold.open, .money_unknown = sold.record == NULL};
    return mix_views_bar_collect(&read, ask->place, ask->capacity, ask->bytes);
}

bool face_sold_door(const face_sold_ask *ask, mix_attend_door_scratch *scratch) {
    sold_night sold = {0};
    if (!sold_known(ask, &sold)) return false;
    mix_attend_door_read read = {.book = sold.book, .scratch = scratch, .night = ask->night,
                                 .entries = ask->state(ask->context, "mix.entries", sizeof(mix_attend_book)),
                                 .schemes = ask->state(ask->context, "mix.schemes", sizeof(mix_scheme_book)),
                                 .free_book = ask->state(ask->context, "mix.free", sizeof(mix_free_book)),
                                 .door_cents = sold.record == NULL ? 0 : sold.record->door_cents,
                                 .open = sold.open, .money_unknown = sold.record == NULL};
    return mix_attend_door_collect(&read, ask->place, ask->capacity, ask->bytes);
}
