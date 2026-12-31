#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_sheet_kit.h"

enum {
    BATCH_PAYMENTS = 10,
    BATCH_RECEIPTS = 8,
    BATCH_DELAY_S = 18000,
    STEP_S = 300,
    DOOR_CENTS = 500,
    BAR_CENTS = 1200,
    EXTRA_CENTS = 900,
    MANY_GROUPS = 15,
    SMALL_ROOM = 16
};

static const char *sheet_json(int32_t night) {
    view_card_sheet_read read = card_sheet_kit_asked(night);
    return card_sheet_kit_written(&read);
}

static void t_table_is_sound_facts_class_money_and_no_ids(ctest_t *test) {
    for (uint32_t index = 0; index < view_card_sheet_night_table.column_count; index++) {
        const char *name = view_card_sheet_night_table.columns[index].name;
        CHECK_EQ_U64(test, view_card_sheet_night_table.columns[index].class, ROWS_CLASS_MONEY);
        CHECK(test, strstr(name, "terminal") == NULL && strstr(name, "payment") == NULL);
    }
    CHECK(test, rows_table_sound(&view_card_sheet_night_table) && rows_table_facts(&view_card_sheet_night_table));
    CHECK(test, rows_table_ids(&view_card_sheet_night_table, 1));
    CHECK(test, rows_table_ids(&view_card_sheet_night_table, 2) && rows_table_ids(&view_card_sheet_night_table, 3));
}

static void t_late_batch_leaves_only_real_missing_and_extra_groups(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    for (uint32_t index = 0; index < BATCH_PAYMENTS; index++) {
        card_sheet_kit_sale(index + 1u, (int64_t)index * STEP_S, DOOR_CENTS);
    }
    for (uint32_t index = 0; index < BATCH_RECEIPTS; index++) {
        card_sheet_kit_receipt(index + 1u, BATCH_DELAY_S + (int64_t)index, DOOR_CENTS);
    }
    card_sheet_kit_sale(50, 0, BAR_CENTS);
    card_sheet_kit_receipt(50, 60, EXTRA_CENTS);
    card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"final\":true,\"whole\":true,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing_count\":3,\"missing_cents\":2200,\"missing_cut\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":1,\"extra_cents\":900,\"extra_cut\":false,\"truncated\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing\":[{\"id\":\"1200\",\"cents\":1200,\"times_count\":1,"));
    CHECK(test, card_sheet_kit_says(json, "{\"id\":\"500\",\"cents\":500,\"times_count\":2,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra\":[{\"id\":\"900\",\"cents\":900,\"times_count\":1,"));
}

static void t_groups_cap_at_twelve_largest_sum_first_and_mark_cut(ctest_t *test) {
    view_card_sheet_read read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT);
    uint64_t missing_rest = 0;
    uint64_t extra_rest = 0;
    const char *json;
    card_sheet_kit_reset();
    for (uint32_t index = 1; index <= MANY_GROUPS; index++) {
        card_sheet_kit_sale(index, (int64_t)index * 60, (int32_t)(index * 100u));
        card_sheet_kit_receipt(index, (int64_t)index * 60, (int32_t)((index + 50u) * 100u));
    }
    card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    json = card_sheet_kit_written(&read);
    CHECK(test, card_sheet_kit_says(json, "\"missing_cut\":true,") && card_sheet_kit_says(json, "\"extra_cut\":true,\"truncated\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing\":[{\"id\":\"1500\","));
    CHECK(test, card_sheet_kit_says(json, "\"extra\":[{\"id\":\"6500\","));
    CHECK(test, !card_sheet_kit_says(json, "\"id\":\"300\"") && !card_sheet_kit_says(json, "\"id\":\"5300\""));
    CHECK(test, card_sheet_kit_rest(&read, &missing_rest, &extra_rest));
    CHECK_EQ_U64(test, missing_rest, MANY_GROUPS - VIEW_CARD_SHEET_GROUPS_MAX);
    CHECK_EQ_U64(test, extra_rest, MANY_GROUPS - VIEW_CARD_SHEET_GROUPS_MAX);
}

static void t_not_whole_night_leaves_missing_and_extra_unknown(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    card_sheet_kit_sale(1, 0, DOOR_CENTS);
    card_sheet_kit_bank()->frozen_up_to_night = CARD_SHEET_KIT_NIGHT;
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"whole\":false,\"viva_cents\":500,\"receipts_cents\":0,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing_count\":null,\"missing_cents\":null,\"missing_cut\":null,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":null,\"extra_cents\":null,\"extra_cut\":null,\"truncated\":null,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing\":[],\"extra\":[]"));
}

