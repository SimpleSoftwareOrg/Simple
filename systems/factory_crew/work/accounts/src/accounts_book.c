#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

enum { ACCOUNTS_MICROS = 1000000 };

const accounts_row *accounts_find(const accounts_book *book, uint64_t number) {
    for (uint32_t index = 0; index < ACCOUNTS_MOST; index++) {
        if (number != 0 && book->rows[index].number == number) return &book->rows[index];
    }
    return NULL;
}

const accounts_binding *accounts_bound(const accounts_book *book, const accounts_wish *wish) {
    for (uint32_t index = 0; index < ACCOUNTS_BINDINGS; index++) {
        const accounts_binding *row = &book->bindings[index];
        if (row->account == 0 || row->goal != wish->goal) continue;
        if (row->person == wish->person && row->vendor == wish->vendor) return row;
    }
    return NULL;
}

const crew_vendor_rule *accounts_rule(const accounts_book *book, uint8_t vendor) {
    for (uint32_t index = 0; index < ACCOUNTS_VENDORS; index++) {
        if (vendor != 0 && book->rules[index].vendor == vendor) return &book->rules[index];
    }
    return NULL;
}

bool accounts_owns_factory(const accounts_book *book, uint64_t person) {
    for (uint32_t index = 0; index < ACCOUNTS_FACTORY_OWNERS; index++) {
        if (person != 0 && book->factory_owners[index] == person) return true;
    }
    return false;
}

bool accounts_loan_holds(const accounts_loan *loan, int64_t now_us) {
    return loan->account != 0 && (loan->until_us == 0 || (now_us >= 0 && now_us < loan->until_us));
}

static bool is_loan_for(const accounts_loan *loan, const accounts_use *use) {
    if (loan->account != use->account || !accounts_loan_holds(loan, use->now_us)) return false;
    return (loan->person == 0 || loan->person == use->person) && (loan->goal == 0 || loan->goal == use->goal);
}

bool accounts_may_use(const accounts_book *book, const accounts_use *use) {
    const accounts_row *row = accounts_find(book, use->account);
    if (row == NULL || row->is_closed != 0 || use->person == 0) return false;
    if (row->person == use->person) return true;
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        if (is_loan_for(&book->loans[index], use)) return true;
    }
    return false;
}

uint8_t accounts_word(const accounts_row *row, int64_t now_us) {
    bool is_over = row->word_until_us != 0 && now_us >= row->word_until_us;
    return is_over ? CREW_NO_WORD : row->word;
}

static int64_t seconds_until(int64_t until_us, int64_t now_us) {
    return now_us >= until_us ? 0 : (until_us - now_us - 1) / ACCOUNTS_MICROS + 1;
}

clockwake_need accounts_need(const accounts_book *book, int64_t now_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    bool is_known = now_us >= 0;
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        const accounts_loan *loan = &book->loans[index];
        if (loan->account == 0 || loan->until_us == 0) continue;
        need = clockwake_least(need, clockwake_data(is_known ? seconds_until(loan->until_us, now_us) : 0, is_known));
    }
    return need;
}
