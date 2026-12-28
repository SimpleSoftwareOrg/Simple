#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs/src/costs_glue.h"

static void refuse(costs_book *book) {
    if (book->n_refused != UINT32_MAX) book->n_refused++;
}

static bool numbered(const costs_book *book, uint32_t fact) {
    return fact > book->last_fact && fact <= MONEY_COSTS_FACT_MAX;
}

static bool known(const costs_book *book, uint32_t line) {
    return line != 0 && line <= book->n_lines && line <= COSTS_LINES_CAP;
}

static bool fits(const costs_book *book, uint32_t fact, uint32_t line) {
    return numbered(book, fact) && known(book, line);
}

static bool day_holds(int32_t day) {
    return day >= MONEY_NIGHT_MIN && day <= MONEY_NIGHT_MAX;
}

static bool cents_hold(int64_t cents) {
    return cents >= -MONEY_COSTS_CENTS_MAX && cents <= MONEY_COSTS_CENTS_MAX;
}

static bool name_holds(uint16_t name_bytes, ev_bytes name) {
    return name_bytes != 0 && name_bytes <= MONEY_COSTS_NAME_MAX && name_bytes == name.len;
}

static bool reason_holds(uint16_t reason_bytes, ev_bytes reason) {
    return reason_bytes <= MONEY_COSTS_REASON_MAX && reason_bytes == reason.len;
}

static void keep_text(char *into, uint32_t cap, ev_bytes text) {
    memset(into, 0, cap);
    if (text.len != 0 && text.len <= cap) memcpy(into, text.bytes, text.len);
}

void costs_book_on_line_added(costs_book *book, const ev_head *head, const money_costs_line_added *said, ev_bytes name) {
    (void)head;
    costs_line *line;
    bool how = said->how >= MONEY_COSTS_PER_PERSON_NIGHT && said->how <= MONEY_COSTS_SHARE_OF_DOOR;
    bool result = said->result >= MONEY_COSTS_IS_COST && said->result <= MONEY_COSTS_IS_ONCE;
    bool next = book->n_lines < COSTS_LINES_CAP && said->line == book->n_lines + 1;
    if (!numbered(book, said->fact) || !next || !how || !result || !name_holds(said->name_bytes, name)) {
        refuse(book);
        return;
    }
    line = &book->line[book->n_lines];
    book->n_lines++;
    book->last_fact = said->fact;
    line->fact = said->fact;
    line->how = said->how;
    line->result = said->result;
    line->name_bytes = said->name_bytes;
    keep_text(line->name, MONEY_COSTS_NAME_MAX, name);
}

void costs_book_on_line_renamed(costs_book *book, const ev_head *head, const money_costs_line_renamed *said, ev_bytes name) {
    (void)head;
    costs_line *line;
    if (!fits(book, said->fact, said->line) || !name_holds(said->name_bytes, name)) {
        refuse(book);
        return;
    }
    line = &book->line[said->line - 1];
    book->last_fact = said->fact;
    line->fact = said->fact;
    line->name_bytes = said->name_bytes;
    keep_text(line->name, MONEY_COSTS_NAME_MAX, name);
}

static void touch(costs_book *book, uint32_t line, uint32_t fact) {
    book->line[line - 1].fact = fact;
    book->last_fact = fact;
}

void costs_book_on_position_set(costs_book *book, const ev_head *head, const money_costs_position_set *said) {
    (void)head;
    bool state = said->state == MONEY_COSTS_POSITION_IS_SET || said->state == MONEY_COSTS_POSITION_IS_ENDED;
    if (!fits(book, said->fact, said->line) || !state || !day_holds(said->since_day) || book->n_positions >= COSTS_POSITIONS_CAP) {
        refuse(book);
        return;
    }
    book->position[book->n_positions] = (costs_position){
        .fact = said->fact, .line = said->line, .since_day = said->since_day, .position = said->position, .state = said->state};
    book->n_positions++;
    touch(book, said->line, said->fact);
}

static bool rate_holds(const money_costs_rate_set *said) {
    if (said->state < MONEY_COSTS_RATE_IS_SET || said->state > MONEY_COSTS_RATE_IS_ENDED) return false;
    if (!day_holds(said->since_day) || said->vat > MONEY_COSTS_VAT_MAX || said->paid > MONEY_COSTS_PAID_BANK) return false;
    if (said->estimated > 1) return false;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        if (!cents_hold(said->amounts[day])) return false;
    }
    return true;
}

