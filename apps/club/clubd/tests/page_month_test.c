#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { MONTH_CALL_BYTES = 512, MONTH_NIGHTS = 31 };

static bool month_start(void) {
    return page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club() &&
           month_kit_call("money", "\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":0,\"door_vat\":0");
}

static bool month_look(uint32_t wide) {
    return month_kit_look("2026-12", wide);
}

static bool month_two_nights(void) {
    return month_start() && month_kit_income(4, 1000) && month_kit_income(11, 500);
}

static bool month_costs(void) {
    return month_kit_line("Rent", "cost", 400) && month_kit_line("Insurance", "cost", 100) && month_kit_line("New sound desk", "investment", 200);
}

static void month_check_sums(ctest_t *test) {
    CHECK(test, page_kit_says("Came in, 2 nights, without VAT") && page_kit_says("1,500.00"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "500.00") && page_kit_says("1,000.00"));
}

static void month_check_doubt(ctest_t *test) {
    CHECK(test, page_kit_says("known so far, it can become less") && page_kit_says("What the goods cost is not known yet."));
    CHECK(test, page_kit_says("Stays, known so far") && page_kit_says("New sound desk") && page_kit_says("200.00"));
}

static void t_all_amounts_known_add_up_but_the_goods_do_not(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs());
    CHECK(test, month_look(412));
    month_check_sums(test);
    month_check_doubt(test);
    CHECK(test, !page_kit_says("\"about \\u") && !page_kit_says("not known yet\""));
}

static void t_a_line_without_amount_is_silent_before_its_month(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs() && month_kit_line("Power and water", "cost", 0));
    CHECK(test, month_look(412));
    CHECK(test, !page_kit_says("Power and water") && !page_kit_says("1 cost is not known"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "500.00") && page_kit_says("1,000.00"));
}

static void t_a_line_without_amount_is_said_and_left_out_of_the_sum(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs() && month_kit_line("Power and water", "cost", 0));
    CHECK(test, month_kit_look("2027-01", 412));
    CHECK(test, page_kit_says("Power and water") && !page_kit_says("Power and water is not") && page_kit_says("1 cost is not known"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "500.00") && page_kit_says("Known so far"));
}

static void t_without_cost_lines_only_what_came_in(ctest_t *test) {
    CHECK(test, month_two_nights());
    CHECK(test, month_look(412));
    CHECK(test, page_kit_says("Came in, 2 nights, without VAT") && page_kit_says("1,500.00"));
    CHECK(test, !page_kit_says("Stays") && !page_kit_says("Goods used") && !page_kit_says("the whole month"));
}

static uint32_t month_cards_away(void) {
    uint32_t away = 0;
    for (const char *place = strstr(page_kit_reply, "\"_seen\":[]"); place != NULL; place = strstr(place + 1, "\"_seen\":[]")) away++;
    return away;
}

static void t_an_empty_month_says_so_and_shows_no_zero(ctest_t *test) {
    CHECK(test, month_start() && month_kit_look("2027-01", 390));
    CHECK(test, page_kit_says("Nothing is entered for January yet."));
    CHECK(test, page_kit_says("still to come.") && !page_kit_says("No night yet."));
    CHECK(test, !page_kit_says("0.00") && !page_kit_says("Came in"));
    CHECK_EQ_U64(test, month_cards_away(), 3);
}

static void t_a_card_with_nothing_to_show_is_away(ctest_t *test) {
    CHECK(test, month_two_nights() && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 2);
    CHECK(test, month_kit_line("Rent", "cost", 400) && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 1);
    CHECK(test, month_kit_line("New sound desk", "investment", 200) && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 0);
}

static void t_a_coming_night_has_no_way_to_its_money(ctest_t *test) {
    static char target[MONTH_CALL_BYTES] = "/look?at=/money/2027-01&wide=412&line=36";
    CHECK(test, month_start() && month_costs());
    CHECK(test, page_kit_get(target, "page01") == 200);
    CHECK(test, page_kit_says("to come") && !page_kit_says("money_night:2027-01-16"));
}

static void month_check_fits(ctest_t *test) {
    CHECK(test, !page_kit_says("too long") && !page_kit_says("could not be shown"));
    CHECK(test, month_kit_kept() <= MONTH_KIT_KEPT_MOST);
}

static void month_check_whole(ctest_t *test, uint32_t wide) {
    CHECK(test, month_look(wide));
    month_check_fits(test);
    CHECK(test, page_kit_says("earlier nights") && page_kit_says("more costs") && page_kit_says("Not in the result"));
    CHECK(test, page_kit_says("Came in, 31 nights, without VAT") && page_kit_says("Stays, known so far"));
    CHECK(test, page_kit_says("много дългите имена"));
}

