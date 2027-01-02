#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { MONTH_CALL_BYTES = 512, MONTH_NIGHTS = 31, MONTH_PAGES = 5, MONTH_OTHERS = 5 };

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
    CHECK(test, page_kit_says("\"income_nights_count\":2,") && page_kit_says("\"gross_cents\":150000,\"net_cents\":150000,"));
    CHECK(test, page_kit_says("\"nights_cents\":0,\"month_cents\":50000,") && page_kit_says("\"known\":true,"));
}

static void month_check_doubt(ctest_t *test) {
    CHECK(test, page_kit_says("\"whole\":false,\"income_whole\":true,") && page_kit_says("\"goods_cents\":null"));
    CHECK(test, page_kit_says("{\"name\":\"New sound desk\",\"cents\":20000,\"estimated\":false}"));
}

static void t_all_amounts_known_add_up_but_the_goods_do_not(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs());
    CHECK(test, month_look(412));
    month_check_sums(test);
    month_check_doubt(test);
    CHECK(test, page_kit_says("\"estimated\":false,\"beyond\":false,") && page_kit_says("\"unknown_count\":0,"));
    CHECK(test, page_kit_says("\"to_night\":\"/night/2026-12-") && !page_kit_says("/money\",\"night_day\""));
}

static void t_a_line_without_amount_is_silent_before_its_month(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs() && month_kit_line("Power and water", "cost", 0));
    CHECK(test, month_look(412));
    CHECK(test, !page_kit_says("Power and water") && page_kit_says("\"unknown_count\":0,"));
    CHECK(test, page_kit_says("\"month_cents\":50000,") && page_kit_says("\"net_cents\":150000,"));
}

static void t_a_line_without_amount_is_said_and_left_out_of_the_sum(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs() && month_kit_line("Power and water", "cost", 0));
    CHECK(test, month_kit_look("2027-01", 412));
    CHECK(test, page_kit_says("{\"name\":\"Power and water\",\"result\":\"cost\",\"estimated\":false,\"source\":\"no_"));
    CHECK(test, page_kit_says("\"unknown_count\":1,") && page_kit_says("\"month_cents\":50000,") && page_kit_says("\"whole\":false,"));
}

static void t_without_cost_lines_only_what_came_in(ctest_t *test) {
    CHECK(test, month_two_nights());
    CHECK(test, month_look(412));
    CHECK(test, page_kit_says("\"income_nights_count\":2,") && page_kit_says("\"net_cents\":150000,"));
    CHECK(test, page_kit_says("\"reckoned\":false,\"known\":false,") && page_kit_says("\"nights_cents\":null,\"month_cents\":null,"));
}

static uint32_t month_cards_away(void) {
    uint32_t away = 0;
    for (const char *place = strstr(page_kit_reply, "\"_seen\":[]"); place != NULL; place = strstr(place + 1, "\"_seen\":[]")) away++;
    return away;
}

static void t_an_empty_month_says_so_and_shows_no_zero(ctest_t *test) {
    CHECK(test, month_start() && month_kit_look("2027-01", 390));
    CHECK(test, page_kit_says("\"month_day\":\"2027-01-01\",") && page_kit_says("\"empty\":true,"));
    CHECK(test, page_kit_says("\"known\":false,") && !page_kit_says("\"to_come_count\":0,"));
    CHECK_EQ_U64(test, month_cards_away(), 4);
}

static void t_a_card_with_nothing_to_show_is_away(ctest_t *test) {
    CHECK(test, month_two_nights() && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 2);
    CHECK(test, page_kit_says("\"tips_cents\":null") && page_kit_says("\"tips_unknown_count\":2"));
    CHECK(test, month_kit_line("Rent", "cost", 400) && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 1);
    CHECK(test, month_kit_line("New sound desk", "investment", 200) && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 1);
}

static void t_a_past_night_without_income_is_missing_from_the_tips(ctest_t *test) {
    CHECK(test, month_start() && month_kit_two_events_a_night() && month_look(390));
    CHECK(test, page_kit_says("\"tips_cents\":null") && page_kit_says("\"tips_unknown_count\":12,"));
}

