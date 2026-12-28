#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

static uint32_t stored_bills(const costs_book *book) {
    return book->n_bills < COSTS_BILLS_CAP ? book->n_bills : COSTS_BILLS_CAP;
}

static uint32_t stored_entries(const costs_book *book) {
    return book->n_entries < COSTS_ENTRIES_CAP ? book->n_entries : COSTS_ENTRIES_CAP;
}

static uint32_t rows_of(const costs_bill *bill) {
    return bill->said.count < MONEY_COSTS_ROWS_MAX ? bill->said.count : MONEY_COSTS_ROWS_MAX;
}

static bool covers(const uint8_t event[MONEY_COSTS_ID_BYTES], int32_t day, const uint8_t other[MONEY_COSTS_ID_BYTES], int32_t other_day) {
    if (!costs_same_id(event, other)) return false;
    return !costs_no_id(event) || day == other_day;
}

static const money_costs_bill_row *row_for(const costs_bill *bill, const costs_place *place) {
    for (uint32_t index = 0; index < rows_of(bill); index++) {
        const money_costs_bill_row *row = &bill->rows[index];
        if (row->part == place->part && covers(place->event, place->day, row->event, row->day)) return row;
    }
    return NULL;
}

typedef struct said_span {
    uint32_t from;
    uint32_t upto;
} said_span;

static said_span span_of(const uint32_t *starts, uint32_t line, uint32_t stored) {
    if (starts == NULL) return (said_span){.from = 0, .upto = stored};
    if (line > COSTS_LINES_CAP) return (said_span){.from = 0, .upto = 0};
    return (said_span){.from = starts[line], .upto = starts[line + 1]};
}

static const costs_bill *bill_at(const costs_book *book, const costs_picked *picked, uint32_t index) {
    return &book->bill[picked == NULL ? index : picked->bill[index]];
}

static const costs_entry *entry_at(const costs_book *book, const costs_picked *picked, uint32_t index) {
    return &book->entry[picked == NULL ? index : picked->entry[index]];
}

static said_span bills_of(const costs_book *book, const costs_picked *picked, uint32_t line) {
    return span_of(picked == NULL ? NULL : picked->bill_from, line, stored_bills(book));
}

static said_span entries_of(const costs_book *book, const costs_picked *picked, uint32_t line) {
    return span_of(picked == NULL ? NULL : picked->entry_from, line, stored_entries(book));
}

const money_costs_bill_row *costs_billed_in(const costs_book *book, const costs_picked *picked, const costs_place *place,
                                            uint32_t *fact) {
    said_span span = bills_of(book, picked, place->line);
    for (uint32_t index = span.upto; index > span.from; index--) {
        const costs_bill *bill = bill_at(book, picked, index - 1);
        const money_costs_bill_row *row;
        if (bill->said.line != place->line || bill->withdrawn_by != 0) continue;
        row = row_for(bill, place);
        if (row == NULL) continue;
        *fact = bill->said.fact;
        return row;
    }
    return NULL;
}

const money_costs_bill_row *costs_billed(const costs_book *book, const costs_place *place, uint32_t *fact) {
    return costs_billed_in(book, NULL, place, fact);
}

static bool entry_replaced(const costs_book *book, const money_costs_entry_set *entry) {
    for (uint32_t index = 0; index < stored_entries(book); index++) {
        const money_costs_entry_set *other = &book->entry[index].said;
        if (other->line == entry->line && other->replaces == entry->fact && other->fact > entry->fact) return true;
    }
    return false;
}

static bool entry_at_place(const money_costs_entry_set *entry, const costs_place *place) {
    if (entry->line != place->line || entry->part != place->part) return false;
    return covers(place->event, place->day, entry->event, entry->day);
}

const costs_entry *costs_entered_in(const costs_book *book, const costs_picked *picked, const costs_place *place) {
    said_span span = entries_of(book, picked, place->line);
    for (uint32_t index = span.upto; index > span.from; index--) {
        const costs_entry *entry = entry_at(book, picked, index - 1);
        if (!entry_at_place(&entry->said, place)) continue;
        if (picked == NULL && entry_replaced(book, &entry->said)) continue;
        return entry->said.state == MONEY_COSTS_ENTRY_TAKEN_BACK ? NULL : entry;
    }
    return NULL;
}

