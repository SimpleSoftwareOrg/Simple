#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { NIGHT_PATH_BYTES = 128 };

static int32_t night_today;
static char night_at[NIGHT_PATH_BYTES];

static void viewer_admitted(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
}

static uint16_t night_ask(const char *address, const char *token) {
    if (strcmp(token, "service_reader") == 0) viewer_admitted();
    (void)snprintf(night_at, sizeof night_at, "/look?at=%s&wide=412&line=38", address);
    return page_kit_get(night_at, token);
}

static const char *night_page_address(int32_t day) {
    static char address[NIGHT_PATH_BYTES];
    char date[WORDS_DATE_BYTES + 1] = {0};
    (void)words_date_text(day, date, WORDS_DATE_BYTES);
    (void)snprintf(address, sizeof address, "/night/%s", date);
    return address;
}

static bool costs_call(const char *arguments) {
    static char full[1024];
    bool fine = keys_kit_call("caller01", "money", arguments);
    const char *seen = strstr(keys_kit_reply, "seen ");
    unsigned number = 0;
    if (seen != NULL && strstr(keys_kit_reply, "confirm true") != NULL && sscanf(seen, "seen %u", &number) == 1) {
        (void)snprintf(full, sizeof full, "%s,\"confirm\":true,\"seen\":%u", arguments, number);
        fine = keys_kit_call("caller01", "money", full);
    }
    return fine;
}

static bool costs_enter(void) {
    return costs_call("\"action\":\"add_cost_line\",\"name\":\"Cloakroom\",\"how\":\"per_night\",\"result\":\"cost\"") &&
           costs_call("\"action\":\"set_cost_rate\",\"line\":\"Cloakroom\",\"from\":\"2026-03-01\",\"amount\":30,\"vat\":0");
}

static bool night_stage(const char *off) {
    char setting[NIGHT_PATH_BYTES * 2];
    (void)snprintf(setting, sizeof setting, "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n%s", off);
    if (!page_kit_start(setting)) return false;
    night_today = eutime_local_day((int64_t)(hostsim_wall_ms(&clubd_kit_sim) / 1000), 7200);
    return page_kit_club();
}

static bool money_card(const char *seen, bool there) {
    return page_kit_says(seen) && page_kit_says("\"begun\":") == there && !page_kit_says("Nothing now");
}

static void t_a_night_not_begun_has_no_money_card_and_its_money_page_says_so(ctest_t *test) {
    char money[NIGHT_PATH_BYTES + 8];
    CHECK(test, night_stage(""));
    CHECK_EQ_U64(test, night_ask(night_page_address(night_today + 27), "page01"), 200);
    CHECK(test, money_card("\"_seen\":[]", false));
    (void)snprintf(money, sizeof money, "%s/money", night_page_address(night_today + 27));
    CHECK_EQ_U64(test, night_ask(money, "page01"), 200);
    CHECK(test, page_kit_says("\"source\":null,\"final\":false,\"begun\":false,\"over\":false,"));
}

static bool costs_so_far(int32_t day, const char *token) {
    return night_ask(night_page_address(day), token) == 200 && page_kit_says("\"to_costs\":\"/night/");
}

static void t_known_costs_of_a_coming_night_are_one_row(ctest_t *test) {
    CHECK(test, night_stage("") && !costs_so_far(night_today + 1, "page01"));
    CHECK(test, costs_enter());
    CHECK(test, costs_so_far(night_today + 1, "page01"));
    CHECK(test, money_card("\"_seen\":[{}]", true));
    CHECK(test, page_kit_says("\"bar_cents\":null") && !page_kit_says("Cloakroom"));
    CHECK(test, !costs_so_far(night_today + 27, "page01"));
    CHECK(test, money_card("\"_seen\":[]", false));
}

static void t_known_costs_of_a_coming_night_are_for_owners(ctest_t *test) {
    static const char *const others[] = {"page02", "page03", "service_reader"};
    CHECK(test, night_stage("") && costs_enter());
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, !costs_so_far(night_today + 1, others[index]));
    }
    CHECK(test, night_stage("PAGE_OFF=costs\n") && costs_enter() && !costs_so_far(night_today + 1, "page01"));
}

CTEST_SUITE("page_money_before", {"known_costs_are_one_row", t_known_costs_of_a_coming_night_are_one_row},
            {"known_costs_are_for_owners", t_known_costs_of_a_coming_night_are_for_owners},
            {"a_night_not_begun_says_so", t_a_night_not_begun_has_no_money_card_and_its_money_page_says_so})
