#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_keep/src/supply_keep_part.h"

void supply_keep_count(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static uint32_t supplier_index(const supply_book *book, const char eik[SUPPLY_EIK_BYTES]) {
    uint32_t count = book->supplier_count < SUPPLY_KEEP_SUPPLIERS ? book->supplier_count : SUPPLY_KEEP_SUPPLIERS;
    for (uint32_t index = 0; index < count && eik[0] != 0; index++) {
        if (memcmp(book->suppliers[index].eik, eik, SUPPLY_EIK_BYTES) == 0) return index;
    }
    return SUPPLY_KEEP_SUPPLIERS;
}

static uint32_t article_index(const supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]) {
    uint32_t count = supplier->article_count < SUPPLY_KEEP_ARTICLES ? supplier->article_count : SUPPLY_KEEP_ARTICLES;
    for (uint32_t index = 0; index < count && code[0] != 0; index++) {
        if (memcmp(supplier->articles[index].code, code, SUPPLY_CODE_BYTES) == 0) return index;
    }
    return SUPPLY_KEEP_ARTICLES;
}

supply_supplier *supply_keep_supplier(supply_book *book, const char eik[SUPPLY_EIK_BYTES]) {
    uint32_t index = supplier_index(book, eik);
    return index < SUPPLY_KEEP_SUPPLIERS ? &book->suppliers[index] : NULL;
}

supply_article *supply_keep_article(supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]) {
    uint32_t index = article_index(supplier, code);
    return index < SUPPLY_KEEP_ARTICLES ? &supplier->articles[index] : NULL;
}

const supply_supplier *supply_book_supplier(const supply_book *book, const char eik[SUPPLY_EIK_BYTES]) {
    uint32_t index = book == NULL ? SUPPLY_KEEP_SUPPLIERS : supplier_index(book, eik);
    return index < SUPPLY_KEEP_SUPPLIERS ? &book->suppliers[index] : NULL;
}

const supply_article *supply_book_article(const supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]) {
    uint32_t index = supplier == NULL ? SUPPLY_KEEP_ARTICLES : article_index(supplier, code);
    return index < SUPPLY_KEEP_ARTICLES ? &supplier->articles[index] : NULL;
}

void supply_keep_book_on_supplier_set(supply_book *book, const ev_head *head, const supply_supplier_set *event) {
    supply_supplier *supplier = supply_keep_supplier(book, event->eik);
    (void)head;
    if (supplier == NULL && event->eik[0] != 0 && book->supplier_count < SUPPLY_KEEP_SUPPLIERS) {
        supplier = &book->suppliers[book->supplier_count];
        book->supplier_count++;
        memset(supplier, 0, sizeof *supplier);
        memcpy(supplier->eik, event->eik, sizeof supplier->eik);
    }
    if (supplier == NULL) {
        supply_keep_count(&book->refused);
        return;
    }
    memcpy(supplier->name, event->name, sizeof supplier->name);
}

static bool article_holds(const supply_article_set *event) {
    if (event->code[0] == 0 || event->unit < SUPPLY_UNIT_ML || event->unit > SUPPLY_UNIT_PIECE) return false;
    return event->pack_milli > 0 && event->pack_milli <= SUPPLY_PACK_MILLI_MAX;
}

static supply_article *open_article(supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]) {
    supply_article *article = supply_keep_article(supplier, code);
    if (article != NULL || supplier->article_count >= SUPPLY_KEEP_ARTICLES) return article;
    article = &supplier->articles[supplier->article_count];
    supplier->article_count++;
    memset(article, 0, sizeof *article);
    memcpy(article->code, code, sizeof article->code);
    return article;
}

void supply_keep_book_on_article_set(supply_book *book, const ev_head *head, const supply_article_set *event) {
    supply_supplier *supplier = supply_keep_supplier(book, event->eik);
    supply_article *article = NULL;
    (void)head;
    if (supplier != NULL && article_holds(event)) article = open_article(supplier, event->code);
    if (article == NULL) {
        supply_keep_count(&book->refused);
        return;
    }
    memcpy(article->name, event->name, sizeof article->name);
    article->pack_milli = event->pack_milli;
    article->stock = event->stock;
    article->unit = event->unit;
}
