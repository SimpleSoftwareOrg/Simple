#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"

enum { NIGHT = 20462 };

static const mix_kit_line bar_lines[] = {{"7001", 2000, 900, 0}, {"7002", 1000, 350, 0}};
static const mix_kit_line door_lines[] = {{"5001", 1000, 0, 0}, {"5002", 1000, 1500, 0}, {"9001", 1000, 200, MIX_LINE_TIP}};

static void t_a_receipt_keeps_its_row_its_lines_and_its_night(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    const mix_sales_row *row;
    const mix_sales_night *night;
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 2, .lines = bar_lines});
    row = mix_sales_row_of(book, 41);
    CHECK(test, row != NULL);
    CHECK_EQ_I64(test, row->night, NIGHT);
    CHECK_EQ_U64(test, row->line_count, 2);
    CHECK_EQ_U64(test, row->flags, MIX_ROW_LINES);
    CHECK_EQ_U64(test, row->hour, 2);
    CHECK_EQ_I64(test, mix_sales_line_at(book, row->line_first + 1)->line_cents, 350);
    CHECK_EQ_U64(test, book->item_count, 2);
    night = mix_sales_night_of(book, NIGHT);
    CHECK_EQ_U64(test, night->receipts, 1);
    CHECK_EQ_I64(test, night->uncategorised.cents, 1250);
    CHECK_EQ_I64(test, night->uncategorised.quantity_milli, 3000);
    CHECK_EQ_U64(test, night->unknown_lines, 2);
    CHECK(test, mix_sales_row_of(book, 42) == NULL && mix_sales_night_of(book, NIGHT + 1) == NULL);
}

static void t_a_duplicate_receipt_replaces_and_counts_once(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    const mix_sales_night *night;
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 2, .lines = bar_lines});
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = bar_lines});
    night = mix_sales_night_of(book, NIGHT);
    CHECK_EQ_U64(test, night->receipts, 1);
    CHECK_EQ_I64(test, night->uncategorised.cents, 900);
    CHECK_EQ_U64(test, night->unknown_lines, 1);
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->line_count, 1);
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->line_first, 2);
    CHECK_EQ_U64(test, book->row_count, 1);
    CHECK_EQ_U64(test, book->unsubtracted, 0);
}

static void t_tips_and_door_comps_are_counted_apart(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    const mix_sales_night *night;
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 7, .night = NIGHT, .reg = MIX_REG_DOOR, .count = 3, .lines = door_lines});
    night = mix_sales_night_of(book, NIGHT);
    CHECK_EQ_I64(test, night->tip_cents, 200);
    CHECK_EQ_U64(test, night->comps, 1);
    CHECK_EQ_I64(test, night->uncategorised.cents, 1500);
    CHECK_EQ_I64(test, night->uncategorised.quantity_milli, 2000);
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 8, .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = door_lines});
    CHECK_EQ_U64(test, mix_sales_night_of(book, NIGHT)->comps, 1);
}

static void t_money_then_lines_keep_both_halves(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    const mix_sales_row *row;
    kit_money(41, NIGHT, 1250, 100);
    row = mix_sales_row_of(book, 41);
    CHECK_EQ_U64(test, row->flags, MIX_ROW_MONEY);
    CHECK_EQ_U64(test, row->hour, 3);
    CHECK_EQ_U64(test, mix_sales_night_of(book, NIGHT) == NULL, 1);
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 2, .lines = bar_lines});
    kit_money(41, NIGHT, 1300, 50);
    row = mix_sales_row_of(book, 41);
    CHECK_EQ_U64(test, row->flags, MIX_ROW_MONEY | MIX_ROW_LINES);
    CHECK_EQ_I64(test, row->cash_cents, 1300);
    CHECK_EQ_I64(test, row->tip_cents, 50);
    CHECK_EQ_U64(test, row->hour, 2);
    CHECK_EQ_U64(test, row->line_count, 2);
    CHECK_EQ_U64(test, book->row_count, 1);
}

static void t_the_newest_payment_stays_whatever_comes_last(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    kit_money_at(41, 1250, 500);
    kit_money_at(41, 900, 0);
    kit_money_at(41, 800, 499);
    CHECK_EQ_I64(test, mix_sales_row_of(book, 41)->cash_cents, 1250);
    kit_money_at(41, 700, 500);
    CHECK_EQ_I64(test, mix_sales_row_of(book, 41)->cash_cents, 700);
    kit_money_at(42, 300, 0);
    CHECK_EQ_I64(test, mix_sales_row_of(book, 42)->cash_cents, 300);
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 2, .lines = bar_lines});
    kit_money_at(41, 600, 100);
    CHECK_EQ_I64(test, mix_sales_row_of(book, 41)->cash_cents, 700);
    CHECK_EQ_U64(test, book->row_count, 2);
}

