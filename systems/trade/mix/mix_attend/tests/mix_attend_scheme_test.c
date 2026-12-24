#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

enum { COUPLES = 7, GALA = 8 };

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
static const char ask_night[] = "{\"date\":\"2026-01-09\"}";
static const mix_scheme_row per_product[2] = {{.who = "early pair", .pos_id = EARLY, .price_cents = MIX_SCHEME_ANY_PRICE, .visitors = 2},
                                              {.who = "late", .price_cents = 1000, .visitors = 3}};
static const mix_scheme_row either[2] = {{.who = "couple", .price_cents = 1000, .visitors = 2}, {.who = "man", .price_cents = 1000, .visitors = 1}};

static bool start_night(void) {
    return attend_reset(attend_night(entry_word));
}

static bool says(const char *text) {
    return strstr(attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, ask_night).text, text) != NULL;
}

static void t_a_night_scheme_counts_visitors_per_ticket(ctest_t *test) {
    CHECK(test, start_night() && attend_scheme(0, NIGHT, 0, per_product));
    CHECK(test, says("Attendance, night of 2026-01-09: 12 visitors (9 paid, 3 comps)\n"));
    CHECK(test, says("Price scheme: set for this night.\n"
                     "Entry early at 6.00 EUR: 1 for 6.00 EUR, 2 visitors each\n"
                     "Entry early at 8.00 EUR: 2 for 16.00 EUR, 2 visitors each\n"
                     "Entry late at 10.00 EUR: 1 for 10.00 EUR, 3 visitors each\n"));
    CHECK(test, says("per visitor income 5.04 EUR, bar 2.37 EUR, receipts 0.50\n"));
}

static void t_two_rows_that_fit_give_a_range(ctest_t *test) {
    CHECK(test, start_night() && attend_scheme(0, NIGHT, 0, either));
    CHECK(test, says("Attendance, night of 2026-01-09: 7 to 8 visitors (4 to 5 paid, 3 comps)\n"));
    CHECK(test, says("Entry early at 6.00 EUR: 1 for 6.00 EUR, not in the price scheme, 1 visitor each\n"));
    CHECK(test, says("Entry late at 10.00 EUR: 1 for 10.00 EUR, 1 to 2 visitors each\n"));
    CHECK(test, says("per visitor income 7.56 EUR to 8.64 EUR, bar 3.56 EUR to 4.07 EUR, receipts 0.75 to 0.85\n"));
}

static void t_a_series_scheme_holds_for_its_events_and_the_night_wins(ctest_t *test) {
    CHECK(test, start_night() && attend_event(1, COUPLES, NIGHT, "Invented Night"));
    CHECK(test, attend_scheme(COUPLES, 0, 0, per_product));
    CHECK(test, says(": 12 visitors (9 paid, 3 comps)\n"));
    CHECK(test, says("Price scheme: the series of Invented Night.\n"));
    CHECK(test, attend_scheme(0, NIGHT, 0, either));
    CHECK(test, says("Price scheme: set for this night.\n"));
    CHECK(test, attend_scheme(0, NIGHT, 0, NULL));
    CHECK(test, says("Price scheme: the series of Invented Night.\n"));
}

static void t_two_events_with_schemes_count_one_each(ctest_t *test) {
    CHECK(test, start_night() && attend_event(1, COUPLES, NIGHT, "First") && attend_event(2, GALA, NIGHT, "Second"));
    CHECK(test, attend_scheme(COUPLES, 0, 0, per_product) && attend_scheme(GALA, 0, 0, either));
    CHECK(test, says(": 7 visitors (4 paid, 3 comps)\n"));
    CHECK(test, says("Two events with their own price schemes: each ticket counts as 1 visitor until this night has a scheme.\n"));
    CHECK(test, attend_scheme(0, NIGHT, 0, per_product));
    CHECK(test, says(": 12 visitors (9 paid, 3 comps)\n"));
}

static void t_the_range_says_how_many_nights_have_no_scheme(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_night() && attend_scheme(0, NIGHT, 0, per_product));
    answer = attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_PERSON, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}");
    CHECK(test, strstr(answer.text, "2026-01-09: 12 visitors (9 paid, 3 comps);") != NULL);
    CHECK(test, strstr(answer.text, "Total: 13 visitors (10 paid, 3 comps);") != NULL);
    CHECK(test, strstr(answer.text, "Nights with no price scheme, each ticket 1 visitor: 1\n") != NULL);
}

static void t_a_returned_ticket_takes_its_visitors_back(ctest_t *test) {
    static const mix_kit_line sold[] = {{"2002", 3000, 3000, 0}};
    static const mix_kit_line back[] = {{"2002", -1000, -1000, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    attend_receipt receipt = {.receipt = 9, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_DOOR,
                              .status = MIX_STATUS_NORMAL, .count = 1, .lines = sold};
    attend_sell(&receipt);
    receipt.receipt = 10;
    receipt.lines = back;
    attend_sell(&receipt);
    CHECK(test, attend_reset(book) && attend_scheme(0, NIGHT, 0, either));
    CHECK(test, says(": 2 to 4 visitors (2 to 4 paid, 0 comps)\n"));
}

static void t_a_comp_counts_one_unless_its_product_says_more(ctest_t *test) {
    static const mix_scheme_row guests[2] = {{.who = "guest pair", .pos_id = GUEST, .price_cents = MIX_SCHEME_ANY_PRICE, .visitors = 2},
                                             {.who = "late", .price_cents = 1000, .visitors = 1}};
    CHECK(test, start_night() && attend_scheme(0, NIGHT, 0, guests));
    CHECK(test, says(": 8 visitors (4 paid, 4 comps)\n"));
}

CTEST_SUITE("mix_attend_scheme", {"a_night_scheme_counts_visitors_per_ticket", t_a_night_scheme_counts_visitors_per_ticket},
            {"two_rows_that_fit_give_a_range", t_two_rows_that_fit_give_a_range},
            {"a_series_scheme_holds_for_its_events_and_the_night_wins", t_a_series_scheme_holds_for_its_events_and_the_night_wins},
            {"two_events_with_schemes_count_one_each", t_two_events_with_schemes_count_one_each},
            {"the_range_says_how_many_nights_have_no_scheme", t_the_range_says_how_many_nights_have_no_scheme},
            {"a_returned_ticket_takes_its_visitors_back", t_a_returned_ticket_takes_its_visitors_back},
            {"a_comp_counts_one_unless_its_product_says_more", t_a_comp_counts_one_unless_its_product_says_more})
