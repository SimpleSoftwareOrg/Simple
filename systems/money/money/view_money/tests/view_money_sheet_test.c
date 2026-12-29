#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/tests/view_money_sheet_kit.h"

static const sheet_kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};

static const char *income(int32_t night) {
    view_money_sheet_read read = sheet_kit_asked(night);
    return sheet_kit_written(&read);
}

static const char *tips(int32_t night) {
    view_money_sheet_read read = sheet_kit_asked(night);
    return sheet_kit_tips(&read);
}

static money_sales_shared_night *an_evening(uint8_t source, bool taken) {
    sheet_kit_reset();
    if (taken) sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    return sheet_kit_night(SHEET_KIT_NIGHT, source, &evening);
}

static const char FINAL_NIGHT[] =
    "{\"id\":\"2027-01-16\",\"night_day\":\"2027-01-16\",\"source\":\"receipts\",\"final\":true,\"begun\":true,\"over\":true,\"end_day\":\"2027-01-17\","
    "\"bar_cents\":290500,\"door_cents\":140550,\"other_cents\":0,\"cash_cents\":142250,\"card_cents\":310000,\"other_paid_cents\":0,"
    "\"till_tip_cents\":21200,\"terminal_tip_cents\":4800,\"terminal_final\":true,\"open_count\":0,\"open_paid_cents\":0,\"refused_count\":0,"
    "\"costs_here\":false,\"to_costs\":null,\"to_sold\":null}";

static void t_a_final_night_gives_what_came_in_and_how_it_was_paid(ctest_t *test) {
    (void)an_evening(MONEY_SOURCE_RECEIPTS, true);
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
    CHECK_EQ_STR(test, income(SHEET_KIT_NIGHT), FINAL_NIGHT);
}

static const char *ways(uint8_t source, bool costs_here, bool to_costs) {
    if (source == MONEY_SOURCE_NONE) sheet_kit_reset();
    else (void)an_evening(source, false);
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    read.costs_here = costs_here;
    read.to_costs = to_costs;
    read.to_sold = true;
    return sheet_kit_written(&read);
}

static void t_the_ways_stand_only_when_asked_for(ctest_t *test) {
    (void)an_evening(MONEY_SOURCE_RECEIPTS, false);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"costs_here\":false,") &&
                sheet_kit_says(income(SHEET_KIT_NIGHT), "\"to_costs\":null,\"to_sold\":null"));
    CHECK(test, sheet_kit_says(ways(MONEY_SOURCE_RECEIPTS, false, false), "\"to_sold\":\"money_night:2027-01-16\""));
    CHECK(test, sheet_kit_says(ways(MONEY_SOURCE_RECEIPTS, true, false), "\"costs_here\":true,\"to_sold\":\"sold_night:2027-01-16\""));
    CHECK(test, sheet_kit_says(ways(MONEY_SOURCE_RECEIPTS, false, true), "\"to_costs\":\"money_night:2027-01-16\",\"to_sold\":\"sold_night:2027-01-16\""));
}

static void t_the_way_to_what_was_sold_needs_receipts(ctest_t *test) {
    CHECK(test, sheet_kit_says(ways(MONEY_SOURCE_TOTALS, false, false), "\"to_sold\":null"));
    CHECK(test, sheet_kit_says(ways(MONEY_SOURCE_NONE, false, false), "\"to_sold\":null"));
}

static void t_a_running_night_is_not_final_and_counts_what_is_open(ctest_t *test) {
    money_sales_shared_night *record = an_evening(MONEY_SOURCE_RECEIPTS, false);
    record->open = 3;
    record->open_cents = 4100;
    record->refused = 2;
    record->other_reg_cents = 250;
    record->other_pay_cents = 100;
    const char *json = income(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(json, "\"source\":\"receipts\",\"final\":false,"));
    CHECK(test, sheet_kit_says(json, "\"other_cents\":250,") && sheet_kit_says(json, "\"other_paid_cents\":100,"));
    CHECK(test, sheet_kit_says(json, "\"open_count\":3,\"open_paid_cents\":4100,\"refused_count\":2,"));
}

static void t_a_final_night_can_have_an_open_receipt(ctest_t *test) {
    an_evening(MONEY_SOURCE_RECEIPTS, true)->open = 1;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"final\":true,") && sheet_kit_says(income(SHEET_KIT_NIGHT), "\"open_count\":1,"));
}

