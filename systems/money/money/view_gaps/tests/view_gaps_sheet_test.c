#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_gaps/tests/view_gaps_sheet_kit.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum { GAPS_FIRST = 20819, GAPS_SINCE = 20800 };

static void sheet_test_picture(void) {
    view_gaps_test_reset(GAPS_FIRST);
    uint32_t barman = view_gaps_test_line("Barman", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    uint32_t host = view_gaps_test_line("Host", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t power = view_gaps_test_line("Power", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    costs_month *month = view_gaps_test_month();
    costs_gaps *gaps = view_gaps_test_gaps();
    month->night[0] = (costs_month_night){.day = GAPS_FIRST + 2, .took_place = true};
    month->night[1] = (costs_month_night){.day = GAPS_FIRST + 3, .took_place = true};
    month->night[2] = (costs_month_night){.day = GAPS_FIRST + 4, .took_place = true};
    month->n_nights = 3;
    view_gaps_test_event(1, GAPS_FIRST + 4, "Friday Pulse");
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {barman}, .n_lines = 1, .nights = (1u << 2) | (1u << 3) | (1u << 4),
                               .entries = 3u, .each_cents = 15000, .each_number = 24, .since_day = GAPS_SINCE, .suggested = true,
                               .vat_known = true, .priced = true, .key = "line-barman"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_CREW, .line = {barman, host}, .n_lines = 2, .nights = 1u << 4, .key = "crew-05"};
    gaps->gap[2] = (costs_gap){.kind = COSTS_GAP_BILL, .line = {power}, .n_lines = 1, .each_cents = 62000, .key = "bill-power"};
    gaps->count = 3;
}

static void t_the_picture_writes_every_kind(ctest_t *test) {
    sheet_test_picture();
    const char *json = view_gaps_test_written(GAPS_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "{\"id\":\"line-barman\",\"kind\":\"line\",\"name\":\"Barman\",\"nights_count\":3,"
                                          "\"first_day\":\"2027-01-03\",\"last_day\":\"2027-01-05\",\"same_days\":true,"
                                          "\"suggested\":true,\"unit\":\"hours\",\"each_cents\":15000,\"each_hundredths\":600,"
                                          "\"together_cents\":45000,\"since_day\":\"2026-12-13\",\"month_day\":\"2027-01-01\","
                                          "\"place\":1,\"of_count\":3,\"to_month\":\"money_month:2027-01\",\"vat_known\":true,"
                                          "\"per\":\"night\",\"entries_count\":3,"));
    CHECK(test, view_gaps_test_says(json, "\"fields\":[{\"id\":1,\"label\":\"Barman\",\"unit\":\"hours\",\"asks_vat\":false,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null}]"));
    CHECK(test, view_gaps_test_says(json, "{\"id\":\"crew-05\",\"kind\":\"crew\",\"name\":\"Friday Pulse\",\"nights_count\":1,"
                                          "\"first_day\":\"2027-01-05\",\"last_day\":\"2027-01-05\",\"same_days\":true,"
                                          "\"suggested\":false,\"unit\":\"none\",\"month_day\":\"2027-01-01\","
                                          "\"place\":2,\"of_count\":3,\"to_month\":\"money_month:2027-01\",\"vat_known\":false,\"per\":\"night\","));
    CHECK(test, view_gaps_test_says(json, "\"fields\":[{\"id\":1,\"label\":\"Barman\",\"unit\":\"hours\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null},{\"id\":2,\"label\":\"Host\",\"unit\":\"people\","
                                          "\"asks_vat\":true,\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null}]"));
    CHECK(test, view_gaps_test_says(json, "{\"id\":\"bill-power\",\"kind\":\"bill\",\"name\":\"Power\",\"nights_count\":0,"
                                          "\"same_days\":false,\"suggested\":false,\"unit\":\"none\",\"each_cents\":62000,"
                                          "\"month_day\":\"2027-01-01\",\"place\":3,\"of_count\":3,"
                                          "\"to_month\":\"money_month:2027-01\",\"to_gaps\":\"money_gaps:2027-01\",\"vat_known\":false,"));
    CHECK(test, view_gaps_test_says(json, "\"per\":null,\"entries_count\":null"));
    CHECK(test, view_gaps_test_says(json, "\"fields\":[{\"id\":1,\"label\":\"Power\",\"unit\":\"money\",\"asks_vat\":true,"
                                          "\"number\":null,\"amount\":null,\"vat\":null,\"hint\":null}]"));
    CHECK(test, view_gaps_test_says(json, "\"first_day\":null"));
}

static void t_every_column_is_a_fact_about_pay(ctest_t *test) {
    CHECK(test, rows_table_facts(&view_gaps_sheet_table));
    CHECK(test, rows_table_ids(&view_gaps_sheet_table, view_gaps_sheet_table.shape));
    for (uint32_t index = 0; index < view_gaps_sheet_table.column_count; index++) {
        CHECK_EQ_U64(test, view_gaps_sheet_table.columns[index].class, ROWS_CLASS_PAY);
    }
}

static void t_the_module_reads_handles_and_stores_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, view_gaps_module.handler_count, 0);
    CHECK_EQ_U64(test, view_gaps_module.read_count, 0);
    CHECK_EQ_U64(test, view_gaps_module.selector_count, 0);
    CHECK_EQ_U64(test, view_gaps_module.slot_count, 0);
    CHECK_EQ_U64(test, view_gaps_module.state_bytes, 0);
}

