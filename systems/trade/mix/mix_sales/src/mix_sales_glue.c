#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

static void mix_sales_book_thunk_lines(void *state, const ev_head *head, const unsigned char *payload) {
    mix_put_receipt_lines event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mix_sales_book_on_lines(state, head, &event, tail);
}

static void mix_sales_book_thunk_receipt_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    mix_sales_book_on_receipt_set(state, head, &event);
}

static void mix_sales_book_thunk_put_item(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_item event;
    memcpy(&event, payload, sizeof event);
    mix_sales_book_on_put_item(state, head, &event);
}

static void mix_sales_book_thunk_put_item_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_name event;
    memcpy(&event, payload, sizeof event);
    mix_sales_book_on_put_item_name(state, head, &event);
}

static void mix_sales_book_thunk_category_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    mix_sales_book_on_category_name(state, head, &event);
}

static const ev_fold mix_sales_book_folds[] = {
    {.kind = MIX_PUT_RECEIPT_LINES, .least = sizeof(mix_put_receipt_lines), .entry = &mix_put_receipt_lines_entry,
     .fold = mix_sales_book_thunk_lines},
    {.kind = TRADE_FOREIGN_MONEY_SALES_RECEIPT_SET, .least = sizeof(money_sales_receipt), .entry = &money_sales_receipt_set_entry,
     .fold = mix_sales_book_thunk_receipt_set},
    {.kind = TRADE_FOREIGN_POS_PUT_ITEM, .least = sizeof(pos_put_item), .entry = &pos_put_item_entry, .fold = mix_sales_book_thunk_put_item},
    {.kind = TRADE_FOREIGN_POS_PUT_ITEM_NAME, .least = sizeof(pos_put_name), .entry = &pos_put_item_name_entry,
     .fold = mix_sales_book_thunk_put_item_name},
    {.kind = TRADE_FOREIGN_POS_PUT_CATEGORY_NAME, .least = sizeof(pos_group), .entry = &pos_put_category_name_entry,
     .fold = mix_sales_book_thunk_category_name},
};

static const ev_selector mix_sales_selectors[] = {
    {.name = "mix.book", .offset = offsetof(mix_sales_state, book), .bytes = sizeof(mix_sales_book),
     .folds = mix_sales_book_folds, .fold_count = sizeof mix_sales_book_folds / sizeof mix_sales_book_folds[0]},
};

const ev_module mix_sales_module = {
    .name = "mix.sales",
    .selectors = mix_sales_selectors,
    .selector_count = sizeof mix_sales_selectors / sizeof mix_sales_selectors[0],
    .state_bytes = sizeof(mix_sales_state),
};
