#include <string.h>

#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static void copy_name(char name[RECIPES_KEEP_NAME_BYTES], const char *from) {
    memcpy(name, from, RECIPES_KEEP_NAME_BYTES);
    name[RECIPES_KEEP_NAME_BYTES - 1] = 0;
}

void recipes_keep_book_on_put_item(recipes_book *book, const ev_head *head, const pos_put_item *event) {
    (void)head;
    recipes_keep_span span = {.base = book->items, .count = &book->item_count, .cap = RECIPES_KEEP_ITEMS,
                              .stride = sizeof book->items[0]};
    uint32_t place;
    recipes_item *item;
    if (event->pos_id == 0) return;
    place = recipes_keep_open(&span, event->pos_id);
    if (place == RECIPES_KEEP_NONE) {
        count_up(&book->menu_full);
        return;
    }
    item = &book->items[place];
    memset(item->groups, 0, sizeof item->groups);
    item->group_count = event->n_groups < RECIPES_KEEP_GROUPS ? event->n_groups : RECIPES_KEEP_GROUPS;
    memcpy(item->groups, event->groups, item->group_count * sizeof item->groups[0]);
    item->status = event->status;
}

void recipes_keep_book_on_put_item_name(recipes_book *book, const ev_head *head, const pos_put_name *event) {
    (void)head;
    uint32_t count = recipes_keep_bounded(book->item_count, RECIPES_KEEP_ITEMS);
    uint32_t place = recipes_keep_find(book->items, count, sizeof book->items[0], event->pos_id);
    if (event->pos_id == 0 || place == RECIPES_KEEP_NONE) return;
    copy_name(book->items[place].name, event->name);
}

void recipes_keep_book_on_category_name(recipes_book *book, const ev_head *head, const pos_group *event) {
    (void)head;
    recipes_keep_span span = {.base = book->categories, .count = &book->category_count, .cap = RECIPES_KEEP_CATEGORIES,
                              .stride = sizeof book->categories[0]};
    uint32_t place;
    if (event->group == 0) return;
    place = recipes_keep_open(&span, event->group);
    if (place == RECIPES_KEEP_NONE) {
        count_up(&book->menu_full);
        return;
    }
    copy_name(book->categories[place].name, event->name);
}
