#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"

enum { HEAD_BYTES = 8, PART_BYTES = 8, PAYLOAD_ROOM = 8 + 9 * 8 };

static unsigned char payload[PAYLOAD_ROOM];

static uint32_t recipe_with_parts(uint8_t parts) {
    recipes_recipe_set head = {.product = 101, .count = parts};
    recipes_part part = {.stock = 201, .amount_milli = 40000};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &head, sizeof head);
    for (uint32_t index = 0; index < parts && index < 9u; index++) {
        part.stock = 201 + index;
        memcpy(payload + HEAD_BYTES + index * PART_BYTES, &part, sizeof part);
    }
    return HEAD_BYTES + (uint32_t)parts * PART_BYTES;
}

static void t_the_catalog_is_trade_recipes_with_its_entries_and_the_libraries(ctest_t *test) {
    static const ev_entry *const listed[RECIPES_ENTRY_COUNT] = {
        &recipes_recipe_set_entry, &recipes_recipe_dropped_entry, &recipes_size_set_entry, &clock_tick_entry,
        &call_asked_entry,         &call_reply_entry,             &declare_row_entry,      &clock_wake_entry,
        &recipes_night_drained_entry};
    CHECK_EQ_STR(test, recipes_catalog.name, "trade.recipes");
    CHECK_EQ_U64(test, recipes_catalog.scope, 2);
    CHECK_EQ_U64(test, recipes_catalog.entry_count, 9);
    for (uint16_t index = 0; index < RECIPES_ENTRY_COUNT; index++) {
        CHECK(test, evcat_entry(&recipes_catalog, 8192 + index) == listed[index]);
    }
    CHECK(test, evcat_entry(&recipes_catalog, 8192 + RECIPES_ENTRY_COUNT) == NULL);
    CHECK_EQ_U64(test, RECIPES_RECIPE_SET, 8192);
    CHECK_EQ_U64(test, RECIPES_SIZE_SET, 8194);
    CHECK_EQ_U64(test, RECIPES_CALL_ASKED, 8196);
    CHECK_EQ_U64(test, RECIPES_CLOCK_WAKE, 8199);
    CHECK_EQ_U64(test, RECIPES_NIGHT_DRAINED, 8200);
    CHECK_EQ_U64(test, recipes_catalog.library_count, 3);
    CHECK(test, recipes_catalog.libraries[0] == &clock_library && recipes_catalog.libraries[1] == &call_library);
    CHECK(test, recipes_catalog.libraries[2] == &declare_library);
    CHECK_EQ_U64(test, recipes_recipe_set_entry.border, EV_INTERNAL);
    CHECK_EQ_U64(test, recipes_size_set_entry.border, EV_INTERNAL);
    CHECK_EQ_U64(test, recipes_night_drained_entry.border, EV_EXTERNAL);
}

static void t_the_table_holds_the_seven_recipe_tools(ctest_t *test) {
    static const char *const names[RECIPES_TOOLS] = {"list_recipes",   "get_recipe",           "set_recipe",
                                                     "remove_recipe",  "set_stock_size",       "list_missing_recipes",
                                                     "get_stock_drain"};
    CHECK_EQ_U64(test, recipes_table.tool_count, 7);
    CHECK(test, recipes_table.tools == recipes_rows);
    for (uint16_t index = 0; index < RECIPES_TOOLS; index++) CHECK_EQ_STR(test, recipes_rows[index].name, names[index]);
    CHECK_EQ_U64(test, recipes_rows[RECIPES_TOOL_LIST].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, recipes_rows[RECIPES_TOOL_GET].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, recipes_rows[RECIPES_TOOL_MISSING].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, recipes_rows[RECIPES_TOOL_DRAIN].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, recipes_rows[RECIPES_TOOL_REMOVE].annotations, DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
}

static void t_a_recipe_holds_zero_to_eight_parts_of_eight_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&recipes_recipe_set_entry), 8 + 8 * 8);
    CHECK_EQ_I64(test, evcat_values(&recipes_recipe_set_entry, payload, recipe_with_parts(0)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&recipes_recipe_set_entry, payload, recipe_with_parts(8)), EVCAT_VALID);
    CHECK(test, evcat_layout(&recipes_recipe_set_entry, payload, recipe_with_parts(9)) != EVCAT_VALID);
    CHECK(test, evcat_layout(&recipes_recipe_set_entry, payload, recipe_with_parts(3) - 8) != EVCAT_VALID);
}

static bool part_valid(size_t offset, int32_t value) {
    uint32_t length = recipe_with_parts(1);
    memcpy(payload + HEAD_BYTES + offset, &value, sizeof value);
    return evcat_values(&recipes_recipe_set_entry, payload, length) == EVCAT_VALID;
}

