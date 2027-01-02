#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_gaps/tests/view_gaps_sheet_kit.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum { BRANCH_FIRST = 20819 };

static const char *branch_units_written(void) {
    view_gaps_test_reset(BRANCH_FIRST);
    uint32_t hours = view_gaps_test_line("Hours", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    uint32_t per_night = view_gaps_test_line("Door", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t per_event = view_gaps_test_line("Host", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    uint32_t flat = view_gaps_test_line("DJ", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    costs_gaps *gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {hours}, .n_lines = 1, .nights = 1u, .each_number = 6,
                               .suggested = true, .priced = true, .key = "h"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {per_night}, .n_lines = 1, .nights = 1u, .each_number = 8,
                               .suggested = true, .priced = true, .key = "n"};
    gaps->gap[2] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {per_event}, .n_lines = 1, .nights = 1u, .each_number = 4,
                               .suggested = true, .priced = true, .key = "e"};
    gaps->gap[3] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {flat}, .n_lines = 1, .nights = 1u, .entries = 1u,
                               .each_number = 4, .suggested = true, .key = "f"};
    gaps->count = 4;
    return view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
}

static void t_units_match_how_the_line_is_counted(ctest_t *test) {
    const char *json = branch_units_written();
    CHECK(test, view_gaps_test_says(json, "\"id\":\"h\",\"kind\":\"line\",\"name\":\"Hours\",\"nights_count\":1,\"first_day\":\"2027-01-01\","
                                          "\"last_day\":\"2027-01-01\",\"same_days\":true,\"suggested\":true,\"unit\":\"hours\",\"each_cents\":0,"
                                          "\"each_hundredths\":150,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"n\",\"kind\":\"line\",\"name\":\"Door\",\"nights_count\":1,\"first_day\":\"2027-01-01\","
                                          "\"last_day\":\"2027-01-01\",\"same_days\":true,\"suggested\":true,\"unit\":\"people\",\"each_cents\":0,"
                                          "\"each_hundredths\":200,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"e\",\"kind\":\"line\",\"name\":\"Host\",\"nights_count\":1,\"first_day\":\"2027-01-01\","
                                          "\"last_day\":\"2027-01-01\",\"same_days\":true,\"suggested\":true,\"unit\":\"people\",\"each_cents\":0,"
                                          "\"each_hundredths\":100,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"f\",\"kind\":\"line\",\"name\":\"DJ\",\"nights_count\":1,\"first_day\":\"2027-01-01\","
                                          "\"last_day\":\"2027-01-01\",\"same_days\":true,\"suggested\":true,\"unit\":\"none\",\"each_cents\":0,"
                                          "\"together_cents\":0,\"month_day\":\"2027-01-01\",\"place\":4,\"of_count\":4,"
                                          "\"to_month\":\"money_month:2027-01\",\"to_gaps\":\"money_gaps:2027-01\",\"vat_known\":false,"
                                          "\"per\":\"night\",\"entries_count\":1,\"each_hundredths\":null"));
}

static void t_same_days_checks_only_real_nights_between(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    uint32_t line = view_gaps_test_line("Bar", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    costs_month *month = view_gaps_test_month();
    costs_gaps *gaps = view_gaps_test_gaps();
    month->night[0] = (costs_month_night){.day = BRANCH_FIRST + 1, .took_place = false};
    month->night[1] = (costs_month_night){.day = BRANCH_FIRST + 3, .took_place = true};
    month->n_nights = 2;
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {line}, .n_lines = 1, .nights = 1u | (1u << 2), .key = "gapless"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {line}, .n_lines = 1, .nights = 1u | (1u << 4), .key = "split"};
    gaps->count = 2;
    const char *json = view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"id\":\"gapless\",\"kind\":\"line\",\"name\":\"Bar\",\"nights_count\":2,"
                                          "\"first_day\":\"2027-01-01\",\"last_day\":\"2027-01-03\",\"same_days\":true,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"split\",\"kind\":\"line\",\"name\":\"Bar\",\"nights_count\":2,"
                                          "\"first_day\":\"2027-01-01\",\"last_day\":\"2027-01-05\",\"same_days\":false,"));
}

static void branch_crew_of_eight(void) {
    costs_gap *gap = &view_gaps_test_gaps()->gap[0];
    *gap = (costs_gap){.kind = COSTS_GAP_CREW, .n_lines = 8, .nights = 1u, .key = "crew"};
    for (uint32_t slot = 0; slot < 8; slot++) {
        char name[8] = {'L', (char)('1' + slot), '\0'};
        gap->line[slot] = view_gaps_test_line(name, MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    }
    view_gaps_test_gaps()->count = 1;
}

static void t_crew_picks_earliest_active_event_and_eight_labels(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    branch_crew_of_eight();
    view_gaps_test_event(1, BRANCH_FIRST, "Cancelled");
    view_gaps_test_event_cancel(1);
    view_gaps_test_event(2, BRANCH_FIRST, "First");
    view_gaps_test_event(3, BRANCH_FIRST, "Second");
    const char *json = view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"name\":\"First\","));
    CHECK(test, view_gaps_test_says(json, "\"fields\":[{\"id\":1,\"label\":\"L1\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":2,\"label\":\"L2\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":3,\"label\":\"L3\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":4,\"label\":\"L4\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":5,\"label\":\"L5\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":6,\"label\":\"L6\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":7,\"label\":\"L7\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                          "{\"id\":8,\"label\":\"L8\",\"unit\":\"people\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null}]"));
}

