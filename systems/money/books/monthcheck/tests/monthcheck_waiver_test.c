#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { JOURNAL = 2, SCANNED = 23 };

typedef struct journal_month {
    int64_t summed_payments[BOOKS_AMOUNTS];
    int64_t printed_payments[BOOKS_AMOUNTS];
    int64_t summed_vat[BOOKS_AMOUNTS];
    int64_t printed_vat[BOOKS_AMOUNTS];
} journal_month;

static const int64_t clean_payments[BOOKS_AMOUNTS] = {10000, 20000, 0, 30000, 0};
static const int64_t clean_vat[BOOKS_AMOUNTS] = {0, 30000, 0, 0, 5000};
static const int64_t nothing[BOOKS_AMOUNTS] = {0, 0, 0, 0, 0};

static monthcheck_list list;

static const monthcheck_item *fiscal_item(void) {
    return &list.items[BOOKS_ITEM_FISCAL - 1u];
}

static bool reported(uint8_t device, uint8_t kind, uint8_t source, const int64_t *amounts) {
    return world_report(&(world_report_spec){.device = device, .kind = kind, .source = source,
                                             .month = "2026-11-01", .amounts = amounts,
                                             .file = source == BOOKS_REPORT_PRINTED ? SCANNED : 0});
}

static bool journal(const journal_month *month) {
    return world_clean_month() && world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, "2026-01-01") == JOURNAL &&
           reported(JOURNAL, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_ZSUM, month->summed_payments) &&
           reported(JOURNAL, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, month->printed_payments) &&
           reported(JOURNAL, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM, month->summed_vat) &&
           reported(JOURNAL, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, month->printed_vat);
}

static bool waive(uint8_t device, uint8_t report) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_FISCAL,
                                         .action = BOOKS_MARK_WAIVE, .subject = device, .report = report,
                                         .decided_s = world_utc("2026-12-05", WORLD_NOON)});
}

static bool differs_by(int64_t cents) {
    return world_check("2026-11-01", "2026-12-08", &list) && fiscal_item()->state == MONTHCHECK_OPEN &&
           fiscal_item()->code == MONTHCHECK_CODE_PRINTED_DIFFERS && fiscal_item()->subject == JOURNAL &&
           fiscal_item()->amount_cents == cents;
}

static bool fiscal_state_is(uint8_t state) {
    return world_check("2026-11-01", "2026-12-08", &list) && fiscal_item()->state == state;
}

static void t_a_difference_of_a_waived_kind_no_longer_counts(ctest_t *test) {
    static const journal_month payments = {.printed_payments = {300, 0, 0, 300, 0}};
    static const journal_month vat = {.printed_vat = {0, 1200, 0, 0, 200}};
    CHECK(test, journal(&payments) && waive(JOURNAL, BOOKS_REPORT_PAYMENTS));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
    CHECK(test, journal(&vat) && waive(JOURNAL, BOOKS_REPORT_VAT));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
}

static void t_a_difference_of_the_other_kind_still_counts(ctest_t *test) {
    static const journal_month payments = {.printed_payments = {300, 0, 0, 300, 0}};
    static const journal_month vat = {.printed_vat = {0, 1200, 0, 0, 200}};
    CHECK(test, journal(&payments) && waive(JOURNAL, BOOKS_REPORT_VAT));
    CHECK(test, differs_by(300));
    CHECK(test, journal(&vat) && waive(JOURNAL, BOOKS_REPORT_PAYMENTS));
    CHECK(test, differs_by(1200));
}

static void t_the_other_kind_may_differ_by_one_euro(ctest_t *test) {
    static const journal_month within = {.printed_payments = {300, 0, 0, 300, 0}, .printed_vat = {100, 0, 0, 0, 0}};
    static const journal_month beyond = {.printed_payments = {300, 0, 0, 300, 0}, .printed_vat = {101, 0, 0, 0, 0}};
    static const journal_month below = {.printed_payments = {300, 0, 0, 300, 0}, .summed_vat = {101, 0, 0, 0, 0}};
    CHECK(test, journal(&within) && waive(JOURNAL, BOOKS_REPORT_PAYMENTS));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
    CHECK(test, journal(&beyond) && waive(JOURNAL, BOOKS_REPORT_PAYMENTS));
    CHECK(test, differs_by(101));
    CHECK(test, journal(&below) && waive(JOURNAL, BOOKS_REPORT_PAYMENTS));
    CHECK(test, differs_by(-101));
}

