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

static void t_a_line_without_amount_is_said_and_left_out_of_the_sum(ctest_t *test) {
    CHECK(test, month_two_nights() && month_costs() && month_line("Power and water", "cost", 0));
    CHECK(test, month_look(412));
    CHECK(test, !page_kit_says("Power and water") && !page_kit_says("1 cost is not known"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "500.00") && page_kit_says("1,000.00"));
    CHECK(test, month_look_at("2027-01", 412));
    CHECK(test, page_kit_says("Power and water is not known yet.") && page_kit_says("1 cost is not known"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "500.00") && page_kit_says("Known so far"));
}

static void t_without_cost_lines_only_what_came_in(ctest_t *test) {
    CHECK(test, month_two_nights());
    CHECK(test, month_look(412));
    CHECK(test, page_kit_says("Came in, 2 nights, without VAT") && page_kit_says("1,500.00"));
    CHECK(test, !page_kit_says("Stays") && !page_kit_says("Goods used") && !page_kit_says("the whole month"));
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

CTEST_SUITE("page_month", {"a_coming_night_has_no_way_to_its_money", t_a_coming_night_has_no_way_to_its_money},
            {"all_amounts_known_add_up_but_the_goods_do_not", t_all_amounts_known_add_up_but_the_goods_do_not},
            {"a_line_without_amount_is_said_from_its_month_on", t_a_line_without_amount_is_said_and_left_out_of_the_sum},
            {"without_cost_lines_only_what_came_in", t_without_cost_lines_only_what_came_in},
            {"the_fullest_month_stands_whole", t_the_fullest_month_stands_whole_on_one_page})
