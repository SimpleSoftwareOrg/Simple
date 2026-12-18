#include <stdbool.h>
#include <stdint.h>

#include "systems/house/shared/house_articles/src/house_articles_glue.h"

static const uint16_t part_limits[HOUSE_ARTICLES_PARTS] = {KNOWHOW_TITLE_MAX, KNOWHOW_TEXT_MAX, KNOWHOW_STEPS_MAX, KNOWHOW_TAGS_MAX};

static bool sizes_hold(const knowhow_article_set *event, uint32_t tail_bytes) {
    const uint16_t sizes[HOUSE_ARTICLES_PARTS] = {event->title_bytes, event->body_bytes, event->steps_bytes, event->tags_bytes};
    uint32_t total = 0;
    if (event->title_bytes < KNOWHOW_TITLE_MIN) return false;
    for (uint32_t part = 0; part < HOUSE_ARTICLES_PARTS; part++) {
        if (sizes[part] > part_limits[part]) return false;
        total += sizes[part];
    }
    return total <= KNOWHOW_TEXT_MAX && total == tail_bytes;
}

bool house_articles_takes(const knowhow_article_set *event, uint32_t tail_bytes) {
    if (event->article == 0u || event->version == 0u || event->editor == 0u) return false;
    if (event->access < KNOWHOW_ACCESS_STAFF || event->access > KNOWHOW_ACCESS_OWNERS) return false;
    if (event->category > KNOWHOW_CATEGORY_MAX || event->flags > KNOWHOW_FLAGS_ALL) return false;
    return sizes_hold(event, tail_bytes);
}

static uint32_t rows_of(const house_articles_book *book) {
    return book->count < HOUSE_ARTICLES_ROWS ? book->count : HOUSE_ARTICLES_ROWS;
}

static uint32_t place_of(const house_articles_book *book, uint32_t article) {
    uint32_t count = rows_of(book);
    for (uint32_t index = 0; index < count; index++) {
        if (book->rows[index].article == article) return index;
    }
    return count;
}

const house_articles_row *house_articles_find(const house_articles_book *book, uint32_t article) {
    uint32_t place = place_of(book, article);
    return article != 0u && place < rows_of(book) ? &book->rows[place] : NULL;
}

static bool apply(house_articles_book *state, const knowhow_article_set *event) {
    uint32_t place = place_of(state, event->article);
    if (place >= HOUSE_ARTICLES_ROWS) return false;
    if (place < rows_of(state) && event->version <= state->rows[place].version) return false;
    if (place == rows_of(state)) state->count = place + 1u;
    state->rows[place] = (house_articles_row){.article = event->article, .version = event->version, .access = event->access};
    return true;
}

void house_articles_book_on_article_set(house_articles_book *state, const ev_head *head, const knowhow_article_set *event, ev_bytes tail) {
    (void)head;
    if (house_articles_takes(event, tail.len) && (tail.bytes != NULL || tail.len == 0u) && apply(state, event)) return;
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}
