#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/trade/supply/catalog/supply_catalog.h"

enum { HEAD_BYTES = sizeof(supply_prices_set), ROW_BYTES = sizeof(supply_price_row), ROOM = HEAD_BYTES + 65 * ROW_BYTES };

static unsigned char payload[ROOM];

static uint32_t prices_with_rows(uint8_t rows, int32_t cents) {
    supply_prices_set head = {.source = SUPPLY_SOURCE_LIST, .count = rows, .effective = 20820};
    supply_price_row row = {.net_pack_cents = cents, .vat_permille = 200};
    memcpy(head.eik, "175000001", 9);
    memcpy(row.code, "A-1", 3);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &head, sizeof head);
    for (uint32_t index = 0; index < rows && index < 65u; index++) memcpy(payload + HEAD_BYTES + index * ROW_BYTES, &row, sizeof row);
    return HEAD_BYTES + (uint32_t)rows * ROW_BYTES;
}

static void t_the_catalog_is_trade_supply_with_its_entries_and_the_libraries(ctest_t *test) {
    static const ev_entry *const listed[SUPPLY_ENTRY_COUNT] = {
        &supply_supplier_set_entry, &supply_article_set_entry, &supply_prices_set_entry, &clock_tick_entry,
        &call_asked_entry,          &call_reply_entry,         &declare_row_entry,       &clock_wake_entry};
    CHECK_EQ_STR(test, supply_catalog.name, "trade.supply");
    CHECK_EQ_U64(test, supply_catalog.scope, 3);
    CHECK_EQ_U64(test, supply_catalog.entry_count, 8);
    for (uint16_t index = 0; index < SUPPLY_ENTRY_COUNT; index++) {
        CHECK(test, evcat_entry(&supply_catalog, 12288 + index) == listed[index]);
    }
    CHECK(test, evcat_entry(&supply_catalog, 12288 + SUPPLY_ENTRY_COUNT) == NULL);
    CHECK_EQ_U64(test, SUPPLY_SUPPLIER_SET, 12288);
    CHECK_EQ_U64(test, SUPPLY_PRICES_SET, 12290);
    CHECK_EQ_U64(test, SUPPLY_CALL_ASKED, 12292);
    CHECK_EQ_U64(test, SUPPLY_CLOCK_WAKE, 12295);
    CHECK_EQ_U64(test, supply_catalog.library_count, 3);
    CHECK(test, supply_catalog.libraries[0] == &clock_library);
    CHECK(test, supply_catalog.libraries[1] == &call_library);
    CHECK(test, supply_catalog.libraries[2] == &declare_library);
}

static void t_the_table_holds_the_nine_supply_tools(ctest_t *test) {
    static const char *const names[SUPPLY_TOOLS] = {"list_suppliers", "set_supplier",     "list_articles",
                                                    "set_article",    "submit_prices",    "get_prices",
                                                    "get_restock_cost", "get_contribution", "get_restock_order"};
    CHECK_EQ_U64(test, supply_table.tool_count, 9);
    CHECK(test, supply_table.tools == supply_rows);
    for (uint16_t index = 0; index < SUPPLY_TOOLS; index++) CHECK_EQ_STR(test, supply_rows[index].name, names[index]);
}

static void t_a_price_list_holds_0_to_64_rows(ctest_t *test) {
    uint32_t bytes = prices_with_rows(0, 100);
    CHECK_EQ_I64(test, evcat_layout(&supply_prices_set_entry, payload, bytes), EVCAT_VALID);
    bytes = prices_with_rows(64, 100);
    CHECK_EQ_I64(test, evcat_layout(&supply_prices_set_entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&supply_prices_set_entry, payload, bytes), EVCAT_VALID);
    bytes = prices_with_rows(65, 100);
    CHECK(test, evcat_values(&supply_prices_set_entry, payload, bytes) != EVCAT_VALID);
}

static void t_values_outside_the_ranges_are_refused(ctest_t *test) {
    uint32_t bytes = prices_with_rows(1, SUPPLY_PRICE_CENTS_MAX);
    supply_article_set article = {.unit = SUPPLY_UNIT_ML, .pack_milli = 700000, .stock = 7};
    CHECK_EQ_I64(test, evcat_values(&supply_prices_set_entry, payload, bytes), EVCAT_VALID);
    bytes = prices_with_rows(1, SUPPLY_PRICE_CENTS_MAX + 1);
    CHECK(test, evcat_values(&supply_prices_set_entry, payload, bytes) != EVCAT_VALID);
    bytes = prices_with_rows(1, -1);
    CHECK(test, evcat_values(&supply_prices_set_entry, payload, bytes) != EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&supply_article_set_entry, (const unsigned char *)&article, sizeof article), EVCAT_VALID);
    article.unit = 3;
    CHECK(test, evcat_values(&supply_article_set_entry, (const unsigned char *)&article, sizeof article) != EVCAT_VALID);
    article.unit = SUPPLY_UNIT_PIECE;
    article.pack_milli = 0;
    CHECK(test, evcat_values(&supply_article_set_entry, (const unsigned char *)&article, sizeof article) != EVCAT_VALID);
}

CTEST_SUITE("supply_entries",
            {"the_catalog_is_trade_supply_with_its_entries_and_the_libraries",
             t_the_catalog_is_trade_supply_with_its_entries_and_the_libraries},
            {"the_table_holds_the_nine_supply_tools", t_the_table_holds_the_nine_supply_tools},
            {"a_price_list_holds_0_to_64_rows", t_a_price_list_holds_0_to_64_rows},
            {"values_outside_the_ranges_are_refused", t_values_outside_the_ranges_are_refused})
