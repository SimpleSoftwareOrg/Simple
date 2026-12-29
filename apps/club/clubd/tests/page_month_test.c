#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { MONTH_CALL_BYTES = 512, MONTH_NIGHTS = 31, MONTH_LINES = 48, MONTH_COSTS = 42, MONTH_EVENT_NIGHTS = 12, MONTH_EVENTS = 24, MONTH_SYNC_MS = 30000,
       MONTH_DAY_BYTES = 16 };

static bool month_call(const char *arguments) {
    static char confirmed[MONTH_CALL_BYTES];
    bool fine = keys_kit_call("caller01", "money", arguments);
    const char *seen = strstr(keys_kit_reply, "seen ");
    unsigned number = 0;
    if (seen == NULL || strstr(keys_kit_reply, "confirm true") == NULL || sscanf(seen, "seen %u", &number) != 1) return fine;
    (void)snprintf(confirmed, sizeof confirmed, "%s,\"confirm\":true,\"seen\":%u", arguments, number);
    return keys_kit_call("caller01", "money", confirmed);
}

static bool month_start(void) {
    return page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club() &&
           month_call("\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":0,\"door_vat\":0");
}

static bool month_income(uint32_t day, uint32_t bar) {
    static char arguments[MONTH_CALL_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"set_income\",\"date\":\"2026-12-%02u\",\"bar\":%u,\"door\":0", day, bar);
    return month_call(arguments);
}

static bool month_line(const char *name, const char *result, uint32_t amount) {
    static char arguments[MONTH_CALL_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"add_cost_line\",\"name\":\"%s\",\"how\":\"per_month\",\"result\":\"%s\"",
                   name, result);
    if (!month_call(arguments)) return false;
    if (amount == 0) return true;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"set_cost_rate\",\"line\":\"%s\",\"from\":\"2026-01-01\",\"amount\":%u,\"vat\":0",
                   name, amount);
    return month_call(arguments);
}

static bool month_look_at(const char *month, uint32_t wide) {
    static char target[MONTH_CALL_BYTES];
    (void)snprintf(target, sizeof target, "/look?at=/money/%s&wide=%u&line=36", month, wide);
    return page_kit_get(target, "page01") == 200;
}

static bool month_look(uint32_t wide) {
    return month_look_at("2026-12", wide);
}

static bool month_two_nights(void) {
    return month_start() && month_income(4, 1000) && month_income(11, 500);
}

static bool month_costs(void) {
    return month_line("Rent", "cost", 400) && month_line("Insurance", "cost", 100) && month_line("New sound desk", "investment", 200);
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
    CHECK(test, month_two_nights() && month_costs() && month_line("Power and water", "cost", 0));
    CHECK(test, month_look(412));
    CHECK(test, !page_kit_says("Power and water") && !page_kit_says("1 cost is not known"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "500.00") && page_kit_says("1,000.00"));
}

static void t_a_line_without_amount_is_said_and_left_out_of_the_sum(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs() && month_line("Power and water", "cost", 0));
    CHECK(test, month_look_at("2027-01", 412));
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
    CHECK(test, month_start() && month_look_at("2027-01", 390));
    CHECK(test, page_kit_says("Nothing is entered for January yet."));
    CHECK(test, page_kit_says("still to come.") && !page_kit_says("No night yet."));
    CHECK(test, !page_kit_says("0.00") && !page_kit_says("Came in"));
    CHECK_EQ_U64(test, month_cards_away(), 3);
}

static void t_a_card_with_nothing_to_show_is_away(ctest_t *test) {
    CHECK(test, month_two_nights() && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 2);
    CHECK(test, month_line("Rent", "cost", 400) && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 1);
    CHECK(test, month_line("New sound desk", "investment", 200) && month_look(390));
    CHECK_EQ_U64(test, month_cards_away(), 0);
}

static bool month_full_book(void) {
    static char name[64];
    for (uint32_t index = 0; index < MONTH_LINES; index++) {
        (void)snprintf(name, sizeof name, "%02u Разход с пълно дълго име.", index);
        const char *result = index < MONTH_COSTS ? "cost" : "investment";
        if (!month_line(name, result, index % 13u == 5u ? 0 : 1000u + index * 10u)) return false;
    }
    return true;
}

static bool month_every_night(void) {
    for (uint32_t day = 1; day <= MONTH_NIGHTS; day++) {
        if (!month_income(day, 12410)) return false;
    }
    return true;
}

static bool month_two_events_a_night(void) {
    static const char *names[MONTH_EVENTS];
    static const char *days[MONTH_EVENTS];
    static char day[MONTH_EVENT_NIGHTS][MONTH_DAY_BYTES];
    for (uint32_t index = 0; index < MONTH_EVENTS; index++) {
        uint32_t night = index / 2u;
        (void)snprintf(day[night], MONTH_DAY_BYTES, "2026-12-%02u", MONTH_NIGHTS - night);
        days[index] = day[night];
        names[index] = index % 2u == 0 ? "Вечер на много дългите имена о" : "Нощ на още по-дългите имена оо";
    }
    keys_kit_sent.days = days;
    keys_kit_sent.nights = names;
    keys_kit_sent.events = MONTH_EVENTS;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") &&
           hostsim_run_for(&clubd_kit_sim, MONTH_SYNC_MS) == HOSTSIM_RUNNING;
}

static void t_a_coming_night_has_no_way_to_its_money(ctest_t *test) {
    static char target[MONTH_CALL_BYTES] = "/look?at=/money/2027-01&wide=412&line=36";
    CHECK(test, month_start() && month_costs());
    CHECK(test, page_kit_get(target, "page01") == 200);
    CHECK(test, page_kit_says("to come") && !page_kit_says("money_night:2027-01-16"));
}

static void month_check_whole(ctest_t *test, uint32_t wide) {
    CHECK(test, month_look(wide));
    CHECK(test, page_kit_says("earlier nights") && page_kit_says("more costs") && page_kit_says("Not in the result"));
    CHECK(test, page_kit_says("Came in, 31 nights, without VAT") && page_kit_says("Stays, known so far"));
    CHECK(test, !page_kit_says("too long") && !page_kit_says("could not be shown"));
    CHECK(test, page_kit_says("много дългите имена"));
}

static void t_the_fullest_month_stands_whole_on_one_page(ctest_t *test) {
    CHECK(test, month_start() && month_full_book() && month_every_night() && month_two_events_a_night());
    month_check_whole(test, 390);
    month_check_whole(test, 1200);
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
