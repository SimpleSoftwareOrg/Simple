#include <stddef.h>
#include <string.h>

#include "systems/trade/supply/supply_keep/src/supply_keep_part.h"

static void supply_keep_book_thunk_supplier_set(void *state, const ev_head *head, const unsigned char *payload) {
    supply_supplier_set event;
    memcpy(&event, payload, sizeof event);
    supply_keep_book_on_supplier_set(state, head, &event);
}

static void supply_keep_book_thunk_article_set(void *state, const ev_head *head, const unsigned char *payload) {
    supply_article_set event;
    memcpy(&event, payload, sizeof event);
    supply_keep_book_on_article_set(state, head, &event);
}

static void supply_keep_book_thunk_prices_set(void *state, const ev_head *head, const unsigned char *payload) {
    supply_prices_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    supply_keep_book_on_prices_set(state, head, &event, tail);
}

static void supply_keep_book_thunk_lines_set(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_lines_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    supply_keep_book_on_lines_set(state, head, &event, tail);
}

static const ev_fold supply_keep_book_folds[] = {
    {.kind = SUPPLY_SUPPLIER_SET, .least = sizeof(supply_supplier_set), .entry = &supply_supplier_set_entry,
     .fold = supply_keep_book_thunk_supplier_set},
    {.kind = SUPPLY_ARTICLE_SET, .least = sizeof(supply_article_set), .entry = &supply_article_set_entry,
     .fold = supply_keep_book_thunk_article_set},
    {.kind = SUPPLY_PRICES_SET, .least = sizeof(supply_prices_set), .entry = &supply_prices_set_entry,
     .fold = supply_keep_book_thunk_prices_set},
    {.kind = TRADE_FOREIGN_INVOICES_LINES_SET, .least = sizeof(invoices_lines_set), .entry = &invoices_lines_set_entry,
     .fold = supply_keep_book_thunk_lines_set},
};

static const ev_selector supply_keep_selectors[] = {
    {.name = "supply.book", .offset = offsetof(supply_keep_state, book), .bytes = sizeof(supply_book),
     .folds = supply_keep_book_folds, .fold_count = sizeof supply_keep_book_folds / sizeof supply_keep_book_folds[0]},
};

const ev_module supply_keep_module = {
    .name = "supply.keep",
    .selectors = supply_keep_selectors,
    .selector_count = sizeof supply_keep_selectors / sizeof supply_keep_selectors[0],
    .state_bytes = sizeof(supply_keep_state),
};
