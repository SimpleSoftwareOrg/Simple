#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_rules/costs_rules.h"

enum { REP_JAN = 20819, REP_FEB = 20850 };

static costs_book rep_book;
static money_venue_venue rep_venue;
static money_sales_shared_sales rep_sales;
static costs_ask_plan rep_plan;
static money_venue_shifts_shift rep_shifts[MONEY_VENUE_PER_EVENT];
static _Alignas(16) unsigned char rep_arena[ASK_MONEY_ARENA_BYTES];
static char rep_text[ASK_MONEY_TEXT_BYTES + 1];

static uint32_t rep_add_line(const char *name, uint8_t how) {
    costs_line *line = &rep_book.line[rep_book.n_lines];
    rep_book.n_lines++;
    rep_book.last_fact++;
    line->fact = rep_book.last_fact;
    line->how = how;
    line->result = MONEY_COSTS_IS_COST;
    line->added_day = REP_JAN;
    line->name_bytes = (uint16_t)strlen(name);
    memcpy(line->name, name, line->name_bytes);
    return rep_book.n_lines;
}

static void rep_add_entry(uint32_t line, int32_t day, int64_t cents, uint16_t vat) {
    money_costs_entry_set *said = &rep_book.entry[rep_book.n_entries].said;
    rep_book.n_entries++;
    rep_book.last_fact++;
    said->fact = rep_book.last_fact;
    said->line = line;
    said->day = day;
    said->amount_cents = cents;
    said->vat = vat;
    said->paid = MONEY_COSTS_PAID_CASH;
    said->state = MONEY_COSTS_ENTRY_REAL;
}

static bool rep_run_fill(const char *json) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    CORE_ARENA_START(&arena, rep_arena);
    CORE_BUF_START(&text, rep_text);
    memset(&rep_plan, 0, sizeof rep_plan);
    memset(rep_text, 0, sizeof rep_text);
    if (!args_open(&reader, &arena, core_str_from_cstr(json), &text)) return false;
    costs_ask_in input = {.reader = &reader, .book = &rep_book, .venue = &rep_venue, .sales = &rep_sales,
                          .shifts = rep_shifts, .person = 1u, .today = REP_FEB, .tool = MONEY_TOOL_FILL_COSTS};
    costs_fill_plan_tool(&input, &rep_plan);
    rep_text[core_buf_len(&text)] = '\0';
    return !args_failing(&reader);
}

static uint32_t rep_count_needle(const char *haystack, const char *needle) {
    uint32_t count = 0u;
    size_t step = strlen(needle);
    const char *cursor = haystack;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        count++;
        cursor += step;
    }
    return count;
}

static void rep_setup(void) {
    memset(&rep_book, 0, sizeof rep_book);
    memset(&rep_venue, 0, sizeof rep_venue);
    memset(&rep_sales, 0, sizeof rep_sales);
    uint32_t clean = rep_add_line("Cleaning", MONEY_COSTS_PER_NIGHT);
    uint32_t rent = rep_add_line("Rent", MONEY_COSTS_PER_MONTH);
    rep_add_entry(clean, REP_JAN + 1, 6000, 0u);
    rep_add_entry(clean, REP_JAN + 2, 6000, 0u);
    rep_add_entry(rent, REP_JAN, 45000, 0u);
}

static void t_replace_names_old_amount_for_each_entry(ctest_t *test) {
    rep_setup();
    CHECK(test, rep_run_fill("{\"month\":\"2027-01\",\"rows\":["
                             "{\"line\":\"Cleaning\",\"date\":\"2027-01-02\",\"amount\":40},"
                             "{\"line\":\"Cleaning\",\"date\":\"2027-01-03\",\"amount\":40},"
                             "{\"line\":\"Rent\",\"amount\":500}]}"));
    CHECK_EQ_U64(test, rep_plan.outcome, MONEY_OUTCOME_READ);
    CHECK_EQ_U64(test, rep_count_needle(rep_text, "instead of 60.00 EUR"), 2u);
    CHECK(test, strstr(rep_text, "Cleaning on 1 night: 40.00 EUR instead of 60.00 EUR, VAT 0.00 %, paid in cash.") != NULL);
    CHECK(test, strstr(rep_text, "Rent for 2027-01: 500.00 EUR instead of 450.00 EUR, VAT 0.00 %, paid in cash.") != NULL);
}

static void t_new_and_unchanged_rows_keep_original_wording(ctest_t *test) {
    rep_setup();
    CHECK(test, rep_run_fill("{\"month\":\"2027-01\",\"vat\":0,\"rows\":["
                             "{\"line\":\"Cleaning\",\"date\":\"2027-01-02\",\"amount\":60},"
                             "{\"line\":\"Cleaning\",\"date\":\"2027-01-04\",\"amount\":55}]}"));
    CHECK_EQ_U64(test, rep_plan.outcome, MONEY_OUTCOME_READ);
    CHECK(test, strstr(rep_text, "instead of") == NULL);
    CHECK(test, strstr(rep_text, "Cleaning on 1 night: 60.00 EUR, VAT 0.00 %, paid in cash (unchanged).") != NULL);
    CHECK(test, strstr(rep_text, "Cleaning on 1 night: 55.00 EUR, VAT 0.00 %, how it is paid: not known.") != NULL);
}

CTEST_SUITE("ask_money_fill_replace",
            {"replace_names_old_amount_for_each_entry", t_replace_names_old_amount_for_each_entry},
            {"new_and_unchanged_rows_keep_original_wording", t_new_and_unchanged_rows_keep_original_wording})