static void t_the_fullest_month_stands_whole_on_one_page(ctest_t *test) {
    CHECK(test, month_start() && month_kit_full_book() && month_kit_first_nights(MONTH_NIGHTS) && month_kit_two_events_a_night());
    month_check_whole(test, 390);
    month_check_whole(test, 1200);
    month_check_whole(test, 1600);
}

static const char *month_bar(const char *address, const char *token) {
    static char said[MONTH_CALL_BYTES];
    static char target[MONTH_CALL_BYTES];
    size_t used = 0;
    (void)snprintf(target, sizeof target, "/look?at=%s&wide=390&line=35", address);
    said[0] = '\0';
    if (page_kit_get(target, token) != 200) return "no page";
    for (const char *item = strstr(page_kit_reply, "\"NavItem\""); item != NULL; item = strstr(item + 1, "\"NavItem\"")) {
        const char *label = strstr(item, "\"label\":\"");
        size_t length = label == NULL ? 0 : strcspn(label + 9, "\"");
        if (label == NULL || used + length + 2 > sizeof said) return "no label";
        memcpy(said + used, label + 9, length);
        used += length;
        said[used] = '|';
        used++;
        said[used] = '\0';
    }
    return said;
}

static void t_money_is_in_the_bar_of_owners_and_my_shifts_under_more(ctest_t *test) {
    CHECK(test, month_start());
    CHECK_EQ_STR(test, month_bar("/", "page01"), "Tonight|Nights|Money|Bar|More|");
    CHECK(test, !page_kit_says("My shifts"));
    CHECK_EQ_STR(test, month_bar("/menu", "page01"), "Tonight|Nights|Money|Bar|More|");
    CHECK(test, page_kit_says("\"My shifts\"") && page_kit_says("\"_go./shifts\""));
}

static void t_who_may_not_see_money_keeps_my_shifts_in_the_bar(ctest_t *test) {
    static const char *const tokens[] = {"page02", "page03", "page04"};
    CHECK(test, month_start());
    for (size_t index = 0; index < sizeof tokens / sizeof tokens[0]; index++) {
        CHECK_EQ_STR(test, month_bar("/", tokens[index]), "Tonight|Nights|My shifts|Bar|More|");
        CHECK_EQ_STR(test, month_bar("/menu", tokens[index]), "Tonight|Nights|My shifts|Bar|More|");
        CHECK(test, !page_kit_says("Money") && !page_kit_says("/money"));
    }
}

static bool month_figures(const char *reply) {
    static const char *const figures[] = {"1,500.00", "1500", "1,000.00", "500.00", "Rent", "Insurance", "sound desk", "Came in", "Stays"};
    for (size_t index = 0; index < sizeof figures / sizeof figures[0]; index++) {
        if (strstr(reply, figures[index]) != NULL) return true;
    }
    return false;
}

static void t_nobody_but_an_owner_gets_the_page_by_its_address(ctest_t *test) {
    static const char *const addresses[] = {"/look?at=/money&wide=390&line=35", "/look?at=/money/2026-12&wide=390&line=35",
                                            "/look?at=/money/2026-12&wide=1280&line=80"};
    static const char *const tokens[] = {"page02", "page03", "page04", "page05", "page06"};
    CHECK(test, month_two_nights() && month_costs());
    CHECK(test, page_kit_get(addresses[1], "page01") == 200 && month_figures(page_kit_reply));
    for (size_t index = 0; index < 15; index++) {
        clubd_kit_sim.client_count = 0;
        (void)page_kit_get(addresses[index % 3], tokens[index / 3]);
        CHECK(test, page_kit_reply[0] != '\0' && !month_figures(page_kit_reply) && !page_kit_says("month_left"));
    }
}

CTEST_SUITE("page_month", {"an_empty_month_says_so", t_an_empty_month_says_so_and_shows_no_zero},
            {"a_card_with_nothing_to_show_is_away", t_a_card_with_nothing_to_show_is_away},
            {"a_coming_night_has_no_way_to_its_money", t_a_coming_night_has_no_way_to_its_money},
            {"all_amounts_known_add_up_but_the_goods_do_not", t_all_amounts_known_add_up_but_the_goods_do_not},
            {"a_line_without_amount_is_silent_before_its_month", t_a_line_without_amount_is_silent_before_its_month},
            {"a_line_without_amount_is_said_from_its_month_on", t_a_line_without_amount_is_said_and_left_out_of_the_sum},
            {"without_cost_lines_only_what_came_in", t_without_cost_lines_only_what_came_in},
            {"money_is_in_the_bar_of_owners_and_my_shifts_under_more", t_money_is_in_the_bar_of_owners_and_my_shifts_under_more},
            {"who_may_not_see_money_keeps_my_shifts_in_the_bar", t_who_may_not_see_money_keeps_my_shifts_in_the_bar},
            {"nobody_but_an_owner_gets_the_page_by_its_address", t_nobody_but_an_owner_gets_the_page_by_its_address},
            {"the_fullest_month_stands_whole", t_the_fullest_month_stands_whole_on_one_page})
