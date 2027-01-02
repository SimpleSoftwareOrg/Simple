#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_GAPS_BOOKS_KIT_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_GAPS_BOOKS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"

enum {
    BOOK_SEEDS = 2000,
    BOOK_JAN = 20819,
    BOOK_FEB = 20850,
    BOOK_DEC = 20788,
    BOOK_EVENING_S = 36000,
    BOOK_LENGTH_S = 21600,
    BOOK_CANCELLED = 3
};

extern costs_book book_state;
extern money_venue_venue book_venue;
extern money_sales_shared_sales book_sales;
extern costs_month_scratch book_scratch;
extern costs_gaps book_gaps;
extern costs_month book_month;
extern costs_ask_plan book_plan;
extern char book_text[ASK_MONEY_TEXT_BYTES + 1];

void gaps_books_build_book(uint64_t seed);
void gaps_books_build_answerable_book(uint64_t seed);
__attribute__((warn_unused_result)) bool gaps_books_call_fill(uint16_t tool, const char *json);
void gaps_books_reckon_month(void);
void gaps_books_find_gaps(void);
__attribute__((warn_unused_result)) bool gaps_books_says_each(const char *amount);
__attribute__((warn_unused_result)) bool gaps_books_answer_via_view(bool use_usual, char key_out[COSTS_GAP_KEY_BYTES]);

#endif
