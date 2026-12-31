#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

enum { PAIRED = 70, PLAIN_CENTS = 1280, ODD_CENTS = 1420, TIPPED = 64, STEP_S = 300, DAY_S = 86400 };

static const char card_example[] =
    "Night 2026-11-28 (Saturday): final on both sides.\n"
    "Viva card: 912.40 EUR in 71 payments.\n"
    "Receipts paid by card: 897.40 EUR; tips on the receipts: 64.00 EUR.\n"
    "Difference: Viva has 15.00 EUR more than the receipts.\n"
    "Matched one to one: 70 (69 within 10 minutes, 1 within an hour, 0 later in the night).\n"
    "Viva payments without a receipt: 1, 15.00 EUR.\n"
    "- 2026-11-29 01:12 15.00 EUR terminal 7001 payment 0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f\n"
    "Receipts paid by card without a Viva payment: 0, 0.00 EUR.\n"
    "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night 2026-11-28 keeps "
    "its own record):\n"
    "- 1 payment of 15.00 EUR, at 01:12.\n";

static const char sunday_head[] =
    "Night 2026-11-29 (Sunday): not final: Viva read up to 2026-11-29 18:00, receipts taken in up to 2026-11-29 "
    "18:00.\n"
    "Viva card: 22.00 EUR in 1 payment.\n"
    "Viva's own tip figure: 2.00 EUR.\n"
    "Other Viva sources (not the venue's terminals): 1 payment, 9.00 EUR, not compared.\n"
    "Not counted: 1 Viva row, 5.00 EUR (failed, pending, refunded, cancelled, disputed or not a card charge).\n"
    "Receipts paid by card: 7.00 EUR; tips on the receipts: 0.00 EUR.\n"
    "Difference: Viva has 15.00 EUR more than the receipts.\n"
    "Matched one to one: 0 (0 within 10 minutes, 0 within an hour, 0 later in the night).\n"
    "Viva payments without a receipt: 1, 22.00 EUR.\n";

static bool paired_night(void) {
    int64_t first = card_local("2026-11-28", 22, 0);
    for (uint32_t position = 0; position < PAIRED; position++) {
        int64_t receipt_utc = first + (int64_t)position * STEP_S;
        bool odd = position == PAIRED - 1u;
        int32_t cents = odd ? ODD_CENTS : PLAIN_CENTS;
        if (!card_receipt(100u + position, receipt_utc, cents, position < TIPPED ? 100 : 0)) return false;
        if (!card_sale(500u + position, receipt_utc + (odd ? 1200 : 60), cents)) return false;
    }
    return true;
}

static bool example_story(void) {
    bank_cardpay_sale lone;
    if (!card_open() || !paired_night()) return false;
    lone = card_sale_of(900, card_local("2026-11-29", 1, 12), 1500);
    if (!wallet_id_from_text(core_str_from_cstr("0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f"), lone.sale_id)) return false;
    if (!card_put_sale(&lone)) return false;
    return card_viva_up_to(card_local("2026-11-29", 18, 0)) && card_receipts_up_to(card_local("2026-11-29", 18, 0));
}

static void t_the_card_income_example_is_exact(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-28");
    CHECK(test, example_story());
    CHECK(test, card_says(&answered, card_example));
}

static void t_one_night_shows_every_viva_figure_that_is_not_zero(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    bool is_error = true;
    const char *text;
    CHECK(test, card_story_week());
    text = card_text(&answered, &is_error);
    CHECK(test, !is_error);
    CHECK(test, strncmp(text, sunday_head, strlen(sunday_head)) == 0);
    CHECK(test, strncmp(card_line(text, 9), "- 2026-11-29 21:00 22.00 EUR terminal 7001 payment ", 51) == 0);
    CHECK_EQ_STR(test, card_line(text, 10), "Receipts paid by card without a Viva payment: 1, 7.00 EUR.");
    CHECK_EQ_STR(test, card_line(text, 11), "- 2026-11-29 22:00 7.00 EUR receipt 40");
    CHECK_EQ_STR(test, card_line(text, 12),
                 "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night "
                 "2026-11-29 keeps its own record) (the night is not final; this may change):");
    CHECK_EQ_STR(test, card_line(text, 13), "- 1 payment of 22.00 EUR, at 21:00.");
    CHECK_EQ_U64(test, card_lines(text), 14);
}