void costs_book_on_rate_set(costs_book *book, const ev_head *head, const money_costs_rate_set *said, ev_bytes reason) {
    (void)head;
    costs_rate *rate;
    if (!fits(book, said->fact, said->line) || !rate_holds(said) || !reason_holds(said->reason_bytes, reason) ||
        book->n_rates >= COSTS_RATES_CAP) {
        refuse(book);
        return;
    }
    rate = &book->rate[book->n_rates];
    book->n_rates++;
    rate->said = *said;
    keep_text(rate->reason, MONEY_COSTS_REASON_MAX, reason);
    touch(book, said->line, said->fact);
}

static bool income_said_holds(const money_costs_income_vat_set *said) {
    if (said->said == 0 || said->said > MONEY_COSTS_INCOME_ALL) return false;
    if ((said->said & MONEY_COSTS_INCOME_BAR) == 0 && said->bar_vat != 0) return false;
    if ((said->said & MONEY_COSTS_INCOME_DOOR) == 0 && said->door_vat != 0) return false;
    return (said->said & MONEY_COSTS_INCOME_OTHER) != 0 || said->other_vat == 0;
}

static bool income_holds(const money_costs_income_vat_set *said) {
    bool state = said->state == MONEY_COSTS_INCOME_VAT_IS_SET || said->state == MONEY_COSTS_INCOME_VAT_IS_WITHDRAWN;
    bool bar = said->bar_vat <= MONEY_COSTS_VAT_MAX && said->door_vat <= MONEY_COSTS_VAT_MAX;
    bool sized = bar && said->other_vat <= MONEY_COSTS_VAT_MAX;
    return state && sized && income_said_holds(said) && day_holds(said->since_day);
}

void costs_book_on_income_vat_set(costs_book *book, const ev_head *head, const money_costs_income_vat_set *said) {
    (void)head;
    if (!numbered(book, said->fact) || !income_holds(said) || book->n_income >= COSTS_INCOME_CAP) {
        refuse(book);
        return;
    }
    book->income[book->n_income] = *said;
    book->n_income++;
    book->last_fact = said->fact;
}

static bool replaces_holds(const costs_book *book, const money_costs_person_set *said) {
    if (said->replaces == 0) return true;
    for (uint32_t index = 0; index < book->n_salaried && index < COSTS_SALARIED_CAP; index++) {
        if (book->salaried[index].fact == said->replaces) return book->salaried[index].whom == said->whom;
    }
    return false;
}

static bool person_holds(const costs_book *book, const money_costs_person_set *said) {
    bool state = said->state == MONEY_COSTS_PERSON_IS_COVERED || said->state == MONEY_COSTS_PERSON_COUNTS_AGAIN;
    if (said->line != 0 || said->whom == 0 || !state || !day_holds(said->since_day)) return false;
    return replaces_holds(book, said);
}

void costs_book_on_person_set(costs_book *book, const ev_head *head, const money_costs_person_set *said) {
    (void)head;
    if (!numbered(book, said->fact) || !person_holds(book, said) || book->n_salaried >= COSTS_SALARIED_CAP) {
        refuse(book);
        return;
    }
    book->salaried[book->n_salaried] = *said;
    book->n_salaried++;
    book->last_fact = said->fact;
}

void costs_book_on_usual_set(costs_book *book, const ev_head *head, const money_costs_usual_set *said) {
    (void)head;
    bool state = said->state == MONEY_COSTS_USUAL_IS_SET || said->state == MONEY_COSTS_USUAL_IS_WITHDRAWN;
    bool days = said->days != 0 && said->days <= MONEY_COSTS_WEEKDAYS_ALL;
    bool sized = days && day_holds(said->since_day) && said->number <= MONEY_COSTS_NUMBER_MAX;
    if (!fits(book, said->fact, said->line) || !state || !sized || book->n_usual >= COSTS_USUAL_CAP) {
        refuse(book);
        return;
    }
    book->usual[book->n_usual] = *said;
    book->n_usual++;
    touch(book, said->line, said->fact);
}