const costs_entry *costs_entered(const costs_book *book, const costs_place *place) {
    return costs_entered_in(book, NULL, place);
}

static bool bill_names_another_part(const costs_bill *bill, const costs_place *place) {
    for (uint32_t index = 0; index < rows_of(bill); index++) {
        const money_costs_bill_row *row = &bill->rows[index];
        if (row->part != 0 && covers(place->event, place->day, row->event, row->day)) return true;
    }
    return false;
}

static bool other_bill(const costs_book *book, const costs_picked *picked, const costs_place *place) {
    said_span span = bills_of(book, picked, place->line);
    for (uint32_t index = span.from; index < span.upto; index++) {
        const costs_bill *bill = bill_at(book, picked, index);
        if (bill->said.line != place->line || bill->withdrawn_by != 0) continue;
        if (bill_names_another_part(bill, place)) return true;
    }
    return false;
}

bool costs_other_part_in(const costs_book *book, const costs_picked *picked, const costs_place *place) {
    said_span span = entries_of(book, picked, place->line);
    costs_place other = *place;
    for (uint32_t index = span.from; index < span.upto; index++) {
        const money_costs_entry_set *entry = &entry_at(book, picked, index)->said;
        if (entry->line != place->line || entry->part == 0) continue;
        if (!covers(place->event, place->day, entry->event, entry->day)) continue;
        other.part = entry->part;
        if (costs_entered_in(book, picked, &other) != NULL) return true;
    }
    return other_bill(book, picked, place);
}

bool costs_other_part(const costs_book *book, const costs_place *place) {
    return costs_other_part_in(book, NULL, place);
}

static const costs_bill *bill_of_fact(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored_bills(book); index++)
        if (book->bill[index].said.fact == fact) return &book->bill[index];
    return NULL;
}

bool costs_credit_loose(const costs_book *book, uint32_t fact) {
    const costs_bill *credit = bill_of_fact(book, fact);
    const costs_bill *bill;
    if (credit == NULL || credit->said.credits == 0) return false;
    bill = bill_of_fact(book, credit->said.credits);
    return bill != NULL && bill->withdrawn_by != 0;
}

uint32_t costs_bill_twice(const money_costs_bill_row *rows, uint32_t count) {
    for (uint32_t index = 1; index < count; index++) {
        for (uint32_t before = 0; before < index; before++) {
            if (rows[before].part != rows[index].part) continue;
            if (covers(rows[before].event, rows[before].day, rows[index].event, rows[index].day)) return index;
        }
    }
    return count;
}

uint32_t costs_bill_covered(const costs_book *book, uint32_t line, const money_costs_bill_row *rows, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        costs_place place = {.line = line, .day = rows[index].day, .part = rows[index].part};
        uint32_t fact = 0;
        for (uint32_t byte = 0; byte < MONEY_COSTS_ID_BYTES; byte++) place.event[byte] = rows[index].event[byte];
        if (costs_billed(book, &place, &fact) != NULL) return index;
    }
    return count;
}

bool costs_bill_has_invoice(const costs_book *book, uint32_t line, uint32_t invoice) {
    for (uint32_t index = 0; index < stored_bills(book); index++) {
        const costs_bill *bill = &book->bill[index];
        if (bill->withdrawn_by == 0 && bill->said.line == line && bill->said.invoice == invoice) return true;
    }
    return false;
}

int64_t costs_invoice_billed(const costs_book *book, uint32_t invoice) {
    int64_t sum = 0;
    for (uint32_t index = 0; index < stored_bills(book); index++) {
        const costs_bill *bill = &book->bill[index];
        if (bill->withdrawn_by == 0 && bill->said.invoice == invoice) sum += bill->said.net_cents;
    }
    return sum;
}

bool costs_invoice_holds(const costs_book *book, uint32_t invoice, int64_t invoice_net, int64_t net) {
    int64_t together = costs_invoice_billed(book, invoice) + net;
    if (invoice_net < 0) return net <= 0 && together >= invoice_net;
    return net >= 0 && together <= invoice_net;
}