static void t_largest_sum_beats_single_larger_amount(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    card_sheet_kit_sale(1, 0, 1000);
    card_sheet_kit_sale(2, 60, 400);
    card_sheet_kit_sale(3, 120, 400);
    card_sheet_kit_sale(4, 180, 400);
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"missing\":[{\"id\":\"400\",\"cents\":400,\"times_count\":3,"));
    CHECK(test, strstr(json, "\"id\":\"400\"") < strstr(json, "\"id\":\"1000\""));
}

static void t_missing_inputs_bad_night_and_tiny_buffer_refuse(ctest_t *test) {
    unsigned char place[SMALL_ROOM];
    uint32_t bytes = 7;
    view_card_sheet_read read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT);
    card_sheet_kit_reset();
    CHECK(test, !view_card_sheet_night_collect(&read, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.bank = NULL;
    CHECK_EQ_STR(test, card_sheet_kit_written(&read), "refused");
    read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT);
    read.sales = NULL;
    CHECK_EQ_STR(test, card_sheet_kit_written(&read), "refused");
    read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT);
    read.work = NULL;
    CHECK_EQ_STR(test, card_sheet_kit_written(&read), "refused");
    CHECK_EQ_STR(test, sheet_json(VIEW_CARD_SHEET_NIGHT_MIN - 1), "refused");
    CHECK_EQ_STR(test, sheet_json(VIEW_CARD_SHEET_NIGHT_MAX + 1), "refused");
}

static void t_extreme_sum_refused_and_extreme_time_clamped(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    card_sheet_kit_sale(1, 0, DOOR_CENTS);
    card_sheet_kit_bank()->kept[0].ins_utc = INT64_MAX;
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"first_at\":\"2199-12-31T01:59\""));
    card_sheet_kit_bank()->kept[0].ins_utc = INT64_MIN;
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"first_at\":\"1970-01-01T02:00\""));
    card_sheet_kit_bank()->night[0].amount_cents = INT64_MAX;
    CHECK_EQ_STR(test, sheet_json(CARD_SHEET_KIT_NIGHT), "not written");
}

static void t_empty_night_has_true_zeroes(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"final\":true,\"whole\":true,\"viva_cents\":0,\"receipts_cents\":0,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing_count\":0,\"missing_cents\":0,\"missing_cut\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":0,\"extra_cents\":0,\"extra_cut\":false,\"truncated\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing\":[],\"extra\":[]"));
}

static void t_truncated_sales_mark_cut_and_truncated(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    for (uint32_t index = 1; index <= CARDPAY_NIGHT_SALES_MAX; index++) {
        card_sheet_kit_sale(index, (int64_t)index, DOOR_CENTS);
        card_sheet_kit_receipt(index, (int64_t)index, DOOR_CENTS);
    }
    card_sheet_kit_sale(CARDPAY_NIGHT_SALES_MAX + 1u, CARDPAY_NIGHT_SALES_MAX + 1, 999);
    card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"whole\":true,\"viva_cents\":512999,\"receipts_cents\":512000,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing_count\":0,\"missing_cents\":0,\"missing_cut\":true,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":0,\"extra_cents\":0,\"extra_cut\":true,\"truncated\":true,"));
}

static void t_truncated_receipts_mark_cut_and_truncated(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    for (uint32_t index = 1; index <= CARDPAY_NIGHT_RECEIPTS_MAX; index++) card_sheet_kit_receipt(index, (int64_t)index, 0);
    card_sheet_kit_receipt(CARDPAY_NIGHT_RECEIPTS_MAX + 1u, CARDPAY_NIGHT_RECEIPTS_MAX + 1, DOOR_CENTS);
    card_sheet_kit_sale(1, 1, DOOR_CENTS);
    card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"whole\":true,") && card_sheet_kit_says(json, "\"missing_cut\":true,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_cut\":true,\"truncated\":true,"));
}

static void t_frozen_sales_and_totals_only_are_not_whole(ctest_t *test) {
    const char *json;
    card_sheet_kit_reset();
    for (uint32_t index = 1; index <= 5u; index++) card_sheet_kit_sale(index, (int64_t)index * 60, DOOR_CENTS);
    card_sheet_kit_sales()->frozen_up_to_night = CARD_SHEET_KIT_NIGHT;
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"whole\":false,") && card_sheet_kit_says(json, "\"truncated\":null,"));
    card_sheet_kit_reset();
    for (uint32_t index = 1; index <= 5u; index++) card_sheet_kit_sale(index, (int64_t)index * 60, DOOR_CENTS);
    card_sheet_kit_sales()->nights[0] = (money_sales_shared_night){.night = CARD_SHEET_KIT_NIGHT, .source = MONEY_SOURCE_TOTALS};
    card_sheet_kit_sales()->n_nights = 1;
    json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, card_sheet_kit_says(json, "\"whole\":false,") && card_sheet_kit_says(json, "\"missing_count\":null,"));
    CHECK(test, card_sheet_kit_says(json, "\"truncated\":null,\"missing\":[],\"extra\":[]"));
}

