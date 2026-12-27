#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/money/night_sheet/tests/night_sheet_kit.h"

#define EURO "\xC2\xA0\xE2\x82\xAC"

static const kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};

static const char *shifts(void) {
    night_sheet_read read = kit_asked(KIT_NIGHT);
    return kit_shifts(&read);
}

static bool club(void) {
    kit_reset();
    (void)kit_night(KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    kit_taken_up_to(KIT_NIGHT);
    return kit_position(KIT_POSITION_BAR, "Bar", 8000) && kit_position(KIT_POSITION_DOOR, "Door", MONEY_VENUE_NO_PAY) &&
           kit_person(KIT_PERSON_IVO, "Ivo Example") && kit_person(KIT_PERSON_MIRA, "Mira Example") && kit_event(1, KIT_NIGHT);
}

static bool put(uint8_t position, uint8_t slot, uint32_t person, int32_t pay) {
    return kit_shift(&(kit_shift_spec){.event = 1, .position = position, .slot = slot, .person = person, .pay_cents = pay});
}

static void t_known_pay_adds_up_and_leaves_a_rest(ctest_t *test) {
    CHECK(test, club() && put(KIT_POSITION_BAR, 1, KIT_PERSON_IVO, KIT_ROW_DEFAULT_PAY));
    CHECK(test, put(KIT_POSITION_BAR, 2, KIT_PERSON_MIRA, 5000) && put(KIT_POSITION_DOOR, 1, KIT_PERSON_MIRA, 0));
    CHECK_EQ_STR(test, shifts(),
                 "{\"id\":\"2027-01-16\",\"day_words\":\"Sat 16 Jan\",\"shifts\":["
                 "{\"position\":\"Bar\",\"person\":\"Ivo Example\",\"time_words\":\"22:00 to 05:00\",\"pay_words\":\"80.00" EURO "\"},"
                 "{\"position\":\"Bar\",\"person\":\"Mira Example\",\"time_words\":\"22:00 to 05:00\",\"pay_words\":\"50.00" EURO "\"},"
                 "{\"position\":\"Door\",\"person\":\"Mira Example\",\"time_words\":\"22:00 to 05:00\",\"pay_words\":\"0.00" EURO "\"}],"
                 "\"total\":[{\"name\":\"Pay of the shifts\",\"amount\":\"130.00" EURO "\"}],"
                 "\"remains\":[{\"name\":\"Remains after pay\",\"amount\":\"4,180.50" EURO "\",\"text\":\"Before goods, rent and VAT.\"}],\"notes\":[]}");
}

static void t_a_pay_that_is_not_known_leaves_no_rest(ctest_t *test) {
    CHECK(test, club() && put(KIT_POSITION_BAR, 1, KIT_PERSON_IVO, KIT_ROW_DEFAULT_PAY));
    CHECK(test, put(KIT_POSITION_DOOR, 1, KIT_PERSON_MIRA, KIT_ROW_DEFAULT_PAY));
    const char *json = shifts();
    CHECK(test, kit_says(json, "\"pay_words\":\"not known\""));
    CHECK(test, kit_says(json, "\"total\":[{\"name\":\"Known so far\",\"amount\":\"80.00" EURO "\"}],\"remains\":[]"));
    CHECK(test, kit_says(json, "\"notes\":[{\"text\":\"1 of 2 shifts has no pay.\"}]"));
    CHECK(test, put(KIT_POSITION_DOOR, 2, KIT_PERSON_IVO, KIT_ROW_DEFAULT_PAY));
    CHECK(test, kit_says(shifts(), "\"2 of 3 shifts have no pay.\""));
}

static void t_an_open_place_and_a_dropped_shift_cost_nothing(ctest_t *test) {
    CHECK(test, club() && put(KIT_POSITION_BAR, 1, KIT_PERSON_IVO, 1000) && put(KIT_POSITION_BAR, 2, 0, 9999));
    CHECK(test, put(KIT_POSITION_BAR, 3, KIT_PERSON_MIRA, 700));
    kit_drop(1, KIT_POSITION_BAR, 3);
    const char *json = shifts();
    CHECK_EQ_U64(test, kit_count(json, "\"pay_words\""), 1);
    CHECK(test, kit_says(json, "\"amount\":\"10.00" EURO "\"}]"));
}

static void t_no_person_means_no_pay_is_known(ctest_t *test) {
    CHECK(test, club() && put(KIT_POSITION_BAR, 1, 0, 1000));
    CHECK(test, kit_says(shifts(), "\"shifts\":[],\"total\":[],\"remains\":[],\"notes\":[{\"text\":"
                                   "\"No shifts are entered for this night, so the pay is not known.\"}]"));
}

static void t_the_rest_may_be_negative_and_waits_for_the_receipts(ctest_t *test) {
    CHECK(test, club() && put(KIT_POSITION_BAR, 1, KIT_PERSON_IVO, 500000));
    CHECK(test, kit_says(shifts(), "\"Remains after pay\",\"amount\":\"\xE2\x88\x92" "689.50" EURO "\","));
    kit_sales()->taken_up_to_utc = 0;
    CHECK(test, kit_says(shifts(), "\"remains\":[]"));
    kit_taken_up_to(KIT_NIGHT);
    kit_sales()->n_nights = 0;
    CHECK(test, kit_says(shifts(), "\"remains\":[]"));
}

static void t_two_events_of_a_night_count_together(ctest_t *test) {
    CHECK(test, club() && kit_event(2, KIT_NIGHT) && put(KIT_POSITION_BAR, 1, KIT_PERSON_IVO, 100));
    CHECK(test, kit_shift(&(kit_shift_spec){.event = 2, .position = KIT_POSITION_BAR, .slot = 1, .person = KIT_PERSON_MIRA,
                                            .pay_cents = 200}));
    CHECK(test, kit_says(shifts(), "\"Pay of the shifts\",\"amount\":\"3.00" EURO "\"}"));
}

static bool many(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t event = 1 + index / NIGHT_SHEET_SHIFTS_PER_EVENT;
        if (index % NIGHT_SHEET_SHIFTS_PER_EVENT == 0 && event > 1 && !kit_event(event, KIT_NIGHT)) return false;
        const kit_shift_spec spec = {.event = event, .position = KIT_POSITION_BAR,
                                     .slot = (uint8_t)(1 + index % NIGHT_SHEET_SHIFTS_PER_EVENT),
                                     .person = KIT_PERSON_IVO, .pay_cents = 100};
        if (!kit_shift(&spec)) return false;
    }
    return true;
}

