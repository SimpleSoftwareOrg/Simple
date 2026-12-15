#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_ask/tests/supply_ask_bench.h"

static const char gin_article[] =
    "{\"supplier\":\"175000001\",\"code\":\"B-07\",\"name\":\"House gin 0.7\",\"unit\":\"ml\",\"pack\":700,\"stock\":201}";

static bool emitted(uint32_t index, uint16_t kind, void *event, uint32_t bytes) {
    const unsigned char *payload = NULL;
    uint32_t length = 0;
    if (supply_bench_output_kind(index) != kind || !supply_bench_output_payload(index, &payload, &length) || length < bytes) return false;
    memcpy(event, payload, bytes);
    return true;
}

static void t_a_supplier_is_set_and_folded(ctest_t *test) {
    supply_supplier_set event;
    CHECK(test, supply_bench_reset());
    CHECK(test, supply_bench_answer_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"175000001\",\"name\":\"First Drinks Ltd\"}",
                                "Supplier set: 175000001 | First Drinks Ltd\n"));
    CHECK_EQ_U64(test, supply_bench_outputs(), 2);
    CHECK(test, emitted(0, SUPPLY_SUPPLIER_SET, &event, sizeof event));
    CHECK(test, memcmp(event.eik, "175000001\0\0\0\0", sizeof event.eik) == 0);
    CHECK_EQ_I64(test, supply_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, supply_bench_kept()->supplier_count, 1);
    CHECK(test, supply_bench_answer_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"1750000010001\",\"name\":\"Branch\"}",
                                "Supplier set: 1750000010001 | Branch\n"));
}

static void t_a_supplier_needs_a_person_an_eik_a_name_and_room(ctest_t *test) {
    CHECK(test, supply_bench_reset());
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"17500000A\",\"name\":\"X\"}",
                                 "eik: give the supplier's EIK, 9 or 13 digits."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"175000001\"}", "name: required."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"175000001\",\"name\":\"\"}",
                                 "name: give 1 to 48 bytes of text without line breaks."));
    CHECK_EQ_I64(test, supply_bench_ask_as(SUPPLY_TOOL_SET_SUPPLIER, 0, "{\"eik\":\"175000001\",\"name\":\"X\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, supply_bench_outputs(), 1);
    supply_bench_supplier("175000001", "One");
    supply_bench_supplier("175000002", "Two");
    supply_bench_supplier("175000003", "Three");
    supply_bench_supplier("175000004", "Four");
    CHECK(test, supply_bench_preset());
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"175000005\",\"name\":\"Five\"}",
                                 "the supplier list is full: 4 suppliers."));
    CHECK(test, supply_bench_answer_is(SUPPLY_TOOL_SET_SUPPLIER, "{\"eik\":\"175000004\",\"name\":\"Four Ltd\"}",
                                "Supplier set: 175000004 | Four Ltd\n"));
}

static void t_an_article_is_set_and_folded(ctest_t *test) {
    supply_article_set event;
    CHECK(test, supply_bench_reset());
    supply_bench_supplier("175000001", "First Drinks Ltd");
    CHECK(test, supply_bench_preset());
    CHECK(test, supply_bench_answer_is(SUPPLY_TOOL_SET_ARTICLE, gin_article, "Article set: B-07 | House gin 0.7 | pack 700 ml | stock 201\n"));
    CHECK(test, emitted(0, SUPPLY_ARTICLE_SET, &event, sizeof event));
    CHECK_EQ_I64(test, event.pack_milli, 700000);
    CHECK_EQ_U64(test, event.stock, 201);
    CHECK_EQ_U64(test, event.unit, SUPPLY_UNIT_ML);
    CHECK_EQ_I64(test, supply_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, supply_bench_kept()->suppliers[0].article_count, 1);
    CHECK(test, supply_bench_answer_is(SUPPLY_TOOL_SET_ARTICLE,
                                "{\"supplier\":\"175000001\",\"code\":\"C-24\",\"name\":\"Tonic crate\",\"unit\":\"piece\",\"pack\":\"24\"}",
                                "Article set: C-24 | Tonic crate | pack 24 pieces | stock none\n"));
}

static void t_an_article_is_refused_with_the_first_problem(ctest_t *test) {
    CHECK(test, supply_bench_reset());
    supply_bench_supplier("175000001", "First");
    CHECK(test, supply_bench_preset());
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_ARTICLE, "{\"supplier\":\"175000001\",\"name\":\"X\",\"unit\":\"ml\",\"pack\":1}",
                                 "code: required."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_ARTICLE,
                                 "{\"supplier\":\"175000001\",\"code\":\"A\",\"name\":\"X\",\"unit\":\"kg\",\"pack\":1}",
                                 "unit: give ml or piece."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_ARTICLE,
                                 "{\"supplier\":\"175000001\",\"code\":\"A\",\"name\":\"X\",\"unit\":\"ml\",\"pack\":0}",
                                 "pack: give a number above 0, at most 100000, with at most three decimals."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_ARTICLE,
                                 "{\"supplier\":\"175000001\",\"code\":\"A\",\"name\":\"X\",\"unit\":\"ml\",\"pack\":0.0001}",
                                 "pack: give a number above 0, at most 100000, with at most three decimals."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SET_ARTICLE,
                                 "{\"supplier\":\"175000001\",\"code\":\"A\",\"name\":\"X\",\"unit\":\"ml\",\"pack\":1,\"stock\":\"x\"}",
                                 "stock: give a POS product id such as 201."));
}