static void t_only_one_side_final_is_not_final(ctest_t *test) {
    card_sheet_kit_reset();
    card_sheet_kit_sale(1, 0, DOOR_CENTS);
    card_sheet_kit_bank()->taken_up_to_utc = card_sheet_kit_evening(CARD_SHEET_KIT_NIGHT + 1);
    CHECK(test, card_sheet_kit_says(sheet_json(CARD_SHEET_KIT_NIGHT), "\"final\":false,"));
    card_sheet_kit_bank()->taken_up_to_utc = 0;
    card_sheet_kit_sales()->taken_up_to_utc = card_sheet_kit_evening(CARD_SHEET_KIT_NIGHT + 1);
    CHECK(test, card_sheet_kit_says(sheet_json(CARD_SHEET_KIT_NIGHT), "\"final\":false,"));
}

static void seed_group_pairs(uint32_t first, uint32_t last) {
    for (uint32_t index = first; index <= last; index++) {
        card_sheet_kit_sale(index, (int64_t)index * 60, (int32_t)(index * 100u));
        card_sheet_kit_receipt(index, (int64_t)index * 60, (int32_t)((index + 50u) * 100u));
    }
}

static void check_rest_pair(ctest_t *test, const view_card_sheet_read *read, uint64_t expected) {
    uint64_t missing_rest = 9;
    uint64_t extra_rest = 9;
    CHECK(test, card_sheet_kit_rest(read, &missing_rest, &extra_rest));
    CHECK_EQ_U64(test, missing_rest, expected);
    CHECK_EQ_U64(test, extra_rest, expected);
}

static void t_twelve_and_thirteen_groups_exact_boundary(ctest_t *test) {
    view_card_sheet_read read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT);
    card_sheet_kit_reset();
    seed_group_pairs(1, VIEW_CARD_SHEET_GROUPS_MAX);
    const char *json = card_sheet_kit_written(&read);
    CHECK(test, card_sheet_kit_says(json, "\"missing_cut\":false,\"extra_count\":12,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_cut\":false,"));
    check_rest_pair(test, &read, 0);
    seed_group_pairs(13, 13);
    json = card_sheet_kit_written(&read);
    CHECK(test, card_sheet_kit_says(json, "\"missing_cut\":true,\"extra_count\":13,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_cut\":true,"));
    check_rest_pair(test, &read, 1);
}

static void t_ties_negative_ids_last_at_and_extra_order(ctest_t *test) {
    card_sheet_kit_reset();
    card_sheet_kit_sale(1, 0, 1000);
    card_sheet_kit_sale(2, 60, DOOR_CENTS);
    card_sheet_kit_sale(3, 3660, DOOR_CENTS);
    card_sheet_kit_sale(4, 120, -DOOR_CENTS);
    card_sheet_kit_sale(5, 180, INT32_MIN);
    card_sheet_kit_receipt(1, 0, 100);
    card_sheet_kit_receipt(2, 60, 300);
    card_sheet_kit_receipt(3, 120, 200);
    const char *json = sheet_json(CARD_SHEET_KIT_NIGHT);
    CHECK(test, strstr(json, "\"id\":\"1000\"") < strstr(json, "\"id\":\"500\""));
    CHECK(test, strstr(json, "\"id\":\"500\"") < strstr(json, "\"id\":\"-500\""));
    CHECK(test, card_sheet_kit_says(json, "{\"id\":\"-2147483648\",\"cents\":-2147483648,"));
    CHECK(test, card_sheet_kit_says(json, "\"first_at\":\"2027-01-16T18:01\",\"last_at\":\"2027-01-16T19:01\""));
    CHECK(test, strstr(json, "\"id\":\"300\"") < strstr(json, "\"id\":\"200\"") &&
                    strstr(json, "\"id\":\"200\"") < strstr(json, "\"id\":\"100\""));
}

static void t_with_metadata_and_closed_for_non_money(ctest_t *test) {
    static unsigned char place[ROWS_TAIL_MAX];
    uint32_t bytes = 0;
    rows_data data;
    view_card_sheet_read read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT);
    for (uint32_t index = 0; index < view_card_sheet_night_table.column_count; index++) {
        const rows_field *column = &view_card_sheet_night_table.columns[index];
        if (column->shape == 1 && column->key >= 7u) CHECK_EQ_STR(test, column->with, "whole final");
    }
    card_sheet_kit_reset();
    card_sheet_kit_sale(1, 0, DOOR_CENTS);
    CHECK(test, view_card_sheet_night_collect(&read, place, sizeof place, &bytes));
    CHECK(test, rows_data_open(&data, place, bytes, &view_card_sheet_night_table));
    CHECK(test, rows_data_closed(&data, 1u << ROWS_CLASS_MONEY) && !rows_data_closed(&data, 1u << ROWS_CLASS_GUEST));
}

