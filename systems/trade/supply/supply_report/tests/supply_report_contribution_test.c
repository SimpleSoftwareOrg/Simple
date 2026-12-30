#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"
#include "systems/trade/supply/supply_staff/tests/supply_staff_kit.h"

static const char one_night[] = "{\"date\":\"2027-01-02\"}";
static const char three_nights[] = "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-05\"}";

static void drink_night(int32_t night) {
    report_bench_drain(night, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 1000000);
    report_bench_drain(night, REPORT_BENCH_TONIC, SUPPLY_UNIT_PIECE, 20000);
    (void)report_bench_night(night, 19000, 3000);
}

static void two_nights(void) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1, 1400);
    report_bench_price(0, 1, REPORT_BENCH_NIGHT, 960);
    drink_night(REPORT_BENCH_NIGHT);
    drink_night(REPORT_BENCH_NIGHT + 1);
    report_bench_shift(REPORT_BENCH_NIGHT, 1, 6000);
    report_bench_shift(REPORT_BENCH_NIGHT, 2, 4000);
    report_bench_shift(REPORT_BENCH_NIGHT + 2, 1, 4000);
}

static void t_a_night_nets_income_less_staff_and_restock(ctest_t *test) {
    two_nights();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 158.33 EUR, staff 100.00 EUR (2 shifts), restock 25.86 EUR, "
                                       "contribution 32.47 EUR; 3 visitors, 10.82 EUR a visitor\n"));
}

static void t_later_prices_leave_a_past_night_as_it_was(ctest_t *test) {
    two_nights();
    for (int32_t week = 1; week <= 60; week++) report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1 + 7 * week, 1400 + week);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 158.33 EUR, staff 100.00 EUR (2 shifts), restock 25.86 EUR, "
                                       "contribution 32.47 EUR; 3 visitors, 10.82 EUR a visitor\n"));
}

static void t_the_total_says_that_a_restock_cost_is_not_complete(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    two_nights();
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_LEMON, 0, 2000);
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "restock 53.86 EUR (not complete for 1 night), "
                                    "contribution 122.80 EUR (staff cost missing for 1 night; not all costs are known); 6 visitors") != NULL);
    report_bench_nights()->nights[1].flags = RECIPES_DRAINED_PARTIAL;
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "restock 53.86 EUR (not complete for 2 nights), "
                                    "contribution 122.80 EUR (staff cost missing for 1 night; not all costs are known); 6 visitors") != NULL);
}

static void t_a_span_lists_nights_with_sales_or_shifts_and_totals(ctest_t *test) {
    two_nights();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, three_nights,
                                       "Contribution on the nights 2027-01-01 to 2027-01-05, 2 nights with sales:\n"
                                       "- 2027-01-02: net income 158.33 EUR, staff 100.00 EUR (2 shifts), restock 25.86 EUR, "
                                       "contribution 32.47 EUR; 3 visitors, 10.82 EUR a visitor\n"
                                       "- 2027-01-03: net income 158.33 EUR, staff not known (no shift with a person), restock 28.00 EUR, "
                                       "contribution 130.33 EUR (before staff cost); 3 visitors, 43.44 EUR a visitor (before staff cost)\n"
                                       "- 2027-01-04: net income 0.00 EUR, staff 40.00 EUR (1 shift), restock 0.00 EUR, "
                                       "contribution -40.00 EUR; 0 visitors\n"
                                       "Total of 3 nights: net income 316.66 EUR, staff 140.00 EUR (not known for 1 night), restock 53.86 EUR, "
                                       "contribution 122.80 EUR (staff cost missing for 1 night); 6 visitors, 20.47 EUR a visitor "
                                       "(staff cost missing for 1 night).\n"));
}

