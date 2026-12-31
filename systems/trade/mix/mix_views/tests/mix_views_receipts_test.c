#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/mix/mix_views/tests/mix_views_fixture.h"

static const char whole_night[] =
    "Receipts of the night of 2026-01-09: 5 receipts\n"
    "22:05 door receipt 42: 10.00 EUR (payment not known yet)\n"
    "  1 x Entry (no category) at 10.00 EUR = 10.00 EUR\n"
    "22:10 door receipt 43: 0.00 EUR (payment not known yet)\n"
    "  1 x Entry (no category) at 0.00 EUR = 0.00 EUR\n"
    "23:10 bar receipt 41: 16.00 EUR (cash 16.00 EUR), tip 1.00 EUR\n"
    "  2 x Lager (Beer) at 4.50 EUR = 9.00 EUR\n"
    "  1 x Rum (Spirits) at 6.00 EUR = 6.00 EUR\n"
    "  1 x inventory 9001 (tip) at 1.00 EUR = 1.00 EUR\n"
    "01:00 bar receipt 46: 2.50 EUR (payment not known yet)\n"
    "  1 x inventory 7777 (no category) at 2.50 EUR = 2.50 EUR\n"
    "01:10 bar receipt 44: 13.50 EUR (payment not known yet), deleted\n"
    "  3 x Lager (Beer) at 4.50 EUR = 13.50 EUR\n";

static void t_a_night_lists_every_receipt_by_time_with_its_lines(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK_EQ_STR(test, answer.text, whole_night);
}

static void t_register_and_hour_narrow_the_list(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"register\":\"door\",\"hour\":22}");
    CHECK_EQ_STR(test, answer.text,
                 "Receipts of the night of 2026-01-09, door, hour 22: 2 receipts\n"
                 "22:05 door receipt 42: 10.00 EUR (payment not known yet)\n"
                 "  1 x Entry (no category) at 10.00 EUR = 10.00 EUR\n"
                 "22:10 door receipt 43: 0.00 EUR (payment not known yet)\n"
                 "  1 x Entry (no category) at 0.00 EUR = 0.00 EUR\n");
    answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-10\",\"register\":\"other\"}");
    CHECK_EQ_STR(test, answer.text, "Receipts of the night of 2026-01-10, other: 0 receipts\n");
}

static void t_an_offset_skips_the_first_receipts(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"offset\":4}");
    CHECK_EQ_STR(test, answer.text,
                 "Receipts of the night of 2026-01-09: 5 receipts\n"
                 "01:10 bar receipt 44: 13.50 EUR (payment not known yet), deleted\n"
                 "  3 x Lager (Beer) at 4.50 EUR = 13.50 EUR\n");
}

static void t_a_long_night_comes_in_pages(ctest_t *test) {
    static mix_kit_line many[MIX_LINES_MAX];
    const mix_sales_book *book = stock_menu();
    views_answer answer;
    for (uint32_t index = 0; index < MIX_LINES_MAX; index++) many[index] = (mix_kit_line){"1001", 1000, 450, 0};
    for (uint32_t receipt = 1; receipt <= 20; receipt++) {
        views_sell(&(views_receipt){.receipt = receipt, .night = NIGHT, .minutes_after_noon = 600 + (int32_t)receipt,
                                    .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL, .count = MIX_LINES_MAX, .lines = many});
    }
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied);
    CHECK(test, strstr(answer.text, "Receipts of the night of 2026-01-09: 20 receipts\n") == answer.text);
    CHECK(test, strstr(answer.text, "More: continue with offset 9.\n") != NULL);
    CHECK(test, strlen(answer.text) < ROWS_TEXT_MAX);
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"offset\":18}");
    CHECK(test, strstr(answer.text, "More:") == NULL);
    CHECK(test, strstr(answer.text, "bar receipt 19:") != NULL);
}

static void t_lines_out_of_the_ring_are_said(ctest_t *test) {
    mix_sales_book *book = stock_night();
    views_answer answer;
    book->lines_written += MIX_SALES_LINES;
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"register\":\"door\"}");
    CHECK(test, strstr(answer.text, "22:05 door receipt 42: 10.00 EUR (payment not known yet)\n  (lines no longer kept)\n") != NULL);
}

static void t_a_receipt_with_a_payment_and_no_lines_says_so(ctest_t *test) {
    static const char voided[] = ", voided\n  (known from Money only: no lines were read)\n";
    static const char only[] = " bar receipt 90 (cash 5.00 EUR)\n"
                               "  (payment only: its lines were never read; backfill_sales_lines reads a past night)\n";
    mix_sales_book *book = stock_night();
    kit_money_at(90, 500, 0);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, only) != NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text, ": total 27.50 EUR") != NULL);
    book->rows[book->row_count - 1u].money_status = 3;
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, voided) != NULL);
}

