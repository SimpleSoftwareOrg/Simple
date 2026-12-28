#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/tests/view_money_sheet_kit.h"

static const sheet_kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};

static const char *income(int32_t night) {
    view_money_sheet_read read = sheet_kit_asked(night);
    return sheet_kit_written(&read);
}

static void t_a_final_night_says_what_came_in_and_from_where(ctest_t *test) {
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
    CHECK_EQ_STR(test, income(SHEET_KIT_NIGHT),
                 "{\"id\":\"2027-01-16\",\"day_words\":\"Sat 16 Jan\","
                 "\"total\":[{\"amount\":\"4,310.50\xC2\xA0\xE2\x82\xAC\",\"text\":\"Income, VAT included. All receipts are in.\"}],"
                 "\"parts\":[{\"name\":\"Bar\",\"amount\":\"2,905.00\xC2\xA0\xE2\x82\xAC\"},{\"name\":\"Door\",\"amount\":\"1,405.50\xC2\xA0\xE2\x82\xAC\"}],"
                 "\"paid\":[{\"text\":\"Paid in cash 1,422.50\xC2\xA0\xE2\x82\xAC, by card 3,100.00\xC2\xA0\xE2\x82\xAC, tips at the till included\"}],"
                 "\"tips\":[{\"name\":\"Tips at the till\",\"amount\":\"212.00\xC2\xA0\xE2\x82\xAC\"},"
                 "{\"name\":\"Tips on the card terminal\",\"amount\":\"48.00\xC2\xA0\xE2\x82\xAC\"}],"
                 "\"notes\":[{\"text\":\"For the staff, not in the income.\"}],\"more\":[]}");
}

static const char WAY_ROW[] =
    "\"more\":[{\"id\":\"2027-01-16\",\"open\":\"money_night:2027-01-16\",\"words\":\"What was sold\"}]}";

static const sheet_kit_money way_evening = {.bar = 1000, .door = 500, .cash = 750, .card = 750};

static const char *way_written(uint8_t source, uint32_t open, uint8_t totals_dropped) {
    sheet_kit_reset();
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    if (source != MONEY_SOURCE_NONE) {
        money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, source, &way_evening);
        record->open = open;
        record->totals_dropped = totals_dropped;
    }
    read.lead = true;
    return sheet_kit_written(&read);
}

static void t_the_way_to_the_money_page_stands_only_when_asked_for(ctest_t *test) {
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &way_evening);
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"more\":[]}"));
    read.lead = true;
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), WAY_ROW));
}

static void t_the_way_stands_only_on_a_night_known_from_receipts(ctest_t *test) {
    CHECK(test, sheet_kit_says(way_written(MONEY_SOURCE_TOTALS, 0, 0), "\"more\":[]}"));
    CHECK(test, sheet_kit_says(way_written(MONEY_SOURCE_NONE, 0, 0), "\"more\":[]}"));
    CHECK(test, sheet_kit_says(way_written(MONEY_SOURCE_RECEIPTS, 2, 0), WAY_ROW));
    CHECK(test, sheet_kit_says(way_written(MONEY_SOURCE_RECEIPTS, 0, 0), WAY_ROW));
    CHECK(test, sheet_kit_says(way_written(MONEY_SOURCE_RECEIPTS, 0, 1), WAY_ROW));
}

static void t_a_running_night_says_so_and_counts_what_is_open(ctest_t *test) {
    const sheet_kit_money other = {.bar = 1000, .door = 500, .other_register = 250, .cash = 750, .card = 1000, .other_pay = 100, .tip = 100};
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &other);
    record->open = 3;
    record->open_cents = 4100;
    const char *json = income(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(json, "Income so far, VAT included. The last receipts have not been fetched yet."));
    CHECK(test, sheet_kit_says(json, "\"amount\":\"17.50\xC2\xA0\xE2\x82\xAC\","));
    CHECK(test, sheet_kit_says(json, "{\"name\":\"Other tills\",\"amount\":\"2.50\xC2\xA0\xE2\x82\xAC\"}"));
    CHECK(test, sheet_kit_says(json, "by card 10.00\xC2\xA0\xE2\x82\xAC, otherwise 1.00\xC2\xA0\xE2\x82\xAC, tips at the till included"));
    CHECK(test, sheet_kit_says(json, "\"3 receipts are still open, 41.00\xC2\xA0\xE2\x82\xAC paid on them so far. They are not in the income.\""));
    record->open = 1;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT),
                               "\"1 receipt is still open, 41.00\xC2\xA0\xE2\x82\xAC paid on it so far. It is not in the income.\""));
}

