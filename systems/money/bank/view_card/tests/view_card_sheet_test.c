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
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":1,\"extra_cents\":900,\"extra_cut\":false,"));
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
    CHECK(test, card_sheet_kit_says(json, "\"missing_cut\":true,") && card_sheet_kit_says(json, "\"extra_cut\":true,"));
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
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":null,\"extra_cents\":null,\"extra_cut\":null,"));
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
    CHECK(test, card_sheet_kit_says(json, "\"extra_count\":0,\"extra_cents\":0,\"extra_cut\":false,\"missing\":[],\"extra\":[]"));
}

CTEST_SUITE("view_card_sheet",
            {"table_is_sound_facts_class_money_and_no_ids", t_table_is_sound_facts_class_money_and_no_ids},
            {"late_batch_leaves_only_real_missing_and_extra_groups", t_late_batch_leaves_only_real_missing_and_extra_groups},
            {"groups_cap_at_twelve_largest_sum_first_and_mark_cut", t_groups_cap_at_twelve_largest_sum_first_and_mark_cut},
            {"not_whole_night_leaves_missing_and_extra_unknown", t_not_whole_night_leaves_missing_and_extra_unknown},
            {"largest_sum_beats_single_larger_amount", t_largest_sum_beats_single_larger_amount},
            {"missing_inputs_bad_night_and_tiny_buffer_refuse", t_missing_inputs_bad_night_and_tiny_buffer_refuse},
            {"extreme_sum_refused_and_extreme_time_clamped", t_extreme_sum_refused_and_extreme_time_clamped},
            {"empty_night_has_true_zeroes", t_empty_night_has_true_zeroes})