static void t_unsafe_amounts_and_bad_lines_stay_unknown(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    uint32_t line = view_gaps_test_line("Hours", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    costs_gaps *gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {99}, .n_lines = 1, .nights = 3u, .entries = 2u,
                               .each_cents = 9007199254740992, .each_number = UINT64_MAX, .since_day = 99999, .suggested = true, .key = "bad"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {line}, .n_lines = 1, .nights = 3u, .entries = 2u,
                               .each_cents = 5000000000000000, .each_number = 9007199254740991u / 25u + 1u, .suggested = true, .priced = true, .key = "big"};
    gaps->gap[2] = (costs_gap){.kind = COSTS_GAP_BILL, .line = {line}, .n_lines = 1, .each_cents = 0, .key = "zero-bill"};
    gaps->count = 3;
    const char *json = view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"id\":\"bad\",\"kind\":\"line\",\"nights_count\":2,\"first_day\":\"2027-01-01\","
                                          "\"last_day\":\"2027-01-02\",\"same_days\":true,\"suggested\":true,\"unit\":\"none\","
                                          "\"month_day\":\"2027-01-01\",\"place\":1,\"of_count\":3,\"to_month\":\"money_month:2027-01\","));
    CHECK(test, view_gaps_test_says(json, "\"name\":null,\"each_cents\":null,\"each_hundredths\":null,"
                                          "\"together_cents\":null,\"since_day\":null"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"big\",\"kind\":\"line\",\"name\":\"Hours\",\"nights_count\":2,"
                                          "\"first_day\":\"2027-01-01\",\"last_day\":\"2027-01-02\",\"same_days\":true,"
                                          "\"suggested\":true,\"unit\":\"hours\",\"each_cents\":5000000000000000,"
                                          "\"month_day\":\"2027-01-01\",\"place\":2,\"of_count\":3,\"to_month\":\"money_month:2027-01\","));
    CHECK(test, view_gaps_test_says(json, "\"each_hundredths\":null,\"together_cents\":null"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"zero-bill\",\"kind\":\"bill\",\"name\":\"Hours\",\"nights_count\":0,"
                                          "\"same_days\":false,\"suggested\":false,\"unit\":\"none\",\"month_day\":\"2027-01-01\","
                                          "\"place\":3,\"of_count\":3,\"to_month\":\"money_month:2027-01\","
                                          "\"to_gaps\":\"money_gaps:2027-01\",\"vat_known\":false,"));
    CHECK(test, view_gaps_test_says(json, "\"first_day\":null,\"last_day\":null,\"each_cents\":null"));
}

static void t_event_name_exact_56_bytes_not_cut(ctest_t *test) {
    char name[MONEY_VENUE_TEXT + 1];
    const char *json;
    view_gaps_test_reset(BRANCH_FIRST);
    for (uint32_t index = 0; index < MONEY_VENUE_TEXT; index++) name[index] = 'A';
    name[MONEY_VENUE_TEXT] = '\0';
    view_gaps_test_event(1, BRANCH_FIRST, name);
    view_gaps_test_gaps()->gap[0] = (costs_gap){.kind = COSTS_GAP_CREW, .nights = 1u, .key = "long"};
    view_gaps_test_gaps()->count = 1;
    json = view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, name));
    CHECK(test, !view_gaps_test_says(json, "\xE2\x80\xA6"));
}

