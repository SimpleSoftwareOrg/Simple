#include <stddef.h>
#include <string.h>

#include "systems/house/shared/house_articles/src/house_articles_glue.h"

static void house_articles_book_thunk_article_set(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_article_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    house_articles_book_on_article_set(state, head, &event, tail);
}

static const ev_fold house_articles_book_folds[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .least = sizeof(knowhow_article_set), .entry = &knowhow_article_set_entry,
     .fold = house_articles_book_thunk_article_set},
};

static const ev_selector house_articles_selectors[] = {
    {.name = "house.articles", .offset = offsetof(house_articles_state, book), .bytes = sizeof(house_articles_book),
     .folds = house_articles_book_folds, .fold_count = sizeof house_articles_book_folds / sizeof house_articles_book_folds[0]},
};

const ev_module house_articles_module = {
    .name = "house.articles",
    .selectors = house_articles_selectors,
    .selector_count = sizeof house_articles_selectors / sizeof house_articles_selectors[0],
    .state_bytes = sizeof(house_articles_state),
};
