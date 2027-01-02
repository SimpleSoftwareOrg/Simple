#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_costs/tests/view_costs_kit.h"

static const char SHEET_KNOWN[] =
    "{\"id\":\"2026-12-04\",\"night_day\":\"2026-12-04\",\"final\":true,\"income\":\"known\",\"gross_cents\":12000,\"net_cents\":10000,"
    "\"bar_vat_known\":true,\"door_vat_known\":true,\"other_vat_known\":true,\"beyond\":false,\"known\":true,"
    "\"unknown_count\":0,\"estimated_count\":1,\"costs_cents\":3000,"
    "\"lines\":[{\"name\":\"\",\"cents\":3000,\"known\":true,\"estimated\":true,\"how\":\"night\",\"source\":\"rate\",\"left_out\":false,"
    "\"pay_differs\":false,\"only_till\":false,\"why\":null,\"number_quarters\":null}],\"below\":[],"
    "\"loose\":[],\"more\":[],\"more_below\":[],\"gaps\":[]}";

static bool says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}

static void one_line_night(int64_t cost_cents, int64_t bar_cents, bool vat) {
    costs_night_kit_reset();
    uint32_t line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, cost_cents, 0);
    kit_event(1, KIT_DAY, 1);
    if (vat) (void)kit_vat(2000, 900, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    kit_sales(KIT_DAY, bar_cents, 0, 0);
}

static void t_a_known_night_gives_the_income_and_each_cost(ctest_t *test) {
    one_line_night(3000, 12000, true);
    CHECK_EQ_STR(test, sheet_written(KIT_DAY), SHEET_KNOWN);
}

static void t_a_night_that_runs_is_not_final(ctest_t *test) {
    one_line_night(3000, 12000, true);
    kit_sales_state.nights[0].source = MONEY_SOURCE_RECEIPTS;
    CHECK(test, says(sheet_written(KIT_DAY), "\"final\":false,\"income\":\"known\",\"gross_cents\":12000"));
}

static void t_a_night_without_any_income_says_so(ctest_t *test) {
    one_line_night(3000, 12000, true);
    kit_sales_state.n_nights = 0;
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"final\":false,\"income\":\"none\"") && says(json, "\"gross_cents\":null,\"net_cents\":null"));
    CHECK(test, says(json, "\"known\":false"));
}

static void t_the_count_of_missing_costs_is_the_rows_of_them(ctest_t *test) {
    one_line_night(3000, 12000, true);
    uint32_t line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_position(line, KIT_UNNAMED);
    kit_shift(1, KIT_UNNAMED, 7, -1);
    kit_shift(1, KIT_CLEANER, 8, -1);
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"beyond\":false,\"known\":false,\"unknown_count\":1,"));
    CHECK(test, says(json, "\"gaps\":[{\"name\":\"\",\"how\":\"person_night\",\"why\":\"rate\"}]") && says(json, "\"more\":[]"));
    CHECK(test, says(json, "\"loose\":[{\"persons_count\":1,\"name\":null}]"));
}

static void t_a_vat_that_is_not_entered_is_not_counted_as_a_cost(ctest_t *test) {
    one_line_night(3000, 12000, false);
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"income\":\"no_vat\",\"gross_cents\":12000") && says(json, "\"known\":false,\"unknown_count\":0,"));
    CHECK(test, says(json, "\"bar_vat_known\":false,\"door_vat_known\":true,\"other_vat_known\":true"));
    CHECK(test, says(json, "\"loose\":[]") && !says(json, "\"why\":\""));
}

static void t_a_night_out_of_range_is_refused(ctest_t *test) {
    costs_night_kit_reset();
    CHECK_EQ_STR(test, sheet_written(VIEW_COSTS_SHEET_NIGHT_MIN - 1), "refused");
    CHECK_EQ_STR(test, sheet_written(VIEW_COSTS_SHEET_NIGHT_MAX + 1), "refused");
}

static void t_every_column_is_a_fact_about_pay(ctest_t *test) {
    CHECK(test, rows_table_sound(&view_costs_sheet_night_table) && rows_table_facts(&view_costs_sheet_night_table));
    for (uint32_t index = 0; index < view_costs_sheet_night_table.column_count; index++) {
        CHECK_EQ_U64(test, view_costs_sheet_night_table.columns[index].class, ROWS_CLASS_PAY);
    }
}

