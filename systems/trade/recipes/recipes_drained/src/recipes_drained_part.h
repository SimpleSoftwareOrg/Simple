#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_DRAINED_SRC_RECIPES_DRAINED_PART_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_DRAINED_SRC_RECIPES_DRAINED_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/recipes/recipes_drained/recipes_drained.h"

enum {
    RECIPES_DRAINED_SLOT_NIGHT_SOLD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + RECIPES_DRAINED_BIND_NIGHT_SOLD,
    RECIPES_DRAINED_SLOT_ARTICLE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + RECIPES_DRAINED_BIND_ARTICLE
};

typedef struct recipes_drained_round {
    int32_t nights[RECIPES_DRAINED_PER_WAKE];
    uint32_t count;
    uint32_t stale_left;
} recipes_drained_round;

void recipes_drained_book_on_night_sold(recipes_drained_book *book, const ev_head *head, const mix_night_sold *event, ev_bytes tail);
void recipes_drained_book_on_recipe(recipes_drained_book *book, const ev_head *head, const recipes_recipe_set *event);
void recipes_drained_book_on_dropped(recipes_drained_book *book, const ev_head *head, const recipes_recipe_dropped *event);
void recipes_drained_book_on_size_set(recipes_drained_book *book, const ev_head *head, const recipes_size_set *event);
void recipes_drained_book_on_article(recipes_drained_book *book, const ev_head *head, const supply_article_set *event);
void recipes_drained_book_on_night_drained(recipes_drained_book *book, const ev_head *head, const recipes_night_drained *event);
void recipes_drained_book_on_started(recipes_drained_book *book, const ev_head *head, const ev_started *event);
void recipes_drained_book_on_clock_tick(recipes_drained_book *book, const ev_head *head, const clock_tick *event);
void recipes_drained_book_on_clock_wake(recipes_drained_book *book, const ev_head *head, const clock_wake *event);

void recipes_drained_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void recipes_drained_on_night_sold(const ev_view *view, const ev_head *head, const mix_night_sold *event, ev_out *out);
void recipes_drained_on_recipe_set(const ev_view *view, const ev_head *head, const recipes_recipe_set *event, ev_out *out);
void recipes_drained_on_recipe_dropped(const ev_view *view, const ev_head *head, const recipes_recipe_dropped *event, ev_out *out);
void recipes_drained_on_size_set(const ev_view *view, const ev_head *head, const recipes_size_set *event, ev_out *out);
void recipes_drained_on_article(const ev_view *view, const ev_head *head, const supply_article_set *event, ev_out *out);
void recipes_drained_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void recipes_drained_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

__attribute__((warn_unused_result)) const recipes_drained_book *recipes_drained_read_drained(const ev_view *view);
__attribute__((warn_unused_result)) const recipes_book *recipes_drained_read_recipes(const ev_view *view);
__attribute__((warn_unused_result)) const recipes_sold_book *recipes_drained_read_sold(const ev_view *view);
__attribute__((warn_unused_result)) recipes_drained_books recipes_drained_books_of(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *recipes_drained_emit_night_drained(ev_out *out, const recipes_night_drained *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) int64_t recipes_drained_due_s(const recipes_drained_book *book, const recipes_drained_books *books,
                                                                  const recipes_drained_keys *keys, const recipes_drained_night *slot);
void recipes_drained_pick(const recipes_drained_books *books, int64_t now_s, recipes_drained_scratch *scratch,
                          recipes_drained_round *round);
__attribute__((warn_unused_result)) bool recipes_drained_send(ev_out *out, const recipes_drained_books *books, recipes_night_drained *head,
                                                              recipes_drained_scratch *scratch);

#endif
