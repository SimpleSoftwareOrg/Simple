#include <stddef.h>

#include "systems/trade/recipes/recipes_drained/src/recipes_drained_part.h"

static clockwake_need recipes_drained_need_view(const ev_view *view, int64_t time_us) {
    static recipes_drained_keys keys;
    recipes_drained_books books = recipes_drained_books_of(view);
    return recipes_drained_need(recipes_drained_read_drained(view), &books, time_us, &keys);
}

const clockwake_probe recipes_drained_clock_probe = {.selector = "recipes.drained", .wake_offset = offsetof(recipes_drained_book, wake_s),
                                                     .need = recipes_drained_need_view};
