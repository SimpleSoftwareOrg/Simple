#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { SHEET_FIRST = 20819, SHEET_JAN14 = 20832, SHEET_JAN15 = 20833 };

static void sheet_test_picture_rows(costs_month *month) {
    static const uint32_t cents[5] = {500000, 62000, 50000, 24000, 18000};
    uint32_t index = 0;
    while (index < 5) {
        month->row[index] = (costs_night_row){.line = index + 1u, .cents = cents[index], .known = true,
                                              .from = COSTS_FROM_RATE};
        index++;
    }
    month->row[1].estimated = true;
    month->row[4].from = COSTS_FROM_BILL;
    month->n_rows = 5;
    month->month_cents = 654000;
}

static void sheet_test_picture_nights(costs_month *month) {
    uint32_t index = 0;
    while (index < 7) {
        month->night[index] = (costs_month_night){.final = true, .gross_cents = 600000, .net_cents = 500000, .cost_cents = 100000,
                                                  .left_cents = 400000, .day = 20826 + (int32_t)index,
                                                  .income_state = COSTS_NIGHT_SALES_KNOWN, .left_known = true,
                                                  .took_place = true};
        index++;
    }
    month->night[6].day = SHEET_JAN14;
    month->night[6].net_cents = 400000;
    month->night[6].left_known = false;
    month->night[6].missing = 2;
    month->n_nights = 7;
}

static void sheet_test_picture(void) {
    costs_month *month;
    view_month_test_reset(SHEET_FIRST);
    month = view_month_test_month();
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    (void)view_month_test_line("Power", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    (void)view_month_test_line("Repairs fund", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_SET_ASIDE);
    (void)view_month_test_line("Ice machine", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_ONCE);
    (void)view_month_test_line("Insurance", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    (void)view_month_test_line("Kitchen equipment", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    sheet_test_picture_rows(month);
    sheet_test_picture_nights(month);
    month->goods = (costs_month_goods){.net_cents = 431000, .units_sold = 1920, .units_covered = 1874, .items_without_price = 3, .known = true};
    month->gross_cents = 2964000;
    month->net_cents = 2470000;
    month->tip_cents = 121240;
    month->night_cents = 925600;
    month->left_cents = 459400;
    month->n_with_income = 7;
    month->n_incomplete = 1;
    month->estimated = true;
    month->open = true;
    month->below[0] = (costs_month_below){.cents = 190000, .line = 6, .known = true};
    month->n_below = 1;
    view_month_test_event(1, SHEET_JAN14, "Jazz Night");
}

static void sheet_test_check_picture_head(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "\"id\":\"2027-01\",\"month_words\":\"January 2027\""));
    CHECK(test, view_month_test_says(json, "\"lead\":[{\"amount\":\"4,594.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"text\":\"stays from January so far.\"}]"));
    CHECK(test, view_month_test_says(json, "\"good\":[]"));
    CHECK(test, view_month_test_says(json, "\"wait\":[{\"text\":\"known so far, it can still change\"}]"));
    CHECK(test, view_month_test_says(json, "\"last\":[{\"name\":\"Stays, known so far\","
                                             "\"amount\":\"4,594.00\xC2\xA0\xE2\x82\xAC\"}]"));
}

static void sheet_test_check_picture_rows(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "\"name\":\"Came in, 7 nights, without VAT\","
                                             "\"amount\":\"24,700.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"about\":[{\"text\":\"29,640.00\xC2\xA0\xE2\x82\xAC with VAT\"}]"));
    CHECK(test, view_month_test_says(json, "\"name\":\"Costs of the nights\","
                                             "\"amount\":\"\xE2\x88\x92" "9,256.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"about\":[{\"text\":\"7 nights\"}]"));
    CHECK(test, view_month_test_says(json, "\"warn\":[{\"text\":\"1 night is not complete\"}]"));
    CHECK(test, view_month_test_says(json, "\"name\":\"Goods used\","
                                             "\"amount\":\"\xE2\x88\x92" "4,310.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"about\":[{\"text\":\"by recipe, for 1874 of 1920 products sold, "
                                             "3 items have no price, it can become more\"}]"));
    CHECK(test, view_month_test_says(json, "\"name\":\"Costs of the month\","
                                             "\"amount\":\"\xE2\x88\x92" "6,540.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"about\":[{\"text\":\"the whole month\"}]"));
    CHECK(test, view_month_test_says(json, "\"short\":[{\"text\":\"Thursday 14 January is not complete: 2 costs are missing.\"}]"));
}