static void t_past_forty_shifts_the_sum_still_counts_all(ctest_t *test) {
    CHECK(test, club() && many(41));
    const char *json = shifts();
    CHECK_EQ_U64(test, kit_count(json, "\"pay_words\""), NIGHT_SHEET_SHIFTS_SHOWN);
    CHECK(test, kit_says(json, "\"amount\":\"41.00" EURO "\"}"));
    CHECK(test, kit_says(json, "\"1 more shift is not shown.\""));
    CHECK(test, club() && many(48));
    CHECK(test, kit_says(shifts(), "\"8 more shifts are not shown.\""));
}

static int64_t checked_by_the_month(void) {
    static bankbook_book bank;
    static recon_matches recon;
    static fiscal_book fiscal;
    static money_ledger_shared_ledger ledger;
    static money_invoices_slice invoices;
    static books_month_figures figures;
    const monthcheck_inputs inputs = {.bank = &bank, .recon = &recon, .fiscal = &fiscal, .ledger = &ledger,
                                      .invoices = &invoices, .sales = kit_sales(), .venue = kit_venue()};
    return monthcheck_figures(&inputs, eutime_month_first(KIT_NIGHT), &figures) ? figures.shift_pay_cents : -1;
}

static void t_the_sum_is_the_month_s_for_a_month_with_this_night_only(ctest_t *test) {
    CHECK(test, club() && kit_event(9, KIT_NIGHT));
    CHECK(test, many(13) && put(KIT_POSITION_DOOR, 1, KIT_PERSON_MIRA, KIT_ROW_DEFAULT_PAY));
    CHECK(test, kit_says(shifts(), "\"amount\":\"13.00" EURO "\"}"));
    CHECK_EQ_I64(test, checked_by_the_month(), 1300);
}