static void t_the_module_reads_handles_and_stores_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, view_costs_module.handler_count, 0);
    CHECK_EQ_U64(test, view_costs_module.read_count, 0);
    CHECK_EQ_U64(test, view_costs_module.selector_count, 0);
    CHECK_EQ_U64(test, view_costs_module.slot_count, 0);
    CHECK_EQ_U64(test, view_costs_module.state_bytes, 0);
}

static uint32_t night_with_line(uint8_t how, int64_t cents) {
    one_line_night(0, 12000, true);
    kit_book.n_lines = 0;
    kit_book.n_rates = 0;
    uint32_t line = costs_night_kit_line(how, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, cents, 0);
    (void)kit_position(line, KIT_BAR);
    return line;
}

static void t_a_row_of_nothing_says_why(ctest_t *test) {
    (void)night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    kit_salaried(1);
    kit_shift(1, KIT_BAR, 1, 5000);
    CHECK(test, says(sheet_written(KIT_DAY), "\"cents\":0,\"known\":true,\"estimated\":false,\"how\":\"person_night\",\"source\":\"salary\""));
    (void)night_with_line(MONEY_COSTS_PER_NIGHT, 0);
    CHECK(test, says(sheet_written(KIT_DAY), "\"how\":\"night\",\"source\":\"free\""));
}

static void t_another_pay_at_the_shift_is_told(ctest_t *test) {
    (void)night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    kit_shift(1, KIT_BAR, 1, 4000);
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"shifts\",\"number_quarters\":4,\"left_out\":false,\"pay_differs\":true,\"only_till\":false"));
}

static void t_people_have_quarters(ctest_t *test) {
    uint32_t line = night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 12500});
    kit_book.entry[0].said.has_number = 1;
    kit_book.entry[0].said.number = 10;
    CHECK(test, says(sheet_written(KIT_DAY), "\"number_quarters\":10"));
}

static void t_an_estimate_of_a_cancelled_event_is_left_out(ctest_t *test) {
    uint32_t line = night_with_line(MONEY_COSTS_PER_PERSON_EVENT, 5000);
    (void)kit_entry((kit_said){line, KIT_DAY, 1, 0, MONEY_COSTS_ENTRY_ESTIMATED, 3000});
    kit_cancel(1);
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"cancelled\",\"left_out\":true,\"pay_differs\":false,\"only_till\":false"));
    kit_event(2, KIT_DAY, 1);
    (void)kit_entry((kit_said){line, KIT_DAY, 2, 0, MONEY_COSTS_ENTRY_REAL, 700});
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"entry\",\"left_out\":true,\"pay_differs\":false,\"only_till\":false"));
}

static void t_an_estimate_of_an_only_till_day_says_only_till(ctest_t *test) {
    uint32_t line = night_with_line(MONEY_COSTS_PER_NIGHT, 5000);
    kit_venue.calendar.n_events = 0;
    memset(kit_venue.calendar.events, 0, sizeof kit_venue.calendar.events);
    kit_book.days[0] = ((uint32_t)(KIT_DAY - MONEY_COSTS_DAYS_FIRST) * 2u) & UINT16_MAX;
    kit_book.n_days = 1;
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 3000});
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"only_till\",\"left_out\":true,\"pay_differs\":false,\"only_till\":true"));
    uint32_t invest = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    (void)kit_entry((kit_said){invest, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 700});
    CHECK(test, says(sheet_written(KIT_DAY), "\"below\":[{\"name\":\"\",\"cents\":0,\"known\":true,\"estimated\":false,"
                                             "\"left_out\":true,\"only_till\":true}]"));
}

static void t_a_share_of_an_unknown_door_says_so(ctest_t *test) {
    one_line_night(0, 12000, false);
    kit_book.n_lines = 0;
    kit_book.n_rates = 0;
    uint32_t line = costs_night_kit_line(MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 1000, 0);
    kit_sales_state.nights[0].door_cents = 5000;
    CHECK(test, says(sheet_written(KIT_DAY),
                     "\"lines\":[],\"below\":[],\"loose\":[],\"more\":[],\"more_below\":[],"
                     "\"gaps\":[{\"name\":\"\",\"how\":\"share_of_door\",\"why\":\"entry\"}]"));
}

static uint32_t investment(uint8_t state, int64_t cents) {
    uint32_t line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    if (state == 0) return kit_rate(line, cents, 0);
    return kit_entry((kit_said){line, KIT_DAY, 0, 0, state, cents});
}