static void t_a_night_without_records_and_a_future_night(ctest_t *test) {
    bank_answered_card empty = card_night("2026-11-20");
    bank_answered_card future = card_night("2026-12-02");
    CHECK(test, card_story_week());
    CHECK(test, card_says(&empty, "Night 2026-11-20 (Friday): no card payments on either side.\n"));
    CHECK(test, card_says(&future, "Night 2026-12-02 (Wednesday): not started.\n"));
}

static void t_a_side_never_read_says_so(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    bool is_error = true;
    CHECK(test, card_open());
    CHECK(test, card_receipt(1, card_local("2026-11-29", 22, 0), 700, 0));
    CHECK_EQ_STR(test, card_line(card_text(&answered, &is_error), 0),
                 "Night 2026-11-29 (Sunday): not final: Viva not read yet, receipts not taken in yet.");
}

static void t_a_night_with_a_record_after_tonight_is_not_started(ctest_t *test) {
    bank_answered_card answered = card_night("2026-12-01");
    bool is_error = true;
    CHECK(test, card_story_week());
    CHECK(test, card_sale(77, card_local("2026-12-01", 20, 0), 900));
    CHECK_EQ_STR(test, card_line(card_text(&answered, &is_error), 0), "Night 2026-12-01 (Tuesday): not started.");
}

static void t_summer_and_winter_times_are_local(ctest_t *test) {
    bank_answered_card summer = card_night("2026-07-10");
    bank_answered_card winter = card_night("2026-01-10");
    bool is_error = true;
    CHECK(test, card_open());
    CHECK(test, card_sale(1, (int64_t)card_day("2026-07-10") * DAY_S + 21 * 3600 + 30 * 60, 1000));
    CHECK(test, card_sale(2, (int64_t)card_day("2026-01-10") * DAY_S + 21 * 3600 + 30 * 60, 1000));
    CHECK(test, strncmp(card_line(card_text(&summer, &is_error), 6), "- 2026-07-11 00:30 10.00 EUR terminal 7001 payment ", 51) == 0);
    CHECK(test, strncmp(card_line(card_text(&winter, &is_error), 6), "- 2026-01-10 23:30 10.00 EUR terminal 7001 payment ", 51) == 0);
}

static void t_late_batch_and_grouped_suggestions(ctest_t *test) {
    enum { DOOR_PAYMENTS = 10, DOOR_CENTS = 500, BATCH_RECEIPTS = 4, BATCH_DELAY_S = 18000 };
    bank_answered_card answered = card_night("2026-11-28");
    bool is_error = true;
    const char *text;
    CHECK(test, card_open());
    for (uint32_t index = 0; index < DOOR_PAYMENTS; index++) {
        CHECK(test, card_sale(100u + index, card_local("2026-11-28", 19, 12) + (int64_t)index * STEP_S, DOOR_CENTS));
    }
    for (uint32_t index = 0; index < BATCH_RECEIPTS; index++) {
        CHECK(test, card_receipt(100u + index, card_local("2026-11-28", 19, 12) + BATCH_DELAY_S + (int64_t)index,
                                 DOOR_CENTS, 0));
    }
    text = card_text(&answered, &is_error);
    CHECK(test, !is_error);
    CHECK(test, strstr(text, "Matched one to one: 4 (0 within 10 minutes, 0 within an hour, 4 later in the night).\n") != NULL);
    CHECK(test, strstr(text, "Viva payments without a receipt: 6, 30.00 EUR.\n") != NULL);
    CHECK(test, strstr(text, "- 6 payments of 5.00 EUR, at 19:32, 19:37, 19:42, 19:47, 19:52, 19:57.\n") != NULL);
}

