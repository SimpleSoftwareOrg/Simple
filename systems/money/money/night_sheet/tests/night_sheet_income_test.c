#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/night_sheet/tests/night_sheet_kit.h"

static const kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};

static const char *income(int32_t night) {
    night_sheet_read read = kit_asked(night);
    return kit_income(&read);
}

static void t_a_final_night_says_what_came_in_and_from_where(ctest_t *test) {
    kit_reset();
    (void)kit_night(KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    kit_taken_up_to(KIT_NIGHT);
    kit_terminal(KIT_NIGHT, 4800);
    CHECK_EQ_STR(test, income(KIT_NIGHT),
                 "{\"id\":\"2027-01-16\",\"day_words\":\"Sat 16 Jan\","
                 "\"total\":[{\"amount\":\"4,310.50\xC2\xA0\xE2\x82\xAC\",\"text\":\"Income, VAT included. All receipts are in.\"}],"
                 "\"parts\":[{\"name\":\"Bar\",\"amount\":\"2,905.00\xC2\xA0\xE2\x82\xAC\"},{\"name\":\"Door\",\"amount\":\"1,405.50\xC2\xA0\xE2\x82\xAC\"}],"
                 "\"paid\":[{\"text\":\"Paid in cash 1,422.50\xC2\xA0\xE2\x82\xAC, by card 3,100.00\xC2\xA0\xE2\x82\xAC, tips included\"}],"
                 "\"tips\":[{\"name\":\"Tips at the till\",\"amount\":\"212.00\xC2\xA0\xE2\x82\xAC\"},"
                 "{\"name\":\"Tips on the card terminal\",\"amount\":\"48.00\xC2\xA0\xE2\x82\xAC\"}],\"notes\":[]}");
}

static void t_a_running_night_says_so_and_counts_what_is_open(ctest_t *test) {
    const kit_money other = {.bar = 1000, .door = 500, .other_register = 250, .cash = 750, .card = 1000, .other_pay = 100, .tip = 100};
    kit_reset();
    money_sales_shared_night *record = kit_night(KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &other);
    record->open = 3;
    record->open_cents = 4100;
    const char *json = income(KIT_NIGHT);
    CHECK(test, kit_says(json, "Income so far, VAT included. Not all receipts are in yet."));
    CHECK(test, kit_says(json, "\"amount\":\"17.50\xC2\xA0\xE2\x82\xAC\","));
    CHECK(test, kit_says(json, "{\"name\":\"Other tills\",\"amount\":\"2.50\xC2\xA0\xE2\x82\xAC\"}"));
    CHECK(test, kit_says(json, "by card 10.00\xC2\xA0\xE2\x82\xAC, otherwise 1.00\xC2\xA0\xE2\x82\xAC, tips included"));
    CHECK(test, kit_says(json, "\"3 receipts are still open, 41.00\xC2\xA0\xE2\x82\xAC.\""));
    record->open = 1;
    CHECK(test, kit_says(income(KIT_NIGHT), "\"1 receipt is still open, 41.00\xC2\xA0\xE2\x82\xAC.\""));
}

static void t_a_night_of_totals_knows_bar_and_door_only(ctest_t *test) {
    const kit_money totals = {.bar = 100000, .door = 50000};
    kit_reset();
    (void)kit_night(KIT_NIGHT, MONEY_SOURCE_TOTALS, &totals);
    const char *json = income(KIT_NIGHT);
    CHECK(test, kit_says(json, "\"amount\":\"1,500.00\xC2\xA0\xE2\x82\xAC\",\"text\":\"Income, VAT included. Only bar and door are known for this night.\""));
    CHECK(test, kit_says(json, "\"parts\":[{\"name\":\"Bar\",\"amount\":\"1,000.00\xC2\xA0\xE2\x82\xAC\"},"
                               "{\"name\":\"Door\",\"amount\":\"500.00\xC2\xA0\xE2\x82\xAC\"}]"));
    CHECK(test, kit_says(json, "\"paid\":[],\"tips\":[],\"notes\":[{\"text\":\"Tips are not known for this night.\"}]"));
}

static void t_nothing_known_is_not_nought(ctest_t *test) {
    kit_reset();
    night_sheet_read read = kit_asked(KIT_NIGHT);
    CHECK(test, kit_says(kit_income(&read), "\"total\":[],\"parts\":[],\"paid\":[],\"tips\":[],"
                                            "\"notes\":[{\"text\":\"No income is known for this night.\"}]"));
    read.now_utc = 0;
    CHECK(test, kit_says(kit_income(&read), "\"notes\":[{\"text\":\"The night has not begun.\"}]"));
}

static void t_tips_of_nought_are_a_true_nought(ctest_t *test) {
    const kit_money none = {.bar = 100, .cash = 100};
    kit_reset();
    (void)kit_night(KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &none);
    kit_terminal(KIT_NIGHT, 0);
    CHECK(test, kit_says(income(KIT_NIGHT), "\"tips\":[{\"name\":\"Tips at the till\",\"amount\":\"0.00\xC2\xA0\xE2\x82\xAC\"}]"));
}

static void t_stored_figures_may_be_anything(ctest_t *test) {
    const kit_money huge = {.bar = INT64_MAX, .door = INT64_MAX, .other_register = 5000 - INT64_MAX, .cash = INT64_MIN,
                            .card = INT64_MAX, .tip = INT64_MIN};
    kit_reset();
    (void)kit_night(KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &huge);
    CHECK(test, kit_says(income(KIT_NIGHT), "\"total\":[{\"amount\":\"50.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, kit_says(income(KIT_NIGHT), "\"amount\":\"BROKEN\""));
}

static void t_a_missing_state_a_wrong_night_and_no_room_refuse(ctest_t *test) {
    unsigned char place[16];
    uint32_t bytes = 7;
    kit_reset();
    night_sheet_read read = kit_asked(KIT_NIGHT);
    CHECK(test, !night_sheet_income_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.sales = NULL;
    CHECK_EQ_STR(test, kit_income(&read), "refused");
    read = kit_asked(KIT_NIGHT);
    read.bank = NULL;
    CHECK_EQ_STR(test, kit_income(&read), "refused");
    CHECK_EQ_STR(test, income(NIGHT_SHEET_NIGHT_MIN - 1), "refused");
    CHECK_EQ_STR(test, income(NIGHT_SHEET_NIGHT_MAX + 1), "refused");
    CHECK(test, !night_sheet_income_collect(NULL, place, sizeof place, &bytes));
}

static void t_every_income_column_is_money(ctest_t *test) {
    for (uint32_t index = 0; index < night_sheet_income_table.column_count; index++) {
        CHECK_EQ_U64(test, night_sheet_income_table.columns[index].class, ROWS_CLASS_MONEY);
    }
    CHECK(test, rows_table_sound(&night_sheet_income_table));
}

CTEST_SUITE("night_sheet_income",
            {"a_final_night_says_what_came_in_and_from_where", t_a_final_night_says_what_came_in_and_from_where},
            {"a_running_night_says_so_and_counts_what_is_open", t_a_running_night_says_so_and_counts_what_is_open},
            {"a_night_of_totals_knows_bar_and_door_only", t_a_night_of_totals_knows_bar_and_door_only},
            {"nothing_known_is_not_nought", t_nothing_known_is_not_nought},
            {"tips_of_nought_are_a_true_nought", t_tips_of_nought_are_a_true_nought},
            {"stored_figures_may_be_anything", t_stored_figures_may_be_anything},
            {"a_missing_state_a_wrong_night_and_no_room_refuse", t_a_missing_state_a_wrong_night_and_no_room_refuse},
            {"every_income_column_is_money", t_every_income_column_is_money})