static void t_a_cost_below_the_result_says_that_it_is_an_estimate(ctest_t *test) {
    one_line_night(3000, 12000, true);
    (void)investment(0, 900);
    (void)investment(MONEY_COSTS_ENTRY_REAL, 800);
    (void)investment(MONEY_COSTS_ENTRY_ESTIMATED, 700);
    (void)investment(0, 600);
    (void)investment(MONEY_COSTS_ENTRY_REAL, 500);
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"below\":[{\"name\":\"\",\"cents\":900,\"known\":true,\"estimated\":true,\"left_out\":false,\"only_till\":false},"
                           "{\"name\":\"\",\"cents\":800,\"known\":true,\"estimated\":false,\"left_out\":false,\"only_till\":false},"
                           "{\"name\":\"\",\"cents\":700,\"known\":true,\"estimated\":true,\"left_out\":false,\"only_till\":false}]"));
    CHECK(test, says(json, "\"more_below\":[{\"name\":\"\",\"cents\":600,\"known\":true,\"estimated\":true,\"left_out\":false,\"only_till\":false},"
                           "{\"name\":\"\",\"cents\":500,\"known\":true,\"estimated\":false,\"left_out\":false,\"only_till\":false}]"));
    CHECK(test, says(json, "\"estimated_count\":1,\"costs_cents\":3000,"));
}

static void t_an_estimate_below_of_a_cancelled_event_is_left_out(ctest_t *test) {
    one_line_night(3000, 12000, true);
    for (uint32_t count = 0; count < VIEW_COSTS_BELOW_MOST + 1; count++) (void)investment(MONEY_COSTS_ENTRY_ESTIMATED, 700);
    kit_cancel(1);
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"below\":[{\"name\":\"\",\"cents\":0,\"known\":true,\"estimated\":false,\"left_out\":true,\"only_till\":false},"));
    CHECK(test, says(json, "\"more_below\":[{\"name\":\"\",\"cents\":0,\"known\":true,\"estimated\":false,\"left_out\":true,\"only_till\":false}]"));
}

static void t_a_rate_alone_is_not_a_known_cost(ctest_t *test) {
    costs_night_kit_reset();
    CHECK(test, !sheet_known() && !view_costs_sheet_known(NULL));
    one_line_night(3000, 0, true);
    CHECK(test, !sheet_known());
    (void)kit_entry((kit_said){1, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 700});
    CHECK(test, sheet_known());
}

static void t_a_shift_of_the_list_is_a_known_cost(ctest_t *test) {
    (void)night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    CHECK(test, !sheet_known());
    kit_shift(1, KIT_BAR, 1, 5000);
    CHECK(test, sheet_known());
    costs_night_kit_reset();
    kit_event(1, KIT_DAY, 1);
    kit_shift(1, KIT_BAR, 1, 5000);
    CHECK(test, !sheet_known());
}

CTEST_SUITE("view_costs_sheet", {"a_rate_alone_is_not_known", t_a_rate_alone_is_not_a_known_cost},
            {"a_shift_is_known", t_a_shift_of_the_list_is_a_known_cost},
            {"a_row_of_nothing_says_why", t_a_row_of_nothing_says_why},
            {"another_pay_is_told", t_another_pay_at_the_shift_is_told}, {"people_have_quarters", t_people_have_quarters},
            {"a_cancelled_estimate", t_an_estimate_of_a_cancelled_event_is_left_out},
            {"an_only_till_estimate", t_an_estimate_of_an_only_till_day_says_only_till},
            {"an_estimate_below", t_a_cost_below_the_result_says_that_it_is_an_estimate},
            {"a_cancelled_estimate_below", t_an_estimate_below_of_a_cancelled_event_is_left_out},
            {"a_share_of_an_unknown_door", t_a_share_of_an_unknown_door_says_so},
            {"a_module_that_does_nothing", t_the_module_reads_handles_and_stores_nothing},
            {"a_known_night", t_a_known_night_gives_the_income_and_each_cost},
            {"a_running_night", t_a_night_that_runs_is_not_final}, {"no_income", t_a_night_without_any_income_says_so},
            {"missing_count", t_the_count_of_missing_costs_is_the_rows_of_them},
            {"vat_is_not_a_cost", t_a_vat_that_is_not_entered_is_not_counted_as_a_cost},
            {"out_of_range", t_a_night_out_of_range_is_refused},
            {"every_column_is_a_fact", t_every_column_is_a_fact_about_pay})