static void t_tips_of_the_terminal_are_known_so_far_or_not_known(ctest_t *test) {
    (void)an_evening(MONEY_SOURCE_RECEIPTS, true);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"terminal_tip_cents\":null"));
    CHECK(test, sheet_kit_says(tips(SHEET_KIT_NIGHT), "\"till_tip_cents\":21200,") && sheet_kit_says(tips(SHEET_KIT_NIGHT), "\"terminal_tip_cents\":null"));
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"terminal_tip_cents\":4800,\"terminal_final\":true"));
    CHECK_EQ_STR(test, tips(SHEET_KIT_NIGHT), "{\"id\":\"2027-01-16\",\"night_day\":\"2027-01-16\",\"source\":\"receipts\",\"final\":true,"
                                              "\"till_tip_cents\":21200,\"terminal_tip_cents\":4800,\"terminal_final\":true}");
    sheet_kit_bank()->taken_up_to_utc = 0;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"terminal_tip_cents\":4800,\"terminal_final\":false"));
}

static void t_the_tips_of_a_running_night_are_not_final(ctest_t *test) {
    (void)an_evening(MONEY_SOURCE_RECEIPTS, false);
    CHECK(test, sheet_kit_says(tips(SHEET_KIT_NIGHT), "\"final\":false,\"till_tip_cents\":21200"));
}

static void t_a_night_of_totals_knows_bar_and_door_only(ctest_t *test) {
    (void)an_evening(MONEY_SOURCE_TOTALS, false);
    const char *json = income(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(json, "\"source\":\"totals\",\"final\":true,"));
    CHECK(test, sheet_kit_says(json, "\"bar_cents\":290500,\"door_cents\":140550,\"other_cents\":0,"));
    CHECK(test, sheet_kit_says(json, "\"cash_cents\":null,\"card_cents\":null,\"other_paid_cents\":null,\"till_tip_cents\":null"));
}

static void t_nothing_known_is_not_nought(ctest_t *test) {
    sheet_kit_reset();
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"begun\":true,") && !view_money_sheet_is_before(&read));
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"source\":null,\"bar_cents\":null,\"door_cents\":null,\"other_cents\":null"));
    read.now_utc = 0;
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"begun\":false,") && view_money_sheet_is_before(&read));
    read.left_out = true;
    CHECK_EQ_STR(test, sheet_kit_written(&read), "no row");
}

static void t_tips_of_nought_are_a_true_nought(ctest_t *test) {
    an_evening(MONEY_SOURCE_RECEIPTS, true)->tip_cents = 0;
    sheet_kit_terminal(SHEET_KIT_NIGHT, 0);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"till_tip_cents\":0,\"terminal_tip_cents\":0,"));
}

static void t_a_figure_past_what_a_screen_reckons_is_refused(ctest_t *test) {
    an_evening(MONEY_SOURCE_RECEIPTS, true)->bar_cents = INT64_MAX;
    CHECK_EQ_STR(test, income(SHEET_KIT_NIGHT), "not written");
}