static void sheet_test_check_picture_lines(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "\"name\":\"Rent\",\"how\":\"every month\",\"amount\":\"5,000.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Power\",\"how\":\"estimate, until the bill is here\","
                                             "\"amount\":\"620.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Repairs fund\",\"how\":\"set aside, not spent\","
                                             "\"amount\":\"500.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Ice machine\",\"how\":\"comes once\","
                                             "\"amount\":\"240.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Insurance\",\"how\":\"by bill\","
                                             "\"amount\":\"180.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"total\":[{\"name\":\"Together, about\","
                                             "\"amount\":\"6,540.00\xC2\xA0\xE2\x82\xAC\"}]"));
}

static void sheet_test_check_picture_below(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "\"name\":\"Kitchen equipment\",\"how\":\"an investment\","
                                             "\"amount\":\"1,900.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Tips\",\"how\":\"for the staff\","
                                             "\"amount\":\"1,212.40\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"day\":\"Thu 14 January\",\"event\":\"Jazz Night\""));
    CHECK(test, view_month_test_says(json, "\"open\":[{\"text\":\"not known\"}]"));
    CHECK(test, view_month_test_says(json, "\"amount\":\"\",\"about\":[{\"text\":\"4,000.00\xC2\xA0\xE2\x82\xAC less 1,000.00\xC2\xA0\xE2\x82\xAC"
                                             " known so far\"}]"));
    CHECK(test, view_month_test_says(json, "\"amount\":\"4,000.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"about\":[{\"text\":\"5,000.00\xC2\xA0\xE2\x82\xAC less 1,000.00\xC2\xA0\xE2\x82\xAC"
                                             "\"}]"));
}

static void t_the_month_of_the_picture(ctest_t *test) {
    const char *json;
    sheet_test_picture();
    json = view_month_test_written(SHEET_FIRST);
    sheet_test_check_picture_head(test, json);
    sheet_test_check_picture_rows(test, json);
    sheet_test_check_picture_lines(test, json);
    sheet_test_check_picture_below(test, json);
}

static const char *sheet_test_doubt(bool goods_known, bool income_known, bool final) {
    costs_month *month;
    view_month_test_reset(SHEET_FIRST);
    month = view_month_test_month();
    month->night[0] = (costs_month_night){.day = SHEET_JAN14, .took_place = true, .final = final, .left_known = income_known,
                                          .income_state = income_known ? COSTS_NIGHT_SALES_KNOWN : COSTS_NIGHT_SALES_ABSENT};
    month->n_nights = 1;
    month->n_incomplete = income_known ? 0u : 1u;
    month->n_not_final = final ? 0u : 1u;
    month->goods = (costs_month_goods){.known = goods_known};
    month->left_cents = 100;
    return view_month_test_written(SHEET_FIRST);
}

static void t_only_costs_missing_can_become_less(ctest_t *test) {
    CHECK(test, view_month_test_says(sheet_test_doubt(false, true, true), "known so far, it can become less"));
}

static void t_income_missing_can_still_change(ctest_t *test) {
    CHECK(test, view_month_test_says(sheet_test_doubt(true, false, true), "known so far, it can still change"));
    CHECK(test, view_month_test_says(sheet_test_doubt(true, true, false), "known so far, it can still change"));
}

static void t_income_and_costs_missing_can_still_change(ctest_t *test) {
    const char *json = sheet_test_doubt(false, false, true);
    CHECK(test, view_month_test_says(json, "known so far, it can still change"));
    CHECK(test, !view_month_test_says(json, "become less"));
}