static void t_price_rows_of_known_articles_are_kept(ctest_t *test) {
    supply_prices_set event;
    supply_price_row row;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    CHECK(test, supply_bench_reset());
    CHECK(test, supply_bench_shelf());
    CHECK(test, supply_bench_answer_is(SUPPLY_TOOL_SUBMIT_PRICES,
                                "{\"supplier\":\"175000001\",\"effective\":\"2027-02-02\",\"rows\":[{\"code\":\"Z-1\",\"net_price\":1,"
                                "\"vat_percent\":20},{\"code\":\"C-24\",\"net_price\":\"27.6\",\"vat_percent\":9.5}]}",
                                "Prices kept: 1 of 2, effective 2027-02-02, for First Drinks Ltd.\n"
                                "Not an article of this supplier, not kept: Z-1\n"));
    CHECK(test, emitted(0, SUPPLY_PRICES_SET, &event, sizeof event));
    CHECK(test, supply_bench_output_payload(0, &payload, &bytes));
    CHECK_EQ_U64(test, bytes, sizeof event + sizeof row);
    memcpy(&row, payload + sizeof event, sizeof row);
    CHECK_EQ_U64(test, event.count, 1);
    CHECK_EQ_I64(test, event.effective, BENCH_DAY + 31);
    CHECK_EQ_I64(test, row.net_pack_cents, 2760);
    CHECK_EQ_U64(test, row.vat_permille, 95);
    CHECK_EQ_I64(test, supply_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_I64(test, supply_book_price_on(&supply_bench_kept()->suppliers[0].articles[1], BENCH_DAY + 31)->net_pack_cents, 2760);
}

static void t_price_rows_are_refused_with_their_place(ctest_t *test) {
    CHECK(test, supply_bench_reset());
    CHECK(test, supply_bench_shelf());
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUBMIT_PRICES, "{\"supplier\":\"175000001\",\"effective\":\"2027-02-02\",\"rows\":[]}",
                                 "rows: give a list of 1 to 64 rows."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUBMIT_PRICES,
                                 "{\"supplier\":\"175000001\",\"effective\":\"2027-02-02\",\"rows\":[{\"code\":\"B-07\",\"net_price\":1.234,"
                                 "\"vat_percent\":20}]}",
                                 "rows[0].net_price: give EUR from 0 to 1000000 with at most two decimals."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUBMIT_PRICES,
                                 "{\"supplier\":\"175000001\",\"effective\":\"2027-02-02\",\"rows\":[{\"code\":\"B-07\",\"net_price\":1,"
                                 "\"vat_percent\":101}]}",
                                 "rows[0].vat_percent: give a percent from 0 to 100 with at most one decimal."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUBMIT_PRICES,
                                 "{\"supplier\":\"175000001\",\"effective\":\"2027-02-02\",\"rows\":[{\"code\":\"Z\",\"net_price\":1,"
                                 "\"vat_percent\":20}]}",
                                 "rows: none of the codes is an article of this supplier; add them with set_article first."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUBMIT_PRICES,
                                 "{\"supplier\":\"175000001\",\"effective\":\"2027-02-02\",\"rows\":[7]}",
                                 "rows[0]: give an object with code, net_price and vat_percent."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUBMIT_PRICES,
                                 "{\"supplier\":\"175000001\",\"effective\":\"1999-12-31\",\"rows\":[{\"code\":\"B-07\",\"net_price\":1,"
                                 "\"vat_percent\":20}]}",
                                 "effective: give a day from 2000 to 2099."));
}

CTEST_SUITE("supply_ask_write", {"a_supplier_is_set_and_folded", t_a_supplier_is_set_and_folded},
            {"a_supplier_needs_a_person_an_eik_a_name_and_room", t_a_supplier_needs_a_person_an_eik_a_name_and_room},
            {"an_article_is_set_and_folded", t_an_article_is_set_and_folded},
            {"an_article_is_refused_with_the_first_problem", t_an_article_is_refused_with_the_first_problem},
            {"price_rows_of_known_articles_are_kept", t_price_rows_of_known_articles_are_kept},
            {"price_rows_are_refused_with_their_place", t_price_rows_are_refused_with_their_place})