static void t_an_open_receipt_without_a_payment_shows_no_nought(ctest_t *test) {
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    record->open = 1;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"1 receipt is still open, nothing is paid on it yet. It is not in the income.\""));
    record->open = 2;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"2 receipts are still open, nothing is paid on them yet. They are not in the income.\""));
    CHECK(test, !sheet_kit_says(income(SHEET_KIT_NIGHT), "open, 0.00"));
}

static void t_a_night_that_is_over_with_an_open_receipt_never_says_all_are_in(ctest_t *test) {
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    record->open = 1;
    record->open_cents = 4100;
    const char *json = income(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(json, "Income, VAT included. The night is over, but not every receipt is closed."));
    CHECK(test, sheet_kit_says(json, "1 receipt is still open, 41.00"));
    CHECK(test, !sheet_kit_says(json, "All receipts are in."));
}

static void t_corrections_that_came_too_late_are_named(ctest_t *test) {
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    CHECK(test, !sheet_kit_says(income(SHEET_KIT_NIGHT), "too late"));
    record->refused = 1;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"1 correction came too late and is not counted. The income can be wrong by that.\""));
    record->refused = 2;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"2 corrections came too late and are not counted. The income can be wrong by that.\""));
}

static void t_tips_of_the_terminal_are_known_so_far_or_not_known(ctest_t *test) {
    static const char unknown[] = "Tips on the card terminal are not known for this night.";
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), unknown));
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "{\"name\":\"Tips on the card terminal\",\"amount\":\"48.00"));
    CHECK(test, !sheet_kit_says(income(SHEET_KIT_NIGHT), unknown));
    sheet_kit_bank()->taken_up_to_utc = 0;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "{\"name\":\"Tips on the card terminal so far\",\"amount\":\"48.00"));
}

static void t_tips_are_for_the_staff_wherever_tips_stand(ctest_t *test) {
    static const char staff[] = "\"notes\":[{\"text\":\"For the staff, not in the income.\"}";
    sheet_kit_reset();
    CHECK(test, !sheet_kit_says(income(SHEET_KIT_NIGHT), "For the staff"));
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), staff));
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "No income is known for this night."));
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    record->open = 1;
    record->refused = 1;
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), staff));
}

static void t_a_night_of_totals_knows_bar_and_door_only(ctest_t *test) {
    const sheet_kit_money totals = {.bar = 100000, .door = 50000};
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_TOTALS, &totals);
    const char *json = income(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(json, "\"amount\":\"1,500.00\xC2\xA0\xE2\x82\xAC\",\"text\":\"Income, VAT included. "
                                     "Only bar and door are known for this night.\""));
    CHECK(test, sheet_kit_says(json, "\"parts\":[{\"name\":\"Bar\",\"amount\":\"1,000.00\xC2\xA0\xE2\x82\xAC\"},"
                               "{\"name\":\"Door\",\"amount\":\"500.00\xC2\xA0\xE2\x82\xAC\"}]"));
    CHECK(test, sheet_kit_says(json, "\"paid\":[],\"tips\":[],\"notes\":[{\"text\":\"Tips at the till are not known for this night.\"}]"));
}

static void t_nothing_known_is_not_nought(ctest_t *test) {
    sheet_kit_reset();
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"total\":[],\"parts\":[],\"paid\":[],\"tips\":[],"
                                            "\"notes\":[{\"text\":\"No income is known for this night.\"}]"));
    read.now_utc = 0;
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"notes\":[{\"text\":\"The night has not begun.\"}]"));
    read.before = VIEW_MONEY_SHEET_BEFORE_NOTHING;
    CHECK(test, !sheet_kit_says(sheet_kit_written(&read), "\"notes\"") && !sheet_kit_says(sheet_kit_written(&read), "\"day_words\""));
    read.now_utc = eutime_night_start_utc(SHEET_KIT_NIGHT, MONEY_SALES_SHARED_UTC_OFFSET_S);
    CHECK(test, sheet_kit_says(sheet_kit_written(&read), "\"notes\":[{\"text\":\"No income is known for this night.\"}]"));
}

static void t_costs_so_far_are_one_way_without_a_figure(ctest_t *test) {
    sheet_kit_reset();
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT);
    read.before = VIEW_MONEY_SHEET_BEFORE_COSTS;
    read.now_utc = 0;
    const char *said = sheet_kit_written(&read);
    CHECK(test, sheet_kit_says(said, "\"words\":\"Costs so far\"") && sheet_kit_says(said, "\"open\":\"money_night:"));
    CHECK(test, sheet_kit_says(said, "\"total\":[]") && sheet_kit_says(said, "\"parts\":[]") && sheet_kit_says(said, "\"notes\":[]"));
    CHECK(test, !sheet_kit_says(said, "\xE2\x82\xAC"));
    read.now_utc = eutime_night_start_utc(SHEET_KIT_NIGHT, MONEY_SALES_SHARED_UTC_OFFSET_S);
    CHECK(test, !sheet_kit_says(sheet_kit_written(&read), "Costs so far"));
}

