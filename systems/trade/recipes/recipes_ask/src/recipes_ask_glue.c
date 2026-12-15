#include <stddef.h>
#include <string.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

static void recipes_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    recipes_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit recipes_ask_call_asked_emits[] = {
    {.kind = RECIPES_RECIPE_SET, .most = 1, .entry = &recipes_recipe_set_entry},
    {.kind = RECIPES_RECIPE_DROPPED, .most = 1, .entry = &recipes_recipe_dropped_entry},
    {.kind = RECIPES_SIZE_SET, .most = 1, .entry = &recipes_size_set_entry},
    {.kind = RECIPES_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler recipes_ask_handlers[] = {
    {.kind = RECIPES_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = recipes_ask_thunk_call_asked,
     .emits = recipes_ask_call_asked_emits,
     .emit_count = sizeof recipes_ask_call_asked_emits / sizeof recipes_ask_call_asked_emits[0]},
};

static const ev_read recipes_ask_reads[] = {
    {.selector = "recipes.book", .bytes = sizeof(recipes_book)},
    {.selector = "recipes.sold", .bytes = sizeof(recipes_sold_book)},
};

const ev_module recipes_ask_module = {
    .name = "recipes.ask",
    .handlers = recipes_ask_handlers,
    .handler_count = sizeof recipes_ask_handlers / sizeof recipes_ask_handlers[0],
    .reads = recipes_ask_reads,
    .read_count = sizeof recipes_ask_reads / sizeof recipes_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(recipes_ask_scratch),
};

unsigned char *recipes_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RECIPES_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *recipes_ask_emit_recipe_set(ev_out *out, const recipes_recipe_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RECIPES_RECIPE_SET, RECIPES_ASK_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool recipes_ask_emit_recipe_dropped(ev_out *out, const recipes_recipe_dropped *event) {
    unsigned char *payload = ev_reserve(out, RECIPES_RECIPE_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool recipes_ask_emit_size_set(ev_out *out, const recipes_size_set *event) {
    unsigned char *payload = ev_reserve(out, RECIPES_SIZE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

const recipes_book *recipes_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(recipes_book));
}

const recipes_sold_book *recipes_ask_read_sold(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recipes_sold_book));
}
