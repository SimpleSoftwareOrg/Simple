#include <stdbool.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"

enum {
    CLUB_COSTS_STEP = 25,
    CLUB_COSTS_NUMBERS_MAX = 3400,
    CLUB_COSTS_NUMBERS_LEAST = 2800,
    CLUB_COSTS_BODY_BYTES = 2 * CLUB_COSTS_NUMBERS_MAX + 256
};

static bool club_costs_call(const char *arguments) {
    return club_life_call("money", arguments);
}

static bool club_costs_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static bool club_costs_answers(const char *arguments, const char *words) {
    return club_costs_call(arguments) && club_costs_says(words);
}

static void club_costs_enter(ctest_t *test) {
    CHECK(test, club_costs_answers("\"action\":\"set_income\",\"date\":\"2026-03-14\",\"bar\":650,\"door\":280", "Set."));
    CHECK(test, club_costs_answers("\"action\":\"add_cost_line\",\"name\":\"Lamp crew\",\"how\":\"per_person_night\"",
                                   "call again with confirm true and seen 0."));
    CHECK(test, club_costs_answers("\"action\":\"add_cost_line\",\"name\":\"Lamp crew\",\"how\":\"per_person_night\","
                                   "\"confirm\":true,\"seen\":0", "Done."));
    CHECK(test, club_costs_answers("\"action\":\"set_cost_rate\",\"line\":\"lamp\",\"from\":\"2026-03-01\",\"amount\":7,"
                                   "\"vat\":0", "1 of the 1 nights with income since 2026-03-01 change."));
    CHECK(test, club_costs_answers("\"action\":\"set_cost_rate\",\"line\":\"lamp\",\"from\":\"2026-03-01\",\"amount\":7,"
                                   "\"vat\":0,\"confirm\":true,\"seen\":1", "Done."));
}

static void club_costs_read(ctest_t *test) {
    CHECK(test, club_costs_answers("\"action\":\"list_costs\"", "Lamp crew: per person and night, comes again."));
    CHECK(test, club_costs_says("every day 7.00 EUR (VAT 0.00 %), how it is paid: not known."));
    CHECK(test, club_costs_says("Newest change: 2."));
}

static void club_costs_t_a_sentence_enters_a_cost_and_it_stays(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_costs_enter(test);
    club_costs_read(test);
    CHECK(test, !club_costs_call("\"action\":\"add_cost_line\",\"name\":\"Lamp crew\",\"how\":\"per_night\""));
    CHECK(test, club_costs_says("Refused: there is already a line called"));
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_NOTHING));
    club_costs_read(test);
    CHECK(test, club_sim_stopped());
}

static core_str_t club_costs_body;

static bool club_costs_send_filled(uint32_t numbers) {
    static char body[CLUB_COSTS_BODY_BYTES];
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client = 0;
    size_t used = strlen(strcpy(body, "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"money\","
                                      "\"arguments\":{\"action\":\"set_cost_rate\",\"line\":[1"));
    for (uint32_t index = 1; index < numbers; index++) {
        memcpy(body + used, ",1", 2u);
        used += 2u;
    }
    used += strlen(strcpy(body + used, "]}}}"));
    request.body = (core_str_t){body, used};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    club_costs_body = hostsim_body_of(&club_sim_host, client);
    return strstr(club_costs_body.ptr, "\"isError\":true") != NULL;
}

static void club_costs_t_very_long_arguments_get_an_answer(ctest_t *test) {
    uint32_t refused = 0;
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_costs_enter(test);
    for (uint32_t numbers = CLUB_COSTS_NUMBERS_LEAST; numbers <= CLUB_COSTS_NUMBERS_MAX; numbers += CLUB_COSTS_STEP) {
        CHECK(test, club_costs_send_filled(numbers));
        CHECK(test, strstr(club_costs_body.ptr, "did not finish this call in time") == NULL);
        if (strstr(club_costs_body.ptr, "the arguments are too long to work with") != NULL) refused++;
    }
    CHECK(test, refused > 0);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_money_costs", {"a_sentence_enters_a_cost_and_it_stays", club_costs_t_a_sentence_enters_a_cost_and_it_stays},
            {"very_long_arguments_get_an_answer", club_costs_t_very_long_arguments_get_an_answer})
