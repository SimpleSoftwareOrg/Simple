#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

static costs_book night_book;
static money_venue_venue night_venue;
static money_sales_shared_sales night_sales;
static press_form_desk night_desk;
static press_form_command night_cmd;

static const void *fake_state(void *context, uint16_t system, const char *name, uint32_t *bytes) {
    (void)context;
    (void)system;
    if (strcmp(name, "money.costs") == 0) {
        *bytes = sizeof night_book;
        return &night_book;
    }
    if (strcmp(name, "money.venue") == 0) {
        *bytes = sizeof night_venue;
        return &night_venue;
    }
    if (strcmp(name, "money.sales_shared") == 0) {
        *bytes = sizeof night_sales;
        return &night_sales;
    }
    *bytes = 0u;
    return NULL;
}

static const root_page_ports fake_ports = {.state = fake_state};

static void seed_night_rates(int32_t jan) {
    night_book.n_rates = 2u;
    night_book.rate[0].said = (money_costs_rate_set){.fact = 4u, .line = 1u, .since_day = jan,
                                                     .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                                     .amounts = {5000, 5000, 5000, 5000, 5000, 5000, 5000},
                                                     .state = MONEY_COSTS_RATE_IS_SET};
    night_book.rate[1].said = (money_costs_rate_set){.fact = 5u, .line = 2u, .since_day = jan + 10,
                                                     .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                                     .amounts = {10000, 10000, 10000, 10000, 10000, 10000, 10000},
                                                     .state = MONEY_COSTS_RATE_IS_SET};
    night_book.last_fact = 5u;
}

static void seed_night_event(int32_t jan2) {
    money_venue_event *event = &night_venue.calendar.events[0];
    night_venue.calendar.n_events = 1u;
    event->used = 1u;
    event->core.brand = 1u;
    event->core.event_id[0] = 1u;
    event->core.start_utc = eutime_night_start_utc(jan2, MONEY_VENUE_UTC_OFFSET_S) + 36000;
    event->core.end_utc = event->core.start_utc + 21600;
    memcpy(event->name, "Pulse", 5u);
}

static void seed_night(void) {
    int32_t jan = 0;
    int32_t jan2 = 0;
    memset(&night_book, 0, sizeof night_book);
    memset(&night_venue, 0, sizeof night_venue);
    memset(&night_sales, 0, sizeof night_sales);
    (void)eutime_day_from_text(core_str_from_cstr("2027-01-01"), &jan);
    (void)eutime_day_from_text(core_str_from_cstr("2027-01-02"), &jan2);
    night_book.n_lines = 2u;
    night_book.line[0] = (costs_line){.fact = 1u, .added_day = jan, .how = MONEY_COSTS_PER_PERSON_NIGHT,
                                      .result = MONEY_COSTS_IS_COST, .name_bytes = 3u, .name = "Bar"};
    night_book.line[1] = (costs_line){.fact = 2u, .added_day = jan, .how = MONEY_COSTS_PER_NIGHT,
                                      .result = MONEY_COSTS_IS_COST, .name_bytes = 2u, .name = "DJ"};
    night_book.n_positions = 1u;
    night_book.position[0] = (costs_position){.fact = 3u, .line = 1u, .since_day = jan,
                                              .position = 1u, .state = MONEY_COSTS_POSITION_IS_SET};
    seed_night_rates(jan);
    seed_night_event(jan2);
}

static bool run_look(press_form_looking *looking, const char *json) {
    press_form_room *room = &night_desk.room;
    memset(&night_desk, 0, sizeof night_desk);
    *looking = (press_form_looking){.ports = &fake_ports, .room = room, .person = 1u,
                                    .now_utc = 1801526400};
    core_buf_start(&room->args, room->args_bytes, sizeof room->args_bytes);
    core_buf_start(&room->words, room->words_bytes, sizeof room->words_bytes);
    core_buf_start(&room->sets, room->sets_bytes, sizeof room->sets_bytes);
    core_buf_put_str(&room->args, core_str_from_cstr(json));
    if (!core_arena_init(&room->arena, room->arena_bytes, sizeof room->arena_bytes)) return false;
    if (json_parse(&room->arena, core_buf_str(&room->args), NULL, (json_output_t){&looking->args, NULL}) != JSON_OK) {
        return false;
    }
    return press_form_answer_gap_look(looking);
}

static void t_night_drops_empty_row_and_keeps_zero(ctest_t *test) {
    press_form_looking looking;
    static const char args[] =
        "{\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":0},{\"place\":2,\"amount\":\"\",\"vat\":9}]}";
    seed_night();
    CHECK(test, run_look(&looking, args));
    CHECK(test, looking.room->sets_replaces);
    CHECK(test, press_form_merge(&looking, &night_cmd));
    CHECK(test, strstr(night_cmd.args, "{\"place\":1,\"number\":0}") != NULL);
    CHECK(test, strstr(night_cmd.args, "\"place\":2") == NULL);
}

static void t_night_all_empty_reports_fault_words(ctest_t *test) {
    press_form_looking looking;
    static const char args[] =
        "{\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":\"\",\"amount\":null},{\"place\":2,\"vat\":9}]}";
    seed_night();
    CHECK(test, !run_look(&looking, args));
    CHECK_EQ_STR(test, core_buf_cstr(&looking.room->words), "answers: Please fill this in.");
}

static void t_night_keeps_zero_amount_and_ignores_crew_key(ctest_t *test) {
    press_form_looking looking;
    static const char zero_amt[] =
        "{\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":null},{\"place\":2,\"amount\":0,\"vat\":0}]}";
    static const char crew_args[] =
        "{\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":0}]}";
    seed_night();
    CHECK(test, run_look(&looking, zero_amt));
    CHECK(test, press_form_merge(&looking, &night_cmd));
    CHECK(test, strstr(night_cmd.args, "{\"place\":2,\"amount\":0,\"vat\":0}") != NULL);
    CHECK(test, run_look(&looking, crew_args));
    CHECK(test, !looking.room->sets_replaces);
}

CTEST_SUITE("press_form_night",
            {"night_drops_empty_row_and_keeps_zero", t_night_drops_empty_row_and_keeps_zero},
            {"night_all_empty_reports_fault_words", t_night_all_empty_reports_fault_words},
            {"night_keeps_zero_amount_and_ignores_crew_key", t_night_keeps_zero_amount_and_ignores_crew_key})
