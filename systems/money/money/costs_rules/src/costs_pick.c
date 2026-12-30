#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_rules/costs_rules.h"

typedef struct pick_days {
    int32_t first;
    int32_t last;
} pick_days;

static uint32_t stored_bills(const costs_book *book) {
    return book->n_bills < COSTS_BILLS_CAP ? book->n_bills : COSTS_BILLS_CAP;
}

static uint32_t stored_entries(const costs_book *book) {
    return book->n_entries < COSTS_ENTRIES_CAP ? book->n_entries : COSTS_ENTRIES_CAP;
}

static const uint32_t costs_search_half = 2u;

static uint32_t entry_of_fact(const costs_book *book, uint32_t fact) {
    uint32_t low = 0;
    uint32_t high = stored_entries(book);
    while (low < high) {
        uint32_t middle = low + (high - low) / costs_search_half;
        if (book->entry[middle].said.fact < fact)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static void mark_replaced(const costs_book *book, costs_picked *picked) {
    for (uint32_t index = 0; index < stored_entries(book); index++) {
        const money_costs_entry_set *entry = &book->entry[index].said;
        uint32_t older;
        if (entry->replaces == 0 || entry->replaces >= entry->fact) continue;
        older = entry_of_fact(book, entry->replaces);
        if (older >= index || book->entry[older].said.fact != entry->replaces) continue;
        if (book->entry[older].said.line == entry->line) picked->skipped[older] = 1;
    }
}

static bool within(const pick_days *days, int32_t day, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    return !costs_no_id(event) || (day >= days->first && day <= days->last);
}

static bool entry_wanted(const money_costs_entry_set *entry, const pick_days *days) {
    return entry->line <= COSTS_LINES_CAP && within(days, entry->day, entry->event);
}

static bool bill_wanted(const costs_bill *bill, const pick_days *days) {
    if (bill->said.line > COSTS_LINES_CAP || bill->withdrawn_by != 0) return false;
    for (uint32_t index = 0; index < bill->said.count && index < MONEY_COSTS_ROWS_MAX; index++)
        if (within(days, bill->rows[index].day, bill->rows[index].event)) return true;
    return false;
}

static void starts_from_counts(uint32_t from[COSTS_LINE_STARTS]) {
    uint32_t total = 0;
    for (uint32_t line = 0; line < COSTS_LINE_STARTS; line++) {
        uint32_t here = from[line];
        from[line] = total;
        total += here;
    }
}

static void count_entries(const costs_book *book, const pick_days *days, costs_picked *picked) {
    mark_replaced(book, picked);
    for (uint32_t index = 0; index < stored_entries(book); index++) {
        const money_costs_entry_set *entry = &book->entry[index].said;
        if (!entry_wanted(entry, days)) picked->skipped[index] = 1;
        if (picked->skipped[index] == 0) picked->entry_from[entry->line]++;
    }
}

static void pick_entries(const costs_book *book, const pick_days *days, costs_picked *picked) {
    uint32_t next[COSTS_LINE_STARTS];
    count_entries(book, days, picked);
    starts_from_counts(picked->entry_from);
    memcpy(next, picked->entry_from, sizeof next);
    for (uint16_t index = 0; index < stored_entries(book); index++) {
        uint32_t line;
        if (picked->skipped[index] != 0) continue;
        line = book->entry[index].said.line;
        picked->entry[next[line]] = index;
        next[line]++;
    }
}

static void pick_bills(const costs_book *book, const pick_days *days, costs_picked *picked) {
    uint32_t next[COSTS_LINE_STARTS];
    for (uint32_t index = 0; index < stored_bills(book); index++) {
        picked->wanted[index] = bill_wanted(&book->bill[index], days) ? 1 : 0;
        if (picked->wanted[index] != 0) picked->bill_from[book->bill[index].said.line]++;
    }
    starts_from_counts(picked->bill_from);
    memcpy(next, picked->bill_from, sizeof next);
    for (uint16_t index = 0; index < stored_bills(book); index++) {
        uint32_t line;
        if (picked->wanted[index] == 0) continue;
        line = book->bill[index].said.line;
        picked->bill[next[line]] = index;
        next[line]++;
    }
}

void costs_pick(const costs_book *book, int32_t first_day, int32_t last_day, costs_picked *picked) {
    pick_days days = {.first = first_day, .last = last_day};
    memset(picked, 0, sizeof *picked);
    pick_entries(book, &days, picked);
    pick_bills(book, &days, picked);
}