static void t_more_than_eight_grouped_times_end_with_ellipsis(ctest_t *test) {
    enum { DOOR_PAYMENTS = 10, DOOR_CENTS = 500 };
    bank_answered_card answered = card_night("2026-11-28");
    bool is_error = true;
    const char *text;
    CHECK(test, card_open());
    for (uint32_t index = 0; index < DOOR_PAYMENTS; index++) {
        CHECK(test, card_sale(200u + index, card_local("2026-11-28", 19, 12) + (int64_t)index * STEP_S, DOOR_CENTS));
    }
    text = card_text(&answered, &is_error);
    CHECK(test, !is_error);
    CHECK(test, strstr(text, "- 10 payments of 5.00 EUR, at 19:12, 19:17, 19:22, 19:27, 19:32, 19:37, 19:42, 19:47, ...\n") != NULL);
}

static void t_nine_grouped_times_show_eight_and_ellipsis(ctest_t *test) {
    enum { DOOR_PAYMENTS = 9, DOOR_CENTS = 500 };
    bank_answered_card answered = card_night("2026-11-28");
    bool is_error = true;
    const char *text;
    CHECK(test, card_open());
    for (uint32_t index = 0; index < DOOR_PAYMENTS; index++) {
        CHECK(test, card_sale(250u + index, card_local("2026-11-28", 19, 12) + (int64_t)index * STEP_S, DOOR_CENTS));
    }
    text = card_text(&answered, &is_error);
    CHECK(test, !is_error);
    CHECK(test, strstr(text, "- 9 payments of 5.00 EUR, at 19:12, 19:17, 19:22, 19:27, 19:32, 19:37, 19:42, 19:47, ...\n") != NULL);
}

static bool seed_sort_groups(int64_t base) {
    if (!card_open() || !card_sale(1, base, 1000)) return false;
    if (!card_sale(2, base + 60, 500) || !card_sale(3, base + 120, 500)) return false;
    if (!card_sale(4, base + 180, -500) || !card_sale(5, base + 240, 400)) return false;
    return card_sale(6, base + 300, 400) && card_sale(7, base + 360, 400);
}

static void t_suggestion_groups_sort_by_sum_then_amount(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-28");
    bool is_error = true;
    CHECK(test, seed_sort_groups(card_local("2026-11-28", 20, 0)));
    const char *text = card_text(&answered, &is_error);
    const char *s400 = strstr(text, "- 3 payments of 4.00 EUR,");
    const char *s1000 = strstr(text, "- 1 payment of 10.00 EUR,");
    const char *s500 = strstr(text, "- 2 payments of 5.00 EUR,");
    const char *sneg = strstr(text, "- 1 payment of -5.00 EUR,");
    CHECK(test, !is_error && s400 != NULL && s1000 != NULL && s500 != NULL && sneg != NULL);
    CHECK(test, s400 < s1000 && s1000 < s500 && s500 < sneg);
}

static void t_totals_only_night_says_only_totals_and_lists_no_missing(ctest_t *test) {
    enum { PAYMENTS = 5, AMOUNT = 500 };
    bank_answered_card answered = card_night("2026-11-28");
    bool is_error = true;
    CHECK(test, card_open());
    for (uint32_t index = 0; index < PAYMENTS; index++) {
        CHECK(test, card_sale(300u + index, card_local("2026-11-28", 20, 0) + (int64_t)index * STEP_S, AMOUNT));
    }
    card_sales()->nights[0] = (money_sales_shared_night){.night = card_day("2026-11-28"), .source = MONEY_SOURCE_TOTALS};
    card_sales()->n_nights = 1;
    const char *text = card_text(&answered, &is_error);
    CHECK(test, !is_error && strstr(text, "Payments cannot be matched one by one: only totals are kept.\n") != NULL);
    CHECK(test, strstr(text, "Viva payments without a receipt") == NULL);
    card_bank()->frozen_up_to_night = card_day("2026-11-28");
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "older than the kept Viva payments and only totals are kept.\n") != NULL);
}