static void t_a_deleted_line_is_listed_as_deleted(ctest_t *test) {
    static const mix_kit_line lines[] = {{"1001", 1000, 450, 0}, {"1002", 1000, 600, MIX_KEPT_VOID}};
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 7, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_NORMAL, .count = 2, .lines = lines});
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, "= 6.00 EUR, deleted\n") != NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text, "Rum") == NULL);
}

static void sell_parts(uint32_t number, uint32_t count) {
    static unsigned char payload[sizeof(mix_put_receipt_lines) + MIX_LINES_MAX * sizeof(mix_receipt_line)];
    uint32_t parts = count > MIX_LINES_MAX ? (count + MIX_LINES_MAX - 1u) / MIX_LINES_MAX : 1u;
    uint32_t left = count;
    for (uint32_t part = 0; part < parts; part++) {
        uint32_t take = left > MIX_LINES_MAX ? MIX_LINES_MAX : left;
        mix_put_receipt_lines head = {.receipt = 4000000000u + number, .night = NIGHT, .cash_register = MIX_REG_BAR,
                                      .status = MIX_STATUS_NORMAL, .kind = MIX_KIND_SALE, .flags = MIX_FLAG_TOTAL_KNOWN,
                                      .total_cents = -1000000000, .part = (uint8_t)part, .parts = (uint8_t)parts,
                                      .line_count = (uint8_t)take};
        head.complete_utc = kit_utc(NIGHT, 2) + (int64_t)number;
        memcpy(payload, &head, sizeof head);
        for (uint32_t index = 0; index < take; index++) {
            mix_receipt_line line = {.quantity_milli = -999999, .unit_cents = 1000001, .line_cents = -1000000000,
                                     .line_status = MIX_STATUS_DELETED};
            snprintf(line.inventory, sizeof line.inventory, "9000000000000000%u", index % 10u);
            memcpy(payload + sizeof head + index * sizeof line, &line, sizeof line);
        }
        mix_sales_kit_fold(MIX_PUT_RECEIPT_LINES, payload, sizeof head + take * sizeof(mix_receipt_line));
        left -= take;
    }
}

static mix_sales_book *stock_long_menu(void) {
    mix_sales_book *book = mix_sales_kit_reset();
    char name[MIX_SALES_NAME_BYTES];
    char inv[MIX_INVENTORY_BYTES];
    for (uint32_t group = 0; group < 10u; group++) {
        memset(name, 'G', MIX_SALES_NAME_BYTES - 1u);
        name[MIX_SALES_NAME_BYTES - 1u] = 0;
        name[0] = (char)('0' + group);
        kit_category(30u + group, name);
        snprintf(inv, sizeof inv, "9000000000000000%u", group);
        kit_item(inv, 4000000000u + group, 30u + group);
        memset(name, 'N', MIX_SALES_NAME_BYTES - 1u);
        name[0] = (char)('0' + group);
        kit_item_name(4000000000u + group, name);
    }
    return book;
}

static bool parse_next_offset(const char *text, uint32_t *offset) {
    const char *mark = strstr(text, "More: continue with offset ");
    uint32_t value = 0;
    if (mark == NULL) return false;
    mark += strlen("More: continue with offset ");
    if (*mark < '0' || *mark > '9') return false;
    while (*mark >= '0' && *mark <= '9') {
        value = value * 10u + (uint32_t)(*mark - '0');
        mark++;
    }
    *offset = value;
    return true;
}

static uint32_t count_substring(const char *text, const char *needle) {
    uint32_t count = 0;
    size_t len = strlen(needle);
    for (const char *place = text; (place = strstr(place, needle)) != NULL; place += len) count++;
    return count;
}

static uint32_t fill_preceding_receipts(uint32_t total_lines) {
    uint32_t number = 1u;
    uint32_t left = total_lines;
    while (left > 0u) {
        uint32_t take = left > 20u ? 20u : left;
        sell_parts(number++, take);
        left -= take;
    }
    return number;
}

static void check_all_pages(ctest_t *test, const mix_sales_book *book, uint32_t expected) {
    char args[64];
    uint32_t offset = 0u, seen = 0u;
    for (;;) {
        uint32_t next = 0u;
        views_answer answer;
        snprintf(args, sizeof args, "{\"date\":\"2026-01-09\",\"offset\":%u}", offset);
        answer = views_ask(book, MIX_TOOL_RECEIPTS, args);
        CHECK(test, answer.replied && !answer.is_error);
        if (!answer.replied || answer.is_error) return;
        CHECK(test, strlen(answer.text) < ROWS_TEXT_MAX);
        seen += count_substring(answer.text, " bar receipt ");
        if (!parse_next_offset(answer.text, &next)) break;
        CHECK(test, next > offset);
        if (next <= offset) return;
        offset = next;
    }
    CHECK_EQ_U64(test, seen, expected);
}

