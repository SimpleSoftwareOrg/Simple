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

static void sheet_test_check_month(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "{\"id\":\"2027-01\",\"month_day\":\"2027-01-01\",\"begun\":true,\"so_far\":true,\"empty\":false,"
                                           "\"reckoned\":true,\"known\":true,\"whole\":false,\"income_whole\":true,\"estimated\":true,\"beyond\":false,"));
    CHECK(test, view_month_test_says(json, "\"gross_cents\":2964000,\"net_cents\":2470000,\"tips_cents\":121240,\"nights_cents\":925600,"
                                           "\"month_cents\":654000,\"later_cents\":0,\"later_below_cents\":0,\"cost_cents\":2010600,"));
    CHECK(test, view_month_test_says(json, "\"nights_count\":7,\"income_nights_count\":7,\"to_come_count\":0,\"open_count\":0,"
                                           "\"incomplete_count\":1,\"unknown_count\":0,\"month_estimated\":true,"));
    CHECK(test, view_month_test_says(json, "\"goods_cents\":431000,\"goods_whole\":false,\"sold_count\":1920,\"covered_count\":1874,"
                                           "\"no_price_count\":3,\"no_recipe_count\":0,\"uncounted_count\":0,\"further_count\":0,"));
    CHECK(test, view_month_test_says(json, "\"unfinished\":[{\"night_day\":\"2027-01-14\",\"why\":\"costs\",\"missing_count\":2}]"));
    CHECK(test, view_month_test_says(json, "\"sides\":[{\"id\":\"before\",\"side\":\"before\",\"month_day\":\"2026-12-31\","
                                           "\"to_month\":\"money_month:2026-12\"}]"));
}

static void sheet_test_check_lines(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "{\"name\":\"Rent\",\"result\":\"cost\",\"estimated\":false,\"source\":\"rate\",\"cents\":500000,\"why\":null}"));
    CHECK(test, view_month_test_says(json, "{\"name\":\"Power\",\"result\":\"cost\",\"estimated\":true,\"source\":\"rate\",\"cents\":62000,\"why\":null}"));
    CHECK(test, view_month_test_says(json, "{\"name\":\"Repairs fund\","
                                           "\"result\":\"aside\",\"estimated\":false,\"source\":\"rate\",\"cents\":50000,\"why\":null}"));
    CHECK(test, view_month_test_says(json, "{\"name\":\"Ice machine\","
                                           "\"result\":\"once\",\"estimated\":false,\"source\":\"rate\",\"cents\":24000,\"why\":null}"));
    CHECK(test, view_month_test_says(json, "{\"name\":\"Insurance\","
                                           "\"result\":\"cost\",\"estimated\":false,\"source\":\"bill\",\"cents\":18000,\"why\":null}"));
    CHECK(test, view_month_test_says(json, "\"more\":[],\"below\":[{\"name\":\"Kitchen equipment\",\"cents\":190000}],\"more_below\":[]"));
}

static void sheet_test_check_nights(ctest_t *test, const char *json) {
    CHECK(test, view_month_test_says(json, "{\"id\":\"2027-01-14\",\"to_night\":\"money_night:2027-01-14\",\"night_day\":\"2027-01-14\",\"took_place\":true,"
                                           "\"events_count\":1,\"event\":\"Jazz Night\",\"gross_cents\":600000,\"net_cents\":400000,\"final\":true,"
                                           "\"cost_cents\":100000,\"costs\":\"part\",\"second_event\":null}"));
    CHECK(test, view_month_test_says(json, "\"events_count\":0,\"gross_cents\":600000,\"net_cents\":500000,\"final\":true,\"cost_cents\":100000,"
                                           "\"costs\":\"known\",\"event\":null,\"second_event\":null}"));
}

static void t_the_month_of_the_picture(ctest_t *test) {
    sheet_test_picture();
    const char *json = view_month_test_written(SHEET_FIRST);
    sheet_test_check_month(test, json);
    sheet_test_check_lines(test, json);
    sheet_test_check_nights(test, json);
}

static void t_every_column_is_a_fact(ctest_t *test) {
    CHECK(test, rows_table_facts(&view_month_sheet_table));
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
    CHECK(test, view_month_test_says(sheet_test_doubt(false, true, true), "\"so_far\":false,\"empty\":false,\"reckoned\":true,\"known\":true,"
                                                                          "\"whole\":false,\"income_whole\":true,"));
}

static void t_income_missing_can_still_change(ctest_t *test) {
    CHECK(test, view_month_test_says(sheet_test_doubt(true, false, true), "\"whole\":false,\"income_whole\":false,"));
    const char *json = sheet_test_doubt(true, true, false);
    CHECK(test, view_month_test_says(json, "\"so_far\":true,") && view_month_test_says(json, "\"whole\":true,\"income_whole\":true,"));
    CHECK(test, view_month_test_says(json, "\"open_count\":1,\"open_day\":\"2027-01-14\","));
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
            {"every_column_is_a_fact", t_every_column_is_a_fact},
            {"the_month_of_the_picture", t_the_month_of_the_picture},
            {"every_column_is_about_pay", t_every_column_is_about_pay},
            {"the_module_reads_handles_and_stores_nothing", t_the_module_reads_handles_and_stores_nothing},
            {"refused_reads", t_refused_reads},
            {"a_first_out_of_range_is_refused", t_a_first_out_of_range_is_refused},
            {"a_name_of_48_bytes_stands_whole", t_a_name_of_48_bytes_stands_whole},
            {"the_largest_reply_fits", t_the_largest_reply_fits})