static void t_a_coming_night_has_no_way_to_its_money(ctest_t *test) {
    static char target[MONTH_CALL_BYTES] = "/look?at=/money/2027-01&wide=412&line=36";
    CHECK(test, month_start() && month_costs());
    CHECK(test, page_kit_get(target, "page01") == 200);
    CHECK(test, page_kit_says("\"to_come_count\":") && !page_kit_says("\"to_come_count\":0,"));
    CHECK(test, !page_kit_says("\"to_night\":\"/night/2027-01-16") && !page_kit_says("/2027-01-16/money"));
}

static void month_check_fits(ctest_t *test) {
    CHECK(test, !page_kit_says("too long") && !page_kit_says("could not be shown"));
    CHECK(test, month_kit_kept() <= MONTH_KIT_KEPT_MOST);
}

static void month_check_whole(ctest_t *test, uint32_t wide) {
    CHECK(test, month_look(wide));
    month_check_fits(test);
    CHECK(test, page_kit_says("\"earlier\":[{") && page_kit_says("\"more\":[{") && page_kit_says("\"below\":[{"));
    CHECK(test, page_kit_says("\"income_nights_count\":31,") && page_kit_says("\"known\":true,\"whole\":false,"));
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
    static const char *const figures[] = {"150000", "\"net_cents\"", "\"month_cents\"", "Rent", "Insurance", "sound desk", "Came in", "Stays"};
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

static bool month_sums(uint8_t sums[MONTH_OTHERS * MONTH_PAGES][SHA256_BYTES]) {
    static const char *const addresses[MONTH_PAGES] = {"/", "/nights", "/menu", "/money", "/money/2026-12"};
    static const char *const tokens[MONTH_OTHERS] = {"page02", "page03", "page04", "page05", "page06"};
    static char target[MONTH_CALL_BYTES];
    for (size_t index = 0; index < MONTH_OTHERS * MONTH_PAGES; index++) {
        (void)snprintf(target, sizeof target, "/look?at=%s&wide=390&line=35", addresses[index % MONTH_PAGES]);
        clubd_kit_sim.client_count = 0;
        (void)page_kit_get(target, tokens[index / MONTH_PAGES]);
        if (page_kit_reply[0] == '\0' || !sha256_of(page_kit_reply, strlen(page_kit_reply), sums[index])) return false;
    }
    return true;
}

static void t_nobody_else_can_tell_that_there_is_money(ctest_t *test) {
    static uint8_t before[MONTH_OTHERS * MONTH_PAGES][SHA256_BYTES];
    static uint8_t after[MONTH_OTHERS * MONTH_PAGES][SHA256_BYTES];
    CHECK(test, month_start() && month_sums(before));
    CHECK(test, month_kit_income(4, 1000) && month_kit_income(11, 500) && month_costs() && month_kit_line("Power and water", "cost", 0));
    CHECK(test, month_sums(after));
    for (size_t index = 0; index < MONTH_OTHERS * MONTH_PAGES; index++) CHECK(test, memcmp(before[index], after[index], SHA256_BYTES) == 0);
}

CTEST_SUITE("page_month", {"nobody_else_can_tell_that_there_is_money", t_nobody_else_can_tell_that_there_is_money},
            {"an_empty_month_says_so", t_an_empty_month_says_so_and_shows_no_zero},
            {"a_card_with_nothing_to_show_is_away", t_a_card_with_nothing_to_show_is_away},
            {"a_past_night_without_income_is_missing_from_the_tips", t_a_past_night_without_income_is_missing_from_the_tips},
            {"a_coming_night_has_no_way_to_its_money", t_a_coming_night_has_no_way_to_its_money},
            {"all_amounts_known_add_up_but_the_goods_do_not", t_all_amounts_known_add_up_but_the_goods_do_not},
            {"a_line_without_amount_is_silent_before_its_month", t_a_line_without_amount_is_silent_before_its_month},
            {"a_line_without_amount_is_said_from_its_month_on", t_a_line_without_amount_is_said_and_left_out_of_the_sum},
            {"without_cost_lines_only_what_came_in", t_without_cost_lines_only_what_came_in},
            {"money_is_in_the_bar_of_owners_and_my_shifts_under_more", t_money_is_in_the_bar_of_owners_and_my_shifts_under_more},
            {"who_may_not_see_money_keeps_my_shifts_in_the_bar", t_who_may_not_see_money_keeps_my_shifts_in_the_bar},
            {"nobody_but_an_owner_gets_the_page_by_its_address", t_nobody_but_an_owner_gets_the_page_by_its_address},
            {"the_fullest_month_stands_whole", t_the_fullest_month_stands_whole_on_one_page})