static bool entry_holds(const money_costs_entry_set *said) {
    if (said->state < MONEY_COSTS_ENTRY_ESTIMATED || said->state > MONEY_COSTS_ENTRY_TAKEN_BACK) return false;
    if (!day_holds(said->day) || !cents_hold(said->amount_cents)) return false;
    return said->has_number <= 1 && said->number <= MONEY_COSTS_NUMBER_MAX && said->vat <= MONEY_COSTS_VAT_MAX &&
           said->paid <= MONEY_COSTS_PAID_BANK;
}

static bool names_the_one_it_follows(const costs_book *book, const money_costs_entry_set *said) {
    costs_place place = {.line = said->line, .day = said->day, .part = said->part};
    const costs_entry *standing;
    memcpy(place.event, said->event, sizeof place.event);
    standing = costs_entered(book, &place);
    return standing == NULL || standing->said.fact == said->replaces;
}

void costs_book_on_entry_set(costs_book *book, const ev_head *head, const money_costs_entry_set *said, ev_bytes reason) {
    (void)head;
    costs_entry *entry;
    if (!fits(book, said->fact, said->line) || !entry_holds(said) || !reason_holds(said->reason_bytes, reason) ||
        !names_the_one_it_follows(book, said) || book->n_entries >= COSTS_ENTRIES_CAP) {
        refuse(book);
        return;
    }
    entry = &book->entry[book->n_entries];
    book->n_entries++;
    entry->said = *said;
    keep_text(entry->reason, MONEY_COSTS_REASON_MAX, reason);
    touch(book, said->line, said->fact);
}

static bool bill_reason_holds(const money_costs_bill_set *said) {
    if (said->reason_bytes > MONEY_COSTS_REASON_MAX) return false;
    for (uint32_t byte = said->reason_bytes; byte < MONEY_COSTS_REASON_MAX; byte++) {
        if (said->reason[byte] != 0) return false;
    }
    return true;
}

static bool bill_rows_hold(const money_costs_bill_set *said, ev_bytes rows) {
    if (said->count == 0 || said->count > MONEY_COSTS_ROWS_MAX) return false;
    if (rows.len != (size_t)said->count * sizeof(money_costs_bill_row)) return false;
    for (uint32_t index = 0; index < said->count; index++) {
        money_costs_bill_row row;
        memcpy(&row, rows.bytes + index * sizeof row, sizeof row);
        if (!day_holds(row.day) || !cents_hold(row.cents)) return false;
    }
    return true;
}

static bool shares_hold(const money_costs_bill_set *said, const money_costs_bill_row *rows) {
    int64_t sum = 0;
    for (uint32_t index = 0; index < said->count; index++) sum += rows[index].cents;
    return sum == said->net_cents && costs_bill_twice(rows, said->count) == said->count;
}

void costs_book_on_bill_set(costs_book *book, const ev_head *head, const money_costs_bill_set *said, ev_bytes rows) {
    (void)head;
    costs_bill *bill;
    if (!fits(book, said->fact, said->line) || !cents_hold(said->net_cents) || !bill_reason_holds(said) ||
        !bill_rows_hold(said, rows) || said->credits > MONEY_COSTS_FACT_MAX || book->n_bills >= COSTS_BILLS_CAP) {
        refuse(book);
        return;
    }
    bill = &book->bill[book->n_bills];
    memset(bill->rows, 0, sizeof bill->rows);
    memcpy(bill->rows, rows.bytes, rows.len);
    if (!shares_hold(said, bill->rows)) {
        refuse(book);
        return;
    }
    book->n_bills++;
    bill->said = *said;
    bill->withdrawn_by = 0;
    touch(book, said->line, said->fact);
}

static costs_bill *standing_bill(costs_book *book, uint32_t line, uint32_t fact) {
    for (uint32_t index = 0; index < book->n_bills && index < COSTS_BILLS_CAP; index++) {
        costs_bill *bill = &book->bill[index];
        if (bill->said.fact == fact && bill->said.line == line && bill->withdrawn_by == 0) return bill;
    }
    return NULL;
}

void costs_book_on_bill_withdrawn(costs_book *book, const ev_head *head, const money_costs_bill_withdrawn *said, ev_bytes reason) {
    (void)head;
    costs_bill *bill;
    if (!fits(book, said->fact, said->line) || !reason_holds(said->reason_bytes, reason)) {
        refuse(book);
        return;
    }
    bill = standing_bill(book, said->line, said->bill);
    if (bill == NULL) {
        refuse(book);
        return;
    }
    bill->withdrawn_by = said->fact;
    touch(book, said->line, said->fact);
}
