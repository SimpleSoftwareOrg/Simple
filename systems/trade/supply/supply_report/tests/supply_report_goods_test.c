#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_report/supply_report_goods.h"
#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"

enum { FIRST = REPORT_BENCH_NIGHT, WIDE_LINES = 128, WIDE_NIGHTS = 11 };

static supply_goods_scratch scratch;
static supply_goods_total total;

static supply_goods_books books(void) {
    return (supply_goods_books){.supply = report_bench_supply(), .nights = report_bench_nights()};
}

static bool span(int32_t first, int32_t last) {
    supply_goods_books read = books();
    return supply_goods_span(&read, (supply_goods_nights){first, last}, &scratch, &total);
}

static void drink_night(int32_t night) {
    report_bench_drain(night, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 1000000);
    report_bench_drain(night, REPORT_BENCH_TONIC, SUPPLY_UNIT_PIECE, 20000);
}

static void priced_bar(void) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 1, FIRST, 960);
}

static void t_a_month_adds_each_night_at_its_price(ctest_t *test) {
    priced_bar();
    report_bench_price(0, 0, FIRST + 15, 1400);
    drink_night(FIRST);
    drink_night(FIRST + 1);
    drink_night(FIRST + 20);
    CHECK(test, span(FIRST, FIRST + 30));
    CHECK(test, total.known == 1u && total.net_cents == 1786 + 800 + 1786 + 800 + 2000 + 800);
    CHECK(test, total.held_nights == (UINT64_C(1) | 2u | (UINT64_C(1) << 20)));
    CHECK(test, total.incomplete_nights == 0u && total.older_nights == 0u && total.uncosted_lines == 0u);
}

static void t_one_night_and_a_span_of_one_are_the_same(ctest_t *test) {
    supply_goods_books read;
    supply_goods_total night;
    priced_bar();
    drink_night(FIRST + 3);
    read = books();
    supply_goods_night(&read, FIRST + 3, &scratch, &night);
    CHECK(test, span(FIRST + 3, FIRST + 3));
    CHECK(test, memcmp(&night, &total, sizeof night) == 0);
    CHECK(test, night.net_cents == 2586 && night.held_nights == 1u);
}

static void t_uncosted_items_are_counted_once_each_by_reason(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    for (int32_t night = 0; night < 2; night++) {
        drink_night(FIRST + night);
        report_bench_drain(FIRST + night, REPORT_BENCH_LEMON, 0, 2000);
    }
    report_bench_drain(FIRST + 2, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, INT64_MAX);
    CHECK(test, span(FIRST, FIRST + 30));
    CHECK(test, total.known == 1u && total.net_cents == 2 * 1786);
    CHECK(test, total.uncosted_items == 3u && total.uncosted_lines == 5u);
    CHECK(test, total.no_article_items == 1u && total.no_price_items == 1u && total.too_large_items == 1u);
}

static void t_incomplete_older_and_missing_nights_are_marked(ctest_t *test) {
    priced_bar();
    drink_night(FIRST + 5);
    drink_night(FIRST + 6);
    drink_night(FIRST + 8);
    report_bench_nights()->nights[0].flags = RECIPES_DRAINED_PARTIAL;
    report_bench_nights()->nights[1].flags = SUPPLY_NIGHT_CAPPED;
    CHECK(test, span(FIRST, FIRST + 9));
    CHECK(test, total.held_nights == 0x160u && total.incomplete_nights == 0x60u && total.older_nights == 0u);
    for (int32_t night = 3; night < SUPPLY_NIGHTS; night++) (void)report_bench_night(FIRST + 100 + night, 0, 0);
    CHECK(test, span(FIRST, FIRST + 9));
    CHECK(test, total.older_nights == 0x1fu && total.held_nights == 0x160u);
}

static void send(int32_t night, int64_t gin_milli) {
    unsigned char payload[sizeof(recipes_night_drained) + sizeof(recipes_drained_stock)];
    recipes_night_drained head_event = {.night = night, .count = 1};
    recipes_drained_stock line = {.stock = REPORT_BENCH_GIN, .unit = SUPPLY_UNIT_ML, .amount_milli = gin_milli};
    ev_head head = {.len = sizeof payload};
    memcpy(payload, &head_event, sizeof head_event);
    memcpy(payload + sizeof head_event, &line, sizeof line);
    supply_nights_module.selectors[0].folds[0].fold(report_bench_nights(), &head, payload);
}

