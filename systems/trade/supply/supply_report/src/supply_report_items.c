#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

static supply_report_item *item_for(supply_report_scratch *scratch, const recipes_drained_stock *line) {
    uint32_t place = 0;
    while (place < scratch->item_count && scratch->items[place].stock < line->stock) place++;
    if (place < scratch->item_count && scratch->items[place].stock == line->stock) return &scratch->items[place];
    if (scratch->item_count >= SUPPLY_REPORT_ITEMS) return NULL;
    memmove(&scratch->items[place + 1u], &scratch->items[place], (scratch->item_count - place) * sizeof scratch->items[0]);
    memset(&scratch->items[place], 0, sizeof scratch->items[0]);
    scratch->items[place].stock = line->stock;
    scratch->items[place].unit = line->unit;
    scratch->item_count++;
    return &scratch->items[place];
}

static bool add_cost(supply_report_item *item, const recipes_drained_stock *line, const supply_report_cost *cost) {
    item->flags |= cost->flags;
    if (!supply_report_add(&item->amount_milli, line->amount_milli)) return false;
    if (cost->flags != SUPPLY_REPORT_PRICED) return supply_report_add(&item->unpriced_milli, line->amount_milli);
    item->supplier = cost->supplier;
    item->article = cost->article;
    return supply_report_add(&item->net_cents, cost->net_cents) && supply_report_add(&item->gross_cents, cost->gross_cents);
}

static bool take_line(const supply_report_run *run, const recipes_drained_stock *line, supply_report_night *into) {
    supply_report_item *item = item_for(run->scratch, line);
    supply_report_cost cost = supply_report_price(run->books->supply, line, into->night);
    if (item == NULL || !add_cost(item, line, &cost)) return false;
    if (cost.flags != SUPPLY_REPORT_PRICED) {
        into->unpriced++;
        return true;
    }
    return supply_report_add(&into->restock_cents, cost.net_cents);
}

bool supply_report_take_night(const supply_report_run *run, int32_t night, supply_report_night *into) {
    const supply_night *kept = supply_nights_find(run->books->nights, night);
    into->night = night;
    supply_report_income(run->books->nights, into);
    if (kept == NULL) {
        run->scratch->older += into->older;
        return true;
    }
    run->scratch->found++;
    run->scratch->partial += into->partial;
    for (uint32_t index = 0; index < kept->count && index < SUPPLY_NIGHT_LINES; index++) {
        if (!take_line(run, &kept->lines[index], into)) return false;
    }
    return true;
}

bool supply_report_collect(const supply_report_run *run, const supply_report_span *span) {
    supply_report_night night;
    for (int32_t day = span->from; day <= span->until; day++) {
        memset(&night, 0, sizeof night);
        if (!supply_report_take_night(run, day, &night)) return false;
    }
    return true;
}
