#include <stdint.h>

#include "ctest/ctest.h"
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
                 "\"notes\":[{\"text\":\"For the staff, not in the income.\"}]}");
}

static void t_a_running_night_says_so_and_counts_what_is_open(ctest_t *test) {
    const sheet_kit_money other = {.bar = 1000, .door = 500, .other_register = 250, .cash = 750, .card = 1000, .other_pay = 100, .tip = 100};
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &other);
    record->open = 3;
    record->open_cents = 4100;
    const char *json = income(SHEET_KIT_NIGHT);
    CHECK(test, sheet_kit_says(json, "Income so far, VAT included. Not all receipts are in yet."));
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

CTEST_SUITE("view_money_sheet",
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
            {"every_column_is_money_and_none_tells_a_cost_or_a_pay", t_every_column_is_money_and_none_tells_a_cost_or_a_pay})
