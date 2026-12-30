#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ORDER_POSTING_ORDER_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ORDER_POSTING_ORDER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { POSTING_ORDER_UNDATED_BIT = 41, POSTING_ORDER_ENDED_BIT = 42, POSTING_ORDER_HIDDEN_BIT = 43 };

static const int64_t POSTING_ORDER_UNDATED = 1LL << POSTING_ORDER_UNDATED_BIT;
static const int64_t POSTING_ORDER_ENDED = 1LL << POSTING_ORDER_ENDED_BIT;
static const int64_t POSTING_ORDER_HIDDEN = 1LL << POSTING_ORDER_HIDDEN_BIT;

enum {
    POSTING_ORDER_PAGE_MAX = 41
};

typedef struct posting_order_key {
    int64_t rank;
    int64_t stamp;
    uint32_t slot;
    uint8_t kind;
    uint8_t active;
    uint8_t reserved[2];
    uint8_t item_id[EDITORIAL_ID_BYTES];
} posting_order_key;

typedef struct posting_order_event {
    int64_t start_utc;
    int64_t end_utc;
} posting_order_event;

typedef struct posting_order_page {
    posting_order_key cursor;
    posting_order_key *items;
    uint32_t cap;
    uint32_t count;
} posting_order_page;

typedef struct posting_order_pages {
    posting_order_key keys[POSTING_ORDER_PAGE_MAX];
    posting_order_key first_keys[POSTING_ORDER_PAGE_MAX];
    posting_order_key match;
    posting_order_page page;
    posting_order_page first;
} posting_order_pages;

__attribute__((warn_unused_result)) int64_t posting_order_rank(posting_order_event event, int64_t now_utc);
__attribute__((warn_unused_result)) bool posting_order_before(const posting_order_key *left, const posting_order_key *right);
void posting_order_consider(const posting_order_key *cand, const posting_order_key *cursor, posting_order_key *best);
__attribute__((warn_unused_result)) bool posting_order_page_init(posting_order_page *page, posting_order_key *items, uint32_t cap,
                                                                 const posting_order_key *cursor);
void posting_order_page_offer(posting_order_page *page, const posting_order_key *cand);

#endif
