#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

void supply_report_income(const supply_nights_book *book, supply_report_night *into) {
    const supply_night *found = supply_nights_find(book, into->night);
    into->kept = found != NULL;
    into->has_sales = found != NULL;
    into->older = found == NULL && book->count >= SUPPLY_NIGHTS && into->night < supply_nights_oldest(book);
    if (found == NULL) return;
    into->gross_cents = found->gross_cents;
    into->visitors_milli = found->entries_milli;
    into->partial = found->flags != 0u;
}
