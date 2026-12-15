#include <string.h>

#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static uint32_t link_place(const recipes_book *book, uint32_t count, const supply_article_set *event) {
    for (uint32_t place = 0; place < count; place++) {
        const recipes_link *link = &book->links[place];
        if (memcmp(link->eik, event->eik, sizeof link->eik) == 0 && memcmp(link->code, event->code, sizeof link->code) == 0) return place;
    }
    return count;
}

static void remove_link(recipes_book *book, uint32_t count, uint32_t place) {
    memmove(&book->links[place], &book->links[place + 1u], (size_t)(count - place - 1u) * sizeof book->links[0]);
    memset(&book->links[count - 1u], 0, sizeof book->links[0]);
    book->link_count = count - 1u;
}

void recipes_keep_book_on_article_set(recipes_book *book, const ev_head *head, const supply_article_set *event) {
    (void)head;
    uint32_t count = recipes_keep_bounded(book->link_count, RECIPES_KEEP_LINKS);
    uint32_t place = link_place(book, count, event);
    if (event->stock == 0 || event->unit != SUPPLY_UNIT_PIECE || event->pack_milli <= 0) {
        if (place < count) remove_link(book, count, place);
        return;
    }
    if (place >= RECIPES_KEEP_LINKS) {
        if (book->links_full < UINT32_MAX) book->links_full++;
        return;
    }
    if (place == count) book->link_count = count + 1u;
    book->links[place] = (recipes_link){.stock = event->stock, .pack_milli = event->pack_milli};
    memcpy(book->links[place].eik, event->eik, sizeof event->eik);
    memcpy(book->links[place].code, event->code, sizeof event->code);
}

const recipes_link *recipes_book_link(const recipes_book *book, uint32_t product) {
    const trade_drain_size *size = recipes_book_size(book, product);
    uint32_t count = recipes_keep_bounded(book->link_count, RECIPES_KEEP_LINKS);
    if (product == 0 || (size != NULL && size->unit != RECIPES_UNIT_PIECE)) return NULL;
    for (uint32_t place = 0; place < count; place++) {
        if (book->links[place].stock == product) return &book->links[place];
    }
    return NULL;
}
