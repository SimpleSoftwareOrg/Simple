#include <stddef.h>
#include <string.h>

#include "systems/trade/recipes/recipes_drained/src/recipes_drained_part.h"

enum { MICROS_PER_SECOND = 1000000 };

static recipes_drained_scratch *scratch_of(ev_out *out, const recipes_drained_book *book) {
    uint32_t bytes = 0;
    recipes_drained_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return NULL;
    memcpy(&scratch->after, book, sizeof scratch->after);
    return scratch;
}

static recipes_drained_books books_of(const ev_view *view) {
    recipes_drained_books books = {.recipes = recipes_drained_read_recipes(view), .sold = recipes_drained_read_sold(view)};
    return books;
}

static bool books_hold(const recipes_drained_books *books) {
    return books->recipes != NULL && books->sold != NULL;
}

static void send_round(const recipes_drained_books *books, const ev_head *head, ev_out *out, recipes_drained_scratch *scratch) {
    recipes_drained_round round;
    recipes_drained_pick(books, head->time_us / MICROS_PER_SECOND, scratch, &round);
    for (uint32_t index = 0; index < round.count; index++) {
        bool last = index + 1u == round.count;
        recipes_night_drained sent = {.night = round.nights[index], .gen = scratch->after.gen,
                                      .settled_gen = last && round.stale_left == 0u ? scratch->after.gen : scratch->after.settled_gen};
        if (!recipes_drained_send(out, books, &sent, scratch)) return;
        recipes_drained_book_on_night_drained(&scratch->after, head, &sent);
    }
}

void recipes_drained_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    recipes_drained_books books = books_of(view);
    recipes_drained_scratch *scratch = scratch_of(out, recipes_drained_read_drained(view));
    if (scratch == NULL || !books_hold(&books)) return;
    if (ev_time_known(head)) send_round(&books, head, out, scratch);
    (void)clockwake_after_tick(out, RECIPES_CLOCK_WAKE, recipes_drained_need(&scratch->after, &books, head->time_us, &scratch->keys),
                               event);
}

void recipes_drained_on_night_sold(const ev_view *view, const ev_head *head, const mix_night_sold *event, ev_out *out) {
    const recipes_drained_book *book = recipes_drained_read_drained(view);
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_step(out, RECIPES_CLOCK_WAKE, clockwake_data(0, ev_time_known(head)), book->wake_s);
}

static void wake_after_change(const ev_view *view, const ev_head *head, ev_out *out) {
    const recipes_drained_book *book = recipes_drained_read_drained(view);
    if (book == NULL) return;
    (void)clockwake_after_step(out, RECIPES_CLOCK_WAKE, clockwake_data(RECIPES_DRAINED_QUIET_S, ev_time_known(head)), book->wake_s);
}

void recipes_drained_on_recipe_set(const ev_view *view, const ev_head *head, const recipes_recipe_set *event, ev_out *out) {
    (void)event;
    wake_after_change(view, head, out);
}

void recipes_drained_on_recipe_dropped(const ev_view *view, const ev_head *head, const recipes_recipe_dropped *event, ev_out *out) {
    (void)event;
    wake_after_change(view, head, out);
}

void recipes_drained_on_size_set(const ev_view *view, const ev_head *head, const recipes_size_set *event, ev_out *out) {
    (void)event;
    wake_after_change(view, head, out);
}

void recipes_drained_on_article(const ev_view *view, const ev_head *head, const supply_article_set *event, ev_out *out) {
    if (event->stock != 0 && event->unit == SUPPLY_UNIT_PIECE) wake_after_change(view, head, out);
}

void recipes_drained_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    recipes_drained_books books = books_of(view);
    recipes_drained_scratch *scratch = scratch_of(out, recipes_drained_read_drained(view));
    (void)event;
    if (scratch == NULL || !books_hold(&books)) return;
    (void)clockwake_after_start(out, RECIPES_CLOCK_WAKE, recipes_drained_need(&scratch->after, &books, head->time_us, &scratch->keys));
}

void recipes_drained_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const recipes_drained_book *book = recipes_drained_read_drained(view);
    (void)head;
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_step(out, RECIPES_CLOCK_WAKE, clockwake_data(RECIPES_DRAINED_RETRY_S, true), book->wake_s);
}

static clockwake_need recipes_drained_need_view(const ev_view *view, int64_t time_us) {
    static recipes_drained_keys keys;
    recipes_drained_books books = books_of(view);
    return recipes_drained_need(recipes_drained_read_drained(view), &books, time_us, &keys);
}

const clockwake_probe recipes_drained_clock_probe = {.selector = "recipes.drained", .wake_offset = offsetof(recipes_drained_book, wake_s),
                                                     .need = recipes_drained_need_view};