static void t_the_menu_names_items_and_sorts_lines_into_categories(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    const mix_sales_night *night;
    kit_category(30, "Drinks");
    kit_item("7001", 501, 30);
    kit_item_name(501, "House drink");
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 2, .lines = bar_lines});
    CHECK_EQ_STR(test, mix_sales_item_at(book, 1)->name, "House drink");
    CHECK_EQ_U64(test, mix_sales_line_at(book, 0)->category, 0);
    CHECK_EQ_U64(test, mix_sales_line_at(book, 1)->category, MIX_SALES_NO_CATEGORY);
    night = mix_sales_night_of(book, NIGHT);
    CHECK_EQ_I64(test, night->categories[0].cents, 900);
    CHECK_EQ_I64(test, night->uncategorised.cents, 350);
    CHECK_EQ_U64(test, night->unknown_lines, 1);
    CHECK_EQ_STR(test, book->categories[0].name, "Drinks");
    CHECK(test, mix_sales_item_at(book, 0) == NULL && mix_sales_item_at(book, 3) == NULL);
}

static void t_a_full_name_ends_on_a_whole_letter(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    kit_category(30, "ББББББББББББББББББББББББББББ");
    kit_item("7001", 501, 30);
    kit_item_name(501, "a ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    CHECK_EQ_STR(test, book->categories[0].name, "БББББББББББББББББББББББББББ");
    CHECK_EQ_STR(test, mix_sales_item_at(book, 1)->name, "a ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
}

static void t_a_full_inventory_ends_on_a_whole_letter(ctest_t *test) {
    static const mix_kit_line unnamed[] = {{"ДДДДДДДДДД", 1000, 250, 0}};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_item("ДДДДДДДДДД", 501, 30);
    CHECK_EQ_STR(test, mix_sales_item_at(book, 1)->inventory, "ДДДДДДДДД");
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = unnamed});
    CHECK_EQ_U64(test, book->item_count, 1);
}

static void t_an_item_keeps_its_groups_and_counts_under_the_first(ctest_t *test) {
    static const uint32_t four[] = {31, 30, 32, 33};
    static const uint32_t one[] = {30};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_category(30, "Drinks");
    kit_category(31, "House");
    kit_item_groups("7001", 501, 4, four);
    CHECK_EQ_U64(test, mix_sales_item_at(book, 1)->groups[0], 31);
    CHECK_EQ_U64(test, mix_sales_item_at(book, 1)->groups[3], 33);
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = 41, .night = NIGHT, .reg = MIX_REG_BAR, .count = 1, .lines = bar_lines});
    CHECK_EQ_U64(test, mix_sales_line_at(book, 0)->category, 1);
    kit_item_groups("7001", 501, 1, one);
    CHECK_EQ_U64(test, mix_sales_item_at(book, 1)->groups[0], 30);
    CHECK_EQ_U64(test, mix_sales_item_at(book, 1)->groups[1], 0);
}

static void put_part(const mix_put_receipt_lines *whole, uint8_t part, uint8_t count, int32_t cents) {
    static unsigned char payload[sizeof(mix_put_receipt_lines) + MIX_LINES_MAX * sizeof(mix_receipt_line)];
    const mix_receipt_line line = {.inventory = "1001", .quantity_milli = 1000, .unit_cents = cents, .line_cents = cents,
                                   .line_status = MIX_STATUS_NORMAL};
    mix_put_receipt_lines head = *whole;
    head.part = part;
    head.line_count = count;
    memcpy(payload, &head, sizeof head);
    for (uint32_t index = 0; index < count; index++) memcpy(payload + sizeof head + index * sizeof line, &line, sizeof line);
    mix_sales_kit_fold(MIX_PUT_RECEIPT_LINES, payload, (uint32_t)(sizeof head + count * sizeof line));
}