static void t_without_a_waiver_one_euro_is_agreement(ctest_t *test) {
    static const journal_month within = {.printed_payments = {100, 0, 0, 100, 0}, .summed_vat = {100, 0, 0, 0, 0}};
    static const journal_month beyond = {.printed_payments = {101, 0, 0, 101, 0}};
    CHECK(test, journal(&within));
    CHECK(test, fiscal_state_is(MONTHCHECK_DONE));
    CHECK(test, journal(&beyond));
    CHECK(test, differs_by(101));
}

static void t_the_largest_difference_is_named_with_its_sign(ctest_t *test) {
    static const journal_month below = {.summed_payments = {0, 500, 0, 300, 0}, .printed_payments = {200, 0, 0, 0, 0}};
    static const journal_month refunds = {.summed_payments = {0, 0, 0, 0, 0}, .printed_payments = {0, 0, 0, 0, 400}};
    static const journal_month groups = {.summed_payments = {600, 0, 0, 600, 0}, .printed_vat = {0, 0, 0, 700, 0}};
    CHECK(test, journal(&below));
    CHECK(test, differs_by(-500));
    CHECK(test, journal(&refunds));
    CHECK(test, differs_by(400));
    CHECK(test, journal(&groups));
    CHECK(test, differs_by(700));
}

static void t_a_waived_vat_report_need_not_add_up(ctest_t *test) {
    const int64_t wrong_vat[BOOKS_AMOUNTS] = {0, 30000, 0, 0, 4000};
    CHECK(test, world_clean_month() && reported(1, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, wrong_vat));
    CHECK(test, waive(1, BOOKS_REPORT_PAYMENTS));
    CHECK(test, fiscal_state_is(MONTHCHECK_OPEN));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_VAT_NOT_ADDING_UP);
    CHECK(test, waive(1, BOOKS_REPORT_VAT));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
}

static bool door_till(void) {
    return world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_POS, "2026-01-01") == 2 &&
           reported(2, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, nothing) &&
           reported(2, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, nothing);
}

static bool receipts_differ(uint8_t register_kind, int64_t cents) {
    return fiscal_state_is(MONTHCHECK_OPEN) && fiscal_item()->code == MONTHCHECK_CODE_RECEIPTS_DIFFER &&
           fiscal_item()->subject == register_kind && fiscal_item()->amount_cents == cents;
}

static void t_the_door_is_compared_with_its_receipts_too(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, fiscal_state_is(MONTHCHECK_DONE));
    CHECK(test, world_receipt("2026-11-14", BOOKS_REGISTER_DOOR, 700, 0));
    CHECK(test, receipts_differ(BOOKS_REGISTER_DOOR, -700));
}

static void t_a_difference_in_refunds_or_in_a_vat_group_is_named(ctest_t *test) {
    const int64_t refunds[BOOKS_AMOUNTS] = {10000, 20000, 0, 30000, 400};
    const int64_t groups[BOOKS_AMOUNTS] = {0, 30000, 0, 900, 5000};
    CHECK(test, world_clean_month() && reported(1, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, refunds));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 400));
    CHECK(test, world_clean_month() && reported(1, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, groups));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 900));
}

static void t_a_waiver_at_the_door_does_not_silence_the_bar(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, world_receipt("2026-11-14", BOOKS_REGISTER_BAR, 2500, 0));
    CHECK(test, waive(2, BOOKS_REPORT_BOTH));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, -2500));
    CHECK(test, waive(1, BOOKS_REPORT_BOTH));
    CHECK(test, !fiscal_state_is(MONTHCHECK_OPEN));
}

static const int64_t payments_500_over[BOOKS_AMOUNTS] = {60000, 20000, 0, 80000, 0};
static const int64_t group_900_over[BOOKS_AMOUNTS] = {0, 30000, 0, 90000, 5000};

static bool bar_report(uint8_t kind, const int64_t *amounts) {
    return reported(1, kind, BOOKS_REPORT_PRINTED, amounts);
}

static bool ready_is(uint8_t ready) {
    return world_check("2026-11-01", "2026-12-09", &list) && list.ready == ready;
}

static void t_a_waived_vat_report_leaves_the_payments_compared(ctest_t *test) {
    CHECK(test, world_clean_month() && bar_report(BOOKS_REPORT_PAYMENTS, payments_500_over));
    CHECK(test, waive(1, BOOKS_REPORT_VAT));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 50000));
    CHECK(test, ready_is(0));
    CHECK(test, waive(1, BOOKS_REPORT_PAYMENTS));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
    CHECK(test, ready_is(1));
}

static void t_a_waived_payments_report_leaves_the_vat_compared(ctest_t *test) {
    CHECK(test, world_clean_month() && bar_report(BOOKS_REPORT_VAT, group_900_over));
    CHECK(test, waive(1, BOOKS_REPORT_PAYMENTS));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 90000));
    CHECK(test, waive(1, BOOKS_REPORT_VAT));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
}

