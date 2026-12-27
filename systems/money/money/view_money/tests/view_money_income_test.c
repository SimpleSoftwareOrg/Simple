#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

static const char unavailable[] = "the money data is not available.\n";

static vmb_direct_run run;

static bool shows(const money_answered_income *answered, bool is_error, const char *text) {
    const vmb_reply reply = {is_error, text};
    return vmb_income_reply_is(answered, &reply);
}

static bool night_of(int64_t bar_cents, int64_t door_cents, uint32_t visitors) {
    int32_t night = vmb_night("2026-03-14");
    if (!vmb_reset() || !vmb_totals(night, bar_cents, door_cents)) return false;
    vmb_record(night)->visitors = visitors;
    return true;
}

static void t_a_first_income_shows_the_new_figures(ctest_t *test) {
    money_answered_income answered = vmb_income(MONEY_OUTCOME_CHANGED, "2026-03-14");
    CHECK(test, night_of(70000, 28000, 120));
    CHECK(test, shows(&answered, false,
                      "Set.\nIncome of night 2026-03-14 (Saturday): 980.00 EUR = bar 700.00, door 280.00, visitors 120, "
                      "gross (VAT included).\n"));
    CHECK(test, night_of(70000, 28000, 0));
    CHECK(test, shows(&answered, false,
                      "Set.\nIncome of night 2026-03-14 (Saturday): 980.00 EUR = bar 700.00, door 280.00, gross (VAT "
                      "included).\n"));
}

static void t_a_correction_shows_the_old_and_the_new_figures(ctest_t *test) {
    money_answered_income answered = vmb_income(MONEY_OUTCOME_CHANGED, "2026-03-14");
    answered.before_source = MONEY_SOURCE_TOTALS;
    answered.before_bar_cents = 65050;
    answered.before_door_cents = 28000;
    answered.before_visitors = 110;
    CHECK(test, night_of(70000, 28000, 120));
    CHECK(test, shows(&answered, false,
                      "Set; before it was bar 650.50, door 280.00, visitors 110.\nIncome of night 2026-03-14 (Saturday): "
                      "980.00 EUR = bar 700.00, door 280.00, visitors 120, gross (VAT included).\n"));
    answered.before_visitors = 0;
    CHECK(test, vmb_income_shows(&answered) && vmb_has("Set; before it was bar 650.50, door 280.00.\n"));
}

static void t_the_same_income_is_unchanged(ctest_t *test) {
    money_answered_income answered = vmb_income(MONEY_OUTCOME_UNCHANGED, "2026-03-14");
    CHECK(test, night_of(70000, 28000, 120));
    CHECK(test, shows(&answered, false,
                      "Unchanged.\nIncome of night 2026-03-14 (Saturday): 980.00 EUR = bar 700.00, door 280.00, visitors "
                      "120, gross (VAT included).\n"));
}

static void t_each_refusal_says_why(ctest_t *test) {
    money_answered_income answered = vmb_income(MONEY_OUTCOME_REFUSED, "2026-03-14");
    CHECK(test, vmb_reset());
    answered.reason = MONEY_SALES_REJECT_HAS_RECEIPTS;
    CHECK(test, shows(&answered, true,
                      "Refused: the night of 2026-03-14 has POS receipts, and receipts always count; nothing changed.\n"));
    answered.reason = MONEY_SALES_REJECT_BAD_TIME;
    CHECK(test, shows(&answered, true,
                      "Refused: the night of 2026-03-14 is not over; it ends 2026-03-15 12:00; nothing changed.\n"));
    answered.reason = MONEY_SALES_REJECT_FULL;
    CHECK(test, shows(&answered, true, "Refused: the income table is full (1024 nights); nothing changed.\n"));
    answered.reason = 3;
    CHECK(test, shows(&answered, true, "Refused: the income is not valid (reason 3); nothing changed.\n"));
}