static void t_tips_of_nought_are_a_true_nought(ctest_t *test) {
    const sheet_kit_money none = {.bar = 100, .cash = 100};
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &none);
    sheet_kit_terminal(SHEET_KIT_NIGHT, 0);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"tips\":[{\"name\":\"Tips at the till\",\"amount\":\"0.00\xC2\xA0\xE2\x82\xAC\"},"
                                                         "{\"name\":\"Tips on the card terminal\",\"amount\":\"0.00\xC2\xA0\xE2\x82\xAC\"}]"));
}

static void t_stored_figures_may_be_anything(ctest_t *test) {
    const sheet_kit_money huge = {.bar = INT64_MAX, .door = INT64_MAX, .other_register = 5000 - INT64_MAX, .cash = INT64_MIN,
                            .card = INT64_MAX, .tip = INT64_MIN};
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &huge);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"total\":[{\"amount\":\"50.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), "\"amount\":\"BROKEN\""));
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

static void t_every_column_is_money_and_none_tells_a_cost_or_a_pay(ctest_t *test) {
    for (uint32_t index = 0; index < view_money_sheet_night_table.column_count; index++) {
        CHECK_EQ_U64(test, view_money_sheet_night_table.columns[index].class, ROWS_CLASS_MONEY);
    }
    CHECK(test, rows_table_sound(&view_money_sheet_night_table));
}

static const char fetching[] = "Income so far, VAT included. The last receipts have not been fetched yet.";

static const char *income_at(int32_t night, int64_t now_utc) {
    view_money_sheet_read read = sheet_kit_asked(night);
    read.now_utc = now_utc;
    return sheet_kit_written(&read);
}

static int64_t noon_after(int32_t night) {
    return eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static void check_until(ctest_t *test, int32_t night, int64_t noon_utc, const char *day) {
    char says[160];
    snprintf(says, sizeof says, "Income so far, VAT included. More can come in until 12:00 on %s.", day);
    sheet_kit_reset();
    (void)sheet_kit_night(night, MONEY_SOURCE_RECEIPTS, &evening);
    CHECK(test, sheet_kit_says(income_at(night, noon_utc - 1), says));
    CHECK(test, sheet_kit_says(income_at(night, noon_utc - 39600), says));
    CHECK(test, sheet_kit_says(income_at(night, noon_utc), fetching));
    CHECK(test, !sheet_kit_says(income_at(night, noon_utc), "12:00"));
}

static void t_a_night_that_runs_names_the_noon_that_ends_it(ctest_t *test) {
    check_until(test, SHEET_KIT_NIGHT, noon_after(SHEET_KIT_NIGHT), "Sunday 17 January");
    CHECK(test, sheet_kit_says(income_at(SHEET_KIT_NIGHT, noon_after(SHEET_KIT_NIGHT) + 1), fetching));
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT - 1);
    CHECK(test, sheet_kit_says(income_at(SHEET_KIT_NIGHT, noon_after(SHEET_KIT_NIGHT) + 3600), fetching));
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    const char *json = income_at(SHEET_KIT_NIGHT, noon_after(SHEET_KIT_NIGHT));
    CHECK(test, sheet_kit_says(json, "Income, VAT included. All receipts are in."));
    CHECK(test, !sheet_kit_says(json, "so far"));
}

static void t_the_noon_keeps_its_words_over_the_clock_change(ctest_t *test) {
    check_until(test, 20904, INT64_C(1806224400), "Sunday 28 March");
    check_until(test, 21121, INT64_C(1824976800), "Sunday 31 October");
}

static void t_the_day_after_the_last_of_a_month_and_a_year(ctest_t *test) {
    check_until(test, 20849, noon_after(20849), "Monday 1 February");
    check_until(test, 20818, noon_after(20818), "Friday 1 January");
}

static void t_a_running_night_of_totals_says_neither(ctest_t *test) {
    const sheet_kit_money totals = {.bar = 100000, .door = 50000};
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_TOTALS, &totals);
    const char *json = income_at(SHEET_KIT_NIGHT, noon_after(SHEET_KIT_NIGHT) - 1);
    CHECK(test, sheet_kit_says(json, "Only bar and door are known for this night."));
    CHECK(test, !sheet_kit_says(json, "so far"));
    CHECK(test, sheet_kit_says(json, "\"paid\":[]"));
}