static bool both_reports_differ_with(uint8_t waived) {
    return world_clean_month() && bar_report(BOOKS_REPORT_PAYMENTS, payments_500_over) &&
           bar_report(BOOKS_REPORT_VAT, group_900_over) && waive(1, waived);
}

static void t_the_amount_is_of_the_part_that_is_not_waived(ctest_t *test) {
    CHECK(test, both_reports_differ_with(BOOKS_REPORT_VAT));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 50000));
    CHECK(test, both_reports_differ_with(BOOKS_REPORT_PAYMENTS));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 90000));
    CHECK(test, both_reports_differ_with(BOOKS_REPORT_BOTH));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
}

static void t_a_waived_report_entered_later_is_done_only_when_it_agrees(ctest_t *test) {
    CHECK(test, world_clean_month() && waive(1, BOOKS_REPORT_VAT));
    CHECK(test, fiscal_state_is(MONTHCHECK_DONE));
    CHECK(test, bar_report(BOOKS_REPORT_VAT, group_900_over));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
    CHECK(test, bar_report(BOOKS_REPORT_VAT, clean_vat));
    CHECK(test, fiscal_state_is(MONTHCHECK_DONE));
}

static bool second_bar_till(void) {
    static const int64_t cash_only[BOOKS_AMOUNTS] = {10000, 0, 0, 10000, 0};
    static const int64_t cash_vat[BOOKS_AMOUNTS] = {0, 10000, 0, 0, 1667};
    return world_clean_month() && world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01") == 2 &&
           bar_report(BOOKS_REPORT_PAYMENTS, cash_only) && bar_report(BOOKS_REPORT_VAT, cash_vat);
}

static void t_two_tills_with_one_vat_report_waived_are_compared_by_payments(ctest_t *test) {
    static const int64_t card_only[BOOKS_AMOUNTS] = {0, 20000, 0, 20000, 0};
    static const int64_t card_short[BOOKS_AMOUNTS] = {0, 17000, 0, 17000, 0};
    CHECK(test, second_bar_till() && waive(2, BOOKS_REPORT_VAT));
    CHECK(test, reported(2, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, card_only));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
    CHECK(test, reported(2, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, card_short));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, -3000));
}

static bool missing_report(uint8_t device, uint8_t kind) {
    return fiscal_state_is(MONTHCHECK_OPEN) && fiscal_item()->code == MONTHCHECK_CODE_REPORT_MISSING &&
           fiscal_item()->subject == device && fiscal_item()->count == kind * 4u + BOOKS_REPORT_PRINTED;
}

static void t_a_missing_report_nobody_waived_is_named_before_the_comparison(ctest_t *test) {
    CHECK(test, second_bar_till() && waive(2, BOOKS_REPORT_VAT));
    CHECK(test, missing_report(2, BOOKS_REPORT_PAYMENTS));
    CHECK(test, second_bar_till() && waive(1, BOOKS_REPORT_VAT) && waive(2, BOOKS_REPORT_PAYMENTS));
    CHECK(test, missing_report(2, BOOKS_REPORT_VAT));
}

static void t_a_waived_journal_device_does_not_silence_the_till_beside_it(ctest_t *test) {
    CHECK(test, world_clean_month() && bar_report(BOOKS_REPORT_PAYMENTS, payments_500_over));
    CHECK(test, world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_NONE, "2026-01-01") == JOURNAL);
    CHECK(test, waive(JOURNAL, BOOKS_REPORT_BOTH));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 50000));
    CHECK(test, bar_report(BOOKS_REPORT_PAYMENTS, clean_payments));
    CHECK(test, fiscal_state_is(MONTHCHECK_WAIVED));
}

static void t_a_waiver_of_a_till_no_longer_in_use_silences_nothing(ctest_t *test) {
    books_fiscal_device_set second;
    CHECK(test, world_clean_month() && bar_report(BOOKS_REPORT_PAYMENTS, payments_500_over));
    CHECK(test, world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01") == 2);
    second = world_now()->fiscal.book.devices[1];
    second.to_day = world_day("2026-10-31");
    CHECK(test, world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_DEVICE_SET, &second, sizeof second));
    CHECK(test, waive(2, BOOKS_REPORT_BOTH));
    CHECK(test, receipts_differ(BOOKS_REGISTER_BAR, 50000));
}

static bool closed_and_unchanged(int64_t cents) {
    return receipts_differ(BOOKS_REGISTER_BAR, cents) && list.closed == 1 && list.changed == 0;
}