static void t_get_shows_the_visitors_of_such_a_night(ctest_t *test) {
    money_answered_money get = vmb_get_night("2026-03-14");
    CHECK(test, night_of(70000, 28000, 120));
    CHECK(test, vmb_shows(&get) &&
                    vmb_has("Income 980.00 EUR (gross, VAT included): bar 700.00, door 280.00.\nVisitors 120.\nForecast"));
    CHECK(test, night_of(70000, 28000, 0));
    CHECK(test, vmb_shows(&get) && !vmb_has("isitors"));
}

static void t_list_shows_the_visitors_of_such_a_night(ctest_t *test) {
    money_answered_money list = vmb_list("2026-03-14", "2026-03-14", 0);
    CHECK(test, night_of(70000, 28000, 120));
    CHECK(test, vmb_shows(&list) && vmb_has("| income 980.00 = bar 700.00 + door 280.00, visitors 120 | forecast"));
    CHECK(test, night_of(70000, 28000, 0));
    CHECK(test, vmb_shows(&list) && !vmb_has("isitors"));
}

static void t_an_argument_text_of_the_tool_is_shown(ctest_t *test) {
    money_answered_money answered = vmb_answered(MONEY_TOOL_SET_NIGHT_INCOME, MONEY_OUTCOME_BAD_ARGUMENTS);
    const vmb_reply reply = {true, "bar: required.\n"};
    const vmb_reply broken = {true, unavailable};
    CHECK(test, vmb_reset() && vmb_reply_is(&answered, "bar: required.", &reply));
    answered.outcome = MONEY_OUTCOME_CHANGED;
    CHECK(test, vmb_reply_is(&answered, "", &broken));
    answered.outcome = MONEY_OUTCOME_READ;
    CHECK(test, vmb_reply_is(&answered, "", &broken));
}

static void t_an_answer_that_cannot_be_is_broken(ctest_t *test) {
    money_answered_income answered = vmb_income(MONEY_OUTCOME_CHANGED, "2026-03-14");
    core_str_t text = {.ptr = "", .len = 0};
    bool is_error = false;
    CHECK(test, night_of(70000, 28000, 120));
    answered.night = MONEY_NIGHT_MAX + 1;
    CHECK(test, shows(&answered, true, unavailable));
    answered.night = MONEY_NIGHT_MIN - 1;
    CHECK(test, shows(&answered, true, unavailable));
    answered = vmb_income(MONEY_OUTCOME_CHANGED, "2026-03-14");
    answered.call.ticket.tool = MONEY_TOOL_SET_NIGHT_FORECAST;
    CHECK(test, shows(&answered, true, unavailable));
    answered = vmb_income(MONEY_OUTCOME_CHANGED, "2026-03-14");
    run.reads_missing = 3;
    vmb_direct_income(&answered, &run);
    CHECK(test, vmb_direct_text(&run, &text, &is_error) && is_error);
    CHECK(test, text.len == strlen(unavailable) && memcmp(text.ptr, unavailable, text.len) == 0);
    run.reads_missing = 0;
}

static void t_a_night_without_totals_has_none(ctest_t *test) {
    money_answered_income answered = vmb_income(MONEY_OUTCOME_CHANGED, "2026-03-14");
    CHECK(test, vmb_reset());
    CHECK(test, shows(&answered, false, "Set.\nIncome of night 2026-03-14 (Saturday): none set by hand.\n"));
}

CTEST_SUITE("view_money_income",
            {"a_first_income_shows_the_new_figures", t_a_first_income_shows_the_new_figures},
            {"a_correction_shows_the_old_and_the_new_figures", t_a_correction_shows_the_old_and_the_new_figures},
            {"the_same_income_is_unchanged", t_the_same_income_is_unchanged},
            {"each_refusal_says_why", t_each_refusal_says_why},
            {"get_shows_the_visitors_of_such_a_night", t_get_shows_the_visitors_of_such_a_night},
            {"list_shows_the_visitors_of_such_a_night", t_list_shows_the_visitors_of_such_a_night},
            {"an_argument_text_of_the_tool_is_shown", t_an_argument_text_of_the_tool_is_shown},
            {"an_answer_that_cannot_be_is_broken", t_an_answer_that_cannot_be_is_broken},
            {"a_night_without_totals_has_none", t_a_night_without_totals_has_none})