static void check_longest_receipt_pages(ctest_t *test, uint32_t lines) {
    static const uint32_t befores[] = {0u, 61u, 100u, 122u, 140u};
    for (size_t index = 0; index < sizeof befores / sizeof befores[0]; index++) {
        mix_sales_book *book = stock_long_menu();
        uint32_t number = fill_preceding_receipts(befores[index]);
        sell_parts(number, lines);
        check_all_pages(test, book, number);
    }
}

static void t_a_long_receipt_with_longest_names_pages_cleanly(ctest_t *test) {
    check_longest_receipt_pages(test, 64u);
    check_longest_receipt_pages(test, 128u);
}

static const mix_sales_book *stock_oversized_first(void) {
    const mix_sales_book *book = stock_long_menu();
    sell_parts(1u, 255u);
    sell_parts(2u, 1u);
    return book;
}

static void t_a_single_receipt_longer_than_the_answer_says_so(ctest_t *test) {
    views_answer answer = views_ask(stock_oversized_first(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied && !answer.is_error);
    CHECK(test, strlen(answer.text) < ROWS_TEXT_MAX);
    CHECK(test, strstr(answer.text, "4000000001:") != NULL);
    CHECK(test, strstr(answer.text, "  (255 lines not shown)\n") != NULL);
    CHECK(test, strstr(answer.text, " x ") == NULL);
    CHECK(test, strstr(answer.text, "More: continue with offset 1.\n") != NULL);
}

static void t_the_receipt_after_an_oversized_one_is_on_the_next_page(ctest_t *test) {
    views_answer answer = views_ask(stock_oversized_first(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"offset\":1}");
    CHECK(test, answer.replied && !answer.is_error);
    CHECK(test, strstr(answer.text, "4000000002:") != NULL);
    CHECK(test, strstr(answer.text, "not shown") == NULL);
}

static void t_an_oversized_last_receipt_has_no_continue_line(ctest_t *test) {
    mix_sales_book *book = stock_long_menu();
    views_answer answer;
    sell_parts(1u, 255u);
    book->rows[0].flags |= MIX_ROW_MORE;
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied && !answer.is_error);
    CHECK(test, strlen(answer.text) < ROWS_TEXT_MAX);
    CHECK(test, strstr(answer.text, "  (255 lines not shown)\n") != NULL);
    CHECK(test, strstr(answer.text, "  (more lines than these 255: the rest was not read)\n") != NULL);
    CHECK(test, strstr(answer.text, "More:") == NULL);
}

static void t_other_tools_are_not_answered_here(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_STATUS, "{}");
    CHECK_EQ_U64(test, answer.outputs, 0);
    answer = views_ask(stock_night(), MIX_TOOL_COUNT, "{}");
    CHECK_EQ_U64(test, answer.outputs, 0);
    answer = views_ask(stock_night(), 5, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-09\"}");
    CHECK_EQ_U64(test, answer.outputs, 0);
}

static void t_a_receipt_with_more_lines_than_were_read_says_so(ctest_t *test) {
    mix_sales_book *book = stock_night();
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, "more lines") == NULL);
    book->rows[0].flags |= MIX_ROW_MORE;
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text,
                       "\n  (more lines than these 3: the rest was not read)\n") != NULL);
}

CTEST_SUITE("mix_views_receipts",
            {"a_night_lists_every_receipt_by_time_with_its_lines", t_a_night_lists_every_receipt_by_time_with_its_lines},
            {"register_and_hour_narrow_the_list", t_register_and_hour_narrow_the_list},
            {"an_offset_skips_the_first_receipts", t_an_offset_skips_the_first_receipts},
            {"a_long_night_comes_in_pages", t_a_long_night_comes_in_pages},
            {"lines_out_of_the_ring_are_said", t_lines_out_of_the_ring_are_said},
            {"a_receipt_with_a_payment_and_no_lines_says_so", t_a_receipt_with_a_payment_and_no_lines_says_so},
            {"a_deleted_line_is_listed_as_deleted", t_a_deleted_line_is_listed_as_deleted},
            {"a_receipt_with_more_lines_than_were_read_says_so", t_a_receipt_with_more_lines_than_were_read_says_so},
            {"a_long_receipt_with_longest_names_pages_cleanly", t_a_long_receipt_with_longest_names_pages_cleanly},
            {"a_single_receipt_longer_than_the_answer_says_so", t_a_single_receipt_longer_than_the_answer_says_so},
            {"the_receipt_after_an_oversized_one_is_on_the_next_page",
             t_the_receipt_after_an_oversized_one_is_on_the_next_page},
            {"an_oversized_last_receipt_has_no_continue_line", t_an_oversized_last_receipt_has_no_continue_line},
            {"other_tools_are_not_answered_here", t_other_tools_are_not_answered_here})