static void t_a_closed_month_stays_closed_and_shows_the_difference(ctest_t *test) {
    CHECK(test, world_clean_month() && bar_report(BOOKS_REPORT_PAYMENTS, payments_500_over));
    CHECK(test, waive(1, BOOKS_REPORT_VAT) && world_close("2026-11-01", world_utc("2026-12-08", WORLD_NOON)));
    CHECK(test, closed_and_unchanged(50000));
    world_replay();
    world_use(WORLD_SECOND);
    CHECK(test, closed_and_unchanged(50000));
    world_use(WORLD_FIRST);
}

static bool month_with_reports_of_zero(const char *month, const char *night) {
    world_reset();
    if (world_account("2025-10-01", NULL) != 1 ||
        world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2025-01-01") != 1) {
        return false;
    }
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        if (!world_report(&(world_report_spec){.device = 1, .kind = kind, .source = BOOKS_REPORT_PRINTED,
                                               .month = month, .amounts = nothing, .file = SCANNED})) {
            return false;
        }
    }
    return world_receipt(night, BOOKS_REGISTER_BAR, 5000, 0);
}

static void t_receipts_are_compared_from_february_2026(ctest_t *test) {
    CHECK(test, month_with_reports_of_zero("2026-01-01", "2026-01-15"));
    CHECK(test, world_check("2026-01-01", "2026-03-20", &list));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_DONE);
    CHECK(test, month_with_reports_of_zero("2026-02-01", "2026-02-15"));
    CHECK(test, world_check("2026-02-01", "2026-03-20", &list));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_RECEIPTS_DIFFER);
    CHECK_EQ_I64(test, fiscal_item()->amount_cents, -5000);
}

static void t_a_later_device_alone_in_use_is_enough(ctest_t *test) {
    books_fiscal_device_set first;
    CHECK(test, world_clean_month());
    CHECK(test, world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-11-01") == 2);
    CHECK(test, reported(2, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, clean_payments));
    CHECK(test, reported(2, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, clean_vat));
    first = world_now()->fiscal.book.devices[0];
    first.to_day = world_day("2026-10-31");
    CHECK(test, world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_DEVICE_SET, &first, sizeof first));
    CHECK(test, fiscal_state_is(MONTHCHECK_DONE));
}

CTEST_SUITE("monthcheck_waiver",
            {"a_difference_of_a_waived_kind_no_longer_counts", t_a_difference_of_a_waived_kind_no_longer_counts},
            {"a_difference_of_the_other_kind_still_counts", t_a_difference_of_the_other_kind_still_counts},
            {"the_other_kind_may_differ_by_one_euro", t_the_other_kind_may_differ_by_one_euro},
            {"without_a_waiver_one_euro_is_agreement", t_without_a_waiver_one_euro_is_agreement},
            {"the_largest_difference_is_named_with_its_sign", t_the_largest_difference_is_named_with_its_sign},
            {"a_waived_vat_report_need_not_add_up", t_a_waived_vat_report_need_not_add_up},
            {"the_door_is_compared_with_its_receipts_too", t_the_door_is_compared_with_its_receipts_too},
            {"a_difference_in_refunds_or_in_a_vat_group_is_named",
             t_a_difference_in_refunds_or_in_a_vat_group_is_named},
            {"a_waiver_at_the_door_does_not_silence_the_bar", t_a_waiver_at_the_door_does_not_silence_the_bar},
            {"a_waived_vat_report_leaves_the_payments_compared", t_a_waived_vat_report_leaves_the_payments_compared},
            {"a_waived_payments_report_leaves_the_vat_compared", t_a_waived_payments_report_leaves_the_vat_compared},
            {"the_amount_is_of_the_part_that_is_not_waived", t_the_amount_is_of_the_part_that_is_not_waived},
            {"a_waived_report_entered_later_is_done_only_when_it_agrees",
             t_a_waived_report_entered_later_is_done_only_when_it_agrees},
            {"two_tills_with_one_vat_report_waived_are_compared_by_payments",
             t_two_tills_with_one_vat_report_waived_are_compared_by_payments},
            {"a_missing_report_nobody_waived_is_named_before_the_comparison",
             t_a_missing_report_nobody_waived_is_named_before_the_comparison},
            {"a_waived_journal_device_does_not_silence_the_till_beside_it",
             t_a_waived_journal_device_does_not_silence_the_till_beside_it},
            {"a_waiver_of_a_till_no_longer_in_use_silences_nothing",
             t_a_waiver_of_a_till_no_longer_in_use_silences_nothing},
            {"a_closed_month_stays_closed_and_shows_the_difference",
             t_a_closed_month_stays_closed_and_shows_the_difference},
            {"receipts_are_compared_from_february_2026", t_receipts_are_compared_from_february_2026},
            {"a_later_device_alone_in_use_is_enough", t_a_later_device_alone_in_use_is_enough})
