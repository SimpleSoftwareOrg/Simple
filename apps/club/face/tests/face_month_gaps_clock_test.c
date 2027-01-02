#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/face_collect_money.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { CLOCK_ARENA_BYTES = 16384, CLOCK_REPLY_BYTES = 8192, CLOCK_THREE_HOURS_S = 10800 };

static costs_book clock_book;
static money_venue_venue clock_venue;
static money_sales_shared_sales clock_sales;
static face_day_scratch clock_scratch;
static unsigned char clock_arena_bytes[CLOCK_ARENA_BYTES];
static unsigned char clock_reply[CLOCK_REPLY_BYTES];

static const void *clock_state(void *context, const char *name, size_t bytes) {
    (void)context;
    if (strcmp(name, "money.costs") == 0 && bytes == sizeof clock_book) return &clock_book;
    if (strcmp(name, "money.venue") == 0 && bytes == sizeof clock_venue) return &clock_venue;
    if (strcmp(name, "money.sales_shared") == 0 && bytes == sizeof clock_sales) return &clock_sales;
    return NULL;
}

static bool ask_look(const face_look *look, const char *json, int64_t now_utc, face_day_answer *answer) {
    core_arena_t arena;
    const json_value_t *args = NULL;
    face_day_from from = {.state = clock_state, .scratch = &clock_scratch};
    face_day_ask ask = {.look = look, .now_utc = now_utc, .owner = true, .costs = true};
    CORE_ARENA_START(&arena, clock_arena_bytes);
    if (json_parse(&arena, core_str_from_cstr(json), NULL, (json_output_t){&args, NULL}) != JSON_OK) return false;
    ask.arguments = args;
    *answer = (face_day_answer){.place = clock_reply, .capacity = sizeof clock_reply};
    return face_collect_money(&from, &ask, answer);
}

static void setup_clock_book(int32_t jan) {
    memset(&clock_book, 0, sizeof clock_book);
    clock_book.n_lines = 2u;
    clock_book.line[0] = (costs_line){.fact = 1u, .added_day = jan, .how = MONEY_COSTS_PER_MONTH,
                                      .result = MONEY_COSTS_IS_COST, .name_bytes = 5u, .name = "Power"};
    clock_book.line[1] = (costs_line){.fact = 2u, .added_day = jan, .how = MONEY_COSTS_PER_PERSON_NIGHT,
                                      .result = MONEY_COSTS_IS_COST, .name_bytes = 4u, .name = "Door"};
    clock_book.n_rates = 1u;
    clock_book.rate[0].said = (money_costs_rate_set){.fact = 3u, .line = 1u, .since_day = jan,
                                                     .amount_days = 1u, .amounts = {62000}, .estimated = 1u,
                                                     .state = MONEY_COSTS_RATE_IS_SET};
    clock_book.n_positions = 1u;
    clock_book.position[0] = (costs_position){.fact = 4u, .line = 2u, .since_day = jan, .position = 1u,
                                              .state = MONEY_COSTS_POSITION_IS_SET};
    clock_book.last_fact = 4u;
}

static void setup_clock_state(int32_t jan, int32_t jan31) {
    money_venue_event *event = &clock_venue.calendar.events[0];
    setup_clock_book(jan);
    memset(&clock_venue, 0, sizeof clock_venue);
    memset(&clock_sales, 0, sizeof clock_sales);
    clock_venue.calendar.n_events = 1u;
    event->used = 1u;
    event->core.brand = 1u;
    event->core.event_id[0] = 1u;
    event->core.start_utc = eutime_night_start_utc(jan31, MONEY_VENUE_UTC_OFFSET_S) + 36000;
    event->core.end_utc = event->core.start_utc + 21600;
    memcpy(event->name, "Close", 5u);
}

static void check_gaps_noon_row(ctest_t *test, uint32_t bytes) {
    rows_data data;
    rows_place row = {0};
    int64_t missing = 0;
    CHECK(test, rows_data_open(&data, clock_reply, bytes, &view_gaps_sheet_table) && rows_data_next(&data, &row));
    CHECK(test, rows_data_number(&data, row, core_str_from_cstr("missing_count"), &missing));
    CHECK_EQ_I64(test, missing, 2);
}

static void t_month_gaps_uses_eutime_night_cutoff(ctest_t *test) {
    int32_t jan = 0;
    int32_t feb = 0;
    int64_t nine_am;
    int64_t noon;
    face_day_answer gaps_morning;
    face_day_answer gaps_noon;
    face_day_answer month_morning;
    CHECK(test, eutime_day_from_text(core_str_from_cstr("2027-01-01"), &jan));
    CHECK(test, eutime_day_from_text(core_str_from_cstr("2027-02-01"), &feb));
    setup_clock_state(jan, feb - 1);
    noon = eutime_night_start_utc(feb, MONEY_VENUE_UTC_OFFSET_S);
    nine_am = noon - CLOCK_THREE_HOURS_S;
    CHECK(test, ask_look(&club_look_money_month_gaps, "{\"month\":\"2027-01\",\"part\":2}", nine_am, &gaps_morning));
    CHECK_EQ_U64(test, gaps_morning.bytes, 0u);
    CHECK(test, ask_look(&club_look_money_month_gaps, "{\"month\":\"2027-01\",\"part\":2}", noon, &gaps_noon));
    CHECK(test, gaps_noon.bytes > 0u);
    check_gaps_noon_row(test, gaps_noon.bytes);
    CHECK(test, ask_look(&club_look_money_month, "{\"month\":\"2027-01\",\"card\":1}", nine_am, &month_morning));
    CHECK(test, month_morning.bytes > 0u);
    CHECK_EQ_U64(test, clock_scratch.month.n_nights, 1u);
}

CTEST_SUITE("face_month_gaps_clock",
            {"month_gaps_uses_eutime_night_cutoff", t_month_gaps_uses_eutime_night_cutoff})