static void t_refused_reads(ctest_t *test) {
    view_gaps_test_reset(GAPS_FIRST);
    view_gaps_sheet_read read = {.book = view_gaps_test_book(), .venue = view_gaps_test_venue(),
                                 .month = view_gaps_test_month(), .gaps = view_gaps_test_gaps(),
                                 .first = GAPS_FIRST, .part = VIEW_GAPS_PART_QUESTIONS};
    unsigned char place[8] = {0};
    uint32_t bytes = 99;
    CHECK(test, !view_gaps_sheet_collect(NULL, place, sizeof place, &bytes) && bytes == 0);
    bytes = 99;
    CHECK(test, !view_gaps_sheet_collect(&read, NULL, sizeof place, &bytes) && bytes == 0);
    CHECK(test, !view_gaps_sheet_collect(&read, place, sizeof place, NULL));
    read.gaps = NULL;
    bytes = 99;
    CHECK(test, !view_gaps_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0);
}

static void t_bad_pointers_and_parts_are_refused(ctest_t *test) {
    view_gaps_test_reset(GAPS_FIRST);
    view_gaps_sheet_read read = {.book = NULL, .venue = view_gaps_test_venue(),
                                 .month = view_gaps_test_month(), .gaps = view_gaps_test_gaps(),
                                 .first = GAPS_FIRST, .part = VIEW_GAPS_PART_QUESTIONS};
    unsigned char place[8] = {0};
    uint32_t bytes = 99;
    CHECK(test, !view_gaps_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0);
    read.book = view_gaps_test_book();
    read.venue = NULL;
    CHECK(test, !view_gaps_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0);
    read.venue = view_gaps_test_venue();
    read.month = NULL;
    CHECK(test, !view_gaps_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0);
    read.month = view_gaps_test_month();
    read.part = 3;
    CHECK(test, !view_gaps_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0);
}

static void t_first_out_of_range_is_refused(ctest_t *test) {
    bool accepted = false;
    sheet_test_picture();
    CHECK(test, view_gaps_test_collect(10957, VIEW_GAPS_PART_QUESTIONS, &accepted) > 0 && accepted);
    CHECK(test, view_gaps_test_collect(47481, VIEW_GAPS_PART_QUESTIONS, &accepted) > 0 && accepted);
    CHECK(test, view_gaps_test_collect(10956, VIEW_GAPS_PART_QUESTIONS, &accepted) == 0 && !accepted);
    CHECK(test, view_gaps_test_collect(47482, VIEW_GAPS_PART_QUESTIONS, &accepted) == 0 && !accepted);
}

static void t_a_name_of_48_bytes_stands_whole(ctest_t *test) {
    char name[48];
    char expected[64] = "\"name\":\"";
    sheet_test_picture();
    for (uint32_t index = 0; index < 24; index++) {
        name[index * 2u] = '\xC3';
        name[index * 2u + 1u] = '\xA9';
    }
    view_gaps_test_line_name(1, name, 48);
    memcpy(expected + 8, name, 48);
    expected[56] = '\"';
    expected[57] = '\0';
    CHECK(test, view_gaps_test_says(view_gaps_test_written(GAPS_FIRST, VIEW_GAPS_PART_QUESTIONS), expected));
}

static void sheet_test_big_gaps(void) {
    char name[MONEY_COSTS_NAME_MAX + 1];
    char event_name[MONEY_VENUE_TEXT + 1];
    view_gaps_test_reset(GAPS_FIRST);
    memset(name, 'N', MONEY_COSTS_NAME_MAX);
    name[MONEY_COSTS_NAME_MAX] = '\0';
    memset(event_name, 'E', MONEY_VENUE_TEXT);
    event_name[MONEY_VENUE_TEXT] = '\0';
    for (uint32_t index = 0; index < COSTS_GAP_LINES_MAX; index++) (void)view_gaps_test_line(name, MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    view_gaps_test_event(1, GAPS_FIRST, event_name);
    costs_gaps *gaps = view_gaps_test_gaps();
    for (uint32_t index = 0; index < COSTS_GAPS_MAX; index++) {
        costs_gap *gap = &gaps->gap[index];
        *gap = (costs_gap){.kind = COSTS_GAP_CREW, .n_lines = COSTS_GAP_LINES_MAX, .nights = UINT32_MAX, .entries = 31u,
                           .each_cents = 9007199254740991 / 31, .each_number = 1000, .since_day = GAPS_SINCE, .suggested = true};
        for (uint32_t slot = 0; slot < COSTS_GAP_LINES_MAX; slot++) gap->line[slot] = slot + 1u;
        (void)snprintf(gap->key, sizeof gap->key, "gap-%02u", index);
    }
    gaps->count = COSTS_GAPS_MAX;
}

static void t_the_largest_reply_fits(ctest_t *test) {
    bool accepted = false;
    sheet_test_big_gaps();
    uint32_t bytes = view_gaps_test_collect(GAPS_FIRST, VIEW_GAPS_PART_QUESTIONS, &accepted);
    CHECK(test, accepted && bytes > 0 && bytes <= ROWS_TAIL_MAX);
    const char *json = view_gaps_test_written(GAPS_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"id\":\"gap-00\"") && view_gaps_test_says(json, "\"id\":\"gap-63\""));
    printf("largest gaps reply bytes %u\n", bytes);
}

CTEST_SUITE("view_gaps_sheet",
            {"the_picture_writes_every_kind", t_the_picture_writes_every_kind},
            {"every_column_is_a_fact_about_pay", t_every_column_is_a_fact_about_pay},
            {"the_module_reads_handles_and_stores_nothing", t_the_module_reads_handles_and_stores_nothing},
            {"refused_reads", t_refused_reads},
            {"bad_pointers_and_parts_are_refused", t_bad_pointers_and_parts_are_refused},
            {"first_out_of_range_is_refused", t_first_out_of_range_is_refused},
            {"a_name_of_48_bytes_stands_whole", t_a_name_of_48_bytes_stands_whole},
            {"the_largest_reply_fits", t_the_largest_reply_fits})