static void t_amounts_and_stock_ids_are_bounded(ctest_t *test) {
    CHECK(test, part_valid(offsetof(recipes_part, amount_milli), 1));
    CHECK(test, part_valid(offsetof(recipes_part, amount_milli), 10000000));
    CHECK(test, !part_valid(offsetof(recipes_part, amount_milli), 0));
    CHECK(test, !part_valid(offsetof(recipes_part, amount_milli), 10000001));
    CHECK(test, !part_valid(offsetof(recipes_part, stock), 0));
}

static bool size_valid(uint8_t unit, int32_t size_milli) {
    recipes_size_set event = {.stock = 201, .unit = unit, .size_milli = size_milli};
    memcpy(payload, &event, sizeof event);
    return evcat_values(&recipes_size_set_entry, payload, sizeof event) == EVCAT_VALID;
}

static void t_sizes_and_units_are_bounded(ctest_t *test) {
    CHECK(test, size_valid(1, 700000));
    CHECK(test, size_valid(2, 24000));
    CHECK(test, size_valid(1, 1));
    CHECK(test, size_valid(1, 100000000));
    CHECK(test, !size_valid(0, 700000));
    CHECK(test, !size_valid(3, 700000));
    CHECK(test, !size_valid(1, 0));
    CHECK(test, !size_valid(1, 100000001));
    CHECK_EQ_U64(test, sizeof(recipes_size_set), 12);
    CHECK_EQ_U64(test, sizeof(recipes_recipe_dropped), 4);
}

static unsigned char drained[RECIPES_NIGHT_DRAINED_BYTES + (RECIPES_DRAINED_MAX + 1) * sizeof(recipes_drained_stock)];

static uint32_t night_with_stock(int32_t night, uint16_t count, uint32_t stock, uint8_t unit) {
    recipes_night_drained head = {.night = night, .count = count, .gen = 3, .gross_cents = 12000, .entries_milli = 4000};
    recipes_drained_stock line = {.stock = stock, .unit = unit, .amount_milli = -50000};
    memset(drained, 0, sizeof drained);
    memcpy(drained, &head, sizeof head);
    for (uint32_t index = 0; index < count && index <= RECIPES_DRAINED_MAX; index++) {
        memcpy(drained + sizeof head + index * sizeof line, &line, sizeof line);
    }
    return (uint32_t)(sizeof head + count * sizeof line);
}

static bool drained_valid(uint32_t bytes) {
    return evcat_values(&recipes_night_drained_entry, drained, bytes) == EVCAT_VALID;
}

static void t_a_drained_night_holds_up_to_256_stock_lines(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&recipes_night_drained_entry), 32 + 256 * 16);
    CHECK(test, drained_valid(night_with_stock(20820, 0, 201, 1)));
    CHECK(test, drained_valid(night_with_stock(20820, 256, 201, 0)));
    CHECK(test, drained_valid(night_with_stock(10957, 1, 201, 2)));
    CHECK(test, drained_valid(night_with_stock(47481, 1, 201, 2)));
}

static void t_a_drained_night_out_of_its_bounds_is_refused(ctest_t *test) {
    CHECK(test, !drained_valid(night_with_stock(10956, 1, 201, 1)));
    CHECK(test, !drained_valid(night_with_stock(47482, 1, 201, 1)));
    CHECK(test, !drained_valid(night_with_stock(20820, 1, 0, 1)));
    CHECK(test, !drained_valid(night_with_stock(20820, 1, 201, 3)));
    CHECK(test, evcat_layout(&recipes_night_drained_entry, drained, night_with_stock(20820, 257, 201, 1)) != EVCAT_VALID);
    drained[offsetof(recipes_night_drained, flags)] = 2;
    CHECK(test, !drained_valid(RECIPES_NIGHT_DRAINED_BYTES));
}

CTEST_SUITE("recipes_entries",
            {"the_catalog_is_trade_recipes_with_its_entries_and_the_libraries",
             t_the_catalog_is_trade_recipes_with_its_entries_and_the_libraries},
            {"the_table_holds_the_seven_recipe_tools", t_the_table_holds_the_seven_recipe_tools},
            {"a_recipe_holds_zero_to_eight_parts_of_eight_bytes", t_a_recipe_holds_zero_to_eight_parts_of_eight_bytes},
            {"amounts_and_stock_ids_are_bounded", t_amounts_and_stock_ids_are_bounded},
            {"sizes_and_units_are_bounded", t_sizes_and_units_are_bounded},
            {"a_drained_night_holds_up_to_256_stock_lines", t_a_drained_night_holds_up_to_256_stock_lines},
            {"a_drained_night_out_of_its_bounds_is_refused", t_a_drained_night_out_of_its_bounds_is_refused})
