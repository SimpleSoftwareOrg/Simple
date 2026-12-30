#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_month/src/costs_month_part.h"

enum { COSTS_MONTH_SAID_UNTIL = 1, COSTS_MONTH_SAID_LATER = 2 };
enum { COSTS_MONTH_HALVES = 2 };

typedef struct gathering {
    const costs_book *book;
    costs_month_said *said;
    int32_t last;
} gathering;

static void note(const gathering *run, uint32_t line, int32_t day) {
    if (line == 0 || line > COSTS_LINES_CAP) return;
    run->said->line[line - 1] |= day > run->last ? COSTS_MONTH_SAID_LATER : COSTS_MONTH_SAID_UNTIL;
}

static void note_rates(const gathering *run) {
    for (uint32_t index = 0; index < run->book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &run->book->rate[index].said;
        if (rate->state != MONEY_COSTS_RATE_IS_SET || !costs_rate_stands(run->book, rate)) continue;
        note(run, rate->line, rate->since_day);
    }
}

static void mark_replaced(const gathering *run, uint32_t index) {
    const money_costs_entry_set *entry = &run->book->entry[index].said;
    uint32_t low = 0;
    uint32_t high = index;
    if (entry->replaces == 0) return;
    while (low < high) {
        uint32_t middle = low + (high - low) / COSTS_MONTH_HALVES;
        if (run->book->entry[middle].said.fact < entry->replaces) low = middle + 1;
        else high = middle;
    }
    if (low >= index || run->book->entry[low].said.fact != entry->replaces) return;
    if (run->book->entry[low].said.line != entry->line) return;
    run->said->replaced[low] = true;
}

static void note_entries(const gathering *run) {
    uint32_t count = run->book->n_entries < COSTS_ENTRIES_CAP ? run->book->n_entries : COSTS_ENTRIES_CAP;
    for (uint32_t done = 0; done < count; done++) {
        uint32_t index = count - 1 - done;
        const money_costs_entry_set *entry = &run->book->entry[index].said;
        mark_replaced(run, index);
        if (entry->state == MONEY_COSTS_ENTRY_TAKEN_BACK) continue;
        if (!run->said->replaced[index]) note(run, entry->line, entry->day);
    }
}

static void note_bills(const gathering *run) {
    for (uint32_t index = 0; index < run->book->n_bills && index < COSTS_BILLS_CAP; index++) {
        const costs_bill *bill = &run->book->bill[index];
        if (bill->withdrawn_by != 0) continue;
        for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++)
            note(run, bill->said.line, bill->rows[row].day);
    }
}

void costs_month_gather_said(const costs_book *book, int32_t first, costs_month_said *said) {
    gathering run = {book, said, costs_month_last(first)};
    memset(said, 0, sizeof *said);
    note_rates(&run);
    note_entries(&run);
    note_bills(&run);
}

bool costs_month_amount_missing(const costs_month_said *said, const costs_book *book, uint32_t line, int32_t first) {
    if (line == 0 || line > COSTS_LINES_CAP) return false;
    if (book->line[line - 1].how != MONEY_COSTS_PER_MONTH) return false;
    if (costs_comes_once(book, line) || costs_line_ended(book, line, first)) return false;
    if ((said->line[line - 1] & COSTS_MONTH_SAID_UNTIL) != 0) return true;
    return (said->line[line - 1] & COSTS_MONTH_SAID_LATER) == 0 && book->line[line - 1].added_day <= costs_month_last(first);
}