static void t_five_events_are_cut_as_the_month_cuts_them(ctest_t *test) {
    CHECK(test, club());
    for (uint32_t event = 2; event <= NIGHT_SHEET_EVENTS_PER_NIGHT + 1; event++) CHECK(test, kit_event(event, KIT_NIGHT));
    for (uint32_t event = 1; event <= NIGHT_SHEET_EVENTS_PER_NIGHT + 1; event++) {
        CHECK(test, kit_shift(&(kit_shift_spec){.event = event, .position = KIT_POSITION_BAR, .slot = 1,
                                                .person = KIT_PERSON_IVO, .pay_cents = 100}));
    }
    CHECK(test, kit_says(shifts(), "\"amount\":\"4.00" EURO "\"}"));
    CHECK_EQ_I64(test, checked_by_the_month(), 400);
}

static void t_a_missing_state_and_no_room_refuse(ctest_t *test) {
    unsigned char place[16];
    uint32_t bytes = 7;
    CHECK(test, club());
    night_sheet_read read = kit_asked(KIT_NIGHT);
    CHECK(test, !night_sheet_shifts_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.venue = NULL;
    CHECK_EQ_STR(test, kit_shifts(&read), "refused");
    read = kit_asked(KIT_NIGHT);
    read.sales = NULL;
    CHECK_EQ_STR(test, kit_shifts(&read), "refused");
    read = kit_asked(NIGHT_SHEET_NIGHT_MAX + 1);
    CHECK_EQ_STR(test, kit_shifts(&read), "refused");
}

static void t_every_column_but_the_id_is_pay(ctest_t *test) {
    for (uint32_t index = 0; index < night_sheet_shifts_table.column_count; index++) {
        const rows_field *column = &night_sheet_shifts_table.columns[index];
        if (strcmp(column->name, "id") != 0) CHECK_EQ_U64(test, column->class, ROWS_CLASS_PAY);
    }
    CHECK(test, rows_table_sound(&night_sheet_shifts_table));
}

CTEST_SUITE("night_sheet_shifts",
            {"known_pay_adds_up_and_leaves_a_rest", t_known_pay_adds_up_and_leaves_a_rest},
            {"a_pay_that_is_not_known_leaves_no_rest", t_a_pay_that_is_not_known_leaves_no_rest},
            {"an_open_place_and_a_dropped_shift_cost_nothing", t_an_open_place_and_a_dropped_shift_cost_nothing},
            {"no_person_means_no_pay_is_known", t_no_person_means_no_pay_is_known},
            {"the_rest_may_be_negative_and_waits_for_the_receipts", t_the_rest_may_be_negative_and_waits_for_the_receipts},
            {"two_events_of_a_night_count_together", t_two_events_of_a_night_count_together},
            {"past_forty_shifts_the_sum_still_counts_all", t_past_forty_shifts_the_sum_still_counts_all},
            {"the_sum_is_the_month_s_for_a_month_with_this_night_only", t_the_sum_is_the_month_s_for_a_month_with_this_night_only},
            {"five_events_are_cut_as_the_month_cuts_them", t_five_events_are_cut_as_the_month_cuts_them},
            {"a_missing_state_and_no_room_refuse", t_a_missing_state_and_no_room_refuse},
            {"every_column_but_the_id_is_pay", t_every_column_but_the_id_is_pay})