static void t_a_night_sent_twice_counts_the_latest(ctest_t *test) {
    priced_bar();
    send(FIRST, 1000000);
    send(FIRST, 2000000);
    CHECK(test, span(FIRST, FIRST));
    CHECK(test, total.net_cents == 3571);
}

static void t_spans_of_up_to_62_nights_are_taken(ctest_t *test) {
    priced_bar();
    drink_night(FIRST + 61);
    drink_night(FIRST + 62);
    CHECK(test, span(FIRST, FIRST + 61));
    CHECK(test, total.net_cents == 2586 && total.held_nights == (UINT64_C(1) << 61));
}

static void t_other_spans_are_refused(ctest_t *test) {
    priced_bar();
    drink_night(FIRST + 61);
    CHECK(test, !span(FIRST, FIRST + 62));
    CHECK(test, total.known == 0u && total.net_cents == 0 && total.held_nights == 0u);
    CHECK(test, !span(FIRST + 1, FIRST));
    CHECK(test, !span(INT32_MIN, INT32_MAX));
    CHECK(test, span(INT32_MAX - 1, INT32_MAX) && total.known == 1u);
}

static void t_an_empty_month_is_zero_and_known(ctest_t *test) {
    priced_bar();
    CHECK(test, span(FIRST, FIRST + 30));
    CHECK(test, total.known == 1u && total.net_cents == 0 && total.held_nights == 0u && total.uncosted_items == 0u);
}

static void fill_wide(int32_t nights, uint32_t stock, uint32_t step, int64_t amount_milli) {
    for (int32_t night = 0; night < nights; night++) {
        for (uint32_t line = 0; line < WIDE_LINES; line++) {
            report_bench_drain(FIRST + night, stock + step * ((uint32_t)night * WIDE_LINES + line), SUPPLY_UNIT_ML, amount_milli);
        }
    }
}

static void t_a_sum_past_its_bounds_is_not_known(ctest_t *test) {
    priced_bar();
    report_bench_supply()->suppliers[0].articles[0].pack_milli = 1;
    report_bench_price(0, 0, FIRST, 1);
    fill_wide(WIDE_NIGHTS, REPORT_BENCH_GIN, 0, 7000000000000000);
    CHECK(test, span(FIRST, FIRST + WIDE_NIGHTS - 1));
    CHECK(test, total.known == 0u && total.net_cents == 0 && total.held_nights == 0x7ffu);
}

static void t_more_uncosted_items_than_fit_are_not_known(ctest_t *test) {
    priced_bar();
    fill_wide(2, 1000, 1, 1000);
    CHECK(test, span(FIRST, FIRST + 1));
    CHECK(test, total.known == 1u && total.uncosted_items == SUPPLY_GOODS_ITEMS && total.no_article_items == SUPPLY_GOODS_ITEMS);
    report_bench_drain(FIRST + 2, 5, SUPPLY_UNIT_ML, 1000);
    CHECK(test, span(FIRST, FIRST + 2));
    CHECK(test, total.known == 0u && total.uncosted_items == 0u && total.uncosted_lines == 0u && total.held_nights == 7u);
}

CTEST_SUITE("supply_report_goods", {"a_month_adds_each_night_at_its_price", t_a_month_adds_each_night_at_its_price},
           {"one_night_and_a_span_of_one_are_the_same", t_one_night_and_a_span_of_one_are_the_same},
           {"uncosted_items_are_counted_once_each_by_reason", t_uncosted_items_are_counted_once_each_by_reason},
           {"incomplete_older_and_missing_nights_are_marked", t_incomplete_older_and_missing_nights_are_marked},
           {"a_night_sent_twice_counts_the_latest", t_a_night_sent_twice_counts_the_latest},
           {"spans_of_up_to_62_nights_are_taken", t_spans_of_up_to_62_nights_are_taken},
           {"other_spans_are_refused", t_other_spans_are_refused},
            {"an_empty_month_is_zero_and_known", t_an_empty_month_is_zero_and_known},
           {"a_sum_past_its_bounds_is_not_known", t_a_sum_past_its_bounds_is_not_known},
           {"more_uncosted_items_than_fit_are_not_known", t_more_uncosted_items_than_fit_are_not_known})