static void t_crew_per_hour_field_unit_is_hours(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    uint32_t bar = view_gaps_test_line("Bar", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t bartender = view_gaps_test_line("Bartender", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    costs_gap *gap = &view_gaps_test_gaps()->gap[0];
    *gap = (costs_gap){.kind = COSTS_GAP_CREW, .line = {bar, bartender}, .n_lines = 2, .nights = 1u, .key = "crew-01"};
    view_gaps_test_event(1, BRANCH_FIRST, "Opening");
    view_gaps_test_gaps()->count = 1;
    CHECK(test, view_gaps_test_says(view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS),
                                    "\"fields\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"asks_vat\":true,"
                                    "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                    "{\"id\":2,\"label\":\"Bartender\",\"unit\":\"hours\",\"asks_vat\":true,"
                                    "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null}]"));
}

static void t_crew_asks_vat_per_line(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    costs_book *book = view_gaps_test_book();
    uint32_t bar = view_gaps_test_line("Bar", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t host = view_gaps_test_line("Host", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    book->rate[0].said = (money_costs_rate_set){.fact = 10, .line = bar, .since_day = BRANCH_FIRST, .vat = 2000,
                                                .paid = MONEY_COSTS_PAID_CASH, .state = MONEY_COSTS_RATE_IS_SET,
                                                .amount_days = MONEY_COSTS_WEEKDAYS_ALL};
    book->rate[0].said.amounts[0] = 5000;
    book->n_rates = 1;
    costs_gap *gap = &view_gaps_test_gaps()->gap[0];
    *gap = (costs_gap){.kind = COSTS_GAP_CREW, .line = {bar, host}, .n_lines = 2, .nights = 1u, .key = "crew-01"};
    view_gaps_test_event(1, BRANCH_FIRST, "Opening");
    view_gaps_test_gaps()->count = 1;
    CHECK(test, view_gaps_test_says(view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS),
                                    "\"fields\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"asks_vat\":false,"
                                    "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},"
                                    "{\"id\":2,\"label\":\"Host\",\"unit\":\"people\",\"asks_vat\":true,"
                                    "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null}]"));
}

static void t_unpriced_line_asks_money_with_vat_when_unknown(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    uint32_t hours = view_gaps_test_line("Hours", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    uint32_t door = view_gaps_test_line("Door", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    costs_gaps *gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {hours}, .n_lines = 1, .nights = 1u,
                               .entries = 1u, .priced = false, .vat_known = false, .key = "h-unp"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {door}, .n_lines = 1, .nights = 1u,
                               .entries = 1u, .priced = false, .vat_known = true, .key = "d-unp"};
    gaps->count = 2;
    const char *json = view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"id\":\"h-unp\",\"kind\":\"line\",\"name\":\"Hours\",\"nights_count\":1,"));
    CHECK(test, view_gaps_test_says(json, "\"unit\":\"none\",\"month_day\":\"2027-01-01\",\"place\":1,\"of_count\":2,"));
    CHECK(test, view_gaps_test_says(json, "\"fields\":[{\"id\":1,\"label\":\"Hours\",\"unit\":\"money\",\"asks_vat\":true,"));
    CHECK(test, view_gaps_test_says(json, "\"fields\":[{\"id\":1,\"label\":\"Door\",\"unit\":\"money\",\"asks_vat\":false,"));
}

static void t_per_and_entries_count_match_event_night_and_bill(ctest_t *test) {
    view_gaps_test_reset(BRANCH_FIRST);
    uint32_t event_line = view_gaps_test_line("Usher", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    uint32_t night_line = view_gaps_test_line("Door", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t bill_line = view_gaps_test_line("Power", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    costs_gaps *gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {event_line}, .n_lines = 1, .nights = 1u, .entries = 1u, .key = "ev1"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {event_line}, .n_lines = 1, .nights = 1u, .entries = 2u, .key = "ev2"};
    gaps->gap[2] = (costs_gap){.kind = COSTS_GAP_CREW, .line = {event_line, night_line}, .n_lines = 2, .nights = 1u, .entries = 3u, .key = "mix"};
    gaps->gap[3] = (costs_gap){.kind = COSTS_GAP_BILL, .line = {bill_line}, .n_lines = 1, .entries = 1u, .key = "bill"};
    gaps->count = 4;
    const char *json = view_gaps_test_written(BRANCH_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"id\":\"ev1\",\"kind\":\"line\",\"name\":\"Usher\"") &&
                view_gaps_test_says(json, "\"per\":\"event\",\"entries_count\":1,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"ev2\",\"kind\":\"line\",\"name\":\"Usher\"") &&
                view_gaps_test_says(json, "\"per\":\"event\",\"entries_count\":2,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"mix\",\"kind\":\"crew\"") &&
                view_gaps_test_says(json, "\"per\":\"night\",\"entries_count\":3,"));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"bill\",\"kind\":\"bill\"") &&
                view_gaps_test_says(json, "\"per\":null,\"entries_count\":null"));
}

CTEST_SUITE("view_gaps_sheet_branch",
            {"units_match_how_the_line_is_counted", t_units_match_how_the_line_is_counted},
            {"same_days_checks_only_real_nights_between", t_same_days_checks_only_real_nights_between},
            {"crew_picks_earliest_active_event_and_eight_labels", t_crew_picks_earliest_active_event_and_eight_labels},
            {"unsafe_amounts_and_bad_lines_stay_unknown", t_unsafe_amounts_and_bad_lines_stay_unknown},
            {"event_name_exact_56_bytes_not_cut", t_event_name_exact_56_bytes_not_cut},
            {"crew_per_hour_field_unit_is_hours", t_crew_per_hour_field_unit_is_hours},
            {"crew_asks_vat_per_line", t_crew_asks_vat_per_line},
            {"unpriced_line_asks_money_with_vat_when_unknown", t_unpriced_line_asks_money_with_vat_when_unknown},
            {"per_and_entries_count_match_event_night_and_bill", t_per_and_entries_count_match_event_night_and_bill})