static mix_sales_book *long_receipt(uint8_t kind) {
    const mix_put_receipt_lines whole = {.receipt = 41, .night = NIGHT, .complete_utc = kit_utc(NIGHT, 23), .cash_register = MIX_REG_BAR,
                                         .status = MIX_STATUS_NORMAL, .kind = kind, .parts = 2};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_category(30, "Drinks");
    kit_item("1001", 501, 30);
    for (uint32_t time = 0; time < 2; time++) {
        put_part(&whole, 0, MIX_LINES_MAX, 450);
        put_part(&whole, 1, 16, 450);
    }
    return book;
}

static void t_the_parts_of_a_long_receipt_add_up_and_count_once(ctest_t *test) {
    const mix_sales_book *book = long_receipt(MIX_KIND_SALE);
    const mix_sales_night *night = mix_sales_night_of(book, NIGHT);
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->line_count, 80);
    CHECK_EQ_I64(test, night->categories[0].cents, 80 * 450);
    CHECK_EQ_I64(test, night->categories[0].quantity_milli, 80000);
    CHECK_EQ_U64(test, night->receipts, 1);
    CHECK_EQ_U64(test, book->parts_dropped, 0);
    CHECK_EQ_I64(test, mix_sales_night_of(long_receipt(MIX_KIND_REFUND), NIGHT)->categories[0].cents, -80 * 450);
}

static void t_a_part_out_of_place_is_dropped_and_marks_the_receipt(ctest_t *test) {
    mix_sales_book *book = long_receipt(MIX_KIND_SALE);
    mix_put_receipt_lines whole = {.receipt = 41, .night = NIGHT, .complete_utc = kit_utc(NIGHT, 23), .cash_register = MIX_REG_BAR,
                                   .status = MIX_STATUS_NORMAL, .kind = MIX_KIND_SALE, .parts = 4};
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->flags & MIX_ROW_MORE, 0);
    put_part(&whole, 2, 1, 450);
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->flags & MIX_ROW_MORE, MIX_ROW_MORE);
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->line_count, 80);
    CHECK_EQ_U64(test, book->parts_dropped, 1);
    for (uint8_t part = 0; part < 4; part++) put_part(&whole, part, MIX_LINES_MAX, 450);
    CHECK_EQ_U64(test, mix_sales_row_of(book, 41)->line_count, 192);
    CHECK_EQ_U64(test, book->parts_dropped, 2);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->categories[0].cents, 192 * 450);
}

static void t_a_later_part_or_a_short_event_is_dropped(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    mix_put_receipt_lines head = {.receipt = 5, .night = NIGHT, .part = 1, .parts = 2, .line_count = 0};
    kit_lines_raw(&head, sizeof head);
    head.part = 0;
    head.line_count = 1;
    kit_lines_raw(&head, sizeof head + sizeof(mix_receipt_line) - 1);
    head.receipt = 0;
    head.line_count = 0;
    kit_lines_raw(&head, sizeof head);
    CHECK_EQ_U64(test, book->parts_dropped, 3);
    CHECK_EQ_U64(test, book->row_count, 0);
    CHECK(test, mix_sales_night_of(book, NIGHT) == NULL);
}

CTEST_SUITE("mix_sales_fold",
            {"a_receipt_keeps_its_row_its_lines_and_its_night", t_a_receipt_keeps_its_row_its_lines_and_its_night},
            {"a_duplicate_receipt_replaces_and_counts_once", t_a_duplicate_receipt_replaces_and_counts_once},
            {"tips_and_door_comps_are_counted_apart", t_tips_and_door_comps_are_counted_apart},
            {"money_then_lines_keep_both_halves", t_money_then_lines_keep_both_halves},
            {"the_newest_payment_stays_whatever_comes_last", t_the_newest_payment_stays_whatever_comes_last},
            {"the_menu_names_items_and_sorts_lines_into_categories", t_the_menu_names_items_and_sorts_lines_into_categories},
            {"a_full_name_ends_on_a_whole_letter", t_a_full_name_ends_on_a_whole_letter},
            {"a_full_inventory_ends_on_a_whole_letter", t_a_full_inventory_ends_on_a_whole_letter},
            {"an_item_keeps_its_groups_and_counts_under_the_first", t_an_item_keeps_its_groups_and_counts_under_the_first},
            {"the_parts_of_a_long_receipt_add_up_and_count_once", t_the_parts_of_a_long_receipt_add_up_and_count_once},
            {"a_part_out_of_place_is_dropped_and_marks_the_receipt", t_a_part_out_of_place_is_dropped_and_marks_the_receipt},
            {"a_later_part_or_a_short_event_is_dropped", t_a_later_part_or_a_short_event_is_dropped})
