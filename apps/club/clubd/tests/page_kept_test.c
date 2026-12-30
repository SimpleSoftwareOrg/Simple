#include <string.h>

#include "apps/club/clubd/clubd_page_kept.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { KEPT_ORDERS = 4, KEPT_CARDS = VIEW_MONTH_CARD_NIGHTS, KEPT_ARENA = 4096, KEPT_DAY_S = 86400 };

typedef struct kept_got {
    uint32_t bytes;
    unsigned char place[PAGEBLOCKS_ANSWER_BYTES];
} kept_got;

static costs_book book;
static money_venue_venue venue;
static money_sales_shared_sales sales;
static face_day_scratch scratch;
static clubd_page_kept kept;
static kept_got first_got;
static kept_got second_got;
static clubd_page_kept aside;
static uint32_t asked_states;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char room[KEPT_ARENA];

static const void *kept_state(void *context, const char *name, size_t bytes) {
    (void)context;
    asked_states++;
    if (strcmp(name, "money.costs") == 0 && bytes == sizeof book) return &book;
    if (strcmp(name, "money.venue") == 0 && bytes == sizeof venue) return &venue;
    if (strcmp(name, "money.sales_shared") == 0 && bytes == sizeof sales) return &sales;
    return NULL;
}

static face_day_ask kept_ask(const json_value_t *arguments) {
    int32_t day = 0;
    (void)eutime_month_from_text(core_str_from_cstr("2027-01"), &day);
    return (face_day_ask){.look = &club_look_money_month, .arguments = arguments, .owner = true, .costs = true,
                          .now_utc = (int64_t)(day + 20) * KEPT_DAY_S};
}

static bool kept_read(const char *arguments, uint64_t events, uint32_t later_s, kept_got *got) {
    const face_day_from from = {.state = kept_state, .scratch = &scratch};
    const json_value_t *parsed = NULL;
    core_arena_t arena;
    if (!core_arena_init(&arena, room, sizeof room)) return false;
    if (json_parse(&arena, core_str_from_cstr(arguments), NULL, (json_output_t){&parsed, NULL}) != JSON_OK) return false;
    face_day_ask ask = kept_ask(parsed);
    ask.now_utc += later_s;
    clubd_page_kept_read read = {.from = &from, .ask = &ask, .events = events, .homes = 1};
    face_day_answer answer = {.place = got->place, .capacity = sizeof got->place};
    bool whole = clubd_page_kept_collect(&kept, &read, &answer);
    got->bytes = answer.bytes;
    return whole;
}

static bool kept_card(uint32_t card, uint64_t events, kept_got *got) {
    static const char *const asks[KEPT_CARDS + 1] = {"{\"month\":\"2027-01\"}", "{\"month\":\"2027-01\",\"card\":1}",
                                                     "{\"month\":\"2027-01\",\"card\":2}", "{\"month\":\"2027-01\",\"card\":3}"};
    return kept_read(asks[card], events, 0, got);
}

static bool kept_equal(void) {
    return first_got.bytes == second_got.bytes && memcmp(first_got.place, second_got.place, first_got.bytes) == 0;
}

static void kept_stage(uint32_t nights) {
    int32_t day = 0;
    memset(&book, 0, sizeof book);
    memset(&venue, 0, sizeof venue);
    memset(&sales, 0, sizeof sales);
    memset(&kept, 0, sizeof kept);
    (void)eutime_month_from_text(core_str_from_cstr("2027-01"), &day);
    for (uint32_t night = 0; night < nights; night++) {
        sales.nights[night] = (money_sales_shared_night){.night = day + (int32_t)night, .source = MONEY_SOURCE_RECEIPTS, .receipts = 1, .bar_cents = 5000};
    }
    sales.n_nights = nights;
}

static void kept_check_order(ctest_t *test, const uint32_t *order) {
    memset(&kept, 0, sizeof kept);
    for (uint32_t place = 0; place <= KEPT_CARDS; place++) {
        CHECK(test, kept_card(order[place], 1, &first_got));
        memcpy(&aside, &kept, sizeof aside);
        memset(&kept, 0, sizeof kept);
        CHECK(test, kept_card(order[place], 1, &second_got));
        memcpy(&kept, &aside, sizeof kept);
        CHECK(test, kept_equal());
    }
}

static void t_the_cards_answer_the_same_in_any_order(ctest_t *test) {
    static const uint32_t orders[KEPT_ORDERS][KEPT_CARDS + 1] = {{0, 1, 2, 3}, {3, 2, 1, 0}, {1, 3, 0, 2}, {2, 0, 3, 1}};
    for (uint32_t nights = 0; nights < 3; nights++) {
        kept_stage(nights);
        for (uint32_t order = 0; order < KEPT_ORDERS; order++) kept_check_order(test, orders[order]);
    }
}

static void t_a_second_card_of_one_page_is_not_reckoned_again(ctest_t *test) {
    kept_stage(2);
    CHECK(test, kept_card(0, 7, &first_got));
    asked_states = 0;
    CHECK(test, kept_card(3, 7, &second_got));
    CHECK(test, asked_states == 0 && kept_equal());
}

static void t_new_events_answer_new_figures_without_a_plan(ctest_t *test) {
    kept_stage(2);
    CHECK(test, kept_card(0, 7, &first_got));
    sales.nights[0].bar_cents = 6000;
    CHECK(test, kept_card(0, 8, &second_got) && !kept_equal());
    CHECK(test, kept_card(0, 8, &first_got) && kept_equal());
}

static void t_another_month_or_moment_is_reckoned_again(ctest_t *test) {
    kept_stage(2);
    CHECK(test, kept_card(0, 7, &first_got));
    CHECK(test, kept_read("{\"month\":\"2026-12\"}", 7, 0, &second_got) && !kept_equal());
    CHECK(test, kept_card(0, 7, &second_got) && kept_equal());
    asked_states = 0;
    CHECK(test, kept_read("{\"month\":\"2027-01\"}", 7, 1, &second_got) && asked_states > 0);
}

CTEST_SUITE("page_kept", {"the_cards_answer_the_same_in_any_order", t_the_cards_answer_the_same_in_any_order},
            {"a_second_card_of_one_page_is_not_reckoned_again", t_a_second_card_of_one_page_is_not_reckoned_again},
            {"new_events_answer_new_figures_without_a_plan", t_new_events_answer_new_figures_without_a_plan},
            {"another_month_or_moment_is_reckoned_again", t_another_month_or_moment_is_reckoned_again})