static void staff_for_a_full_book(void) {
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 6000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 4000});
    staff_kit_event(3, REPORT_BENCH_NIGHT + 2);
    staff_kit_shift_set(&(staff_kit_shift){.event = 3, .position = 1, .slot = 1, .pay_cents = 4000});
    staff_kit_book()->row_count = SUPPLY_STAFF_ROWS;
    staff_kit_book()->event_count = SUPPLY_STAFF_EVENTS;
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 3, .pay_cents = 5000});
    staff_kit_event(2, REPORT_BENCH_NIGHT + 1);
    staff_kit_shift_set(&(staff_kit_shift){.event = 2, .position = 1, .slot = 1, .pay_cents = 7000});
    *report_bench_staff() = *staff_kit_book();
}

static void t_staff_without_room_is_said_and_not_shown_as_nothing(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    two_nights();
    staff_for_a_full_book();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "staff 100.00 EUR (2 shifts; may not be complete: "
                                     "the book had no room for an event or a shift of this night), restock") != NULL);
    CHECK(test, strstr(answer->text, "staff 0.00 EUR (0 shifts; may not be complete: "
                                     "the book had no room for an event or a shift of this night), restock") != NULL);
    CHECK(test, strstr(answer->text, "contribution 130.33 EUR (may be too high: the staff cost may not be complete); 3 visitors") != NULL);
    CHECK(test, strstr(answer->text, "staff 40.00 EUR (1 shift), restock 0.00 EUR, contribution -40.00 EUR; 0 visitors") != NULL);
    CHECK(test, strstr(answer->text, "staff 140.00 EUR (may not be complete for 2 nights), restock 53.86 EUR, "
                                     "contribution 122.80 EUR (may be too high: the staff cost may not be complete); 6 visitors") != NULL);
}

static void t_removed_events_and_uncosted_items_show(ctest_t *test) {
    two_nights();
    report_bench_staff()->events[0].removed = 1;
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_LEMON, 0, 2000);
    report_bench_nights()->nights[0].flags = RECIPES_DRAINED_PARTIAL;
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 158.33 EUR, staff not known (no shift with a person), restock 25.86 EUR "
                                       "(1 stock item not costed) (stock lines incomplete), contribution 132.47 EUR "
                                       "(before staff cost; not all costs are known); 3 visitors, 44.16 EUR a visitor "
                                       "(before staff cost; not all costs are known)\n"));
}

static void t_an_empty_night_and_span(ctest_t *test) {
    report_bench_reset();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 0.00 EUR, staff 0.00 EUR (0 shifts), restock 0.00 EUR, "
                                       "contribution 0.00 EUR; 0 visitors\n"));
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, three_nights,
                                       "Contribution on the nights 2027-01-01 to 2027-01-05, 0 nights with sales.\n"
                                       "Total of 0 nights: net income 0.00 EUR, staff 0.00 EUR, restock 0.00 EUR, "
                                       "contribution 0.00 EUR; 0 visitors.\n"));
}

static void t_the_old_date_names_are_still_read(ctest_t *test) {
    report_bench_reset();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, "{\"from\":\"2027-01-01\",\"to\":\"2027-01-05\"}",
                                       "Contribution on the nights 2027-01-01 to 2027-01-05, 0 nights with sales.\n"
                                       "Total of 0 nights: net income 0.00 EUR, staff 0.00 EUR, restock 0.00 EUR, "
                                       "contribution 0.00 EUR; 0 visitors.\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_CONTRIBUTION, "{\"to_date\":\"2027-01-05\",\"to\":\"2027-01-05\"}",
                                        "give to_date or to, not both\n"));
}

static void stage_mixed_no_pay_span(void) {
    report_bench_reset();
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 0});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 6000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 3, .pay_cents = STAFF_PAY_NONE});
    staff_kit_event(2, REPORT_BENCH_NIGHT + 1);
    staff_kit_shift_set(&(staff_kit_shift){.event = 2, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    *report_bench_staff() = *staff_kit_book();
    (void)report_bench_night(REPORT_BENCH_NIGHT, 100000, 10000);
}

static void t_shifts_without_pay_add_nothing_and_say_so(ctest_t *test) {
    report_bench_reset();
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    for (uint8_t slot = 1; slot <= 5; slot++) {
        staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = slot, .pay_cents = STAFF_PAY_NONE});
    }
    *report_bench_staff() = *staff_kit_book();
    (void)report_bench_night(REPORT_BENCH_NIGHT, 100000, 10000);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 833.33 EUR, staff 0.00 EUR (5 shifts; 5 with no pay in this book), "
                                       "restock 0.00 EUR, contribution 833.33 EUR (may be too high: the staff cost may not be complete); "
                                       "10 visitors, 83.33 EUR a visitor\n"));
}

