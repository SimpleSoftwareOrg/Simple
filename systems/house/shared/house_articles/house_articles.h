#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ARTICLES_HOUSE_ARTICLES_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ARTICLES_HOUSE_ARTICLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"

enum { HOUSE_ARTICLES_ROWS = 512, HOUSE_ARTICLES_PARTS = 4 };

enum { HOUSE_ARTICLES_ROW_BYTES = 12, HOUSE_ARTICLES_BOOK_BYTES = 6152 };

typedef struct house_articles_row {
    uint32_t article;
    uint32_t version;
    uint8_t access;
    uint8_t reserved[3];
} house_articles_row;

typedef struct house_articles_book {
    uint32_t count;
    uint32_t unapplied;
    house_articles_row rows[HOUSE_ARTICLES_ROWS];
} house_articles_book;

typedef struct house_articles_state {
    house_articles_book book;
} house_articles_state;

_Static_assert(sizeof(house_articles_row) == HOUSE_ARTICLES_ROW_BYTES, "a row of the articles book is 12 bytes");
_Static_assert(offsetof(house_articles_row, access) == 8, "house_articles_row.access is at 8");
_Static_assert(sizeof(house_articles_book) == HOUSE_ARTICLES_BOOK_BYTES, "the articles book is 6,152 bytes");

extern const ev_module house_articles_module;

bool house_articles_takes(const knowhow_article_set *event, uint32_t tail_bytes);
const house_articles_row *house_articles_find(const house_articles_book *book, uint32_t article);

#endif
