#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs/src/costs_glue.h"

enum { COSTS_MICROSECONDS = 1000000 };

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
    line->added_day = eutime_local_day(head->time_us / COSTS_MICROSECONDS, COSTS_UTC_OFFSET_S);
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

void costs_book_on_entry_set(costs_book *book, const ev_head *head, const money_costs_entry_set *said, ev_bytes reason) {
    (void)head;
    costs_entry *entry;
    if (costs_entry_refused(book, said) != COSTS_ENTRY_STANDS || !reason_holds(said->reason_bytes, reason)) {
        refuse(book);
        return;
    }
    entry = &book->entry[book->n_entries];
    book->n_entries++;
    entry->said = *said;
    keep_text(entry->reason, MONEY_COSTS_REASON_MAX, reason);
}

_Static_assert(MONEY_NIGHT_MAX - MONEY_COSTS_DAYS_FIRST <= MONEY_COSTS_DAYS_MAX_OFFSET,
               "every catalog day from MONEY_COSTS_DAYS_FIRST fits in 15 bits");

static const uint32_t costs_day_states = 2u;

static bool day_fact_holds(const money_costs_day_set *said) {
    bool state = said->state == MONEY_COSTS_DAY_IS_TILL || said->state == MONEY_COSTS_DAY_IS_NIGHT;
    uint32_t reserved = 0;
    for (size_t index = 0; index < sizeof said->reserved; index++) reserved |= said->reserved[index];
    return state && reserved == 0 && day_holds(said->day) && said->day >= MONEY_COSTS_DAYS_FIRST;
}

static uint32_t day_slot(const costs_book *book, uint32_t offset) {
    uint32_t count = book->n_days < COSTS_DAYS_CAP ? book->n_days : COSTS_DAYS_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if ((uint32_t)(book->days[index] / costs_day_states) == offset) return index;
    }
    return count;
}

void costs_book_on_day_set(costs_book *book, const ev_head *head, const money_costs_day_set *said) {
    uint32_t offset;
    uint32_t slot;
    uint32_t packed;
    (void)head;
    if (!numbered(book, said->fact) || !day_fact_holds(said)) {
        refuse(book);
        return;
    }
    offset = (uint32_t)(said->day - MONEY_COSTS_DAYS_FIRST);
    slot = day_slot(book, offset);
    if (slot >= COSTS_DAYS_CAP) {
        refuse(book);
        return;
    }
    packed = offset * costs_day_states + (said->state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u);
    book->days[slot] = core_low_u16(packed);
    if (slot == book->n_days) book->n_days++;
    book->last_fact = said->fact;
}