static void t_a_real_zero_shift_gives_no_warning(ctest_t *test) {
    report_bench_reset();
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = 0});
    *report_bench_staff() = *staff_kit_book();
    (void)report_bench_night(REPORT_BENCH_NIGHT, 100000, 10000);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 833.33 EUR, staff 0.00 EUR (1 shift), "
                                       "restock 0.00 EUR, contribution 833.33 EUR; 10 visitors, 83.33 EUR a visitor\n"));
}

static void t_span_counts_shifts_without_pay(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    stage_mixed_no_pay_span();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "staff 60.00 EUR (3 shifts; 1 with no pay in this book), restock 0.00 EUR, "
                                     "contribution 773.33 EUR (may be too high: the staff cost may not be complete)") != NULL);
    CHECK(test, strstr(answer->text, "staff 0.00 EUR (1 shift; 1 with no pay in this book), restock 0.00 EUR, "
                                     "contribution 0.00 EUR (may be too high: the staff cost may not be complete)") != NULL);
    CHECK(test, strstr(answer->text, "staff 60.00 EUR (may not be complete for 2 nights; 2 shifts with no pay in this book), "
                                     "restock 0.00 EUR, contribution 773.33 EUR (may be too high: the staff cost may not be complete)") != NULL);
}

static void t_paying_or_unpaying_shifts_updates_the_warning(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    stage_mixed_no_pay_span();
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 3, .pay_cents = 4000});
    staff_kit_shift_set(&(staff_kit_shift){.event = 2, .position = 1, .slot = 1, .pay_cents = 2000});
    *report_bench_staff() = *staff_kit_book();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "staff 120.00 EUR, restock 0.00 EUR, contribution 713.33 EUR; 10 visitors") != NULL);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = STAFF_PAY_NONE});
    *report_bench_staff() = *staff_kit_book();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "staff 60.00 EUR (may not be complete for 1 night; 1 shift with no pay in this book), "
                                     "restock 0.00 EUR, contribution 773.33 EUR (may be too high: the staff cost may not be complete)") != NULL);
}

static void t_shifts_without_pay_and_without_room_both_show(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    two_nights();
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    staff_kit_book()->row_count = SUPPLY_STAFF_ROWS;
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 2, .pay_cents = 5000});
    *report_bench_staff() = *staff_kit_book();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, one_night);
    CHECK(test, strstr(answer->text, "staff 0.00 EUR (1 shift; 1 with no pay in this book; may not be complete: "
                                     "the book had no room for an event or a shift of this night), restock") != NULL);
    CHECK(test, strstr(answer->text, "contribution 132.47 EUR (may be too high: the staff cost may not be complete)") != NULL);
}

static void t_a_night_older_than_the_kept_nights_is_not_available(ctest_t *test) {
    two_nights();
    for (int32_t night = 2; night < SUPPLY_NIGHTS; night++) (void)report_bench_night(REPORT_BENCH_NIGHT + 10 + night, 0, 0);
    report_bench_nights()->nights[0].night = REPORT_BENCH_NIGHT + 9;
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: not available (older than the 256 nights with sales that are kept)\n"));
    CHECK(test, strstr(report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights)->text,
                       "Total of 2 nights: net income 158.33 EUR, staff 40.00 EUR (not known for 1 night), "
                       "restock 28.00 EUR, contribution 90.33 EUR (staff cost missing for 1 night); "
                       "3 visitors, 30.11 EUR a visitor (staff cost missing for 1 night); nights not available are left out.\n") != NULL);
}

