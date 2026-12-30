#include <stddef.h>
#include <string.h>

#include "systems/trade/recipes/recipes_drained/src/recipes_drained_part.h"

static void recipes_drained_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_tick(view, head, &event, out);
}

static void recipes_drained_thunk_night_sold(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mix_night_sold event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_night_sold(view, head, &event, out);
}

static void recipes_drained_thunk_recipe_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    recipes_recipe_set event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_recipe_set(view, head, &event, out);
}

static void recipes_drained_thunk_recipe_dropped(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    recipes_recipe_dropped event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_recipe_dropped(view, head, &event, out);
}

static void recipes_drained_thunk_size_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    recipes_size_set event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_size_set(view, head, &event, out);
}

static void recipes_drained_thunk_article(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    supply_article_set event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_article(view, head, &event, out);
}

static void recipes_drained_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_started(view, head, &event, out);
}

static void recipes_drained_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_on_step_refused(view, head, &event, out);
}

static void recipes_drained_book_thunk_night_sold(void *state, const ev_head *head, const unsigned char *payload) {
    mix_night_sold event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    recipes_drained_book_on_night_sold(state, head, &event, tail);
}

static void recipes_drained_book_thunk_recipe(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_recipe_set event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_recipe(state, head, &event);
}

static void recipes_drained_book_thunk_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_recipe_dropped event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_dropped(state, head, &event);
}

static void recipes_drained_book_thunk_size_set(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_size_set event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_size_set(state, head, &event);
}

static void recipes_drained_book_thunk_article(void *state, const ev_head *head, const unsigned char *payload) {
    supply_article_set event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_article(state, head, &event);
}

static void recipes_drained_book_thunk_night_drained(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_night_drained event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_night_drained(state, head, &event);
}

static void recipes_drained_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_started(state, head, &event);
}

static void recipes_drained_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_clock_tick(state, head, &event);
}

static void recipes_drained_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    recipes_drained_book_on_clock_wake(state, head, &event);
}

static const ev_entry *const recipes_drained_slots[] = {&mix_night_sold_entry, &supply_article_set_entry};

static const ev_emit recipes_drained_tick_emits[] = {
    {.kind = RECIPES_NIGHT_DRAINED, .most = RECIPES_DRAINED_PER_WAKE, .entry = &recipes_night_drained_entry},
    {.kind = RECIPES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit recipes_drained_wake_emits[] = {
    {.kind = RECIPES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler recipes_drained_handlers[] = {
    {.kind = RECIPES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = recipes_drained_thunk_tick,
     .emits = recipes_drained_tick_emits, .emit_count = sizeof recipes_drained_tick_emits / sizeof recipes_drained_tick_emits[0]},
    {.kind = RECIPES_DRAINED_SLOT_NIGHT_SOLD, .least = sizeof(mix_night_sold), .entry = &mix_night_sold_entry,
     .handle = recipes_drained_thunk_night_sold, .emits = recipes_drained_wake_emits,
     .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
    {.kind = RECIPES_RECIPE_SET, .least = sizeof(recipes_recipe_set), .entry = &recipes_recipe_set_entry,
     .handle = recipes_drained_thunk_recipe_set, .emits = recipes_drained_wake_emits,
     .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
    {.kind = RECIPES_RECIPE_DROPPED, .least = sizeof(recipes_recipe_dropped), .entry = &recipes_recipe_dropped_entry,
     .handle = recipes_drained_thunk_recipe_dropped, .emits = recipes_drained_wake_emits,
     .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
    {.kind = RECIPES_SIZE_SET, .least = sizeof(recipes_size_set), .entry = &recipes_size_set_entry,
     .handle = recipes_drained_thunk_size_set, .emits = recipes_drained_wake_emits,
     .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = recipes_drained_thunk_started,
     .emits = recipes_drained_wake_emits, .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = recipes_drained_thunk_step_refused, .emits = recipes_drained_wake_emits,
     .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
    {.kind = RECIPES_DRAINED_SLOT_ARTICLE, .least = sizeof(supply_article_set), .entry = &supply_article_set_entry,
     .handle = recipes_drained_thunk_article, .emits = recipes_drained_wake_emits,
     .emit_count = sizeof recipes_drained_wake_emits / sizeof recipes_drained_wake_emits[0]},
};

static const ev_fold recipes_drained_book_folds[] = {
    {.kind = RECIPES_DRAINED_SLOT_NIGHT_SOLD, .least = sizeof(mix_night_sold), .entry = &mix_night_sold_entry,
     .fold = recipes_drained_book_thunk_night_sold},
    {.kind = RECIPES_RECIPE_SET, .least = sizeof(recipes_recipe_set), .entry = &recipes_recipe_set_entry,
     .fold = recipes_drained_book_thunk_recipe},
    {.kind = RECIPES_RECIPE_DROPPED, .least = sizeof(recipes_recipe_dropped), .entry = &recipes_recipe_dropped_entry,
     .fold = recipes_drained_book_thunk_dropped},
    {.kind = RECIPES_SIZE_SET, .least = sizeof(recipes_size_set), .entry = &recipes_size_set_entry,
     .fold = recipes_drained_book_thunk_size_set},
    {.kind = RECIPES_NIGHT_DRAINED, .least = sizeof(recipes_night_drained), .entry = &recipes_night_drained_entry,
     .fold = recipes_drained_book_thunk_night_drained},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = recipes_drained_book_thunk_started},
    {.kind = RECIPES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = recipes_drained_book_thunk_clock_tick},
    {.kind = RECIPES_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = recipes_drained_book_thunk_clock_wake},
    {.kind = RECIPES_DRAINED_SLOT_ARTICLE, .least = sizeof(supply_article_set), .entry = &supply_article_set_entry,
     .fold = recipes_drained_book_thunk_article},
};

static const ev_selector recipes_drained_selectors[] = {
    {.name = "recipes.drained", .offset = offsetof(recipes_drained_state, book), .bytes = sizeof(recipes_drained_book),
     .folds = recipes_drained_book_folds, .fold_count = sizeof recipes_drained_book_folds / sizeof recipes_drained_book_folds[0]},
};

static const ev_read recipes_drained_reads[] = {
    {.selector = "recipes.drained", .bytes = sizeof(recipes_drained_book)},
    {.selector = "recipes.book", .bytes = sizeof(recipes_book)},
    {.selector = "recipes.sold", .bytes = sizeof(recipes_sold_book)},
};

const ev_module recipes_drained_module = {
    .name = "recipes.drained",
    .handlers = recipes_drained_handlers,
    .handler_count = sizeof recipes_drained_handlers / sizeof recipes_drained_handlers[0],
    .reads = recipes_drained_reads,
    .read_count = sizeof recipes_drained_reads / sizeof recipes_drained_reads[0],
    .selectors = recipes_drained_selectors,
    .selector_count = sizeof recipes_drained_selectors / sizeof recipes_drained_selectors[0],
    .slots = recipes_drained_slots,
    .slot_count = sizeof recipes_drained_slots / sizeof recipes_drained_slots[0],
    .state_bytes = sizeof(recipes_drained_state),
    .scratch_bytes = sizeof(recipes_drained_scratch),
};

const recipes_drained_book *recipes_drained_read_drained(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(recipes_drained_book));
}

const recipes_book *recipes_drained_read_recipes(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recipes_book));
}

const recipes_sold_book *recipes_drained_read_sold(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(recipes_sold_book));
}

unsigned char *recipes_drained_emit_night_drained(ev_out *out, const recipes_night_drained *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RECIPES_NIGHT_DRAINED, RECIPES_NIGHT_DRAINED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
