#include <stdint.h>

#include "systems/money/money/costs_words/costs_words.h"

static uint32_t stored(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static const char *position_change(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored(book->n_positions, COSTS_POSITIONS_CAP); index++) {
        if (book->position[index].fact == fact) return "a position was set";
    }
    return NULL;
}

static const char *rate_change(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored(book->n_rates, COSTS_RATES_CAP); index++) {
        if (book->rate[index].said.fact != fact) continue;
        return book->rate[index].said.state == MONEY_COSTS_RATE_IS_WITHDRAWN ? "a rate was taken back" : "a rate was set";
    }
    return NULL;
}

static const char *usual_change(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored(book->n_usual, COSTS_USUAL_CAP); index++) {
        if (book->usual[index].fact != fact) continue;
        return book->usual[index].state == MONEY_COSTS_USUAL_IS_WITHDRAWN ? "a usual crew was taken back"
                                                                          : "a usual crew was set";
    }
    return NULL;
}

static const char *income_change(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored(book->n_income, COSTS_INCOME_CAP); index++) {
        if (book->income[index].fact != fact) continue;
        return book->income[index].state == MONEY_COSTS_INCOME_VAT_IS_WITHDRAWN ? "a VAT of the income was taken back"
                                                                                : "the VAT of the income was set";
    }
    return NULL;
}

static const char *person_change(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored(book->n_salaried, COSTS_SALARIED_CAP); index++) {
        if (book->salaried[index].fact == fact) return "who is on a monthly pay was set";
    }
    return NULL;
}

static const char *named(const costs_book *book, uint32_t fact) {
    const char *words = position_change(book, fact);
    if (words == NULL) words = rate_change(book, fact);
    if (words == NULL) words = usual_change(book, fact);
    if (words == NULL) words = income_change(book, fact);
    if (words == NULL) words = person_change(book, fact);
    return words == NULL ? "a line was added or renamed, or a day was marked as only the till or a night" : words;
}

void costs_words_change(core_buf_t *text, const costs_book *book, uint32_t fact) {
    costs_words_text(text, named(book, fact));
    costs_words_text(text, " (change ");
    costs_words_number(text, fact);
    costs_words_text(text, ")");
}