static void t_one_night_without_shifts_says_staff_is_not_known(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1, 1400);
    report_bench_price(0, 1, REPORT_BENCH_NIGHT, 960);
    drink_night(REPORT_BENCH_NIGHT + 1);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, "{\"date\":\"2027-01-03\"}",
                                       "Contribution on the night of 2027-01-03:\n"
                                       "- 2027-01-03: net income 158.33 EUR, staff not known (no shift with a person), "
                                       "restock 28.00 EUR, contribution 130.33 EUR (before staff cost); "
                                       "3 visitors, 43.44 EUR a visitor (before staff cost)\n"));
}

static void t_a_span_with_only_nights_without_shifts_says_so(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1, 1400);
    report_bench_price(0, 1, REPORT_BENCH_NIGHT, 960);
    drink_night(REPORT_BENCH_NIGHT);
    drink_night(REPORT_BENCH_NIGHT + 1);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, three_nights,
                                       "Contribution on the nights 2027-01-01 to 2027-01-05, 2 nights with sales:\n"
                                       "- 2027-01-02: net income 158.33 EUR, staff not known (no shift with a person), "
                                       "restock 25.86 EUR, contribution 132.47 EUR (before staff cost); "
                                       "3 visitors, 44.16 EUR a visitor (before staff cost)\n"
                                       "- 2027-01-03: net income 158.33 EUR, staff not known (no shift with a person), "
                                       "restock 28.00 EUR, contribution 130.33 EUR (before staff cost); "
                                       "3 visitors, 43.44 EUR a visitor (before staff cost)\n"
                                       "Total of 2 nights: net income 316.66 EUR, staff not known (no shift with a person for 2 nights), "
                                       "restock 53.86 EUR, contribution 262.80 EUR (before staff cost); "
                                       "6 visitors, 43.80 EUR a visitor (before staff cost).\n"));
}

static void t_unknown_staff_and_uncosted_goods_both_mark_the_night(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1, 1400);
    report_bench_price(0, 1, REPORT_BENCH_NIGHT, 960);
    drink_night(REPORT_BENCH_NIGHT);
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_LEMON, 0, 2000);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_CONTRIBUTION, one_night,
                                       "Contribution on the night of 2027-01-02:\n"
                                       "- 2027-01-02: net income 158.33 EUR, staff not known (no shift with a person), "
                                       "restock 25.86 EUR (1 stock item not costed), "
                                       "contribution 132.47 EUR (before staff cost; not all costs are known); "
                                       "3 visitors, 44.16 EUR a visitor (before staff cost; not all costs are known)\n"));
}

static void t_unknown_staff_and_no_pay_in_one_span_both_show(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    report_bench_reset();
    (void)report_bench_night(REPORT_BENCH_NIGHT, 120000, 10000);
    (void)report_bench_night(REPORT_BENCH_NIGHT + 1, 120000, 10000);
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    *report_bench_staff() = *staff_kit_book();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "staff 0.00 EUR (not known for 1 night; may not be complete for 1 night; "
                                     "1 shift with no pay in this book), restock 0.00 EUR, "
                                     "contribution 2000.00 EUR (staff cost missing for 1 night; staff cost may not be complete); "
                                     "20 visitors, 100.00 EUR a visitor (staff cost missing for 1 night; staff cost may not be complete).\n") != NULL);
}

static void t_mixed_span_with_all_three_gaps_says_them_all(ctest_t *test) {
    const report_bench_answer *answer = NULL;
    report_bench_reset();
    (void)report_bench_night(REPORT_BENCH_NIGHT, 120000, 10000);
    (void)report_bench_night(REPORT_BENCH_NIGHT + 1, 120000, 10000);
    (void)report_bench_night(REPORT_BENCH_NIGHT + 2, 120000, 10000);
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_LEMON, 0, 2000);
    staff_kit_reset();
    staff_kit_event(1, REPORT_BENCH_NIGHT);
    staff_kit_shift_set(&(staff_kit_shift){.event = 1, .position = 1, .slot = 1, .pay_cents = STAFF_PAY_NONE});
    *report_bench_staff() = *staff_kit_book();
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, three_nights);
    CHECK(test, strstr(answer->text, "staff 0.00 EUR (not known for 2 nights; may not be complete for 1 night; "
                                     "1 shift with no pay in this book), restock 0.00 EUR (not complete for 1 night), "
                                     "contribution 3000.00 EUR (staff cost missing for 2 nights; not all costs are known; "
                                     "staff cost may not be complete); 30 visitors, 100.00 EUR a visitor "
                                     "(staff cost missing for 2 nights; not all costs are known; staff cost may not be complete).\n") != NULL);
}