static void check_paid(ctest_t *test, const sheet_kit_money *money, const char *words) {
    char says[200];
    snprintf(says, sizeof says, "\"paid\":[{\"text\":\"%s\"}]", words);
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, money);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT), says));
}

typedef struct paid_case {
    sheet_kit_money money;
    const char *words;
} paid_case;

static const paid_case running_paid[] = {
    {{.bar = 4800, .card = 4800}, "Nothing paid in cash so far, by card 48.00\xC2\xA0\xE2\x82\xAC, tips at the till included"},
    {{.bar = 0}, "Nothing paid so far"},
    {{.bar = 1200, .other_pay = 1200},
     "Nothing paid in cash or by card so far, otherwise 12.00\xC2\xA0\xE2\x82\xAC, tips at the till included"},
    {{.bar = 1200, .cash = 1200},
     "Paid in cash 12.00\xC2\xA0\xE2\x82\xAC, by card 0.00\xC2\xA0\xE2\x82\xAC, tips at the till included"},
};

static void t_a_running_night_without_cash_says_nothing_yet(ctest_t *test) {
    for (size_t index = 0; index < sizeof running_paid / sizeof running_paid[0]; index++) {
        check_paid(test, &running_paid[index].money, running_paid[index].words);
    }
}

static void t_a_final_night_without_cash_shows_the_nought(ctest_t *test) {
    const sheet_kit_money none = {.bar = 0};
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &none);
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(income(SHEET_KIT_NIGHT),
                               "\"paid\":[{\"text\":\"Paid in cash 0.00\xC2\xA0\xE2\x82\xAC, by card 0.00\xC2\xA0\xE2\x82\xAC, tips at the till included\"}]"));
}

CTEST_SUITE("view_money_sheet",
            {"costs_so_far", t_costs_so_far_are_one_way_without_a_figure},
            {"the_way_to_the_money_page_stands_only_when_asked_for", t_the_way_to_the_money_page_stands_only_when_asked_for},
            {"the_way_stands_only_on_a_night_of_receipts", t_the_way_stands_only_on_a_night_known_from_receipts},
            {"a_final_night_says_what_came_in_and_from_where", t_a_final_night_says_what_came_in_and_from_where},
            {"a_running_night_says_so_and_counts_what_is_open", t_a_running_night_says_so_and_counts_what_is_open},
            {"an_open_receipt_without_a_payment_shows_no_nought", t_an_open_receipt_without_a_payment_shows_no_nought},
            {"a_night_that_is_over_with_an_open_receipt_never_says_all_are_in", t_a_night_that_is_over_with_an_open_receipt_never_says_all_are_in},
            {"corrections_that_came_too_late_are_named", t_corrections_that_came_too_late_are_named},
            {"tips_of_the_terminal_are_known_so_far_or_not_known", t_tips_of_the_terminal_are_known_so_far_or_not_known},
            {"tips_are_for_the_staff_wherever_tips_stand", t_tips_are_for_the_staff_wherever_tips_stand},
            {"a_night_of_totals_knows_bar_and_door_only", t_a_night_of_totals_knows_bar_and_door_only},
            {"nothing_known_is_not_nought", t_nothing_known_is_not_nought},
            {"tips_of_nought_are_a_true_nought", t_tips_of_nought_are_a_true_nought},
            {"stored_figures_may_be_anything", t_stored_figures_may_be_anything},
            {"a_missing_state_a_wrong_night_and_no_room_refuse", t_a_missing_state_a_wrong_night_and_no_room_refuse},
            {"every_column_is_money_and_none_tells_a_cost_or_a_pay", t_every_column_is_money_and_none_tells_a_cost_or_a_pay},
            {"a_night_that_runs_names_the_noon_that_ends_it", t_a_night_that_runs_names_the_noon_that_ends_it},
            {"the_noon_keeps_its_words_over_the_clock_change", t_the_noon_keeps_its_words_over_the_clock_change},
            {"the_day_after_the_last_of_a_month_and_a_year", t_the_day_after_the_last_of_a_month_and_a_year},
            {"a_running_night_of_totals_says_neither", t_a_running_night_of_totals_says_neither},
            {"a_running_night_without_cash_says_nothing_yet", t_a_running_night_without_cash_says_nothing_yet},
            {"a_final_night_without_cash_shows_the_nought", t_a_final_night_without_cash_shows_the_nought})