static void seed_sheet_wednesday(void) {
    enum { WEDNESDAY = CARD_SHEET_KIT_NIGHT - 3, NEAR = 14, BATCH = 5, DELAY_S = 10800, GROUP_A = 700, GROUP_B = 1100 };
    card_sheet_kit_reset();
    card_sheet_kit_set_night(WEDNESDAY);
    for (uint32_t index = 0; index < NEAR; index++) {
        card_sheet_kit_sale(10u + index, (int64_t)index * 60, 1500 + (int32_t)index * 100);
        card_sheet_kit_receipt(10u + index, (int64_t)index * 60 + 60, 1500 + (int32_t)index * 100);
    }
    for (uint32_t index = 0; index < 13u; index++) card_sheet_kit_sale(100u + index, 1200 + (int64_t)index * 60, GROUP_A);
    for (uint32_t index = 0; index < 10u; index++) card_sheet_kit_sale(200u + index, 2400 + (int64_t)index * 60, GROUP_B);
    for (uint32_t index = 0; index < BATCH; index++) {
        card_sheet_kit_receipt(100u + index, 1200 + DELAY_S + (int64_t)index * 10, GROUP_A);
        card_sheet_kit_receipt(200u + index, 2400 + DELAY_S + 600 + (int64_t)index * 10, GROUP_B);
    }
    card_sheet_kit_final(WEDNESDAY);
}

static void t_wednesday_sheet_names_only_the_thirteen_missing_payments(ctest_t *test) {
    const char *json;
    seed_sheet_wednesday();
    json = sheet_json(CARD_SHEET_KIT_NIGHT - 3);
    CHECK(test, card_sheet_kit_says(json, "\"id\":\"2027-01-13\",\"night_day\":\"2027-01-13\",\"final\":true,\"whole\":true,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing_count\":13,\"missing_cents\":11100,\"missing_cut\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":0,\"extra_cents\":0,\"extra_cut\":false,\"truncated\":false,"));
    CHECK(test, card_sheet_kit_says(json, "\"missing\":[{\"id\":\"700\",\"cents\":700,\"times_count\":8,"));
    CHECK(test, card_sheet_kit_says(json, "{\"id\":\"1100\",\"cents\":1100,\"times_count\":5,"));
    CHECK(test, card_sheet_kit_says(json, "\"extra\":[]"));
}

CTEST_SUITE("view_card_sheet",
            {"table_is_sound_facts_class_money_and_no_ids", t_table_is_sound_facts_class_money_and_no_ids},
            {"late_batch_leaves_only_real_missing_and_extra_groups", t_late_batch_leaves_only_real_missing_and_extra_groups},
            {"groups_cap_at_twelve_largest_sum_first_and_mark_cut", t_groups_cap_at_twelve_largest_sum_first_and_mark_cut},
            {"not_whole_night_leaves_missing_and_extra_unknown", t_not_whole_night_leaves_missing_and_extra_unknown},
            {"largest_sum_beats_single_larger_amount", t_largest_sum_beats_single_larger_amount},
            {"missing_inputs_bad_night_and_tiny_buffer_refuse", t_missing_inputs_bad_night_and_tiny_buffer_refuse},
            {"extreme_sum_refused_and_extreme_time_clamped", t_extreme_sum_refused_and_extreme_time_clamped},
            {"empty_night_has_true_zeroes", t_empty_night_has_true_zeroes},
            {"truncated_sales_mark_cut_and_truncated", t_truncated_sales_mark_cut_and_truncated},
            {"truncated_receipts_mark_cut_and_truncated", t_truncated_receipts_mark_cut_and_truncated},
            {"frozen_sales_and_totals_only_are_not_whole", t_frozen_sales_and_totals_only_are_not_whole},
            {"only_one_side_final_is_not_final", t_only_one_side_final_is_not_final},
            {"twelve_and_thirteen_groups_exact_boundary", t_twelve_and_thirteen_groups_exact_boundary},
            {"ties_negative_ids_last_at_and_extra_order", t_ties_negative_ids_last_at_and_extra_order},
            {"with_metadata_and_closed_for_non_money", t_with_metadata_and_closed_for_non_money},
            {"wednesday_sheet_names_only_the_thirteen_missing_payments", t_wednesday_sheet_names_only_the_thirteen_missing_payments})