static void t_every_column_is_about_pay(ctest_t *test) {
    uint32_t index = 0;
    while (index < view_month_sheet_table.column_count) {
        CHECK_EQ_U64(test, view_month_sheet_table.columns[index].class, ROWS_CLASS_PAY);
        index++;
    }
}

static void t_the_module_reads_handles_and_stores_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, view_month_module.handler_count, 0);
    CHECK_EQ_U64(test, view_month_module.read_count, 0);
    CHECK_EQ_U64(test, view_month_module.selector_count, 0);
    CHECK_EQ_U64(test, view_month_module.slot_count, 0);
    CHECK_EQ_U64(test, view_month_module.state_bytes, 0);
}

static void t_refused_reads(ctest_t *test) {
    view_month_test_reset(SHEET_FIRST);
    view_month_sheet_read read = {.book = view_month_test_book(), .venue = view_month_test_venue(),
                                  .month = view_month_test_month(), .first = SHEET_FIRST};
    unsigned char place[8] = {0};
    uint32_t bytes = 99;
    CHECK(test, !view_month_sheet_collect(NULL, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    bytes = 99;
    CHECK(test, !view_month_sheet_collect(&read, NULL, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    bytes = 99;
    CHECK(test, !view_month_sheet_collect(&read, place, sizeof place, NULL));
    read.book = NULL;
    bytes = 99;
    CHECK(test, !view_month_sheet_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.book = view_month_test_book();
    read.venue = NULL;
    bytes = 99;
    CHECK(test, !view_month_sheet_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.venue = view_month_test_venue();
    read.month = NULL;
    bytes = 99;
    CHECK(test, !view_month_sheet_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static void t_a_first_out_of_range_is_refused(ctest_t *test) {
    bool accepted = true;
    sheet_test_picture();
    uint32_t bytes = 0;
    bytes = view_month_test_collect(10957, &accepted);
    CHECK(test, accepted);
    CHECK(test, bytes > 0);
    bytes = view_month_test_collect(47481, &accepted);
    CHECK(test, accepted);
    CHECK(test, bytes > 0);
    bytes = view_month_test_collect(10956, &accepted);
    CHECK(test, !accepted);
    CHECK_EQ_U64(test, bytes, 0);
    bytes = view_month_test_collect(47482, &accepted);
    CHECK(test, !accepted);
    CHECK_EQ_U64(test, bytes, 0);
}

static void sheet_test_accented_name(char place[48]) {
    uint32_t index = 0;
    while (index < 24) {
        place[index * 2u] = '\xC3';
        place[index * 2u + 1u] = '\xA9';
        index++;
    }
}

static void t_a_name_of_48_bytes_stands_whole(ctest_t *test) {
    char name[48];
    char expected[64] = "\"name\":\"";
    costs_month *month;
    const char *json;
    sheet_test_picture();
    sheet_test_accented_name(name);
    month = view_month_test_month();
    month->row[0].line = 1;
    view_month_test_line_name(1, name, 48);
    (void)memcpy(expected + 8, name, 48);
    expected[56] = '\"';
    expected[57] = '\0';
    json = view_month_test_written(SHEET_FIRST);
    CHECK(test, view_month_test_says(json, expected));
}

static void sheet_test_big_name(char *place, char fill) {
    uint32_t index = 0;
    while (index < MONEY_COSTS_NAME_MAX) {
        place[index] = fill;
        index++;
    }
    place[MONEY_COSTS_NAME_MAX] = '\0';
}

static void sheet_test_big_event(char *place) {
    uint32_t index = 0;
    while (index < MONEY_VENUE_TEXT) {
        place[index] = 'E';
        index++;
    }
    place[MONEY_VENUE_TEXT] = '\0';
}

static void sheet_test_fill_big_book(costs_month *month, const char *name) {
    uint32_t index = 0;
    while (index < COSTS_LINES_CAP) {
        uint32_t line = view_month_test_line(name, MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
        month->row[index] = (costs_night_row){.line = line, .cents = INT64_MAX, .known = true, .estimated = true,
                                              .from = COSTS_FROM_BILL};
        month->below[index] = (costs_month_below){.cents = INT64_MAX, .line = line, .known = true};
        index++;
    }
    month->n_rows = COSTS_LINES_CAP;
    month->n_below = COSTS_LINES_CAP;
}

static void sheet_test_fill_big_nights(costs_month *month, const char *event_name) {
    uint32_t index = 0;
    while (index < COSTS_MONTH_NIGHTS_CAP) {
        int32_t day = SHEET_JAN15 + (int32_t)index;
        month->night[index] = (costs_month_night){.final = true, .gross_cents = INT64_MAX, .net_cents = INT64_MAX,
                                                  .cost_cents = INT64_MAX, .left_cents = INT64_MAX, .day = day,
                                                  .income_state = COSTS_NIGHT_SALES_KNOWN, .left_known = true,
                                                  .estimated = true, .took_place = true};
        view_month_test_event((uint8_t)(index * 2u + 1u), day, event_name);
        view_month_test_event((uint8_t)(index * 2u + 2u), day, event_name);
        index++;
    }
    month->n_nights = COSTS_MONTH_NIGHTS_CAP;
    month->n_with_income = COSTS_MONTH_NIGHTS_CAP;
    month->n_to_come = COSTS_MONTH_NIGHTS_CAP;
    month->n_incomplete = COSTS_MONTH_NIGHTS_CAP;
    month->gaps = COSTS_MONTH_GAP_LIMIT | COSTS_MONTH_GAP_OVERFLOW;
}

static void sheet_test_big_month(void) {
    char name[MONEY_COSTS_NAME_MAX + 1];
    char event_name[MONEY_VENUE_TEXT + 1];
    costs_month *month;
    view_month_test_reset(SHEET_FIRST);
    month = view_month_test_month();
    sheet_test_big_name(name, 'N');
    sheet_test_big_event(event_name);
    sheet_test_fill_big_book(month, name);
    sheet_test_fill_big_nights(month, event_name);
    month->goods = (costs_month_goods){.net_cents = INT64_MAX, .nights_without = UINT32_MAX,
                                       .items_without_price = UINT32_MAX, .products_without_recipe = UINT32_MAX,
                                       .units_sold = UINT32_MAX, .units_covered = UINT32_MAX - 1u,
                                       .known = true};
    month->gross_cents = INT64_MAX;
    month->net_cents = INT64_MAX;
    month->night_cents = INT64_MAX;
    month->month_cents = INT64_MAX;
    month->left_cents = INT64_MAX;
    month->tip_cents = INT64_MAX;
    month->estimated = true;
    month->open = true;
}

static void t_the_largest_reply_fits(ctest_t *test) {
    bool accepted = false;
    uint32_t bytes = 0;
    const char *json;
    sheet_test_big_month();
    bytes = view_month_test_collect(SHEET_FIRST, &accepted);
    CHECK(test, accepted);
    CHECK(test, bytes > 0 && bytes <= 65488);
    json = view_month_test_written(SHEET_FIRST);
    CHECK(test, view_month_test_says(json, "\"id\":\"2027-01\""));
    printf("largest reply bytes %u\n", bytes);
}

CTEST_SUITE("view_month_sheet",
            {"only_costs_missing_can_become_less", t_only_costs_missing_can_become_less},
            {"income_missing_can_still_change", t_income_missing_can_still_change},
            {"income_and_costs_missing_can_still_change", t_income_and_costs_missing_can_still_change},
            {"the_month_of_the_picture", t_the_month_of_the_picture},
            {"every_column_is_about_pay", t_every_column_is_about_pay},
            {"the_module_reads_handles_and_stores_nothing", t_the_module_reads_handles_and_stores_nothing},
            {"refused_reads", t_refused_reads},
            {"a_first_out_of_range_is_refused", t_a_first_out_of_range_is_refused},
            {"a_name_of_48_bytes_stands_whole", t_a_name_of_48_bytes_stands_whole},
            {"the_largest_reply_fits", t_the_largest_reply_fits})