static void stage_max_contribution_night(uint32_t offset, bool unknown) {
    int32_t day = REPORT_BENCH_NIGHT + (int32_t)offset;
    supply_night *kept = report_bench_night(day, 1200000000000000LL, 1000000000000LL);
    kept->flags = RECIPES_DRAINED_PARTIAL;
    report_bench_drain(day, REPORT_BENCH_LEMON, 0, 2000);
    if (unknown) return;
    report_bench_shift(day, 1, STAFF_PAY_NONE);
    report_bench_shift(day, 2, 1000000);
    report_bench_staff()->events[report_bench_staff()->event_count - 1u].rows_missed = 1;
}

static void t_largest_span_with_all_notes_fits_its_room(ctest_t *test) {
    static const char max_span[] = "{\"from_date\":\"2027-01-02\",\"to_date\":\"2027-03-04\"}";
    const report_bench_answer *answer = NULL;
    report_bench_reset();
    for (uint32_t offset = 0; offset < SUPPLY_REPORT_NIGHTS_MAX; offset++) {
        stage_max_contribution_night(offset, offset == 0u);
    }
    answer = report_bench_ask(SUPPLY_TOOL_CONTRIBUTION, max_span);
    CHECK(test, answer->replied && !answer->is_error);
    CHECK(test, strlen(answer->text) < sizeof answer->text - 1u);
}

CTEST_SUITE("supply_report_contribution",
            {"a_night_nets_income_less_staff_and_restock", t_a_night_nets_income_less_staff_and_restock},
            {"later_prices_leave_a_past_night_as_it_was", t_later_prices_leave_a_past_night_as_it_was},
            {"the_total_says_that_a_restock_cost_is_not_complete", t_the_total_says_that_a_restock_cost_is_not_complete},
            {"a_span_lists_nights_with_sales_or_shifts_and_totals", t_a_span_lists_nights_with_sales_or_shifts_and_totals},
            {"staff_without_room_is_said_and_not_shown_as_nothing", t_staff_without_room_is_said_and_not_shown_as_nothing},
            {"removed_events_and_uncosted_items_show", t_removed_events_and_uncosted_items_show},
            {"an_empty_night_and_span", t_an_empty_night_and_span},
            {"the_old_date_names_are_still_read", t_the_old_date_names_are_still_read},
            {"a_night_older_than_the_kept_nights_is_not_available", t_a_night_older_than_the_kept_nights_is_not_available},
            {"shifts_without_pay_add_nothing_and_say_so", t_shifts_without_pay_add_nothing_and_say_so},
            {"a_real_zero_shift_gives_no_warning", t_a_real_zero_shift_gives_no_warning},
            {"span_counts_shifts_without_pay", t_span_counts_shifts_without_pay},
            {"paying_or_unpaying_shifts_updates_the_warning", t_paying_or_unpaying_shifts_updates_the_warning},
            {"shifts_without_pay_and_without_room_both_show", t_shifts_without_pay_and_without_room_both_show},
            {"one_night_without_shifts_says_staff_is_not_known", t_one_night_without_shifts_says_staff_is_not_known},
            {"a_span_with_only_nights_without_shifts_says_so", t_a_span_with_only_nights_without_shifts_says_so},
            {"unknown_staff_and_uncosted_goods_both_mark_the_night", t_unknown_staff_and_uncosted_goods_both_mark_the_night},
            {"unknown_staff_and_no_pay_in_one_span_both_show", t_unknown_staff_and_no_pay_in_one_span_both_show},
            {"mixed_span_with_all_three_gaps_says_them_all", t_mixed_span_with_all_three_gaps_says_them_all},
            {"largest_span_with_all_notes_fits_its_room", t_largest_span_with_all_notes_fits_its_room})
