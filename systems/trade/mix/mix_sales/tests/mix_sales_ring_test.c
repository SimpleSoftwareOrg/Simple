#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"

enum { NIGHT = 20462, EXTRA = 5000 };

static const mix_kit_line one_line[] = {{"7001", 1000, 300, 0}};

static uint32_t receipt_number(uint32_t index) {
    return (index * 2246822519u) ^ 0x5bd1e995u;
}

static void put_receipts(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        mix_sales_kit_lines(&(mix_kit_receipt){.receipt = receipt_number(index), .night = NIGHT, .reg = MIX_REG_BAR, .count = 1,
                                     .lines = one_line});
    }
}

static void t_the_receipt_ring_evicts_the_oldest_and_keeps_the_index_whole(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    uint32_t found = 0;
    uint32_t lost = 0;
    put_receipts(MIX_SALES_ROWS + EXTRA);
    for (uint32_t index = 0; index < MIX_SALES_ROWS + EXTRA; index++) {
        const mix_sales_row *row = mix_sales_row_of(book, receipt_number(index));
        if (index < EXTRA) lost += row == NULL ? 1u : 0u;
        else found += row != NULL && row->receipt == receipt_number(index) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, lost, EXTRA);
    CHECK_EQ_U64(test, found, MIX_SALES_ROWS);
    CHECK_EQ_U64(test, book->evicted, EXTRA);
    CHECK_EQ_U64(test, book->row_count, MIX_SALES_ROWS);
    CHECK_EQ_U64(test, mix_sales_night_of(book, NIGHT)->receipts, MIX_SALES_ROWS + EXTRA);
}

static void t_the_line_ring_forgets_old_lines_and_their_take_back(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    put_receipts(MIX_SALES_ROWS);
    for (uint32_t index = 0; index < MIX_SALES_LINES; index++) {
        mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 1u + index % 4u, .night = NIGHT + 1, .reg = MIX_REG_BAR, .count = 1,
                                     .lines = one_line});
    }
    CHECK(test, mix_sales_line_at(book, 0) == NULL);
    CHECK(test, mix_sales_line_at(book, MIX_SALES_ROWS) != NULL);
    CHECK(test, mix_sales_line_at(book, MIX_SALES_ROWS + MIX_SALES_LINES) == NULL);
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = receipt_number(100), .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = one_line});
    CHECK_EQ_U64(test, book->unsubtracted, 1);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT + 1)->uncategorised.cents, 4 * 300);
    CHECK_EQ_U64(test, mix_sales_night_of(book, NIGHT + 1)->receipts, 4);
}

static void t_a_night_1024_later_takes_over_the_slot(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 1, .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = one_line});
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 2, .night = NIGHT + MIX_SALES_NIGHTS, .reg = MIX_REG_BAR, .count = 1, .lines = one_line});
    CHECK(test, mix_sales_night_of(book, NIGHT) == NULL);
    CHECK_EQ_U64(test, mix_sales_night_of(book, NIGHT + MIX_SALES_NIGHTS)->receipts, 1);
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 1, .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = one_line});
    CHECK_EQ_U64(test, mix_sales_night_of(book, NIGHT)->receipts, 1);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, 300);
}

static void t_the_menu_holds_512_items_and_32_categories(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    char inventory[MIX_INVENTORY_BYTES];
    for (uint32_t index = 0; index <= MIX_SALES_ITEMS; index++) {
        memset(inventory, 0, sizeof inventory);
        for (uint32_t place = 0, rest = index; place < 4; place++, rest /= 10) inventory[3 - place] = "0123456789"[rest % 10];
        kit_item(inventory, 1000 + index, 0);
    }
    for (uint32_t index = 0; index <= MIX_SALES_CATEGORIES; index++) kit_category(100 + index, "Group");
    CHECK_EQ_U64(test, book->item_count, MIX_SALES_ITEMS);
    CHECK_EQ_U64(test, book->menu_full, 1);
    CHECK_EQ_U64(test, book->category_count, MIX_SALES_CATEGORIES);
    CHECK_EQ_U64(test, mix_sales_item_at(book, MIX_SALES_ITEMS)->pos_id, 1000 + MIX_SALES_ITEMS - 1);
    CHECK(test, mix_sales_item_at(book, MIX_SALES_ITEMS + 1) == NULL);
}

static void t_the_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MIX_SALES_ITEMS, 512);
    CHECK_EQ_U64(test, MIX_SALES_CATEGORIES, 64);
    CHECK_EQ_U64(test, MIX_SALES_ROWS, 65536);
    CHECK_EQ_U64(test, MIX_SALES_INDEX, 131072);
    CHECK_EQ_U64(test, MIX_SALES_LINES, 131072);
    CHECK_EQ_U64(test, MIX_SALES_NIGHTS, 1024);
    CHECK_EQ_U64(test, sizeof(mix_sales_state), 7960360);
    CHECK_EQ_U64(test, mix_sales_module.state_bytes, sizeof(mix_sales_state));
}

CTEST_SUITE("mix_sales_ring",
            {"the_receipt_ring_evicts_the_oldest_and_keeps_the_index_whole", t_the_receipt_ring_evicts_the_oldest_and_keeps_the_index_whole},
            {"the_line_ring_forgets_old_lines_and_their_take_back", t_the_line_ring_forgets_old_lines_and_their_take_back},
            {"a_night_1024_later_takes_over_the_slot", t_a_night_1024_later_takes_over_the_slot},
            {"the_menu_holds_512_items_and_32_categories", t_the_menu_holds_512_items_and_32_categories},
            {"the_limits_are_pinned", t_the_limits_are_pinned})