static bool seed_wednesday_batches(int64_t base) {
    enum { BATCH = 5, DELAY_S = 10800, GROUP_A = 700, GROUP_B = 1100 };
    for (uint32_t index = 0; index < 13u; index++) {
        if (!card_sale(100u + index, base + 1200 + (int64_t)index * 60, GROUP_A)) return false;
    }
    for (uint32_t index = 0; index < 10u; index++) {
        if (!card_sale(200u + index, base + 2400 + (int64_t)index * 60, GROUP_B)) return false;
    }
    for (uint32_t index = 0; index < BATCH; index++) {
        if (!card_receipt(100u + index, base + 1200 + DELAY_S + (int64_t)index * 10, GROUP_A, 0)) return false;
        if (!card_receipt(200u + index, base + 2400 + DELAY_S + 600 + (int64_t)index * 10, GROUP_B, 0)) return false;
    }
    return true;
}

static bool seed_wednesday(void) {
    enum { NEAR = 14 };
    int64_t base = card_local("2026-11-25", 19, 0);
    if (!card_open()) return false;
    for (uint32_t index = 0; index < NEAR; index++) {
        if (!card_sale(10u + index, base + (int64_t)index * 60, 1500 + (int32_t)index * 100)) return false;
        if (!card_receipt(10u + index, base + (int64_t)index * 60 + 60, 1500 + (int32_t)index * 100, 0)) return false;
    }
    if (!seed_wednesday_batches(base)) return false;
    return card_viva_up_to(card_local("2026-11-26", 18, 0)) && card_receipts_up_to(card_local("2026-11-26", 18, 0));
}

static void t_wednesday_night_names_only_the_thirteen_missing_payments(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-25");
    bool is_error = true;
    CHECK(test, seed_wednesday());
    const char *text = card_text(&answered, &is_error);
    CHECK(test, !is_error && strstr(text, "Night 2026-11-25 (Wednesday): final on both sides.\n") != NULL);
    CHECK(test, strstr(text, "Matched one to one: 24 (14 within 10 minutes, 0 within an hour, 10 later in the night).\n") != NULL);
    CHECK(test, strstr(text, "Viva payments without a receipt: 13, 111.00 EUR.\n") != NULL);
    CHECK(test, strstr(text, "- 8 payments of 7.00 EUR, at ") != NULL);
    CHECK(test, strstr(text, "- 5 payments of 11.00 EUR, at ") != NULL);
    CHECK(test, strstr(text, "Receipts paid by card without a Viva payment: 0, 0.00 EUR.\n") != NULL);
}

CTEST_SUITE("view_card_night",
            {"the_card_income_example_is_exact", t_the_card_income_example_is_exact},
            {"one_night_shows_every_viva_figure_that_is_not_zero", t_one_night_shows_every_viva_figure_that_is_not_zero},
            {"a_night_without_records_and_a_future_night", t_a_night_without_records_and_a_future_night},
            {"a_side_never_read_says_so", t_a_side_never_read_says_so},
            {"a_night_with_a_record_after_tonight_is_not_started", t_a_night_with_a_record_after_tonight_is_not_started},
            {"summer_and_winter_times_are_local", t_summer_and_winter_times_are_local},
            {"late_batch_and_grouped_suggestions", t_late_batch_and_grouped_suggestions},
            {"more_than_eight_grouped_times_end_with_ellipsis", t_more_than_eight_grouped_times_end_with_ellipsis},
            {"nine_grouped_times_show_eight_and_ellipsis", t_nine_grouped_times_show_eight_and_ellipsis},
            {"suggestion_groups_sort_by_sum_then_amount", t_suggestion_groups_sort_by_sum_then_amount},
            {"totals_only_night_says_only_totals_and_lists_no_missing", t_totals_only_night_says_only_totals_and_lists_no_missing},
            {"wednesday_night_names_only_the_thirteen_missing_payments", t_wednesday_night_names_only_the_thirteen_missing_payments})