static void t_a_missing_state_a_wrong_night_and_no_room_refuse(ctest_t *test) {
    unsigned char place[16];
    uint32_t bytes = 7;
    sheet_kit_reset();
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    CHECK(test, !view_money_sheet_night_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.sales = NULL;
    CHECK_EQ_STR(test, sheet_kit_written(&read), "refused");
    read = sheet_kit_asked(SHEET_KIT_NIGHT);
    read.bank = NULL;
    CHECK_EQ_STR(test, sheet_kit_written(&read), "refused");
    CHECK_EQ_STR(test, income(VIEW_MONEY_SHEET_NIGHT_MIN - 1), "refused");
    CHECK_EQ_STR(test, income(VIEW_MONEY_SHEET_NIGHT_MAX + 1), "refused");
    CHECK(test, !view_money_sheet_night_collect(NULL, place, sizeof place, &bytes));
}

static void t_every_column_is_a_fact_and_none_of_the_income_tells_a_pay(ctest_t *test) {
    for (uint32_t index = 0; index < view_money_sheet_night_table.column_count; index++) {
        CHECK_EQ_U64(test, view_money_sheet_night_table.columns[index].class, ROWS_CLASS_MONEY);
    }
    CHECK(test, rows_table_sound(&view_money_sheet_night_table) && rows_table_facts(&view_money_sheet_night_table));
    CHECK(test, rows_table_sound(&view_money_sheet_tips_table) && rows_table_facts(&view_money_sheet_tips_table));
}

typedef struct noon_case {
    int32_t night;
    int64_t noon_utc;
    const char *end_day;
} noon_case;

static const noon_case noons[] = {
    {SHEET_KIT_NIGHT, INT64_C(1800180000), "\"end_day\":\"2027-01-17\""}, {20904, INT64_C(1806224400), "\"end_day\":\"2027-03-28\""},
    {21121, INT64_C(1824976800), "\"end_day\":\"2027-10-31\""},          {20849, INT64_C(1801476000), "\"end_day\":\"2027-02-01\""},
    {20818, INT64_C(1798797600), "\"end_day\":\"2027-01-01\""},
};

static const char *income_at(int32_t night, int64_t now_utc) {
    view_money_sheet_read read = sheet_kit_asked(night);
    read.now_utc = now_utc;
    return sheet_kit_written(&read);
}

static void t_the_noon_that_ends_a_night_keeps_over_the_clock_change(ctest_t *test) {
    for (size_t index = 0; index < sizeof noons / sizeof noons[0]; index++) {
        const noon_case *noon = &noons[index];
        sheet_kit_reset();
        (void)sheet_kit_night(noon->night, MONEY_SOURCE_RECEIPTS, &evening);
        CHECK_EQ_I64(test, eutime_night_start_utc(noon->night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S), noon->noon_utc);
        CHECK(test, sheet_kit_says(income_at(noon->night, noon->noon_utc - 1), "\"over\":false,"));
        CHECK(test, sheet_kit_says(income_at(noon->night, noon->noon_utc), "\"over\":true,"));
        CHECK(test, sheet_kit_says(income_at(noon->night, noon->noon_utc), noon->end_day));
    }
}

static void t_the_receipts_taken_up_to_the_noon_make_a_night_final(ctest_t *test) {
    (void)an_evening(MONEY_SOURCE_RECEIPTS, false);
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT - 1);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"final\":false,"));
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"final\":true,"));
}

CTEST_SUITE("view_money_sheet",
            {"a_final_night_gives_what_came_in_and_how_it_was_paid", t_a_final_night_gives_what_came_in_and_how_it_was_paid},
            {"the_ways_stand_only_when_asked_for", t_the_ways_stand_only_when_asked_for},
            {"the_way_to_what_was_sold_needs_receipts", t_the_way_to_what_was_sold_needs_receipts},
            {"a_running_night_is_not_final_and_counts_what_is_open", t_a_running_night_is_not_final_and_counts_what_is_open},
            {"a_final_night_can_have_an_open_receipt", t_a_final_night_can_have_an_open_receipt},
            {"tips_of_the_terminal_are_known_so_far_or_not_known", t_tips_of_the_terminal_are_known_so_far_or_not_known},
            {"the_tips_of_a_running_night_are_not_final", t_the_tips_of_a_running_night_are_not_final},
            {"a_night_of_totals_knows_bar_and_door_only", t_a_night_of_totals_knows_bar_and_door_only},
            {"nothing_known_is_not_nought", t_nothing_known_is_not_nought},
            {"tips_of_nought_are_a_true_nought", t_tips_of_nought_are_a_true_nought},
            {"a_figure_past_what_a_screen_reckons_is_refused", t_a_figure_past_what_a_screen_reckons_is_refused},
            {"a_missing_state_a_wrong_night_and_no_room_refuse", t_a_missing_state_a_wrong_night_and_no_room_refuse},
            {"every_column_is_a_fact_and_none_of_the_income_tells_a_pay", t_every_column_is_a_fact_and_none_of_the_income_tells_a_pay},
            {"the_noon_that_ends_a_night_keeps_over_the_clock_change", t_the_noon_that_ends_a_night_keeps_over_the_clock_change},
            {"the_receipts_taken_up_to_the_noon_make_a_night_final", t_the_receipts_taken_up_to_the_noon_make_a_night_final})
